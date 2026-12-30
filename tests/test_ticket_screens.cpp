// Shared ticket screens (US-04, US-08, US-12; FR-07, FR-08, FR-17, FR-18; BR-09, BR-10, BR-26).
#include <algorithm>
#include <memory>
#include <string>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "hellha/app/AppContext.hpp"
#include "hellha/core/Sha256PasswordHasher.hpp"
#include "hellha/domain/TicketId.hpp"
#include "hellha/service/TicketPolicy.hpp"
#include "hellha/ui/TicketScreens.hpp"

using namespace hellha;
using service::TicketListView;
using ui::TableResult;

namespace {

// The app's own database plus one employee and two agents of our own, so the checks only look at
// this fixture's tickets, whatever the demo seed contains. Tickets: one for agent A, one for agent
// B, one unassigned.
struct Fixture {
  std::unique_ptr<app::AppContext> app = app::makeAppContext(":memory:");
  Session employee, agent;
  long long mine = 0, theirs = 0, unassigned = 0;

  long long addUser(const std::string& name, domain::Role role) {
    Sha256PasswordHasher hasher;
    domain::NewUser u{name, name + "@screens.test", role, hasher.create("password123"),
                      "2027-01-01T08:00:00Z"};
    return app->users->insert(u).id;
  }

  Fixture() {
    const long long e = addUser("screens_e", domain::Role::Employee);
    const long long a = addUser("screens_a", domain::Role::SupportAgent);
    const long long b = addUser("screens_b", domain::Role::SupportAgent);
    employee.start({e, "screens_e", "screens_e@screens.test", domain::Role::Employee});
    agent.start({a, "screens_a", "screens_a@screens.test", domain::Role::SupportAgent});
    auto& tickets = app->ticketService;
    mine = tickets.create(employee, {"Mine", "d", "c", domain::Priority::High}).value().id;
    theirs = tickets.create(employee, {"Theirs", "d", "c"}).value().id;
    unassigned = tickets.create(employee, {"Free", "d", "c"}).value().id;
    app->tickets->updateAssignee(mine, a, "2027-01-02T09:30:00Z");
    app->tickets->updateAssignee(theirs, b, "2027-01-02T09:30:00Z");
  }
};

bool showsTicket(const ui::TableSpec& table, long long id) {
  const std::string shown = domain::formatTicketId(id);
  return std::any_of(table.rows.begin(), table.rows.end(),
                     [&](const ui::Row& r) { return r[0].text == shown; });
}

}  // namespace

HELLHA_TEST(agent_sees_only_assigned_and_unassigned_tickets) {
  Fixture f;
  const auto assigned = f.app->ticketService.list(f.agent, TicketListView::Default, {});
  const auto queue = f.app->ticketService.list(f.agent, TicketListView::UnassignedQueue, {});

  HELLHA_ASSERT(assigned.ok() && assigned.value().size() == 1);
  HELLHA_ASSERT(assigned.value()[0].id == f.mine);
  HELLHA_ASSERT(queue.ok());
  HELLHA_ASSERT(std::all_of(queue.value().begin(), queue.value().end(),
                            [](const domain::Ticket& t) { return !t.assigneeId; }));
  HELLHA_ASSERT(f.app->ticketService.get(f.agent, f.mine).ok());
  const auto other = f.app->ticketService.get(f.agent, f.theirs);
  HELLHA_ASSERT(!other.ok() && other.error().code == ErrorCode::NotFound);
}

HELLHA_TEST(agent_policy_keeps_unassigned_ticket_read_only) {
  Fixture f;
  const Actor actor = f.agent.require().value();
  const auto t = f.app->ticketService.get(f.agent, f.unassigned).value();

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
  ui.tableAnswers.push_back({TableResult::Kind::Open, 0, 0});

  ui::showTicketList(ui, *f.app, f.agent, TicketListView::UnassignedQueue);

  HELLHA_ASSERT(ui.tablesShown[0].title == "Unassigned queue");
  HELLHA_ASSERT(showsTicket(ui.tablesShown[0], f.unassigned));
  HELLHA_ASSERT(!showsTicket(ui.tablesShown[0], f.mine));
  HELLHA_ASSERT(ui.detailsShown.size() == 1);
  HELLHA_ASSERT(ui.detailsShown[0].hotkeys.empty());  // read-only (BR-09)
  HELLHA_ASSERT(ui.detailsShown[0].subtitle == "Unassigned, read-only");
}

HELLHA_TEST(agent_screen_changes_status_after_confirmation) {
  Fixture f;
  testfw::FakeToolkit ui;
  ui.tableAnswers.push_back({TableResult::Kind::Open, 0, 0});
  ui.detailAnswers.push_back({ui::DetailResult::Kind::Key, 's'});
  ui.confirmAnswers.push_back(true);

  ui::showTicketList(ui, *f.app, f.agent, TicketListView::Default);

  HELLHA_ASSERT(ui.confirmsShown.size() == 1);
  HELLHA_ASSERT(f.app->ticketService.get(f.agent, f.mine).value().status ==
                domain::TicketStatus::InProgress);
}

// FR-18: 'f' sets a filter; the next table shows only matching tickets and says which filter.
HELLHA_TEST(list_filter_hotkey_filters_rows) {
  Fixture f;
  testfw::FakeToolkit ui;
  ui.tableAnswers.push_back({TableResult::Kind::Key, -1, 'f'});
  ui.formAnswers.push_back(ui::FormValues{{"status", "Open"}, {"priority", "High"}});

  ui::showTicketList(ui, *f.app, f.employee, TicketListView::Default);

  HELLHA_ASSERT(ui.tablesShown.size() == 2);
  HELLHA_ASSERT(ui.tablesShown[0].title == "My tickets");
  HELLHA_ASSERT(ui.tablesShown[0].rows.size() == 3);
  HELLHA_ASSERT(ui.tablesShown[0].filterLine == "Status: All   Priority: All");
  HELLHA_ASSERT(ui.tablesShown[1].rows.size() == 1 && showsTicket(ui.tablesShown[1], f.mine));
  HELLHA_ASSERT(ui.tablesShown[1].filterLine == "Status: Open   Priority: High");
}

// FR-17, FR-07: a bad ID keeps the form with "Ticket not found."; a good one opens the ticket.
HELLHA_TEST(find_ticket_screen_shows_error_then_opens_ticket) {
  Fixture f;
  testfw::FakeToolkit ui;
  ui.formAnswers.push_back(ui::FormValues{{"id", "HL-12"}});
  ui.formAnswers.push_back(ui::FormValues{{"id", domain::formatTicketId(f.theirs)}});  // hidden
  ui.formAnswers.push_back(ui::FormValues{{"id", " " + domain::formatTicketId(f.mine) + " "}});

  ui::findTicketById(ui, *f.app, f.agent);

  HELLHA_ASSERT(ui.formsShown.size() == 3);
  HELLHA_ASSERT(ui.formsShown[1].error == "Ticket not found.");
  HELLHA_ASSERT(ui.formsShown[2].error == "Ticket not found.");
  HELLHA_ASSERT(ui.detailsShown.size() == 1);
  HELLHA_ASSERT(ui.detailsShown[0].title.rfind(domain::formatTicketId(f.mine), 0) == 0);
}
