import * as Effect from "effect/Effect";
import * as Random from "effect/Random";
import * as Reactivity from "effect/reactivity/Reactivity";

import { OptionIndex } from "../analysis/index.ts";
import { CLASSES, EXAM_LIST, examKey, storageRuntime } from "../storage/atoms.ts";
import { Classes } from "../storage/Classes.ts";
import { Exams, type SavedExam } from "../storage/Exams.ts";
import type { Reading } from "../storage/model.ts";
import { Sheets } from "../storage/Sheets.ts";

const FIRST_NAMES = [
  "Adi",
  "Bima",
  "Citra",
  "Dewi",
  "Eka",
  "Fajar",
  "Gita",
  "Hadi",
  "Indah",
  "Joko",
];
const LAST_NAMES = ["Contoh", "Sampel", "Misal", "Uji"];
const MADE_UP_NAMES = LAST_NAMES.flatMap((last) => FIRST_NAMES.map((first) => `${first} ${last}`));

/** Uses classes that an earlier fill made, or makes them. */
const madeUpClasses = Effect.gen(function* () {
  const classes = yield* Classes;
  const existing = yield* classes.list;
  return yield* Effect.forEach(["Contoh A", "Contoh B"], (name) => {
    const found = existing.find((other) => other.name === name);
    return found
      ? Effect.succeed(found.id)
      : classes.create({ name, studentNames: MADE_UP_NAMES.slice(0, 32) });
  });
});

const madeUpReading = Effect.fnUntraced(function* ({
  chance,
  correct,
  optionCount,
}: {
  readonly chance: number;
  readonly correct: number;
  readonly optionCount: number;
}) {
  const luck = yield* Random.next;
  if (luck < 0.003) {
    return { _tag: "Doubt", reason: "TwoMarks", resolution: null } satisfies Reading;
  }
  if (luck > 0.985) return { _tag: "Blank" } satisfies Reading;
  const isCorrect = (yield* Random.next) < chance;
  // The first wrong option attracts more students than the others, as real ones do.
  const step = (yield* Random.next) < 0.5 ? 1 : yield* Random.nextIntBetween(1, optionCount - 1);
  const option = isCorrect ? correct : (correct + step) % optionCount;
  return { _tag: "Chosen", option: OptionIndex.make(option) } satisfies Reading;
});

/**
 * Stands in for scanning in a development build. Each student has a strength and each question a
 * difficulty, so the analysis has something to find. Two students stay without a sheet.
 */
export const fillExamAtom = storageRuntime.fn((exam: SavedExam) =>
  Effect.gen(function* () {
    const exams = yield* Exams;
    const sheets = yield* Sheets;
    if (exam.classes.length === 0) {
      yield* Effect.forEach(yield* madeUpClasses, (classId) =>
        exams.setClass({ examId: exam.id, classId, sitsExam: true }),
      );
    }
    const difficulties = yield* Effect.forEach(exam.questions, () =>
      Random.nextBetween(-0.35, 0.35),
    );
    const students = yield* exams.students(exam.id);
    yield* Effect.forEach(
      students.slice(0, -2),
      Effect.fnUntraced(function* ({ id: studentId }) {
        const strength = yield* Random.nextBetween(0.3, 0.9);
        const readings = yield* Effect.forEach(
          exam.questions,
          ({ correctOption, optionCount }, position) =>
            madeUpReading({
              chance: strength + (difficulties[position] ?? 0),
              correct: correctOption ?? position % optionCount,
              optionCount,
            }),
        );
        yield* sheets.save({ examId: exam.id, studentId, readings, photoPath: "made-up.jpg" });
      }),
      { discard: true },
    );
  }).pipe(Reactivity.mutation([EXAM_LIST, CLASSES, examKey(exam.id)])),
);
