#pragma once

#include <vector>

#include "hellha/db/Database.hpp"
#include "hellha/repo/IHistoryRepository.hpp"

namespace hellha::db {

class SqliteHistoryRepository final : public repo::IHistoryRepository {
 public:
  explicit SqliteHistoryRepository(Database& db) : db_(db) {}

  void append(const domain::NewTicketHistory& entry) override;
  std::vector<domain::TicketHistory> listForTicket(long long ticketId) const override;

 private:
  Database& db_;
};

}  // namespace hellha::db