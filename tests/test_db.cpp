// Platform smoke tests: SQLite wiring, schema, foreign keys, transaction rollback (NFR-04, BR-14).
#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/schema_sql.hpp"

using hellha::db::Database;
using hellha::db::DbError;

static const char* kInsertUser =
    "INSERT INTO users(name,email,password_hash,salt,role,created_at) "
    "VALUES('Test','t@example.com','h','s','Employee','2027-01-01T00:00:00Z');";

HELLHA_TEST(sqlite_foreign_keys_enabled) {
  Database db(":memory:");
  HELLHA_ASSERT(db.scalar_int("PRAGMA foreign_keys;") == 1);
}

HELLHA_TEST(schema_applies_and_creates_four_tables) {
  Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  HELLHA_ASSERT(
      db.scalar_int(
          "SELECT count(*) FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%';") ==
      4);
}

HELLHA_TEST(foreign_key_violation_is_rejected) {
  Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  bool threw = false;
  try {
    db.exec(
        "INSERT INTO tickets(creator_id,title,description,category,created_at,updated_at) "
        "VALUES(999,'t','d','c','2027-01-01T00:00:00Z','2027-01-01T00:00:00Z');");
  } catch (const DbError&) {
    threw = true;
  }
  HELLHA_ASSERT(threw);
}

HELLHA_TEST(transaction_rolls_back_when_callback_throws) {
  Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  bool threw = false;
  try {
    db.transaction([&] {
      db.exec(kInsertUser);
      throw DbError("simulated failure after the first write");
    });
  } catch (const DbError&) {
    threw = true;
  }
  HELLHA_ASSERT(threw);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM users;") == 0);  // no partial mutation
}

HELLHA_TEST(transaction_commits_on_success) {
  Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  db.transaction([&] { db.exec(kInsertUser); });
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM users;") == 1);
}

// HLH-16: the schema built into the program creates the tables without reading any file.
HELLHA_TEST(embedded_schema_creates_the_tables) {
  hellha::db::Database database(":memory:");
  database.exec(hellha::db::kSchemaSql);

  HELLHA_ASSERT(
      database.scalar_int("SELECT COUNT(*) FROM sqlite_master WHERE type = 'table' AND name IN "
                          "('users', 'tickets', 'comments', 'ticket_history');") == 4);
}
