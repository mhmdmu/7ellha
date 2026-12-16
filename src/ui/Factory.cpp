#include "hellha/ui/Toolkit.hpp"

#ifdef HELLHA_UI_FTXUI
#include "tui/FtxuiToolkit.hpp"
#else
#include <iostream>

#include "console/ConsoleToolkit.hpp"
#endif

namespace hellha::ui {

std::unique_ptr<Toolkit> makeToolkit() {
#ifdef HELLHA_UI_FTXUI
  return std::make_unique<FtxuiToolkit>();
#else
  return std::make_unique<ConsoleToolkit>(std::cin, std::cout);
#endif
}

}  // namespace hellha::ui
