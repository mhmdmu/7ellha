#include <stdexcept>
#include <string>
#include <vector>

#include "TestFramework.hpp"
#include "hellha/core/Clock.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/core/Sha256PasswordHasher.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/repo/ITicketRepository.hpp"
#include "hellha/service/UserService.hpp"

using namespace hellha;

namespace {

// Only countActiveAssignedTo matters here (BR-16 guard); the rest is never called.
class FakeTicketRepository final : public repo::ITicketRepository {
 public:
  int activeTickets = 0;

  domain::Ticket insert(const domain::NewTicket&) override { throw std::logic_error("not used"); }
  std::optional<domain::Ticket> findById(long long) const override { return std::nullopt; }
  std::vector<domain::Ticket> list(const repo::TicketQuery&) const override { return {}; }
  void updateStatus(long long, domain::TicketStatus, const Timestamp&) override {}
  void updateAssignee(long long, long long, const Timestamp&) override {}
  void updatePriority(long long, domain::Priority, const Timestamp&) override {}
  int countActiveAssignedTo(long long) const override { return activeTickets; }
  domain::DashboardCounts dashboardCounts() const override { throw std::logic_error("not used"); }
};

struct Fixture {
  db::Database database{":memory:"};
  db::SqliteUserRepository users;
  FakeTicketRepository tickets;
  Sha256PasswordHasher hasher;
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::UserService svc;

  Fixture() : users(database), svc(users, tickets, hasher, clock) {
    database.apply_schema_file(HELLHA_SCHEMA_PATH);
  }
};

domain::User addUser(Fixture& fx, const std::string& email, domain::Role role) {
  domain::NewUser u;
  u.name = "Seeded";
  u.email = email;  // already normalized, as the repository expects
  u.role = role;
  u.credentials = fx.hasher.create("password123");
  u.createdAt = "2027-01-02T09:30:00Z";
  return fx.users.insert(u);
}

Session sessionFor(domain::Role role, long long userId) {
  Actor actor;
  actor.userId = userId;
  actor.name = "Actor";
  actor.email = "actor@x.com";
  actor.role = role;
  Session session;
  session.start(actor);
  return session;
}

service::NewUserRequest makeRequest(const std::string& email) {
  service::NewUserRequest r;
  r.name = "New User";
  r.email = email;
  r.role = domain::Role::SupportAgent;
  r.password = "password123";
  return r;
}

}  // namespace

// FR-04, BR-17, BR-33: admin creates an account; name/email are cleaned, password is hashed.
HELLHA_TEST(create_user_by_admin_normalizes_and_hashes) {
  Fixture fx;
  Session admin = sessionFor(domain::Role::Administrator, 1);
  auto req = makeRequest("  New@X.com ");
  req.name = "  New User ";

  auto r = fx.svc.createUser(admin, req);
  HELLHA_ASSERT(r.ok());
  HELLHA_ASSERT(r.value().name == "New User");
  HELLHA_ASSERT(r.value().email == "new@x.com");
  HELLHA_ASSERT(r.value().role == domain::Role::SupportAgent);
  HELLHA_ASSERT(r.value().active);
  HELLHA_ASSERT(r.value().createdAt == "2027-01-02T09:30:00Z");

  auto stored = fx.users.findCredentialsByEmail("new@x.com");
  HELLHA_ASSERT(stored.has_value());
  HELLHA_ASSERT(fx.hasher.verify("password123", stored->credentials));
  HELLHA_ASSERT(fx.database.scalar_int(
                    "SELECT count(*) FROM users WHERE password_hash = 'password123';") == 0);
}

// FR-03, FR-04: only administrators manage accounts.
HELLHA_TEST(account_operations_require_admin) {
  Fixture fx;
  auto target = addUser(fx, "t@x.com", domain::Role::Employee);

  for (auto role : {domain::Role::Employee, domain::Role::SupportAgent}) {
    Session s = sessionFor(role, 50);
    auto created = fx.svc.createUser(s, makeRequest("a@x.com"));
    auto listed = fx.svc.listUsers(s);
    auto agents = fx.svc.listActiveAgents(s);
    auto deactivated = fx.svc.deactivate(s, target.id);
    auto reactivated = fx.svc.reactivate(s, target.id);
    HELLHA_ASSERT(!created.ok() && created.error().code == ErrorCode::PermissionDenied);
    HELLHA_ASSERT(!listed.ok() && listed.error().code == ErrorCode::PermissionDenied);
    HELLHA_ASSERT(!agents.ok() && agents.error().code == ErrorCode::PermissionDenied);
    HELLHA_ASSERT(!deactivated.ok() && deactivated.error().code == ErrorCode::PermissionDenied);
    HELLHA_ASSERT(!reactivated.ok() && reactivated.error().code == ErrorCode::PermissionDenied);
  }
  HELLHA_ASSERT(fx.database.scalar_int("SELECT count(*) FROM users;") == 1);
  HELLHA_ASSERT(fx.users.findById(target.id)->active);
}

// BR-32: no session, no access.
HELLHA_TEST(account_operations_require_login) {
  Fixture fx;
  Session none;
  auto created = fx.svc.createUser(none, makeRequest("a@x.com"));
  auto listed = fx.svc.listUsers(none);
  HELLHA_ASSERT(!created.ok() && created.error().code == ErrorCode::NotAuthenticated);
  HELLHA_ASSERT(!listed.ok() && listed.error().code == ErrorCode::NotAuthenticated);
  HELLHA_ASSERT(fx.database.scalar_int("SELECT count(*) FROM users;") == 0);
}

// BR-33: the email stays unique even when its owner is deactivated.
HELLHA_TEST(create_user_rejects_duplicate_email_even_if_deactivated) {
  Fixture fx;
  Session admin = sessionFor(domain::Role::Administrator, 1);
  auto existing = addUser(fx, "a@x.com", domain::Role::Employee);
  fx.users.setActive(existing.id, false);

  auto r = fx.svc.createUser(admin, makeRequest(" A@X.com "));
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::Conflict);
  HELLHA_ASSERT(fx.database.scalar_int("SELECT count(*) FROM users;") == 1);
}

// BR-18 and required fields: invalid input is rejected, exactly 8 characters is accepted.
HELLHA_TEST(create_user_validates_input) {
  Fixture fx;
  Session admin = sessionFor(domain::Role::Administrator, 1);

  auto noName = makeRequest("a@x.com");
  noName.name = "   ";
  auto noEmail = makeRequest("   ");
  auto shortPassword = makeRequest("a@x.com");
  shortPassword.password = "1234567";

  for (const auto& req : {noName, noEmail, shortPassword}) {
    auto r = fx.svc.createUser(admin, req);
    HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::ValidationFailed);
  }
  HELLHA_ASSERT(fx.database.scalar_int("SELECT count(*) FROM users;") == 0);

  auto boundary = makeRequest("a@x.com");
  boundary.password = "12345678";
  HELLHA_ASSERT(fx.svc.createUser(admin, boundary).ok());
}

// BR-15: an admin cannot deactivate their own account.
HELLHA_TEST(deactivate_rejects_own_account) {
  Fixture fx;
  auto adminUser = addUser(fx, "admin@x.com", domain::Role::Administrator);
  Session admin = sessionFor(domain::Role::Administrator, adminUser.id);

  auto r = fx.svc.deactivate(admin, adminUser.id);
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::Conflict);
  HELLHA_ASSERT(fx.users.findById(adminUser.id)->active);
}

// BR-16: an agent with Open/In Progress tickets cannot be deactivated; without them they can.
HELLHA_TEST(deactivate_blocks_agent_with_active_tickets) {
  Fixture fx;
  auto adminUser = addUser(fx, "admin@x.com", domain::Role::Administrator);
  auto agent = addUser(fx, "agent@x.com", domain::Role::SupportAgent);
  Session admin = sessionFor(domain::Role::Administrator, adminUser.id);

  fx.tickets.activeTickets = 2;
  auto blocked = fx.svc.deactivate(admin, agent.id);
  HELLHA_ASSERT(!blocked.ok() && blocked.error().code == ErrorCode::Conflict);
  HELLHA_ASSERT(fx.users.findById(agent.id)->active);

  fx.tickets.activeTickets = 0;
  auto done = fx.svc.deactivate(admin, agent.id);
  HELLHA_ASSERT(done.ok() && !done.value().active);
  HELLHA_ASSERT(!fx.users.findById(agent.id)->active);
}

// BR-20: employees can always be deactivated, even with Open tickets.
HELLHA_TEST(deactivate_allows_employee_with_open_tickets) {
  Fixture fx;
  auto adminUser = addUser(fx, "admin@x.com", domain::Role::Administrator);
  auto employee = addUser(fx, "emp@x.com", domain::Role::Employee);
  Session admin = sessionFor(domain::Role::Administrator, adminUser.id);

  fx.tickets.activeTickets = 5;
  auto r = fx.svc.deactivate(admin, employee.id);
  HELLHA_ASSERT(r.ok() && !r.value().active);
  HELLHA_ASSERT(!fx.users.findById(employee.id)->active);
}

// BR-19, BR-17: reactivation keeps the original role.
HELLHA_TEST(reactivate_keeps_original_role) {
  Fixture fx;
  auto adminUser = addUser(fx, "admin@x.com", domain::Role::Administrator);
  auto agent = addUser(fx, "agent@x.com", domain::Role::SupportAgent);
  Session admin = sessionFor(domain::Role::Administrator, adminUser.id);

  HELLHA_ASSERT(fx.svc.deactivate(admin, agent.id).ok());
  auto r = fx.svc.reactivate(admin, agent.id);
  HELLHA_ASSERT(r.ok() && r.value().active);
  HELLHA_ASSERT(r.value().role == domain::Role::SupportAgent);
  HELLHA_ASSERT(fx.users.findById(agent.id)->role == domain::Role::SupportAgent);
  HELLHA_ASSERT(fx.users.findById(agent.id)->active);
}

// Unknown ids give NotFound.
HELLHA_TEST(deactivate_and_reactivate_unknown_user) {
  Fixture fx;
  Session admin = sessionFor(domain::Role::Administrator, 1);
  auto d = fx.svc.deactivate(admin, 999);
  auto r = fx.svc.reactivate(admin, 999);
  HELLHA_ASSERT(!d.ok() && d.error().code == ErrorCode::NotFound);
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::NotFound);
}

// FR-04, BR-04: list all accounts; the picker lists active Support Agents only.
HELLHA_TEST(list_users_and_active_agents) {
  Fixture fx;
  auto adminUser = addUser(fx, "admin@x.com", domain::Role::Administrator);
  auto agent1 = addUser(fx, "a1@x.com", domain::Role::SupportAgent);
  auto agent2 = addUser(fx, "a2@x.com", domain::Role::SupportAgent);
  addUser(fx, "e@x.com", domain::Role::Employee);
  fx.users.setActive(agent2.id, false);
  Session admin = sessionFor(domain::Role::Administrator, adminUser.id);

  auto all = fx.svc.listUsers(admin);
  HELLHA_ASSERT(all.ok() && all.value().size() == 4);

  auto agents = fx.svc.listActiveAgents(admin);
  HELLHA_ASSERT(agents.ok() && agents.value().size() == 1 && agents.value()[0].id == agent1.id);
}
// BR-21, BR-31: the bootstrap works once, on an empty users table, and always makes an admin.
HELLHA_TEST(create_initial_admin_only_on_empty_table) {
  Fixture fx;
  auto request = makeRequest("  Boss@X.com ");
  request.role = domain::Role::Employee;  // ignored: the bootstrap always creates an admin

  const auto first = fx.svc.createInitialAdmin(request);
  HELLHA_ASSERT(first.ok());
  HELLHA_ASSERT(first.value().role == domain::Role::Administrator);
  HELLHA_ASSERT(first.value().email == "boss@x.com");

  const auto second = fx.svc.createInitialAdmin(makeRequest("other@x.com"));
  HELLHA_ASSERT(!second.ok());
  HELLHA_ASSERT(second.error().code == ErrorCode::Conflict);
  HELLHA_ASSERT(fx.users.listAll().size() == 1);
}

HELLHA_TEST(create_initial_admin_validates_input) {
  Fixture fx;
  auto shortPassword = makeRequest("boss@x.com");
  shortPassword.password = "short";

  const auto result = fx.svc.createInitialAdmin(shortPassword);
  HELLHA_ASSERT(!result.ok());
  HELLHA_ASSERT(result.error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(fx.users.listAll().empty());
}
