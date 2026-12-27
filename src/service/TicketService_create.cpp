#include <algorithm>
#include <cctype>
#include <string>

#include "hellha/service/TicketPolicy.hpp"
#include "hellha/service/TicketService.hpp"

namespace hellha::service {

namespace {

// BR-25
constexpr std::size_t kMaxTitle = 100;
constexpr std::size_t kMaxDescription = 2000;
constexpr std::size_t kMaxCategory = 50;

std::string trim(const std::string& s) {
  auto notSpace = [](char c) { return std::isspace(static_cast<unsigned char>(c)) == 0; };
  auto begin = std::find_if(s.begin(), s.end(), notSpace);
  auto end = std::find_if(s.rbegin(), s.rend(), notSpace).base();
  return begin < end ? std::string(begin, end) : std::string();
}

// Counts characters, not bytes, so that Arabic text gets the same limit as English.
std::size_t length(const std::string& s) {
  return static_cast<std::size_t>(std::count_if(
      s.begin(), s.end(), [](char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
}

}  // namespace

Result<domain::Ticket> TicketService::create(const Session& session,
                                             const CreateTicketRequest& request) {
  // 1. Logged in?
  auto actor = session.require();
  if (!actor) return actor.error();

  // 2. Allowed?
  if (!policy::canCreateTicket(actor.value())) {
    return makeError(ErrorCode::PermissionDenied, "Only employees can submit tickets.");
  }

  // 3. Valid input?
  const std::string title = trim(request.title);
  const std::string description = trim(request.description);
  const std::string category = trim(request.category);
  if (title.empty()) return makeError(ErrorCode::ValidationFailed, "Title is required.");
  if (description.empty()) {
    return makeError(ErrorCode::ValidationFailed, "Description is required.");
  }
  if (category.empty()) return makeError(ErrorCode::ValidationFailed, "Category is required.");
  if (length(title) > kMaxTitle) {
    return makeError(ErrorCode::ValidationFailed, "Title can have at most 100 characters.");
  }
  if (length(description) > kMaxDescription) {
    return makeError(ErrorCode::ValidationFailed, "Description can have at most 2000 characters.");
  }
  if (length(category) > kMaxCategory) {
    return makeError(ErrorCode::ValidationFailed, "Category can have at most 50 characters.");
  }
  if (!policy::isEmployeeSelectablePriority(request.priority)) {
    return makeError(ErrorCode::ValidationFailed, "Choose Low, Medium or High.");
  }

  // 4. Save the ticket and its history together.
  try {
    domain::NewTicket newTicket;
    newTicket.creatorId = actor.value().userId;
    newTicket.title = title;
    newTicket.description = description;
    newTicket.category = category;
    newTicket.priority = request.priority;
    newTicket.createdAt = clock_.nowUtc();

    domain::Ticket created;
    tx_.run([&] {
      created = tickets_.insert(newTicket);

      domain::NewTicketHistory entry;
      entry.ticketId = created.id;
      entry.actorId = actor.value().userId;
      entry.event = domain::HistoryEvent::Created;
      entry.createdAt = newTicket.createdAt;
      history_.append(entry);
    });
    return created;
  } catch (const StorageError&) {
    return makeError(ErrorCode::Internal, "Something went wrong. Please try again.");
  }
}

}  // namespace hellha::service
