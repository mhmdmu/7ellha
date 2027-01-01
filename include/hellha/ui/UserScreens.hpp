#pragma once
// SCR-17 Users and SCR-18 Create user (administrator only; the service enforces it).
#include "hellha/app/AppContext.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/ui/Toolkit.hpp"

namespace hellha::ui {

// SCR-17: every account, active or not. Hotkeys: n new user, d deactivate, r reactivate.
void showUserList(Toolkit& ui, app::AppContext& app, const Session& session);

// SCR-18: the create-user form. Returns true when an account was created, false on Esc.
bool createUserScreen(Toolkit& ui, app::AppContext& app, const Session& session);

}  // namespace hellha::ui