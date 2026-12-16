// Usage: hellha_service_tests [--case <name>]   (no --case runs every registered case)
#include <cstring>
#include <iostream>

#include "TestFramework.hpp"

int main(int argc, char** argv) {
  const char* only = nullptr;
  for (int i = 1; i + 1 < argc; ++i)
    if (std::strcmp(argv[i], "--case") == 0) only = argv[i + 1];

  int run = 0, failed = 0;
  for (const auto& c : testfw::registry()) {
    if (only && std::strcmp(only, c.name) != 0) continue;
    ++run;
    try {
      c.fn();
      std::cout << "[PASS] " << c.name << "\n";
    } catch (const std::exception& e) {
      ++failed;
      std::cout << "[FAIL] " << c.name << " -> " << e.what() << "\n";
    }
  }
  if (only && run == 0) {
    std::cout << "No such case: " << only << "\n";
    return 2;
  }
  std::cout << run - failed << "/" << run << " passed\n";
  return failed == 0 ? 0 : 1;
}
