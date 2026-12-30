#include "hellha/service/CommentService.hpp"

#include <string>

#include "hellha/core/Text.hpp"
#include "hellha/service/TicketPolicy.hpp"

namespace hellha::service {

Result<domain::Comment> CommentService::add(const Session& session, long long ticketId,
                                            const std::string& body) {
  auto actor = session.require();
  if (!actor) return actor.error();

  try {
    const auto ticket = tickets_.findById(ticketId);
    // FR-07: a missing ticket and a hidden ticket give the same answer.
    if (!ticket || !policy::canView(actor.value(), *ticket)) {
      return makeError(ErrorCode::NotFound, "Ticket not found.");
    }
    if (ticket->status == domain::TicketStatus::Closed) {
      return makeError(ErrorCode::InvalidState, "This ticket is closed.");
    }
    if (!policy::canComment(actor.value(), *ticket)) {
      return makeError(ErrorCode::PermissionDenied, "You cannot comment on this ticket.");
    }

    const std::string text = trim(body);
    if (text.empty()) return makeError(ErrorCode::ValidationFailed, "Comment is required.");

    return comments_.insert({ticketId, actor.value().userId, text, clock_.nowUtc()});
  } catch (const StorageError&) {
    return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
  }
}

Result<std::vector<domain::Comment>> CommentService::list(const Session& session,
                                                          long long ticketId) {
  auto actor = session.require();
  if (!actor) return actor.error();

  try {
    const auto ticket = tickets_.findById(ticketId);
    if (!ticket || !policy::canView(actor.value(), *ticket)) {
      return makeError(ErrorCode::NotFound, "Ticket not found.");
    }
    return comments_.listForTicket(ticketId);
  } catch (const StorageError&) {
    return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
  }
}

}  // namespace hellha::service
