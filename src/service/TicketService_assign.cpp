// US-06 (FR-10, FR-16; BR-04, BR-05, BR-13, BR-14, BR-19)
#include "hellha/service/TicketPolicy.hpp"
#include "hellha/service/TicketService.hpp"

namespace hellha::service {

Result<domain::Ticket> TicketService::assign(const Session& session, long long ticketId,
                                             long long agentId) {
  auto actor = session.require();
  if (!actor) return actor.error();

  if (ticketId <= 0) {
    return makeError(ErrorCode::NotFound, "Ticket not found.");
  }

  try {
    const auto ticket = tickets_.findById(ticketId);
    // FR-07: a missing ticket and a hidden ticket give the same answer.
    if (!ticket || !policy::canView(actor.value(), *ticket)) {
      return makeError(ErrorCode::NotFound, "Ticket not found.");
    }
    if (!policy::isAdmin(actor.value())) {
      return makeError(ErrorCode::PermissionDenied, "Only administrators can assign tickets.");
    }
    // BR-05: only Open or In Progress tickets.
    if (!policy::canAssign(actor.value(), *ticket)) {
      return makeError(ErrorCode::InvalidState,
                       "Only Open or In Progress tickets can be assigned.");
    }

    // BR-04, BR-19: the assignee must be an existing, active Support Agent.
    if (agentId <= 0) {
      return makeError(ErrorCode::ValidationFailed, "Choose an active support agent.");
    }
    const auto agent = users_.findById(agentId);
    if (!agent || agent->role != domain::Role::SupportAgent || !agent->active) {
      return makeError(ErrorCode::ValidationFailed, "Choose an active support agent.");
    }
    if (ticket->assigneeId == agentId) {
      return makeError(ErrorCode::ValidationFailed,
                       "The ticket is already assigned to this agent.");
    }

    // BR-13: Assigned (no previous agent) or Reassigned (old = previous agent's email).
    domain::NewTicketHistory entry;
    entry.ticketId = ticketId;
    entry.actorId = actor.value().userId;
    entry.event = domain::HistoryEvent::Assigned;
    entry.newValue = agent->email;
    if (ticket->assigneeId) {
      const auto previous = users_.findById(*ticket->assigneeId);
      entry.event = domain::HistoryEvent::Reassigned;
      if (previous) entry.oldValue = previous->email;
    }
    entry.createdAt = clock_.nowUtc();

    // BR-14: both writes commit, or neither does. Status is unchanged (BR-05).
    tx_.run([&] {
      tickets_.updateAssignee(ticketId, agentId, entry.createdAt);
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
