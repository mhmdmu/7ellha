#pragma once

#include <vector>

#include "hellha/db/Database.hpp"
#include "hellha/repo/ICommentRepository.hpp"

namespace hellha::db {

class SqliteCommentRepository final : public repo::ICommentRepository {
 public:
  explicit SqliteCommentRepository(Database& db) : db_(db) {}

  domain::Comment insert(const domain::NewComment& comment) override;
  std::vector<domain::Comment> listForTicket(long long ticketId) const override;

 private:
  Database& db_;
};

}  // namespace hellha::db
