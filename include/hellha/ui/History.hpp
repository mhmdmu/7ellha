#pragma once
// History part of the ticket detail screen (US-11). Written only against Toolkit.
#include <vector>

#include "hellha/domain/TicketHistory.hpp"
#include "hellha/ui/Toolkit.hpp"

namespace hellha::ui {

// The "History" block for DetailSpec::sections. Keeps the given order (the service returns oldest
// first). Header: UTC time and actor. Body: event, with old and new values where there are any.
Section historySection(const std::vector<domain::TicketHistory>& entries);

}  // namespace hellha::ui
