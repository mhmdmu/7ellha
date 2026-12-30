#pragma once
// Deterministic demo and test data (PRD Section 17, BR-21, BR-31). The ONLY seed path: no SQL
// fixture. Every account and ticket goes through the real services and each actor's session, so
// hashing, permission rules and history writes follow the normal paths.
//
//   Name      Email                   Role                        PRD key
//   Mohammad  mohammad@hellha.local   Administrator (bootstrap)   admin_demo
//   Ali       ali@hellha.local        Support Agent               agent_demo
//   Ehab      ehab@hellha.local       Support Agent               agent_b
//   Ahmed     ahmed@hellha.local      Support Agent, deactivated  agent_inactive
//   Reham     reham@hellha.local      Employee                    employee_a
//   Habiba    habiba@hellha.local     Employee                    employee_b
//
// Password for every account: kDemoPassword. Tickets HL-000001..HL-000008 follow the Section 17
// table; the next created ticket is HL-000009.
#include "hellha/core/PasswordHasher.hpp"
#include "hellha/repo/IHistoryRepository.hpp"
#include "hellha/repo/ITicketRepository.hpp"
#include "hellha/repo/ITransactionRunner.hpp"
#include "hellha/repo/IUserRepository.hpp"

namespace hellha::app {

inline constexpr const char* kDemoPassword = "demo1234";

// Seeds an EMPTY database in one transaction and throws StorageError if any step fails (nothing is
// kept). Timestamps come from a fixed clock, so every run produces the same data; only the random
// per-user password salts (NFR-05) differ.
void seedDemoData(repo::IUserRepository& users, repo::ITicketRepository& tickets,
                  repo::IHistoryRepository& history, repo::ITransactionRunner& tx,
                  const IPasswordHasher& hasher);

}  // namespace hellha::app
