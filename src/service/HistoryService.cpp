#include "hellha/service/HistoryService.hpp"

#include "hellha/service/TicketPolicy.hpp"

namespace hellha::service {

Result<std::vector<domain::TicketHistory>> HistoryService::list(const Session& session,
                                                                long long ticketId) {
  auto actor = session.require();
  if (!actor) return actor.error();

  try {
    const auto ticket = tickets_.findById(ticketId);
    // FR-07: a missing ticket and a hidden ticket give the same answer.
    if (!ticket || !policy::canView(actor.value(), *ticket)) {
      return makeError(ErrorCode::NotFound, "Ticket not found.");
    }
    return history_.listForTicket(ticketId);
  } catch (const StorageError&) {
    return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
  }
}

}  // namespace hellha::service
