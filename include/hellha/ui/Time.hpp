#pragma once
// How screens show the stored UTC timestamps (BR-27). Never converts to local time.
#include <string>

#include "hellha/core/Clock.hpp"

namespace hellha::ui {

// "2027-01-02T09:30:00Z" -> "2027-01-02 09:30 UTC"
inline std::string displayTime(const Timestamp& t) {
  if (t.size() < 16) return t;
  return t.substr(0, 10) + " " + t.substr(11, 5) + " UTC";
}

}  // namespace hellha::ui
