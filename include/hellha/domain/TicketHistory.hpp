#pragma once
#include <optional>
#include <string>

#include "hellha/core/Clock.hpp"
#include "hellha/domain/Enums.hpp"

namespace hellha::domain {

// One audit record (BR-13). Written in the SAME transaction as the change it describes (BR-14).
// oldValue / newValue hold, by event:
//   Created          : both nullopt
//   Assigned         : old nullopt, new = assignee email
//   Reassigned       : old = previous assignee email, new = new assignee email
//   PriorityChanged  : toString(Priority) for both
//   StatusChanged    : toString(TicketStatus) for both
struct TicketHistory {
  long long id = 0;
  long long ticketId = 0;
  long long actorId = 0;
  std::string actorName;  // filled by the repository join
  HistoryEvent event = HistoryEvent::Created;
  std::optional<std::string> oldValue;
  std::optional<std::string> newValue;
  Timestamp createdAt;
};

struct NewTicketHistory {
  long long ticketId = 0;
  long long actorId = 0;
  HistoryEvent event = HistoryEvent::Created;
  std::optional<std::string> oldValue;
  std::optional<std::string> newValue;
  Timestamp createdAt;
};

}  // namespace hellha::domain
