// HLH-50: SystemClock gives the real UTC time as ISO-8601 text (BR-27).
#include <cctype>
#include <ctime>
#include <string>

#include "TestFramework.hpp"
#include "hellha/app/AppContext.hpp"
#include "hellha/core/Clock.hpp"

using namespace hellha;

namespace {

// "YYYY-MM-DDTHH:MM:SSZ"
bool looksLikeUtc(const std::string& t) {
  const std::string shape = "dddd-dd-ddTdd:dd:ddZ";
  if (t.size() != shape.size()) return false;
  for (std::size_t i = 0; i < t.size(); ++i) {
    const bool ok =
        shape[i] == 'd' ? std::isdigit(static_cast<unsigned char>(t[i])) != 0 : t[i] == shape[i];
    if (!ok) return false;
  }
  return true;
}

}  // namespace

// Known instants, including the epoch and a leap day.
HELLHA_TEST(clock_format_utc_known_values) {
  HELLHA_ASSERT(formatUtc(0) == "1970-01-01T00:00:00Z");
  HELLHA_ASSERT(formatUtc(951782400) == "2000-02-29T00:00:00Z");
  HELLHA_ASSERT(formatUtc(1700000000) == "2023-11-14T22:13:20Z");
}

// The system clock reads the current time: its answer falls between two readings taken around it.
// ISO-8601 UTC text sorts in time order, so plain string comparison works.
HELLHA_TEST(clock_system_clock_returns_current_utc_time) {
  SystemClock clock;
  const auto before = formatUtc(std::time(nullptr));
  const auto now = clock.nowUtc();
  const auto after = formatUtc(std::time(nullptr));
  HELLHA_ASSERT(looksLikeUtc(now));
  HELLHA_ASSERT(before <= now && now <= after);
}

// The application stamps new records with the real time, not a fixed placeholder.
HELLHA_TEST(clock_app_uses_system_clock) {
  auto app = app::makeAppContext(":memory:");
  const auto before = formatUtc(std::time(nullptr));
  const auto now = app->clock->nowUtc();
  const auto after = formatUtc(std::time(nullptr));
  HELLHA_ASSERT(before <= now && now <= after);
}
