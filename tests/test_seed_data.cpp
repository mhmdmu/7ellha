// PRD Section 17 (BR-21, BR-31): the deterministic seed.
#include <string>
#include <vector>

#include "TestFramework.hpp"
#include "hellha/app/SeedData.hpp"
#include "hellha/core/Sha256PasswordHasher.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/domain/TicketId.hpp"
#include "hellha/service/AuthService.hpp"
#include "hellha/service/TicketService.hpp"

using namespace hellha;
using domain::Role;
using S = domain::TicketStatus;

namespace {

// A fresh in-memory database, seeded once.
struct Seeded {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  Sha256PasswordHasher hasher;

  Seeded() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    app::seedDemoData(users, tickets, history, tx, hasher);
  }

  // Everything the seed writes except the random password salts and hashes (NFR-05).
  std::string dump() const {
    std::string out;
    for (const auto& u : users.listAll()) {
      out += std::to_string(u.id) + "|" + u.name + "|" + u.email + "|" + domain::toString(u.role) +
             "|" + (u.active ? "1" : "0") + "|" + u.createdAt + "\n";
    }
    for (const auto& t : tickets.list({})) {
      out += domain::formatTicketId(t.id) + "|" + t.title + "|" + t.description + "|" + t.category +
             "|" + domain::toString(t.priority) + "|" + domain::toString(t.status) + "|" +
             t.creatorName + "|" + t.assigneeName.value_or("-") + "|" + t.createdAt + "|" +
             t.updatedAt + "\n";
      for (const auto& h : history.listForTicket(t.id)) {
        out += "  " + std::string(domain::toString(h.event)) + "|" + h.actorName + "|" +
               h.oldValue.value_or("-") + "|" + h.newValue.value_or("-") + "|" + h.createdAt + "\n";
      }
    }
    return out;
  }
};

struct ExpectedTicket {
  const char* creator;
  const char* assignee;  // nullptr = unassigned
  S status;
};

// The Section 17 ticket table, HL-000001 .. HL-000008.
const ExpectedTicket kExpected[] = {
    {"Habiba", nullptr, S::Open},    {"Reham", nullptr, S::Open},   {"Reham", nullptr, S::Open},
    {"Reham", "Ali", S::Open},       {"Reham", nullptr, S::Open},   {"Reham", "Ali", S::Open},
    {"Reham", "Ali", S::InProgress}, {"Reham", "Ali", S::Resolved},
};

}  // namespace

HELLHA_TEST(seed_creates_the_section_17_accounts) {
  Seeded s;
  const auto all = s.users.listAll();
  HELLHA_ASSERT(all.size() == 6);

  struct Account {
    const char* name;
    const char* email;
    Role role;
    bool active;
  };
  const Account expected[] = {{"Mohammad", "mohammad@hellha.local", Role::Administrator, true},
                              {"Ali", "ali@hellha.local", Role::SupportAgent, true},
                              {"Ehab", "ehab@hellha.local", Role::SupportAgent, true},
                              {"Ahmed", "ahmed@hellha.local", Role::SupportAgent, false},
                              {"Reham", "reham@hellha.local", Role::Employee, true},
                              {"Habiba", "habiba@hellha.local", Role::Employee, true}};
  for (std::size_t i = 0; i < all.size(); ++i) {
    HELLHA_ASSERT(all[i].name == expected[i].name);
    HELLHA_ASSERT(all[i].email == expected[i].email);
    HELLHA_ASSERT(all[i].role == expected[i].role);
    HELLHA_ASSERT(all[i].active == expected[i].active);
  }

  service::AuthService auth(s.users, s.hasher);
  Session session;
  HELLHA_ASSERT(auth.login(session, "reham@hellha.local", app::kDemoPassword).ok());
  HELLHA_ASSERT(auth.login(session, "ahmed@hellha.local", app::kDemoPassword).error().code ==
                ErrorCode::InvalidCredentials);  // deactivated (BR-19)
}

HELLHA_TEST(seed_creates_the_section_17_tickets_with_history) {
  Seeded s;
  for (long long id = 1; id <= 8; ++id) {
    const auto t = s.tickets.findById(id);
    const auto& e = kExpected[id - 1];
    HELLHA_ASSERT(t.has_value());
    HELLHA_ASSERT(t->creatorName == e.creator);
    HELLHA_ASSERT(e.assignee ? t->assigneeName == std::string(e.assignee) : !t->assigneeId);
    HELLHA_ASSERT(t->status == e.status);

    // Created, then Assigned when there is an agent, then one row per status change.
    const auto log = s.history.listForTicket(id);
    std::size_t rows = 1 + (e.assignee ? 1 : 0);
    if (e.status == S::InProgress) rows += 1;
    if (e.status == S::Resolved) rows += 2;
    HELLHA_ASSERT(log.size() == rows);
    HELLHA_ASSERT(log[0].event == domain::HistoryEvent::Created);
    if (e.assignee) {
      HELLHA_ASSERT(log[1].event == domain::HistoryEvent::Assigned);
    }
  }
  HELLHA_ASSERT(!s.tickets.findById(9).has_value());
}

// TC-03: the next ticket is HL-000009.
HELLHA_TEST(seed_next_ticket_is_hl_000009) {
  Seeded s;
  FixedClock clock("2027-01-02T09:30:00Z");
  service::TicketService service(s.tickets, s.users, s.history, s.tx, clock);
  service::AuthService auth(s.users, s.hasher);
  Session reham;
  auth.login(reham, "reham@hellha.local", app::kDemoPassword);

  const auto created = service.create(reham, {"Keyboard", "Keys stick", "Hardware"});
  HELLHA_ASSERT(created.ok() && domain::formatTicketId(created.value().id) == "HL-000009");
}

// HLH-15 "done when": a fresh seed gives the same data every run.
HELLHA_TEST(seed_is_deterministic) {
  Seeded first;
  Seeded second;
  HELLHA_ASSERT(!first.dump().empty());
  HELLHA_ASSERT(first.dump() == second.dump());
}

// BR-31: the bootstrap refuses a non-empty users table, and nothing partial is kept.
HELLHA_TEST(seed_on_non_empty_database_changes_nothing) {
  Seeded s;
  const std::string before = s.dump();
  bool threw = false;
  try {
    app::seedDemoData(s.users, s.tickets, s.history, s.tx, s.hasher);
  } catch (const StorageError&) {
    threw = true;
  }
  HELLHA_ASSERT(threw);
  HELLHA_ASSERT(s.dump() == before);
}
