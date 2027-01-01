#include "FtxuiToolkit.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "ftxui/component/component.hpp"
#include "ftxui/component/component_options.hpp"
#include "ftxui/component/event.hpp"
#include "ftxui/component/screen_interactive.hpp"
#include "ftxui/dom/elements.hpp"
#include "ftxui/screen/screen.hpp"
#include "ftxui/screen/terminal.hpp"

namespace hellha::ui {
namespace {

using namespace ftxui;

// Design size is 100x30; the minimum is 80x24 (the default terminal size). Below it we show a "too
// small" screen instead of a broken layout.
constexpr int kMinCols = 80;
constexpr int kMinRows = 24;

// Mid-tone colours: readable on both dark and light terminals.
const Color kHeaderBg = Color::RGB(30, 64, 175);
const Color kSelectBg = Color::RGB(37, 99, 235);
const Color kAccent = Color::RGB(59, 130, 246);
const Color kGood = Color::RGB(22, 163, 74);
const Color kWarn = Color::RGB(217, 119, 6);
const Color kBad = Color::RGB(220, 38, 38);
const Color kInfo = Color::RGB(59, 130, 246);
const Color kBorderIdle = Color::RGB(107, 114, 128);

struct Hint {
  std::string key;
  std::string label;
};

Element styled(Element e, Emphasis em) {
  switch (em) {
    case Emphasis::Muted:
      return e | dim;
    case Emphasis::Info:
      return e | color(kInfo);
    case Emphasis::Good:
      return e | color(kGood) | bold;
    case Emphasis::Warn:
      return e | color(kWarn) | bold;
    case Emphasis::Bad:
      return e | color(kBad) | bold;
    case Emphasis::Normal:
      break;
  }
  return e;
}

Element bannerBar(const Toolkit::Banner& b) {
  std::string tag;
  Color bg = kInfo;
  switch (b.tone) {
    case Tone::Success:
      tag = "[OK]";
      bg = kGood;
      break;
    case Tone::Error:
      tag = "[ERROR]";
      bg = kBad;
      break;
    case Tone::Warning:
      tag = "[WARN]";
      bg = kWarn;
      break;
    case Tone::Info:
      tag = "[INFO]";
      bg = kInfo;
      break;
  }
  return hbox({text(" " + tag + " ") | bold, text(b.text), filler()}) | bgcolor(bg) |
         color(Color::White);
}

Element hintBar(const std::vector<Hint>& hints) {
  Elements e;
  for (const auto& h : hints) {
    e.push_back(text(" " + h.key + " ") | bold | inverted);
    e.push_back(text(" " + h.label + "  "));
  }
  return hbox(std::move(e));
}

Element frame(const std::string& session, const std::optional<Toolkit::Banner>& banner,
              const std::string& title, const std::string& subtitle, Element body,
              const std::vector<Hint>& hints, int cols) {
  Elements v;
  v.push_back(hbox({text(" 7ELLHA ") | bold, text(" IT Support"), filler(),
                    text(session.empty() ? "Not signed in" : session), text(" ")}) |
              bgcolor(kHeaderBg) | color(Color::White));
  if (banner) v.push_back(bannerBar(*banner));
  Elements t{text(" " + title) | bold};
  if (!subtitle.empty()) t.push_back(text("   " + subtitle) | dim);
  v.push_back(hbox(std::move(t)));
  v.push_back(separator());
  v.push_back(std::move(body) | flex);
  v.push_back(separator());
  // At 80 columns a long hint list would push "All times UTC" into the hints. Drop the label when
  // it does not fit; displayed timestamps carry their own "UTC" suffix (BR-27).
  const std::string utcLabel = "All times UTC ";
  int hintsWidth = 0;
  for (const auto& h : hints) hintsWidth += static_cast<int>(utf8Length(h.key + h.label)) + 5;
  const bool utcFits = hintsWidth + static_cast<int>(utcLabel.size()) <= cols - 2;
  Elements foot{hintBar(hints), filler()};
  if (utcFits) foot.push_back(text(utcLabel) | dim);
  v.push_back(hbox(std::move(foot)));
  return vbox(std::move(v)) | border;
}

Element tooSmallView(Dimensions d) {
  return vbox({filler(), text("Terminal too small") | bold | hcenter,
               text("Need at least " + std::to_string(kMinCols) + "x" + std::to_string(kMinRows) +
                    ", have " + std::to_string(d.dimx) + "x" + std::to_string(d.dimy)) |
                   hcenter,
               text("Resize the window, or zoom out.") | dim | hcenter, filler()}) |
         border;
}

bool tooSmall(Dimensions d) { return d.dimx < kMinCols || d.dimy < kMinRows; }

// Centre a block horizontally with a fixed width.
Element centered(Element e, int width) {
  return hbox({filler(), std::move(e) | size(WIDTH, EQUAL, width), filler()});
}

}  // namespace

// ------------------------------------------------------------------------ Impl

struct FtxuiToolkit::Impl {
  ScreenInteractive screen = ScreenInteractive::Fullscreen();
  bool headless = false;
  int cols = 100;
  int rows = 30;
  std::string last;

  Dimensions size() const { return headless ? Dimensions{cols, rows} : Terminal::Size(); }

  void run(const Component& c) {
    if (headless) {
      auto s = Screen::Create(Dimension::Fixed(cols), Dimension::Fixed(rows));
      Render(s, c->Render());
      last = s.ToString();
    } else {
      screen.Loop(c);
    }
  }
};

FtxuiToolkit::FtxuiToolkit() : impl_(std::make_unique<Impl>()) {}
FtxuiToolkit::~FtxuiToolkit() = default;

void FtxuiToolkit::enableHeadless(int cols, int rows) {
  impl_->headless = true;
  impl_->cols = cols;
  impl_->rows = rows;
}
const std::string& FtxuiToolkit::lastFrame() const { return impl_->last; }

// ------------------------------------------------------------------------ menu

std::optional<int> FtxuiToolkit::menu(const MenuSpec& spec) {
  auto& I = *impl_;
  const int n = static_cast<int>(spec.items.size());
  int sel = std::clamp(spec.selected, 0, std::max(0, n - 1));
  std::optional<int> result;
  const auto banner = takeBanner();
  const std::string sess = session();

  auto move = [&](int d) {
    for (int k = 0; k < n; ++k) {
      sel = (sel + d + n) % n;
      if (spec.items[sel].enabled) break;
    }
  };

  auto render = [&]() -> Element {
    if (tooSmall(I.size())) return tooSmallView(I.size());
    Elements rows;
    for (int i = 0; i < n; ++i) {
      const auto& it = spec.items[i];
      const bool on = (i == sel);
      Element row =
          hbox({text(on ? " ► " : "   "), text((i < 9 ? std::to_string(i + 1) : " ") + "  "),
                text(it.label), filler(), text(it.hint), text(" ")});
      if (!it.enabled) row = row | dim;
      if (on) row = row | bgcolor(kSelectBg) | color(Color::White) | bold;
      rows.push_back(row);
    }
    Elements body;
    if (!spec.stats.empty()) {
      Elements cards;
      const int cardW = (I.size().dimx - 4) / static_cast<int>(spec.stats.size());
      for (const auto& s : spec.stats) {
        cards.push_back(
            vbox({text(" " + s.label) | dim, styled(text(" " + s.value), s.emphasis) | bold,
                  text(" " + s.note) | dim}) |
            border | size(WIDTH, EQUAL, cardW));
      }
      body.push_back(hbox(std::move(cards)));
      body.push_back(text(""));
    }
    body.push_back(centered(window(text(" Menu "), vbox(std::move(rows))), 64));
    body.push_back(filler());
    return frame(sess, banner, spec.title, spec.subtitle, vbox(std::move(body)),
                 {{"↑↓", "Move"}, {"1-9", "Jump"}, {"Enter", "Select"}, {"Esc", "Back"}},
                 I.size().dimx);
  };

  auto root = CatchEvent(Renderer(render), [&](const Event& e) {
    if (e == Event::ArrowDown || e == Event::Character('j')) {
      move(+1);
      return true;
    }
    if (e == Event::ArrowUp || e == Event::Character('k')) {
      move(-1);
      return true;
    }
    if (e == Event::Return && n > 0 && spec.items[sel].enabled) {
      result = sel;
      I.screen.Exit();
      return true;
    }
    if (e == Event::Escape) {
      result.reset();
      I.screen.Exit();
      return true;
    }
    if (e.is_character() && e.character().size() == 1 && e.character()[0] >= '1' &&
        e.character()[0] <= '9') {
      const int idx = e.character()[0] - '1';
      if (idx < n && spec.items[idx].enabled) {
        result = idx;
        I.screen.Exit();
      }
      return true;
    }
    return false;
  });
  I.run(root);
  return result;
}

// ------------------------------------------------------------------------ form

std::optional<FormValues> FtxuiToolkit::form(const FormSpec& spec) {
  auto& I = *impl_;
  const int n = static_cast<int>(spec.fields.size());
  std::vector<std::string> values(n);
  std::vector<int> choiceSel(n, 0);
  std::vector<std::vector<std::string>> choiceLists(n);
  std::vector<Component> comps(n);
  bool submitted = false;

  Components kids;
  for (int i = 0; i < n; ++i) {
    const Field& f = spec.fields[i];
    values[i] = f.value;
    if (f.kind == FieldKind::Choice) {
      choiceLists[i] = f.choices;
      for (int k = 0; k < static_cast<int>(f.choices.size()); ++k)
        if (f.choices[k] == f.value) choiceSel[i] = k;
      Component radio = Renderer([&, i](bool focused) -> Element {
        Elements e;
        for (std::size_t k = 0; k < choiceLists[i].size(); ++k) {
          const bool on = static_cast<int>(k) == choiceSel[i];
          Element t = text(std::string(on ? "(•) " : "( ) ") + choiceLists[i][k] + "  ");
          if (on) {
            t = t | bold;
            if (focused) t = t | color(kAccent);
          }
          e.push_back(t);
        }
        if (focused) e.push_back(text("  ←→ change") | dim);
        return hbox(std::move(e));
      });
      comps[i] = CatchEvent(radio, [&choiceSel, &choiceLists, i](const Event& e) {
        const int cnt = static_cast<int>(choiceLists[i].size());
        if (e == Event::ArrowLeft) {
          choiceSel[i] = std::max(0, choiceSel[i] - 1);
          return true;
        }
        if (e == Event::ArrowRight) {
          choiceSel[i] = std::min(cnt - 1, choiceSel[i] + 1);
          return true;
        }
        return false;
      });
    } else {
      InputOption o;
      o.multiline = (f.kind == FieldKind::Multiline);
      o.password = (f.kind == FieldKind::Password);
      o.transform = [](InputState s) {
        if (s.is_placeholder) s.element |= dim;
        if (s.focused) s.element |= bold;
        return s.element;
      };
      if (f.kind != FieldKind::Multiline) {
        o.on_enter = [&I] { I.screen.PostEvent(Event::ArrowDown); };  // Enter = next field
      }
      if (f.maxLen > 0) {
        o.on_change = [&values, i, max = f.maxLen] { values[i] = utf8Truncate(values[i], max); };
      }
      comps[i] = Input(&values[i], f.placeholder, o);
    }
    kids.push_back(comps[i]);
  }
  auto submitBtn = Button(
      spec.submitLabel,
      [&] {
        submitted = true;
        I.screen.Exit();
      },
      ButtonOption::Ascii());  // behaviour only; drawn by us below
  kids.push_back(submitBtn);

  std::optional<Toolkit::Banner> banner = takeBanner();
  if (!spec.error.empty()) banner = Toolkit::Banner{Tone::Error, spec.error};
  const std::string sess = session();

  auto container = Container::Vertical(kids);
  auto root = Renderer(container, [&]() -> Element {
    if (tooSmall(I.size())) return tooSmallView(I.size());
    Elements rows;
    for (int i = 0; i < n; ++i) {
      const Field& f = spec.fields[i];
      const bool focused = comps[i]->Focused();
      const bool bordered = (f.kind != FieldKind::Choice);
      Element labelRow = hbox({text(focused ? "► " : "  ") | color(kAccent),
                               text(f.label + (f.required ? " *" : "")) | bold});
      Element label = (bordered ? vbox({text(""), labelRow}) : labelRow) | size(WIDTH, EQUAL, 24);
      Element control;
      if (!bordered) {
        control = hbox({comps[i]->Render(), filler()});
      } else {
        control = comps[i]->Render() | borderStyled(ROUNDED, focused ? kAccent : kBorderIdle);
        if (f.kind == FieldKind::Multiline) control = control | size(HEIGHT, EQUAL, 6);
      }
      Element counter = text("");
      if (f.maxLen > 0) {
        const std::size_t len = utf8Length(values[i]);
        Element c = text(" " + std::to_string(len) + "/" + std::to_string(f.maxLen));
        counter = (len >= f.maxLen) ? (c | color(kWarn) | bold) : (c | dim);
      }
      counter = (bordered ? vbox({text(""), counter}) : counter) | size(WIDTH, EQUAL, 11);
      // Choice fields have no counter, so they get the full width (long option lists).
      rows.push_back(bordered ? hbox({label, control | flex, counter})
                              : hbox({label, control | flex}));
    }
    rows.push_back(text(""));
    Element submitEl = text("[ " + spec.submitLabel + " ]") | bold;
    submitEl =
        submitBtn->Focused() ? (submitEl | bgcolor(kSelectBg) | color(Color::White)) : submitEl;
    rows.push_back(hbox({filler(), submitEl, text("    "), text(" Esc ") | bold | inverted,
                         text(" Cancel"), text("  ")}));
    Element body = vbox({centered(vbox(std::move(rows)), spec.width), filler()});
    return frame(sess, banner, spec.title, spec.subtitle, body,
                 {{"Tab", "Next field"}, {"Enter", "Next / Submit"}, {"Esc", "Cancel"}},
                 I.size().dimx);
  });
  root = CatchEvent(root, [&](const Event& e) {
    if (e == Event::Escape) {
      submitted = false;
      I.screen.Exit();
      return true;
    }
    return false;
  });
  I.run(root);

  if (!submitted) return std::nullopt;
  FormValues out;
  for (int i = 0; i < n; ++i) {
    const Field& f = spec.fields[i];
    if (f.kind == FieldKind::Choice)
      out[f.id] = choiceLists[i].empty() ? std::string() : choiceLists[i][choiceSel[i]];
    else
      out[f.id] = values[i];
  }
  return out;
}

// ----------------------------------------------------------------------- table

TableResult FtxuiToolkit::table(const TableSpec& spec) {
  validateHotkeys(spec.hotkeys);
  auto& I = *impl_;
  const int n = static_cast<int>(spec.rows.size());
  int sel = std::clamp(spec.selected, 0, std::max(0, n - 1));
  TableResult result;
  const auto banner = takeBanner();
  const std::string sess = session();

  auto cellEl = [](const Cell& c, const Column& col, bool selected) {
    Element e = text(c.text);
    if (!selected) e = styled(e, c.emphasis);
    return col.width > 0 ? (e | size(WIDTH, EQUAL, col.width)) : (e | flex);
  };

  auto render = [&]() -> Element {
    if (tooSmall(I.size())) return tooSmallView(I.size());
    Elements head{text("   ")};
    for (const auto& c : spec.columns) {
      Element t = text(c.title) | bold;
      head.push_back(c.width > 0 ? (t | size(WIDTH, EQUAL, c.width)) : (t | flex));
      head.push_back(text(" "));
    }
    Elements body;
    if (!spec.filterLine.empty()) body.push_back(text(" " + spec.filterLine) | dim);
    if (n == 0) {
      body.push_back(vbox({filler(), text(spec.emptyMessage) | hcenter, filler()}) | flex);
    } else {
      head.push_back(
          text(" "));  // the scroll indicator below reserves one column; keep header aligned
      body.push_back(hbox(std::move(head)) | underlined);
      Elements rows;
      for (int i = 0; i < n; ++i) {
        const bool on = (i == sel);
        Elements cells{text(on ? " ► " : "   ")};
        for (std::size_t c = 0; c < spec.columns.size(); ++c) {
          const Cell empty;
          const Cell& cell = c < spec.rows[i].size() ? spec.rows[i][c] : empty;
          cells.push_back(cellEl(cell, spec.columns[c], on));
          cells.push_back(text(" "));
        }
        Element row = hbox(std::move(cells));
        if (on) row = row | bgcolor(kSelectBg) | color(Color::White) | bold | focus;
        rows.push_back(row);
      }
      body.push_back(vbox(std::move(rows)) | vscroll_indicator | yframe | flex);
    }
    std::vector<Hint> hints{{"↑↓", "Move"}};
    if (spec.openable) hints.push_back({"Enter", "Open"});
    for (const auto& h : spec.hotkeys) hints.push_back({std::string(1, h.key), h.label});
    hints.push_back({"Esc", "Back"});
    return frame(sess, banner, spec.title, spec.subtitle, vbox(std::move(body)), hints,
                 I.size().dimx);
  };

  auto finish = [&](TableResult::Kind k, char key = 0) {
    result.kind = k;
    result.row = n > 0 ? sel : -1;
    result.key = key;
    I.screen.Exit();
  };

  auto root = CatchEvent(Renderer(render), [&](const Event& e) {
    if (e == Event::ArrowDown || e == Event::Character('j')) {
      sel = std::min(sel + 1, n - 1);
      return true;
    }
    if (e == Event::ArrowUp || e == Event::Character('k')) {
      sel = std::max(sel - 1, 0);
      return true;
    }
    if (e == Event::PageDown) {
      sel = std::min(sel + 10, n - 1);
      return true;
    }
    if (e == Event::PageUp) {
      sel = std::max(sel - 10, 0);
      return true;
    }
    if (e == Event::Home) {
      sel = 0;
      return true;
    }
    if (e == Event::End) {
      sel = std::max(0, n - 1);
      return true;
    }
    if (e == Event::Return && n > 0 && spec.openable) {
      finish(TableResult::Kind::Open);
      return true;
    }
    if (e == Event::Escape) {
      finish(TableResult::Kind::Back);
      return true;
    }
    if (e.is_character() && e.character().size() == 1) {
      for (const auto& h : spec.hotkeys)
        if (e.character()[0] == h.key) {
          finish(TableResult::Kind::Key, h.key);
          return true;
        }
    }
    return false;
  });
  sel = std::max(sel, 0);
  I.run(root);
  return result;
}

// ---------------------------------------------------------------------- detail

DetailResult FtxuiToolkit::detail(const DetailSpec& spec) {
  validateHotkeys(spec.hotkeys);
  auto& I = *impl_;
  int total = 0;
  for (const auto& s : spec.sections) total += static_cast<int>(s.entries.size());
  int sel = 0;
  DetailResult result;
  const auto banner = takeBanner();
  const std::string sess = session();

  auto render = [&]() -> Element {
    if (tooSmall(I.size())) return tooSmallView(I.size());
    Elements left, right;
    const std::size_t half = (spec.fields.size() + 1) / 2;
    for (std::size_t i = 0; i < spec.fields.size(); ++i) {
      const auto& kv = spec.fields[i];
      Element r =
          hbox({text(kv.key) | dim | size(WIDTH, EQUAL, 14), styled(text(kv.value), kv.emphasis)});
      (i < half ? left : right).push_back(r);
    }
    Element fields = window(text(" Details "),
                            hbox({vbox(std::move(left)) | flex, vbox(std::move(right)) | flex}));

    Elements secs;
    int idx = 0;
    for (const auto& s : spec.sections) {
      Elements ents;
      if (s.entries.empty()) ents.push_back(text(" " + s.emptyMessage) | dim);
      for (const auto& en : s.entries) {
        const bool on = (idx++ == sel);
        Elements col;
        if (!en.header.empty()) {
          Element h = text(en.header);
          col.push_back(on ? (h | bold) : (h | dim));
        }
        if (!en.body.empty()) col.push_back(paragraph(en.body));
        Element row =
            hbox({text(on ? " ► " : "   ") | color(kAccent), vbox(std::move(col)) | flex});
        ents.push_back(on ? (row | focus) : row);
      }
      std::string title = " " + s.title;
      if (s.showCount) title += " (" + std::to_string(s.entries.size()) + ")";
      secs.push_back(window(text(title + " "), vbox(std::move(ents))));
    }
    Element body =
        vbox({hbox({fields | flex, text(" ")}),  // +1 col: match the scroll-indicator column below
              vbox(std::move(secs)) | vscroll_indicator | yframe | flex});
    std::vector<Hint> hints;
    if (total > 0) hints.push_back({"↑↓", "Scroll"});
    for (const auto& h : spec.hotkeys) hints.push_back({std::string(1, h.key), h.label});
    hints.push_back({"Esc", "Back"});
    return frame(sess, banner, spec.title, spec.subtitle, body, hints, I.size().dimx);
  };

  auto root = CatchEvent(Renderer(render), [&](const Event& e) {
    if (e == Event::ArrowDown || e == Event::Character('j')) {
      sel = std::min(sel + 1, std::max(0, total - 1));
      return true;
    }
    if (e == Event::ArrowUp || e == Event::Character('k')) {
      sel = std::max(sel - 1, 0);
      return true;
    }
    if (e == Event::PageDown) {
      sel = std::min(sel + 5, std::max(0, total - 1));
      return true;
    }
    if (e == Event::PageUp) {
      sel = std::max(sel - 5, 0);
      return true;
    }
    if (e == Event::Home) {
      sel = 0;
      return true;
    }
    if (e == Event::End) {
      sel = std::max(0, total - 1);
      return true;
    }
    if (e == Event::Escape) {
      result.kind = DetailResult::Kind::Back;
      I.screen.Exit();
      return true;
    }
    if (e.is_character() && e.character().size() == 1) {
      for (const auto& h : spec.hotkeys)
        if (e.character()[0] == h.key) {
          result.kind = DetailResult::Kind::Key;
          result.key = h.key;
          I.screen.Exit();
          return true;
        }
    }
    return false;
  });
  I.run(root);
  return result;
}

// --------------------------------------------------------------------- confirm

bool FtxuiToolkit::confirm(const ConfirmSpec& spec) {
  auto& I = *impl_;
  bool yes = spec.defaultYes;
  bool answer = false;
  const auto banner = takeBanner();
  const std::string sess = session();

  auto render = [&]() -> Element {
    if (tooSmall(I.size())) return tooSmallView(I.size());
    auto btn = [](const std::string& label, bool on) {
      Element e = text("  " + label + "  ");
      return on ? (e | bgcolor(kSelectBg) | color(Color::White) | bold) : (e | border);
    };
    Element dialog = window(text(" " + spec.title + " "),
                            vbox({text(""), paragraph(spec.message), text(""),
                                  hbox({filler(), btn(spec.yesLabel + " (y)", yes), text("   "),
                                        btn(spec.noLabel + " (n)", !yes), filler()})}));
    Element body = vbox({filler(), centered(dialog, 64), filler()});
    return frame(sess, banner, "Please confirm", "", body,
                 {{"←→", "Choose"}, {"Enter", "Accept"}, {"y/n", "Yes / No"}, {"Esc", "No"}},
                 I.size().dimx);
  };

  auto root = CatchEvent(Renderer(render), [&](const Event& e) {
    if (e == Event::ArrowLeft || e == Event::ArrowRight || e == Event::Tab) {
      yes = !yes;
      return true;
    }
    if (e == Event::Character('y') || e == Event::Character('Y')) {
      answer = true;
      I.screen.Exit();
      return true;
    }
    if (e == Event::Character('n') || e == Event::Character('N') || e == Event::Escape) {
      answer = false;
      I.screen.Exit();
      return true;
    }
    if (e == Event::Return) {
      answer = yes;
      I.screen.Exit();
      return true;
    }
    return false;
  });
  I.run(root);
  return answer;
}

}  // namespace hellha::ui
