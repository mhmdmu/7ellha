#include "hellha/service/UserService.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>

#include "hellha/service/TicketPolicy.hpp"

namespace hellha::service {
namespace {

constexpr std::size_t kMinPasswordLength = 8;  // BR-18

std::string trim(const std::string& s) {
  auto notSpace = [](char c) { return std::isspace(static_cast<unsigned char>(c)) == 0; };
  auto begin = std::find_if(s.begin(), s.end(), notSpace);
  auto end = std::find_if(s.rbegin(), s.rend(), notSpace).base();
  return begin < end ? std::string(begin, end) : std::string();
}

// BR-33: trim and lower-case (same rule as AuthService).
std::string normalizeEmail(const std::string& email) {
  std::string out = trim(email);
  std::transform(out.begin(), out.end(), out.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return out;
}

bool isKnownRole(domain::Role role) {
  return std::find(domain::kAllRoles.begin(), domain::kAllRoles.end(), role) !=
         domain::kAllRoles.end();
}

// Authenticate (BR-32), then authorize: administrators only (FR-03, FR-04).
Result<Actor> requireAdmin(const Session& session) {
  auto actor = session.require();
  if (!actor.ok()) return actor.error();
  if (!policy::canManageUsers(actor.value()))
    return makeError(ErrorCode::PermissionDenied, "Only administrators can manage accounts.");
  return actor.value();
}

Error internalError() {
  return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
}

}  // namespace

Result<domain::User> UserService::createUser(const Session& session,
                                             const NewUserRequest& request) {
  auto actor = requireAdmin(session);
  if (!actor.ok()) return actor.error();

  const std::string name = trim(request.name);
  const std::string email = normalizeEmail(request.email);
  if (name.empty()) return makeError(ErrorCode::ValidationFailed, "Name is required.");
  if (email.empty()) return makeError(ErrorCode::ValidationFailed, "Email is required.");
  if (!isKnownRole(request.role))
    return makeError(ErrorCode::ValidationFailed, "Choose a valid role.");
  if (request.password.size() < kMinPasswordLength)
    return makeError(ErrorCode::ValidationFailed, "Password must be at least 8 characters.");

  try {
    // BR-33: unique even against deactivated accounts (findByEmail does not filter by active).
    if (users_.findByEmail(email))
      return makeError(ErrorCode::Conflict, "An account with this email already exists.");

    domain::NewUser newUser;
    newUser.name = name;
    newUser.email = email;
    newUser.role = request.role;  // BR-17: fixed from now on
    newUser.credentials = hasher_.create(request.password);
    newUser.createdAt = clock_.nowUtc();
    return users_.insert(newUser);
  } catch (const StorageError&) {
    return internalError();
  }
}

Result<std::vector<domain::User>> UserService::listUsers(const Session& session) {
  auto actor = requireAdmin(session);
  if (!actor.ok()) return actor.error();
  try {
    return users_.listAll();
  } catch (const StorageError&) {
    return internalError();
  }
}

// BR-04, US-06: active Support Agents only.
Result<std::vector<domain::User>> UserService::listActiveAgents(const Session& session) {
  auto actor = requireAdmin(session);
  if (!actor.ok()) return actor.error();
  try {
    std::vector<domain::User> agents;
    for (const auto& user : users_.listAll())
      if (user.active && user.role == domain::Role::SupportAgent) agents.push_back(user);
    return agents;
  } catch (const StorageError&) {
    return internalError();
  }
}

Result<domain::User> UserService::deactivate(const Session& session, long long userId) {
  auto actor = requireAdmin(session);
  if (!actor.ok()) return actor.error();
  try {
    auto user = users_.findById(userId);
    if (!user) return makeError(ErrorCode::NotFound, "User not found.");

    // BR-15: an admin cannot deactivate themselves.
    if (user->id == actor.value().userId)
      return makeError(ErrorCode::Conflict, "You cannot deactivate your own account.");

    if (!user->active) return *user;  // already deactivated: nothing to do

    // BR-16: an agent with Open/In Progress tickets cannot be deactivated.
    // BR-20: employees can always be deactivated, so no ticket check for them.
    if (user->role == domain::Role::SupportAgent && tickets_.countActiveAssignedTo(user->id) > 0)
      return makeError(ErrorCode::Conflict,
                       "This agent still has Open or In Progress tickets. Reassign them first.");

    users_.setActive(user->id, false);
    user->active = false;
    return *user;
  } catch (const StorageError&) {
    return internalError();
  }
}

// BR-19: same account, original role retained (the role is never touched here).
Result<domain::User> UserService::reactivate(const Session& session, long long userId) {
  auto actor = requireAdmin(session);
  if (!actor.ok()) return actor.error();
  try {
    auto user = users_.findById(userId);
    if (!user) return makeError(ErrorCode::NotFound, "User not found.");
    if (user->active) return *user;

    users_.setActive(user->id, true);
    user->active = true;
    return *user;
  } catch (const StorageError&) {
    return internalError();
  }
}

}  // namespace hellha::service