#include "hellha/db/SqliteUserRepository.hpp"

#include <sqlite3.h>  // sqlite3_last_insert_rowid

#include <string>

#include "Statement.hpp"

namespace hellha::db {

using detail::Statement;

namespace {

// Column order used by every SELECT below (see readUser / readCredentials).
std::string selectSql(const std::string& tail) {
  return "SELECT id, name, email, role, active, created_at, password_hash, salt FROM users " + tail;
}

domain::User readUser(const Statement& s) {
  domain::User u;
  u.id = s.integer(0);
  u.name = s.text(1);
  u.email = s.text(2);
  const auto role = domain::parseRole(s.text(3));
  if (!role) throw DbError("Unknown role stored in users table");
  u.role = *role;
  u.active = s.integer(4) != 0;
  u.createdAt = s.text(5);
  return u;
}

}  // namespace

domain::User SqliteUserRepository::insert(const domain::NewUser& user) {
  Statement st(db_.handle(),
               "INSERT INTO users (name, email, password_hash, salt, role, active, created_at) "
               "VALUES (?, ?, ?, ?, ?, 1, ?);");
  st.bindText(1, user.name);
  st.bindText(2, user.email);
  st.bindText(3, user.credentials.hash);
  st.bindText(4, user.credentials.salt);
  st.bindText(5, domain::toString(user.role));
  st.bindText(6, user.createdAt);
  st.step();  // a duplicate email violates UNIQUE and throws DbError

  domain::User created;
  created.id = sqlite3_last_insert_rowid(db_.handle());
  created.name = user.name;
  created.email = user.email;
  created.role = user.role;
  created.active = true;
  created.createdAt = user.createdAt;
  return created;
}

std::optional<domain::User> SqliteUserRepository::findById(long long id) const {
  Statement st(db_.handle(), selectSql("WHERE id = ?;"));
  st.bindInt(1, id);
  if (!st.step()) return std::nullopt;
  return readUser(st);
}

std::optional<domain::User> SqliteUserRepository::findByEmail(const std::string& email) const {
  Statement st(db_.handle(), selectSql("WHERE email = ?;"));
  st.bindText(1, email);
  if (!st.step()) return std::nullopt;
  return readUser(st);
}

std::optional<domain::UserWithCredentials> SqliteUserRepository::findCredentialsByEmail(
    const std::string& email) const {
  Statement st(db_.handle(), selectSql("WHERE email = ?;"));
  st.bindText(1, email);
  if (!st.step()) return std::nullopt;
  domain::UserWithCredentials result;
  result.user = readUser(st);
  result.credentials.hash = st.text(6);
  result.credentials.salt = st.text(7);
  return result;
}

std::vector<domain::User> SqliteUserRepository::listAll() const {
  Statement st(db_.handle(), selectSql("ORDER BY id ASC;"));
  std::vector<domain::User> users;
  while (st.step()) users.push_back(readUser(st));
  return users;
}

void SqliteUserRepository::setActive(long long userId, bool active) {
  Statement st(db_.handle(), "UPDATE users SET active = ? WHERE id = ?;");
  st.bindInt(1, active ? 1 : 0);
  st.bindInt(2, userId);
  st.step();
}

}  // namespace hellha::db