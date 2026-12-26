#pragma once

#include <optional>
#include <vector>

#include "hellha/db/Database.hpp"
#include "hellha/repo/ITicketRepository.hpp"

namespace hellha::db {

class SqliteTicketRepository final : public repo::ITicketRepository {
 public:
  explicit SqliteTicketRepository(Database& db) : db_(db) {}

  domain::Ticket insert(const domain::NewTicket& ticket) override;
  std::optional<domain::Ticket> findById(long long id) const override;
  std::vector<domain::Ticket> list(const repo::TicketQuery& query) const override;

  void updateStatus(long long ticketId, domain::TicketStatus status,
                    const Timestamp& updatedAt) override;
  void updateAssignee(long long ticketId, long long assigneeId,
                      const Timestamp& updatedAt) override;
  void updatePriority(long long ticketId, domain::Priority priority,
                      const Timestamp& updatedAt) override;

  int countActiveAssignedTo(long long agentId) const override;
  domain::DashboardCounts dashboardCounts() const override;

 private:
  Database& db_;
};

}  // namespace hellha::db
