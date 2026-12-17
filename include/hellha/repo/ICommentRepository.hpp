#pragma once
#include <vector>

#include "hellha/domain/Comment.hpp"

namespace hellha::repo {

class ICommentRepository {
 public:
  virtual ~ICommentRepository() = default;
  virtual domain::Comment insert(const domain::NewComment& comment) = 0;
  // Oldest first (BR-29).
  virtual std::vector<domain::Comment> listForTicket(long long ticketId) const = 0;
};

}  // namespace hellha::repo
