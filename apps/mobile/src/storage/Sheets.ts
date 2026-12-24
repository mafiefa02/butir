import * as Context from "effect/Context";
import * as Data from "effect/Data";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Predicate from "effect/Predicate";
import * as Schema from "effect/Schema";
import * as SqlClient from "effect/sql/SqlClient";

import { ClassId } from "../analysis/index.ts";
import { answerFrom, type ExamId, Reading, StudentId } from "./model.ts";
import {
  rowsOf,
  run,
  type StorageFailure,
  toStorageFailure,
  transactionsOn,
} from "./statements.ts";
import { Workspace } from "./Workspace.ts";

/** The student's class does not sit this exam. */
export class StudentNotInExam extends Schema.TaggedError<StudentNotInExam>()(
  "StudentNotInExam",
  {},
) {}

/** The sheet has another number of questions, or an option that the question does not have. */
export class SheetDoesNotFit extends Schema.TaggedError<SheetDoesNotFit>()("SheetDoesNotFit", {}) {}

/** A result instead of an error, so that the scan screen has to say what happens to the sheet. */
export type SaveResult = Data.TaggedEnum<{ Saved: {}; AlreadyScanned: {} }>;
export const SaveResult = Data.taggedEnum<SaveResult>();

const SheetRow = Schema.Struct({
  studentId: StudentId,
  /** One reading for each question, in sheet order. */
  readings: Schema.fromJsonString(Schema.Array(Reading)),
  /** A file on this phone. */
  photoPath: Schema.String,
});
export type Sheet = typeof SheetRow.Type;

const encodeReadings = Schema.encodeEffect(SheetRow.fields.readings);

export class Sheets extends Context.Service<
  Sheets,
  {
    readonly forExam: (id: ExamId) => Effect.Effect<ReadonlyArray<Sheet>, StorageFailure>;
    /** Never replaces a sheet. A student marked absent took the exam later, so the mark goes. */
    readonly save: (
      sheet: Sheet & { readonly examId: ExamId },
    ) => Effect.Effect<SaveResult, StudentNotInExam | SheetDoesNotFit | StorageFailure>;
  }
>()("@butir/mobile/storage/Sheets") {
  static readonly layer = Layer.effect(
    Sheets,
    Effect.gen(function* () {
      const sql = yield* SqlClient.SqlClient;
      const workspace = yield* Workspace;

      return {
        forExam: Effect.fn("Sheets.forExam")(function* (id) {
          return yield* rowsOf(
            SheetRow,
            sql`
              SELECT student_id AS "studentId", readings, photo_path AS "photoPath" FROM sheets
              WHERE workspace_id = ${workspace.id} AND exam_id = ${id}`,
          );
        }),

        save: Effect.fn("Sheets.save")(function* ({ examId, studentId, readings, photoPath }) {
          const encoded = yield* encodeReadings(readings).pipe(Effect.mapError(toStorageFailure));
          return yield* Effect.gen(function* () {
            const [student] = yield* rowsOf(
              Schema.Struct({ classId: ClassId }),
              sql`
                SELECT exam_classes.class_id AS "classId" FROM students
                JOIN exam_classes ON exam_classes.workspace_id = students.workspace_id
                  AND exam_classes.class_id = students.class_id
                WHERE students.workspace_id = ${workspace.id} AND students.id = ${studentId}
                  AND exam_classes.exam_id = ${examId}`,
            );
            if (student === undefined) return yield* new StudentNotInExam();

            const questions = yield* rowsOf(
              Schema.Struct({ optionCount: Schema.Int }),
              sql`
                SELECT option_count AS "optionCount" FROM exam_questions
                WHERE workspace_id = ${workspace.id} AND exam_id = ${examId}
                ORDER BY position`,
            );
            const fits =
              questions.length === readings.length &&
              questions.every(({ optionCount }, position) => {
                const reading = readings[position];
                const answer = reading && answerFrom(reading);
                return !Predicate.isTagged(answer, "Chosen") || answer.option < optionCount;
              });
            if (!fits) return yield* new SheetDoesNotFit();

            const saved = yield* rowsOf(
              Schema.Unknown,
              sql`
              INSERT INTO sheets
                (workspace_id, exam_id, class_id, student_id, readings, photo_path)
              VALUES (${workspace.id}, ${examId}, ${student.classId}, ${studentId}, ${encoded},
                ${photoPath})
              ON CONFLICT (workspace_id, exam_id, student_id) DO NOTHING
              RETURNING student_id`,
            );
            if (saved.length === 0) return SaveResult.AlreadyScanned();

            yield* run(sql`
              DELETE FROM absences
              WHERE workspace_id = ${workspace.id} AND exam_id = ${examId}
                AND student_id = ${studentId}`);
            return SaveResult.Saved();
          }).pipe(transactionsOn(sql));
        }),
      };
    }),
  );
}
