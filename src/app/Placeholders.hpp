#pragma once
// =================================================================================================
// PLACEHOLDERS (temporary). DELETE THIS FILE once the real implementations are merged.
//
// Users already use the real SqliteUserRepository + Sha256PasswordHasher (HLH-17). Still missing:
// AuthService::login/logout, SystemClock, SeedData and the ticket/comment/history repositories.
// These placeholders let the app start and route every role to its home menu (HLH-14). Each one is
// replaced in src/app/AppContext.cpp as its owner's PR lands:
//   placeholderLogin / placeholderLogout      -> AuthService::login / logout          (Habiba)
//   seedDemoUsersIfEmpty                      -> SeedData (hellha --reset-demo)
//   PlaceholderClock                          -> SystemClock                          (Mohammad)
//   Placeholder{Tickets,Comments,History,Tx}  -> SQLite repositories + transaction runner
//
// Demo accounts, written to an empty database on first start (all with password "demo1234"):
//   admin_demo@hellha.local      Administrator
//   agent_demo@hellha.local      Support Agent
//   employee_a@hellha.local      Employee
//   agent_inactive@hellha.local  Support Agent, deactivated (cannot log in, BR-19)
// =================================================================================================
#include <algorithm>
#include <cctype>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "hellha/core/Clock.hpp"
#include "hellha/core/PasswordHasher.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/repo/ICommentRepository.hpp"
#include "hellha/repo/IHistoryRepository.hpp"
#include "hellha/repo/ITicketRepository.hpp"
#include "hellha/repo/ITransactionRunner.hpp"
#include "hellha/repo/IUserRepository.hpp"

namespace hellha::app::placeholder {

inline const char* const kDemoPassword = "demo1234";
inline const char* const kSeedTime = "2026-12-15T09:00:00Z";

class PlaceholderClock final : public Clock {
 public:
  Timestamp nowUtc() const override { return kSeedTime; }
};

// Puts the demo accounts into an EMPTY users table through the real repository and hasher (salted
// SHA-256, NFR-05). Does nothing if any user exists, like createInitialAdmin (BR-21).
inline void seedDemoUsersIfEmpty(repo::IUserRepository& users, const IPasswordHasher& hasher) {
  if (!users.listAll().empty()) return;
  struct Demo {
    const char* name;
    domain::Role role;
    bool active;
  };
  const Demo demos[] = {{"admin_demo", domain::Role::Administrator, true},
                        {"agent_demo", domain::Role::SupportAgent, true},
                        {"employee_a", domain::Role::Employee, true},
                        {"agent_inactive", domain::Role::SupportAgent, false}};
  for (const auto& d : demos) {
    auto u = users.insert(domain::NewUser{d.name, std::string(d.name) + "@hellha.local", d.role,
                                          hasher.create(kDemoPassword), kSeedTime});
    if (!d.active) users.setActive(u.id, false);
  }
}

struct PlaceholderTickets final : repo::ITicketRepository {
  domain::Ticket insert(const domain::NewTicket&) override { return {}; }
  std::optional<domain::Ticket> findById(long long) const override { return std::nullopt; }
  std::vector<domain::Ticket> list(const repo::TicketQuery&) const override { return {}; }
  void updateStatus(long long, domain::TicketStatus, const Timestamp&) override {}
  void updateAssignee(long long, long long, const Timestamp&) override {}
  void updatePriority(long long, domain::Priority, const Timestamp&) override {}
  int countActiveAssignedTo(long long) const override { return 0; }
  domain::DashboardCounts dashboardCounts() const override { return {}; }
};
struct PlaceholderComments final : repo::ICommentRepository {
  domain::Comment insert(const domain::NewComment&) override { return {}; }
  std::vector<domain::Comment> listForTicket(long long) const override { return {}; }
};
struct PlaceholderHistory final : repo::IHistoryRepository {
  void append(const domain::NewTicketHistory&) override {}
  std::vector<domain::TicketHistory> listForTicket(long long) const override { return {}; }
};
struct PlaceholderTx final : repo::ITransactionRunner {
  void run(const std::function<void()>& work) override { work(); }
};

// Same contract as AuthService::login: BR-33 normalization, one generic error for every failure
// (FR-02), deactivated accounts rejected (BR-19), session untouched on failure.
inline Result<Actor> placeholderLogin(const repo::IUserRepository& users,
                                      const IPasswordHasher& hasher, Session& session,
                                      const std::string& email, const std::string& password) {
  auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
  std::string e = email;
  e.erase(e.begin(), std::find_if_not(e.begin(), e.end(), isSpace));
  e.erase(std::find_if_not(e.rbegin(), e.rend(), isSpace).base(), e.end());
  std::transform(e.begin(), e.end(), e.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

  auto found = users.findCredentialsByEmail(e);
  if (!found || !found->user.active || !hasher.verify(password, found->credentials))
    return makeError(ErrorCode::InvalidCredentials, "Invalid email or password.");

  Actor actor{found->user.id, found->user.name, found->user.email, found->user.role};
  session.start(actor);
  return actor;
}

inline void placeholderLogout(Session& session) { session.end(); }

}  // namespace hellha::app::placeholder
