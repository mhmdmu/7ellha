# 7ellha UI Toolkit: API Reference

Look-up reference for screen code. For each thing you want to show, it tells you **which call to make, what to pass, and what you get back**.
The PRD rules screens must follow are under [Rules that apply to every call](#rules-that-apply-to-every-call). The 18 designs are the `NN-*.png` files next to this one.

- [Setup](#setup)
- [I want to... (quick lookup)](#i-want-to-quick-lookup)
- [Rules that apply to every call](#rules-that-apply-to-every-call)
- [`menu`](#menu) · [`form`](#form) and [`runForm`](#runform) · [`table`](#table) · [`detail`](#detail) · [`confirm`](#confirm) · [`flash`](#flash) · [`pick`](#pick) · [`setSession`](#setsession)
- [Emphasis (colour plus text)](#emphasis)
- [Helper functions](#helper-functions)
- [Console vs FTXUI differences](#console-vs-ftxui-differences)
- [Errors and exceptions](#errors-and-exceptions)
- [Complete mini example](#complete-mini-example)

---

## Setup

```cpp
#include "hellha/ui/Toolkit.hpp"          // the ONLY UI header you include. Capital T (Linux is case-sensitive).
using namespace hellha::ui;

auto ui = makeToolkit();                  // std::unique_ptr<Toolkit>; FTXUI or console, chosen at build time
void myScreen(Toolkit& ui /*, services... */);   // screens take a Toolkit&
```

You never include FTXUI headers, never write event loops, and never know which backend is running.
`makeToolkit()` is called **once**, in `App.cpp`.

---

## I want to... (quick lookup)

| I want to | Call | Returns |
|---|---|---|
| Show a home screen or a list of actions | `ui.menu(MenuSpec)` | `std::optional<int>`: chosen item index, `nullopt` = Esc |
| Let the user choose one of some strings | `ui.pick(title, options)` | `std::optional<int>`: index, `nullopt` = Esc |
| Ask for input (create ticket, comment, search) | `ui.runForm(FormSpec, submitFn)` | `bool`: `true` = submitted OK, `false` = Esc |
| Ask for input once, no retry loop | `ui.form(FormSpec)` | `std::optional<FormValues>`: values, `nullopt` = Esc |
| Show a list of tickets or users | `ui.table(TableSpec)` | `TableResult`: `Back`, `Open(row)` or `Key(char, row)` |
| Show one ticket with comments and history | `ui.detail(DetailSpec)` | `DetailResult`: `Back` or `Key(char)` |
| Ask "are you sure?" | `ui.confirm(ConfirmSpec)` | `bool`: `true` only on an explicit yes |
| Show a success/error message on the **next** screen | `ui.flash(Tone, text)` | nothing |
| Show who is logged in (top right) | `ui.setSession("name - Role")` | nothing |
| Print a ticket ID / read one the user typed | `formatTicketId(id)` / `parseTicketId(text, id)` | see [Helper functions](#helper-functions) |
| Count or cut text by characters | `utf8Length(s)` / `utf8Truncate(s, n)` | see [Helper functions](#helper-functions) |

---

## Rules that apply to every call

- **Blocking.** A call shows one screen, waits for the user, and returns. Nothing runs in the background.
- **Esc is always "back / cancel".** It shows up as `nullopt` (menu, form, pick), `Back` (table, detail) or `false` (confirm).
- **Flash messages are one-shot.** `flash()` queues a banner that appears on the *next* screen you show (any primitive), then disappears.
- **Lengths are characters, not bytes.** `maxLen` and `utf8Truncate` count UTF-8 characters.
- **The toolkit never validates or trims.** `required` only draws a `*`. Rules, limits and trimming belong to services.
- **Row and item indexes are 0-based** and index straight into the vectors you passed in.
- **Timestamps** you display must end with `UTC` (BR-27). The toolkit shows "All times UTC" in every footer.
- **Flash only after commit** (NFR-03). Never before the service reports success.
- **Show only actions the service would allow.** Build hotkeys from role and ticket state; the service still re-checks (BR-06, BR-10).
- **Unauthorized ticket lookup looks exactly like not found** (FR-07). Same message, same screen.
- **Lists are newest first and scroll; no pagination** (BR-22). Restore `TableSpec::selected` when returning from a detail screen.
- **Test screens without a terminal** with `tests/FakeToolkit.hpp`: push scripted answers (`ui.formAnswers.push_back(...)`), run the screen, assert on `ui.formsShown.back().error`. See `tests/test_ui_toolkit.cpp`.

---

## menu

```cpp
std::optional<int> Toolkit::menu(const MenuSpec& spec);
```

**Pass: `MenuSpec`**

| Field | Type | Default | Meaning |
|---|---|---|---|
| `title` | `std::string` | | Screen heading, e.g. `"Employee home"` |
| `subtitle` | `std::string` | | Dim text next to the heading |
| `stats` | `std::vector<Stat>` | empty | Optional strip of cards above the menu (admin dashboard). Empty = no strip |
| `items` | `std::vector<MenuItem>` | | The choices |
| `selected` | `int` | `0` | Item highlighted at start (use it to return the cursor to where it was) |

`MenuItem`: `{ label, hint = "", enabled = true }`. `hint` is dim text on the right. A disabled item is dimmed and cannot be chosen.
`Stat`: `{ label, value, emphasis = Normal, note = "" }`. `note` is a dim line under the value, e.g. `"not closed"`.

**Returns:** `std::optional<int>`

| Value | Meaning |
|---|---|
| `0 ... items.size()-1` | The user chose that item |
| `nullopt` | The user pressed Esc (console: typed `0`, or input ended) |

**Keys:** FTXUI: `Up`/`Down` or `j`/`k` move, `1`-`9` choose that item immediately, `Enter` selects, `Esc` back. Console: type the item number; `0` = back.

```cpp
MenuSpec m;
m.title = "Employee home";
m.items = {{"Create ticket", "Report a new IT issue"},
           {"My tickets",    "Track your requests"},
           {"Log out"}};
if (auto c = ui.menu(m)) {
  switch (*c) { case 0: /* create */ break; case 1: /* list */ break; case 2: /* logout */ break; }
} else { /* Esc: treat as log out or back */ }
```

---

## form

```cpp
std::optional<FormValues> Toolkit::form(const FormSpec& spec);
using FormValues = std::map<std::string, std::string>;     // Field::id -> text
```

**Pass: `FormSpec`**

| Field | Type | Default | Meaning |
|---|---|---|---|
| `title` | `std::string` | | Screen heading |
| `subtitle` | `std::string` | | Dim text next to the heading, e.g. `"Fields marked * are required"` |
| `fields` | `std::vector<Field>` | | The inputs, top to bottom |
| `submitLabel` | `std::string` | `"Submit"` | Text on the submit button |
| `error` | `std::string` | empty | When non-empty, an `[ERROR]` banner is shown above the form |
| `width` | `int` | `72` | Form width in columns |

**Build fields with these four helpers** (each returns a `Field`):

| Helper | Signature | Notes |
|---|---|---|
| `Field::text` | `(id, label, maxLen = 0, required = false, placeholder = "")` | Single line |
| `Field::password` | `(id, label, required = true, placeholder = "")` | Masked in FTXUI; **cleared** when a submit fails (`keepOnError = false`) |
| `Field::multiline` | `(id, label, maxLen = 0, required = false, placeholder = "")` | Several lines; `Enter` inserts a line break |
| `Field::choice` | `(id, label, choices, selected = "", required = false)` | One of `choices`. If `selected` is empty, the first choice is preselected |

`Field` members you can also set directly: `value` (initial text), `placeholder`, `maxLen` (0 = unlimited), `required` (draws `*` only), `keepOnError` (default `true`), `choices`.

**Returns:** `std::optional<FormValues>`

| Value | Meaning |
|---|---|
| a map | Submitted. **Every** field `id` is a key. Values are exactly what the user typed (not trimmed). A `choice` gives the chosen text |
| `nullopt` | The user pressed Esc (cancelled) |

**Keys:** FTXUI: `Tab` / `Up` / `Down` move between fields, `Enter` moves to the next field (and submits when the Submit button is highlighted), `Left`/`Right` change a choice, `Esc` cancels. Characters beyond `maxLen` are cut off as the user types.
Console: one line per field. `Enter` keeps the shown value, `-` clears the field, `:q` cancels, choices are picked by number or exact name, text beyond `maxLen` is cut with a notice.

### runForm

```cpp
using SubmitFn = std::function<std::optional<std::string>(const FormValues&)>;
bool Toolkit::runForm(FormSpec spec, const SubmitFn& submit);
```

Shows the form, calls your `submit` with the values, and **repeats until it succeeds or the user cancels**. This is the call to use for almost every form.

| Your `submit` returns | What happens |
|---|---|
| `std::nullopt` | Success: `runForm` returns `true` |
| a `std::string` | Failure: the form is shown again with that text as the `[ERROR]` banner. The user's input is kept, **except** fields with `keepOnError = false` (passwords), which are emptied |

`runForm` returns `false` if the user pressed Esc. It does **not** flash anything: call `flash(Tone::Success, ...)` yourself after it returns `true`.

```cpp
FormSpec f;
f.title = "Create ticket";
f.subtitle = "Fields marked * are required";
f.submitLabel = "Submit ticket";
f.fields = {Field::text("title", "Title", 100, true, "Short summary"),
            Field::text("category", "Category", 50, true),
            Field::choice("priority", "Priority", {"Low", "Medium", "High"}, "Medium"),
            Field::multiline("description", "Description", 2000, true)};

bool ok = ui.runForm(f, [&](const FormValues& v) -> std::optional<std::string> {
  auto r = ticketService.create(session, v.at("title"), v.at("category"),
                                v.at("priority"), v.at("description"));   // service names are placeholders
  if (!r) return r.error();          // the service's message, shown as the [ERROR] banner
  return std::nullopt;               // committed
});
if (ok) ui.flash(Tone::Success, "Ticket created.");     // only after the service succeeded
```

`v.at("id")` always exists for every field you declared, so it never throws.

---

## table

```cpp
TableResult Toolkit::table(const TableSpec& spec);
```

**Pass: `TableSpec`**

| Field | Type | Default | Meaning |
|---|---|---|---|
| `title` | `std::string` | | Screen heading, e.g. `"My tickets"` |
| `subtitle` | `std::string` | | e.g. `"7 tickets, newest first"` |
| `filterLine` | `std::string` | empty | One line under the heading, e.g. `"Status: Open   Priority: All   Search: -"` |
| `columns` | `std::vector<Column>` | | `Column{ title, width }`. `width` in characters; `0` = takes the leftover space (use for **one** column only, usually Title) |
| `rows` | `std::vector<Row>` | | `Row` = `std::vector<Cell>`, one cell per column |
| `hotkeys` | `std::vector<Hotkey>` | empty | Extra actions, e.g. `{'n', "New ticket"}`. Shown in the footer |
| `emptyMessage` | `std::string` | `"Nothing to show."` | Shown when `rows` is empty |
| `selected` | `int` | `0` | Row highlighted at start. Pass the last row back in after returning from a detail screen |
| `openable` | `bool` | `true` | `false` when rows have no detail screen (e.g. Users): Enter does nothing and the footer does not offer "Open" |

`Cell`: `Cell("text")` or `Cell(text, Emphasis)`. A plain string converts to a `Cell` automatically, so a row can mix both:
`t.rows.push_back({formatTicketId(id), title, Cell(status, Emphasis::Info), priority});`

**Returns: `TableResult`**

| `kind` | When | `row` | `key` |
|---|---|---|---|
| `Back` | Esc (console: `0`, or input ended) | `-1` | `0` |
| `Open` | Enter on a row (console: typed the row number) | index into `spec.rows` | `0` |
| `Key` | A hotkey was pressed | row under the cursor, or `-1` **only if the table is empty** | the hotkey char |

**Keys:** FTXUI: `Up`/`Down` or `j`/`k`, `PageUp`/`PageDown` (10 rows), `Home`/`End`, `Enter` opens, hotkeys, `Esc` back.
Console: row number opens it, `0` = back, a hotkey letter acts on `spec.selected`, and `a 3` acts on row 3 (`a` = the hotkey).

**Hotkey rules:** a printable ASCII character that is not `j`, not `k`, not a digit, and not used twice. Otherwise `table()` throws `std::logic_error` on first use.

```cpp
TableSpec t;
t.title = "My tickets";
t.subtitle = std::to_string(tickets.size()) + " tickets, newest first";
t.columns = {{"ID", 10}, {"Title", 0}, {"Status", 12}, {"Priority", 10}, {"Created (UTC)", 18}};
for (const auto& k : tickets)
  t.rows.push_back({formatTicketId(k.id), k.title, Cell(k.status, Emphasis::Info), k.priority, k.created + " UTC"});
t.hotkeys = {{'n', "New ticket"}, {'/', "Find by ID"}};
t.emptyMessage = "You have no tickets yet. Press n to create one.";
t.selected = lastRow;

for (;;) {
  TableResult r = ui.table(t);
  if (r.kind == TableResult::Kind::Back) break;
  if (r.kind == TableResult::Kind::Open) { openTicket(ui, tickets[r.row]); t.selected = r.row; }
  if (r.kind == TableResult::Kind::Key && r.key == 'n') createTicket(ui);
}
```

---

## detail

```cpp
DetailResult Toolkit::detail(const DetailSpec& spec);
```

**Pass: `DetailSpec`**

| Field | Type | Default | Meaning |
|---|---|---|---|
| `title` | `std::string` | | e.g. `"HL-000006 - Laptop battery drains in 1 hour"` |
| `subtitle` | `std::string` | | Dim text next to the heading |
| `fields` | `std::vector<KeyValue>` | | The facts block (status, priority, assignee...), drawn in two columns |
| `sections` | `std::vector<Section>` | | Scrollable blocks, typically Comments and History |
| `hotkeys` | `std::vector<Hotkey>` | empty | Actions shown in the footer, e.g. `{'c',"Comment"}`, `{'a',"Assign"}` |

`KeyValue`: `{ key, value, emphasis = Normal }`.
`Section`: `{ title, entries, emptyMessage = "Nothing yet.", showCount = true }`. The count is appended to the title for you.
`Entry`: `{ header, body }`. `header` is e.g. `"2026-12-09 09:02 UTC  agent_demo (Support Agent)"`; `body` may be long and is wrapped.

**Order the entries yourself:** comments and history are shown exactly in the order you pass them, and the PRD wants **oldest first** (BR-29).

**Returns: `DetailResult`**

| `kind` | When | `key` |
|---|---|---|
| `Back` | Esc (console: `Enter`, or input ended) | `0` |
| `Key` | A hotkey was pressed | the hotkey char |

**Keys:** FTXUI: `Up`/`Down` or `j`/`k` scroll, `PageUp`/`PageDown` (5), `Home`/`End`, hotkeys, `Esc` back. Console: the whole record is printed, then type a hotkey letter + `Enter`, or just `Enter` to go back.
Same hotkey rules as `table`.

```cpp
DetailSpec d;
d.title = formatTicketId(k.id) + " - " + k.title;
d.fields = {{"Status", k.status, Emphasis::Info}, {"Priority", k.priority}, {"Assignee", k.assignee}};
d.sections = {Section{"Comments", commentEntries, "No comments yet."},
              Section{"History",  historyEntries,  "No history."}};
d.hotkeys = canComment ? std::vector<Hotkey>{{'c', "Comment"}} : std::vector<Hotkey>{};   // show only allowed actions
DetailResult r = ui.detail(d);
if (r.kind == DetailResult::Kind::Key && r.key == 'c') addComment(ui, k);
```

---

## confirm

```cpp
bool Toolkit::confirm(const ConfirmSpec& spec);
```

**Pass: `ConfirmSpec`**

| Field | Type | Default | Meaning |
|---|---|---|---|
| `title` | `std::string` | | e.g. `"Change status"` |
| `message` | `std::string` | | What will happen, e.g. `"Move HL-000004 from Open to In Progress? This is written to the ticket history and cannot be undone."` |
| `yesLabel` | `std::string` | `"Yes"` | Text of the yes button, e.g. `"Move to In Progress"` |
| `noLabel` | `std::string` | `"No"` | Text of the no button |
| `defaultYes` | `bool` | `false` | Which button is highlighted at start. Keep `false` for anything irreversible |

**Returns:** `true` only if the user explicitly said yes. `false` for no, Esc, or end of input.

**Keys:** FTXUI: `y` = yes at once, `n` or `Esc` = no, `Left`/`Right`/`Tab` switch the highlighted button, `Enter` confirms the highlighted one. Console: type `y`, `Y` or `yes`; anything else is no.

```cpp
ConfirmSpec c;
c.title = "Change status";
c.message = "Move " + formatTicketId(id) + " from Open to In Progress?";
c.yesLabel = "Move to In Progress";
if (ui.confirm(c)) { /* call the service, THEN flash */ }
```

---

## flash

```cpp
void Toolkit::flash(Tone tone, std::string text);
enum class Tone { Success, Error, Warning, Info };
```

Queues one banner for the **next** screen shown (any primitive). It is displayed once and then cleared. A new `flash` replaces one that has not been shown yet.

| `Tone` | Text tag shown | Use for |
|---|---|---|
| `Success` | `[OK]` | A change was committed |
| `Error` | `[ERROR]` | An operation failed |
| `Warning` | `[WARN]` | Something needs attention |
| `Info` | `[INFO]` | A neutral note, e.g. "Read-only: you can view but not comment" |

The tag is always printed, so meaning never depends on colour (NFR-09). **Call `flash(Success, ...)` only after the service has reported success** (NFR-03).
Form errors do not use `flash`: return the error text from the `runForm` callback instead.

---

## pick

```cpp
std::optional<int> Toolkit::pick(const std::string& title,
                                 const std::vector<std::string>& options,
                                 const std::string& subtitle = {});
```

A menu built from plain strings. Returns the chosen index into `options`, or `nullopt` for Esc. Use it for agent pickers, priority and status filters, and "set priority".

```cpp
std::vector<std::string> names = {"agent_demo (2 open)", "agent_b (0 open)"};
if (auto i = ui.pick("Assign HL-000003", names, "Only active Support Agents")) assignTo(agents[*i]);
```

---

## setSession

```cpp
void Toolkit::setSession(std::string label);
```

Sets the text shown top right on every screen, e.g. `"admin_demo · Administrator"`. An empty string shows `Not signed in`.
Call it after a successful login and again with `""` on logout.

---

## Emphasis

Used in `Cell`, `Stat` and `KeyValue`. Colour is only a second channel: **always put the word in the text** (NFR-09).

```cpp
enum class Emphasis { Normal, Muted, Info, Good, Warn, Bad };
```

| Value | Use |
|---|---|
| Ticket status: Open / In Progress / Resolved / Closed | `Info` / `Warn` / `Good` / `Muted` |
| Priority: Critical / High / Medium / Low | `Bad` (write the text as `! Critical`) / `Warn` / `Normal` / `Muted` |
| Account: Active / Deactivated | `Good` / `Muted` |

---

## Helper functions

**Ticket IDs** (`#include "hellha/domain/TicketId.hpp"`, namespace `hellha::domain`). The only place the `HL` prefix exists (BR-24, BR-28). Never build or split `HL-...` by hand.

| Function | Does |
|---|---|
| `std::string formatTicketId(long long id)` | `9` -> `"HL-000009"` |
| `bool parseTicketId(const std::string& text, long long& out)` | `"hl-000012"` -> `true`, `out = 12`. Case-insensitive, ignores surrounding spaces. Returns `false` for a wrong prefix, missing dash, anything but exactly six digits, or id 0 (and leaves `out` unchanged) |

**Text** (in `hellha::ui`):

| Function | Does |
|---|---|
| `std::size_t utf8Length(const std::string&)` | Number of characters (not bytes) |
| `std::string utf8Truncate(const std::string&, std::size_t maxChars)` | Cuts to at most `maxChars` characters without splitting a UTF-8 character |

---

## Console vs FTXUI differences

Screen code is identical on both. Only the way the user interacts differs.

| | FTXUI (default) | Plain console fallback |
|---|---|---|
| Choose a menu item | Arrows, `j`/`k`, or digit `1`-`9` | Type the number |
| Form | Tab through boxes | One prompt per field. `Enter` keeps the value, `-` clears, `:q` cancels |
| Table: open a row | Move + `Enter` | Type the row number |
| Table: hotkey | Press the key on the highlighted row | Type the key; add a row number (`a 3`) to choose the row, otherwise `spec.selected` is used |
| Password | Masked | **Echoed** (no terminal handling) |
| Multiline field | Real multi-line box (does not wrap; long lines scroll sideways) | A single line |
| Colour | Yes (always with text labels) | Plain text with `[OK]`/`[ERROR]` tags |
| Terminal size | Minimum 80x24, designed for 100x30 (smaller shows "Terminal too small") | Any |

Build the fallback with `-DHELLHA_USE_FTXUI=OFF` (see the README).

---

## Errors and exceptions

| What | When | What to do |
|---|---|---|
| `std::logic_error` from `table()` / `detail()` | A hotkey is `j`, `k`, a digit, a non-printable character, or used twice | Fix the hotkey list. It is a programming error and fails on the first run |
| Exceptions thrown inside your `runForm` callback | Your callback throws | Not caught by the toolkit. Services should **return** errors, not throw them; convert a failure to the `std::string` the callback returns |

Nothing else in the toolkit throws. End of input (console) behaves like Esc.

---

## Complete mini example

One list -> detail -> action loop using every primitive that matters. `ticketService`, `session` and the `Ticket` type are placeholders for the real service layer.

```cpp
#include "hellha/domain/TicketId.hpp"
#include "hellha/ui/Toolkit.hpp"
using namespace hellha::ui;
using hellha::domain::formatTicketId;

void myTicketsScreen(Toolkit& ui /*, TicketService& svc, const Session& me */) {
  int last = 0;
  for (;;) {
    auto tickets = /* svc.listMine(me), newest first */ std::vector<Ticket>{};

    TableSpec t;
    t.title = "My tickets";
    t.subtitle = std::to_string(tickets.size()) + " tickets, newest first";
    t.columns = {{"ID", 10}, {"Title", 0}, {"Status", 12}};
    for (const auto& k : tickets)
      t.rows.push_back({formatTicketId(k.id), k.title, Cell(k.status, Emphasis::Info)});
    t.hotkeys = {{'n', "New ticket"}};
    t.emptyMessage = "You have no tickets yet. Press n to create one.";
    t.selected = last;

    TableResult r = ui.table(t);
    if (r.kind == TableResult::Kind::Back) return;                    // Esc
    if (r.kind == TableResult::Kind::Key && r.key == 'n') {           // hotkey
      FormSpec f;
      f.title = "Create ticket";
      f.fields = {Field::text("title", "Title", 100, true)};
      if (ui.runForm(f, [&](const FormValues& v) -> std::optional<std::string> {
            /* auto res = svc.create(me, v.at("title")); if (!res) return res.error(); */
            return std::nullopt;
          }))
        ui.flash(Tone::Success, "Ticket created.");                   // after the commit
      continue;
    }
    if (r.kind == TableResult::Kind::Open) {                          // Enter on a row
      last = r.row;
      DetailSpec d;
      d.title = formatTicketId(tickets[r.row].id) + " - " + tickets[r.row].title;
      d.fields = {{"Status", tickets[r.row].status, Emphasis::Info}};
      d.hotkeys = {{'c', "Comment"}};
      ui.detail(d);
    }
  }
}
```

See `examples/ui_demo.cpp` for a runnable version with fake data.
