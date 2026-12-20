#pragma once

// Internal to the SQLite repositories (not part of include/hellha/). Every Sqlite*Repository.cpp
// includes this instead of defining its own prepared-statement wrapper.

#include <sqlite3.h>

#include <optional>
#include <string>

#include "hellha/db/Database.hpp"

namespace hellha::db::detail {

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

  void bindInt(int index, long long value) { check(sqlite3_bind_int64(stmt_, index, value)); }

  void bindText(int index, const std::string& value) {
    check(sqlite3_bind_text(stmt_, index, value.c_str(), static_cast<int>(value.size()),
                            SQLITE_TRANSIENT));
  }

  // Binds NULL when value is empty.
  void bindOptionalText(int index, const std::optional<std::string>& value) {
    if (value) {
      bindText(index, *value);
    } else {
      check(sqlite3_bind_null(stmt_, index));
    }
  }

  // true = a row is ready, false = finished. Throws DbError on failure.
  bool step() {
    const int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    throw DbError(sqlite3_errmsg(db_));
  }

  long long integer(int column) const { return sqlite3_column_int64(stmt_, column); }

  std::string text(int column) const {
    const unsigned char* value = sqlite3_column_text(stmt_, column);
    return value ? reinterpret_cast<const char*>(value) : std::string();
  }

  // std::nullopt when the column is NULL.
  std::optional<std::string> optionalText(int column) const {
    if (sqlite3_column_type(stmt_, column) == SQLITE_NULL) return std::nullopt;
    return text(column);
  }

 private:
  void check(int rc) {
    if (rc != SQLITE_OK) throw DbError(sqlite3_errmsg(db_));
  }

  sqlite3* db_;
  sqlite3_stmt* stmt_ = nullptr;
};

}  // namespace hellha::db::detail
