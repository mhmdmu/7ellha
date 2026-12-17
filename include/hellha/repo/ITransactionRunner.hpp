#pragma once
// Lets a service make "mutation + history" atomic (BR-14) without knowing about SQLite.
// The SQLite adapter wraps db::Database::transaction. If `work` throws, everything rolls back and
// the exception propagates; the service turns it into ErrorCode::Internal.
#include <functional>

namespace hellha::repo {

class ITransactionRunner {
 public:
  virtual ~ITransactionRunner() = default;
  virtual void run(const std::function<void()>& work) = 0;
};

}  // namespace hellha::repo
