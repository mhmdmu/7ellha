#include "hellha/db/SqliteTransactionRunner.hpp"

namespace hellha::db {

void SqliteTransactionRunner::run(const std::function<void()>& work) { db_.transaction(work); }

}  // namespace hellha::db
