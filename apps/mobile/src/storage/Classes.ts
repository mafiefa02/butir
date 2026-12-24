import * as Context from "effect/Context";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Schema from "effect/Schema";
import * as SqlClient from "effect/sql/SqlClient";

import { ClassId } from "../analysis/index.ts";
import { AttendanceNumber, type ClassRef, type Student, studentCode, StudentId } from "./model.ts";
import { rowsOf, run, type StorageFailure, transactionsOn } from "./statements.ts";
import { Workspace } from "./Workspace.ts";

export class ClassNotFound extends Schema.TaggedError<ClassNotFound>()("ClassNotFound", {}) {}

/** Class names make up the student codes, so each one is used once. */
export class ClassNameTaken extends Schema.TaggedError<ClassNameTaken>()("ClassNameTaken", {}) {}

export class NumberTaken extends Schema.TaggedError<NumberTaken>()("NumberTaken", {
  /** The student who has the number. */
  studentName: Schema.String,
}) {}

export interface ClassSummary extends ClassRef {
  readonly studentCount: number;
  /** In all exams. Deleting the class deletes these too. */
  readonly sheetCount: number;
}

interface ClassStudent extends Student {
  readonly sheetCount: number;
}

export interface SchoolClass extends ClassRef {
  readonly students: ReadonlyArray<ClassStudent>;
}

const SummaryRow = Schema.Struct({
  id: ClassId,
  name: Schema.String,
  studentCount: Schema.Int,
  sheetCount: Schema.Int,
});

const StudentRow = Schema.Struct({
  id: StudentId,
  number: AttendanceNumber,
  name: Schema.String,
  sheetCount: Schema.Int,
});

const encodeNames = Schema.encodeSync(Schema.fromJsonString(Schema.Array(Schema.String)));

export class Classes extends Context.Service<
  Classes,
  {
    readonly list: Effect.Effect<ReadonlyArray<ClassSummary>, StorageFailure>;
    readonly get: (id: ClassId) => Effect.Effect<SchoolClass, ClassNotFound | StorageFailure>;
    /** The students get the numbers 1, 2 and so on. */
    readonly create: (newClass: {
      readonly name: string;
      readonly studentNames: ReadonlyArray<string>;
    }) => Effect.Effect<ClassId, ClassNameTaken | StorageFailure>;
    /** Numbers go on from the highest one in the class. */
    readonly addStudents: (
      id: ClassId,
      names: ReadonlyArray<string>,
    ) => Effect.Effect<void, StorageFailure>;
    readonly updateStudent: (student: {
      readonly id: StudentId;
      readonly number: AttendanceNumber;
      readonly name: string;
    }) => Effect.Effect<void, NumberTaken | StorageFailure>;
    readonly removeStudent: (id: StudentId) => Effect.Effect<void, StorageFailure>;
    readonly remove: (id: ClassId) => Effect.Effect<void, StorageFailure>;
  }
>()("@butir/mobile/storage/Classes") {
  static readonly layer = Layer.effect(
    Classes,
    Effect.gen(function* () {
      const sql = yield* SqlClient.SqlClient;
      const workspace = yield* Workspace;

      const addStudents = Effect.fn("Classes.addStudents")(function* (
        id: ClassId,
        names: ReadonlyArray<string>,
      ) {
        yield* run(sql`
          INSERT INTO students (workspace_id, class_id, number, name)
          SELECT ${workspace.id}, ${id}, names.key + 1 + (
              SELECT coalesce(max(number), 0) FROM students
              WHERE workspace_id = ${workspace.id} AND class_id = ${id}),
            names.value
          FROM json_each(${encodeNames(names)}) AS names`);
      });

      return {
        list: rowsOf(
          SummaryRow,
          sql`
            SELECT id, name,
              (SELECT count(*) FROM students
                WHERE students.workspace_id = classes.workspace_id
                  AND students.class_id = classes.id) AS "studentCount",
              (SELECT count(*) FROM sheets
                WHERE sheets.workspace_id = classes.workspace_id
                  AND sheets.class_id = classes.id) AS "sheetCount"
            FROM classes
            WHERE workspace_id = ${workspace.id}
            ORDER BY name`,
        ),

        get: Effect.fn("Classes.get")(function* (id) {
          const [found] = yield* rowsOf(
            Schema.Struct({ id: ClassId, name: Schema.String }),
            sql`SELECT id, name FROM classes WHERE workspace_id = ${workspace.id} AND id = ${id}`,
          );
          if (found === undefined) return yield* new ClassNotFound();
          const students = yield* rowsOf(
            StudentRow,
            sql`
              SELECT id, number, name,
                (SELECT count(*) FROM sheets
                  WHERE sheets.workspace_id = students.workspace_id
                    AND sheets.student_id = students.id) AS "sheetCount"
              FROM students
              WHERE workspace_id = ${workspace.id} AND class_id = ${id}
              ORDER BY number`,
          );
          return {
            ...found,
            students: students.map(({ id: studentId, number, name, sheetCount }) => ({
              id: studentId,
              number,
              name,
              code: studentCode(found.name, number),
              sheetCount,
            })),
          };
        }),

        create: Effect.fn("Classes.create")(function* ({ name, studentNames }) {
          return yield* Effect.gen(function* () {
            const [created] = yield* rowsOf(
              Schema.Struct({ id: ClassId }),
              sql`
                INSERT INTO classes (workspace_id, name) VALUES (${workspace.id}, ${name})
                ON CONFLICT (workspace_id, name) DO NOTHING
                RETURNING id`,
            );
            if (created === undefined) return yield* new ClassNameTaken();
            yield* addStudents(created.id, studentNames);
            return created.id;
          }).pipe(transactionsOn(sql));
        }),

        addStudents,

        updateStudent: Effect.fn("Classes.updateStudent")(function* ({ id, number, name }) {
          yield* Effect.gen(function* () {
            const [other] = yield* rowsOf(
              Schema.Struct({ name: Schema.String }),
              sql`
                SELECT name FROM students
                WHERE workspace_id = ${workspace.id} AND number = ${number} AND id <> ${id}
                  AND class_id = (SELECT class_id FROM students
                    WHERE workspace_id = ${workspace.id} AND id = ${id})`,
            );
            if (other) return yield* new NumberTaken({ studentName: other.name });
            return yield* run(sql`
              UPDATE students SET number = ${number}, name = ${name}
              WHERE workspace_id = ${workspace.id} AND id = ${id}`);
          }).pipe(transactionsOn(sql));
        }),

        removeStudent: Effect.fn("Classes.removeStudent")(function* (id) {
          yield* run(sql`
            DELETE FROM students WHERE workspace_id = ${workspace.id} AND id = ${id}`);
        }),

        remove: Effect.fn("Classes.remove")(function* (id) {
          yield* run(sql`
            DELETE FROM classes WHERE workspace_id = ${workspace.id} AND id = ${id}`);
        }),
      };
    }),
  );
}
