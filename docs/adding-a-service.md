# Adding a service (one page)

The contracts (headers) already exist: `include/hellha/{core,domain,repo,service}/`. You implement a method, you do not invent its signature. Example: `CommentService::add` (FR-14, BR-08, BR-10, BR-11, BR-12).

## 1. Find your method

It is already declared, with its rules in the comment: `include/hellha/service/CommentService.hpp`

```cpp
Result<domain::Comment> add(const Session& session, long long ticketId, const std::string& body);
```

Need a different signature? That is a team decision and a header PR (update the Class Diagram in the same PR).

## 2. Implement it: `src/service/CommentService.cpp`

Always in this order:

1. **Authenticate:** `auto actor = session.require();` and return its error if not logged in (BR-32).
2. **Load the ticket and check visibility:** `if (!t || !policy::canView(a, *t))` return `NotFound`, the same error either way (FR-07).
3. **Authorize:** `policy::canComment(a, *t)` (see `service/TicketPolicy.hpp`; never re-write a permission rule in a service or screen).
4. **Validate input:** trim, non-empty, limits (BR-12, BR-25) -> `ValidationFailed`.
5. **Write in one transaction** if a ticket changes: `tx_.run([&]{ mutation; history append; })` (BR-14). Use `clock_.nowUtc()`, never the system clock.
6. **Return** `Result`. Catch `StorageError` and return `ErrorCode::Internal`. Never throw to the UI, and never report success before the commit (NFR-03).

```cpp
Result<domain::Comment> CommentService::add(const Session& session, long long ticketId,
                                            const std::string& body) {
  auto actor = session.require();
  if (!actor.ok()) return actor.error();
  try {
    auto ticket = tickets_.findById(ticketId);
    if (!ticket || !policy::canView(actor.value(), *ticket))
      return makeError(ErrorCode::NotFound, "Ticket not found.");
    if (!policy::canComment(actor.value(), *ticket))
      return makeError(ErrorCode::PermissionDenied, "You cannot comment on this ticket.");
    // ... validate body, then comments_.insert(NewComment{...clock_.nowUtc()}) ...
  } catch (const StorageError&) {
    return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
  }
}
```

## 3. Register the file

Add `src/service/CommentService.cpp` to the `hellha_core` source list in `CMakeLists.txt` (one line).

## 4. Test it: `tests/test_comment_service.cpp`

```cpp
#include "TestFramework.hpp"
// BR-12, FR-14: whitespace-only comment is rejected
HELLHA_TEST(comment_rejects_whitespace_only) {
  Database db(":memory:");  // fresh database per test; apply schema, seed, build the services
  // ...
  auto r = comments.add(session, 6, "   ");
  HELLHA_ASSERT(!r.ok() && r.error().code == ErrorCode::ValidationFailed);
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM comments;") == 0);  // nothing saved
}
```

Add the file to the `hellha_service_tests` list in `CMakeLists.txt`. Write at least one allowed and one rejected case per rule, each citing its BR/FR ID. Run one with `scripts/dev.sh test --case comment_rejects_whitespace_only`. An empty `Session` is how you test the not-logged-in case.

## 5. Call it from a screen (UI owner)

```cpp
bool ok = ui.runForm(form, [&](const FormValues& v) -> std::optional<std::string> {
  auto r = svc.add(session, ticketId, v.at("body"));
  if (!r.ok()) return r.error().message;  // shown as the form error, input kept
  return std::nullopt;
});
if (ok) ui.flash(Tone::Success, "Comment added.");  // only after the service committed
```

See `docs/ui/API_REFERENCE.md` for the toolkit calls.

## 6. Before you open the PR

- `scripts/dev.sh format` then `scripts/dev.sh test`
- PR template filled: Jira key, FR/BR/US, checklist
- Class Diagram updated if a header changed
