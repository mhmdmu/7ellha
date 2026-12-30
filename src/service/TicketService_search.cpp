// US-12 (FR-17; BR-26, BR-28)
#include "hellha/domain/TicketId.hpp"
#include "hellha/service/TicketService.hpp"

namespace hellha::service {

Result<domain::Ticket> TicketService::findByDisplayId(const Session& session,
                                                      const std::string& text) {
  auto actor = session.require();
  if (!actor) return actor.error();

  // A malformed ID gets the same answer as a missing or hidden ticket (FR-07), so the UI cannot
  // tell "malformed" from "not yours".
  long long id = 0;
  if (!domain::parseTicketId(text, id)) return makeError(ErrorCode::NotFound, "Ticket not found.");
  return get(session, id);
}

}  // namespace hellha::service
