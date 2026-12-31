// HLH-33 / US-13: admin dashboard counts (FR-19, BR-23), through the service and the admin home.
#include <string>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "hellha/app/AppContext.hpp"
#include "hellha/app/SeedData.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/DashboardService.hpp"
#include "hellha/service/TicketService.hpp"
#include "hellha/ui/Navigation.hpp"

using namespace hellha;
using testfw::FakeToolkit;

namespace {

Session login(long long id, domain::Role role) {
  Session session;
  session.start({id, "n", "e", role});
  return session;
}

// Users: employee (1), agent (2), admin (3). Tickets go through the real TicketService.
struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users{database};
  db::SqliteTicketRepository tickets{database};
  db::SqliteHistoryRepository history{database};
  db::SqliteTransactionRunner tx{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::TicketService ticketService{tickets, users, history, tx, clock};
  service::DashboardService service{tickets};
  Session employee = login(1, domain::Role::Employee);
  Session agent = login(2, domain::Role::SupportAgent);
  Session admin = login(3, domain::Role::Administrator);

  Fixture() {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    database.exec(
        "INSERT INTO users(name,email,password_hash,salt,role,created_at) VALUES"
        "('E','e@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('G','g@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('X','x@example.com','h','s','Administrator','2027-01-01T08:00:00Z');");
  }

  long long create() { return ticketService.create(employee, {"t", "d", "c"}).value().id; }
};

std::string stat(const ui::MenuSpec& m, const std::string& label) {
  for (const auto& s : m.stats)
    if (s.label == label) return s.value;
  return "missing";
}

}  // namespace

// FR-19, BR-23: status counts cover all tickets; Critical counts non-Closed only
HELLHA_TEST(dashboard_counts_follow_stored_tickets) {
  Fixture f;
  auto empty = f.service.counts(f.admin).value();
  HELLHA_ASSERT(empty.open == 0 && empty.closed == 0 && empty.criticalNotClosed == 0);

  const long long a = f.create();
  const long long b = f.create();
  f.create();
  // TicketService::setPriority is not built yet, so set Critical in storage directly.
  f.tickets.updatePriority(a, domain::Priority::Critical, "2027-01-02T09:31:00Z");
  f.tickets.updatePriority(b, domain::Priority::Critical, "2027-01-02T09:31:00Z");
  f.ticketService.assign(f.admin, b, 2).value();
  f.ticketService.changeStatus(f.agent, b, domain::TicketStatus::InProgress).value();

  auto c = f.service.counts(f.admin).value();
  HELLHA_ASSERT(c.open == 2 && c.inProgress == 1 && c.resolved == 0 && c.closed == 0);
  HELLHA_ASSERT(c.criticalNotClosed == 2);

  // US-13: a successful change shows on the next call (no caching).
  f.ticketService.changeStatus(f.agent, b, domain::TicketStatus::Resolved).value();
  f.ticketService.changeStatus(f.admin, b, domain::TicketStatus::Closed).value();
  c = f.service.counts(f.admin).value();
  HELLHA_ASSERT(c.open == 2 && c.inProgress == 0 && c.resolved == 0 && c.closed == 1);
  HELLHA_ASSERT(c.criticalNotClosed == 1);  // the Closed Critical ticket drops out (BR-23)
}

// FR-19: administrators only; no session is rejected too (BR-32)
HELLHA_TEST(dashboard_counts_admin_only) {
  Fixture f;
  HELLHA_ASSERT(f.service.counts(f.employee).error().code == ErrorCode::PermissionDenied);
  HELLHA_ASSERT(f.service.counts(f.agent).error().code == ErrorCode::PermissionDenied);
  Session none;
  HELLHA_ASSERT(f.service.counts(none).error().code == ErrorCode::NotAuthenticated);
}

// US-13, SCR-04: the admin home shows the five cards, and closing a ticket from the menu
// updates them when the home menu comes back.
HELLHA_TEST(dashboard_admin_home_refreshes_after_change) {
  auto app = app::makeAppContext(":memory:");
  const Session admin = login(1, domain::Role::Administrator);
  const auto before = app->dashboardService.counts(admin).value();
  HELLHA_ASSERT(before.resolved > 0);

  // Row of the first Resolved ticket in the admin's list (newest first).
  const auto all = app->ticketService.list(admin, service::TicketListView::Default, {}).value();
  int row = 0;
  while (all[static_cast<std::size_t>(row)].status != domain::TicketStatus::Resolved) ++row;

  FakeToolkit ui;
  ui.formAnswers.push_back(
      ui::FormValues{{"email", "mohammad@hellha.local"}, {"password", app::kDemoPassword}});
  ui.menuAnswers.push_back(0);  // All tickets
  ui.tableAnswers.push_back({ui::TableResult::Kind::Open, row, 0});
  ui.detailAnswers.push_back({ui::DetailResult::Kind::Key, 's'});  // Mark Closed
  ui.confirmAnswers.push_back(true);
  HELLHA_ASSERT(ui::runApp(ui, *app) == 0);  // then Esc everywhere: back, back, log out, quit

  HELLHA_ASSERT(ui.menusShown.size() == 2);
  const auto& first = ui.menusShown[0];
  const auto& second = ui.menusShown[1];
  HELLHA_ASSERT(first.stats.size() == 5);
  HELLHA_ASSERT(stat(first, "Open") == std::to_string(before.open));
  HELLHA_ASSERT(stat(first, "In Progress") == std::to_string(before.inProgress));
  HELLHA_ASSERT(stat(first, "Resolved") == std::to_string(before.resolved));
  HELLHA_ASSERT(stat(first, "Closed") == std::to_string(before.closed));
  HELLHA_ASSERT(stat(first, "! Critical") == std::to_string(before.criticalNotClosed));
  HELLHA_ASSERT(first.stats[4].note == "not closed");

  HELLHA_ASSERT(stat(second, "Resolved") == std::to_string(before.resolved - 1));
  HELLHA_ASSERT(stat(second, "Closed") == std::to_string(before.closed + 1));
  HELLHA_ASSERT(stat(second, "Open") == std::to_string(before.open));
}

// Other roles' home menus have no stats strip.
HELLHA_TEST(dashboard_strip_only_on_admin_home) {
  for (const char* email : {"reham@hellha.local", "ali@hellha.local"}) {
    FakeToolkit ui;
    auto app = app::makeAppContext(":memory:");
    ui.formAnswers.push_back(ui::FormValues{{"email", email}, {"password", app::kDemoPassword}});
    HELLHA_ASSERT(ui::runApp(ui, *app) == 0);
    HELLHA_ASSERT(ui.menusShown.size() == 1 && ui.menusShown[0].stats.empty());
  }
}
