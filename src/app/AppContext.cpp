#include "hellha/app/AppContext.hpp"

#include "Placeholders.hpp"
#include "hellha/app/SeedData.hpp"
#include "hellha/core/Sha256PasswordHasher.hpp"
#include "hellha/db/SqliteCommentRepository.hpp"
#include "hellha/db/SqliteHistoryRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/db/SqliteTransactionRunner.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/db/schema_sql.hpp"

namespace hellha::app {

// Swap each placeholder::* for the real class here as its PR lands (see Placeholders.hpp).
AppContext::AppContext(const std::string& dbPath)
    : db(dbPath),
      clock(std::make_unique<SystemClock>()),
      hasher(std::make_unique<Sha256PasswordHasher>()),
      users(std::make_unique<db::SqliteUserRepository>(db)),
      tickets(std::make_unique<db::SqliteTicketRepository>(db)),
      comments(std::make_unique<db::SqliteCommentRepository>(db)),
      history(std::make_unique<db::SqliteHistoryRepository>(db)),
      tx(std::make_unique<db::SqliteTransactionRunner>(db)),
      auth(*users, *hasher),
      userService(*users, *tickets, *hasher, *clock),
      ticketService(*tickets, *users, *history, *tx, *clock),
      commentService(*tickets, *comments, *clock),
      historyService(*tickets, *history),
      dashboardService(*tickets) {
  db.exec(db::kSchemaSql);
  if (users->listAll().empty()) seedDemoData(*users, *tickets, *history, *tx, *hasher);  // BR-21
  // Becomes: login = [this](Session& s, const std::string& e, const std::string& p) {
  //   return auth.login(s, e, p); };   logout = [this](Session& s) { auth.logout(s); };
  login = [this](Session& s, const std::string& e, const std::string& p) {
    return placeholder::placeholderLogin(*users, *hasher, s, e, p);
  };
  logout = placeholder::placeholderLogout;
}

std::unique_ptr<AppContext> makeAppContext(const std::string& dbPath) {
  return std::make_unique<AppContext>(dbPath);
}

}  // namespace hellha::app
