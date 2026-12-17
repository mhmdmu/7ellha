#pragma once
#include <string>

#include "hellha/core/Clock.hpp"
#include "hellha/core/PasswordHasher.hpp"
#include "hellha/domain/Enums.hpp"

namespace hellha::domain {

// What the rest of the app may see. The password hash is NOT part of User (UI never gets it).
struct User {
  long long id = 0;
  std::string name;
  std::string email;  // trimmed + lower-cased, unique across active and deactivated (BR-33)
  Role role = Role::Employee;  // fixed at creation (BR-17)
  bool active = true;
  Timestamp createdAt;
};

// Input to IUserRepository::insert. The service has already validated and hashed.
struct NewUser {
  std::string name;
  std::string email;  // already normalized
  Role role = Role::Employee;
  PasswordHash credentials;
  Timestamp createdAt;
};

// Only AuthService reads this (login).
struct UserWithCredentials {
  User user;
  PasswordHash credentials;
};

}  // namespace hellha::domain
