#include "hellha/db/SqliteUserRepository.hpp"

#include <sqlite3.h>  // use the same include style as Database.cpp

#include <string>

namespace hellha::db {
namespace {

// Column order used by every SELECT below (see readUser / readCredentials).
std::string selectSql(const std::string& tail) {
  return "SELECT id, name, email, role, active, created_at, password_hash, salt FROM users " + tail;
}

// RAII prepared statement. Every user value goes through bind*, never into the SQL text.
class Statement {
 public:
  Statement(sqlite3* db, const std::string& sql) : db_(db) {
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt_, nullptr) != SQLITE_OK)
      throw DbError(sqlite3_errmsg(db_));
  }
  ~Statement() { sqlite3_finalize(stmt_); }
  Statement(const Statement&) = delete;
  Statement& operator=(const Statement&) = delete;

  void bindText(int index, const std::string& value) {
    check(sqlite3_bind_text(stmt_, index, value.c_str(), static_cast<int>(value.size()),
                            SQLITE_TRANSIENT));
  }
  void bindInt(int index, long long value) { check(sqlite3_bind_int64(stmt_, index, value)); }

  // true = a row is ready, false = finished. Throws DbError on failure.
  bool step() {
    const int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    throw DbError(sqlite3_errmsg(db_));
  }

  std::string text(int column) const {
    const unsigned char* p = sqlite3_column_text(stmt_, column);
    return p ? reinterpret_cast<const char*>(p) : std::string();
  }
  long long integer(int column) const { return sqlite3_column_int64(stmt_, column); }

 private:
  void check(int rc) {
    if (rc != SQLITE_OK) throw DbError(sqlite3_errmsg(db_));
  }
  sqlite3* db_;
  sqlite3_stmt* stmt_ = nullptr;
};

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