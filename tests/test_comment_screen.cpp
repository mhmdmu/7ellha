// HLH-54 / US-10: adding a comment from the ticket detail, for every role (SCR-10, SCR-15).
// Runs on the seeded demo database.
#include <algorithm>
#include <memory>
#include <string>

#include "FakeToolkit.hpp"
#include "TestFramework.hpp"
#include "hellha/app/AppContext.hpp"
#include "hellha/app/SeedData.hpp"
#include "hellha/ui/TicketScreens.hpp"

using namespace hellha;
using domain::TicketStatus;
using testfw::FakeToolkit;
using ui::DetailResult;

namespace {

struct Fixture {
  std::unique_ptr<app::AppContext> app = app::makeAppContext(":memory:");
  Session admin, owner, otherEmployee, agent, otherAgent;
  FakeToolkit ui;
  long long ticketId = 0;  // Reham's new ticket, assigned to Ali

  Fixture() {
    login(admin, "mohammad@hellha.local");
    login(owner, "reham@hellha.local");
    login(otherEmployee, "habiba@hellha.local");
    login(agent, "ali@hellha.local");
    login(otherAgent, "ehab@hellha.local");
    ticketId = app->ticketService.create(owner, {"VPN drops", "d", "Network"}).value().id;
    HELLHA_ASSERT(app->ticketService.assign(admin, ticketId, agent.require().value().userId));
  }

  void login(Session& s, const std::string& email) {
    static_cast<void>(app->login(s, email, app::kDemoPassword));
  }

  // Opens the detail as `who` and reports whether the Comment key is offered.
  bool offersComment(const Session& who) {
    FakeToolkit quiet;
    ui::showTicketDetail(quiet, *app, who, ticketId);
    if (quiet.detailsShown.empty()) return false;  // cannot even open it
    const auto& keys = quiet.detailsShown[0].hotkeys;
    return std::any_of(keys.begin(), keys.end(), [](const ui::Hotkey& h) { return h.key == 'c'; });
  }
};

const ui::Section* comments(const ui::DetailSpec& d) {
  for (const auto& s : d.sections)
    if (s.title == "Comments") return &s;
  return nullptr;
}

}  // namespace

// US-10, FR-14, FR-15: the owner adds a comment and sees it, with its author, on the detail.
HELLHA_TEST(comment_screen_adds_a_comment_and_shows_it) {
  Fixture f;
  f.ui.detailAnswers.push_back({DetailResult::Kind::Key, 'c'});
  f.ui.formAnswers.push_back(ui::FormValues{{"body", "  It drops every 10 minutes.  "}});
  ui::showTicketDetail(f.ui, *f.app, f.owner, f.ticketId);

  HELLHA_ASSERT(f.ui.formsShown.size() == 1 && f.ui.formsShown[0].title == "Add comment");
  HELLHA_ASSERT(f.ui.detailsShown.size() == 2);
  // Screens shown: detail, form, detail (with "Comment added.").
  HELLHA_ASSERT(f.ui.bannersSeen[2] && f.ui.bannersSeen[2]->tone == ui::Tone::Success);
  const auto* after = comments(f.ui.detailsShown[1]);
  HELLHA_ASSERT(after && after->entries.size() == 1);
  HELLHA_ASSERT(after->entries[0].body == "It drops every 10 minutes.");
  HELLHA_ASSERT(after->entries[0].header.find("Reham") != std::string::npos);
}

// BR-12: an empty comment keeps the form open with the service error; Esc then adds nothing.
HELLHA_TEST(comment_screen_rejects_an_empty_comment) {
  Fixture f;
  f.ui.detailAnswers.push_back({DetailResult::Kind::Key, 'c'});
  f.ui.formAnswers.push_back(ui::FormValues{{"body", "   "}});
  ui::showTicketDetail(f.ui, *f.app, f.agent, f.ticketId);

  HELLHA_ASSERT(f.ui.formsShown.size() == 2 && !f.ui.formsShown[1].error.empty());
  HELLHA_ASSERT(f.app->commentService.list(f.admin, f.ticketId).value().empty());
}

// BR-08, BR-10, BR-11: owner, assigned agent and admin may comment; nobody else sees the key.
HELLHA_TEST(comment_key_follows_who_may_comment) {
  Fixture f;
  HELLHA_ASSERT(f.offersComment(f.owner));
  HELLHA_ASSERT(f.offersComment(f.agent));
  HELLHA_ASSERT(f.offersComment(f.admin));
  HELLHA_ASSERT(!f.offersComment(f.otherAgent));  // the ticket is not his, so he cannot open it
}

// Closed tickets are read-only for everyone.
HELLHA_TEST(comment_key_hidden_on_closed_tickets) {
  Fixture f;
  f.app->tickets->updateStatus(f.ticketId, TicketStatus::Closed, "2027-01-02T10:00:00Z");
  HELLHA_ASSERT(!f.offersComment(f.owner));
  HELLHA_ASSERT(!f.offersComment(f.agent));
  HELLHA_ASSERT(!f.offersComment(f.admin));
}
