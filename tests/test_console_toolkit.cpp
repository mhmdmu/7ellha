// Console backend contract tests (it takes streams, so no terminal is needed). They protect the
// promise that the same screen code behaves the same on the FTXUI and the plain-console backends.
#include <sstream>
#include <stdexcept>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "console/ConsoleToolkit.hpp"

using namespace hellha::ui;

namespace {
TableSpec twoRows() {
  TableSpec t;
  t.columns = {{"ID", 10}};
  t.rows = {{"HL-000001"}, {"HL-000002"}};
  t.hotkeys = {{'n', "New"}, {'a', "Assign"}};
  return t;
}
}  // namespace

HELLHA_TEST(ui_console_table_hotkey_returns_a_valid_row) {  // contract: Key.row is -1 only for an
                                                            // empty table
  std::istringstream in("a\nn 2\n");
  std::ostringstream out;
  ConsoleToolkit ui(in, out);
  const TableResult first = ui.table(twoRows());
  HELLHA_ASSERT(first.kind == TableResult::Kind::Key && first.key == 'a' && first.row == 0);
  const TableResult second = ui.table(twoRows());
  HELLHA_ASSERT(second.kind == TableResult::Kind::Key && second.key == 'n' && second.row == 1);
}

HELLHA_TEST(ui_console_table_hotkey_on_empty_table_returns_row_minus_one) {
  std::istringstream in("n\n");
  std::ostringstream out;
  ConsoleToolkit ui(in, out);
  TableSpec t = twoRows();
  t.rows.clear();
  const TableResult r = ui.table(t);
  HELLHA_ASSERT(r.kind == TableResult::Kind::Key && r.row == -1);
}

// A table with no detail screen does not offer "open" and ignores a bare row number.
HELLHA_TEST(ui_console_table_not_openable_rejects_a_row_number) {
  std::istringstream in("2\nn 2\n");
  std::ostringstream out;
  ConsoleToolkit ui(in, out);
  TableSpec t = twoRows();
  t.openable = false;
  const TableResult r = ui.table(t);
  HELLHA_ASSERT(r.kind == TableResult::Kind::Key && r.key == 'n' && r.row == 1);
  HELLHA_ASSERT(out.str().find("Row number to open") == std::string::npos);
  HELLHA_ASSERT(out.str().find("Not a valid choice.") != std::string::npos);
}

HELLHA_TEST(
    ui_console_form_preserves_trailing_spaces) {  // trimming is a service rule, not a UI rule
  std::istringstream in("a@x.com\nsecret  \n");
  std::ostringstream out;
  ConsoleToolkit ui(in, out);
  FormSpec f;
  f.fields = {Field::text("email", "Email"), Field::password("pw", "Password")};
  const auto v = ui.form(f);
  HELLHA_ASSERT(v.has_value());
  HELLHA_ASSERT(v->at("pw") == "secret  ");
}

HELLHA_TEST(ui_console_form_choice_accepts_number_or_name_and_end_of_input_cancels) {
  {
    std::istringstream in("3\n");
    std::ostringstream out;
    ConsoleToolkit ui(in, out);
    FormSpec f;
    f.fields = {Field::choice("priority", "Priority", {"Low", "Medium", "High"}, "Medium")};
    const auto v = ui.form(f);
    HELLHA_ASSERT(v.has_value() && v->at("priority") == "High");
  }
  {
    std::istringstream in("Low\n");
    std::ostringstream out;
    ConsoleToolkit ui(in, out);
    FormSpec f;
    f.fields = {Field::choice("priority", "Priority", {"Low", "Medium", "High"}, "Medium")};
    const auto v = ui.form(f);
    HELLHA_ASSERT(v.has_value() && v->at("priority") == "Low");
  }
  {
    std::istringstream in("");  // EOF
    std::ostringstream out;
    ConsoleToolkit ui(in, out);
    FormSpec f;
    f.fields = {Field::text("a", "A")};
    HELLHA_ASSERT(!ui.form(f).has_value());
  }
}

HELLHA_TEST(ui_screens_reject_reserved_or_duplicate_hotkeys) {  // a clash must fail loudly, not
                                                                // silently never fire
  testfw::FakeToolkit ui;
  for (char bad : {'j', 'k', '5', ' '}) {
    TableSpec t = twoRows();
    t.hotkeys = {{bad, "Oops"}};
    bool threw = false;
    try {
      ui.table(t);
    } catch (const std::logic_error&) {
      threw = true;
    }
    HELLHA_ASSERT(threw);
  }
  DetailSpec d;
  d.hotkeys = {{'c', "Comment"}, {'c', "Again"}};
  bool threw = false;
  try {
    ui.detail(d);
  } catch (const std::logic_error&) {
    threw = true;
  }
  HELLHA_ASSERT(threw);
}
