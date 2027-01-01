// US-06 (FR-10, FR-16; BR-04, BR-05, BR-13, BR-14, BR-19)
#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/TicketService.hpp"

using namespace hellha;
using domain::HistoryEvent;
using S = domain::TicketStatus;

namespace {

// Employee 1, agents 2 and 3, admin 4, deactivated agent 5. One Open, unassigned ticket.
struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::TicketService service{tickets, users, history, tx, clock};
  Session employee, agent, admin;
  long long id = 0;

  Fixture() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    database.exec(
        "INSERT INTO users(name,email,password_hash,salt,role,active,created_at) VALUES"
        "('E','e@example.com','h','s','Employee',1,'2027-01-01T08:00:00Z'),"
        "('A','a@example.com','h','s','SupportAgent',1,'2027-01-01T08:00:00Z'),"
        "('B','b@example.com','h','s','SupportAgent',1,'2027-01-01T08:00:00Z'),"
        "('M','m@example.com','h','s','Administrator',1,'2027-01-01T08:00:00Z'),"
        "('C','c@example.com','h','s','SupportAgent',0,'2027-01-01T08:00:00Z');");
    employee.start({1, "E", "e@example.com", domain::Role::Employee});
    agent.start({2, "A", "a@example.com", domain::Role::SupportAgent});
    admin.start({4, "M", "m@example.com", domain::Role::Administrator});
    id = service.create(employee, {"Printer", "d", "c"}).value().id;
  }
};

}  // namespace

// TC-06: first assignment keeps the status and writes Assigned (old none, new = agent email).
HELLHA_TEST(assign_unassigned_ticket_writes_assigned_history) {
  Fixture f;
  const auto r = f.service.assign(f.admin, f.id, 2);

  HELLHA_ASSERT(r.ok());
  HELLHA_ASSERT(r.value().assigneeId == 2 && r.value().assigneeName == std::string("A"));
  HELLHA_ASSERT(r.value().status == S::Open);
  const auto log = f.history.listForTicket(f.id);
  HELLHA_ASSERT(log.size() == 2);
  HELLHA_ASSERT(log[1].event == HistoryEvent::Assigned && log[1].actorId == 4);
  HELLHA_ASSERT(!log[1].oldValue && log[1].newValue == std::string("a@example.com"));
}

// BR-13: a second assignment is a Reassigned row with the previous agent's email.
HELLHA_TEST(reassign_writes_old_and_new_agent) {
  Fixture f;
  f.service.assign(f.admin, f.id, 2);
  const auto r = f.service.assign(f.admin, f.id, 3);

  HELLHA_ASSERT(r.ok() && r.value().assigneeId == 3 && r.value().assigneeName == std::string("B"));
  HELLHA_ASSERT(r.value().status == S::Open);
  const auto log = f.history.listForTicket(f.id);
  HELLHA_ASSERT(log.size() == 3 && log[2].event == HistoryEvent::Reassigned);
  HELLHA_ASSERT(log[2].oldValue == std::string("a@example.com"));
  HELLHA_ASSERT(log[2].newValue == std::string("b@example.com"));
}

HELLHA_TEST(assign_is_admin_only) {
  Fixture f;
  f.service.assign(f.admin, f.id, 2);

  const auto byAgent = f.service.assign(f.agent, f.id, 3);
  const auto byEmployee = f.service.assign(f.employee, f.id, 3);
  HELLHA_ASSERT(byAgent.error().code == ErrorCode::PermissionDenied);
  HELLHA_ASSERT(byEmployee.error().code == ErrorCode::PermissionDenied);
  HELLHA_ASSERT(f.service.assign(Session{}, f.id, 3).error().code == ErrorCode::NotAuthenticated);
  HELLHA_ASSERT(f.tickets.findById(f.id)->assigneeId == 2);
  HELLHA_ASSERT(f.history.listForTicket(f.id).size() == 2);
}

// BR-05: only Open or In Progress tickets.
HELLHA_TEST(assign_rejects_resolved_and_closed_tickets) {
  Fixture f;
  f.service.assign(f.admin, f.id, 2);
  f.tickets.updateStatus(f.id, S::Resolved, f.clock.nowUtc());
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 3).error().code == ErrorCode::InvalidState);
  f.tickets.updateStatus(f.id, S::Closed, f.clock.nowUtc());
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 3).error().code == ErrorCode::InvalidState);
  HELLHA_ASSERT(f.history.listForTicket(f.id).size() == 2);

  f.tickets.updateStatus(f.id, S::InProgress, f.clock.nowUtc());
  const auto inProgress = f.service.assign(f.admin, f.id, 3);
  HELLHA_ASSERT(inProgress.ok() && inProgress.value().assigneeId == 3);
  HELLHA_ASSERT(inProgress.value().status == S::InProgress);
  HELLHA_ASSERT(f.history.listForTicket(f.id).size() == 3);
}

// TC-07 (BR-04, BR-19): inactive agent, non-agent, unknown/invalid user ID, same agent again.
HELLHA_TEST(assign_rejects_invalid_assignees) {
  Fixture f;
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 0).error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, -1).error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 5).error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 1).error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 4).error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 99).error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 2).ok());
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 2).error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(f.tickets.findById(f.id)->assigneeId == 2);
  HELLHA_ASSERT(f.history.listForTicket(f.id).size() == 2);
}

HELLHA_TEST(assign_missing_ticket_is_not_found) {
  Fixture f;
  HELLHA_ASSERT(f.service.assign(f.admin, 0, 2).error().code == ErrorCode::NotFound);
  HELLHA_ASSERT(f.service.assign(f.admin, -1, 2).error().code == ErrorCode::NotFound);
  HELLHA_ASSERT(f.service.assign(f.admin, 999, 2).error().code == ErrorCode::NotFound);
}

// BR-14: if the history row cannot be written, the assignment is not saved either.
HELLHA_TEST(assign_rolls_back_when_history_write_fails) {
  Fixture f;
  const std::string createdAt = f.tickets.findById(f.id)->updatedAt;
  f.clock.set("2027-01-02T10:00:00Z");
  f.database.exec("DROP TABLE ticket_history;");

  const auto r = f.service.assign(f.admin, f.id, 2);
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::Internal);
  const auto ticket = f.tickets.findById(f.id);
  HELLHA_ASSERT(ticket && !ticket->assigneeId && ticket->updatedAt == createdAt);
}

// BR-14: if history write fails during reassignment, the previous assignee and timestamp stay.
HELLHA_TEST(reassign_rolls_back_when_history_write_fails) {
  Fixture f;
  HELLHA_ASSERT(f.service.assign(f.admin, f.id, 2).ok());
  const std::string assignedAt = f.tickets.findById(f.id)->updatedAt;
  f.clock.set("2027-01-02T10:00:00Z");
  f.database.exec("DROP TABLE ticket_history;");

  const auto r = f.service.assign(f.admin, f.id, 3);
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::Internal);
  const auto ticket = f.tickets.findById(f.id);
  HELLHA_ASSERT(ticket && ticket->assigneeId == 2 && ticket->updatedAt == assignedAt);
}
