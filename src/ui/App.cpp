// Application UI entry point, shared by both backends (selected at build time).
// Builds the toolkit and the composition root, then hands over to the navigation loop.
#include <cstdio>
#include <iostream>
#include <string>

#include "hellha/app/AppContext.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/ui/Navigation.hpp"
#include "hellha/ui/Toolkit.hpp"
#include "hellha/ui/Ui.hpp"

namespace hellha::ui {

namespace {

constexpr const char* kDbPath = "hellha.db";

// Removes the database and SQLite's side files; missing files are fine.
void removeDatabase() {
  for (const char* suffix : {"", "-journal", "-wal", "-shm"}) {
    std::remove((std::string(kDbPath) + suffix).c_str());
  }
}

}  // namespace

int run(bool resetDemo) {
  try {
    if (resetDemo) removeDatabase();
    auto app = app::makeAppContext(kDbPath);  // seeds an empty database (BR-21)
    if (resetDemo) std::cerr << "Demo data reset.\n";
    auto ui = makeToolkit();
    return runApp(*ui, *app);
  } catch (const StorageError&) {  // NFR-03: no crash, no SQL text for the user
    std::cerr << "7ellha could not open its database. Please try again.\n";
    return 1;
  }
}

}  // namespace hellha::ui
