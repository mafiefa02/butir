import { expect, it } from "@effect/vitest";
import * as Effect from "effect/Effect";
import * as Option from "effect/Option";
import * as Result from "effect/Result";

import { Exams } from "../storage/Exams.ts";
import { Sheets } from "../storage/Sheets.ts";
import { makeExam, options, readings, storageLayer } from "../storage/testStorage.ts";
import { examResults, keyChangePreview } from "./results.ts";

/** Saves one sheet for each entry, in number order. `null` leaves the student without a sheet. */
const resultsFor = Effect.fnUntraced(function* (setup: {
  readonly key: string | null;
  readonly sheets: ReadonlyArray<string | null>;
  readonly absent?: number;
}) {
  const exams = yield* Exams;
  const sheets = yield* Sheets;
  const { examId, studentIds } = yield* makeExam({
    questionCount: 3,
    names: setup.sheets.map((_, position) => `Student ${position + 1}`),
  });
  if (setup.key !== null) yield* exams.saveKey(examId, options(setup.key));
  for (const [position, studentId] of studentIds.entries()) {
    const letters = setup.sheets[position];
    if (position === setup.absent) {
      yield* exams.setAbsent({ examId, studentId, absent: true });
    } else if (letters) {
      yield* sheets.save({ examId, studentId, readings: readings(letters), photoPath: "/s.jpg" });
    }
  }
  return examResults({
    exam: yield* exams.get(examId),
    students: yield* exams.students(examId),
    sheets: yield* sheets.forExam(examId),
  });
});

it.effect("marks a score with an open doubt as provisional, and gives no point for it", () =>
  Effect.gen(function* () {
    const results = yield* resultsFor({
      key: "ABC",
      sheets: ["ABC", "AB?", null, null],
      absent: 3,
    });
    expect(results.students.map(({ outcome }) => outcome)).toEqual([
      { _tag: "Scored", correct: 3, toCheck: 0 },
      { _tag: "Scored", correct: 2, toCheck: 1 },
      { _tag: "NotScanned" },
      { _tag: "Absent" },
    ]);
    expect(results).toMatchObject({ scannedCount: 2, expectedCount: 3, toCheck: 1 });
    expect(results.averageCorrect).toEqual(Option.some(2.5));
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("gives no score while the key is not complete", () =>
  Effect.gen(function* () {
    const results = yield* resultsFor({ key: null, sheets: ["AB?"] });
    expect(results.students.map(({ outcome }) => outcome)).toEqual([
      { _tag: "Scanned", toCheck: 1 },
    ]);
    expect(results.averageCorrect).toEqual(Option.none());
    expect(keyChangePreview(results, options("ABC"))).toEqual(Option.none());
  }).pipe(Effect.provide(storageLayer)),
);

it.effect("names the students whose score a new key changes", () =>
  Effect.gen(function* () {
    const results = yield* resultsFor({ key: "ABC", sheets: ["ABC", "ABD", "AB-"] });
    const preview = Option.getOrThrow(keyChangePreview(results, options("ABD")));
    expect(
      Result.getOrThrow(preview).map(({ student, before, after }) => [student.name, before, after]),
    ).toEqual([
      ["Student 1", 3, 2],
      ["Student 2", 2, 3],
    ]);
  }).pipe(Effect.provide(storageLayer)),
);
