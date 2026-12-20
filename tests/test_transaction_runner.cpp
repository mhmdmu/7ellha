// SqliteTransactionRunner integration tests (BR-14, NFR-04).
#include <stdexcept>
#include <string>

#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/repo/ITransactionRunner.hpp"

using hellha::StorageError;
using hellha::db::Database;
using hellha::db::DbError;
using hellha::db::SqliteTransactionRunner;
using hellha::repo::ITransactionRunner;

namespace {

void seedUserAndTicket(Database& db) {
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  db.exec(
      "INSERT INTO users(name,email,password_hash,salt,role,created_at) "
      "VALUES('Agent','agent@example.com','h','s','SupportAgent','2027-01-01T00:00:00Z');");
  db.exec(
      "INSERT INTO tickets(creator_id,assignee_id,title,description,category,created_at,updated_at)"
      " VALUES(1,1,'Printer offline','Cannot print','Hardware',"
      "'2027-01-01T00:00:00Z','2027-01-01T00:00:00Z');");
}

}  // namespace

HELLHA_TEST(transaction_runner_commits_multi_step_write) {
  Database db(":memory:");
  seedUserAndTicket(db);
  SqliteTransactionRunner runner(db);
  ITransactionRunner& tx = runner;

  tx.run([&] {
    db.exec(
        "UPDATE tickets SET status='InProgress', updated_at='2027-01-01T01:00:00Z' WHERE id=1;");
    db.exec(
        "INSERT INTO ticket_history(ticket_id,actor_id,event_type,old_value,new_value,created_at) "
        "VALUES(1,1,'StatusChanged','Open','InProgress','2027-01-01T01:00:00Z');");
  });

  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM tickets WHERE id=1 AND status='InProgress';") ==
                1);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM ticket_history WHERE ticket_id=1;") == 1);
}

HELLHA_TEST(transaction_runner_rolls_back_and_propagates_on_throw) {
  Database db(":memory:");
  seedUserAndTicket(db);
  SqliteTransactionRunner runner(db);
  ITransactionRunner& tx = runner;

  bool caught = false;
  std::string message;
  try {
    tx.run([&] {
      db.exec(
          "UPDATE tickets SET status='InProgress', updated_at='2027-01-01T01:00:00Z' "
          "WHERE id=1;");
      throw std::runtime_error("history insert failed");
    });
  } catch (const std::runtime_error& e) {
    caught = true;
    message = e.what();
  }

  HELLHA_ASSERT(caught);
  HELLHA_ASSERT(message == "history insert failed");
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM tickets WHERE id=1 AND status='Open';") == 1);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM ticket_history;") == 0);
}

HELLHA_TEST(transaction_runner_rolls_back_on_foreign_key_violation) {
  Database db(":memory:");
  seedUserAndTicket(db);
  HELLHA_ASSERT(db.scalar_int("PRAGMA foreign_keys;") == 1);
  SqliteTransactionRunner runner(db);
  ITransactionRunner& tx = runner;

  bool caught = false;
  try {
    tx.run([&] {
      db.exec(
          "UPDATE tickets SET status='InProgress', updated_at='2027-01-01T01:00:00Z' "
          "WHERE id=1;");
      db.exec(
          "INSERT INTO ticket_history(ticket_id,actor_id,event_type,old_value,new_value,"
          "created_at) VALUES(1,999,'StatusChanged','Open','InProgress','2027-01-01T01:00:00Z');");
    });
  } catch (const StorageError&) {
    caught = true;
  }

  HELLHA_ASSERT(caught);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM tickets WHERE id=1 AND status='Open';") == 1);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM ticket_history;") == 0);
}

HELLHA_TEST(transaction_runner_handles_nested_transactions) {
  Database db(":memory:");
  seedUserAndTicket(db);
  SqliteTransactionRunner runner(db);
  ITransactionRunner& tx = runner;

  // Caught inner failure rolls back only the inner savepoint; outer transaction commits.
  tx.run([&] {
    db.exec(
        "UPDATE tickets SET status='InProgress', updated_at='2027-01-01T01:00:00Z' WHERE id=1;");
    bool innerCaught = false;
    try {
      tx.run([&] {
        db.exec(
            "INSERT INTO ticket_history(ticket_id,actor_id,event_type,old_value,new_value,"
            "created_at) VALUES(1,1,'StatusChanged','Open','InProgress','2027-01-01T01:00:00Z');");
        throw DbError("inner failure");
      });
    } catch (const DbError&) {
      innerCaught = true;
    }
    HELLHA_ASSERT(innerCaught);
  });

  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM tickets WHERE id=1 AND status='InProgress';") ==
                1);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM ticket_history;") == 0);

  // Uncaught inner failure rolls back both inner and outer writes.
  bool outerCaught = false;
  try {
    tx.run([&] {
      db.exec(
          "UPDATE tickets SET status='Resolved', updated_at='2027-01-01T02:00:00Z' WHERE id=1;");
      tx.run([&] { throw std::runtime_error("fatal nested error"); });
    });
  } catch (const std::runtime_error&) {
    outerCaught = true;
  }

  HELLHA_ASSERT(outerCaught);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM tickets WHERE id=1 AND status='InProgress';") ==
                1);
}
