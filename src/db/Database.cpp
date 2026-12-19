#include "hellha/db/Database.hpp"

#include <sqlite3.h>

#include <fstream>
#include <sstream>

namespace hellha::db {

namespace {
[[noreturn]] void fail(sqlite3* db, const std::string& what) {
  throw DbError(what + ": " + (db ? sqlite3_errmsg(db) : "no connection"));
}
}  // namespace

Database::Database(const std::string& path) {
  if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
    std::string msg = db_ ? sqlite3_errmsg(db_) : "out of memory";
    sqlite3_close(db_);
    db_ = nullptr;
    throw DbError("cannot open database '" + path + "': " + msg);
  }
  exec("PRAGMA foreign_keys = ON;");  // must be set per connection (NFR-04)
}

Database::~Database() {
  if (db_) sqlite3_close(db_);
}

void Database::exec(const std::string& sql) {
  char* err = nullptr;
  if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
    std::string msg = err ? err : "unknown error";
    sqlite3_free(err);
    throw DbError("sqlite exec failed: " + msg);
  }
}

long long Database::scalar_int(const std::string& sql) {
  sqlite3_stmt* st = nullptr;
  if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &st, nullptr) != SQLITE_OK)
    fail(db_, "prepare failed");
  long long value = 0;
  int rc = sqlite3_step(st);
  if (rc == SQLITE_ROW) value = sqlite3_column_int64(st, 0);
  sqlite3_finalize(st);
  if (rc != SQLITE_ROW && rc != SQLITE_DONE) fail(db_, "step failed");
  return value;
}

void Database::apply_schema_file(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw DbError("cannot read schema file: " + path);
  std::stringstream buf;
  buf << in.rdbuf();
  exec(buf.str());
}

void Database::transaction(const std::function<void()>& fn) {
  if (!db_) throw DbError("cannot run transaction: no database connection");

  if (sqlite3_get_autocommit(db_) == 0) {
    const std::string sp = "hellha_sp_" + std::to_string(++txDepth_);
    exec("SAVEPOINT " + sp + ";");
    try {
      fn();
      exec("RELEASE SAVEPOINT " + sp + ";");
    } catch (...) {
      --txDepth_;
      if (sqlite3_get_autocommit(db_) == 0) {
        const std::string rollbackSql =
            "ROLLBACK TO SAVEPOINT " + sp + "; RELEASE SAVEPOINT " + sp + ";";
        sqlite3_exec(db_, rollbackSql.c_str(), nullptr, nullptr, nullptr);
      }
      throw;
    }
    --txDepth_;
    return;
  }

  exec("BEGIN IMMEDIATE;");
  try {
    fn();
    exec("COMMIT;");
  } catch (...) {
    if (sqlite3_get_autocommit(db_) == 0) {
      sqlite3_exec(db_, "ROLLBACK;", nullptr, nullptr, nullptr);
    }
    throw;
  }
}

}  // namespace hellha::db
