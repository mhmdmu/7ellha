#include "hellha/db/SqliteHistoryRepository.hpp"

#include <sqlite3.h>

#include <optional>
#include <string>

namespace hellha::db {
namespace {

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

  void bindOptionalText(int index, const std::optional<std::string>& value) {
    if (value) {
      bindText(index, *value);
    } else {
      check(sqlite3_bind_null(stmt_, index));
    }
  }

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

}  // namespace

void SqliteHistoryRepository::append(const domain::NewTicketHistory& entry) {
  Statement statement(db_.handle(),
                      "INSERT INTO ticket_history "
                      "(ticket_id, actor_id, event_type, old_value, new_value, created_at) "
                      "VALUES (?, ?, ?, ?, ?, ?);");

  statement.bindInt(1, entry.ticketId);
  statement.bindInt(2, entry.actorId);
  statement.bindText(3, domain::toString(entry.event));
  statement.bindOptionalText(4, entry.oldValue);
  statement.bindOptionalText(5, entry.newValue);
  statement.bindText(6, entry.createdAt);
  statement.step();
}

std::vector<domain::TicketHistory> SqliteHistoryRepository::listForTicket(
    long long ticketId) const {
  Statement statement(db_.handle(),
                      "SELECT h.id, h.ticket_id, h.actor_id, u.name, h.event_type, "
                      "h.old_value, h.new_value, h.created_at "
                      "FROM ticket_history AS h "
                      "JOIN users AS u ON u.id = h.actor_id "
                      "WHERE h.ticket_id = ? "
                      "ORDER BY h.created_at ASC, h.id ASC;");

  statement.bindInt(1, ticketId);

  std::vector<domain::TicketHistory> entries;
  while (statement.step()) {
    domain::TicketHistory entry;
    entry.id = statement.integer(0);
    entry.ticketId = statement.integer(1);
    entry.actorId = statement.integer(2);
    entry.actorName = statement.text(3);

    const auto event = domain::parseHistoryEvent(statement.text(4));
    if (!event) throw DbError("Unknown history event stored in ticket_history");
    entry.event = *event;

    entry.oldValue = statement.optionalText(5);
    entry.newValue = statement.optionalText(6);
    entry.createdAt = statement.text(7);
    entries.push_back(std::move(entry));
  }

  return entries;
}

}  // namespace hellha::db