// SCR-17 Users and SCR-18 Create user, driven through FakeToolkit on the seeded demo database.
// Seed order (PRD Section 17): 0 Mohammad (admin), 1 Ali (agent with open tickets), 2 Ehab (agent),
// 3 Ahmed (agent, deactivated), 4 Reham (employee), 5 Habiba (employee).
#include <optional>
#include <string>
#include <vector>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "hellha/app/AppContext.hpp"
#include "hellha/app/SeedData.hpp"
#include "hellha/ui/UserScreens.hpp"

using namespace hellha;
using namespace hellha::ui;
using testfw::FakeToolkit;

namespace {

struct Fixture {
  decltype(app::makeAppContext(":memory:")) app = app::makeAppContext(":memory:");
  Session session;
  FakeToolkit ui;

  Fixture() { static_cast<void>(app->login(session, "mohammad@hellha.local", app::kDemoPassword)); }

  std::optional<domain::User> find(const std::string& email) {
    const auto all = app->userService.listUsers(session);
    if (all.ok()) {
      for (const auto& user : all.value()) {
        if (user.email == email) return user;
      }
    }
    return std::nullopt;
  }
};

// The admin presses a table hotkey on a row.
TableResult press(char key, int row) {
  TableResult result;
  result.kind = TableResult::Kind::Key;
  result.row = row;
  result.key = key;
  return result;
}

FormValues newUser(const std::string& name, const std::string& email, const std::string& role,
                   const std::string& password) {
  return FormValues{{"name", name}, {"email", email}, {"role", role}, {"password", password}};
}

}  // namespace

// SCR-17: every account is listed, active or not.
HELLHA_TEST(users_table_lists_every_account) {
  Fixture f;
  showUserList(f.ui, *f.app, f.session);

  HELLHA_ASSERT(f.ui.tablesShown.size() == 1);
  const auto& table = f.ui.tablesShown[0];
  HELLHA_ASSERT(table.title == "Users");
  HELLHA_ASSERT(table.subtitle == "6 accounts");
  HELLHA_ASSERT(table.columns.size() == 4);
  HELLHA_ASSERT(table.rows.size() == 6);
  HELLHA_ASSERT(table.hotkeys.size() == 3);
}

// SCR-18 (BR-17, BR-18, BR-33): the form creates the account and the list shows it.
HELLHA_TEST(create_user_form_creates_the_account_and_returns_to_the_list) {
  Fixture f;
  f.ui.tableAnswers.push_back(press('n', 0));
  f.ui.formAnswers.push_back(
      newUser("New Person", "  New.Person@Hellha.Local ", "Support Agent", "password123"));
  showUserList(f.ui, *f.app, f.session);

  HELLHA_ASSERT(f.ui.formsShown.size() == 1);
  HELLHA_ASSERT(f.ui.formsShown[0].subtitle == "Role is fixed after creation");
  HELLHA_ASSERT(f.ui.tablesShown.size() == 2);
  HELLHA_ASSERT(f.ui.tablesShown[1].subtitle == "7 accounts");
  // Screens shown: table, form, table.
  HELLHA_ASSERT(f.ui.bannersSeen[2] && f.ui.bannersSeen[2]->tone == Tone::Success);

  const auto created = f.find("new.person@hellha.local");
  HELLHA_ASSERT(created && created->role == domain::Role::SupportAgent && created->active);
}

// SCR-18: service errors appear on the form, the input is kept and the password is cleared.
HELLHA_TEST(create_user_form_shows_service_errors_and_keeps_the_input) {
  Fixture f;
  f.ui.tableAnswers.push_back(press('n', 0));
  // Duplicate email. The second showing of the form gets no answer, which means Esc.
  f.ui.formAnswers.push_back(newUser("Copy", "reham@hellha.local", "Employee", "password123"));
  showUserList(f.ui, *f.app, f.session);

  HELLHA_ASSERT(f.ui.formsShown.size() == 2);
  const auto& again = f.ui.formsShown[1];
  HELLHA_ASSERT(!again.error.empty());
  HELLHA_ASSERT(again.fields[1].value == "reham@hellha.local");
  HELLHA_ASSERT(again.fields[3].value.empty());  // password cleared
  HELLHA_ASSERT(f.ui.tablesShown.back().subtitle == "6 accounts");
}

// US-02: deactivating asks first, then deactivates.
HELLHA_TEST(deactivate_asks_for_confirmation_then_deactivates) {
  Fixture f;
  f.ui.tableAnswers.push_back(press('d', 2));  // Ehab
  f.ui.confirmAnswers.push_back(true);
  showUserList(f.ui, *f.app, f.session);

  HELLHA_ASSERT(f.ui.confirmsShown.size() == 1);
  HELLHA_ASSERT(f.ui.confirmsShown[0].message.find("ehab@hellha.local") != std::string::npos);
  const auto ehab = f.find("ehab@hellha.local");
  HELLHA_ASSERT(ehab && !ehab->active);
  // Screens shown: table, confirm, table.
  HELLHA_ASSERT(f.ui.bannersSeen[2] && f.ui.bannersSeen[2]->tone == Tone::Success);
}

HELLHA_TEST(deactivate_declined_changes_nothing) {
  Fixture f;
  f.ui.tableAnswers.push_back(press('d', 2));  // Ehab
  f.ui.confirmAnswers.push_back(false);
  showUserList(f.ui, *f.app, f.session);

  const auto ehab = f.find("ehab@hellha.local");
  HELLHA_ASSERT(ehab && ehab->active);
  HELLHA_ASSERT(!f.ui.bannersSeen[2]);  // no message after "No"
}

// BR-15 and BR-16: the service refuses, and the screen shows its message.
HELLHA_TEST(deactivate_shows_the_service_error) {
  Fixture f;
  f.ui.tableAnswers.push_back(press('d', 0));  // the admin's own account
  f.ui.tableAnswers.push_back(press('d', 1));  // Ali still has open tickets
  f.ui.confirmAnswers.push_back(true);
  f.ui.confirmAnswers.push_back(true);
  showUserList(f.ui, *f.app, f.session);

  // Screens shown: table, confirm, table, confirm, table.
  HELLHA_ASSERT(f.ui.bannersSeen[2] && f.ui.bannersSeen[2]->tone == Tone::Error);
  HELLHA_ASSERT(f.ui.bannersSeen[4] && f.ui.bannersSeen[4]->tone == Tone::Error);
  const auto admin = f.find("mohammad@hellha.local");
  const auto ali = f.find("ali@hellha.local");
  HELLHA_ASSERT(admin && admin->active);
  HELLHA_ASSERT(ali && ali->active);
}

// A deactivated account cannot be deactivated again; nothing is asked.
HELLHA_TEST(deactivate_on_a_deactivated_account_only_says_so) {
  Fixture f;
  f.ui.tableAnswers.push_back(press('d', 3));  // Ahmed
  showUserList(f.ui, *f.app, f.session);

  HELLHA_ASSERT(f.ui.confirmsShown.empty());
  HELLHA_ASSERT(f.ui.bannersSeen[1] && f.ui.bannersSeen[1]->tone == Tone::Info);
}

// BR-19: reactivating needs no confirmation and keeps the original role.
HELLHA_TEST(reactivate_brings_back_a_deactivated_account) {
  Fixture f;
  f.ui.tableAnswers.push_back(press('r', 3));  // Ahmed
  showUserList(f.ui, *f.app, f.session);

  HELLHA_ASSERT(f.ui.confirmsShown.empty());
  const auto ahmed = f.find("ahmed@hellha.local");
  HELLHA_ASSERT(ahmed && ahmed->active && ahmed->role == domain::Role::SupportAgent);
  // Screens shown: table, table.
  HELLHA_ASSERT(f.ui.bannersSeen[1] && f.ui.bannersSeen[1]->tone == Tone::Success);
}

// Enter does nothing (no detail screen), but the cursor stays on the row.
HELLHA_TEST(enter_on_a_row_keeps_the_cursor_there) {
  Fixture f;
  f.ui.tableAnswers.push_back({TableResult::Kind::Open, 4, 0});  // Reham
  showUserList(f.ui, *f.app, f.session);

  HELLHA_ASSERT(f.ui.tablesShown.size() == 2);
  HELLHA_ASSERT(f.ui.tablesShown[1].selected == 4);
}
