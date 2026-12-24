import * as Context from "effect/Context";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Schema from "effect/Schema";
import * as SqlClient from "effect/sql/SqlClient";

import { ClassId, OptionIndex } from "../analysis/index.ts";
import {
  AttendanceNumber,
  type ClassRef,
  ExamId,
  KeyQuestion,
  SavedLayout,
  type Student,
  studentCode,
  StudentId,
} from "./model.ts";
import {
  rowsOf,
  run,
  type StorageFailure,
  toStorageFailure,
  transactionsOn,
} from "./statements.ts";
import { Workspace } from "./Workspace.ts";

export class ExamNotFound extends Schema.TaggedError<ExamNotFound>()("ExamNotFound", {}) {}

/** The class has sheets in this exam. Taking it off the exam would hide their scores. */
export class ClassHasSheets extends Schema.TaggedError<ClassHasSheets>()("ClassHasSheets", {
  className: Schema.String,
}) {}

/** A student with a sheet took the exam, so the student cannot be absent. */
export class StudentHasSheet extends Schema.TaggedError<StudentHasSheet>()("StudentHasSheet", {}) {}

/** The key has another number of questions, or an option that the question does not have. */
export class KeyDoesNotFit extends Schema.TaggedError<KeyDoesNotFit>()("KeyDoesNotFit", {}) {}

export interface ExamSummary {
  readonly id: ExamId;
  readonly name: string;
  readonly questionCount: number;
  readonly classNames: ReadonlyArray<string>;
}

export interface SavedExam {
  readonly id: ExamId;
  readonly name: string;
  readonly questions: ReadonlyArray<KeyQuestion>;
  readonly layout: SavedLayout | null;
  readonly classes: ReadonlyArray<ClassRef>;
}

export interface ExamStudent extends Student {
  readonly classId: ClassId;
  readonly className: string;
  readonly absent: boolean;
}

const SummaryRow = Schema.Struct({
  id: ExamId,
  name: Schema.String,
  questionCount: Schema.Int,
  classNames: Schema.fromJsonString(Schema.Array(Schema.String)),
});

const ExamRow = Schema.Struct({
  id: ExamId,
  name: Schema.String,
  layout: Schema.NullOr(Schema.fromJsonString(SavedLayout)),
});

const ClassRow = Schema.Struct({ id: ClassId, name: Schema.String });

const StudentRow = Schema.Struct({
  id: StudentId,
  number: AttendanceNumber,
  name: Schema.String,
  classId: ClassId,
  className: Schema.String,
  absent: Schema.BooleanFromBit,
});

const encodeKey = Schema.encodeSync(
  Schema.fromJsonString(Schema.Array(Schema.NullOr(OptionIndex))),
);
const encodeLayout = Schema.encodeEffect(Schema.fromJsonString(SavedLayout));

export class Exams extends Context.Service<
  Exams,
  {
    /** The newest exam comes first. */
    readonly list: Effect.Effect<ReadonlyArray<ExamSummary>, StorageFailure>;
    readonly get: (id: ExamId) => Effect.Effect<SavedExam, ExamNotFound | StorageFailure>;
    /** Everyone in the exam's classes, in class and number order. */
    readonly students: (id: ExamId) => Effect.Effect<ReadonlyArray<ExamStudent>, StorageFailure>;
    readonly create: (exam: {
      readonly name: string;
      readonly questionCount: number;
      readonly optionCount: number;
    }) => Effect.Effect<ExamId, StorageFailure>;
    /** Takes one correct option for each question, in sheet order. */
    readonly saveKey: (
      id: ExamId,
      correctOptions: ReadonlyArray<OptionIndex | null>,
    ) => Effect.Effect<void, KeyDoesNotFit | StorageFailure>;
    readonly saveLayout: (id: ExamId, layout: SavedLayout) => Effect.Effect<void, StorageFailure>;
    readonly setClass: (choice: {
      readonly examId: ExamId;
      readonly classId: ClassId;
      readonly sitsExam: boolean;
    }) => Effect.Effect<void, ClassHasSheets | StorageFailure>;
    readonly setAbsent: (choice: {
      readonly examId: ExamId;
      readonly studentId: StudentId;
      readonly absent: boolean;
    }) => Effect.Effect<void, StudentHasSheet | StorageFailure>;
    readonly remove: (id: ExamId) => Effect.Effect<void, StorageFailure>;
  }
>()("@butir/mobile/storage/Exams") {
  static readonly layer = Layer.effect(
    Exams,
    Effect.gen(function* () {
      const sql = yield* SqlClient.SqlClient;
      const workspace = yield* Workspace;
      const transaction = transactionsOn(sql);

      const questions = (id: ExamId) =>
        rowsOf(
          KeyQuestion,
          sql`
            SELECT version_id AS version, option_count AS "optionCount",
              correct_option AS "correctOption"
            FROM exam_questions
            WHERE workspace_id = ${workspace.id} AND exam_id = ${id}
            ORDER BY position`,
        );

      return {
        list: rowsOf(
          SummaryRow,
          sql`
            SELECT exams.id, exams.name,
              (SELECT count(*) FROM exam_questions
                WHERE exam_questions.workspace_id = exams.workspace_id
                  AND exam_questions.exam_id = exams.id) AS "questionCount",
              (SELECT json_group_array(name) FROM (
                SELECT classes.name FROM exam_classes
                JOIN classes ON classes.workspace_id = exam_classes.workspace_id
                  AND classes.id = exam_classes.class_id
                WHERE exam_classes.workspace_id = exams.workspace_id
                  AND exam_classes.exam_id = exams.id
                ORDER BY classes.name)) AS "classNames"
            FROM exams
            WHERE exams.workspace_id = ${workspace.id}
            ORDER BY exams.created_at DESC, exams.rowid DESC`,
        ),

        get: Effect.fn("Exams.get")(function* (id) {
          const [exam] = yield* rowsOf(
            ExamRow,
            sql`
              SELECT id, name, layout FROM exams
              WHERE workspace_id = ${workspace.id} AND id = ${id}`,
          );
          if (exam === undefined) return yield* new ExamNotFound();
          const classes = yield* rowsOf(
            ClassRow,
            sql`
              SELECT classes.id, classes.name FROM exam_classes
              JOIN classes ON classes.workspace_id = exam_classes.workspace_id
                AND classes.id = exam_classes.class_id
              WHERE exam_classes.workspace_id = ${workspace.id} AND exam_classes.exam_id = ${id}
              ORDER BY classes.name`,
          );
          return { ...exam, questions: yield* questions(id), classes };
        }),

        students: Effect.fn("Exams.students")(function* (id) {
          const rows = yield* rowsOf(
            StudentRow,
            sql`
              SELECT students.id, students.number, students.name,
                classes.id AS "classId", classes.name AS "className",
                EXISTS (SELECT 1 FROM absences
                  WHERE absences.workspace_id = students.workspace_id
                    AND absences.exam_id = exam_classes.exam_id
                    AND absences.student_id = students.id) AS absent
              FROM exam_classes
              JOIN classes ON classes.workspace_id = exam_classes.workspace_id
                AND classes.id = exam_classes.class_id
              JOIN students ON students.workspace_id = classes.workspace_id
                AND students.class_id = classes.id
              WHERE exam_classes.workspace_id = ${workspace.id} AND exam_classes.exam_id = ${id}
              ORDER BY classes.name, students.number`,
          );
          return rows.map(({ id: studentId, number, name, classId, className, absent }) => ({
            id: studentId,
            number,
            name,
            code: studentCode(className, number),
            classId,
            className,
            absent,
          }));
        }),

        create: Effect.fn("Exams.create")(function* ({ name, questionCount, optionCount }) {
          return yield* transaction(
            Effect.gen(function* () {
              const created = yield* rowsOf(
                Schema.Struct({ id: ExamId }),
                sql`
                  INSERT INTO exams (workspace_id, name) VALUES (${workspace.id}, ${name})
                  RETURNING id`,
              );
              const id = created[0]?.id;
              if (id === undefined) return yield* toStorageFailure("The new exam has no id");
              yield* run(sql`
                INSERT INTO exam_questions (workspace_id, exam_id, position, option_count)
                WITH RECURSIVE positions (position) AS (
                  SELECT 0
                  UNION ALL
                  SELECT position + 1 FROM positions WHERE position + 1 < ${questionCount}
                )
                SELECT ${workspace.id}, ${id}, position, ${optionCount} FROM positions`);
              return id;
            }),
          );
        }),

        saveKey: Effect.fn("Exams.saveKey")(function* (id, correctOptions) {
          yield* transaction(
            Effect.gen(function* () {
              const current = yield* questions(id);
              const fits =
                current.length === correctOptions.length &&
                current.every(({ optionCount }, position) => {
                  const option = correctOptions[position] ?? null;
                  return option === null || option < optionCount;
                });
              if (!fits) return yield* new KeyDoesNotFit();
              return yield* run(sql`
                UPDATE exam_questions
                SET correct_option = (
                  SELECT value FROM json_each(${encodeKey(correctOptions)})
                  WHERE key = exam_questions.position)
                WHERE workspace_id = ${workspace.id} AND exam_id = ${id}`);
            }),
          );
        }),

        saveLayout: Effect.fn("Exams.saveLayout")(function* (id, layout) {
          const encoded = yield* encodeLayout(layout).pipe(Effect.mapError(toStorageFailure));
          yield* run(sql`
            UPDATE exams SET layout = ${encoded}
            WHERE workspace_id = ${workspace.id} AND id = ${id}`);
        }),

        setClass: Effect.fn("Exams.setClass")(function* ({ examId, classId, sitsExam }) {
          if (sitsExam) {
            yield* run(sql`
              INSERT INTO exam_classes (workspace_id, exam_id, class_id)
              VALUES (${workspace.id}, ${examId}, ${classId})
              ON CONFLICT DO NOTHING`);
            return;
          }
          yield* transaction(
            Effect.gen(function* () {
              const [inUse] = yield* rowsOf(
                Schema.Struct({ name: Schema.String }),
                sql`
                  SELECT classes.name FROM sheets
                  JOIN classes ON classes.workspace_id = sheets.workspace_id
                    AND classes.id = sheets.class_id
                  WHERE sheets.workspace_id = ${workspace.id} AND sheets.exam_id = ${examId}
                    AND sheets.class_id = ${classId}
                  LIMIT 1`,
              );
              if (inUse) return yield* new ClassHasSheets({ className: inUse.name });
              return yield* run(sql`
                DELETE FROM exam_classes
                WHERE workspace_id = ${workspace.id} AND exam_id = ${examId}
                  AND class_id = ${classId}`);
            }),
          );
        }),

        setAbsent: Effect.fn("Exams.setAbsent")(function* ({ examId, studentId, absent }) {
          if (!absent) {
            yield* run(sql`
              DELETE FROM absences
              WHERE workspace_id = ${workspace.id} AND exam_id = ${examId}
                AND student_id = ${studentId}`);
            return;
          }
          yield* transaction(
            Effect.gen(function* () {
              const sheets = yield* rowsOf(
                Schema.Unknown,
                sql`
                SELECT 1 FROM sheets
                WHERE workspace_id = ${workspace.id} AND exam_id = ${examId}
                  AND student_id = ${studentId}`,
              );
              if (sheets.length > 0) return yield* new StudentHasSheet();
              return yield* run(sql`
                INSERT INTO absences (workspace_id, exam_id, class_id, student_id)
                SELECT workspace_id, ${examId}, class_id, id FROM students
                WHERE workspace_id = ${workspace.id} AND id = ${studentId}
                ON CONFLICT DO NOTHING`);
            }),
          );
        }),

        remove: Effect.fn("Exams.remove")(function* (id) {
          yield* run(sql`DELETE FROM exams WHERE workspace_id = ${workspace.id} AND id = ${id}`);
        }),
      };
    }),
  );
}
