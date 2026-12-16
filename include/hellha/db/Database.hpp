#pragma once
// Thin RAII wrapper over SQLite. Persistence boundary only: services and repositories build on it.
// NOTE: DbError is thrown at this boundary; the error convention above it (e.g. Result<T>) is
// decided in the interface-headers PR.
#include <functional>
#include <stdexcept>
#include <string>

struct sqlite3;

namespace hellha::db {

struct DbError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

class Database {
 public:
  // path may be ":memory:" (used by automated tests). Foreign keys are enabled on every connection.
  explicit Database(const std::string& path);
  ~Database();
  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;

  void exec(const std::string& sql);                // one or more statements, no result
  long long scalar_int(const std::string& sql);     // first column of first row as integer
  void apply_schema_file(const std::string& path);  // runs database/schema.sql

  // BEGIN IMMEDIATE ... COMMIT; rolls back and rethrows if fn throws (BR-14: mutation + history
  // atomic).
  void transaction(const std::function<void()>& fn);

  sqlite3* handle() { return db_; }

 private:
  sqlite3* db_ = nullptr;
};

}  // namespace hellha::db
