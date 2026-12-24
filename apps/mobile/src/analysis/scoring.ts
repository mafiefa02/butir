import * as Predicate from "effect/Predicate";
import * as Result from "effect/Result";
import * as Schema from "effect/Schema";

import { type Answer, type AnswerKey, Exam, type Question, type StudentCode } from "./model.ts";

export const isCorrect = (question: Question, answer: Answer | undefined) =>
  Predicate.isTagged(answer, "Chosen") && answer.option === question.correctOption;

/** The number of correct answers of each student, in the order of the exam. */
export const scoreExam = ({ key, students }: Exam) =>
  students.map(({ student, classId, answers }) => ({
    student,
    classId,
    score: key.filter((question, position) => isCorrect(question, answers[position])).length,
  }));

/** The new key is for other questions, or for other numbers of options. */
export class KeyDoesNotFitExam extends Schema.TaggedError<KeyDoesNotFitExam>()(
  "KeyDoesNotFitExam",
  {},
) {}

interface ScoreChange {
  readonly student: StudentCode;
  readonly before: number;
  readonly after: number;
}

/**
 * Returns the exam with the new key, so that the analysis is also redone from
 * the answers and nothing from the old key can be left behind.
 */
export const changeKey = (exam: Exam, newKey: AnswerKey) => {
  const fits =
    newKey.length === exam.key.length &&
    newKey.every(({ version, optionCount }, position) => {
      const old = exam.key[position];
      return old?.version === version && old.optionCount === optionCount;
    });
  if (!fits) return Result.fail(new KeyDoesNotFitExam());

  const corrected = Exam.make({ key: newKey, students: exam.students });
  const before = new Map(scoreExam(exam).map(({ student, score }) => [student, score]));
  const scores = scoreExam(corrected);
  const changes = scores.flatMap(({ student, score: after }): ReadonlyArray<ScoreChange> => {
    const old = before.get(student);
    return old === undefined || old === after ? [] : [{ student, before: old, after }];
  });
  return Result.succeed({ exam: corrected, scores, changes });
};
