type NotMeasurableReason =
  | "TooFewStudents"
  | "SingleQuestion"
  /** Inside each class, all students got the same score on this question. */
  | "SameQuestionScore"
  /** Inside each class, all students got the same total on the other questions. */
  | "SameRestScore"
  | "SameTotalScore"
  /** A correlation of exactly 1 or -1 leaves nothing to estimate its uncertainty from. */
  | "PerfectCorrelation"
  | "NobodyChoseIt";

/** A number, or the reason there is none. It is never `NaN` and never a stand-in 0. */
export type Measured<A> =
  | { readonly _tag: "Measured"; readonly value: A }
  | { readonly _tag: "NotMeasurable"; readonly reason: NotMeasurableReason };

export const measured = <A>(value: A): Measured<A> => ({ _tag: "Measured", value });

export const notMeasurable = (reason: NotMeasurableReason): Measured<never> => ({
  _tag: "NotMeasurable",
  reason,
});

/**
 * Removes floating-point noise, which could otherwise turn a true 0 into a
 * negative number, or a true 0.2 into slightly less, and change a status.
 */
export const withoutNoise = (value: number) => Math.round(value * 1e12) / 1e12 + 0;
