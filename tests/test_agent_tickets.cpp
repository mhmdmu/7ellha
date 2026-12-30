// US-08 (FR-03, FR-08; BR-09, BR-10)
#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/TicketPolicy.hpp"
#include "hellha/ui/AgentTickets.hpp"

using namespace hellha;

namespace {

// Employee 1, agents 2 and 3. Tickets: one for agent 2, one for agent 3, one unassigned.
struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::TicketService service{tickets, users, history, tx, clock};
  Session employee;
  Session agent;
  long long mine = 0, theirs = 0, unassigned = 0;

  Fixture() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    database.exec(
        "INSERT INTO users(name,email,password_hash,salt,role,created_at) VALUES"
        "('E','e@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('A','a@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('B','b@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z');");
    employee.start({1, "E", "e@example.com", domain::Role::Employee});
    agent.start({2, "A", "a@example.com", domain::Role::SupportAgent});
    mine = service.create(employee, {"Mine", "d", "c"}).value().id;
    theirs = service.create(employee, {"Theirs", "d", "c"}).value().id;
    unassigned = service.create(employee, {"Free", "d", "c"}).value().id;
    tickets.updateAssignee(mine, 2, clock.nowUtc());
    tickets.updateAssignee(theirs, 3, clock.nowUtc());
  }
};

}  // namespace

HELLHA_TEST(agent_sees_only_assigned_and_unassigned_tickets) {
  Fixture f;
  const auto assigned = f.service.list(f.agent, service::TicketListView::Default, {});
  const auto queue = f.service.list(f.agent, service::TicketListView::UnassignedQueue, {});

  HELLHA_ASSERT(assigned.ok() && assigned.value().size() == 1);
  HELLHA_ASSERT(assigned.value()[0].id == f.mine);
  HELLHA_ASSERT(queue.ok() && queue.value().size() == 1);
  HELLHA_ASSERT(queue.value()[0].id == f.unassigned);
  HELLHA_ASSERT(f.service.get(f.agent, f.mine).ok());
  const auto other = f.service.get(f.agent, f.theirs);
  HELLHA_ASSERT(!other.ok() && other.error().code == ErrorCode::NotFound);
}

HELLHA_TEST(agent_policy_keeps_unassigned_ticket_read_only) {
  Fixture f;
  const Actor actor = f.agent.require().value();
  const auto t = f.service.get(f.agent, f.unassigned).value();

  HELLHA_ASSERT(service::policy::canView(actor, t));
  HELLHA_ASSERT(!service::policy::canComment(actor, t));
  HELLHA_ASSERT(!service::policy::canAssign(actor, t));
  for (const auto next : domain::kAllStatuses) {
    HELLHA_ASSERT(!service::policy::canChangeStatus(actor, t, next));
  }
}

HELLHA_TEST(agent_queue_screen_opens_ticket_without_actions) {
  Fixture f;
  testfw::FakeToolkit ui;
  ui.tableAnswers.push_back({ui::TableResult::Kind::Open, 0, 0});

  ui::showAgentTickets(ui, f.service, f.agent, service::TicketListView::UnassignedQueue);

  HELLHA_ASSERT(ui.tablesShown[0].rows.size() == 1);
  HELLHA_ASSERT(ui.tablesShown[0].hotkeys.empty());
  HELLHA_ASSERT(ui.detailsShown.size() == 1);
  HELLHA_ASSERT(ui.detailsShown[0].hotkeys.empty());
}

HELLHA_TEST(agent_screen_changes_status_after_confirmation) {
  Fixture f;
  testfw::FakeToolkit ui;
  ui.tableAnswers.push_back({ui::TableResult::Kind::Open, 0, 0});
  ui.detailAnswers.push_back({ui::DetailResult::Kind::Key, 's'});
  ui.confirmAnswers.push_back(true);

  ui::showAgentTickets(ui, f.service, f.agent, service::TicketListView::Default);

  HELLHA_ASSERT(ui.confirmsShown.size() == 1);
  HELLHA_ASSERT(f.service.get(f.agent, f.mine).value().status == domain::TicketStatus::InProgress);
}
