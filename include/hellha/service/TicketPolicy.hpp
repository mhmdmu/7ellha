#pragma once
// The PRD permission matrix (PRD §3, §4) as pure functions. This is the ONLY place that decides
// "may this actor do that to this ticket". Services call these; screens may call them to decide
// which hotkeys to show, but the service still re-checks.
//
// What these do NOT check (the service does, because it needs the database): that an assignee is an
// active Support Agent (BR-04), field validation, deactivation guards.
//
// PRD wording to confirm with the team: BR-08 says employees view/comment "only while not
// Closed". We read that as: an employee can still VIEW their Closed tickets (Closed is "read-only",
// not hidden) and can only COMMENT while not Closed.
#include "hellha/core/Session.hpp"
#include "hellha/domain/Ticket.hpp"

namespace hellha::service::policy {

using domain::Priority;
using domain::Role;
using domain::Ticket;
using domain::TicketStatus;

inline bool isAssignedTo(const Ticket& t, const Actor& a) {
  return t.assigneeId.has_value() && *t.assigneeId == a.userId;
}

inline bool isAdmin(const Actor& a) { return a.role == Role::Administrator; }

// Only employees submit tickets (FR-05). Employees pick Low/Medium/High, never Critical (BR-03).
inline bool canCreateTicket(const Actor& a) { return a.role == Role::Employee; }
inline bool isEmployeeSelectablePriority(Priority p) { return p != Priority::Critical; }

// BR-08, BR-09, BR-11. Unassigned tickets are visible to every agent (read-only queue).
inline bool canView(const Actor& a, const Ticket& t) {
  switch (a.role) {
    case Role::Employee:
      return t.creatorId == a.userId;
    case Role::SupportAgent:
      return !t.assigneeId.has_value() || isAssignedTo(t, a);
    case Role::Administrator:
      return true;
  }
  return false;
}

// BR-08, BR-10, BR-11. Closed is read-only for everyone.
inline bool canComment(const Actor& a, const Ticket& t) {
  if (t.status == TicketStatus::Closed) return false;
  switch (a.role) {
    case Role::Employee:
      return t.creatorId == a.userId;
    case Role::SupportAgent:
      return isAssignedTo(t, a);
    case Role::Administrator:
      return true;
  }
  return false;
}

// BR-05: admins assign / reassign Open or In Progress tickets only.
inline bool canAssign(const Actor& a, const Ticket& t) {
  return isAdmin(a) && (t.status == TicketStatus::Open || t.status == TicketStatus::InProgress);
}

// BR-30: admins set priority until the ticket is Closed.
inline bool canSetPriority(const Actor& a, const Ticket& t) {
  return isAdmin(a) && t.status != TicketStatus::Closed;
}

// BR-06 / BR-07: the only legal transitions and who may perform them.
//   Open -> InProgress, InProgress -> Resolved : the currently assigned agent
//   Resolved -> Closed                          : an administrator
inline bool canChangeStatus(const Actor& a, const Ticket& t, TicketStatus next) {
  if (a.role == Role::SupportAgent && isAssignedTo(t, a)) {
    return (t.status == TicketStatus::Open && next == TicketStatus::InProgress) ||
           (t.status == TicketStatus::InProgress && next == TicketStatus::Resolved);
  }
  if (isAdmin(a)) return t.status == TicketStatus::Resolved && next == TicketStatus::Closed;
  return false;
}

inline bool canManageUsers(const Actor& a) { return isAdmin(a); }    // FR-04
inline bool canViewDashboard(const Actor& a) { return isAdmin(a); }  // FR-19

}  // namespace hellha::service::policy
