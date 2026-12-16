-- 7ellha schema (DRAFT: review in the interface-headers PR, then keep in sync with the repositories).
-- Foreign keys are switched on per connection in Database.cpp (PRAGMA foreign_keys = ON).
-- All timestamps are UTC ISO-8601 text, e.g. 2027-01-02T09:30:00Z (BR-27).

CREATE TABLE IF NOT EXISTS users (
  id            INTEGER PRIMARY KEY AUTOINCREMENT,
  name          TEXT    NOT NULL,
  email         TEXT    NOT NULL UNIQUE,            -- stored trimmed + lower-cased (BR-33)
  password_hash TEXT    NOT NULL,
  salt          TEXT    NOT NULL,
  role          TEXT    NOT NULL CHECK (role IN ('Employee', 'SupportAgent', 'Administrator')),
  active        INTEGER NOT NULL DEFAULT 1 CHECK (active IN (0, 1)),
  created_at    TEXT    NOT NULL
);

CREATE TABLE IF NOT EXISTS tickets (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,    -- shown as HL-000001 (BR-24)
  creator_id  INTEGER NOT NULL REFERENCES users(id),
  assignee_id INTEGER          REFERENCES users(id),
  title       TEXT    NOT NULL CHECK (length(title)       BETWEEN 1 AND 100),
  description TEXT    NOT NULL CHECK (length(description) BETWEEN 1 AND 2000),
  category    TEXT    NOT NULL CHECK (length(category)    BETWEEN 1 AND 50),
  priority    TEXT    NOT NULL DEFAULT 'Medium'
              CHECK (priority IN ('Low', 'Medium', 'High', 'Critical')),
  status      TEXT    NOT NULL DEFAULT 'Open'
              CHECK (status IN ('Open', 'InProgress', 'Resolved', 'Closed')),
  created_at  TEXT    NOT NULL,
  updated_at  TEXT    NOT NULL
);

CREATE TABLE IF NOT EXISTS comments (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  ticket_id  INTEGER NOT NULL REFERENCES tickets(id),
  author_id  INTEGER NOT NULL REFERENCES users(id),
  body       TEXT    NOT NULL CHECK (length(trim(body)) > 0),
  created_at TEXT    NOT NULL
);

CREATE TABLE IF NOT EXISTS ticket_history (
  id         INTEGER PRIMARY KEY AUTOINCREMENT,
  ticket_id  INTEGER NOT NULL REFERENCES tickets(id),
  actor_id   INTEGER NOT NULL REFERENCES users(id),
  event_type TEXT    NOT NULL
             CHECK (event_type IN ('Created', 'Assigned', 'Reassigned', 'PriorityChanged', 'StatusChanged')),
  old_value  TEXT,
  new_value  TEXT,
  created_at TEXT    NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_tickets_creator  ON tickets(creator_id);
CREATE INDEX IF NOT EXISTS idx_tickets_assignee ON tickets(assignee_id);
CREATE INDEX IF NOT EXISTS idx_tickets_status   ON tickets(status);
CREATE INDEX IF NOT EXISTS idx_comments_ticket  ON comments(ticket_id);
CREATE INDEX IF NOT EXISTS idx_history_ticket   ON ticket_history(ticket_id);
