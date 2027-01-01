#pragma once
// Ticket list, detail and find-by-ID screens, shared by every role (US-04, US-08, US-12; FR-07,
// FR-08, FR-17, FR-18). Written only against Toolkit; every rule is re-checked by the services.
#include "hellha/app/AppContext.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/service/TicketService.hpp"
#include "hellha/ui/Toolkit.hpp"

namespace hellha::ui {

// The role decides what Default shows (BR-26): employee = own tickets, agent = assigned to me,
// admin = all tickets. UnassignedQueue is the agents' read-only queue (BR-09). 'f' sets a
// status/priority filter (FR-18); Enter opens the ticket.
void showTicketList(Toolkit& ui, app::AppContext& app, const Session& session,
                    service::TicketListView view);

// Fields, description, comments and history. Offers 'a' Assign, 'c' Comment and 's' status change
// only when the policy allows them; the service re-checks.
void showTicketDetail(Toolkit& ui, app::AppContext& app, const Session& session,
                      long long ticketId);

// Asks for "HL-000012" (any case) and opens that ticket. Malformed, missing and hidden IDs all show
// the same "Ticket not found." (FR-07, BR-28).
void findTicketById(Toolkit& ui, app::AppContext& app, const Session& session);

}  // namespace hellha::ui
