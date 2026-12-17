#pragma once
// Persistence contract for users. Repositories hold NO business rules: they store, load and
// throw StorageError on infrastructure failure. Services decide everything else.
#include <optional>
#include <string>
#include <vector>

#include "hellha/domain/User.hpp"

namespace hellha::repo {

class IUserRepository {
 public:
  virtual ~IUserRepository() = default;

  virtual domain::User insert(const domain::NewUser& user) = 0;  // returns it with its new id
  virtual std::optional<domain::User> findById(long long id) const = 0;
  // `email` must already be normalized (trimmed, lower-cased; BR-33).
  virtual std::optional<domain::User> findByEmail(const std::string& email) const = 0;
  virtual std::optional<domain::UserWithCredentials> findCredentialsByEmail(
      const std::string& email) const = 0;
  virtual std::vector<domain::User> listAll() const = 0;  // ordered by id ascending
  virtual void setActive(long long userId, bool active) = 0;
};

}  // namespace hellha::repo
