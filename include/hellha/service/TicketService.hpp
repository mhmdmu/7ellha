#pragma once
// ONE class, but the methods are implemented in separate .cpp files so members do not collide:
//   Reham : src/service/TicketService_create.cpp   create, get, list           (FR-05..07, 09,
//   18) Ehab : src/service/TicketService_assign.cpp   assign, setPriority          (FR-10,
//   FR-11) Ali : src/service/TicketService_status.cpp   changeStatus                 (FR-12,
//   FR-13) Mohammad : src/service/TicketService_search.cpp   findByDisplayId              (FR-17)
// This header is frozen by the interface PR. Changing a signature needs a team decision.
//
// Every method starts the same way:
//   1. session.require()                  -> NotAuthenticated
//   2. load the ticket                    -> NotFound if missing OR not visible (FR-07)
//   3. policy::can...                     -> PermissionDenied / InvalidState
//   4. validate input                     -> ValidationFailed
//   5. repo::ITransactionRunner::run{ mutation + history }   (BR-14)
//   6. return the fresh Ticket; catch StorageError -> Internal
#include <optional>
#include <string>
#include <vector>

#include "hellha/core/Clock.hpp"
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/domain/Ticket.hpp"
#include "hellha/repo/IHistoryRepository.hpp"
#include "hellha/repo/ITicketRepository.hpp"
#include "hellha/repo/ITransactionRunner.hpp"
#include "hellha/repo/IUserRepository.hpp"

namespace hellha::service {

struct CreateTicketRequest {
  std::string title;
  std::string description;
  std::string category;
  domain::Priority priority = domain::Priority::Medium;  // Employees: Low/Medium/High (BR-03)
};

struct TicketFilter {
  std::optional<domain::TicketStatus> status;
  std::optional<domain::Priority> priority;
};

enum class TicketListView {
  Default,         // employee: own tickets; agent: assigned to me; admin: all
  UnassignedQueue  // agent / admin: unassigned tickets, read-only for agents (BR-09)
};

class TicketService {
 public:
  TicketService(repo::ITicketRepository& tickets, repo::IUserRepository& users,
                repo::IHistoryRepository& history, repo::ITransactionRunner& tx, const Clock& clock)
      : tickets_(tickets), users_(users), history_(history), tx_(tx), clock_(clock) {}

  // --- Reham ---------------------------------------------------------------------------
  // Employee only. Trims; title/description/category required and within BR-25 limits (BR-01).
  // Creates the ticket (Open, BR-02) and its Created history row in one transaction.
  Result<domain::Ticket> create(const Session& session, const CreateTicketRequest& request);

  // NotFound when the ticket does not exist OR the actor may not view it: same error, same message.
  Result<domain::Ticket> get(const Session& session, long long ticketId);

  // Role-scoped (BR-26), filtered by status/priority, newest first, no pagination (BR-22).
  Result<std::vector<domain::Ticket>> list(const Session& session, TicketListView view,
                                           const TicketFilter& filter);

  // --- Ehab ---------------------------------------------------------------------------
  // Admin only. Open/In Progress tickets, active Support Agent assignee (BR-04, BR-05). Status is
  // unchanged. History: Assigned (old none) or Reassigned (old = previous assignee) (BR-13).
  Result<domain::Ticket> assign(const Session& session, long long ticketId, long long agentId);

  // Admin only, until the ticket is Closed (BR-30). History: PriorityChanged (old/new).
  Result<domain::Ticket> setPriority(const Session& session, long long ticketId,
                                     domain::Priority priority);

  // --- Ali ---------------------------------------------------------------------------
  // Open->InProgress and InProgress->Resolved by the assigned agent; Resolved->Closed by an admin;
  // everything else rejected (BR-06, BR-07). History: StatusChanged (old/new), same transaction.
  Result<domain::Ticket> changeStatus(const Session& session, long long ticketId,
                                      domain::TicketStatus next);

  // --- Mohammad ---------------------------------------------------------------------------
  // Accepts "HL-000012" case-insensitively (BR-28), then behaves exactly like get(). A bad format
  // is NotFound too, so the UI cannot tell "malformed" from "not yours".
  Result<domain::Ticket> findByDisplayId(const Session& session, const std::string& text);

 private:
  repo::ITicketRepository& tickets_;
  repo::IUserRepository& users_;
  repo::IHistoryRepository& history_;
  repo::ITransactionRunner& tx_;
  const Clock& clock_;
};

}  // namespace hellha::service
