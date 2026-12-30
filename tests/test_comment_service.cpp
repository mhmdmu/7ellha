#include <cstdio>
#include <string>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "hellha/db/Database.hpp"
#include "hellha/db/SqliteCommentRepository.hpp"
#include "hellha/db/SqliteTicketRepository.hpp"
#include "hellha/service/CommentService.hpp"
#include "hellha/ui/Comments.hpp"

using namespace hellha;

namespace {

// Ticket 1: owned by employee A, assigned to agent 3. Ticket 2: same owner, unassigned.
void seed(db::Database& database) {
  database.apply_schema_file(HELLHA_SCHEMA_PATH);
  database.exec(
      "INSERT INTO users(name,email,password_hash,salt,role,created_at) VALUES"
      "('A','a@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
      "('B','b@example.com','h','s','Employee','2027-01-01T08:00:00Z'),"
      "('Agent','g@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
      "('Other','o@example.com','h','s','SupportAgent','2027-01-01T08:00:00Z'),"
      "('Admin','x@example.com','h','s','Administrator','2027-01-01T08:00:00Z');"
      "INSERT INTO tickets(creator_id,assignee_id,title,description,category,created_at,"
      "updated_at) VALUES"
      "(1,3,'t','d','c','2027-01-01T08:00:00Z','2027-01-01T08:00:00Z'),"
      "(1,NULL,'t','d','c','2027-01-01T08:00:00Z','2027-01-01T08:00:00Z');");
}

Session login(long long id, domain::Role role) {
  Session session;
  session.start({id, "n", "e", role});
  return session;
}

struct Fixture {
  db::Database database{":memory:"};
  db::SqliteTicketRepository tickets{database};
  db::SqliteCommentRepository comments{database};
  FixedClock clock{"2027-01-02T09:30:00Z"};
  service::CommentService service{tickets, comments, clock};
  Session owner = login(1, domain::Role::Employee);
  Session stranger = login(2, domain::Role::Employee);
  Session agent = login(3, domain::Role::SupportAgent);
  Session otherAgent = login(4, domain::Role::SupportAgent);
  Session admin = login(5, domain::Role::Administrator);

  Fixture() { seed(database); }
  long long count() { return database.scalar_int("SELECT count(*) FROM comments;"); }
};

template <typename T>
bool failsWith(const Result<T>& r, ErrorCode code) {
  return !r.ok() && r.error().code == code;
}

}  // namespace

// FR-14, BR-08, BR-10, BR-11
HELLHA_TEST(comment_allowed_for_owner_assigned_agent_and_admin) {
  Fixture f;
  HELLHA_ASSERT(f.service.add(f.owner, 1, "one").ok());
  HELLHA_ASSERT(f.service.add(f.agent, 1, "two").ok());
  HELLHA_ASSERT(f.service.add(f.admin, 2, "three").ok());
  HELLHA_ASSERT(f.count() == 3);
}

// FR-07, BR-09, BR-10, BR-32
HELLHA_TEST(comment_denied_without_access_and_nothing_saved) {
  Fixture f;
  HELLHA_ASSERT(failsWith(f.service.add(Session{}, 1, "x"), ErrorCode::NotAuthenticated));
  HELLHA_ASSERT(failsWith(f.service.add(f.stranger, 1, "x"), ErrorCode::NotFound));
  HELLHA_ASSERT(failsWith(f.service.add(f.otherAgent, 1, "x"), ErrorCode::NotFound));
  HELLHA_ASSERT(failsWith(f.service.add(f.owner, 999, "x"), ErrorCode::NotFound));
  HELLHA_ASSERT(failsWith(f.service.add(f.agent, 2, "x"), ErrorCode::PermissionDenied));
  HELLHA_ASSERT(failsWith(f.service.list(Session{}, 1), ErrorCode::NotAuthenticated));
  HELLHA_ASSERT(failsWith(f.service.list(f.stranger, 1), ErrorCode::NotFound));
  HELLHA_ASSERT(f.service.list(f.agent, 2).ok());  // unassigned queue is readable
  HELLHA_ASSERT(f.count() == 0);
}

// BR-11: Closed is read-only, but still readable
HELLHA_TEST(comment_closed_ticket_is_read_only) {
  Fixture f;
  HELLHA_ASSERT(f.service.add(f.owner, 1, "before closing").ok());
  f.database.exec("UPDATE tickets SET status = 'Closed' WHERE id = 1;");
  for (const Session* s : {&f.owner, &f.agent, &f.admin}) {
    HELLHA_ASSERT(failsWith(f.service.add(*s, 1, "x"), ErrorCode::InvalidState));
    HELLHA_ASSERT(f.service.list(*s, 1).value().size() == 1);
  }
  HELLHA_ASSERT(f.count() == 1);
}

// BR-12
HELLHA_TEST(comment_rejects_whitespace_only_and_trims) {
  Fixture f;
  for (const char* body : {"", "   ", "\t\r\n"}) {
    HELLHA_ASSERT(failsWith(f.service.add(f.owner, 1, body), ErrorCode::ValidationFailed));
  }
  HELLHA_ASSERT(f.count() == 0);
  HELLHA_ASSERT(f.service.add(f.owner, 1, "  first\nsecond \n").value().body == "first\nsecond");
}

// FR-15, BR-27, BR-29
HELLHA_TEST(comment_list_is_oldest_first_with_author_and_utc_time) {
  Fixture f;
  f.clock.set("2027-01-02T10:00:00Z");
  HELLHA_ASSERT(f.service.add(f.owner, 1, "later").ok());
  f.clock.set("2027-01-02T09:00:00Z");
  HELLHA_ASSERT(f.service.add(f.agent, 1, "earlier").ok());
  HELLHA_ASSERT(f.service.add(f.admin, 1, "same time").ok());

  const auto list = f.service.list(f.owner, 1).value();
  HELLHA_ASSERT(list.size() == 3);
  HELLHA_ASSERT(list[0].body == "earlier" && list[1].body == "same time");
  HELLHA_ASSERT(list[2].body == "later");
  HELLHA_ASSERT(list[0].authorName == "Agent");
  HELLHA_ASSERT(list[0].authorRole == domain::Role::SupportAgent);
  HELLHA_ASSERT(list[0].createdAt == "2027-01-02T09:00:00Z");

  const auto section = ui::commentSection(list);
  HELLHA_ASSERT(section.entries[0].header == "2027-01-02 09:00 UTC  Agent (Support Agent)");
}

// TC-10 (FR-20), repository level
HELLHA_TEST(comment_persists_after_reopening_database) {
  const char* path = "comment_persist_test.db";
  std::remove(path);
  {
    db::Database database(path);
    seed(database);
    db::SqliteCommentRepository(database).insert({1, 1, "kept", "2027-01-02T09:30:00Z"});
  }
  {
    db::Database database(path);
    const auto list = db::SqliteCommentRepository(database).listForTicket(1);
    HELLHA_ASSERT(list.size() == 1 && list[0].body == "kept");
  }
  std::remove(path);
}

// US-10: the form keeps showing on error, then reports success
HELLHA_TEST(comment_screen_shows_error_then_saves) {
  Fixture f;
  testfw::FakeToolkit ui;
  ui.formAnswers = {ui::FormValues{{"body", "  "}}, ui::FormValues{{"body", "hello"}}};
  HELLHA_ASSERT(ui::addCommentScreen(ui, f.service, f.owner, 1));
  HELLHA_ASSERT(ui.formsShown.size() == 2);
  HELLHA_ASSERT(ui.formsShown[1].error == "Comment is required.");
  HELLHA_ASSERT(f.count() == 1);
}
