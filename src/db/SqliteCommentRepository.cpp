#include "hellha/db/SqliteCommentRepository.hpp"

#include <sqlite3.h>

#include <string>
#include <utility>

#include "Statement.hpp"

namespace hellha::db {

using detail::Statement;

namespace {

// Shared by insert() and listForTicket(), so both read the same columns in the same order.
constexpr const char* kSelectComment =
    "SELECT c.id, c.ticket_id, c.author_id, u.name, u.role, c.body, c.created_at "
    "FROM comments AS c "
    "JOIN users AS u ON u.id = c.author_id";

domain::Comment readComment(const Statement& statement) {
  const auto role = domain::parseRole(statement.text(4));
  if (!role) throw DbError("Unknown role stored in users");

  domain::Comment comment;
  comment.id = statement.integer(0);
  comment.ticketId = statement.integer(1);
  comment.authorId = statement.integer(2);
  comment.authorName = statement.text(3);
  comment.authorRole = *role;
  comment.body = statement.text(5);
  comment.createdAt = statement.text(6);
  return comment;
}

}  // namespace

domain::Comment SqliteCommentRepository::insert(const domain::NewComment& comment) {
  Statement statement(db_.handle(),
                      "INSERT INTO comments (ticket_id, author_id, body, created_at) "
                      "VALUES (?, ?, ?, ?);");
  statement.bindInt(1, comment.ticketId);
  statement.bindInt(2, comment.authorId);
  statement.bindText(3, comment.body);
  statement.bindText(4, comment.createdAt);
  statement.step();

  Statement saved(db_.handle(), std::string(kSelectComment) + " WHERE c.id = ?;");
  saved.bindInt(1, sqlite3_last_insert_rowid(db_.handle()));
  if (!saved.step()) throw DbError("Inserted comment could not be read back");
  return readComment(saved);
}

std::vector<domain::Comment> SqliteCommentRepository::listForTicket(long long ticketId) const {
  Statement statement(db_.handle(), std::string(kSelectComment) +
                                        " WHERE c.ticket_id = ?"
                                        " ORDER BY c.created_at ASC, c.id ASC;");
  statement.bindInt(1, ticketId);

  std::vector<domain::Comment> comments;
  while (statement.step()) comments.push_back(readComment(statement));
  return comments;
}

}  // namespace hellha::db
