#pragma once
#include "hellha/db/Database.hpp"
#include "hellha/repo/IUserRepository.hpp"  // use the real file name of the interface

namespace hellha::db {

class SqliteUserRepository final : public repo::IUserRepository {
 public:
  explicit SqliteUserRepository(Database& db) : db_(db) {}

  domain::User insert(const domain::NewUser& user) override;
  std::optional<domain::User> findById(long long id) const override;
  std::optional<domain::User> findByEmail(const std::string& email) const override;
  std::optional<domain::UserWithCredentials> findCredentialsByEmail(
      const std::string& email) const override;
  std::vector<domain::User> listAll() const override;
  void setActive(long long userId, bool active) override;

 private:
  Database& db_;
};

}  // namespace hellha::db