#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/TicketService.hpp"

using namespace hellha;

namespace {

// Two employees (ids 1 and 2), each with one ticket.
struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::TicketService service{tickets, users, history, tx, clock};
  Session first;
  Session second;
  long long firstTicket = 0;
  long long secondTicket = 0;

  Fixture() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    database.exec(
        "INSERT INTO users(name,email,password_hash,salt,role,created_at) VALUES"
        "('A','a@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('B','b@example.com','h','s','Employee','2027-01-01T08:00:00Z');");
    first.start({1, "A", "a@example.com", domain::Role::Employee});
    second.start({2, "B", "b@example.com", domain::Role::Employee});
    firstTicket = service.create(first, {"Mine", "d", "c"}).value().id;
    secondTicket = service.create(second, {"Theirs", "d", "c"}).value().id;
  }
};

}  // namespace

// TC-05 (FR-07; BR-08, BR-26)
HELLHA_TEST(get_hides_another_employees_ticket) {
  Fixture f;

  const auto own = f.service.get(f.first, f.firstTicket);
  const auto other = f.service.get(f.first, f.secondTicket);
  const auto missing = f.service.get(f.first, 999);

  HELLHA_ASSERT(own.ok());
  HELLHA_ASSERT(!other.ok() && !missing.ok());
  HELLHA_ASSERT(other.error().code == ErrorCode::NotFound);
  HELLHA_ASSERT(other.error().code == missing.error().code);
  HELLHA_ASSERT(other.error().message == missing.error().message);
}

HELLHA_TEST(list_returns_only_the_employees_own_tickets) {
  Fixture f;

  const auto mine = f.service.list(f.first, service::TicketListView::Default, {});
  service::TicketFilter closed;
  closed.status = domain::TicketStatus::Closed;
  const auto none = f.service.list(f.first, service::TicketListView::Default, closed);
  const auto queue = f.service.list(f.first, service::TicketListView::UnassignedQueue, {});

  HELLHA_ASSERT(mine.ok() && mine.value().size() == 1);
  HELLHA_ASSERT(mine.value()[0].id == f.firstTicket);
  HELLHA_ASSERT(none.ok() && none.value().empty());
  HELLHA_ASSERT(!queue.ok());
  HELLHA_ASSERT(queue.error().code == ErrorCode::PermissionDenied);
}
