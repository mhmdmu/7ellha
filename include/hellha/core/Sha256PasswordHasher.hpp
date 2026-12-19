#pragma once
#include <string>

#include "hellha/core/PasswordHasher.hpp"

namespace hellha {

// Lower-case hex SHA-256 of `data` (FIPS 180-4). Exposed so tests can check known vectors.
std::string sha256Hex(const std::string& data);

// Course-grade hashing: random per-user salt + SHA-256(salt || password) (NFR-05).
class Sha256PasswordHasher final : public IPasswordHasher {
 public:
  PasswordHash create(const std::string& password) const override;
  bool verify(const std::string& password, const PasswordHash& stored) const override;
};

}  // namespace hellha