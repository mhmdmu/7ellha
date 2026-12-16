#pragma once
// Minimal test runner pieces: no framework, no network dependency.
#include <stdexcept>
#include <string>
#include <vector>

namespace testfw {
struct Case {
  const char* name;
  void (*fn)();
};
inline std::vector<Case>& registry() {
  static std::vector<Case> r;
  return r;
}
struct Registrar {
  Registrar(const char* n, void (*f)()) { registry().push_back({n, f}); }
};
struct AssertionFailure : std::runtime_error {
  using std::runtime_error::runtime_error;
};
}  // namespace testfw

#define HELLHA_TEST(name)                                 \
  static void name();                                     \
  static testfw::Registrar registrar_##name(#name, name); \
  static void name()

#define HELLHA_ASSERT(cond)                                                                   \
  do {                                                                                        \
    if (!(cond))                                                                              \
      throw testfw::AssertionFailure(std::string(__FILE__) + ":" + std::to_string(__LINE__) + \
                                     ": " + #cond);                                           \
  } while (0)
