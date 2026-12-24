import { expect, it } from "@effect/vitest";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Schema from "effect/Schema";
import * as SqlClient from "effect/sql/SqlClient";

import { Classes, ClassNameTaken, NumberTaken } from "./Classes.ts";
import {
  ClassHasSheets,
  ExamHasSheets,
  ExamNotFound,
  Exams,
  KeyDoesNotFit,
  LayoutDoesNotFit,
  StudentHasSheet,
} from "./Exams.ts";
import { PhotoFiles } from "./PhotoFiles.ts";
import { SaveResult, SheetDoesNotFit, Sheets, StudentNotInExam } from "./Sheets.ts";
import { StorageFailure } from "./statements.ts";
import {
  attendanceNumber,
  databaseLayer,
  lockedPhotoFilesLayer,
  makeExam,
  options,
  photoFilesLayer,
  readings,
  storageLayer,
  storageWith,
} from "./testStorage.ts";
import { Workspace } from "./Workspace.ts";

const only = <A>(items: ReadonlyArray<A>) => {
  const [first] = items;
  if (first === undefined) throw new Error("Expected at least one item");
  return first;
};

const photoPath = "/photos/sheet.jpg";

const countRows = Effect.fnUntraced(function* (table: string) {
  const sql = yield* SqlClient.SqlClient;
  const rows = yield* sql`SELECT count(*) AS count FROM ${sql(table)}`;
  return yield* Schema.decodeUnknownEffect(Schema.Struct({ count: Schema.Int }))(rows[0]);
});

it.effect("migrates an empty database once, and keeps its one workspace", () =>
  Effect.gen(function* () {
    const open = Effect.map(Workspace, ({ id }) => id).pipe(
      // Without this, both starts would share the first layer.
      Effect.provide(Workspace.layer, { local: true }),
    );
    const first = yield* open;
    const second = yield* open;
    expect(second).toBe(first);
    expect(yield* countRows("workspaces")).toEqual({ count: 1 });
    expect(yield* countRows("effect_sql_migrations")).toEqual({ count: 1 });
  }).pipe(Effect.provide(databaseLayer)),
);

it.effect("counts a sheet once, and keeps the first one", () =>
  Effect.gen(function* () {
    const sheets = yield* Sheets;
    const { examId, studentIds } = yield* makeExam({ questionCount: 2, names: ["Ani Contoh"] });
    const studentId = only(studentIds);

    const first = yield* sheets.save({ examId, studentId, readings: readings("AB"), photoPath });
    const second = yield* sheets.save({ examId, studentId, readings: readings("CC"), photoPath });

    expect(first).toEqual(SaveResult.Saved());
    expect(second).toEqual(SaveResult.AlreadyScanned());
    expect(yield* sheets.forExam(examId)).toEqual([
      { studentId, readings: readings("AB"), photoPath },
    ]);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("refuses a second sheet in the database itself", () =>
  Effect.gen(function* () {
    const sql = yield* SqlClient.SqlClient;
    const sheets = yield* Sheets;
    const { examId, studentIds } = yield* makeExam({ questionCount: 1, names: ["Ani Contoh"] });
    yield* sheets.save({
      examId,
      studentId: only(studentIds),
      readings: readings("A"),
      photoPath,
    });
    const error = yield* Effect.flip(sql`
      INSERT INTO sheets (workspace_id, exam_id, class_id, student_id, readings, photo_path)
      SELECT workspace_id, exam_id, class_id, student_id, '[]', 'other.jpg' FROM sheets`);
    expect(error.reason.cause).toMatchObject({
      message: expect.stringContaining("UNIQUE constraint failed: sheets"),
    });
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("rejects a sheet that does not fit the exam or the student", () =>
  Effect.gen(function* () {
    const sheets = yield* Sheets;
    const classes = yield* Classes;
    const { examId, studentIds } = yield* makeExam({ questionCount: 2, names: ["Ani Contoh"] });
    const studentId = only(studentIds);
    const save = (letters: string) =>
      Effect.flip(sheets.save({ examId, studentId, readings: readings(letters), photoPath }));
    expect(yield* save("A")).toBeInstanceOf(SheetDoesNotFit);
    // The questions have four options, so there is no E.
    expect(yield* save("AE")).toBeInstanceOf(SheetDoesNotFit);

    const otherClass = yield* classes.create({ name: "8B", studentNames: ["Budi Contoh"] });
    const outsider = only((yield* classes.get(otherClass)).students).id;
    expect(
      yield* Effect.flip(
        sheets.save({ examId, studentId: outsider, readings: readings("AB"), photoPath }),
      ),
    ).toBeInstanceOf(StudentNotInExam);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("hides everything in one workspace from another", () =>
  Effect.gen(function* () {
    const { examId, classId, studentIds } = yield* makeExam({
      questionCount: 1,
      names: ["Ani Contoh"],
    });
    const studentId = only(studentIds);
    const sql = yield* SqlClient.SqlClient;
    yield* sql`INSERT INTO workspaces (id) VALUES ('other')`;
    const otherId = yield* Schema.decodeEffect(Workspace.Id)("other");
    const otherWorkspace = Layer.mergeAll(Exams.layer, Classes.layer, Sheets.layer).pipe(
      Layer.provide(Layer.succeed(Workspace, Workspace.of({ id: otherId }))),
    );

    yield* Effect.gen(function* () {
      const exams = yield* Exams;
      const classes = yield* Classes;
      const sheets = yield* Sheets;
      expect(yield* exams.list).toEqual([]);
      expect(yield* classes.list).toEqual([]);
      expect(yield* exams.students(examId)).toEqual([]);
      expect(yield* Effect.flip(exams.get(examId))).toBeInstanceOf(ExamNotFound);
      expect(
        yield* Effect.flip(sheets.save({ examId, studentId, readings: readings("A"), photoPath })),
      ).toBeInstanceOf(StudentNotInExam);
      // The database refuses to join the two workspaces, even with the right ids.
      expect(
        yield* Effect.flip(exams.setClass({ examId, classId, sitsExam: true })),
      ).toBeInstanceOf(StorageFailure);
      yield* exams.remove(examId);
      yield* classes.remove(classId);
      yield* classes.removeStudent(studentId);
      // The same class name is free in each workspace.
      yield* classes.create({ name: "8A", studentNames: [] });
    }).pipe(Effect.provide(otherWorkspace, { local: true }));

    const exams = yield* Exams;
    expect(yield* exams.students(examId)).toHaveLength(1);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("takes a student who sits the exam late off the absent list", () =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const sheets = yield* Sheets;
    const { examId, studentIds } = yield* makeExam({ questionCount: 1, names: ["Ani Contoh"] });
    const studentId = only(studentIds);
    const isAbsent = Effect.map(exams.students(examId), (students) => only(students).absent);

    yield* exams.setAbsent({ examId, studentId, absent: true });
    expect(yield* isAbsent).toBe(true);
    yield* sheets.save({ examId, studentId, readings: readings("A"), photoPath });
    expect(yield* isAbsent).toBe(false);
    expect(yield* Effect.flip(exams.setAbsent({ examId, studentId, absent: true }))).toBeInstanceOf(
      StudentHasSheet,
    );
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("keeps a class on the exam while it has sheets", () =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const sheets = yield* Sheets;
    const { examId, classId, studentIds } = yield* makeExam({
      questionCount: 1,
      names: ["Ani Contoh"],
    });
    const takeOff = exams.setClass({ examId, classId, sitsExam: false });
    yield* sheets.save({
      examId,
      studentId: only(studentIds),
      readings: readings("A"),
      photoPath,
    });
    expect(yield* Effect.flip(takeOff)).toBeInstanceOf(ClassHasSheets);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("deletes the sheets with their exam, class or student", () =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const classes = yield* Classes;
    const sheets = yield* Sheets;
    const { examId, classId, studentIds } = yield* makeExam({
      questionCount: 1,
      names: ["Ani Contoh", "Budi Contoh"],
    });
    yield* Effect.forEach(studentIds, (studentId) =>
      sheets.save({ examId, studentId, readings: readings("A"), photoPath }),
    );

    yield* classes.removeStudent(only(studentIds));
    expect(yield* countRows("sheets")).toEqual({ count: 1 });
    yield* classes.remove(classId);
    expect(yield* countRows("sheets")).toEqual({ count: 0 });
    expect((yield* exams.get(examId)).classes).toEqual([]);

    const again = yield* makeExam({ questionCount: 1, names: ["Citra Contoh"] });
    yield* sheets.save({
      examId: again.examId,
      studentId: only(again.studentIds),
      readings: readings("A"),
      photoPath,
    });
    yield* exams.remove(again.examId);
    expect(yield* countRows("sheets")).toEqual({ count: 0 });
    expect((yield* classes.get(again.classId)).students).toHaveLength(1);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("numbers students in order, and never gives two the same number", () =>
  Effect.gen(function* () {
    const classes = yield* Classes;
    const id = yield* classes.create({
      name: "8A",
      studentNames: ["Ani Contoh", "Budi Contoh"],
    });
    const [ani, budi] = (yield* classes.get(id)).students;
    if (!ani || !budi) throw new Error("Expected two students");

    const taken = yield* Effect.flip(
      classes.updateStudent({ id: budi.id, number: ani.number, name: budi.name }),
    );
    expect(taken).toEqual(new NumberTaken({ studentName: "Ani Contoh" }));

    yield* classes.updateStudent({ id: budi.id, number: attendanceNumber(7), name: "Budi C." });
    yield* classes.addStudents(id, ["Citra Contoh"]);
    expect((yield* classes.get(id)).students.map(({ code, name }) => [code, name])).toEqual([
      ["8A-1", "Ani Contoh"],
      ["8A-7", "Budi C."],
      ["8A-8", "Citra Contoh"],
    ]);
    expect(
      yield* Effect.flip(classes.create({ name: "8a", studentNames: ["Dewi Contoh"] })),
    ).toBeInstanceOf(ClassNameTaken);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("saves a key that is not complete, and refuses one that does not fit", () =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const { examId } = yield* makeExam({ questionCount: 3, names: [] });
    const [a, b] = options("AB");
    yield* exams.saveKey(examId, [a ?? null, null, b ?? null]);
    const { questions } = yield* exams.get(examId);
    expect(questions.map(({ correctOption }) => correctOption)).toEqual([0, null, 1]);

    expect(yield* Effect.flip(exams.saveKey(examId, options("AB")))).toBeInstanceOf(KeyDoesNotFit);
    expect(yield* Effect.flip(exams.saveKey(examId, options("ABE")))).toBeInstanceOf(KeyDoesNotFit);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("returns the saved layout as it was", () =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const { examId } = yield* makeExam({ questionCount: 1, names: [] });
    expect((yield* exams.get(examId)).layout).toBeNull();
    const layout = { version: 1, content: { questions: [{ x: 0.5 }] } };
    yield* exams.saveLayout({ examId, layout, optionCounts: [4], resizeExam: false });
    expect((yield* exams.get(examId)).layout).toEqual(layout);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("changes the exam's numbers to those of the layout only when the teacher says so", () =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const { examId } = yield* makeExam({ questionCount: 3, names: [] });
    yield* exams.saveKey(examId, options("ADB"));
    const resizeTo = (optionCounts: ReadonlyArray<number>, resizeExam: boolean) =>
      exams.saveLayout({ examId, layout: { version: 1, content: {} }, optionCounts, resizeExam });

    expect(yield* Effect.flip(resizeTo([3, 3], false))).toBeInstanceOf(LayoutDoesNotFit);
    expect((yield* exams.get(examId)).layout).toBeNull();

    const keyOf = Effect.map(exams.get(examId), ({ questions }) =>
      questions.map(({ optionCount, correctOption }) => [optionCount, correctOption]),
    );
    // D no longer exists, and neither does the third question.
    yield* resizeTo([3, 3], true);
    expect(yield* keyOf).toEqual([
      [3, 0],
      [3, null],
    ]);
    yield* resizeTo([5, 5, 5], true);
    expect(yield* keyOf).toEqual([
      [5, 0],
      [5, null],
      [5, null],
    ]);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("keeps the exam's numbers once a sheet was read with them", () =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const sheets = yield* Sheets;
    const { examId, studentIds } = yield* makeExam({ questionCount: 1, names: ["Ani Contoh"] });
    yield* sheets.save({
      examId,
      studentId: only(studentIds),
      readings: readings("A"),
      photoPath,
    });
    const layout = { version: 1, content: {} };
    const save = (optionCounts: ReadonlyArray<number>) =>
      exams.saveLayout({ examId, layout, optionCounts, resizeExam: true });

    expect(yield* Effect.flip(save([4, 4]))).toBeInstanceOf(ExamHasSheets);
    expect((yield* exams.get(examId)).questions).toHaveLength(1);
    // A retake with the same numbers is fine.
    yield* save([4]);
    expect((yield* exams.get(examId)).layout).toEqual(layout);
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("deletes an exam's photos with it, and no others", () => {
  const stored = new Set<string>();
  return Effect.gen(function* () {
    const exams = yield* Exams;
    const photos = yield* PhotoFiles;
    const exam = { name: "Science", questionCount: 1, optionCount: 4 };
    const deleted = yield* exams.create(exam);
    const kept = yield* exams.create(exam);
    yield* photos.keep(deleted, photoPath);
    const other = yield* photos.keep(kept, photoPath);

    yield* exams.remove(deleted);
    expect([...stored]).toEqual([other]);
  }).pipe(Effect.provide(storageWith(photoFilesLayer(stored))));
});

it.effect("keeps the exam when its photos cannot be deleted, so the teacher can try again", () =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const { examId } = yield* makeExam({ questionCount: 1, names: [] });
    expect(yield* Effect.flip(exams.remove(examId))).toBeInstanceOf(StorageFailure);
    expect((yield* exams.get(examId)).id).toBe(examId);
  }).pipe(Effect.provide(storageWith(lockedPhotoFilesLayer))),
);
