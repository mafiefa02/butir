import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Atom from "effect/reactivity/Atom";
import * as Reactivity from "effect/reactivity/Reactivity";

import type { ClassId, OptionIndex } from "../analysis/index.ts";
import { examResults } from "../exams/results.ts";
import { Classes } from "./Classes.ts";
import { Exams } from "./Exams.ts";
import { expoPhotoFilesLayer } from "./expoPhotoFiles.ts";
import { expoSqliteLayer } from "./expoSqliteClient.ts";
import type { AttendanceNumber, ExamId, StudentId } from "./model.ts";
import { repositoriesLayer } from "./repositories.ts";
import { Sheets } from "./Sheets.ts";

export const storageRuntime = Atom.runtime(
  repositoriesLayer.pipe(
    Layer.provideMerge(expoPhotoFilesLayer),
    Layer.provide(expoSqliteLayer("butir.db")),
  ),
);

// What a change makes stale. A class is part of every exam that it sits.
export const EXAM_LIST = "exams";
export const CLASSES = "classes";
export const examKey = (id: ExamId) => `exam:${id}`;

export const examsAtom = storageRuntime
  .atom(Effect.flatMap(Exams, (exams) => exams.list))
  .pipe(Atom.withReactivity([EXAM_LIST, CLASSES]));

/** The exam with every score, computed again after each change. */
export const examResultsAtom = Atom.family((id: ExamId) =>
  storageRuntime
    .atom(
      Effect.gen(function* () {
        const exams = yield* Exams;
        const sheets = yield* Sheets;
        return examResults({
          exam: yield* exams.get(id),
          students: yield* exams.students(id),
          sheets: yield* sheets.forExam(id),
        });
      }),
    )
    .pipe(Atom.withReactivity([examKey(id), CLASSES])),
);

export const classesAtom = storageRuntime
  .atom(Effect.flatMap(Classes, (classes) => classes.list))
  .pipe(Atom.withReactivity([CLASSES]));

export const classAtom = Atom.family((id: ClassId) =>
  storageRuntime
    .atom(Effect.flatMap(Classes, (classes) => classes.get(id)))
    .pipe(Atom.withReactivity([CLASSES])),
);

export const createExamAtom = storageRuntime.fn(
  (exam: { readonly name: string; readonly questionCount: number; readonly optionCount: number }) =>
    Effect.flatMap(Exams, (exams) => exams.create(exam)),
  { reactivityKeys: [EXAM_LIST] },
);

export const removeExamAtom = storageRuntime.fn(
  (id: ExamId) => Effect.flatMap(Exams, (exams) => exams.remove(id)),
  { reactivityKeys: [EXAM_LIST, CLASSES] },
);

/**
 * Every tap on the key saves, so a tap must not cancel the one before it, and closing the screen must
 * not cancel the last one.
 */
export const saveKeyAtom = storageRuntime
  .fn(
    ({
      examId,
      correctOptions,
    }: {
      readonly examId: ExamId;
      readonly correctOptions: ReadonlyArray<OptionIndex | null>;
    }) =>
      Effect.flatMap(Exams, (exams) => exams.saveKey(examId, correctOptions)).pipe(
        Reactivity.mutation([examKey(examId)]),
      ),
    { concurrent: true },
  )
  .pipe(Atom.keepAlive);

export const setExamClassAtom = storageRuntime.fn(
  (choice: { readonly examId: ExamId; readonly classId: ClassId; readonly sitsExam: boolean }) =>
    Effect.flatMap(Exams, (exams) => exams.setClass(choice)).pipe(
      Reactivity.mutation([EXAM_LIST, examKey(choice.examId)]),
    ),
);

export const setAbsentAtom = storageRuntime.fn(
  (choice: { readonly examId: ExamId; readonly studentId: StudentId; readonly absent: boolean }) =>
    Effect.flatMap(Exams, (exams) => exams.setAbsent(choice)).pipe(
      Reactivity.mutation([examKey(choice.examId)]),
    ),
);

export const createClassAtom = storageRuntime.fn(
  (newClass: { readonly name: string; readonly studentNames: ReadonlyArray<string> }) =>
    Effect.flatMap(Classes, (classes) => classes.create(newClass)),
  { reactivityKeys: [CLASSES] },
);

export const addStudentsAtom = storageRuntime.fn(
  ({ classId, names }: { readonly classId: ClassId; readonly names: ReadonlyArray<string> }) =>
    Effect.flatMap(Classes, (classes) => classes.addStudents(classId, names)),
  { reactivityKeys: [CLASSES] },
);

export const updateStudentAtom = storageRuntime.fn(
  (student: { readonly id: StudentId; readonly number: AttendanceNumber; readonly name: string }) =>
    Effect.flatMap(Classes, (classes) => classes.updateStudent(student)),
  { reactivityKeys: [CLASSES] },
);

export const removeStudentAtom = storageRuntime.fn(
  (id: StudentId) => Effect.flatMap(Classes, (classes) => classes.removeStudent(id)),
  { reactivityKeys: [CLASSES] },
);

export const removeClassAtom = storageRuntime.fn(
  (id: ClassId) => Effect.flatMap(Classes, (classes) => classes.remove(id)),
  { reactivityKeys: [CLASSES] },
);
