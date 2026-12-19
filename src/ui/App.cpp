// Application UI entry point, shared by both backends (selected at build time).
// Builds the toolkit and the composition root, then hands over to the navigation loop.
#include <iostream>

#include "hellha/app/AppContext.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/ui/Navigation.hpp"
#include "hellha/ui/Toolkit.hpp"
#include "hellha/ui/Ui.hpp"

namespace hellha::ui {

int run() {
  try {
    auto ui = makeToolkit();
    auto app = app::makeAppContext("hellha.db");
    return runApp(*ui, *app);
  } catch (const StorageError&) {  // NFR-03: no crash, no SQL text for the user
    std::cerr << "7ellha could not open its database. Please try again.\n";
    return 1;
  }
}

}  // namespace hellha::ui
