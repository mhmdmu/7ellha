#include "hellha/ui/Toolkit.hpp"

#include <set>
#include <stdexcept>

namespace hellha::ui {

std::optional<Toolkit::Banner> Toolkit::takeBanner() {
  auto b = std::move(banner_);
  banner_.reset();
  return b;
}

void Toolkit::validateHotkeys(const std::vector<Hotkey>& keys) {
  std::set<char> seen;
  for (const auto& h : keys) {
    if (h.key == 'j' || h.key == 'k')
      throw std::logic_error(std::string("Hotkey '") + h.key + "' is reserved for navigation");
    if (h.key >= '0' && h.key <= '9')
      throw std::logic_error("Digits are reserved for row numbers and cannot be hotkeys");
    if (h.key < 33 || h.key > 126)
      throw std::logic_error("A hotkey must be a printable, non-space ASCII character");
    if (!seen.insert(h.key).second)
      throw std::logic_error(std::string("Hotkey '") + h.key + "' is used twice");
  }
}

bool Toolkit::runForm(FormSpec spec, const SubmitFn& submit) {
  for (;;) {
    auto values = form(spec);
    if (!values) return false;  // Esc
    auto err = submit(*values);
    if (!err) return true;  // committed
    spec.error = *err;
    for (auto& f : spec.fields) {
      auto it = values->find(f.id);
      if (it != values->end()) f.value = f.keepOnError ? it->second : std::string();
    }
  }
}

std::optional<int> Toolkit::pick(const std::string& title, const std::vector<std::string>& options,
                                 const std::string& subtitle) {
  MenuSpec m;
  m.title = title;
  m.subtitle = subtitle;
  for (const auto& o : options) m.items.push_back(MenuItem{o, {}, true});
  return menu(m);
}

std::size_t utf8Length(const std::string& s) {
  std::size_t n = 0;
  for (unsigned char c : s)
    if ((c & 0xC0) != 0x80) ++n;  // count lead bytes only
  return n;
}

std::string utf8Truncate(const std::string& s, std::size_t maxChars) {
  std::size_t chars = 0, i = 0;
  while (i < s.size()) {
    if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) {
      if (chars == maxChars) return s.substr(0, i);
      ++chars;
    }
    ++i;
  }
  return s;
}

}  // namespace hellha::ui
