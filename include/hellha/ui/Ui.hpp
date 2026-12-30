#pragma once
// The single selected UI (FTXUI or plain console menu) implements this. Services never include UI
// code.
namespace hellha::ui {
// Returns the process exit code. resetDemo: delete the database first, so it is recreated and
// seeded from SeedData (hellha --reset-demo).
int run(bool resetDemo = false);
}  // namespace hellha::ui
