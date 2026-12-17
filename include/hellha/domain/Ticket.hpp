#pragma once
#include <optional>
#include <string>

#include "hellha/core/Clock.hpp"
#include "hellha/domain/Enums.hpp"

namespace hellha::domain {

// Ticket ids are plain integers here. Display/parse as HL-000001 via domain/TicketId.hpp only.
// The *Name fields are filled by the repository join so the UI never needs a user lookup.
struct Ticket {
  long long id = 0;
  std::string title;        // 1..100 (BR-25)
  std::string description;  // 1..2000
  std::string category;     // trimmed, 1..50
  Priority priority = Priority::Medium;
  TicketStatus status = TicketStatus::Open;
  long long creatorId = 0;
  std::string creatorName;
  std::optional<long long> assigneeId;  // nullopt = unassigned
  std::optional<std::string> assigneeName;
  Timestamp createdAt;
  Timestamp updatedAt;
};

// Input to ITicketRepository::insert. Status is always Open at creation (BR-02).
struct NewTicket {
  long long creatorId = 0;
  std::string title;
  std::string description;
  std::string category;
  Priority priority = Priority::Medium;
  Timestamp createdAt;
};

// Admin dashboard (BR-23): status counts cover ALL tickets, Critical counts non-Closed only.
struct DashboardCounts {
  int open = 0;
  int inProgress = 0;
  int resolved = 0;
  int closed = 0;
  int criticalNotClosed = 0;
};

}  // namespace hellha::domain
