#pragma once
// Owner: Ahmed. Covers FR-14, FR-15; BR-08, BR-10, BR-11, BR-12, BR-27, BR-29.
#include <string>
#include <vector>

#include "hellha/core/Clock.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/domain/Comment.hpp"
#include "hellha/repo/ICommentRepository.hpp"
#include "hellha/repo/ITicketRepository.hpp"

namespace hellha::service {

class CommentService {
 public:
  CommentService(repo::ITicketRepository& tickets, repo::ICommentRepository& comments,
                 const Clock& clock)
      : tickets_(tickets), comments_(comments), clock_(clock) {}

  // policy::canView else NotFound; policy::canComment else PermissionDenied (Closed: InvalidState).
  // Body must contain non-whitespace text (BR-12). Stores author and UTC time.
  Result<domain::Comment> add(const Session& session, long long ticketId, const std::string& body);

  // Visible to anyone who may view the ticket; oldest first (BR-29).
  Result<std::vector<domain::Comment>> list(const Session& session, long long ticketId);

 private:
  repo::ITicketRepository& tickets_;
  repo::ICommentRepository& comments_;
  const Clock& clock_;
};

}  // namespace hellha::service
