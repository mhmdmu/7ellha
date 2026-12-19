#pragma once
// Scripted UI for tests: screens run against this instead of a terminal.
// Queue the answers the "user" gives, run the screen, then inspect what it showed.
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "hellha/ui/Toolkit.hpp"

namespace testfw {

class FakeToolkit : public hellha::ui::Toolkit {
 public:
  // Answers, consumed in order. An empty queue answers "Esc / back / no".
  std::deque<std::optional<int>> menuAnswers;
  std::deque<std::optional<hellha::ui::FormValues>> formAnswers;
  std::deque<hellha::ui::TableResult> tableAnswers;
  std::deque<hellha::ui::DetailResult> detailAnswers;
  std::deque<bool> confirmAnswers;

  // What the screens showed.
  std::vector<hellha::ui::MenuSpec> menusShown;
  std::vector<hellha::ui::FormSpec> formsShown;
  std::vector<hellha::ui::TableSpec> tablesShown;
  std::vector<hellha::ui::DetailSpec> detailsShown;
  std::vector<hellha::ui::ConfirmSpec> confirmsShown;
  std::vector<std::optional<Banner>>
      bannersSeen;                        // one entry per screen shown (nullopt = no banner)
  std::vector<std::string> sessionsSeen;  // setSession label per screen shown ("" = signed out)

  std::optional<int> menu(const hellha::ui::MenuSpec& s) override {
    menusShown.push_back(s);
    bannersSeen.push_back(takeBanner());
    sessionsSeen.push_back(session());
    return pop(menuAnswers, std::optional<int>{});
  }
  std::optional<hellha::ui::FormValues> form(const hellha::ui::FormSpec& s) override {
    formsShown.push_back(s);
    bannersSeen.push_back(takeBanner());
    sessionsSeen.push_back(session());
    return pop(formAnswers, std::optional<hellha::ui::FormValues>{});
  }
  hellha::ui::TableResult table(const hellha::ui::TableSpec& s) override {
    validateHotkeys(s.hotkeys);
    tablesShown.push_back(s);
    bannersSeen.push_back(takeBanner());
    sessionsSeen.push_back(session());
    return pop(tableAnswers, hellha::ui::TableResult{});
  }
  hellha::ui::DetailResult detail(const hellha::ui::DetailSpec& s) override {
    validateHotkeys(s.hotkeys);
    detailsShown.push_back(s);
    bannersSeen.push_back(takeBanner());
    sessionsSeen.push_back(session());
    return pop(detailAnswers, hellha::ui::DetailResult{});
  }
  bool confirm(const hellha::ui::ConfirmSpec& s) override {
    confirmsShown.push_back(s);
    bannersSeen.push_back(takeBanner());
    sessionsSeen.push_back(session());
    return pop(confirmAnswers, false);
  }

 private:
  template <class T, class D>
  static T pop(std::deque<T>& q, D fallback) {
    if (q.empty()) return fallback;
    T v = std::move(q.front());
    q.pop_front();
    return v;
  }
};

}  // namespace testfw
