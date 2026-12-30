#pragma once
// Agent ticket lists and read-only detail (US-08, FR-08, BR-09).
#include "hellha/core/Session.hpp"
#include "hellha/service/TicketService.hpp"
#include "hellha/ui/Toolkit.hpp"

namespace hellha::ui {

// view: Default = tickets assigned to me, UnassignedQueue = read-only queue.
void showAgentTickets(Toolkit& ui, service::TicketService& tickets, const Session& session,
                      service::TicketListView view);

}  // namespace hellha::ui
