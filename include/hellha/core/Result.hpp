#pragma once
// The one error convention for services (decided in the interface PR).
//
//  * Services NEVER throw to the UI. Every expected failure comes back as Result<T> / Result<void>
//    carrying an Error (NFR-03).
//  * Repositories report infrastructure failure by throwing StorageError; a service catches it,
//    rolls back, and returns ErrorCode::Internal.
//  * Error::message is safe to show to the user as-is. Never put SQL text, paths or which
//    credential was wrong into it (FR-02).
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

namespace hellha {

enum class ErrorCode {
  NotAuthenticated,    // no session (BR-32)
  InvalidCredentials,  // login failed; one generic message for every cause (FR-02)
  PermissionDenied,    // role / ownership / assignment forbids it (BR-08..BR-11)
  NotFound,            // missing OR not visible to the actor: identical on purpose (FR-07)
  ValidationFailed,    // empty, too long, not an allowed value (BR-01, BR-12, BR-18, BR-25)
  InvalidState,  // ticket state forbids it: Closed, not assignable, bad transition (BR-05..07)
  Conflict,      // duplicate email, deactivation guards (BR-15, BR-16, BR-33)
  Internal       // storage failure; log it, show a generic message
};

struct Error {
  ErrorCode code = ErrorCode::Internal;
  std::string message;
};

inline Error makeError(ErrorCode code, std::string message) {
  return Error{code, std::move(message)};
}

// Thrown by repositories / the database layer on infrastructure failure.
struct StorageError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

template <typename T>
class Result {
 public:
  Result(T value) : data_(std::move(value)) {}      // NOLINT: implicit on purpose, `return ticket;`
  Result(Error error) : data_(std::move(error)) {}  // NOLINT: `return makeError(...);`

  bool ok() const { return data_.index() == 0; }
  explicit operator bool() const { return ok(); }

  const T& value() const& { return std::get<0>(checked(true)); }
  T& value() & { return std::get<0>(checkedMutable(true)); }
  const Error& error() const& { return std::get<1>(checked(false)); }

 private:
  const std::variant<T, Error>& checked(bool wantValue) const {
    if (ok() != wantValue) throw std::logic_error("Result accessed in the wrong state");
    return data_;
  }
  std::variant<T, Error>& checkedMutable(bool wantValue) {
    if (ok() != wantValue) throw std::logic_error("Result accessed in the wrong state");
    return data_;
  }
  std::variant<T, Error> data_;
};

template <>
class Result<void> {
 public:
  Result() = default;
  Result(Error error) : error_(std::move(error)) {}  // NOLINT

  bool ok() const { return !error_.has_value(); }
  explicit operator bool() const { return ok(); }
  const Error& error() const {
    if (ok()) throw std::logic_error("Result accessed in the wrong state");
    return *error_;
  }

 private:
  std::optional<Error> error_;
};

}  // namespace hellha
