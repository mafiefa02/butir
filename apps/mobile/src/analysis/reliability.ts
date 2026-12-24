import { type Measured, measured, notMeasurable, withoutNoise } from "./measured.ts";

/**
 * Cronbach's alpha, in its KR-20 form for questions that are right or wrong.
 *
 * Unlike discrimination, this is not corrected for class averages: it describes
 * the scores of everyone who took the exam.
 */
export const reliabilityOf = (exam: {
  readonly totals: ReadonlyArray<number>;
  /** For each question, how many students were correct. */
  readonly correctCounts: ReadonlyArray<number>;
}): Measured<number> => {
  const students = exam.totals.length;
  const questions = exam.correctCounts.length;
  if (students < 2) return notMeasurable("TooFewStudents");
  if (questions < 2) return notMeasurable("SingleQuestion");

  // Both variances are multiplied by students², which cancels in the division
  // and keeps the sums in whole numbers.
  const sum = exam.totals.reduce((acc, total) => acc + total, 0);
  const totalVariance =
    students * exam.totals.reduce((acc, total) => acc + total ** 2, 0) - sum ** 2;
  if (totalVariance === 0) return notMeasurable("SameTotalScore");
  const questionVariance = exam.correctCounts.reduce(
    (acc, correct) => acc + correct * (students - correct),
    0,
  );
  return measured(
    withoutNoise((questions / (questions - 1)) * (1 - questionVariance / totalVariance)),
  );
};
