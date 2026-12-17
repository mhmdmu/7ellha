#pragma once
// Password hashing behind an interface (NFR-05). Course compromise: per-user random salt +
// SHA-256(salt || password), NOT production grade. Services never see the algorithm, so tests can
// use a fake and the real one can be swapped later.
// TODO(owner: Habiba): the real implementation. Vendor a small public-domain SHA-256 under
// third_party/ (offline build, NFR-10).
#include <string>

namespace hellha {

struct PasswordHash {
  std::string salt;  // random, per user
  std::string hash;  // hex of SHA-256(salt || password)
};

class IPasswordHasher {
 public:
  virtual ~IPasswordHasher() = default;
  // Generates a fresh random salt. Callers have already checked the 8-character minimum (BR-18).
  virtual PasswordHash create(const std::string& password) const = 0;
  virtual bool verify(const std::string& password, const PasswordHash& stored) const = 0;
};

}  // namespace hellha
