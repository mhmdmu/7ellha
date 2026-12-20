#pragma once
// Lets a service make "mutation + history" atomic (BR-14) without knowing about SQLite.
// The SQLite adapter wraps db::Database::transaction. If `work` throws, everything rolls back and
// the exception propagates; the service turns it into ErrorCode::Internal.
// Nested calls use savepoints: if an inner `run` throws and the outer caller catches it, only the
// inner work rolls back and the outer transaction can still commit. To preserve BR-14 atomicity,
// do not catch and swallow failures from required writes (such as history inserts).
#include <functional>

namespace hellha::repo {

class ITransactionRunner {
 public:
  virtual ~ITransactionRunner() = default;
  virtual void run(const std::function<void()>& work) = 0;
};

}  // namespace hellha::repo
