#pragma once
#include <string>

#include "hellha/core/Clock.hpp"
#include "hellha/domain/Enums.hpp"

namespace hellha::domain {

// Immutable once written: no edit, no delete (BR-12).
struct Comment {
  long long id = 0;
  long long ticketId = 0;
  long long authorId = 0;
  std::string authorName;  // filled by the repository join
  Role authorRole = Role::Employee;
  std::string body;
  Timestamp createdAt;
};

struct NewComment {
  long long ticketId = 0;
  long long authorId = 0;
  std::string body;  // already validated: contains non-whitespace text
  Timestamp createdAt;
};

}  // namespace hellha::domain
