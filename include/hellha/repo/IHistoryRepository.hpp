#pragma once
#include <vector>

#include "hellha/domain/TicketHistory.hpp"

namespace hellha::repo {

class IHistoryRepository {
 public:
  virtual ~IHistoryRepository() = default;
  // Append-only. Call it inside the same ITransactionRunner::run as the change (BR-14).
  virtual void append(const domain::NewTicketHistory& entry) = 0;
  // Oldest first (BR-29).
  virtual std::vector<domain::TicketHistory> listForTicket(long long ticketId) const = 0;
};

}  // namespace hellha::repo
