#include "ConsoleToolkit.hpp"

#include <algorithm>
#include <iostream>
#include <sstream>

namespace hellha::ui {
namespace {

std::string fit(const std::string& s, std::size_t width) {
  std::string t = utf8Truncate(s, width);
  const std::size_t len = utf8Length(t);
  if (len < width) t.append(width - len, ' ');
  return t;
}

const char* tag(Tone t) {
  switch (t) {
    case Tone::Success:
      return "[OK]";
    case Tone::Error:
      return "[ERROR]";
    case Tone::Warning:
      return "[WARN]";
    case Tone::Info:
      return "[INFO]";
  }
  return "";
}

// Used for menu choices, commands and hotkeys ONLY. Form values are never trimmed here:
// trimming is a service rule (e.g. BR-33 for email), and a password may legitimately end in a
// space.
std::string trim(const std::string& s) {
  const auto b = s.find_first_not_of(" \t");
  if (b == std::string::npos) return {};
  const auto e = s.find_last_not_of(" \t");
  return s.substr(b, e - b + 1);
}

bool parseInt(const std::string& s, int& out) {
  if (s.empty() || s.size() > 6) return false;
  for (char c : s)
    if (c < '0' || c > '9') return false;
  out = std::stoi(s);
  return true;
}

}  // namespace

bool ConsoleToolkit::readLine(std::string& line) {
  out_.flush();
  if (!std::getline(in_, line)) return false;
  if (!line.empty() && line.back() == '\r') line.pop_back();  // Windows line ending only
  return true;
}

void ConsoleToolkit::header(const std::string& title, const std::string& subtitle) {
  out_ << "\n==== 7ELLHA | " << (session().empty() ? "Not signed in" : session())
       << " | all times UTC ====\n";
  if (auto b = takeBanner()) out_ << tag(b->tone) << " " << b->text << "\n";
  out_ << title;
  if (!subtitle.empty()) out_ << "  (" << subtitle << ")";
  out_ << "\n" << std::string(60, '-') << "\n";
}

std::optional<int> ConsoleToolkit::menu(const MenuSpec& spec) {
  header(spec.title, spec.subtitle);
  if (!spec.stats.empty()) {
    for (const auto& s : spec.stats) out_ << s.label << ": " << s.value << "   ";
    out_ << "\n\n";
  }
  const int n = static_cast<int>(spec.items.size());
  for (int i = 0; i < n; ++i)
    out_ << " " << (i + 1) << ") " << spec.items[i].label
         << (spec.items[i].enabled ? "" : " (unavailable)")
         << (spec.items[i].hint.empty() ? "" : "  - " + spec.items[i].hint) << "\n";
  for (;;) {
    out_ << "Choose 1-" << n << " (0 = back): ";
    std::string line;
    if (!readLine(line)) return std::nullopt;
    int v = 0;
    if (!parseInt(trim(line), v)) {
      out_ << "Please type a number.\n";
      continue;
    }
    if (v == 0) return std::nullopt;
    if (v >= 1 && v <= n && spec.items[v - 1].enabled) return v - 1;
    out_ << "Not a valid choice.\n";
  }
}

std::optional<FormValues> ConsoleToolkit::form(const FormSpec& spec) {
  header(spec.title, spec.subtitle);
  if (!spec.error.empty()) out_ << "[ERROR] " << spec.error << "\n";
  out_ << "Enter keeps the shown value. Type '-' to clear a field. Type ':q' to cancel.\n";
  FormValues out;
  for (const auto& f : spec.fields) {
    for (;;) {
      out_ << f.label << (f.required ? " *" : "");
      if (f.maxLen) out_ << " (max " << f.maxLen << ")";
      if (f.kind == FieldKind::Choice) {
        out_ << "\n";
        for (std::size_t i = 0; i < f.choices.size(); ++i)
          out_ << "   " << (i + 1) << ") " << f.choices[i] << "\n";
        out_ << "Pick a number";
      }
      if (f.kind != FieldKind::Password && !f.value.empty()) out_ << " [" << f.value << "]";
      out_ << ": ";
      std::string line;
      if (!readLine(line)) return std::nullopt;
      const std::string cmd = trim(line);  // for commands and choices only
      if (cmd == ":q") return std::nullopt;
      std::string v = f.value;
      if (cmd == "-")
        v.clear();
      else if (!line.empty())
        v = line;  // raw text, spaces preserved
      if (f.kind == FieldKind::Choice && !cmd.empty() && cmd != "-") {
        int idx = 0;
        if (parseInt(cmd, idx) && idx >= 1 && idx <= static_cast<int>(f.choices.size())) {
          v = f.choices[idx - 1];
        } else if (std::find(f.choices.begin(), f.choices.end(), cmd) != f.choices.end()) {
          v = cmd;
        } else {
          out_ << "Not a valid choice.\n";
          continue;
        }
      }
      if (f.maxLen && utf8Length(v) > f.maxLen) {
        v = utf8Truncate(v, f.maxLen);
        out_ << "(truncated to " << f.maxLen << " characters)\n";
      }
      out[f.id] = v;
      break;
    }
  }
  return out;
}

TableResult ConsoleToolkit::table(const TableSpec& spec) {
  validateHotkeys(spec.hotkeys);
  header(spec.title, spec.subtitle);
  if (!spec.filterLine.empty()) out_ << spec.filterLine << "\n";
  const int n = static_cast<int>(spec.rows.size());
  if (n == 0) {
    out_ << spec.emptyMessage << "\n";
  } else {
    out_ << "  #  ";
    for (const auto& c : spec.columns) out_ << fit(c.title, c.width > 0 ? c.width : 40) << " ";
    out_ << "\n";
    for (int i = 0; i < n; ++i) {
      std::ostringstream num;
      num << (i + 1);
      out_ << fit(num.str(), 3) << "  ";
      for (std::size_t c = 0; c < spec.columns.size(); ++c)
        out_ << fit(c < spec.rows[i].size() ? spec.rows[i][c].text : "",
                    spec.columns[c].width > 0 ? spec.columns[c].width : 40)
             << " ";
      out_ << "\n";
    }
  }
  // Same contract as the FTXUI backend: a Key result carries the row "under the cursor".
  // The console has no cursor, so the row is the one typed after the key ("a 3"), else
  // spec.selected.
  const int defaultRow = n > 0 ? std::clamp(spec.selected, 0, n - 1) : -1;
  for (;;) {
    const char* sep = "";
    if (spec.openable) {
      out_ << "Row number to open";
      sep = ", ";
    }
    for (const auto& h : spec.hotkeys) {
      out_ << sep << "'" << h.key << "' " << h.label;
      sep = ", ";
    }
    if (!spec.hotkeys.empty() && n > 0)
      out_ << " (add a row number to act on it, e.g. '" << spec.hotkeys[0].key << " 3')";
    out_ << sep << "0 = back: ";
    std::string line;
    TableResult r;
    if (!readLine(line)) return r;
    const std::string cmd = trim(line);
    int v = 0;
    if (parseInt(cmd, v)) {
      if (v == 0) return r;
      if (spec.openable && v >= 1 && v <= n) {
        r.kind = TableResult::Kind::Open;
        r.row = v - 1;
        return r;
      }
    } else if (!cmd.empty()) {
      for (const auto& h : spec.hotkeys) {
        if (cmd[0] != h.key) continue;
        const std::string rest = trim(cmd.substr(1));
        int rv = 0;
        if (rest.empty()) {
          r.kind = TableResult::Kind::Key;
          r.key = h.key;
          r.row = defaultRow;
          return r;
        }
        if (parseInt(rest, rv) && rv >= 1 && rv <= n) {
          r.kind = TableResult::Kind::Key;
          r.key = h.key;
          r.row = rv - 1;
          return r;
        }
      }
    }
    out_ << "Not a valid choice.\n";
  }
}

DetailResult ConsoleToolkit::detail(const DetailSpec& spec) {
  validateHotkeys(spec.hotkeys);
  header(spec.title, spec.subtitle);
  for (const auto& kv : spec.fields) out_ << fit(kv.key, 14) << kv.value << "\n";
  for (const auto& s : spec.sections) {
    out_ << "\n--- " << s.title;
    if (s.showCount) out_ << " (" << s.entries.size() << ")";
    out_ << " ---\n";
    if (s.entries.empty()) out_ << s.emptyMessage << "\n";
    for (const auto& e : s.entries) {
      if (!e.header.empty()) out_ << e.header << "\n";
      if (!e.body.empty()) out_ << "  " << e.body << "\n";
    }
  }
  DetailResult r;
  out_ << "\n";
  for (const auto& h : spec.hotkeys) out_ << "'" << h.key << "' " << h.label << "   ";
  out_ << "Enter = back: ";
  std::string line;
  if (!readLine(line)) return r;
  const std::string cmd = trim(line);
  if (cmd.size() == 1)
    for (const auto& h : spec.hotkeys)
      if (cmd[0] == h.key) {
        r.kind = DetailResult::Kind::Key;
        r.key = h.key;
      }
  return r;
}

bool ConsoleToolkit::confirm(const ConfirmSpec& spec) {
  header(spec.title, "");
  out_ << spec.message << "\n" << spec.yesLabel << "? (y/N): ";
  std::string line;
  if (!readLine(line)) return false;
  const std::string cmd = trim(line);
  return cmd == "y" || cmd == "Y" || cmd == "yes";
}

}  // namespace hellha::ui
