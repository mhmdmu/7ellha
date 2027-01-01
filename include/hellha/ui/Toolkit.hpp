// 7ellha UI toolkit - the ONLY header screen code needs to include.
//
// Screens are written against `Toolkit`. They never see FTXUI. The build option
// HELLHA_USE_FTXUI picks the backend (FTXUI or plain console), so a screen
// written once works in both and the PRD's fallback plan costs nothing extra.
//
// Every call is BLOCKING: it shows one screen, waits for the user, returns the
// result. No event loops, no components, no state machines in screen code.
#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hellha::ui {

// ---------------------------------------------------------------- shared types

// Banner tone. The banner always carries a text tag ([OK], [ERROR]...), so
// meaning never depends on colour alone (NFR-09).
enum class Tone { Success, Error, Warning, Info };

// Text emphasis for table cells, stats and detail values. Colour is only a
// second channel: the label text always says what it is (NFR-09).
//   Status convention : Open=Info, In Progress=Warn, Resolved=Good, Closed=Muted
//   Priority convention: Critical=Bad (prefix "! "), High=Warn, Medium=Normal, Low=Muted
enum class Emphasis { Normal, Muted, Info, Good, Warn, Bad };

// A key shown in the footer. Tables and detail screens return it when pressed.
// Not allowed (the screen throws std::logic_error): 'j' and 'k' (navigation), digits (row numbers
// in the console backend), non-printable characters, and duplicates. Prefer lowercase letters and
// '/'.
struct Hotkey {
  char key;
  std::string label;
};

// ------------------------------------------------------------------------ menu

struct MenuItem {
  std::string label;
  std::string hint = {};  // optional dim text on the right
  bool enabled = true;
};

struct Stat {  // one card in the optional stats strip (admin dashboard)
  std::string label;
  std::string value;
  Emphasis emphasis = Emphasis::Normal;
  std::string note = {};  // optional dim line under the value, e.g. "not closed"
};

struct MenuSpec {
  std::string title;
  std::string subtitle;
  std::vector<Stat> stats;  // empty = no strip
  std::vector<MenuItem> items;
  int selected = 0;
};

// ------------------------------------------------------------------------ form

enum class FieldKind { Text, Password, Multiline, Choice };

struct Field {
  std::string id;  // key in the returned FormValues
  std::string label;
  FieldKind kind = FieldKind::Text;
  std::string value;  // initial value
  std::string placeholder;
  std::size_t maxLen = 0;            // 0 = unlimited. Counted in characters, not bytes.
  bool required = false;             // only draws the "*"; validation lives in services
  bool keepOnError = true;           // false = cleared when submit fails (passwords)
  std::vector<std::string> choices;  // Choice only; value must be one of these

  static Field text(std::string id, std::string label, std::size_t maxLen = 0,
                    bool required = false, std::string placeholder = {}) {
    Field f;
    f.id = std::move(id);
    f.label = std::move(label);
    f.maxLen = maxLen;
    f.required = required;
    f.placeholder = std::move(placeholder);
    return f;
  }
  static Field password(std::string id, std::string label, bool required = true,
                        std::string placeholder = {}) {
    Field f = text(std::move(id), std::move(label), 0, required, std::move(placeholder));
    f.kind = FieldKind::Password;
    f.keepOnError = false;
    return f;
  }
  static Field multiline(std::string id, std::string label, std::size_t maxLen = 0,
                         bool required = false, std::string placeholder = {}) {
    Field f = text(std::move(id), std::move(label), maxLen, required, std::move(placeholder));
    f.kind = FieldKind::Multiline;
    return f;
  }
  static Field choice(std::string id, std::string label, std::vector<std::string> choices,
                      std::string selected = {}, bool required = false) {
    Field f;
    f.id = std::move(id);
    f.label = std::move(label);
    f.kind = FieldKind::Choice;
    f.choices = std::move(choices);
    f.value = selected.empty() && !f.choices.empty() ? f.choices.front() : std::move(selected);
    f.required = required;
    return f;
  }
};

struct FormSpec {
  std::string title;
  std::string subtitle;
  std::vector<Field> fields;
  std::string submitLabel = "Submit";
  std::string error;  // shown as an [ERROR] banner when non-empty
  int width = 72;     // form box width in columns
};

using FormValues = std::map<std::string, std::string>;  // Field::id -> text (Choice: chosen text)

// ----------------------------------------------------------------------- table

struct Cell {
  std::string text;
  Emphasis emphasis = Emphasis::Normal;
  Cell() = default;
  Cell(const char* t) : text(t) {}  // NOLINT implicit on purpose
  Cell(std::string t, Emphasis e = Emphasis::Normal) : text(std::move(t)), emphasis(e) {}
};
using Row = std::vector<Cell>;

struct Column {
  std::string title;
  int width = 0;  // fixed width in columns; 0 = takes the leftover space (use for ONE column)
};

struct TableSpec {
  std::string title;
  std::string subtitle;    // e.g. "7 tickets, newest first"
  std::string filterLine;  // e.g. "Status: Open   Priority: All   Search: -"
  std::vector<Column> columns;
  std::vector<Row> rows;
  std::vector<Hotkey> hotkeys;  // extra actions, e.g. {'n',"New ticket"}
  std::string emptyMessage = "Nothing to show.";
  int selected = 0;      // initial row (restore it after returning from a detail screen)
  bool openable = true;  // false = no detail screen: Enter does nothing and is not offered
};

struct TableResult {
  enum class Kind { Back, Open, Key };
  Kind kind = Kind::Back;
  int row = -1;  // Open: row index. Key: row under the cursor, or -1 if the table is empty
  char key = 0;  // Key only
};

// ---------------------------------------------------------------------- detail

struct KeyValue {
  std::string key;
  std::string value;
  Emphasis emphasis = Emphasis::Normal;
};

struct Entry {         // one comment or history line
  std::string header;  // "2026-12-09 09:02 UTC  agent_demo (Support Agent)"
  std::string body;    // may be long; wrapped
};

struct Section {
  std::string title;  // "Comments"; the count is appended for you
  std::vector<Entry> entries;
  std::string emptyMessage = "Nothing yet.";
  bool showCount = true;
};

struct DetailSpec {
  std::string title;  // "HL-000006 - Laptop battery drains in 1 hour"
  std::string subtitle;
  std::vector<KeyValue> fields;  // drawn in two columns
  std::vector<Section> sections;
  std::vector<Hotkey> hotkeys;  // e.g. {'c',"Comment"}, {'a',"Assign"}
};

struct DetailResult {
  enum class Kind { Back, Key };
  Kind kind = Kind::Back;
  char key = 0;
};

// --------------------------------------------------------------------- confirm

struct ConfirmSpec {
  std::string title;
  std::string message;
  std::string yesLabel = "Yes";
  std::string noLabel = "No";
  bool defaultYes = false;  // destructive/irreversible actions: keep false
};

// --------------------------------------------------------------------- Toolkit

class Toolkit {
 public:
  virtual ~Toolkit() = default;

  // Shown top right on every screen: "admin_demo - Administrator". Empty = "Not signed in".
  void setSession(std::string label) { session_ = std::move(label); }

  // One-shot message shown on the NEXT screen only (success/error feedback, NFR-01).
  // Call it AFTER the service reports a committed result (NFR-03).
  void flash(Tone tone, std::string text) { banner_ = Banner{tone, std::move(text)}; }

  // --- the six primitives -------------------------------------------------
  // Menu: index of the chosen item, or nullopt for Esc (= go back).
  virtual std::optional<int> menu(const MenuSpec& spec) = 0;
  // Form: values on submit, nullopt on Esc (= cancel).
  virtual std::optional<FormValues> form(const FormSpec& spec) = 0;
  // Table: scrollable list. See TableResult.
  virtual TableResult table(const TableSpec& spec) = 0;
  // Detail: read-only record with scrollable sections. See DetailResult.
  virtual DetailResult detail(const DetailSpec& spec) = 0;
  // Confirm: true only if the user explicitly says yes.
  virtual bool confirm(const ConfirmSpec& spec) = 0;

  // --- helpers built on the primitives --------------------------------------
  // Submit callback: return nullopt on success, or the error text to show.
  using SubmitFn = std::function<std::optional<std::string>(const FormValues&)>;

  // Re-shows the form with an error banner and the user's input kept until
  // `submit` succeeds (returns true) or the user presses Esc (returns false).
  bool runForm(FormSpec spec, const SubmitFn& submit);

  // Menu of plain strings: index or nullopt. For agent pickers, filters, priorities.
  std::optional<int> pick(const std::string& title, const std::vector<std::string>& options,
                          const std::string& subtitle = {});

  struct Banner {
    Tone tone;
    std::string text;
  };

 protected:
  std::optional<Banner> takeBanner();  // backends call this once per screen
  static void validateHotkeys(
      const std::vector<Hotkey>& keys);  // backends call this in table()/detail()
  const std::string& session() const { return session_; }

 private:
  std::string session_;
  std::optional<Banner> banner_;
};

// Creates the backend selected at build time (HELLHA_USE_FTXUI). The ONLY place
// application code touches a concrete UI.
std::unique_ptr<Toolkit> makeToolkit();

// ------------------------------------------------------------- text utilities
// UTF-8 aware. Field limits in BR-25 are characters, not bytes.
std::size_t utf8Length(const std::string& s);
std::string utf8Truncate(const std::string& s, std::size_t maxChars);

}  // namespace hellha::ui
