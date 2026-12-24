import { SqliteClient } from "@effect/sql-sqlite-node";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Schema from "effect/Schema";

import { OptionIndex } from "../analysis/index.ts";
import { Classes } from "./Classes.ts";
import { Exams } from "./Exams.ts";
import { AttendanceNumber, type Reading } from "./model.ts";
import { PhotoFailure, PhotoFiles } from "./PhotoFiles.ts";
import { repositoriesLayer } from "./repositories.ts";

/** A real SQLite database in memory, new for each test. */
export const databaseLayer = SqliteClient.layer({ filename: ":memory:" });

/** Stands in for the phone's files. `stored` holds the path of each photo that exists. */
export const photoFilesLayer = (stored: Set<string>) => {
  let kept = 0;
  return Layer.succeed(
    PhotoFiles,
    PhotoFiles.of({
      keep: Effect.fnUntraced(function* (examId) {
        kept += 1;
        const path = `${examId}/${kept}.jpg`;
        stored.add(path);
        return yield* Effect.succeed(path);
      }),
      remove: Effect.fnUntraced(function* (path) {
        yield* Effect.sync(() => stored.delete(path));
      }),
      removeExam: Effect.fnUntraced(function* (examId) {
        yield* Effect.sync(() => {
          for (const path of stored) if (path.startsWith(`${examId}/`)) stored.delete(path);
        });
      }),
    }),
  );
};

/** A phone that refuses to delete a file. */
export const lockedPhotoFilesLayer = Layer.succeed(
  PhotoFiles,
  PhotoFiles.of({
    keep: () => new PhotoFailure({ cause: "locked" }),
    remove: () => new PhotoFailure({ cause: "locked" }),
    removeExam: () => new PhotoFailure({ cause: "locked" }),
  }),
);

export const storageWith = (photoFiles: Layer.Layer<PhotoFiles>) =>
  repositoriesLayer.pipe(Layer.provideMerge(photoFiles), Layer.provideMerge(databaseLayer));

export const storageLayer = storageWith(photoFilesLayer(new Set()));

const LETTERS = "ABCDEFGH";

/** `readings("AC-?")` is A, C, a blank and an open doubt. */
export const readings = (letters: string): ReadonlyArray<Reading> =>
  letters.split("").map((letter): Reading => {
    if (letter === "-") return { _tag: "Blank" };
    if (letter === "?") return { _tag: "Doubt", reason: "TwoMarks", resolution: null };
    return { _tag: "Chosen", option: OptionIndex.make(LETTERS.indexOf(letter)) };
  });

export const options = (letters: string) =>
  letters.split("").map((letter) => OptionIndex.make(LETTERS.indexOf(letter)));

export const attendanceNumber = Schema.decodeSync(AttendanceNumber);

/** An exam with four options for each question, and one class called 8A that sits it. */
export const makeExam = Effect.fnUntraced(function* (setup: {
  readonly questionCount: number;
  readonly names: ReadonlyArray<string>;
}) {
  const exams = yield* Exams;
  const classes = yield* Classes;
  const examId = yield* exams.create({
    name: "Science",
    questionCount: setup.questionCount,
    optionCount: 4,
  });
  const classId = yield* classes.create({ name: "8A", studentNames: setup.names });
  yield* exams.setClass({ examId, classId, sitsExam: true });
  const students = yield* exams.students(examId);
  return { examId, classId, studentIds: students.map(({ id }) => id) };
});
