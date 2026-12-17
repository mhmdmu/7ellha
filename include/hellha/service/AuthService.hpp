#pragma once
// Owner: Habiba. Covers FR-01, FR-02, FR-21; BR-19 (deactivated cannot log in), BR-32.
#include <string>

#include "hellha/core/PasswordHasher.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/repo/IUserRepository.hpp"

namespace hellha::service {

class AuthService {
 public:
  AuthService(repo::IUserRepository& users, const IPasswordHasher& hasher)
      : users_(users), hasher_(hasher) {}

  // Normalizes the email (BR-33), verifies the password, requires an active account, then starts
  // the session. EVERY failure (unknown email, wrong password, deactivated) returns the same
  // ErrorCode::InvalidCredentials and the same message, and leaves the session unauthenticated.
  Result<Actor> login(Session& session, const std::string& email, const std::string& password);

  // Clears the in-memory session (BR-32, FR-21). Never fails.
  void logout(Session& session);

 private:
  repo::IUserRepository& users_;
  const IPasswordHasher& hasher_;
};

}  // namespace hellha::service
