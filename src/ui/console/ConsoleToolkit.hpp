// Plain-console backend (the PRD fallback). Private to hellha_ui: application code uses
// makeToolkit(). include this; use makeToolkit().
#pragma once

#include <iosfwd>

#include "hellha/ui/Toolkit.hpp"

namespace hellha::ui {

class ConsoleToolkit final : public Toolkit {
 public:
  ConsoleToolkit(std::istream& in, std::ostream& out) : in_(in), out_(out) {}

  std::optional<int> menu(const MenuSpec& spec) override;
  std::optional<FormValues> form(const FormSpec& spec) override;
  TableResult table(const TableSpec& spec) override;
  DetailResult detail(const DetailSpec& spec) override;
  bool confirm(const ConfirmSpec& spec) override;

 private:
  void header(const std::string& title, const std::string& subtitle);
  bool readLine(std::string& line);

  std::istream& in_;
  std::ostream& out_;
};

}  // namespace hellha::ui
