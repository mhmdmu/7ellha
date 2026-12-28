#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string>

namespace hellha {

// Removes leading and trailing whitespace.
inline std::string trim(const std::string& s) {
  auto notSpace = [](char c) { return std::isspace(static_cast<unsigned char>(c)) == 0; };
  auto begin = std::find_if(s.begin(), s.end(), notSpace);
  auto end = std::find_if(s.rbegin(), s.rend(), notSpace).base();
  return begin < end ? std::string(begin, end) : std::string();
}

// BR-25: counts characters, not bytes
inline std::size_t utf8Length(const std::string& s) {
  return static_cast<std::size_t>(std::count_if(
      s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

}  // namespace hellha
