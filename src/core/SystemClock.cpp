#include <ctime>

#include "hellha/core/Clock.hpp"

namespace hellha {

Timestamp formatUtc(std::time_t secondsSinceEpoch) {
  std::tm utc{};
#ifdef _WIN32
  gmtime_s(&utc, &secondsSinceEpoch);
#else
  gmtime_r(&secondsSinceEpoch, &utc);
#endif
  char buffer[32];
  std::strftime(buffer, sizeof buffer, "%Y-%m-%dT%H:%M:%SZ", &utc);
  return buffer;
}

Timestamp SystemClock::nowUtc() const { return formatUtc(std::time(nullptr)); }

}  // namespace hellha
