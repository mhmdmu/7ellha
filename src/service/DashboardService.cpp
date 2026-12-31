#include "hellha/service/DashboardService.hpp"

#include "hellha/service/TicketPolicy.hpp"

namespace hellha::service {

Result<domain::DashboardCounts> DashboardService::counts(const Session& session) {
  auto actor = session.require();
  if (!actor) return actor.error();
  if (!policy::canViewDashboard(actor.value())) {
    return makeError(ErrorCode::PermissionDenied, "Only administrators can view the dashboard.");
  }

  try {
    return tickets_.dashboardCounts();  // read fresh on every call, never cached (US-13)
  } catch (const StorageError&) {
    return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
  }
}

}  // namespace hellha::service
