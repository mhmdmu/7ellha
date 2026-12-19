#include <optional>
#include <string>
#include <utility>

#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"

using namespace hellha;

namespace {

long long seedUser(db::Database& db) {
  db.exec(
      "INSERT INTO users(name,email,password_hash,salt,role,created_at) "
      "VALUES('History Actor','actor@example.com','hash','salt','Employee',"
      "'2027-01-02T09:30:00Z');");
  return db.scalar_int("SELECT id FROM users WHERE email = 'actor@example.com';");
}

long long seedTicket(db::Database& db) {
  db.exec(
      "INSERT INTO tickets(creator_id,title,description,category,created_at,updated_at) "
      "VALUES(1,'Test ticket','Test description','General',"
      "'2027-01-02T09:30:00Z','2027-01-02T09:30:00Z');");
  return db.scalar_int("SELECT id FROM tickets WHERE title = 'Test ticket';");
}

domain::NewTicketHistory makeEntry(long long ticketId, long long actorId,
                                   domain::HistoryEvent event, Timestamp createdAt,
                                   std::optional<std::string> oldValue = std::nullopt,
                                   std::optional<std::string> newValue = std::nullopt) {
  return {ticketId, actorId, event, std::move(oldValue), std::move(newValue), std::move(createdAt)};
}

}  // namespace

HELLHA_TEST(history_repository_round_trips_events_values_and_actor_name) {
  db::Database database(":memory:");
  database.apply_schema_file(HELLHA_SCHEMA_PATH);
  const auto actorId = seedUser(database);
  const auto ticketId = seedTicket(database);
  db::SqliteHistoryRepository history(database);

  history.append(
      makeEntry(ticketId, actorId, domain::HistoryEvent::Created, "2027-01-02T09:30:00Z"));
  history.append(makeEntry(ticketId, actorId, domain::HistoryEvent::Assigned,
                           "2027-01-02T09:31:00Z", std::nullopt, "agent@example.com"));
  history.append(makeEntry(ticketId, actorId, domain::HistoryEvent::PriorityChanged,
                           "2027-01-02T09:32:00Z", "Medium", "High"));
  history.append(makeEntry(ticketId, actorId, domain::HistoryEvent::StatusChanged,
                           "2027-01-02T09:33:00Z", "Open", "InProgress"));

  const auto entries = history.listForTicket(ticketId);
  HELLHA_ASSERT(entries.size() == 4);

  HELLHA_ASSERT(entries[0].event == domain::HistoryEvent::Created);
  HELLHA_ASSERT(!entries[0].oldValue.has_value());
  HELLHA_ASSERT(!entries[0].newValue.has_value());

  HELLHA_ASSERT(entries[1].event == domain::HistoryEvent::Assigned);
  HELLHA_ASSERT(!entries[1].oldValue.has_value());
  HELLHA_ASSERT(entries[1].newValue == std::optional<std::string>("agent@example.com"));

  HELLHA_ASSERT(entries[2].event == domain::HistoryEvent::PriorityChanged);
  HELLHA_ASSERT(entries[2].oldValue == std::optional<std::string>("Medium"));
  HELLHA_ASSERT(entries[2].newValue == std::optional<std::string>("High"));

  HELLHA_ASSERT(entries[3].event == domain::HistoryEvent::StatusChanged);
  HELLHA_ASSERT(entries[3].oldValue == std::optional<std::string>("Open"));
  HELLHA_ASSERT(entries[3].newValue == std::optional<std::string>("InProgress"));

  HELLHA_ASSERT(entries[0].ticketId == ticketId);
  HELLHA_ASSERT(entries[0].actorId == actorId);
  HELLHA_ASSERT(entries[0].actorName == "History Actor");
  HELLHA_ASSERT(entries[0].createdAt == "2027-01-02T09:30:00Z");
}

HELLHA_TEST(history_repository_orders_oldest_first_and_breaks_timestamp_ties_by_id) {
  db::Database database(":memory:");
  database.apply_schema_file(HELLHA_SCHEMA_PATH);
  const auto actorId = seedUser(database);
  const auto ticketId = seedTicket(database);
  db::SqliteHistoryRepository history(database);

  history.append(
      makeEntry(ticketId, actorId, domain::HistoryEvent::Created, "2027-01-02T09:33:00Z"));
  history.append(
      makeEntry(ticketId, actorId, domain::HistoryEvent::Assigned, "2027-01-02T09:30:00Z"));
  history.append(
      makeEntry(ticketId, actorId, domain::HistoryEvent::PriorityChanged, "2027-01-02T09:31:00Z"));
  history.append(
      makeEntry(ticketId, actorId, domain::HistoryEvent::StatusChanged, "2027-01-02T09:31:00Z"));

  const auto entries = history.listForTicket(ticketId);
  HELLHA_ASSERT(entries.size() == 4);
  HELLHA_ASSERT(entries[0].event == domain::HistoryEvent::Assigned);
  HELLHA_ASSERT(entries[1].event == domain::HistoryEvent::PriorityChanged);
  HELLHA_ASSERT(entries[2].event == domain::HistoryEvent::StatusChanged);
  HELLHA_ASSERT(entries[3].event == domain::HistoryEvent::Created);
}

HELLHA_TEST(history_repository_returns_empty_list_when_ticket_has_no_history) {
  db::Database database(":memory:");
  database.apply_schema_file(HELLHA_SCHEMA_PATH);
  seedUser(database);
  const auto ticketId = seedTicket(database);
  db::SqliteHistoryRepository history(database);

  HELLHA_ASSERT(history.listForTicket(ticketId).empty());
  HELLHA_ASSERT(history.listForTicket(999).empty());
}

HELLHA_TEST(history_repository_rejects_invalid_ticket_and_actor_foreign_keys) {
  db::Database database(":memory:");
  database.apply_schema_file(HELLHA_SCHEMA_PATH);
  const auto actorId = seedUser(database);
  const auto ticketId = seedTicket(database);
  db::SqliteHistoryRepository history(database);

  bool invalidTicketRejected = false;
  try {
    history.append(makeEntry(999, actorId, domain::HistoryEvent::Created, "2027-01-02T09:30:00Z"));
  } catch (const db::DbError&) {
    invalidTicketRejected = true;
  }
  HELLHA_ASSERT(invalidTicketRejected);

  bool invalidActorRejected = false;
  try {
    history.append(makeEntry(ticketId, 999, domain::HistoryEvent::Created, "2027-01-02T09:30:00Z"));
  } catch (const db::DbError&) {
    invalidActorRejected = true;
  }
  HELLHA_ASSERT(invalidActorRejected);
}