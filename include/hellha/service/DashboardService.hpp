#pragma once
// Owner: Mohammad. Covers FR-19; BR-23. Administrator only.
#include "hellha/core/Result.hpp"
#include "hellha/core/Session.hpp"
#include "hellha/domain/Ticket.hpp"
#include "hellha/repo/ITicketRepository.hpp"

namespace hellha::service {

class DashboardService {
 public:
  explicit DashboardService(repo::ITicketRepository& tickets) : tickets_(tickets) {}

  // Counts come from stored data on every call (US-13); no caching.
  Result<domain::DashboardCounts> counts(const Session& session);

 private:
  repo::ITicketRepository& tickets_;
};

}  // namespace hellha::service
