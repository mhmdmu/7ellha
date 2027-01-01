// Admin user screens: SCR-17 Users and SCR-18 Create user (US-02, FR-04).
// Toolkit and services only: every rule (BR-15 to BR-20, BR-33) lives in UserService.
#include "hellha/ui/UserScreens.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "hellha/domain/Enums.hpp"
#include "hellha/domain/User.hpp"
#include "hellha/service/UserService.hpp"
#include "hellha/ui/Time.hpp"

namespace hellha::ui {

namespace {

using domain::Role;

std::optional<Role> roleFromDisplayName(const std::string& text) {
  for (const Role role : domain::kAllRoles) {
    if (text == domain::displayName(role)) return role;
  }
  return std::nullopt;
}

// The word is always in the text, colour is only a second channel (NFR-09).
Cell accountCell(bool active) {
  return active ? Cell("Active", Emphasis::Good) : Cell("Deactivated", Emphasis::Muted);
}

void deactivateAccount(Toolkit& ui, app::AppContext& app, const Session& session,
                       const domain::User& user) {
  if (!user.active) {
    ui.flash(Tone::Info, user.email + " is already deactivated.");
    return;
  }

  ConfirmSpec confirm;
  confirm.title = "Deactivate account";
  confirm.message = "Deactivate " + user.email +
                    "? This account will no longer be able to log in. You can reactivate it later.";
  confirm.yesLabel = "Deactivate";
  if (!ui.confirm(confirm)) return;

  const auto result = app.userService.deactivate(session, user.id);
  if (result) {
    ui.flash(Tone::Success, user.email + " was deactivated.");
  } else {
    ui.flash(Tone::Error, result.error().message);  // BR-15, BR-16
  }
}

void reactivateAccount(Toolkit& ui, app::AppContext& app, const Session& session,
                       const domain::User& user) {
  if (user.active) {
    ui.flash(Tone::Info, user.email + " is already active.");
    return;
  }

  const auto result = app.userService.reactivate(session, user.id);
  if (result) {
    ui.flash(Tone::Success, user.email + " was reactivated.");  // keeps its role (BR-19)
  } else {
    ui.flash(Tone::Error, result.error().message);
  }
}

}  // namespace

bool createUserScreen(Toolkit& ui, app::AppContext& app, const Session& session) {
  std::vector<std::string> roles;
  for (const Role role : domain::kAllRoles) roles.push_back(domain::displayName(role));

  FormSpec form;
  form.title = "Create user";
  form.subtitle = "Role is fixed after creation";
  form.submitLabel = "Create user";
  form.fields = {Field::text("name", "Name", 0, true, "Full name"),
                 Field::text("email", "Email", 0, true, "name@company.com"),
                 Field::choice("role", "Role", roles, domain::displayName(Role::Employee), true),
                 Field::password("password", "Initial password", true, "At least 8 characters")};

  std::string createdEmail;
  const bool created = ui.runForm(form, [&](const FormValues& v) -> std::optional<std::string> {
    const auto role = roleFromDisplayName(v.at("role"));
    if (!role) return std::string("Choose a role.");

    service::NewUserRequest request;
    request.name = v.at("name");
    request.email = v.at("email");
    request.role = *role;
    request.password = v.at("password");

    const auto result = app.userService.createUser(session, request);
    if (!result) return result.error().message;
    createdEmail = result.value().email;
    return std::nullopt;
  });
  if (created) ui.flash(Tone::Success, "User " + createdEmail + " was created.");
  return created;
}

void showUserList(Toolkit& ui, app::AppContext& app, const Session& session) {
  int selected = 0;

  for (;;) {
    // Reload every time: accounts change after each action.
    const auto users = app.userService.listUsers(session);
    if (!users) {
      ui.flash(Tone::Error, users.error().message);
      return;
    }
    const auto& all = users.value();

    TableSpec table;
    table.title = "Users";
    table.subtitle = std::to_string(all.size()) + " accounts";
    table.columns = {
        {"Name", 16}, {"Email", 0}, {"Role", 15}, {"Account", 12}, {"Created (UTC)", 22}};
    for (const auto& user : all) {
      table.rows.push_back({user.name, user.email, domain::displayName(user.role),
                            accountCell(user.active), displayTime(user.createdAt)});
    }
    table.hotkeys = {{'n', "New user"}, {'d', "Deactivate"}, {'r', "Reactivate"}};
    table.emptyMessage = "There are no accounts.";
    table.openable = false;  // the design has no user detail screen
    table.selected = std::max(0, std::min(selected, static_cast<int>(table.rows.size()) - 1));

    const auto result = ui.table(table);
    if (result.kind == TableResult::Kind::Back) return;
    if (result.row >= 0) selected = result.row;           // keep the cursor where the admin left it
    if (result.kind != TableResult::Kind::Key) continue;  // not openable, so no Open comes back

    if (result.key == 'n') {
      if (createUserScreen(ui, app, session)) selected = static_cast<int>(all.size());  // new row
      continue;
    }

    if (result.row < 0 || result.row >= static_cast<int>(all.size())) continue;
    const auto& user = all[static_cast<std::size_t>(result.row)];
    if (result.key == 'd') deactivateAccount(ui, app, session, user);
    if (result.key == 'r') reactivateAccount(ui, app, session, user);
  }
}

}  // namespace hellha::ui
