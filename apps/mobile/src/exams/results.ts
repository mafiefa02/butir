import * as Data from "effect/Data";
import * as Option from "effect/Option";
import * as Result from "effect/Result";
import * as Schema from "effect/Schema";

import {
  AnswerKey,
  changeKey,
  Exam,
  type KeyDoesNotFitExam,
  type OptionIndex,
  scoreExam,
  type StudentAnswers,
} from "../analysis/index.ts";
import type { ExamStudent, SavedExam } from "../storage/Exams.ts";
import { answerFrom } from "../storage/model.ts";
import type { Sheet } from "../storage/Sheets.ts";

type Outcome = Data.TaggedEnum<{
  /** `toCheck` counts the open doubts. With any, the score is provisional. */
  Scored: { readonly correct: number; readonly toCheck: number };
  /** There is no score, because the key is not complete. */
  Scanned: { readonly toCheck: number };
  NotScanned: {};
  Absent: {};
}>;
export const Outcome = Data.taggedEnum<Outcome>();

export interface StudentResult {
  readonly student: ExamStudent;
  readonly outcome: Outcome;
}

export interface ExamResults {
  readonly exam: SavedExam;
  readonly students: ReadonlyArray<StudentResult>;
  readonly keyedCount: number;
  readonly scannedCount: number;
  /** Everyone who is not marked absent. */
  readonly expectedCount: number;
  /** Open doubts on all sheets. */
  readonly toCheck: number;
  /** The mean number of correct answers. Missing without a complete key or a sheet. */
  readonly averageCorrect: Option.Option<number>;
  /** The exam for `src/analysis`. Missing while the key is not complete. */
  readonly scorable: Option.Option<Exam>;
}

const completeKey = Schema.decodeUnknownOption(AnswerKey);

/**
 * An open doubt counts as blank here, because the calculations need one answer for each question.
 * The screens must show `toCheck` beside any number that this affects.
 */
const answersOf = (sheet: Sheet): StudentAnswers["answers"] =>
  sheet.readings.map((reading) => answerFrom(reading) ?? { _tag: "Blank" });

const openDoubts = (sheet: Sheet) =>
  sheet.readings.filter((reading) => answerFrom(reading) === null).length;

export const examResults = ({
  exam,
  students,
  sheets,
}: {
  readonly exam: SavedExam;
  readonly students: ReadonlyArray<ExamStudent>;
  readonly sheets: ReadonlyArray<Sheet>;
}): ExamResults => {
  const sheetOf = new Map(sheets.map((sheet) => [sheet.studentId, sheet]));
  const scorable = Option.map(completeKey(exam.questions), (key) =>
    Exam.make({
      key,
      students: students.flatMap(({ id, code, classId }) => {
        const sheet = sheetOf.get(id);
        return sheet ? [{ student: code, classId, answers: answersOf(sheet) }] : [];
      }),
    }),
  );
  const scores = new Map(
    Option.match(scorable, {
      onNone: () => [],
      onSome: (ready) => scoreExam(ready).map(({ student, score }) => [student, score] as const),
    }),
  );

  const outcomeOf = (student: ExamStudent) => {
    const sheet = sheetOf.get(student.id);
    if (sheet === undefined) return student.absent ? Outcome.Absent() : Outcome.NotScanned();
    const correct = scores.get(student.code);
    const toCheck = openDoubts(sheet);
    return correct === undefined
      ? Outcome.Scanned({ toCheck })
      : Outcome.Scored({ correct, toCheck });
  };

  const total = [...scores.values()].reduce((sum, score) => sum + score, 0);
  return {
    exam,
    students: students.map((student) => ({ student, outcome: outcomeOf(student) })),
    keyedCount: exam.questions.filter(({ correctOption }) => correctOption !== null).length,
    scannedCount: sheets.length,
    expectedCount: students.filter(({ absent }) => !absent).length,
    toCheck: sheets.reduce((sum, sheet) => sum + openDoubts(sheet), 0),
    averageCorrect: scores.size === 0 ? Option.none() : Option.some(total / scores.size),
    scorable,
  };
};

export interface NamedScoreChange {
  readonly student: ExamStudent;
  readonly before: number;
  readonly after: number;
}

/**
 * Whose score a new key would change. There is nothing to compare while the old or the new key is
 * not complete, or before the first sheet.
 */
export const keyChangePreview = (
  { exam, students, scorable, scannedCount }: ExamResults,
  correctOptions: ReadonlyArray<OptionIndex | null>,
): Option.Option<Result.Result<ReadonlyArray<NamedScoreChange>, KeyDoesNotFitExam>> => {
  if (scannedCount === 0) return Option.none();
  const newKey = completeKey(
    exam.questions.map(({ version, optionCount }, position) => ({
      version,
      optionCount,
      correctOption: correctOptions[position] ?? null,
    })),
  );
  const studentOf = new Map(students.map(({ student }) => [student.code, student]));
  return Option.zipWith(scorable, newKey, (current, key) =>
    Result.map(changeKey(current, key), ({ changes }) =>
      changes.flatMap(({ student: code, before, after }) => {
        const student = studentOf.get(code);
        return student ? [{ student, before, after }] : [];
      }),
    ),
  );
};
