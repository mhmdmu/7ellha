#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/HistoryService.hpp"
#include "hellha/service/TicketService.hpp"
#include "hellha/ui/History.hpp"

using namespace hellha;

namespace {

Session login(long long id, domain::Role role) {
  Session session;
  session.start({id, "n", "e", role});
  return session;
}

// Employee A (1) creates ticket 1 through the real TicketService, so it has a Created entry.
struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::TicketService ticketService{tickets, users, history, tx, clock};
  service::HistoryService service{tickets, history};
  Session owner = login(1, domain::Role::Employee);
  Session stranger = login(2, domain::Role::Employee);
  Session agent = login(3, domain::Role::SupportAgent);
  Session otherAgent = login(4, domain::Role::SupportAgent);
  Session admin = login(5, domain::Role::Administrator);

  Fixture() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    database.exec(
        "INSERT INTO users(name,email,password_hash,salt,role,created_at) VALUES"
        "('A','a@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('B','b@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('Agent','g@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('Other','o@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('Admin','x@example.com','h','s','Administrator','2027-01-01T08:00:00Z');");
    ticketService.create(owner, {"t", "d", "c"}).value();
  }
};

}  // namespace

// FR-16, BR-13
HELLHA_TEST(history_list_shows_creation_with_actor_and_utc_time) {
  Fixture f;
  const auto list = f.service.list(f.owner, 1).value();
  HELLHA_ASSERT(list.size() == 1);
  HELLHA_ASSERT(list[0].event == domain::HistoryEvent::Created);
  HELLHA_ASSERT(list[0].actorName == "A");
  HELLHA_ASSERT(list[0].createdAt == "2027-01-02T09:30:00Z");
}

// FR-07, BR-09, BR-32
HELLHA_TEST(history_list_follows_ticket_visibility) {
  Fixture f;
  HELLHA_ASSERT(f.service.list(f.agent, 1).ok());  // unassigned queue is readable
  HELLHA_ASSERT(f.service.list(f.admin, 1).ok());

  const auto loggedOut = f.service.list(Session{}, 1);
  HELLHA_ASSERT(!loggedOut.ok() && loggedOut.error().code == ErrorCode::NotAuthenticated);
  const auto hidden = f.service.list(f.stranger, 1);
  HELLHA_ASSERT(!hidden.ok() && hidden.error().code == ErrorCode::NotFound);
  const auto missing = f.service.list(f.owner, 999);
  HELLHA_ASSERT(!missing.ok() && missing.error().code == ErrorCode::NotFound);

  f.database.exec("UPDATE tickets SET assignee_id = 3 WHERE id = 1;");
  HELLHA_ASSERT(f.service.list(f.agent, 1).ok());
  const auto other = f.service.list(f.otherAgent, 1);
  HELLHA_ASSERT(!other.ok() && other.error().code == ErrorCode::NotFound);

  f.database.exec("UPDATE tickets SET status = 'Closed' WHERE id = 1;");
  HELLHA_ASSERT(f.service.list(f.owner, 1).ok());  // Closed stays readable
}

// FR-16, BR-27, BR-29
HELLHA_TEST(history_section_shows_every_event_oldest_first) {
  Fixture f;
  using E = domain::HistoryEvent;
  f.history.append({1, 5, E::StatusChanged, "Open", "InProgress", "2027-01-02T12:00:00Z"});
  f.history.append({1, 5, E::Assigned, std::nullopt, "g@example.com", "2027-01-02T10:00:00Z"});
  f.history.append({1, 5, E::Reassigned, "g@example.com", "o@example.com", "2027-01-02T11:00:00Z"});
  f.history.append({1, 5, E::PriorityChanged, "Medium", "High", "2027-01-02T11:00:00Z"});

  const auto section = ui::historySection(f.service.list(f.admin, 1).value());
  const auto& e = section.entries;
  HELLHA_ASSERT(e.size() == 5);
  HELLHA_ASSERT(e[0].header == "2027-01-02 09:30 UTC  A" && e[0].body == "Created");
  HELLHA_ASSERT(e[1].body == "Assigned: g@example.com");
  HELLHA_ASSERT(e[2].body == "Reassigned: g@example.com -> o@example.com");
  HELLHA_ASSERT(e[3].body == "Priority changed: Medium -> High");
  HELLHA_ASSERT(e[4].body == "Status changed: Open -> In Progress");
}
