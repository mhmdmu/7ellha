# Adding a service (one page)

Example: `CommentService::addComment` (FR-14, BR-08, BR-10, BR-11, BR-12). Follow the same steps for any feature.

> `Result<T>`, `Actor` and the repository interfaces below come from the interface PR. Until it merges, treat
> their exact names as placeholders; the steps do not change.

## 1. Declare it: `include/hellha/service/CommentService.hpp`

```cpp
#pragma once
#include "hellha/core/Result.hpp"
#include "hellha/domain/Comment.hpp"

namespace hellha::service {

class CommentService {
 public:
  CommentService(db::Database& db, repo::ITicketRepository& tickets, repo::ICommentRepository& comments);

  // BR-08/10/11: employee own, agent assigned, admin any; never Closed. BR-12: non-blank text.
  Result<domain::Comment> addComment(const Actor& actor, long long ticketId, const std::string& text);
};

}  // namespace hellha::service
```

A public header change means updating the Class Diagram in the same PR.

## 2. Implement it: `src/service/CommentService.cpp`

Always in this order:

1. **Authenticate:** reject if there is no session (BR-32).
2. **Load the ticket.** If the actor may not see it, return the same error as not found (FR-07).
3. **Authorize:** role, ownership, assignment, ticket state.
4. **Validate input:** trim, non-empty, limits (BR-12, BR-25).
5. **Write in one transaction:** the mutation and its history row (BR-14), using prepared statements only.
6. **Return** the result. Never return success before the transaction commits (NFR-03).

Business rules live here and nowhere else. Screens only display what you return.

## 3. Register the file

Add `src/service/CommentService.cpp` to the `hellha_core` list in `CMakeLists.txt` (one line).

## 4. Test it: `tests/test_comment_service.cpp`

```cpp
#include "TestFramework.hpp"
// BR-12, FR-14: whitespace-only comment is rejected
HELLHA_TEST(comment_rejects_whitespace_only) {
  Database db(":memory:");           // fresh database per test
  // ... apply schema, run SeedData, build the services ...
  auto r = comments.addComment(employeeA, 6, "   ");
  HELLHA_ASSERT(!r.ok());
  HELLHA_ASSERT(db.scalar_int("SELECT count(*) FROM comments;") == 0);   // nothing saved
}
```

Add the file to the `hellha_service_tests` list in `CMakeLists.txt`. Write at least one allowed case and one rejected case per rule, each citing its BR/FR ID. Run one test with `scripts/dev.sh test --case comment_rejects_whitespace_only`.

## 5. Call it from a screen (UI owner)

```cpp
bool ok = ui.runForm(form, [&](const FormValues& v) -> std::optional<std::string> {
  auto r = svc.addComment(me, ticketId, v.at("body"));
  if (!r.ok()) return r.error().message;   // shown as [ERROR], input kept
  return std::nullopt;
});
if (ok) ui.flash(Tone::Success, "Comment added.");   // only after the service committed
```

See `docs/ui/UI_API_REFERENCE.md` for the toolkit calls.

## 6. Before you open the PR

- `scripts/dev.sh format` then `scripts/dev.sh test`
- PR template filled: Jira key, FR/BR/US, checklist
- Class Diagram updated if a header changed
