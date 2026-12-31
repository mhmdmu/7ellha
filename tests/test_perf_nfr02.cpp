// HLH-45 / NFR-02: with up to 1,000 demo tickets, list, search and filter finish within 1 second.
// The test builds 1,000 tickets, times each operation through TicketService, prints the timings
// as a Markdown table (copy it into docs/performance/NFR-02-results.md) and fails if any
// operation takes 1 second or more.
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/domain/TicketId.hpp"
#include "hellha/service/TicketService.hpp"

using namespace hellha;

namespace {

constexpr int kTicketCount = 1000;
constexpr int kRuns = 20;            // measured runs per operation (after one warm-up run)
constexpr double kLimitMs = 1000.0;  // NFR-02: one second

struct Row {
  std::string name;
  std::size_t expected = 0;
  std::size_t actual = 0;
  double averageMs = 0;
  double worstMs = 0;
};

// Runs fn once to warm up, then kRuns times, and records the average and the worst time.
// fn returns how many rows the operation produced.
template <typename Fn>
Row measure(const std::string& name, std::size_t expected, Fn&& fn) {
  Row row;
  row.name = name;
  row.expected = expected;
  row.actual = fn();

  double total = 0;
  for (int run = 0; run < kRuns; ++run) {
    const auto start = std::chrono::steady_clock::now();
    fn();
    const auto stop = std::chrono::steady_clock::now();
    const double ms = std::chrono::duration<double, std::milli>(stop - start).count();
    total += ms;
    if (ms > row.worstMs) row.worstMs = ms;
  }
  row.averageMs = total / kRuns;
  return row;
}

std::string timestamp(int minuteOfDay) {
  char buffer[32];
  std::snprintf(buffer, sizeof buffer, "2027-01-01T%02d:%02d:00Z", minuteOfDay / 60,
                minuteOfDay % 60);
  return buffer;
}

struct Bench {
  db::Database database;
  db::SqliteUserRepository users;
  db::SqliteTicketRepository tickets;
  db::SqliteHistoryRepository history;
  db::SqliteTransactionRunner tx;
  FixedClock clock;
  service::TicketService service;
  Session admin;
  Session employee;
  Session agent;

  // What the seeding loop produced, so the test can check the results are really correct.
  std::size_t employeeTickets = 0;  // created by employee id 4
  std::size_t agentTickets = 0;     // assigned to agent id 2
  std::size_t openTickets = 0;
  std::size_t criticalTickets = 0;
  std::size_t openCriticalTickets = 0;

  explicit Bench(const std::string& location)
      : database(location.c_str()),
        users(database),
        tickets(database),
        history(database),
        tx(database),
        clock("2027-01-02T09:30:00Z"),
        service(tickets, users, history, tx, clock) {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
    seed();
    admin.start({1, "Admin", "admin@example.com", domain::Role::Administrator});
    agent.start({2, "Agent1", "agent1@example.com", domain::Role::SupportAgent});
    employee.start({4, "Employee1", "employee1@example.com", domain::Role::Employee});
  }

  // Users 1..6: one admin, two agents, three employees. Then 1,000 tickets spread over the
  // three employees, all four statuses and all four priorities.
  void seed() {
    database.exec(
        "INSERT INTO users(name,email,password_hash,salt,role,created_at) VALUES"
        "('Admin','admin@example.com','h','s','Administrator','2027-01-01T08:00:00Z'),"
        "('Agent1','agent1@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('Agent2','agent2@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
        "('Employee1','employee1@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('Employee2','employee2@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
        "('Employee3','employee3@example.com','h','s','Employee','2027-01-01T08:00:00Z');");

    const domain::TicketStatus statuses[] = {
        domain::TicketStatus::Open, domain::TicketStatus::InProgress,
        domain::TicketStatus::Resolved, domain::TicketStatus::Closed};
    const domain::Priority priorities[] = {domain::Priority::Low, domain::Priority::Medium,
                                           domain::Priority::High, domain::Priority::Critical};

    database.exec("BEGIN;");  // one transaction for the setup, so it is fast on a real file
    for (int i = 0; i < kTicketCount; ++i) {
      const long long creator = 4 + i % 3;
      const auto status = statuses[i % 4];
      const auto priority = priorities[(i / 4) % 4];
      const std::string created = timestamp(i);

      domain::NewTicket ticket;
      ticket.creatorId = creator;
      ticket.title = "Ticket " + std::to_string(i);
      ticket.description = "Demo ticket for the speed check";
      ticket.category = "Hardware";
      ticket.priority = priority;
      ticket.createdAt = created;
      const auto saved = tickets.insert(ticket);

      if (status != domain::TicketStatus::Open) {
        const long long agentId = 2 + (i / 4) % 2;
        tickets.updateAssignee(saved.id, agentId, created);
        tickets.updateStatus(saved.id, status, created);
        if (agentId == 2) ++agentTickets;
      }
      if (creator == 4) ++employeeTickets;
      if (status == domain::TicketStatus::Open) ++openTickets;
      if (priority == domain::Priority::Critical) ++criticalTickets;
      if (status == domain::TicketStatus::Open && priority == domain::Priority::Critical) {
        ++openCriticalTickets;
      }
    }
    database.exec("COMMIT;");
  }

  std::size_t listCount(const Session& session, service::TicketListView view,
                        const service::TicketFilter& filter) {
    const auto result = service.list(session, view, filter);
    return result.ok() ? result.value().size() : 0;
  }

  std::vector<Row> run() {
    using service::TicketListView;
    std::vector<Row> rows;

    rows.push_back(measure("List all tickets (admin)", kTicketCount,
                           [&] { return listCount(admin, TicketListView::Default, {}); }));
    rows.push_back(measure("List own tickets (employee)", employeeTickets,
                           [&] { return listCount(employee, TicketListView::Default, {}); }));
    rows.push_back(measure("List assigned tickets (agent)", agentTickets,
                           [&] { return listCount(agent, TicketListView::Default, {}); }));
    rows.push_back(measure("List unassigned queue (admin)", openTickets,
                           [&] { return listCount(admin, TicketListView::UnassignedQueue, {}); }));

    service::TicketFilter byStatus;
    byStatus.status = domain::TicketStatus::Open;
    rows.push_back(measure("Filter by status Open (admin)", openTickets,
                           [&] { return listCount(admin, TicketListView::Default, byStatus); }));

    service::TicketFilter byPriority;
    byPriority.priority = domain::Priority::Critical;
    rows.push_back(measure("Filter by priority Critical (admin)", criticalTickets,
                           [&] { return listCount(admin, TicketListView::Default, byPriority); }));

    service::TicketFilter both;
    both.status = domain::TicketStatus::Open;
    both.priority = domain::Priority::Critical;
    rows.push_back(measure("Filter by status + priority (admin)", openCriticalTickets,
                           [&] { return listCount(admin, TicketListView::Default, both); }));

    const std::string displayId = domain::formatTicketId(kTicketCount / 2);
    rows.push_back(measure("Search by ticket ID (admin)", 1, [&] {
      return service.findByDisplayId(admin, displayId).ok() ? std::size_t{1} : std::size_t{0};
    }));

    return rows;
  }
};

void printTable(const std::string& title, const std::vector<Row>& rows) {
  std::printf("\n### %s (%d tickets, %d runs each)\n\n", title.c_str(), kTicketCount, kRuns);
  std::printf("| Operation | Rows returned | Average (ms) | Worst (ms) |\n");
  std::printf("|---|---|---|---|\n");
  for (const auto& row : rows) {
    std::printf("| %s | %zu | %.3f | %.3f |\n", row.name.c_str(), row.actual, row.averageMs,
                row.worstMs);
  }
  std::printf("\n");
}

void removeDatabaseFiles(const std::filesystem::path& file) {
  std::error_code ignored;
  for (const char* suffix : {"", "-journal", "-wal", "-shm"}) {
    std::filesystem::remove(file.string() + suffix, ignored);
  }
}

}  // namespace

// NFR-02 (HLH-45): list, search and filter with 1,000 tickets finish within 1 second.
HELLHA_TEST(nfr02_speed_check_with_1000_tickets) {
  const auto file = std::filesystem::temp_directory_path() / "hellha_nfr02_speed_check.db";
  removeDatabaseFiles(file);

  const auto inMemory = Bench(":memory:").run();
  const auto onDisk = Bench(file.string()).run();
  removeDatabaseFiles(file);

  printTable("In-memory database", inMemory);
  printTable("Database file on disk (like the real application)", onDisk);

  for (const auto* rows : {&inMemory, &onDisk}) {
    for (const auto& row : *rows) {
      HELLHA_ASSERT(row.actual == row.expected);  // the operation returned the right rows
      HELLHA_ASSERT(row.worstMs < kLimitMs);      // and finished in under one second
    }
  }
}