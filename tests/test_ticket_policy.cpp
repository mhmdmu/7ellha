// The PRD permission matrix (PRD sections 3 and 4) checked cell by cell.
#include "TestFramework.hpp"
#include "hellha/service/TicketPolicy.hpp"

using namespace hellha;
using namespace hellha::domain;
namespace policy = hellha::service::policy;

namespace {
constexpr long long kEmployeeA = 10, kEmployeeB = 11, kAgent = 20, kOtherAgent = 21, kAdmin = 30;

Actor actor(Role role, long long id) { return Actor{id, "n", "e@x", role}; }
Actor employeeA() { return actor(Role::Employee, kEmployeeA); }
Actor employeeB() { return actor(Role::Employee, kEmployeeB); }
Actor agent() { return actor(Role::SupportAgent, kAgent); }
Actor otherAgent() { return actor(Role::SupportAgent, kOtherAgent); }
Actor admin() { return actor(Role::Administrator, kAdmin); }

Ticket ticket(TicketStatus status, std::optional<long long> assignee = std::nullopt) {
  Ticket t;
  t.id = 1;
  t.creatorId = kEmployeeA;
  t.assigneeId = assignee;
  t.status = status;
  return t;
}
}  // namespace

// BR-08, FR-07: employees see only tickets they created, also once Closed (read-only).
HELLHA_TEST(policy_employee_views_only_own_tickets) {
  HELLHA_ASSERT(policy::canView(employeeA(), ticket(TicketStatus::Open)));
  HELLHA_ASSERT(policy::canView(employeeA(), ticket(TicketStatus::Closed)));
  HELLHA_ASSERT(!policy::canView(employeeB(), ticket(TicketStatus::Open)));
  // Assignment does not widen an employee's access.
  HELLHA_ASSERT(!policy::canView(employeeB(), ticket(TicketStatus::Open, kAgent)));
}

// BR-09: agents see assigned tickets and the unassigned queue, never another agent's ticket.
HELLHA_TEST(policy_agent_views_assigned_and_unassigned_only) {
  HELLHA_ASSERT(policy::canView(agent(), ticket(TicketStatus::Open, kAgent)));
  HELLHA_ASSERT(policy::canView(agent(), ticket(TicketStatus::Open)));
  HELLHA_ASSERT(!policy::canView(agent(), ticket(TicketStatus::Open, kOtherAgent)));
}

// BR-11
HELLHA_TEST(policy_admin_views_everything) {
  HELLHA_ASSERT(policy::canView(admin(), ticket(TicketStatus::Closed, kAgent)));
  HELLHA_ASSERT(policy::canView(admin(), ticket(TicketStatus::Open)));
}

// BR-08, BR-10, BR-11, FR-14
HELLHA_TEST(policy_comment_rules_per_role) {
  HELLHA_ASSERT(policy::canComment(employeeA(), ticket(TicketStatus::InProgress, kAgent)));
  HELLHA_ASSERT(!policy::canComment(employeeB(), ticket(TicketStatus::Open)));
  HELLHA_ASSERT(policy::canComment(agent(), ticket(TicketStatus::Open, kAgent)));
  HELLHA_ASSERT(!policy::canComment(agent(), ticket(TicketStatus::Open)));  // unassigned: read-only
  HELLHA_ASSERT(!policy::canComment(otherAgent(), ticket(TicketStatus::Open, kAgent)));
  HELLHA_ASSERT(policy::canComment(admin(), ticket(TicketStatus::Resolved)));
  // Resolved stays commentable until an admin closes it.
  HELLHA_ASSERT(policy::canComment(employeeA(), ticket(TicketStatus::Resolved, kAgent)));
}

// BR-11: Closed is fully read-only for every role.
HELLHA_TEST(policy_closed_ticket_rejects_every_write) {
  const Ticket closed = ticket(TicketStatus::Closed, kAgent);
  for (const Actor& a : {employeeA(), agent(), admin()}) {
    HELLHA_ASSERT(!policy::canComment(a, closed));
    HELLHA_ASSERT(!policy::canAssign(a, closed));
    HELLHA_ASSERT(!policy::canSetPriority(a, closed));
    for (TicketStatus next : kAllStatuses) HELLHA_ASSERT(!policy::canChangeStatus(a, closed, next));
  }
}

// BR-05
HELLHA_TEST(policy_only_admin_assigns_open_or_in_progress) {
  HELLHA_ASSERT(policy::canAssign(admin(), ticket(TicketStatus::Open)));
  HELLHA_ASSERT(policy::canAssign(admin(), ticket(TicketStatus::InProgress, kAgent)));
  HELLHA_ASSERT(!policy::canAssign(admin(), ticket(TicketStatus::Resolved, kAgent)));
  HELLHA_ASSERT(!policy::canAssign(agent(), ticket(TicketStatus::Open)));
  HELLHA_ASSERT(!policy::canAssign(employeeA(), ticket(TicketStatus::Open)));
}

// BR-30, FR-11
HELLHA_TEST(policy_priority_admin_only_until_closed) {
  HELLHA_ASSERT(policy::canSetPriority(admin(), ticket(TicketStatus::Resolved)));
  HELLHA_ASSERT(!policy::canSetPriority(admin(), ticket(TicketStatus::Closed)));
  HELLHA_ASSERT(!policy::canSetPriority(agent(), ticket(TicketStatus::Open, kAgent)));
}

// BR-03
HELLHA_TEST(policy_employee_cannot_pick_critical) {
  HELLHA_ASSERT(policy::isEmployeeSelectablePriority(Priority::Low));
  HELLHA_ASSERT(policy::isEmployeeSelectablePriority(Priority::High));
  HELLHA_ASSERT(!policy::isEmployeeSelectablePriority(Priority::Critical));
  HELLHA_ASSERT(policy::canCreateTicket(employeeA()));
  HELLHA_ASSERT(!policy::canCreateTicket(agent()));
  HELLHA_ASSERT(!policy::canCreateTicket(admin()));
}

// BR-06, BR-07, FR-13: out of every actor x status x next combination, exactly these are legal.
HELLHA_TEST(policy_lifecycle_has_exactly_the_documented_transitions) {
  auto countAllowed = [](const Actor& a, std::optional<long long> assignee) {
    int n = 0;
    for (TicketStatus from : kAllStatuses)
      for (TicketStatus to : kAllStatuses)
        if (policy::canChangeStatus(a, ticket(from, assignee), to)) ++n;
    return n;
  };
  HELLHA_ASSERT(countAllowed(agent(), kAgent) == 2);       // Open->InProgress, InProgress->Resolved
  HELLHA_ASSERT(countAllowed(agent(), kOtherAgent) == 0);  // not their ticket
  HELLHA_ASSERT(countAllowed(agent(), std::nullopt) == 0);  // unassigned queue is read-only
  HELLHA_ASSERT(countAllowed(employeeA(), kAgent) == 0);
  HELLHA_ASSERT(countAllowed(admin(), kAgent) == 1);  // Resolved->Closed

  HELLHA_ASSERT(policy::canChangeStatus(agent(), ticket(TicketStatus::Open, kAgent),
                                        TicketStatus::InProgress));
  HELLHA_ASSERT(policy::canChangeStatus(agent(), ticket(TicketStatus::InProgress, kAgent),
                                        TicketStatus::Resolved));
  HELLHA_ASSERT(policy::canChangeStatus(admin(), ticket(TicketStatus::Resolved, kAgent),
                                        TicketStatus::Closed));
  // Agents cannot skip a step or close; admins cannot move anything else.
  HELLHA_ASSERT(!policy::canChangeStatus(agent(), ticket(TicketStatus::Open, kAgent),
                                         TicketStatus::Resolved));
  HELLHA_ASSERT(!policy::canChangeStatus(agent(), ticket(TicketStatus::Resolved, kAgent),
                                         TicketStatus::Closed));
  HELLHA_ASSERT(!policy::canChangeStatus(admin(), ticket(TicketStatus::InProgress, kAgent),
                                         TicketStatus::Closed));
}

// FR-04, FR-19
HELLHA_TEST(policy_users_and_dashboard_are_admin_only) {
  HELLHA_ASSERT(policy::canManageUsers(admin()) && policy::canViewDashboard(admin()));
  for (const Actor& a : {employeeA(), agent()})
    HELLHA_ASSERT(!policy::canManageUsers(a) && !policy::canViewDashboard(a));
}
