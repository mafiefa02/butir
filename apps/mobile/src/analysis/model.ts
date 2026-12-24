import * as Predicate from "effect/Predicate";
import * as Schema from "effect/Schema";

export const StudentCode = Schema.NonEmptyString.pipe(Schema.brand("StudentCode"));
export type StudentCode = typeof StudentCode.Type;

export const ClassId = Schema.NonEmptyString.pipe(Schema.brand("ClassId"));
export type ClassId = typeof ClassId.Type;

/** One wording of one question. A revised question gets a new id. */
export const QuestionVersionId = Schema.NonEmptyString.pipe(Schema.brand("QuestionVersionId"));
export type QuestionVersionId = typeof QuestionVersionId.Type;

/** The number printed on the sheet, so it starts at 1. */
export const QuestionNumber = Schema.Int.check(Schema.isGreaterThanOrEqualTo(1)).pipe(
  Schema.brand("QuestionNumber"),
);
export type QuestionNumber = typeof QuestionNumber.Type;

/** Starts at 0, so option A is 0. */
export const OptionIndex = Schema.Int.check(Schema.isGreaterThanOrEqualTo(0)).pipe(
  Schema.brand("OptionIndex"),
);
export type OptionIndex = typeof OptionIndex.Type;

export const Question = Schema.Struct({
  version: QuestionVersionId,
  optionCount: Schema.Int.check(Schema.isGreaterThanOrEqualTo(2)),
  correctOption: OptionIndex,
}).check(
  Schema.makeFilter(
    ({ correctOption, optionCount }) =>
      correctOption < optionCount || "The correct option is not one of the options",
  ),
);
export type Question = typeof Question.Type;

/** In sheet order: the first entry is question 1. */
export const AnswerKey = Schema.NonEmptyArray(Question).check(
  Schema.makeFilter(
    (questions) =>
      new Set(questions.map(({ version }) => version)).size === questions.length ||
      "A question version appears twice",
  ),
);
export type AnswerKey = typeof AnswerKey.Type;

export const Answer = Schema.Union([
  Schema.TaggedStruct("Chosen", { option: OptionIndex }),
  Schema.TaggedStruct("Blank", {}),
]);
export type Answer = typeof Answer.Type;

export const StudentAnswers = Schema.Struct({
  student: StudentCode,
  classId: ClassId,
  /** In the same order as the answer key. */
  answers: Schema.Array(Answer),
});
export type StudentAnswers = typeof StudentAnswers.Type;

/**
 * Branded so that the only way to get one is through these checks. The
 * calculations rely on them and do not check again.
 *
 * An absent student has no entry. An entry with only blanks is a student who
 * took the exam and scored 0.
 */
export const Exam = Schema.Struct({
  key: AnswerKey,
  students: Schema.Array(StudentAnswers),
})
  .check(
    Schema.makeFilter(({ key, students }) => {
      if (new Set(students.map(({ student }) => student)).size !== students.length) {
        return "A student appears twice";
      }
      if (students.some(({ answers }) => answers.length !== key.length)) {
        return "A student does not have one answer for each question";
      }
      return (
        students.every(({ answers }) =>
          key.every(({ optionCount }, position) => {
            const answer = answers[position];
            return !Predicate.isTagged(answer, "Chosen") || answer.option < optionCount;
          }),
        ) || "An answer is not one of the options"
      );
    }),
  )
  .pipe(Schema.brand("Exam"));
export type Exam = typeof Exam.Type;
