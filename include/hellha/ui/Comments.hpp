#pragma once
// Comment parts of the ticket detail screen (US-10). Written only against Toolkit.
#include <vector>

#include "hellha/core/Session.hpp"
#include "hellha/domain/Comment.hpp"
#include "hellha/service/CommentService.hpp"
#include "hellha/ui/Toolkit.hpp"

namespace hellha::ui {

// The "Comments" block for DetailSpec::sections. Keeps the given order (the service returns oldest
// first); each header shows the UTC time, author and role (FR-15).
Section commentSection(const std::vector<domain::Comment>& comments);

// Shows the add-comment form until the service accepts it (true) or the user presses Esc (false).
bool addCommentScreen(Toolkit& ui, service::CommentService& comments, const Session& session,
                      long long ticketId);

}  // namespace hellha::ui
