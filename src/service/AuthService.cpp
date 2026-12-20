#include "hellha/service/AuthService.hpp"

#include <algorithm>
#include <cctype>

namespace hellha::service {
namespace {

// BR-33: trim surrounding whitespace and lower-case.
std::string normalizeEmail(const std::string& email) {
  auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
  auto begin = std::find_if_not(email.begin(), email.end(),
                                [&](char c) { return isSpace(static_cast<unsigned char>(c)); });
  auto end = std::find_if_not(email.rbegin(), email.rend(), [&](char c) {
               return isSpace(static_cast<unsigned char>(c));
             }).base();
  std::string out = (begin < end) ? std::string(begin, end) : std::string();
  std::transform(out.begin(), out.end(), out.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return out;
}

// One message for every failure cause (FR-02).
Error invalidCredentials() {
  return makeError(ErrorCode::InvalidCredentials, "Invalid email or password.");
}

}  // namespace

Result<Actor> AuthService::login(Session& session, const std::string& email,
                                 const std::string& password) {
  session.end();  // a failed attempt must leave the session unauthenticated

  try {
    const auto found = users_.findCredentialsByEmail(normalizeEmail(email));
    if (!found) return invalidCredentials();
    if (!hasher_.verify(password, found->credentials)) return invalidCredentials();
    if (!found->user.active) return invalidCredentials();  // BR-19

    Actor actor;
    actor.userId = found->user.id;
    actor.name = found->user.name;
    actor.email = found->user.email;
    actor.role = found->user.role;
    session.start(actor);
    return actor;
  } catch (const StorageError&) {
    return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
  }
}

void AuthService::logout(Session& session) { session.end(); }
}  // namespace hellha::service