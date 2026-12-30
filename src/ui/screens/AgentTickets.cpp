#include "hellha/ui/AgentTickets.hpp"

#include <algorithm>
#include <string>

#include "hellha/domain/TicketId.hpp"

namespace hellha::ui {

namespace {

// "2027-01-02T09:30:00Z" -> "2027-01-02 09:30 UTC" (BR-27)
std::string utc(const std::string& t) {
  if (t.size() < 16) return t;
  return t.substr(0, 10) + " " + t.substr(11, 5) + " UTC";
}

// No hotkeys: viewing only. Comment and status actions arrive with their own tickets.
void showDetail(Toolkit& ui, const domain::Ticket& t, bool unassigned) {
  DetailSpec d;
  d.title = domain::formatTicketId(t.id) + " - " + t.title;
  d.subtitle = unassigned ? "Unassigned, read-only" : "";
  d.fields = {{"Status", domain::displayName(t.status)},
              {"Priority", domain::displayName(t.priority)},
              {"Category", t.category},
              {"Created by", t.creatorName},
              {"Assignee", t.assigneeName.value_or("Unassigned")},
              {"Created", utc(t.createdAt)},
              {"Updated", utc(t.updatedAt)}};
  d.sections = {{"Description", {{"", t.description}}, "", false}};
  ui.detail(d);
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

    // get() re-checks visibility, so a ticket given to another agent meanwhile is "not found".
    const auto ticket = tickets.get(session, list.value()[static_cast<std::size_t>(selected)].id);
    if (!ticket) {
      ui.flash(Tone::Error, ticket.error().message);
      continue;
    }
    showDetail(ui, ticket.value(), !ticket.value().assigneeId.has_value());
  }
}

}  // namespace hellha::ui
