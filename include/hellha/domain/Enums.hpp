#pragma once
// Role, Priority, TicketStatus, HistoryEvent.
// toString()  = the exact text stored in SQLite (matches the CHECK constraints in schema.sql).
// displayName() = what the UI shows ("In Progress", "Support Agent").
// parseX()    = reverse of toString(); nullopt for anything else.
#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace hellha::domain {

enum class Role { Employee, SupportAgent, Administrator };
enum class Priority { Low, Medium, High, Critical };
enum class TicketStatus { Open, InProgress, Resolved, Closed };
enum class HistoryEvent { Created, Assigned, Reassigned, PriorityChanged, StatusChanged };

inline constexpr std::array<Role, 3> kAllRoles = {Role::Employee, Role::SupportAgent,
                                                  Role::Administrator};
inline constexpr std::array<Priority, 4> kAllPriorities = {Priority::Low, Priority::Medium,
                                                           Priority::High, Priority::Critical};
inline constexpr std::array<TicketStatus, 4> kAllStatuses = {
    TicketStatus::Open, TicketStatus::InProgress, TicketStatus::Resolved, TicketStatus::Closed};
inline constexpr std::array<HistoryEvent, 5> kAllHistoryEvents = {
    HistoryEvent::Created, HistoryEvent::Assigned, HistoryEvent::Reassigned,
    HistoryEvent::PriorityChanged, HistoryEvent::StatusChanged};

inline const char* toString(Role r) {
  switch (r) {
    case Role::Employee:
      return "Employee";
    case Role::SupportAgent:
      return "SupportAgent";
    case Role::Administrator:
      return "Administrator";
  }
  return "";
}
inline const char* toString(Priority p) {
  switch (p) {
    case Priority::Low:
      return "Low";
    case Priority::Medium:
      return "Medium";
    case Priority::High:
      return "High";
    case Priority::Critical:
      return "Critical";
  }
  return "";
}
inline const char* toString(TicketStatus s) {
  switch (s) {
    case TicketStatus::Open:
      return "Open";
    case TicketStatus::InProgress:
      return "InProgress";
    case TicketStatus::Resolved:
      return "Resolved";
    case TicketStatus::Closed:
      return "Closed";
  }
  return "";
}
inline const char* toString(HistoryEvent e) {
  switch (e) {
    case HistoryEvent::Created:
      return "Created";
    case HistoryEvent::Assigned:
      return "Assigned";
    case HistoryEvent::Reassigned:
      return "Reassigned";
    case HistoryEvent::PriorityChanged:
      return "PriorityChanged";
    case HistoryEvent::StatusChanged:
      return "StatusChanged";
  }
  return "";
}

inline const char* displayName(Role r) {
  return r == Role::SupportAgent ? "Support Agent" : toString(r);
}
inline const char* displayName(TicketStatus s) {
  return s == TicketStatus::InProgress ? "In Progress" : toString(s);
}
inline const char* displayName(Priority p) { return toString(p); }

inline std::optional<Role> parseRole(std::string_view s) {
  for (Role r : kAllRoles)
    if (s == toString(r)) return r;
  return std::nullopt;
}
inline std::optional<Priority> parsePriority(std::string_view s) {
  for (Priority p : kAllPriorities)
    if (s == toString(p)) return p;
  return std::nullopt;
}
inline std::optional<TicketStatus> parseStatus(std::string_view s) {
  for (TicketStatus t : kAllStatuses)
    if (s == toString(t)) return t;
  return std::nullopt;
}
inline std::optional<HistoryEvent> parseHistoryEvent(std::string_view s) {
  for (HistoryEvent e : kAllHistoryEvents)
    if (s == toString(e)) return e;
  return std::nullopt;
}

}  // namespace hellha::domain
