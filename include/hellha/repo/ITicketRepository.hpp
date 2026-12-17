#pragma once
#include <optional>
#include <vector>

#include "hellha/core/Clock.hpp"
#include "hellha/domain/Ticket.hpp"

namespace hellha::repo {

// Which tickets to return. Unset fields do not filter. The SERVICE builds this from the actor's
// role (BR-26); the repository just runs it.
struct TicketQuery {
  std::optional<long long> createdBy;   // employee view
  std::optional<long long> assignedTo;  // agent "my tickets"
  bool unassignedOnly = false;          // agent read-only queue
  std::optional<domain::TicketStatus> status;
  std::optional<domain::Priority> priority;
};

class ITicketRepository {
 public:
  virtual ~ITicketRepository() = default;

  virtual domain::Ticket insert(const domain::NewTicket& ticket) = 0;  // Open, id assigned
  virtual std::optional<domain::Ticket> findById(long long id) const = 0;
  // Newest first (created_at desc, id desc), no pagination (BR-22).
  virtual std::vector<domain::Ticket> list(const TicketQuery& query) const = 0;

  // Plain updates. Rules and history are the service's job, inside one transaction (BR-14).
  virtual void updateStatus(long long ticketId, domain::TicketStatus status,
                            const Timestamp& updatedAt) = 0;
  virtual void updateAssignee(long long ticketId, long long assigneeId,
                              const Timestamp& updatedAt) = 0;
  virtual void updatePriority(long long ticketId, domain::Priority priority,
                              const Timestamp& updatedAt) = 0;

  // Open or In Progress tickets currently assigned to this agent (BR-16 guard).
  virtual int countActiveAssignedTo(long long agentId) const = 0;
  virtual domain::DashboardCounts dashboardCounts() const = 0;  // BR-23
};

}  // namespace hellha::repo
