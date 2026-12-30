// Login -> role home -> log out, driven end to end through FakeToolkit (no terminal).
// Uses the real composition root on a fresh in-memory database.
#include <string>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "hellha/app/AppContext.hpp"
#include "hellha/ui/Navigation.hpp"

using namespace hellha;
using namespace hellha::ui;
using testfw::FakeToolkit;

namespace {
const char* const kPassword = "demo1234";  // placeholder demo accounts (src/app/Placeholders.hpp)

FormValues creds(const std::string& email, const std::string& password = kPassword) {
  return FormValues{{"email", email}, {"password", password}};
}

std::vector<std::string> labels(const MenuSpec& m) {
  std::vector<std::string> out;
  for (const auto& i : m.items) out.push_back(i.label);
  return out;
}

// Logs in once, presses Esc on the home menu, then Esc on the login form (quit).
FakeToolkit loginAndLeave(const std::string& email) {
  FakeToolkit ui;
  auto app = app::makeAppContext(":memory:");
  ui.formAnswers.push_back(creds(email));
  HELLHA_ASSERT(runApp(ui, *app) == 0);
  return ui;
}

void assertHome(const FakeToolkit& ui, const std::string& title,
                const std::vector<std::string>& items, const std::string& sessionLabel) {
  HELLHA_ASSERT(ui.menusShown.size() == 1);
  HELLHA_ASSERT(ui.menusShown[0].title == title);
  HELLHA_ASSERT(labels(ui.menusShown[0]) == items);
  // Screen order: login form, home menu, login form again.
  HELLHA_ASSERT(ui.sessionsSeen.size() == 3);
  HELLHA_ASSERT(ui.sessionsSeen[1] == sessionLabel);
  HELLHA_ASSERT(ui.bannersSeen[1] && ui.bannersSeen[1]->tone == Tone::Success);
}
}  // namespace

// FR-01, FR-03, US-01, TC-01
HELLHA_TEST(nav_employee_login_reaches_employee_home) {
  auto ui = loginAndLeave("employee_a@hellha.local");
  assertHome(ui, "Employee home", {"Create ticket", "My tickets", "Find ticket by ID", "Log out"},
             "employee_a \xC2\xB7 Employee");
}

// FR-01, FR-03, US-01, TC-01
HELLHA_TEST(nav_agent_login_reaches_agent_home) {
  auto ui = loginAndLeave("agent_demo@hellha.local");
  assertHome(ui, "Support agent home",
             {"My assigned tickets", "Unassigned queue", "Find ticket by ID", "Log out"},
             "agent_demo \xC2\xB7 Support Agent");
}

// FR-01, FR-03, US-01, TC-01
HELLHA_TEST(nav_admin_login_reaches_admin_dashboard) {
  auto ui = loginAndLeave("admin_demo@hellha.local");
  assertHome(ui, "Administrator dashboard",
             {"All tickets", "Find ticket by ID", "Manage users", "Log out"},
             "admin_demo \xC2\xB7 Administrator");
}

// BR-33: email is trimmed and case-insensitive at login
HELLHA_TEST(nav_login_email_is_normalized) {
  auto ui = loginAndLeave("  Employee_A@HellHa.Local ");
  HELLHA_ASSERT(ui.menusShown.size() == 1 && ui.menusShown[0].title == "Employee home");
}

// FR-02, BR-19: wrong password, unknown email and deactivated account look identical; no session
HELLHA_TEST(nav_invalid_login_shows_generic_error_and_no_session) {
  FakeToolkit ui;
  auto app = app::makeAppContext(":memory:");
  ui.formAnswers.push_back(creds("employee_a@hellha.local", "wrong-password"));
  ui.formAnswers.push_back(creds("nobody@hellha.local"));
  ui.formAnswers.push_back(creds("agent_inactive@hellha.local"));
  HELLHA_ASSERT(runApp(ui, *app) == 0);

  HELLHA_ASSERT(ui.menusShown.empty());  // never reached a home
  HELLHA_ASSERT(ui.formsShown.size() == 4);
  for (int i = 1; i <= 3; ++i) {
    HELLHA_ASSERT(ui.formsShown[i].error == "Invalid email or password.");
    HELLHA_ASSERT(ui.formsShown[i].fields[1].value.empty());  // password cleared
    HELLHA_ASSERT(ui.sessionsSeen[i].empty());
  }
}

// FR-21, US-14: Esc and "Log out" both clear the session and return to the login form
HELLHA_TEST(nav_esc_and_log_out_return_to_login) {
  FakeToolkit ui;
  auto app = app::makeAppContext(":memory:");
  ui.formAnswers.push_back(creds("employee_a@hellha.local"));
  ui.formAnswers.push_back(creds("admin_demo@hellha.local"));
  ui.menuAnswers.push_back(std::nullopt);  // Esc on employee home
  ui.menuAnswers.push_back(3);             // "Log out" on admin home
  HELLHA_ASSERT(runApp(ui, *app) == 0);

  // login, employee home, login, admin home, login
  HELLHA_ASSERT(ui.formsShown.size() == 3 && ui.menusShown.size() == 2);
  HELLHA_ASSERT(ui.menusShown[1].title == "Administrator dashboard");
  for (std::size_t i : {std::size_t{2}, std::size_t{4}}) {
    HELLHA_ASSERT(ui.sessionsSeen[i].empty());
    HELLHA_ASSERT(ui.bannersSeen[i] && ui.bannersSeen[i]->tone == Tone::Info);
    HELLHA_ASSERT(ui.bannersSeen[i]->text == "Logged out.");
  }
}

// NFR-01: an action returns to the same menu with the cursor on the chosen item and feedback shown
HELLHA_TEST(nav_unbuilt_item_flashes_info_and_returns_to_same_item) {
  FakeToolkit ui;
  auto app = app::makeAppContext(":memory:");
  ui.formAnswers.push_back(creds("agent_demo@hellha.local"));
  ui.menuAnswers.push_back(2);  // Find ticket by ID (not built yet)
  HELLHA_ASSERT(runApp(ui, *app) == 0);

  HELLHA_ASSERT(ui.menusShown.size() == 2);
  HELLHA_ASSERT(ui.menusShown[0].selected == 0);
  HELLHA_ASSERT(ui.menusShown[1].selected == 2);
  HELLHA_ASSERT(ui.menusShown[1].title == "Support agent home");
  const auto& banner = ui.bannersSeen[2];
  HELLHA_ASSERT(banner && banner->tone == Tone::Info);
  HELLHA_ASSERT(banner->text.find("Find ticket by ID") != std::string::npos);
}

// NFR-01: every home is built by the same helper, so "Log out" is always the last item
HELLHA_TEST(nav_home_menu_helper_appends_log_out_and_esc_leaves) {
  FakeToolkit ui;
  int ran = 0;
  ui.menuAnswers.push_back(0);
  ui.menuAnswers.push_back(1);  // "Log out"
  runHomeMenu(ui, "Test home", "sub", {{"Do it", "hint", [&] { ++ran; }}});
  HELLHA_ASSERT(ran == 1);
  HELLHA_ASSERT(ui.menusShown.size() == 2);
  HELLHA_ASSERT(labels(ui.menusShown[0]) == (std::vector<std::string>{"Do it", "Log out"}));
  HELLHA_ASSERT(ui.menusShown[0].items[0].hint == "hint");
}
