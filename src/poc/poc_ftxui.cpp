// FTXUI gate proof-of-concept (PRD §16). Build, run, then paste the printed "ENV:" line into
// README.md.
#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/dom/elements.hpp>
#include <iostream>
#include <string>
#include <vector>

static std::string os_name() {
#if defined(_WIN32)
  return "Windows";
#elif defined(__APPLE__)
  return "macOS";
#elif defined(__linux__)
  return "Linux";
#else
  return "Unknown OS";
#endif
}

static std::string compiler_name() {
#if defined(__clang__)
  return std::string("clang ") + __clang_version__;
#elif defined(__GNUC__)
  return std::string("gcc ") + __VERSION__;
#elif defined(_MSC_VER)
  return "MSVC " + std::to_string(_MSC_VER);
#else
  return "Unknown compiler";
#endif
}

int main() {
  using namespace ftxui;
#if defined(_MSVC_LANG)
  const long cxx = static_cast<long>(_MSVC_LANG);  // MSVC reports __cplusplus as 199711L by default
#else
  const long cxx = static_cast<long>(__cplusplus);
#endif
  const std::string env = os_name() + " | " + compiler_name() + " | C++ std " + std::to_string(cxx);

  auto screen = ScreenInteractive::Fullscreen();
  std::vector<std::string> roles{"Employee", "Support Agent", "Administrator"};
  int selected = 0;
  auto menu = Menu(&roles, &selected);
  auto quit = Button("Quit", screen.ExitLoopClosure());
  auto layout = Container::Vertical({menu, quit});
  auto view = Renderer(layout, [&] {
    return vbox({text("7ellha - FTXUI proof of concept") | bold | hcenter, separator(), text(env),
                 separator(), menu->Render() | frame, separator(), quit->Render() | hcenter}) |
           border | size(WIDTH, GREATER_THAN, 50) | center;
  });
  screen.Loop(view);
  std::cout << "ENV: " << env << "\n";  // copy this line into the README environment table
  return 0;
}
