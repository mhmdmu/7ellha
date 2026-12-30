#include "hellha/ui/Comments.hpp"

#include <optional>
#include <string>

#include "hellha/domain/Enums.hpp"
#include "hellha/ui/Time.hpp"

namespace hellha::ui {

Section commentSection(const std::vector<domain::Comment>& comments) {
  Section section{"Comments", {}, "No comments yet."};
  for (const auto& c : comments) {
    section.entries.push_back({displayTime(c.createdAt) + "  " + c.authorName + " (" +
                                   domain::displayName(c.authorRole) + ")",
                               c.body});
  }
  return section;
}

bool addCommentScreen(Toolkit& ui, service::CommentService& comments, const Session& session,
                      long long ticketId) {
  FormSpec form;
  form.title = "Add comment";
  form.submitLabel = "Add";
  form.fields = {Field::multiline("body", "Comment", 0, true)};

  const bool added = ui.runForm(form, [&](const FormValues& v) -> std::optional<std::string> {
    const auto result = comments.add(session, ticketId, v.at("body"));
    if (!result) return result.error().message;
    return std::nullopt;
  });
  if (added) ui.flash(Tone::Success, "Comment added.");
  return added;
}

}  // namespace hellha::ui
