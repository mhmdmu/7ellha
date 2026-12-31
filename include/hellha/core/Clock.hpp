#pragma once
// All time goes through Clock so SeedData and tests are deterministic (BR-21, BR-27).
// Timestamps are UTC ISO-8601 text, e.g. "2027-01-02T09:30:00Z". Never convert to local time.
#include <ctime>
#include <string>
#include <utility>

namespace hellha {

using Timestamp = std::string;

class Clock {
 public:
  virtual ~Clock() = default;
  virtual Timestamp nowUtc() const = 0;
};

// For tests and SeedData: always returns the time you set.
class FixedClock final : public Clock {
 public:
  explicit FixedClock(Timestamp t) : now_(std::move(t)) {}
  void set(Timestamp t) { now_ = std::move(t); }
  Timestamp nowUtc() const override { return now_; }

 private:
  Timestamp now_;
};

// Formats seconds since the Unix epoch as UTC ISO-8601 text, e.g. "2023-11-14T22:13:20Z".
Timestamp formatUtc(std::time_t secondsSinceEpoch);

// The real clock the application uses: the current UTC time, to the second.
class SystemClock final : public Clock {
 public:
  Timestamp nowUtc() const override;
};

}  // namespace hellha
