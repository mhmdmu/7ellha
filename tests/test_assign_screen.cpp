// HLH-52 / US-06: assigning a ticket from the admin's ticket detail (SCR-10, SCR-11).
// Runs on the seeded demo database. Active agents: Ali and Ehab; Ahmed is deactivated.
#include <algorithm>
#include <memory>
#include <string>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "hellha/app/AppContext.hpp"
#include "hellha/app/SeedData.hpp"
#include "hellha/domain/TicketId.hpp"
#include "hellha/ui/TicketScreens.hpp"

using namespace hellha;
using domain::TicketStatus;
using testfw::FakeToolkit;
using ui::DetailResult;

namespace {

struct Fixture {
  std::unique_ptr<app::AppContext> app = app::makeAppContext(":memory:");
  Session admin, employee;
  FakeToolkit ui;
  long long ticketId = 0;  // a new Open, unassigned ticket

  Fixture() {
    static_cast<void>(app->login(admin, "mohammad@hellha.local", app::kDemoPassword));
    static_cast<void>(app->login(employee, "reham@hellha.local", app::kDemoPassword));
    ticketId = app->ticketService.create(employee, {"Printer offline", "d", "Hardware"}).value().id;
  }

  long long userId(const std::string& email) {
    for (const auto& u : app->users->listAll())
      if (u.email == email) return u.id;
    return 0;
  }

  domain::Ticket ticket() { return app->ticketService.get(admin, ticketId).value(); }
};

bool hasKey(const ui::DetailSpec& d, char key, const std::string& label = {}) {
  return std::any_of(d.hotkeys.begin(), d.hotkeys.end(), [&](const ui::Hotkey& h) {
    return h.key == key && (label.empty() || h.label == label);
  });
}

int itemIndex(const ui::MenuSpec& m, const std::string& emailPart) {
  for (std::size_t i = 0; i < m.items.size(); ++i)
    if (m.items[i].label.find(emailPart) != std::string::npos) return static_cast<int>(i);
  return -1;
}

}  // namespace

// US-06, BR-04, BR-05, BR-13: pick an active agent; status stays Open; history records it.
HELLHA_TEST(assign_screen_assigns_an_active_agent) {
  Fixture f;
  f.ui.detailAnswers.push_back({DetailResult::Kind::Key, 'a'});
  f.ui.menuAnswers.push_back(1);  // Ehab (agents are listed in account order: Ali, Ehab)
  ui::showTicketDetail(f.ui, *f.app, f.admin, f.ticketId);

  HELLHA_ASSERT(hasKey(f.ui.detailsShown[0], 'a', "Assign"));
  HELLHA_ASSERT(f.ui.menusShown.size() == 1);
  const auto& picker = f.ui.menusShown[0];
  HELLHA_ASSERT(picker.title == "Assign " + domain::formatTicketId(f.ticketId));
  HELLHA_ASSERT(picker.items.size() == 2);  // Ahmed is deactivated, so he is not offered
  HELLHA_ASSERT(itemIndex(picker, "ali@hellha.local") == 0);
  HELLHA_ASSERT(itemIndex(picker, "ehab@hellha.local") == 1);
  HELLHA_ASSERT(itemIndex(picker, "ahmed@hellha.local") < 0);
  HELLHA_ASSERT(picker.items[0].hint.find("open tickets") != std::string::npos);

  const auto t = f.ticket();
  HELLHA_ASSERT(t.assigneeId == f.userId("ehab@hellha.local"));
  HELLHA_ASSERT(t.status == TicketStatus::Open);
  // Screens shown: detail, picker, detail (with the success message and the new assignee).
  HELLHA_ASSERT(f.ui.detailsShown.size() == 2);
  HELLHA_ASSERT(f.ui.bannersSeen[2] && f.ui.bannersSeen[2]->tone == ui::Tone::Success);
  HELLHA_ASSERT(hasKey(f.ui.detailsShown[1], 'a', "Reassign"));
}

// SCR-11: the hint shows each agent's Open + In Progress count.
HELLHA_TEST(assign_screen_shows_each_agents_open_ticket_count) {
  Fixture f;
  const auto workload = f.app->userService.listAgentWorkload(f.admin).value();
  f.ui.detailAnswers.push_back({DetailResult::Kind::Key, 'a'});
  ui::showTicketDetail(f.ui, *f.app, f.admin, f.ticketId);

  const auto& picker = f.ui.menusShown[0];
  for (std::size_t i = 0; i < workload.size(); ++i) {
    HELLHA_ASSERT(picker.items[i].hint ==
                  std::to_string(workload[i].activeTickets) + " open tickets");
  }
}

// Reassign: the current agent is shown but cannot be picked, and the cursor starts elsewhere.
HELLHA_TEST(assign_screen_reassigns_and_skips_the_current_agent) {
  Fixture f;
  HELLHA_ASSERT(f.app->ticketService.assign(f.admin, f.ticketId, f.userId("ali@hellha.local")));
  f.ui.detailAnswers.push_back({DetailResult::Kind::Key, 'a'});
  f.ui.menuAnswers.push_back(1);  // Ehab
  ui::showTicketDetail(f.ui, *f.app, f.admin, f.ticketId);

  const auto& picker = f.ui.menusShown[0];
  HELLHA_ASSERT(!picker.items[0].enabled);
  HELLHA_ASSERT(picker.items[0].hint.find("(current)") != std::string::npos);
  HELLHA_ASSERT(picker.selected == 1);
  HELLHA_ASSERT(f.ticket().assigneeId == f.userId("ehab@hellha.local"));
}

// Esc on the picker changes nothing.
HELLHA_TEST(assign_screen_esc_changes_nothing) {
  Fixture f;
  f.ui.detailAnswers.push_back({DetailResult::Kind::Key, 'a'});
  ui::showTicketDetail(f.ui, *f.app, f.admin, f.ticketId);

  HELLHA_ASSERT(f.ui.menusShown.size() == 1);
  HELLHA_ASSERT(!f.ticket().assigneeId);
  HELLHA_ASSERT(f.ui.detailsShown.size() == 2 && !f.ui.bannersSeen[2]);
}

// BR-05: no Assign on Resolved or Closed tickets; never for employees or agents.
HELLHA_TEST(assign_key_only_for_admin_on_open_or_in_progress) {
  Fixture f;
  f.app->tickets->updateStatus(f.ticketId, TicketStatus::Resolved, "2027-01-02T10:00:00Z");
  ui::showTicketDetail(f.ui, *f.app, f.admin, f.ticketId);
  HELLHA_ASSERT(!hasKey(f.ui.detailsShown.back(), 'a'));

  f.app->tickets->updateStatus(f.ticketId, TicketStatus::InProgress, "2027-01-02T10:00:00Z");
  ui::showTicketDetail(f.ui, *f.app, f.admin, f.ticketId);
  HELLHA_ASSERT(hasKey(f.ui.detailsShown.back(), 'a'));

  ui::showTicketDetail(f.ui, *f.app, f.employee, f.ticketId);
  HELLHA_ASSERT(!hasKey(f.ui.detailsShown.back(), 'a'));
}

// The workload list is admin only, like the rest of user management.
HELLHA_TEST(agent_workload_is_admin_only) {
  Fixture f;
  HELLHA_ASSERT(f.app->userService.listAgentWorkload(f.employee).error().code ==
                ErrorCode::PermissionDenied);
  const auto workload = f.app->userService.listAgentWorkload(f.admin).value();
  HELLHA_ASSERT(workload.size() == 2);
  for (const auto& w : workload) {
    HELLHA_ASSERT(w.agent.active && w.agent.role == domain::Role::SupportAgent);
    HELLHA_ASSERT(w.activeTickets == f.app->tickets->countActiveAssignedTo(w.agent.id));
  }
}
