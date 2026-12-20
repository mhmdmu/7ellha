#pragma once
// Thin RAII wrapper over SQLite. Persistence boundary only: services and repositories build on it.
// DbError is thrown at this boundary. It is a StorageError (core/Result.hpp): repositories let it
// propagate and the service that called them turns it into ErrorCode::Internal.
#include <functional>
#include <string>

#include "hellha/core/Result.hpp"

struct sqlite3;

namespace hellha::db {

struct DbError : StorageError {
  using StorageError::StorageError;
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

  // Runs fn in a BEGIN IMMEDIATE ... COMMIT transaction, rolling back and rethrowing if fn throws
  // (BR-14: mutation + history atomic). Nested calls use SQLite SAVEPOINTs: if fn throws and the
  // outer caller catches it, only the inner savepoint rolls back and the outer transaction can
  // still commit. Do not catch and swallow failures from required writes (e.g. history inserts).
  void transaction(const std::function<void()>& fn);

  sqlite3* handle() { return db_; }

 private:
  sqlite3* db_ = nullptr;
  int txDepth_ = 0;
};

}  // namespace hellha::db
