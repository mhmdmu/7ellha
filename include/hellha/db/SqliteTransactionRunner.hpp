#pragma once
#include <functional>

#include "hellha/db/Database.hpp"
#include "hellha/repo/ITransactionRunner.hpp"

namespace hellha::db {

class SqliteTransactionRunner final : public repo::ITransactionRunner {
 public:
  explicit SqliteTransactionRunner(Database& db) : db_(db) {}

  void run(const std::function<void()>& work) override;

 private:
  Database& db_;
};

}  // namespace hellha::db
