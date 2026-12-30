#include "hellha/ui/History.hpp"

#include <string>

#include "hellha/domain/Enums.hpp"
#include "hellha/ui/Time.hpp"

namespace hellha::ui {

namespace {

using domain::HistoryEvent;

const char* eventLabel(HistoryEvent event) {
  switch (event) {
    case HistoryEvent::Created:
      return "Created";
    case HistoryEvent::Assigned:
      return "Assigned";
    case HistoryEvent::Reassigned:
      return "Reassigned";
    case HistoryEvent::PriorityChanged:
      return "Priority changed";
    case HistoryEvent::StatusChanged:
      return "Status changed";
  }
  return "";
}

// Statuses are stored as "InProgress" but shown as "In Progress"; other values are shown as stored.
std::string displayValue(HistoryEvent event, const std::string& value) {
  if (event == HistoryEvent::StatusChanged) {
    if (const auto status = domain::parseStatus(value)) return domain::displayName(*status);
  }
  return value;
}

std::string describe(const domain::TicketHistory& e) {
  std::string text = eventLabel(e.event);
  if (e.oldValue && e.newValue) {
    text += ": " + displayValue(e.event, *e.oldValue) + " -> " + displayValue(e.event, *e.newValue);
  } else if (e.newValue) {
    text += ": " + displayValue(e.event, *e.newValue);
  }
  return text;
}

}  // namespace

Section historySection(const std::vector<domain::TicketHistory>& entries) {
  Section section{"History", {}, "No history."};
  for (const auto& e : entries) {
    section.entries.push_back({displayTime(e.createdAt) + "  " + e.actorName, describe(e)});
  }
  return section;
}

}  // namespace hellha::ui
