// Checks the interface PR itself: Result, enums vs schema, Session, Clock, and that every
// repository interface and service header compiles and can be wired together.
#include <fstream>
#include <sstream>
#include <type_traits>

#include "TestFramework.hpp"
#include "hellha/core/Clock.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/domain/Enums.hpp"
#include "hellha/domain/TicketId.hpp"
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

using namespace hellha;
using namespace hellha::domain;

HELLHA_TEST(result_holds_a_value_or_an_error) {
  Result<int> good = 42;
  HELLHA_ASSERT(good.ok() && good.value() == 42);
  Result<int> bad = makeError(ErrorCode::NotFound, "Ticket not found.");
  HELLHA_ASSERT(!bad.ok());
  HELLHA_ASSERT(bad.error().code == ErrorCode::NotFound);
  HELLHA_ASSERT(bad.error().message == "Ticket not found.");
}

HELLHA_TEST(result_void_and_wrong_access) {
  Result<void> done;
  HELLHA_ASSERT(done.ok());
  Result<void> failed = makeError(ErrorCode::Conflict, "Email already in use.");
  HELLHA_ASSERT(!failed.ok() && failed.error().code == ErrorCode::Conflict);

  Result<std::string> bad = makeError(ErrorCode::Internal, "x");
  bool threw = false;
  try {
    (void)bad.value();
  } catch (const std::logic_error&) {
    threw = true;
  }
  HELLHA_ASSERT(threw);  // reading a value from a failed Result is a programming error
}

// Drift guard: the enum text must match the CHECK constraints in database/schema.sql (BR-24..).
HELLHA_TEST(enum_strings_match_the_schema_and_round_trip) {
  std::ifstream in(HELLHA_SCHEMA_PATH);
  std::stringstream buf;
  buf << in.rdbuf();
  const std::string schema = buf.str();
  HELLHA_ASSERT(!schema.empty());
  auto inSchema = [&](const char* s) {
    return schema.find(std::string("'") + s + "'") != std::string::npos;
  };

  for (Role r : kAllRoles) {
    HELLHA_ASSERT(inSchema(toString(r)));
    HELLHA_ASSERT(parseRole(toString(r)) == r);
  }
  for (Priority p : kAllPriorities) {
    HELLHA_ASSERT(inSchema(toString(p)));
    HELLHA_ASSERT(parsePriority(toString(p)) == p);
  }
  for (TicketStatus s : kAllStatuses) {
    HELLHA_ASSERT(inSchema(toString(s)));
    HELLHA_ASSERT(parseStatus(toString(s)) == s);
  }
  for (HistoryEvent e : kAllHistoryEvents) {
    HELLHA_ASSERT(inSchema(toString(e)));
    HELLHA_ASSERT(parseHistoryEvent(toString(e)) == e);
  }
  HELLHA_ASSERT(!parseRole("admin").has_value());  // exact match only
  HELLHA_ASSERT(std::string(displayName(TicketStatus::InProgress)) == "In Progress");
  HELLHA_ASSERT(std::string(displayName(Role::SupportAgent)) == "Support Agent");
}

// BR-32, FR-21
HELLHA_TEST(session_rejects_until_started_and_after_end) {
  Session s;
  HELLHA_ASSERT(!s.isAuthenticated());
  auto r = s.require();
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::NotAuthenticated);

  s.start(Actor{7, "Ann", "ann@x", Role::Employee});
  HELLHA_ASSERT(s.require().ok() && s.require().value().userId == 7);
  s.end();
  HELLHA_ASSERT(!s.require().ok());
}

HELLHA_TEST(fixed_clock_returns_what_it_was_given) {
  FixedClock c("2027-01-02T09:30:00Z");
  HELLHA_ASSERT(c.nowUtc() == "2027-01-02T09:30:00Z");
  c.set("2027-01-03T00:00:00Z");
  HELLHA_ASSERT(c.nowUtc() == "2027-01-03T00:00:00Z");
}

namespace {
// Smallest possible implementations: if an interface changes shape, this stops compiling.
struct StubUsers : repo::IUserRepository {
  User insert(const NewUser&) override { return {}; }
  std::optional<User> findById(long long) const override { return std::nullopt; }
  std::optional<User> findByEmail(const std::string&) const override { return std::nullopt; }
  std::optional<UserWithCredentials> findCredentialsByEmail(const std::string&) const override {
    return std::nullopt;
  }
  std::vector<User> listAll() const override { return {}; }
  void setActive(long long, bool) override {}
};
struct StubTickets : repo::ITicketRepository {
  Ticket insert(const NewTicket&) override { return {}; }
  std::optional<Ticket> findById(long long) const override { return std::nullopt; }
  std::vector<Ticket> list(const repo::TicketQuery&) const override { return {}; }
  void updateStatus(long long, TicketStatus, const Timestamp&) override {}
  void updateAssignee(long long, long long, const Timestamp&) override {}
  void updatePriority(long long, Priority, const Timestamp&) override {}
  int countActiveAssignedTo(long long) const override { return 0; }
  DashboardCounts dashboardCounts() const override { return {}; }
};
struct StubComments : repo::ICommentRepository {
  Comment insert(const NewComment&) override { return {}; }
  std::vector<Comment> listForTicket(long long) const override { return {}; }
};
struct StubHistory : repo::IHistoryRepository {
  void append(const NewTicketHistory&) override {}
  std::vector<TicketHistory> listForTicket(long long) const override { return {}; }
};
struct StubTx : repo::ITransactionRunner {
  void run(const std::function<void()>& work) override { work(); }
};
struct StubHasher : IPasswordHasher {
  PasswordHash create(const std::string& p) const override { return {"salt", p}; }
  bool verify(const std::string& p, const PasswordHash& h) const override { return h.hash == p; }
};
}  // namespace

HELLHA_TEST(every_service_can_be_wired_from_the_interfaces) {
  static_assert(std::is_abstract_v<repo::IUserRepository>);
  static_assert(std::is_abstract_v<repo::ITicketRepository>);
  static_assert(std::is_abstract_v<repo::ICommentRepository>);
  static_assert(std::is_abstract_v<repo::IHistoryRepository>);
  static_assert(std::is_abstract_v<repo::ITransactionRunner>);

  StubUsers users;
  StubTickets tickets;
  StubComments comments;
  StubHistory history;
  StubTx tx;
  StubHasher hasher;
  FixedClock clock("2027-01-02T09:30:00Z");

  service::AuthService auth(users, hasher);
  service::UserService userSvc(users, tickets, hasher, clock);
  service::TicketService ticketSvc(tickets, users, history, tx, clock);
  service::CommentService commentSvc(tickets, comments, clock);
  service::HistoryService historySvc(tickets, history);
  service::DashboardService dashboard(tickets);
  (void)auth;
  (void)userSvc;
  (void)ticketSvc;
  (void)commentSvc;
  (void)historySvc;
  (void)dashboard;
  HELLHA_ASSERT(formatTicketId(9) == "HL-000009");  // domain helpers stay reachable from here
}
