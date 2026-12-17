#pragma once
// Owner: Ahmed. Read side only: history rows are WRITTEN by the service that makes the change,
// inside its transaction (BR-14). Covers FR-16; BR-13, BR-29.
#include <vector>

#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/domain/TicketHistory.hpp"
#include "hellha/repo/IHistoryRepository.hpp"
#include "hellha/repo/ITicketRepository.hpp"

namespace hellha::service {

class HistoryService {
 public:
  HistoryService(repo::ITicketRepository& tickets, repo::IHistoryRepository& history)
      : tickets_(tickets), history_(history) {}

  // policy::canView else NotFound. Oldest first.
  Result<std::vector<domain::TicketHistory>> list(const Session& session, long long ticketId);

 private:
  repo::ITicketRepository& tickets_;
  repo::IHistoryRepository& history_;
};

}  // namespace hellha::service
