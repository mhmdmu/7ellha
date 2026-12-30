// Role routing and home menus (SCR-01, SCR-03, SCR-04, SCR-05). Toolkit only, no backend code.
#include "hellha/ui/Navigation.hpp"

#include <string>

#include "hellha/domain/Enums.hpp"
#include "hellha/ui/TicketScreens.hpp"

namespace hellha::ui {

namespace {

// Placeholder for screens that later tickets add: replace the lambda with the screen call.
std::function<void()> notYet(Toolkit& ui, const std::string& label) {
  return [&ui, label] { ui.flash(Tone::Info, label + ": not available yet."); };
}

using View = service::TicketListView;

std::function<void()> list(Toolkit& ui, app::AppContext& app, const Session& session, View view) {
  return [&ui, &app, &session, view] { showTicketList(ui, app, session, view); };
}

std::function<void()> find(Toolkit& ui, app::AppContext& app, const Session& session) {
  return [&ui, &app, &session] { findTicketById(ui, app, session); };
}

void employeeHome(Toolkit& ui, app::AppContext& app, const Session& session) {
  runHomeMenu(ui, "Employee home", "",
              {{"Create ticket", "Report a new IT issue", notYet(ui, "Create ticket")},
               {"My tickets", "Track progress and comments", list(ui, app, session, View::Default)},
               {"Find ticket by ID", "e.g. HL-000012", find(ui, app, session)}});
}

void agentHome(Toolkit& ui, app::AppContext& app, const Session& session) {
  runHomeMenu(ui, "Support agent home", "",
              {{"My assigned tickets", "Work these", list(ui, app, session, View::Default)},
               {"Unassigned queue", "Read-only", list(ui, app, session, View::UnassignedQueue)},
               {"Find ticket by ID", "e.g. HL-000012", find(ui, app, session)}});
}

// TODO(dashboard ticket): fill MenuSpec::stats from app.dashboardService.counts(session) on every
// showing (BR-23, US-13).
void adminHome(Toolkit& ui, app::AppContext& app, const Session& session) {
  runHomeMenu(
      ui, "Administrator dashboard", "",
      {{"All tickets", "Assign, set priority, close", list(ui, app, session, View::Default)},
       {"Find ticket by ID", "e.g. HL-000012", find(ui, app, session)},
       {"Manage users", "Create, deactivate, reactivate", notYet(ui, "Manage users")}});
}

FormSpec loginForm() {
  FormSpec f;
  f.title = "Log in";
  f.subtitle = "Enter your work email and password";
  f.submitLabel = "Log in";
  f.width = 60;
  f.fields = {Field::text("email", "Email", 0, true, "name@company.com"),
              Field::password("password", "Password")};
  return f;
}

}  // namespace

void runHomeMenu(Toolkit& ui, const std::string& title, const std::string& subtitle,
                 const std::vector<HomeItem>& items) {
  MenuSpec spec;
  spec.title = title;
  spec.subtitle = subtitle;
  for (const auto& item : items) spec.items.push_back({item.label, item.hint});
  spec.items.push_back({"Log out"});
  const int logoutIndex = static_cast<int>(items.size());

  for (;;) {
    const auto choice = ui.menu(spec);
    if (!choice || *choice == logoutIndex) return;  // Esc = log out (SCR-03)
    items[static_cast<std::size_t>(*choice)].action();
    spec.selected = *choice;
  }
}

int runApp(Toolkit& ui, app::AppContext& app) {
  Session session;
  for (;;) {
    ui.setSession("");
    const bool loggedIn = ui.runForm(loginForm(), [&](const FormValues& v) {
      auto r = app.login(session, v.at("email"), v.at("password"));
      return r.ok() ? std::nullopt : std::optional<std::string>(r.error().message);
    });
    if (!loggedIn) return 0;  // Esc on the login screen quits (SCR-01)

    const auto actor = session.require();
    if (!actor.ok()) continue;  // defensive: login reported success without a session
    const Actor& a = actor.value();
    // "\xC2\xB7" = UTF-8 bytes of U+00B7 MIDDLE DOT, giving "employee_a · Employee" (SCR-03).
    ui.setSession(a.name + " \xC2\xB7 " + domain::displayName(a.role));
    ui.flash(Tone::Success, "Logged in.");

    switch (a.role) {
      case domain::Role::Employee:
        employeeHome(ui, app, session);
        break;
      case domain::Role::SupportAgent:
        agentHome(ui, app, session);
        break;
      case domain::Role::Administrator:
        adminHome(ui, app, session);
        break;
    }

    app.logout(session);
    ui.flash(Tone::Info, "Logged out.");
  }
}

}  // namespace hellha::ui
