// US-09 (FR-12, FR-13, FR-16; BR-06, BR-07, BR-14)
#include "hellha/service/TicketPolicy.hpp"
#include "hellha/service/TicketService.hpp"

namespace hellha::service {

namespace {

// The lifecycle table (PRD §4), regardless of who is asking.
bool isLegalTransition(domain::TicketStatus from, domain::TicketStatus to) {
  using S = domain::TicketStatus;
  return (from == S::Open && to == S::InProgress) || (from == S::InProgress && to == S::Resolved) ||
         (from == S::Resolved && to == S::Closed);
}

}  // namespace

Result<domain::Ticket> TicketService::changeStatus(const Session& session, long long ticketId,
                                                   domain::TicketStatus next) {
  auto actor = session.require();
  if (!actor) return actor.error();

  try {
    const auto ticket = tickets_.findById(ticketId);
    if (!ticket || !policy::canView(actor.value(), *ticket)) {
      return makeError(ErrorCode::NotFound, "Ticket not found.");
    }
    if (!isLegalTransition(ticket->status, next)) {
      return makeError(ErrorCode::InvalidState, "That status change is not allowed.");
    }
    if (!policy::canChangeStatus(actor.value(), *ticket, next)) {
      return makeError(ErrorCode::PermissionDenied, "You cannot make this status change.");
    }

    domain::NewTicketHistory entry;
    entry.ticketId = ticketId;
    entry.actorId = actor.value().userId;
    entry.event = domain::HistoryEvent::StatusChanged;
    entry.oldValue = domain::toString(ticket->status);
    entry.newValue = domain::toString(next);
    entry.createdAt = clock_.nowUtc();

    // BR-14: both writes commit, or neither does.
    tx_.run([&] {
      tickets_.updateStatus(ticketId, next, entry.createdAt);
      history_.append(entry);
    });

    const auto fresh = tickets_.findById(ticketId);
    if (!fresh) return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
    return *fresh;
  } catch (const StorageError&) {
    return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
  }
}

}  // namespace hellha::service
