import { type Measured, measured, notMeasurable, withoutNoise } from "./measured.ts";

/** What one student got on the question, and on all the other questions together. */
export interface ScorePair {
  readonly question: number;
  readonly rest: number;
}

export interface Discrimination {
  readonly correlation: number;
  /** The 95% range. */
  readonly range: Measured<{ readonly lower: number; readonly upper: number }>;
}

const Z_95 = 1.959963984540054;

const sumOf = (pairs: ReadonlyArray<ScorePair>, value: (pair: ScorePair) => number) =>
  pairs.reduce((sum, pair) => sum + value(pair), 0);

/**
 * Pooled within-class correlation: each score is compared with the average of
 * the student's own class, then all classes go into one correlation. A strong
 * class next to a weak class therefore adds nothing by itself.
 *
 * The range uses Fisher's z transformation. Each class average that is estimated
 * costs one degree of freedom, so with one class this is the usual `n - 3`.
 *
 * To combine classes in another way, replace this function only.
 */
export const discriminationOf = (
  classes: ReadonlyArray<ReadonlyArray<ScorePair>>,
): Measured<Discrimination> => {
  let freedom = -2;
  let questionSquares = 0;
  let restSquares = 0;
  let products = 0;
  for (const pairs of classes) {
    const n = pairs.length;
    if (n === 0) continue;
    const question = sumOf(pairs, (pair) => pair.question);
    const rest = sumOf(pairs, (pair) => pair.rest);
    // Multiplying by n first keeps the subtraction in whole numbers, so scores
    // without any spread give exactly 0.
    questionSquares += (n * sumOf(pairs, (pair) => pair.question ** 2) - question ** 2) / n;
    restSquares += (n * sumOf(pairs, (pair) => pair.rest ** 2) - rest ** 2) / n;
    products += (n * sumOf(pairs, (pair) => pair.question * pair.rest) - question * rest) / n;
    freedom += n - 1;
  }

  // With fewer students there is no range, and two students always correlate
  // perfectly, so the number alone would mislead.
  if (freedom < 1) return notMeasurable("TooFewStudents");
  if (questionSquares === 0) return notMeasurable("SameQuestionScore");
  if (restSquares === 0) return notMeasurable("SameRestScore");

  const correlation = withoutNoise(products / Math.sqrt(questionSquares * restSquares));
  if (Math.abs(correlation) >= 1) {
    return measured({
      correlation: Math.sign(correlation),
      range: notMeasurable("PerfectCorrelation"),
    });
  }
  const z = Math.atanh(correlation);
  const margin = Z_95 / Math.sqrt(freedom);
  return measured({
    correlation,
    range: measured({
      lower: withoutNoise(Math.tanh(z - margin)),
      upper: withoutNoise(Math.tanh(z + margin)),
    }),
  });
};
