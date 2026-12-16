#pragma once
// The single selected UI (FTXUI or plain console menu) implements this. Services never include UI
// code.
namespace hellha::ui {
int run();  // returns the process exit code
}
