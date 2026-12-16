// ui_demo - the reference for how screen code should look. Copy its shape.
//
// Rules of thumb:
//   1. Include only <hellha/ui/Toolkit.hpp> (capital T: Linux is case-sensitive). Never include
//   FTXUI headers.
//   2. One function per screen. It loops until the user goes back.
//   3. Call the SERVICE first; call ui->flash(...) only after it reports success.
//   4. Validation lives in services. The form just shows the error text you return.
//
// Demo login: employee_a@7ellha.test / Demo1234!   (fake data, no services)
#include <string>
#include <vector>

#include "hellha/domain/TicketId.hpp"
#include "hellha/ui/Toolkit.hpp"

using namespace hellha::ui;

namespace {

struct FakeTicket {
  int id;
  std::string title, status, priority, category;
};

std::vector<FakeTicket> g_tickets = {
    {8, "VPN drops every 30 minutes", "Resolved", "High", "Network"},
    {6, "Laptop battery drains in 1 hour", "Open", "Medium", "Hardware"},
    {3, "Printer offline in room 204", "Open", "Medium", "Hardware"},
};

// Ticket IDs are always formatted by the shared helper (BR-24); never build "HL-..." by hand.
std::string hl(int id) { return hellha::domain::formatTicketId(id); }

Emphasis statusEmphasis(const std::string& s) {
  if (s == "Open") return Emphasis::Info;
  if (s == "In Progress") return Emphasis::Warn;
  if (s == "Resolved") return Emphasis::Good;
  return Emphasis::Muted;
}

void createTicketScreen(Toolkit& ui) {
  FormSpec form;
  form.title = "Create ticket";
  form.subtitle = "Employee";
  form.submitLabel = "Submit ticket";
  form.fields = {
      Field::text("title", "Title", 100, true, "Short summary of the problem"),
      Field::text("category", "Category", 50, true, "e.g. Hardware, Network, Software"),
      Field::choice("priority", "Priority", {"Low", "Medium", "High"}, "Medium"),
      Field::multiline("description", "Description", 2000, true, "What happened? Since when?"),
  };
  const bool created = ui.runForm(form, [&](const FormValues& v) -> std::optional<std::string> {
    // Real code: auto result = ticketService.create(actor, v.at("title"), ...);
    //            if (!result) return result.error().message;
    if (v.at("title").empty()) return "Title is required.";
    const int id = g_tickets.front().id + 1;
    g_tickets.insert(g_tickets.begin(),
                     {id, v.at("title"), "Open", v.at("priority"), v.at("category")});
    return std::nullopt;
  });
  if (created) ui.flash(Tone::Success, "Ticket " + hl(g_tickets.front().id) + " created.");
}

void myTicketsScreen(Toolkit& ui) {
  int selected = 0;
  for (;;) {
    TableSpec t;
    t.title = "My tickets";
    t.subtitle = std::to_string(g_tickets.size()) + " tickets, newest first";
    t.columns = {{"ID", 10}, {"Title", 0}, {"Status", 12}, {"Priority", 10}};
    for (const auto& k : g_tickets)
      t.rows.push_back({hl(k.id), k.title, Cell(k.status, statusEmphasis(k.status)), k.priority});
    t.hotkeys = {{'n', "New ticket"}};
    t.emptyMessage = "You have not created any tickets yet. Press n to create one.";
    t.selected = selected;

    const TableResult r = ui.table(t);
    if (r.kind == TableResult::Kind::Back) return;
    if (r.kind == TableResult::Kind::Key) {
      createTicketScreen(ui);
      continue;
    }
    selected = r.row;

    const auto& k = g_tickets[r.row];
    DetailSpec d;
    d.title = hl(k.id) + " - " + k.title;
    d.fields = {{"Status", k.status, statusEmphasis(k.status)},
                {"Priority", k.priority},
                {"Category", k.category}};
    d.sections = {{"Comments", {}, "No comments yet.", true}};
    d.hotkeys = {{'c', "Comment"}};
    ui.detail(d);
  }
}

}  // namespace

int main() {
  auto ui = makeToolkit();

  FormSpec login;
  login.title = "Log in";
  login.submitLabel = "Log in";
  login.width = 60;
  login.fields = {Field::text("email", "Email", 0, true), Field::password("password", "Password")};
  const bool ok = ui->runForm(login, [](const FormValues& v) -> std::optional<std::string> {
    if (v.at("email") == "employee_a@7ellha.test" && v.at("password") == "Demo1234!")
      return std::nullopt;
    return "Invalid email or password.";  // generic on purpose (FR-02)
  });
  if (!ok) return 0;

  ui->setSession("employee_a · Employee");
  ui->flash(Tone::Success, "Logged in.");
  for (;;) {
    MenuSpec m;
    m.title = "Employee home";
    m.items = {{"Create ticket", "Report a new IT issue", true},
               {"My tickets", "View and track your requests", true},
               {"Log out", "", true}};
    const auto c = ui->menu(m);
    if (!c || *c == 2) break;
    if (*c == 0) createTicketScreen(*ui);
    if (*c == 1) myTicketsScreen(*ui);
  }
  ui->setSession("");
  return 0;
}
