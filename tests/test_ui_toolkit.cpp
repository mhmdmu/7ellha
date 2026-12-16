// UI toolkit contract tests. They run without a terminal (FakeToolkit), so screen
// behaviour that matters for requirements can be tested like any other service rule.
#include <string>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"

using namespace hellha::ui;
using testfw::FakeToolkit;

namespace {
FormSpec loginForm() {
  FormSpec f;
  f.fields = {Field::text("email", "Email", 0, true), Field::password("password", "Password")};
  return f;
}
}  // namespace

HELLHA_TEST(ui_utf8_limits_count_characters_not_bytes) {  // BR-25: limits are characters
  const std::string s = "\xC3\xA9\xC3\xA9\xC3\xA9";       // three 2-byte characters
  HELLHA_ASSERT(utf8Length(s) == 3);
  HELLHA_ASSERT(utf8Truncate(s, 2) == "\xC3\xA9\xC3\xA9");  // never cuts a character in half
  HELLHA_ASSERT(utf8Truncate("abc", 10) == "abc");
  HELLHA_ASSERT(utf8Truncate("abc", 0).empty());
}

HELLHA_TEST(ui_form_error_reshows_form_keeps_input_and_clears_password) {  // FR-02, NFR-01
  FakeToolkit ui;
  ui.formAnswers.push_back(FormValues{{"email", "a@x.com"}, {"password", "wrong"}});
  ui.formAnswers.push_back(FormValues{{"email", "a@x.com"}, {"password", "right-one"}});
  int calls = 0;
  const bool ok = ui.runForm(loginForm(), [&](const FormValues&) -> std::optional<std::string> {
    return ++calls == 1 ? std::optional<std::string>("Invalid email or password.") : std::nullopt;
  });
  HELLHA_ASSERT(ok);
  HELLHA_ASSERT(ui.formsShown.size() == 2);
  HELLHA_ASSERT(ui.formsShown[0].error.empty());
  HELLHA_ASSERT(ui.formsShown[1].error == "Invalid email or password.");
  HELLHA_ASSERT(ui.formsShown[1].fields[0].value == "a@x.com");  // email kept
  HELLHA_ASSERT(ui.formsShown[1].fields[1].value.empty());       // password cleared
}

HELLHA_TEST(ui_form_cancel_returns_false_and_never_submits) {
  FakeToolkit ui;  // empty queue = Esc
  bool submitted = false;
  const bool ok = ui.runForm(loginForm(), [&](const FormValues&) -> std::optional<std::string> {
    submitted = true;
    return std::nullopt;
  });
  HELLHA_ASSERT(!ok);
  HELLHA_ASSERT(!submitted);
}

HELLHA_TEST(
    ui_flash_is_shown_once_on_the_next_screen_only) {  // NFR-03: feedback after commit, once
  FakeToolkit ui;
  ui.flash(Tone::Success, "Ticket HL-000009 created.");
  ui.menu(MenuSpec{});
  ui.menu(MenuSpec{});
  HELLHA_ASSERT(ui.bannersSeen.size() == 2);
  HELLHA_ASSERT(ui.bannersSeen[0].has_value());
  HELLHA_ASSERT(ui.bannersSeen[0]->tone == Tone::Success);
  HELLHA_ASSERT(ui.bannersSeen[0]->text == "Ticket HL-000009 created.");
  HELLHA_ASSERT(!ui.bannersSeen[1].has_value());
}

HELLHA_TEST(ui_pick_returns_chosen_index_and_lists_every_option) {
  FakeToolkit ui;
  ui.menuAnswers.push_back(1);
  const auto r = ui.pick("Assign HL-000003", {"agent_demo", "agent_b"}, "Printer offline");
  HELLHA_ASSERT(r.has_value() && *r == 1);
  HELLHA_ASSERT(ui.menusShown.size() == 1);
  HELLHA_ASSERT(ui.menusShown[0].items.size() == 2);
  HELLHA_ASSERT(ui.menusShown[0].items[0].label == "agent_demo");
  HELLHA_ASSERT(ui.menusShown[0].subtitle == "Printer offline");
}
