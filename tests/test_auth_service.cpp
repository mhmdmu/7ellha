#include "TestFramework.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/core/Sha256PasswordHasher.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteUserRepository.hpp"
#include "hellha/service/AuthService.hpp"

using namespace hellha;

namespace {
void addUser(repo::IUserRepository& users, const IPasswordHasher& hasher, const std::string& email,
             const std::string& password, domain::Role role) {
  domain::NewUser u;
  u.name = "Test User";
  u.email = email;  // already normalized, as the repository expects
  u.role = role;
  u.credentials = hasher.create(password);
  u.createdAt = "2027-01-02T09:30:00Z";
  users.insert(u);
}
}  // namespace

// TC-01, FR-01: valid credentials start a session with the right role.
// BR-33: the email is trimmed and case-insensitive.
HELLHA_TEST(login_succeeds_with_valid_credentials) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  db::SqliteUserRepository users(db);
  Sha256PasswordHasher hasher;
  service::AuthService auth(users, hasher);
  addUser(users, hasher, "admin@x.com", "password123", domain::Role::Administrator);

  Session session;
  auto r = auth.login(session, "  Admin@X.com ", "password123");
  HELLHA_ASSERT(r.ok());
  HELLHA_ASSERT(r.value().role == domain::Role::Administrator);
  HELLHA_ASSERT(session.isAuthenticated());
}

// TC-02, FR-02: wrong password is denied and creates no session.
HELLHA_TEST(login_rejects_wrong_password) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  db::SqliteUserRepository users(db);
  Sha256PasswordHasher hasher;
  service::AuthService auth(users, hasher);
  addUser(users, hasher, "a@x.com", "password123", domain::Role::Employee);

  Session session;
  auto r = auth.login(session, "a@x.com", "wrong-password");
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::InvalidCredentials);
  HELLHA_ASSERT(!session.isAuthenticated());
}

// FR-02: unknown email, wrong password and deactivated account give the SAME error.
// BR-19: a deactivated account cannot log in.
HELLHA_TEST(login_failures_are_indistinguishable) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  db::SqliteUserRepository users(db);
  Sha256PasswordHasher hasher;
  service::AuthService auth(users, hasher);
  addUser(users, hasher, "a@x.com", "password123", domain::Role::Employee);
  addUser(users, hasher, "off@x.com", "password123", domain::Role::Employee);
  users.setActive(users.findByEmail("off@x.com")->id, false);

  Session session;
  auto wrongPassword = auth.login(session, "a@x.com", "nope-nope");
  auto unknownEmail = auth.login(session, "nobody@x.com", "password123");
  auto deactivated = auth.login(session, "off@x.com", "password123");

  HELLHA_ASSERT(!wrongPassword.ok() && !unknownEmail.ok() && !deactivated.ok());
  HELLHA_ASSERT(deactivated.error().code == ErrorCode::InvalidCredentials);
  HELLHA_ASSERT(wrongPassword.error().message == unknownEmail.error().message);
  HELLHA_ASSERT(wrongPassword.error().message == deactivated.error().message);
  HELLHA_ASSERT(!session.isAuthenticated());
}

// FR-21, BR-32: logout clears the session.
HELLHA_TEST(logout_clears_session) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  db::SqliteUserRepository users(db);
  Sha256PasswordHasher hasher;
  service::AuthService auth(users, hasher);
  addUser(users, hasher, "a@x.com", "password123", domain::Role::Employee);

  Session session;
  HELLHA_ASSERT(auth.login(session, "a@x.com", "password123").ok());
  auth.logout(session);
  HELLHA_ASSERT(!session.isAuthenticated());
  auto r = session.require();
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::NotAuthenticated);
}