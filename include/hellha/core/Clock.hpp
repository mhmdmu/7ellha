#pragma once
// All time goes through Clock so SeedData and tests are deterministic (BR-21, BR-27).
// Timestamps are UTC ISO-8601 text, e.g. "2027-01-02T09:30:00Z". Never convert to local time.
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

// TODO(owner: Mohammad): SystemClock (reads the real UTC time) lands with the first service that
// needs it. It is deliberately not part of this PR: it needs a portable gmtime and a test.

}  // namespace hellha
