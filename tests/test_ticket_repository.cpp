#include <string>

#include "TestFramework.hpp"
#include "hellha/core/Sha256PasswordHasher.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteUserRepository.hpp"

using namespace hellha;

namespace {

long long addUser(db::Database& db, const std::string& name, const std::string& email) {
  db::SqliteUserRepository users(db);
  Sha256PasswordHasher hasher;
  domain::NewUser u;
  u.name = name;
  u.email = email;
  u.role = domain::Role::Employee;
  u.credentials = hasher.create("password123");
  u.createdAt = "2027-01-01T08:00:00Z";
  return users.insert(u).id;
}

domain::NewTicket makeTicket(long long creatorId, const std::string& title,
                             const std::string& createdAt,
                             domain::Priority priority = domain::Priority::Medium) {
  domain::NewTicket t;
  t.creatorId = creatorId;
  t.title = title;
  t.description = "Description";
  t.category = "Hardware";
  t.priority = priority;
  t.createdAt = createdAt;
  return t;
}

}  // namespace

// BR-02: a new ticket is Open and unassigned, and reads back with the creator name.
HELLHA_TEST(ticket_repository_insert_and_find) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  const long long creator = addUser(db, "Creator", "c@x.com");
  db::SqliteTicketRepository tickets(db);

  const auto saved = tickets.insert(makeTicket(creator, "Printer", "2027-01-02T09:00:00Z"));
  const auto found = tickets.findById(saved.id);

  HELLHA_ASSERT(found.has_value());
  HELLHA_ASSERT(found->title == "Printer");
  HELLHA_ASSERT(found->status == domain::TicketStatus::Open);
  HELLHA_ASSERT(found->creatorName == "Creator");
  HELLHA_ASSERT(!found->assigneeId.has_value());
  HELLHA_ASSERT(found->updatedAt == found->createdAt);
  HELLHA_ASSERT(!tickets.findById(saved.id + 100).has_value());
}

// BR-22: newest first, and id breaks ties.
HELLHA_TEST(ticket_repository_lists_newest_first) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  const long long creator = addUser(db, "Creator", "c@x.com");
  db::SqliteTicketRepository tickets(db);

  const auto newest = tickets.insert(makeTicket(creator, "A", "2027-01-03T09:00:00Z"));
  const auto oldest = tickets.insert(makeTicket(creator, "B", "2027-01-01T09:00:00Z"));
  const auto tie = tickets.insert(makeTicket(creator, "C", "2027-01-03T09:00:00Z"));

  const auto all = tickets.list(repo::TicketQuery{});
  HELLHA_ASSERT(all.size() == 3);
  HELLHA_ASSERT(all[0].id == tie.id);
  HELLHA_ASSERT(all[1].id == newest.id);
  HELLHA_ASSERT(all[2].id == oldest.id);
}

HELLHA_TEST(ticket_repository_filters) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  const long long first = addUser(db, "First", "a@x.com");
  const long long second = addUser(db, "Second", "b@x.com");
  db::SqliteTicketRepository tickets(db);

  const auto one =
      tickets.insert(makeTicket(first, "One", "2027-01-02T09:00:00Z", domain::Priority::Critical));
  const auto two = tickets.insert(makeTicket(second, "Two", "2027-01-02T10:00:00Z"));
  tickets.updateAssignee(one.id, second, "2027-01-03T09:00:00Z");

  repo::TicketQuery byCreator;
  byCreator.createdBy = first;
  HELLHA_ASSERT(tickets.list(byCreator).size() == 1);
  HELLHA_ASSERT(tickets.list(byCreator)[0].id == one.id);

  repo::TicketQuery byAssignee;
  byAssignee.assignedTo = second;
  HELLHA_ASSERT(tickets.list(byAssignee).size() == 1);
  HELLHA_ASSERT(tickets.list(byAssignee)[0].id == one.id);

  repo::TicketQuery unassigned;
  unassigned.unassignedOnly = true;
  HELLHA_ASSERT(tickets.list(unassigned).size() == 1);
  HELLHA_ASSERT(tickets.list(unassigned)[0].id == two.id);

  repo::TicketQuery combined;
  combined.status = domain::TicketStatus::Open;
  combined.priority = domain::Priority::Critical;
  HELLHA_ASSERT(tickets.list(combined).size() == 1);
  HELLHA_ASSERT(tickets.list(combined)[0].id == one.id);
}

HELLHA_TEST(ticket_repository_updates) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  const long long creator = addUser(db, "Creator", "c@x.com");
  const long long agent = addUser(db, "Agent", "g@x.com");
  db::SqliteTicketRepository tickets(db);
  const auto t = tickets.insert(makeTicket(creator, "VPN", "2027-01-02T09:00:00Z"));

  tickets.updateAssignee(t.id, agent, "2027-01-03T09:00:00Z");
  tickets.updatePriority(t.id, domain::Priority::High, "2027-01-03T10:00:00Z");
  tickets.updateStatus(t.id, domain::TicketStatus::InProgress, "2027-01-03T11:00:00Z");

  const auto found = tickets.findById(t.id);
  HELLHA_ASSERT(found->assigneeId == agent);
  HELLHA_ASSERT(found->assigneeName == std::string("Agent"));
  HELLHA_ASSERT(found->priority == domain::Priority::High);
  HELLHA_ASSERT(found->status == domain::TicketStatus::InProgress);
  HELLHA_ASSERT(found->updatedAt == "2027-01-03T11:00:00Z");
  HELLHA_ASSERT(found->createdAt == "2027-01-02T09:00:00Z");
}

// BR-16 and BR-23.
HELLHA_TEST(ticket_repository_counts) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  const long long creator = addUser(db, "Creator", "c@x.com");
  const long long agent = addUser(db, "Agent", "g@x.com");
  db::SqliteTicketRepository tickets(db);

  const auto empty = tickets.dashboardCounts();
  HELLHA_ASSERT(empty.open == 0 && empty.criticalNotClosed == 0);

  const auto a =
      tickets.insert(makeTicket(creator, "A", "2027-01-02T09:00:00Z", domain::Priority::Critical));
  const auto b =
      tickets.insert(makeTicket(creator, "B", "2027-01-02T10:00:00Z", domain::Priority::Critical));
  tickets.updateAssignee(a.id, agent, "2027-01-03T09:00:00Z");
  tickets.updateAssignee(b.id, agent, "2027-01-03T09:00:00Z");
  tickets.updateStatus(b.id, domain::TicketStatus::Closed, "2027-01-03T10:00:00Z");
  const auto c = tickets.insert(makeTicket(creator, "C", "2027-01-02T11:00:00Z"));
  const auto d = tickets.insert(makeTicket(creator, "D", "2027-01-02T12:00:00Z"));
  tickets.updateAssignee(c.id, agent, "2027-01-03T09:00:00Z");
  tickets.updateAssignee(d.id, agent, "2027-01-03T09:00:00Z");
  tickets.updateStatus(c.id, domain::TicketStatus::InProgress, "2027-01-03T10:00:00Z");
  tickets.updateStatus(d.id, domain::TicketStatus::Resolved, "2027-01-03T10:00:00Z");

  HELLHA_ASSERT(tickets.countActiveAssignedTo(agent) == 2);
  const auto counts = tickets.dashboardCounts();
  HELLHA_ASSERT(counts.open == 1);
  HELLHA_ASSERT(counts.closed == 1);
  HELLHA_ASSERT(counts.inProgress == 1 && counts.resolved == 1);
  HELLHA_ASSERT(counts.criticalNotClosed == 1);
}
