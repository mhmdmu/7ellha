#pragma once
// Ticket ID display/parse rules (BR-24, BR-28). The ONLY place the "HL" prefix exists.
// Tickets are stored as AUTOINCREMENT integers; the prefix is added for display and removed for
// lookup. Screens and services must call these helpers; never build or split "HL-..." strings by
// hand.
#include <cctype>
#include <string>

namespace hellha::domain {

inline constexpr const char* kTicketPrefix = "HL";

// 9 -> "HL-000009". (Ids above 999999 simply print more digits; parse() would reject them.)
inline std::string formatTicketId(long long id) {
  std::string digits = std::to_string(id);
  if (digits.size() < 6) digits.insert(0, 6 - digits.size(), '0');
  return std::string(kTicketPrefix) + "-" + digits;
}

// Accepts "HL-000012" case-insensitively, ignoring surrounding spaces (BR-28).
// Returns false for a wrong prefix, a missing dash, anything but exactly six digits, or id 0.
inline bool parseTicketId(const std::string& text, long long& out) {
  const auto b = text.find_first_not_of(" \t");
  if (b == std::string::npos) return false;
  const auto e = text.find_last_not_of(" \t");
  const std::string t = text.substr(b, e - b + 1);

  const std::string prefix = kTicketPrefix;
  if (t.size() != prefix.size() + 1 + 6) return false;
  for (std::size_t i = 0; i < prefix.size(); ++i)
    if (std::toupper(static_cast<unsigned char>(t[i])) != prefix[i]) return false;
  if (t[prefix.size()] != '-') return false;
  long long v = 0;
  for (std::size_t i = prefix.size() + 1; i < t.size(); ++i) {
    if (t[i] < '0' || t[i] > '9') return false;
    v = v * 10 + (t[i] - '0');
  }
  if (v == 0) return false;
  out = v;
  return true;
}

}  // namespace hellha::domain
