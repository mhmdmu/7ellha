#pragma once
// In-memory session (BR-32). The UI owns one Session; every protected service call receives it.
// A service starts with `auto actor = session.require();` and returns that error if not logged in.
#include <optional>
#include <string>
#include <utility>

#include "hellha/core/Result.hpp"
#include "hellha/domain/Enums.hpp"

namespace hellha {

struct Actor {
  long long userId = 0;
  std::string name;
  std::string email;
  domain::Role role = domain::Role::Employee;
};

class Session {
 public:
  void start(Actor actor) { actor_ = std::move(actor); }
  void end() { actor_.reset(); }  // logout (FR-21)
  bool isAuthenticated() const { return actor_.has_value(); }

  Result<Actor> require() const {
    if (!actor_) return makeError(ErrorCode::NotAuthenticated, "Please log in.");
    return *actor_;
  }

 private:
  std::optional<Actor> actor_;
};

}  // namespace hellha
