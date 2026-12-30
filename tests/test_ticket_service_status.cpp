// US-09 (FR-12, FR-13, FR-16; BR-06, BR-07, BR-10, BR-14)
#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/TicketService.hpp"

using namespace hellha;
using S = domain::TicketStatus;

namespace {

// Employee 1, agents 2 and 3, admin 4. One Open ticket assigned to agent 2, one unassigned.
struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::TicketService service{tickets, users, history, tx, clock};
  Session employee, agent, other, admin;
  long long id = 0, unassigned = 0;

  Fixture() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    database.exec(
        "INSERT INTO users(name,email,password_hash,salt,role,created_at) VALUES"
        "('E','e@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('A','a@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('B','b@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('M','m@example.com','h','s','Administrator','2027-01-01T08:00:00Z');");
    employee.start({1, "E", "e@example.com", domain::Role::Employee});
    agent.start({2, "A", "a@example.com", domain::Role::SupportAgent});
    other.start({3, "B", "b@example.com", domain::Role::SupportAgent});
    admin.start({4, "M", "m@example.com", domain::Role::Administrator});
    id = service.create(employee, {"One", "d", "c"}).value().id;
    unassigned = service.create(employee, {"Two", "d", "c"}).value().id;
    tickets.updateAssignee(id, 2, clock.nowUtc());
  }
};

}  // namespace

// TC-08
HELLHA_TEST(agent_moves_open_ticket_to_in_progress_with_history) {
  Fixture f;
  const auto r = f.service.changeStatus(f.agent, f.id, S::InProgress);

  HELLHA_ASSERT(r.ok() && r.value().status == S::InProgress);
  const auto log = f.history.listForTicket(f.id);
  HELLHA_ASSERT(log.size() == 2);
  HELLHA_ASSERT(log[1].event == domain::HistoryEvent::StatusChanged);
  HELLHA_ASSERT(log[1].actorId == 2 && log[1].createdAt == f.clock.nowUtc());
  HELLHA_ASSERT(log[1].oldValue == domain::toString(S::Open));
  HELLHA_ASSERT(log[1].newValue == domain::toString(S::InProgress));
}

// TC-09
HELLHA_TEST(agent_cannot_change_unassigned_ticket_status) {
  Fixture f;
  const auto r = f.service.changeStatus(f.agent, f.unassigned, S::InProgress);

  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::PermissionDenied);
  HELLHA_ASSERT(f.service.get(f.agent, f.unassigned).value().status == S::Open);
  HELLHA_ASSERT(f.history.listForTicket(f.unassigned).size() == 1);
}

// Every role, from every status, to every status: only the three legal moves succeed.
HELLHA_TEST(only_authorized_status_transitions_succeed) {
  Fixture probe;
  for (const auto from : domain::kAllStatuses) {
    for (const auto to : domain::kAllStatuses) {
      for (int who = 0; who < 4; ++who) {
        Fixture f;
        f.tickets.updateStatus(f.id, from, f.clock.nowUtc());
        const Session* sessions[] = {&f.employee, &f.agent, &f.other, &f.admin};
        const bool expected = (who == 1 && ((from == S::Open && to == S::InProgress) ||
                                            (from == S::InProgress && to == S::Resolved))) ||
                              (who == 3 && from == S::Resolved && to == S::Closed);

        HELLHA_ASSERT(f.service.changeStatus(*sessions[who], f.id, to).ok() == expected);
        HELLHA_ASSERT(f.tickets.findById(f.id)->status == (expected ? to : from));
        HELLHA_ASSERT(f.history.listForTicket(f.id).size() == (expected ? 2u : 1u));
      }
    }
  }
}

// BR-14
HELLHA_TEST(status_change_rolls_back_when_history_write_fails) {
  Fixture f;
  f.database.exec(
      "CREATE TRIGGER fail_history BEFORE INSERT ON ticket_history "
      "BEGIN SELECT RAISE(ABORT, 'boom'); END;");

  const auto r = f.service.changeStatus(f.agent, f.id, S::InProgress);

  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::Internal);
  HELLHA_ASSERT(f.tickets.findById(f.id)->status == S::Open);
}
