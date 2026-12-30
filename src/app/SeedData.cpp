#include "hellha/app/SeedData.hpp"

#include <cstdio>
#include <string>

#include "hellha/core/Session.hpp"
#include "hellha/service/AuthService.hpp"
#include "hellha/service/TicketService.hpp"
#include "hellha/service/UserService.hpp"

namespace hellha::app {

namespace {

using domain::Priority;
using domain::Role;
using domain::TicketStatus;

// Starts at 2026-12-15T09:00:00Z and moves one minute forward on every call, so each record gets a
// distinct, repeatable timestamp (BR-27).
class SeedClock final : public Clock {
 public:
  Timestamp nowUtc() const override {
    const int minutes = 9 * 60 + step_++;
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "2026-12-15T%02d:%02d:00Z", minutes / 60, minutes % 60);
    return buffer;
  }

 private:
  mutable int step_ = 0;
};

// A seed step that fails is a bug in this file: stop and roll everything back.
template <typename T>
T check(Result<T> result, const std::string& step) {
  if (!result) throw StorageError("SeedData: " + step + ": " + result.error().message);
  return result.value();
}

struct SeedUser {
  const char* name;
  const char* email;
  Role role;
};

// PRD keys in brackets.
constexpr SeedUser kAdmin = {"Mohammad", "mohammad@hellha.local",
                             Role::Administrator};                               // admin_demo
constexpr SeedUser kAgent = {"Ali", "ali@hellha.local", Role::SupportAgent};     // agent_demo
constexpr SeedUser kAgentB = {"Ehab", "ehab@hellha.local", Role::SupportAgent};  // agent_b
constexpr SeedUser kInactive = {"Ahmed", "ahmed@hellha.local",
                                Role::SupportAgent};                              // agent_inactive
constexpr SeedUser kEmployeeA = {"Reham", "reham@hellha.local", Role::Employee};  // employee_a
constexpr SeedUser kEmployeeB = {"Habiba", "habiba@hellha.local", Role::Employee};  // employee_b

service::NewUserRequest request(const SeedUser& u) {
  return {u.name, u.email, u.role, kDemoPassword};
}

struct SeedTicket {
  const char* title;
  const char* description;
  const char* category;
  Priority priority;
};

// HL-000002 .. HL-000008, all created by employee_a (Section 17).
constexpr SeedTicket kEmployeeATickets[] = {
    {"Cannot connect to office Wi-Fi", "My laptop sees the network but never gets an address.",
     "Network", Priority::High},  // HL-000002
    {"Outlook keeps asking for my password", "The prompt comes back every few minutes.", "Email",
     Priority::Medium},  // HL-000003
    {"Printer shows a paper jam", "The second-floor printer reports a jam but has no paper stuck.",
     "Hardware", Priority::Medium},  // HL-000004
    {"Access to the shared HR drive", "I need read access to the HR folder for onboarding.",
     "Access", Priority::Low},  // HL-000005
    {"VPN disconnects often", "The VPN drops every ten minutes when working from home.", "Network",
     Priority::High},  // HL-000006
    {"Excel crashes on large files", "Excel closes when I open the monthly report.", "Software",
     Priority::Medium},  // HL-000007
    {"Monitor flickers after update", "The external monitor flickers since the last update.",
     "Hardware", Priority::Low},  // HL-000008
};

}  // namespace

void seedDemoData(repo::IUserRepository& users, repo::ITicketRepository& tickets,
                  repo::IHistoryRepository& history, repo::ITransactionRunner& tx,
                  const IPasswordHasher& hasher) {
  SeedClock clock;
  service::AuthService auth(users, hasher);
  service::UserService userService(users, tickets, hasher, clock);
  service::TicketService ticketService(tickets, users, history, tx, clock);

  auto login = [&](const SeedUser& u) {
    Session session;
    check(auth.login(session, u.email, kDemoPassword), std::string("log in ") + u.email);
    return session;
  };

  tx.run([&] {
    // Accounts: the bootstrap admin first, then everyone else through the admin's session.
    check(userService.createInitialAdmin(request(kAdmin)), "create initial admin");
    const Session admin = login(kAdmin);
    const auto agent = check(userService.createUser(admin, request(kAgent)), "create agent_demo");
    check(userService.createUser(admin, request(kAgentB)), "create agent_b");
    const auto inactive =
        check(userService.createUser(admin, request(kInactive)), "create agent_inactive");
    check(userService.createUser(admin, request(kEmployeeA)), "create employee_a");
    check(userService.createUser(admin, request(kEmployeeB)), "create employee_b");
    check(userService.deactivate(admin, inactive.id), "deactivate agent_inactive");

    // HL-000001: employee_b's private ticket (TC-05).
    const Session employeeB = login(kEmployeeB);
    check(ticketService.create(employeeB, {"Laptop battery drains quickly",
                                           "The battery goes from full to empty in two hours.",
                                           "Hardware", Priority::Medium}),
          "create HL-000001");

    // HL-000002 .. HL-000008: employee_a.
    const Session employeeA = login(kEmployeeA);
    long long ids[9] = {};
    for (int i = 0; i < 7; ++i) {
      const auto& t = kEmployeeATickets[i];
      ids[i + 2] =
          check(ticketService.create(employeeA, {t.title, t.description, t.category, t.priority}),
                "create employee_a ticket")
              .id;
    }

    // HL-000004, 6, 7, 8 assigned to agent_demo; 7 In Progress, 8 Resolved.
    for (const int n : {4, 6, 7, 8}) {
      check(ticketService.assign(admin, ids[n], agent.id), "assign HL-00000" + std::to_string(n));
    }
    const Session agentSession = login(kAgent);
    check(ticketService.changeStatus(agentSession, ids[7], TicketStatus::InProgress),
          "HL-000007 In Progress");
    check(ticketService.changeStatus(agentSession, ids[8], TicketStatus::InProgress),
          "HL-000008 In Progress");
    check(ticketService.changeStatus(agentSession, ids[8], TicketStatus::Resolved),
          "HL-000008 Resolved");
  });
}

}  // namespace hellha::app
