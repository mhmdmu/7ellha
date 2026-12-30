#include "hellha/ui/AgentTickets.hpp"

#include <algorithm>
#include <optional>
#include <string>

#include "hellha/domain/TicketId.hpp"
#include "hellha/service/TicketPolicy.hpp"

namespace hellha::ui {

namespace {

// "2027-01-02T09:30:00Z" -> "2027-01-02 09:30 UTC" (BR-27)
std::string utc(const std::string& t) {
  if (t.size() < 16) return t;
  return t.substr(0, 10) + " " + t.substr(11, 5) + " UTC";
}

DetailSpec detailFor(const domain::Ticket& t) {
  DetailSpec d;
  d.title = domain::formatTicketId(t.id) + " - " + t.title;
  d.subtitle = t.assigneeId ? "" : "Unassigned, read-only";
  d.fields = {{"Status", domain::displayName(t.status)},
              {"Priority", domain::displayName(t.priority)},
              {"Category", t.category},
              {"Created by", t.creatorName},
              {"Assignee", t.assigneeName.value_or("Unassigned")},
              {"Created", utc(t.createdAt)},
              {"Updated", utc(t.updatedAt)}};
  d.sections = {{"Description", {{"", t.description}}, "", false}};
  return d;
}

// Offers 's' only when the policy allows a next status; the service re-checks.
void showDetail(Toolkit& ui, service::TicketService& tickets, const Session& session,
                long long id) {
  for (;;) {
    const auto actor = session.require();
    const auto ticket = tickets.get(session, id);
    if (!actor || !ticket) {
      ui.flash(Tone::Error, !actor ? actor.error().message : ticket.error().message);
      return;
    }

    DetailSpec d = detailFor(ticket.value());
    std::optional<domain::TicketStatus> next;
    for (const auto status : domain::kAllStatuses) {
      if (service::policy::canChangeStatus(actor.value(), ticket.value(), status)) next = status;
    }
    std::string label;
    if (next) {
      label = std::string("Mark ") + domain::displayName(*next);
      d.hotkeys = {{'s', label}};
    }

    const auto result = ui.detail(d);
    if (result.kind != DetailResult::Kind::Key || result.key != 's' || !next) return;

    ConfirmSpec confirm;
    confirm.title = label;
    confirm.message = "This cannot be undone. Continue?";
    if (!ui.confirm(confirm)) continue;

    const auto changed = tickets.changeStatus(session, id, *next);
    if (changed) {
      ui.flash(Tone::Success, std::string("Status changed to ") + domain::displayName(*next) + ".");
    } else {
      ui.flash(Tone::Error, changed.error().message);
    }
  }
}

}  // namespace

void showAgentTickets(Toolkit& ui, service::TicketService& tickets, const Session& session,
                      service::TicketListView view) {
  const bool queue = view == service::TicketListView::UnassignedQueue;
  int selected = 0;
  for (;;) {
    const auto list = tickets.list(session, view, {});  // reload: assignment may have changed
    if (!list) {
      ui.flash(Tone::Error, list.error().message);
      return;
    }

    TableSpec table;
    table.title = queue ? "Unassigned queue" : "My assigned tickets";
    table.subtitle = std::to_string(list.value().size()) + " tickets, newest first";
    if (queue) table.subtitle += " (read-only)";
    table.columns = {{"ID", 10}, {"Title", 0}, {"Status", 12}, {"Priority", 10}};
    for (const auto& t : list.value()) {
      table.rows.push_back({domain::formatTicketId(t.id), t.title, domain::displayName(t.status),
                            domain::displayName(t.priority)});
    }
    table.emptyMessage = queue ? "The unassigned queue is empty." : "No tickets assigned to you.";
    table.selected = std::max(0, std::min(selected, static_cast<int>(table.rows.size()) - 1));

    const auto result = ui.table(table);
    if (result.kind != TableResult::Kind::Open) return;
    selected = result.row;

    showDetail(ui, tickets, session, list.value()[static_cast<std::size_t>(selected)].id);
  }
}

}  // namespace hellha::ui
