import * as Effect from "effect/Effect";
import * as Migrator from "effect/sql/Migrator";
import * as SqlClient from "effect/sql/SqlClient";

/**
 * Two foreign keys do more than find a parent:
 *
 * - Every key starts with the workspace, so a row can never point into another workspace.
 * - A sheet and an absence name the class too, so they exist only for a student whose class sits
 *   the exam.
 *
 * SQLite makes the ids, because Hermes has no `crypto.randomUUID`.
 */
const createTables = Effect.gen(function* () {
  const sql = yield* SqlClient.SqlClient;

  yield* sql`
    CREATE TABLE workspaces (
      id TEXT PRIMARY KEY NOT NULL DEFAULT (lower(hex(randomblob(16)))),
      created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now'))
    ) STRICT`;

  yield* sql`
    CREATE TABLE classes (
      workspace_id TEXT NOT NULL REFERENCES workspaces (id) ON DELETE CASCADE,
      id TEXT NOT NULL DEFAULT (lower(hex(randomblob(16)))),
      name TEXT NOT NULL COLLATE NOCASE CHECK (name <> ''),
      PRIMARY KEY (workspace_id, id),
      UNIQUE (workspace_id, name)
    ) STRICT`;

  yield* sql`
    CREATE TABLE students (
      workspace_id TEXT NOT NULL,
      class_id TEXT NOT NULL,
      id TEXT NOT NULL DEFAULT (lower(hex(randomblob(16)))),
      number INTEGER NOT NULL CHECK (number >= 1),
      name TEXT NOT NULL CHECK (name <> ''),
      PRIMARY KEY (workspace_id, id),
      UNIQUE (workspace_id, class_id, number),
      UNIQUE (workspace_id, class_id, id),
      FOREIGN KEY (workspace_id, class_id) REFERENCES classes (workspace_id, id) ON DELETE CASCADE
    ) STRICT`;

  yield* sql`
    CREATE TABLE exams (
      workspace_id TEXT NOT NULL REFERENCES workspaces (id) ON DELETE CASCADE,
      id TEXT NOT NULL DEFAULT (lower(hex(randomblob(16)))),
      name TEXT NOT NULL CHECK (name <> ''),
      layout TEXT CHECK (json_valid(layout)),
      created_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now')),
      PRIMARY KEY (workspace_id, id)
    ) STRICT`;

  yield* sql`
    CREATE TABLE exam_questions (
      workspace_id TEXT NOT NULL,
      exam_id TEXT NOT NULL,
      position INTEGER NOT NULL CHECK (position >= 0),
      version_id TEXT NOT NULL DEFAULT (lower(hex(randomblob(16)))),
      option_count INTEGER NOT NULL CHECK (option_count >= 2),
      correct_option INTEGER CHECK (correct_option >= 0 AND correct_option < option_count),
      PRIMARY KEY (workspace_id, exam_id, position),
      UNIQUE (workspace_id, exam_id, version_id),
      FOREIGN KEY (workspace_id, exam_id) REFERENCES exams (workspace_id, id) ON DELETE CASCADE
    ) STRICT`;

  yield* sql`
    CREATE TABLE exam_classes (
      workspace_id TEXT NOT NULL,
      exam_id TEXT NOT NULL,
      class_id TEXT NOT NULL,
      PRIMARY KEY (workspace_id, exam_id, class_id),
      FOREIGN KEY (workspace_id, exam_id) REFERENCES exams (workspace_id, id) ON DELETE CASCADE,
      FOREIGN KEY (workspace_id, class_id) REFERENCES classes (workspace_id, id) ON DELETE CASCADE
    ) STRICT`;

  yield* sql`
    CREATE TABLE absences (
      workspace_id TEXT NOT NULL,
      exam_id TEXT NOT NULL,
      class_id TEXT NOT NULL,
      student_id TEXT NOT NULL,
      PRIMARY KEY (workspace_id, exam_id, student_id),
      FOREIGN KEY (workspace_id, exam_id, class_id)
        REFERENCES exam_classes (workspace_id, exam_id, class_id) ON DELETE CASCADE,
      FOREIGN KEY (workspace_id, class_id, student_id)
        REFERENCES students (workspace_id, class_id, id) ON DELETE CASCADE
    ) STRICT`;

  // The primary key is what makes a sheet count once. The foreign key to `exam_classes` has no
  // cascade, so taking a class off an exam cannot delete its sheets.
  yield* sql`
    CREATE TABLE sheets (
      workspace_id TEXT NOT NULL,
      exam_id TEXT NOT NULL,
      class_id TEXT NOT NULL,
      student_id TEXT NOT NULL,
      readings TEXT NOT NULL CHECK (json_valid(readings)),
      photo_path TEXT NOT NULL,
      scanned_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%dT%H:%M:%fZ', 'now')),
      PRIMARY KEY (workspace_id, exam_id, student_id),
      FOREIGN KEY (workspace_id, exam_id) REFERENCES exams (workspace_id, id) ON DELETE CASCADE,
      FOREIGN KEY (workspace_id, exam_id, class_id)
        REFERENCES exam_classes (workspace_id, exam_id, class_id),
      FOREIGN KEY (workspace_id, class_id, student_id)
        REFERENCES students (workspace_id, class_id, id) ON DELETE CASCADE
    ) STRICT`;
});

/** Never edit or renumber a migration that has shipped. Add the next number. */
export const migrate = Migrator.make({})({
  loader: Migrator.fromRecord({
    "0001_create_tables": createTables,
  }),
});
