#include <string>

#include "TestFramework.hpp"
#include "hellha/core/Sha256PasswordHasher.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/TicketService.hpp"

using namespace hellha;

namespace {

// A fresh in-memory database with one employee and the real repositories.
struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::TicketService service{tickets, users, history, tx, clock};
  Session session;

  Fixture() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    Sha256PasswordHasher hasher;
    domain::NewUser user;
    user.name = "Emp";
    user.email = "emp@example.com";
    user.role = domain::Role::Employee;
    user.credentials = hasher.create("password123");
    user.createdAt = "2027-01-01T08:00:00Z";
    const auto saved = users.insert(user);
    session.start({saved.id, saved.name, saved.email, saved.role});
  }
};

}  // namespace

// TC-03 (FR-05, FR-16, FR-20; BR-02, BR-03, BR-13)
HELLHA_TEST(create_ticket_saves_ticket_and_history) {
  Fixture f;

  const auto result = f.service.create(f.session, {"  Printer  ", "Does not print", "Hardware"});

  HELLHA_ASSERT(result.ok());
  const auto& ticket = result.value();
  HELLHA_ASSERT(ticket.title == "Printer");
  HELLHA_ASSERT(ticket.status == domain::TicketStatus::Open);
  HELLHA_ASSERT(ticket.priority == domain::Priority::Medium);
  HELLHA_ASSERT(ticket.creatorName == "Emp");
  HELLHA_ASSERT(ticket.createdAt == "2027-01-02T09:30:00Z");

  const auto entries = f.history.listForTicket(ticket.id);
  HELLHA_ASSERT(entries.size() == 1);
  HELLHA_ASSERT(entries[0].event == domain::HistoryEvent::Created);
}

// TC-04 (FR-06; BR-01, BR-25)
HELLHA_TEST(create_ticket_rejects_invalid_input) {
  Fixture f;

  const auto noTitle = f.service.create(f.session, {"   ", "Does not print", "Hardware"});
  const auto longTitle =
      f.service.create(f.session, {std::string(101, 'a'), "Does not print", "Hardware"});
  const auto critical = f.service.create(
      f.session, {"Printer", "Does not print", "Hardware", domain::Priority::Critical});

  HELLHA_ASSERT(!noTitle.ok());
  HELLHA_ASSERT(noTitle.error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(!longTitle.ok());
  HELLHA_ASSERT(longTitle.error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(!critical.ok());
  HELLHA_ASSERT(critical.error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(f.tickets.list({}).empty());
}

HELLHA_TEST(create_ticket_is_denied_to_support_agent) {
  Fixture f;
  f.session.start({1, "Agent", "agent@example.com", domain::Role::SupportAgent});

  const auto result = f.service.create(f.session, {"Printer", "Does not print", "Hardware"});

  HELLHA_ASSERT(!result.ok());
  HELLHA_ASSERT(result.error().code == ErrorCode::PermissionDenied);
  HELLHA_ASSERT(f.tickets.list({}).empty());
}

// BR-25: 100 Arabic letters are 200 bytes, and still within the limit.
HELLHA_TEST(create_ticket_counts_characters_not_bytes) {
  Fixture f;
  std::string title;
  for (int i = 0; i < 100; ++i) title += "\xD8\xA8";  // the letter beh in UTF-8

  const auto result = f.service.create(f.session, {title, "Does not print", "Hardware"});

  HELLHA_ASSERT(title.size() == 200);
  HELLHA_ASSERT(result.ok());
}

// BR-14: if the history row cannot be written, the ticket is not saved either.
HELLHA_TEST(create_ticket_rolls_back_when_history_fails) {
  Fixture f;
  f.database.exec("DROP TABLE ticket_history;");

  const auto result = f.service.create(f.session, {"Printer", "Does not print", "Hardware"});

  HELLHA_ASSERT(!result.ok());
  HELLHA_ASSERT(result.error().code == ErrorCode::Internal);
  HELLHA_ASSERT(f.tickets.list({}).empty());
}
