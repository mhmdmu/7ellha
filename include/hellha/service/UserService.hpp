#pragma once
// Owner: Habiba. Covers FR-04; BR-15..BR-20, BR-31, BR-33. Administrator only
// (policy::canManageUsers).
#include <string>
#include <vector>

#include "hellha/core/Clock.hpp"
#include "hellha/core/PasswordHasher.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/domain/User.hpp"
#include "hellha/repo/ITicketRepository.hpp"
#include "hellha/repo/IUserRepository.hpp"

namespace hellha::service {

struct NewUserRequest {
  std::string name;
  std::string email;
  domain::Role role = domain::Role::Employee;
  std::string password;  // plaintext, min 8 characters (BR-18); hashed here, never stored
};

// One row of the assignment picker (SCR-11): an active agent and how many Open or In Progress
// tickets they have now.
struct AgentWorkload {
  domain::User agent;
  int activeTickets = 0;
};

class UserService {
 public:
  UserService(repo::IUserRepository& users, repo::ITicketRepository& tickets,
              const IPasswordHasher& hasher, const Clock& clock)
      : users_(users), tickets_(tickets), hasher_(hasher), clock_(clock) {}

  // Validates (name, email, role, password length), normalizes email, rejects a duplicate email
  // even if its owner is deactivated (BR-33 -> Conflict). Role is fixed from now on (BR-17).
  Result<domain::User> createUser(const Session& session, const NewUserRequest& request);

  // One-time bootstrap for the first administrator (BR-21, BR-31): no session, Conflict unless the
  // users table is empty. Same validation and hashing as createUser; the role is always
  // Administrator.
  Result<domain::User> createInitialAdmin(const NewUserRequest& request);

  Result<std::vector<domain::User>> listUsers(const Session& session);

  // The assignment screen's picker: active Support Agents only (BR-04, US-06).
  Result<std::vector<domain::User>> listActiveAgents(const Session& session);

  // Same agents as listActiveAgents, each with its Open + In Progress ticket count.
  Result<std::vector<AgentWorkload>> listAgentWorkload(const Session& session);

  // BR-15: an admin cannot deactivate themselves. BR-16: an agent with Open/In Progress tickets
  // cannot be deactivated (Conflict). BR-20: employees can always be deactivated.
  Result<domain::User> deactivate(const Session& session, long long userId);

  // BR-19: same account, original role retained.
  Result<domain::User> reactivate(const Session& session, long long userId);

 private:
  repo::IUserRepository& users_;
  repo::ITicketRepository& tickets_;
  const IPasswordHasher& hasher_;
  const Clock& clock_;
};

}  // namespace hellha::service
