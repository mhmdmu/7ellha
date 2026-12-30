#pragma once
// =================================================================================================
// PLACEHOLDERS (temporary). DELETE THIS FILE once the real implementations are merged.
//
// Users already use the real SqliteUserRepository + Sha256PasswordHasher (HLH-17). Still missing:
// AuthService::login/logout and SystemClock.
// These placeholders let the app start and route every role to its home menu (HLH-14). Each one is
// replaced in src/app/AppContext.cpp as its owner's PR lands:
//   placeholderLogin / placeholderLogout      -> AuthService::login / logout          (Habiba)
//   PlaceholderClock                          -> SystemClock                          (Mohammad)
//
// Demo accounts and tickets come from the real SeedData (include/hellha/app/SeedData.hpp).
// =================================================================================================
#include <algorithm>
#include <cctype>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "hellha/core/Clock.hpp"
#include "hellha/core/PasswordHasher.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/repo/IHistoryRepository.hpp"
#include "hellha/repo/ITicketRepository.hpp"
#include "hellha/repo/ITransactionRunner.hpp"
#include "hellha/repo/IUserRepository.hpp"

namespace hellha::app::placeholder {

inline const char* const kSeedTime = "2026-12-15T09:00:00Z";

class PlaceholderClock final : public Clock {
 public:
  Timestamp nowUtc() const override { return kSeedTime; }
};

// Same contract as AuthService::login: BR-33 normalization, one generic error for every failure
// (FR-02), deactivated accounts rejected (BR-19), session untouched on failure.
inline Result<Actor> placeholderLogin(const repo::IUserRepository& users,
                                      const IPasswordHasher& hasher, Session& session,
                                      const std::string& email, const std::string& password) {
  auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
  std::string e = email;
  e.erase(e.begin(), std::find_if_not(e.begin(), e.end(), isSpace));
  e.erase(std::find_if_not(e.rbegin(), e.rend(), isSpace).base(), e.end());
  std::transform(e.begin(), e.end(), e.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

  auto found = users.findCredentialsByEmail(e);
  if (!found || !found->user.active || !hasher.verify(password, found->credentials))
    return makeError(ErrorCode::InvalidCredentials, "Invalid email or password.");

  Actor actor{found->user.id, found->user.name, found->user.email, found->user.role};
  session.start(actor);
  return actor;
}

inline void placeholderLogout(Session& session) { session.end(); }

}  // namespace hellha::app::placeholder
