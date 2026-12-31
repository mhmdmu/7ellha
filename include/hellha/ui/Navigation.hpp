#pragma once
// Login -> role home -> log out loop, and the one home-menu helper every role uses (NFR-01).
// Written only against Toolkit, so it runs the same on FTXUI, the console and tests/FakeToolkit.
#include <functional>
#include <string>
#include <vector>

#include "hellha/app/AppContext.hpp"
#include "hellha/ui/Toolkit.hpp"

namespace hellha::ui {

struct HomeItem {
  std::string label;
  std::string hint;
  std::function<void()> action;
};

// Shows `items` plus a final "Log out" item. Esc or "Log out" returns (the caller logs out).
// After an action the menu comes back with the cursor on the same item.
// `stats`, if given, is called before every showing to fill the stats strip (US-13).
void runHomeMenu(Toolkit& ui, const std::string& title, const std::string& subtitle,
                 const std::vector<HomeItem>& items,
                 const std::function<std::vector<Stat>()>& stats = {});

// Login form until Esc (= quit); each successful login goes to the role's home (US-01), and
// leaving the home logs out and returns to the login form (FR-21). Returns the exit code.
int runApp(Toolkit& ui, app::AppContext& app);

}  // namespace hellha::ui
