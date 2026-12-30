// US-12 (FR-17, FR-18; BR-22, BR-26, BR-28)
#include <string>

#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/TicketService.hpp"

using namespace hellha;
using domain::Priority;
using S = domain::TicketStatus;
using service::TicketListView;

namespace {

// Employees 1 and 2, agents 3 and 4, admin 5.
// HL-000001: employee 1, High, agent 3.  HL-000002: employee 1, Low, unassigned.
// HL-000003: employee 2, High, agent 4.
struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::TicketService service{tickets, users, history, tx, clock};
  Session first, second, agent, admin;

  Fixture() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    database.exec(
        "INSERT INTO users(name,email,password_hash,salt,role,created_at) VALUES"
        "('A','a@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('B','b@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('G1','g1@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('G2','g2@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('M','m@example.com','h','s','Administrator','2027-01-01T08:00:00Z');");
    first.start({1, "A", "a@example.com", domain::Role::Employee});
    second.start({2, "B", "b@example.com", domain::Role::Employee});
    agent.start({3, "G1", "g1@example.com", domain::Role::SupportAgent});
    admin.start({5, "M", "m@example.com", domain::Role::Administrator});
    service.create(first, {"One", "d", "c", Priority::High});
    service.create(first, {"Two", "d", "c", Priority::Low});
    service.create(second, {"Three", "d", "c", Priority::High});
    tickets.updateAssignee(1, 3, clock.nowUtc());
    tickets.updateAssignee(3, 4, clock.nowUtc());
  }
};

}  // namespace

// BR-28: case-insensitive, surrounding spaces ignored.
HELLHA_TEST(find_by_display_id_accepts_any_case) {
  Fixture f;
  for (const char* text : {"HL-000001", "hl-000001", "  Hl-000001 "}) {
    const auto r = f.service.findByDisplayId(f.first, text);
    HELLHA_ASSERT(r.ok() && r.value().id == 1);
  }
}

// FR-07: malformed, missing and someone else's tickets all look the same.
HELLHA_TEST(find_by_display_id_hides_everything_else_the_same_way) {
  Fixture f;
  const auto missing = f.service.findByDisplayId(f.first, "HL-000999");
  HELLHA_ASSERT(!missing.ok() && missing.error().code == ErrorCode::NotFound);

  for (const char* text : {"HL-1", "XX-000001", "", "HL-0000001", "HL 000001", "HL-000000"}) {
    const auto r = f.service.findByDisplayId(f.first, text);
    HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::NotFound);
    HELLHA_ASSERT(r.error().message == missing.error().message);
  }
  const auto otherEmployees = f.service.findByDisplayId(f.first, "HL-000003");
  const auto otherAgents = f.service.findByDisplayId(f.agent, "HL-000003");
  HELLHA_ASSERT(otherEmployees.error().code == ErrorCode::NotFound);
  HELLHA_ASSERT(otherEmployees.error().message == missing.error().message);
  HELLHA_ASSERT(otherAgents.error().code == ErrorCode::NotFound);
}

HELLHA_TEST(find_by_display_id_scope_by_role) {
  Fixture f;
  HELLHA_ASSERT(f.service.findByDisplayId(f.agent, "HL-000001").ok());  // assigned to them
  HELLHA_ASSERT(f.service.findByDisplayId(f.agent, "HL-000002").ok());  // unassigned queue
  HELLHA_ASSERT(f.service.findByDisplayId(f.admin, "HL-000003").ok());  // admins see all
  HELLHA_ASSERT(f.service.findByDisplayId(Session{}, "HL-000001").error().code ==
                ErrorCode::NotAuthenticated);
}

// FR-18, BR-26: filters narrow the role's own scope and never widen it.
HELLHA_TEST(filters_keep_the_role_scope) {
  Fixture f;
  service::TicketFilter high;
  high.priority = Priority::High;

  const auto mine = f.service.list(f.first, TicketListView::Default, high);
  HELLHA_ASSERT(mine.ok() && mine.value().size() == 1 && mine.value()[0].id == 1);

  const auto all = f.service.list(f.admin, TicketListView::Default, high);
  HELLHA_ASSERT(all.ok() && all.value().size() == 2);
  HELLHA_ASSERT(all.value()[0].id == 3 && all.value()[1].id == 1);  // newest first (BR-22)

  service::TicketFilter openLow;
  openLow.status = S::Open;
  openLow.priority = Priority::Low;
  const auto queue = f.service.list(f.agent, TicketListView::UnassignedQueue, openLow);
  HELLHA_ASSERT(queue.ok() && queue.value().size() == 1 && queue.value()[0].id == 2);

  service::TicketFilter closed;
  closed.status = S::Closed;
  HELLHA_ASSERT(f.service.list(f.admin, TicketListView::Default, closed).value().empty());
}
