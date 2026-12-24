import * as Schema from "effect/Schema";

import { Answer, ClassId, OptionIndex, QuestionVersionId, StudentCode } from "../analysis/index.ts";

export const ExamId = Schema.NonEmptyString.pipe(Schema.brand("ExamId"));
export type ExamId = typeof ExamId.Type;

export const StudentId = Schema.NonEmptyString.pipe(Schema.brand("StudentId"));
export type StudentId = typeof StudentId.Type;

/** The student's number in the class, as written on the sheet. */
export const AttendanceNumber = Schema.Int.check(Schema.isGreaterThanOrEqualTo(1)).pipe(
  Schema.brand("AttendanceNumber"),
);
export type AttendanceNumber = typeof AttendanceNumber.Type;

/**
 * What teachers and, later, the server call a student. It is never stored, so it cannot disagree
 * with the class and the number. The number has no hyphen, so two students never share a code.
 */
export const studentCode = (className: string, number: AttendanceNumber) =>
  StudentCode.make(`${className}-${number}`);

export interface ClassRef {
  readonly id: ClassId;
  readonly name: string;
}

export interface Student {
  readonly id: StudentId;
  readonly number: AttendanceNumber;
  /** Never leaves the phone. */
  readonly name: string;
  readonly code: StudentCode;
}

/** `correctOption` is `null` until the teacher enters it. */
export const KeyQuestion = Schema.Struct({
  version: QuestionVersionId,
  optionCount: Schema.Int.check(Schema.isGreaterThanOrEqualTo(2)),
  correctOption: Schema.NullOr(OptionIndex),
});
export type KeyQuestion = typeof KeyQuestion.Type;

/**
 * Where the answers are on the exam's sheets. The scanner owns the content, and the version says
 * which shape it has.
 */
export const SavedLayout = Schema.Struct({ version: Schema.Int, content: Schema.Json });
export type SavedLayout = typeof SavedLayout.Type;

/**
 * What the scanner read for one question. A doubt stays on record after the teacher resolves it. A
 * resolution of `Blank` means that the answer counts as wrong.
 */
export const Reading = Schema.Union([
  ...Answer.members,
  Schema.TaggedStruct("Doubt", {
    reason: Schema.Literals(["TwoMarks", "Faint", "Unclear"]),
    resolution: Schema.NullOr(Answer),
  }),
]).pipe(Schema.toTaggedUnion("_tag"));
export type Reading = typeof Reading.Type;

/** `null` while a doubt is open. The caller decides what an open doubt means. */
export const answerFrom = (reading: Reading): Answer | null =>
  Reading.match(reading, {
    Chosen: (answer) => answer,
    Blank: (answer) => answer,
    Doubt: ({ resolution }) => resolution,
  });
