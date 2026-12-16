// FTXUI backend. Private to hellha_ui: application code uses makeToolkit().
// Only tests include it directly, for headless rendering.
#pragma once

#include <memory>
#include <string>

#include "hellha/ui/Toolkit.hpp"

namespace hellha::ui {

class FtxuiToolkit final : public Toolkit {
 public:
  FtxuiToolkit();
  ~FtxuiToolkit() override;

  // Headless mode: every primitive renders its first frame at cols x rows into
  // lastFrame() (ANSI text) and returns immediately with a "cancelled" result.
  // This is how the design PNGs are produced from the real widgets.
  void enableHeadless(int cols, int rows);
  const std::string& lastFrame() const;

  std::optional<int> menu(const MenuSpec& spec) override;
  std::optional<FormValues> form(const FormSpec& spec) override;
  TableResult table(const TableSpec& spec) override;
  DetailResult detail(const DetailSpec& spec) override;
  bool confirm(const ConfirmSpec& spec) override;

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace hellha::ui
