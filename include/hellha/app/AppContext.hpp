#pragma once
// Composition root (NFR-06). The ONLY place that creates concrete repositories, the clock, the
// hasher and the services. Screens receive an AppContext& and use the services; they never name a
// concrete class.
//
// Member order is construction order: services hold references to the objects above them.
#include <functional>
#include <memory>
#include <string>

#include "hellha/core/Clock.hpp"
#include "hellha/core/PasswordHasher.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/repo/ICommentRepository.hpp"
#include "hellha/repo/IHistoryRepository.hpp"
#include "hellha/repo/ITicketRepository.hpp"
#include "hellha/repo/ITransactionRunner.hpp"
#include "hellha/repo/IUserRepository.hpp"
#include "hellha/service/AuthService.hpp"
#include "hellha/service/CommentService.hpp"
#include "hellha/service/DashboardService.hpp"
#include "hellha/service/HistoryService.hpp"
#include "hellha/service/TicketService.hpp"
#include "hellha/service/UserService.hpp"

namespace hellha::app {

// Login / logout go through these so the UI does not change when AuthService lands: today they
// point at placeholders (src/app/Placeholders.hpp), then at auth.login / auth.logout.
using LoginFn =
    std::function<Result<Actor>(Session&, const std::string& email, const std::string& password)>;
using LogoutFn = std::function<void(Session&)>;

struct AppContext {
  // dbPath may be ":memory:" (tests). Opens the database and applies the embedded
  // database/schema.sql.
  explicit AppContext(const std::string& dbPath);
  AppContext(const AppContext&) = delete;
  AppContext& operator=(const AppContext&) = delete;

  db::Database db;

  std::unique_ptr<Clock> clock;
  std::unique_ptr<IPasswordHasher> hasher;

  std::unique_ptr<repo::IUserRepository> users;
  std::unique_ptr<repo::ITicketRepository> tickets;
  std::unique_ptr<repo::ICommentRepository> comments;
  std::unique_ptr<repo::IHistoryRepository> history;
  std::unique_ptr<repo::ITransactionRunner> tx;

  service::AuthService auth;
  service::UserService userService;
  service::TicketService ticketService;
  service::CommentService commentService;
  service::HistoryService historyService;
  service::DashboardService dashboardService;

  LoginFn login;
  LogoutFn logout;
};

std::unique_ptr<AppContext> makeAppContext(const std::string& dbPath);

}  // namespace hellha::app
