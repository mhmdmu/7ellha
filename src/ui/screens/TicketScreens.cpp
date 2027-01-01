#include "hellha/ui/TicketScreens.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include "hellha/domain/TicketId.hpp"
#include "hellha/service/TicketPolicy.hpp"
#include "hellha/ui/Comments.hpp"
#include "hellha/ui/History.hpp"
#include "hellha/ui/Time.hpp"

namespace hellha::ui {

namespace {

using domain::Priority;
using domain::Role;
using domain::TicketStatus;
using service::TicketListView;

constexpr const char* kAll = "All";

std::string listTitle(Role role, TicketListView view) {
  if (view == TicketListView::UnassignedQueue) return "Unassigned queue";
  switch (role) {
    case Role::Employee:
      return "My tickets";
    case Role::SupportAgent:
      return "My assigned tickets";
    case Role::Administrator:
      return "All tickets";
  }
  return "Tickets";
}

std::string emptyMessage(Role role, TicketListView view) {
  if (view == TicketListView::UnassignedQueue) return "The unassigned queue is empty.";
  switch (role) {
    case Role::Employee:
      return "You have not submitted any tickets.";
    case Role::SupportAgent:
      return "No tickets assigned to you.";
    case Role::Administrator:
      return "There are no tickets.";
  }
  return "Nothing to show.";
}

std::string filterLine(const service::TicketFilter& f) {
  return std::string("Status: ") + (f.status ? domain::displayName(*f.status) : kAll) +
         "   Priority: " + (f.priority ? domain::displayName(*f.priority) : kAll);
}

// 'f': pick a status and a priority ("All" = no filter). Esc keeps the current filter.
void editFilter(Toolkit& ui, service::TicketFilter& filter) {
  std::vector<std::string> statuses = {kAll};
  for (const auto s : domain::kAllStatuses) statuses.push_back(domain::displayName(s));
  std::vector<std::string> priorities = {kAll};
  for (const auto p : domain::kAllPriorities) priorities.push_back(domain::displayName(p));

  FormSpec form;
  form.title = "Filter tickets";
  form.submitLabel = "Apply";
  form.fields = {Field::choice("status", "Status", statuses,
                               filter.status ? domain::displayName(*filter.status) : kAll),
                 Field::choice("priority", "Priority", priorities,
                               filter.priority ? domain::displayName(*filter.priority) : kAll)};

  ui.runForm(form, [&](const FormValues& v) -> std::optional<std::string> {
    filter = {};
    for (const auto s : domain::kAllStatuses)
      if (v.at("status") == domain::displayName(s)) filter.status = s;
    for (const auto p : domain::kAllPriorities)
      if (v.at("priority") == domain::displayName(p)) filter.priority = p;
    return std::nullopt;
  });
}

DetailSpec detailFor(const domain::Ticket& t, Role role) {
  DetailSpec d;
  d.title = domain::formatTicketId(t.id) + " - " + t.title;
  if (!t.assigneeId)
    d.subtitle = role == Role::SupportAgent ? "Unassigned, read-only" : "Unassigned";
  d.fields = {{"Status", domain::displayName(t.status)},
              {"Priority", domain::displayName(t.priority)},
              {"Category", t.category},
              {"Created by", t.creatorName},
              {"Assignee", t.assigneeName.value_or("Unassigned")},
              {"Created", displayTime(t.createdAt)},
              {"Updated", displayTime(t.updatedAt)}};
  d.sections = {{"Description", {{"", t.description}}, "", false}};
  return d;
}

// SCR-11: pick an active Support Agent (BR-04). The status does not change (BR-05). Esc cancels.
void assignTicket(Toolkit& ui, app::AppContext& app, const Session& session,
                  const domain::Ticket& t) {
  const auto agents = app.userService.listAgentWorkload(session);
  if (!agents) {
    ui.flash(Tone::Error, agents.error().message);
    return;
  }
  if (agents.value().empty()) {
    ui.flash(Tone::Info, "There are no active support agents.");
    return;
  }

  // The current assignee is shown but cannot be picked again; the cursor starts on the first
  // agent that can.
  MenuSpec menu;
  menu.title = "Assign " + domain::formatTicketId(t.id);
  menu.subtitle = t.title;
  menu.selected = -1;
  for (const auto& w : agents.value()) {
    const bool current = t.assigneeId && *t.assigneeId == w.agent.id;
    std::string hint = std::to_string(w.activeTickets) + " open tickets";
    if (current) hint += " (current)";
    if (!current && menu.selected < 0) menu.selected = static_cast<int>(menu.items.size());
    menu.items.push_back({w.agent.name + " <" + w.agent.email + ">", hint, !current});
  }
  if (menu.selected < 0) {
    ui.flash(Tone::Info, "There is no other active support agent.");
    return;
  }

  const auto choice = ui.menu(menu);
  if (!choice) return;
  const auto& agent = agents.value()[static_cast<std::size_t>(*choice)].agent;
  const auto assigned = app.ticketService.assign(session, t.id, agent.id);
  if (assigned) {
    ui.flash(Tone::Success, "Assigned to " + agent.name + ".");
  } else {
    ui.flash(Tone::Error, assigned.error().message);
  }
}

// BR-06, BR-07: asks first, because a status change cannot be undone.
void changeStatus(Toolkit& ui, app::AppContext& app, const Session& session, long long ticketId,
                  TicketStatus next, const std::string& label) {
  ConfirmSpec confirm;
  confirm.title = label;
  confirm.message = "This cannot be undone. Continue?";
  if (!ui.confirm(confirm)) return;

  const auto changed = app.ticketService.changeStatus(session, ticketId, next);
  if (changed) {
    ui.flash(Tone::Success, std::string("Status changed to ") + domain::displayName(next) + ".");
  } else {
    ui.flash(Tone::Error, changed.error().message);
  }
}

}  // namespace

void showTicketDetail(Toolkit& ui, app::AppContext& app, const Session& session,
                      long long ticketId) {
  for (;;) {
    const auto actor = session.require();
    const auto ticket = app.ticketService.get(session, ticketId);
    if (!actor || !ticket) {
      ui.flash(Tone::Error, !actor ? actor.error().message : ticket.error().message);
      return;
    }
    const Actor& a = actor.value();
    const domain::Ticket& t = ticket.value();

    DetailSpec d = detailFor(t, a.role);
    if (const auto comments = app.commentService.list(session, ticketId)) {
      d.sections.push_back(commentSection(comments.value()));
    }
    if (const auto history = app.historyService.list(session, ticketId)) {
      d.sections.push_back(historySection(history.value()));
    }

    // Only the actions the service would allow (SCR-10); the service still re-checks.
    std::optional<TicketStatus> next;
    for (const auto status : domain::kAllStatuses) {
      if (service::policy::canChangeStatus(a, t, status)) next = status;
    }
    const std::string statusLabel = next ? std::string("Mark ") + domain::displayName(*next) : "";
    if (service::policy::canAssign(a, t)) {
      d.hotkeys.push_back({'a', t.assigneeId ? "Reassign" : "Assign"});
    }
    if (service::policy::canComment(a, t)) d.hotkeys.push_back({'c', "Comment"});
    if (next) d.hotkeys.push_back({'s', statusLabel});

    const auto result = ui.detail(d);
    if (result.kind != DetailResult::Kind::Key) return;
    if (result.key == 'a' && service::policy::canAssign(a, t)) {
      assignTicket(ui, app, session, t);
    } else if (result.key == 'c' && service::policy::canComment(a, t)) {
      addCommentScreen(ui, app.commentService, session, ticketId);  // US-10
    } else if (result.key == 's' && next) {
      changeStatus(ui, app, session, ticketId, *next, statusLabel);
    } else {
      return;
    }
  }
}

void showTicketList(Toolkit& ui, app::AppContext& app, const Session& session,
                    TicketListView view) {
  const auto actor = session.require();
  if (!actor) {
    ui.flash(Tone::Error, actor.error().message);
    return;
  }
  const Role role = actor.value().role;
  service::TicketFilter filter;
  int selected = 0;

  for (;;) {
    // Reload every time: assignments and statuses may have changed.
    const auto list = app.ticketService.list(session, view, filter);
    if (!list) {
      ui.flash(Tone::Error, list.error().message);
      return;
    }
    const bool filtered = filter.status || filter.priority;

    TableSpec table;
    table.title = listTitle(role, view);
    table.subtitle = std::to_string(list.value().size()) + " tickets, newest first";
    if (view == TicketListView::UnassignedQueue && role == Role::SupportAgent) {
      table.subtitle += " (read-only)";
    }
    table.filterLine = filterLine(filter);
    table.columns = {{"ID", 10}, {"Title", 0}, {"Status", 12}, {"Priority", 10}};
    for (const auto& t : list.value()) {
      table.rows.push_back({domain::formatTicketId(t.id), t.title, domain::displayName(t.status),
                            domain::displayName(t.priority)});
    }
    table.hotkeys = {{'f', "Filter"}};
    table.emptyMessage = filtered ? "No tickets match this filter." : emptyMessage(role, view);
    table.selected = std::max(0, std::min(selected, static_cast<int>(table.rows.size()) - 1));

    const auto result = ui.table(table);
    if (result.kind == TableResult::Kind::Key && result.key == 'f') {
      editFilter(ui, filter);
      selected = 0;
      continue;
    }
    if (result.kind != TableResult::Kind::Open) return;
    selected = result.row;
    showTicketDetail(ui, app, session, list.value()[static_cast<std::size_t>(selected)].id);
  }
}

void findTicketById(Toolkit& ui, app::AppContext& app, const Session& session) {
  FormSpec form;
  form.title = "Find ticket by ID";
  form.subtitle = "Only tickets you can access are found";
  form.submitLabel = "Find";
  form.fields = {Field::text("id", "Ticket ID", 0, true, "HL-000012")};

  long long found = 0;
  const bool ok = ui.runForm(form, [&](const FormValues& v) -> std::optional<std::string> {
    const auto ticket = app.ticketService.findByDisplayId(session, v.at("id"));
    if (!ticket) return ticket.error().message;
    found = ticket.value().id;
    return std::nullopt;
  });
  if (ok) showTicketDetail(ui, app, session, found);
}

}  // namespace hellha::ui
