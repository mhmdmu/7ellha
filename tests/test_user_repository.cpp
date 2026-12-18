#include "TestFramework.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Sha256PasswordHasher.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteUserRepository.hpp"

using namespace hellha;

namespace {
domain::NewUser makeUser(const std::string& email, const PasswordHash& credentials) {
  domain::NewUser u;
  u.name = "Test User";
  u.email = email;
  u.role = domain::Role::Employee;
  u.credentials = credentials;
  u.createdAt = "2027-01-02T09:30:00Z";
  return u;
}
}  // namespace

// NFR-05: SHA-256 matches the published test vectors.
HELLHA_TEST(sha256_matches_known_vectors) {
  HELLHA_ASSERT(sha256Hex("") ==
                "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  HELLHA_ASSERT(sha256Hex("abc") ==
                "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
}

// NFR-05: per-user random salt, and verify accepts only the right password.
HELLHA_TEST(hasher_uses_random_salt_and_verifies) {
  Sha256PasswordHasher hasher;
  const PasswordHash a = hasher.create("password123");
  const PasswordHash b = hasher.create("password123");
  HELLHA_ASSERT(a.salt != b.salt);
  HELLHA_ASSERT(a.hash != b.hash);
  HELLHA_ASSERT(hasher.verify("password123", a));
  HELLHA_ASSERT(!hasher.verify("wrong-password", a));
}

// NFR-05: no plaintext password is stored, and the saved credentials still verify.
HELLHA_TEST(user_repository_stores_no_plaintext) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);  // copy the schema line from an existing test
  db::SqliteUserRepository users(db);
  Sha256PasswordHasher hasher;

  users.insert(makeUser("a@x.com", hasher.create("password123")));

  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM users WHERE password_hash = 'password123' "
                              "OR salt = 'password123';") == 0);
  auto found = users.findCredentialsByEmail("a@x.com");
  HELLHA_ASSERT(found.has_value());
  HELLHA_ASSERT(hasher.verify("password123", found->credentials));
}

// BR-33: a second user with the same email is rejected by the database.
HELLHA_TEST(user_repository_rejects_duplicate_email) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  db::SqliteUserRepository users(db);
  Sha256PasswordHasher hasher;

  users.insert(makeUser("a@x.com", hasher.create("password123")));
  bool threw = false;
  try {
    users.insert(makeUser("a@x.com", hasher.create("password456")));
  } catch (const StorageError&) {
    threw = true;
  }
  HELLHA_ASSERT(threw);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM users;") == 1);
}

// Find, list order and deactivate.
HELLHA_TEST(user_repository_find_list_and_deactivate) {
  db::Database db(":memory:");
  db.apply_schema_file(HELLHA_SCHEMA_PATH);
  db::SqliteUserRepository users(db);
  Sha256PasswordHasher hasher;

  auto first = users.insert(makeUser("a@x.com", hasher.create("password123")));
  auto second = users.insert(makeUser("b@x.com", hasher.create("password123")));

  HELLHA_ASSERT(!users.findByEmail("nobody@x.com").has_value());
  HELLHA_ASSERT(users.findById(first.id)->email == "a@x.com");

  auto all = users.listAll();
  HELLHA_ASSERT(all.size() == 2 && all[0].id == first.id && all[1].id == second.id);

  users.setActive(first.id, false);
  HELLHA_ASSERT(!users.findById(first.id)->active);
  HELLHA_ASSERT(users.findById(second.id)->active);
}