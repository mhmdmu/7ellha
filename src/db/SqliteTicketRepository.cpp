#include "hellha/db/SqliteTicketRepository.hpp"

#include <sqlite3.h>

#include <string>

#include "Statement.hpp"

namespace hellha::db {

using detail::Statement;

namespace {

// Shared by findById() and list(), so both read the same columns in the same order.
constexpr const char* kSelectTicket =
    "SELECT t.id, t.title, t.description, t.category, t.priority, t.status, "
    "t.creator_id, c.name, t.assignee_id, a.name, t.created_at, t.updated_at "
    "FROM tickets AS t "
    "JOIN users AS c ON c.id = t.creator_id "
    "LEFT JOIN users AS a ON a.id = t.assignee_id";

domain::Ticket readTicket(const Statement& statement) {
  const auto priority = domain::parsePriority(statement.text(4));
  const auto status = domain::parseStatus(statement.text(5));
  if (!priority || !status) throw DbError("Unknown priority or status stored in tickets");

  domain::Ticket ticket;
  ticket.id = statement.integer(0);
  ticket.title = statement.text(1);
  ticket.description = statement.text(2);
  ticket.category = statement.text(3);
  ticket.priority = *priority;
  ticket.status = *status;
  ticket.creatorId = statement.integer(6);
  ticket.creatorName = statement.text(7);
  if (const auto name = statement.optionalText(9)) {
    ticket.assigneeId = statement.integer(8);
    ticket.assigneeName = *name;
  }
  ticket.createdAt = statement.text(10);
  ticket.updatedAt = statement.text(11);
  return ticket;
}

}  // namespace

std::optional<domain::Ticket> SqliteTicketRepository::findById(long long id) const {
  Statement statement(db_.handle(), std::string(kSelectTicket) + " WHERE t.id = ?;");
  statement.bindInt(1, id);

  if (!statement.step()) return std::nullopt;
  return readTicket(statement);
}

domain::Ticket SqliteTicketRepository::insert(const domain::NewTicket& ticket) {
  Statement statement(db_.handle(),
                      "INSERT INTO tickets "
                      "(creator_id, title, description, category, priority, status, "
                      "created_at, updated_at) "
                      "VALUES (?, ?, ?, ?, ?, 'Open', ?, ?);");
  statement.bindInt(1, ticket.creatorId);
  statement.bindText(2, ticket.title);
  statement.bindText(3, ticket.description);
  statement.bindText(4, ticket.category);
  statement.bindText(5, domain::toString(ticket.priority));
  statement.bindText(6, ticket.createdAt);
  statement.bindText(7, ticket.createdAt);
  statement.step();

  return *findById(sqlite3_last_insert_rowid(db_.handle()));
}

std::vector<domain::Ticket> SqliteTicketRepository::list(const repo::TicketQuery& query) const {
  std::string sql = std::string(kSelectTicket) + " WHERE 1=1";
  if (query.createdBy) sql += " AND t.creator_id = ?";
  if (query.assignedTo) sql += " AND t.assignee_id = ?";
  if (query.unassignedOnly) sql += " AND t.assignee_id IS NULL";
  if (query.status) sql += " AND t.status = ?";
  if (query.priority) sql += " AND t.priority = ?";
  sql += " ORDER BY t.created_at DESC, t.id DESC;";

  Statement statement(db_.handle(), sql);
  int index = 1;
  if (query.createdBy) statement.bindInt(index++, *query.createdBy);
  if (query.assignedTo) statement.bindInt(index++, *query.assignedTo);
  if (query.status) statement.bindText(index++, domain::toString(*query.status));
  if (query.priority) statement.bindText(index++, domain::toString(*query.priority));

  std::vector<domain::Ticket> tickets;
  while (statement.step()) {
    tickets.push_back(readTicket(statement));
  }
  return tickets;
}

void SqliteTicketRepository::updateStatus(long long ticketId, domain::TicketStatus status,
                                          const Timestamp& updatedAt) {
  Statement statement(db_.handle(), "UPDATE tickets SET status = ?, updated_at = ? WHERE id = ?;");
  statement.bindText(1, domain::toString(status));
  statement.bindText(2, updatedAt);
  statement.bindInt(3, ticketId);
  statement.step();
}

void SqliteTicketRepository::updateAssignee(long long ticketId, long long assigneeId,
                                            const Timestamp& updatedAt) {
  Statement statement(db_.handle(),
                      "UPDATE tickets SET assignee_id = ?, updated_at = ? WHERE id = ?;");
  statement.bindInt(1, assigneeId);
  statement.bindText(2, updatedAt);
  statement.bindInt(3, ticketId);
  statement.step();
}

void SqliteTicketRepository::updatePriority(long long ticketId, domain::Priority priority,
                                            const Timestamp& updatedAt) {
  Statement statement(db_.handle(),
                      "UPDATE tickets SET priority = ?, updated_at = ? WHERE id = ?;");
  statement.bindText(1, domain::toString(priority));
  statement.bindText(2, updatedAt);
  statement.bindInt(3, ticketId);
  statement.step();
}

int SqliteTicketRepository::countActiveAssignedTo(long long agentId) const {
  Statement statement(db_.handle(),
                      "SELECT COUNT(*) FROM tickets "
                      "WHERE assignee_id = ? AND status IN ('Open', 'InProgress');");
  statement.bindInt(1, agentId);
  statement.step();
  return static_cast<int>(statement.integer(0));
}

domain::DashboardCounts SqliteTicketRepository::dashboardCounts() const {
  Statement statement(db_.handle(),
                      "SELECT "
                      "COALESCE(SUM(status = 'Open'), 0), "
                      "COALESCE(SUM(status = 'InProgress'), 0), "
                      "COALESCE(SUM(status = 'Resolved'), 0), "
                      "COALESCE(SUM(status = 'Closed'), 0), "
                      "COALESCE(SUM(priority = 'Critical' AND status <> 'Closed'), 0) "
                      "FROM tickets;");
  statement.step();

  domain::DashboardCounts counts;
  counts.open = static_cast<int>(statement.integer(0));
  counts.inProgress = static_cast<int>(statement.integer(1));
  counts.resolved = static_cast<int>(statement.integer(2));
  counts.closed = static_cast<int>(statement.integer(3));
  counts.criticalNotClosed = static_cast<int>(statement.integer(4));
  return counts;
}

}  // namespace hellha::db
