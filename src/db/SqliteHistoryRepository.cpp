#include "hellha/db/SqliteHistoryRepository.hpp"

#include <string>

#include "Statement.hpp"

namespace hellha::db {

using detail::Statement;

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