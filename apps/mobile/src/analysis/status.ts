import * as Predicate from "effect/Predicate";

import type { Difficulty } from "./difficulty.ts";
import type { Discrimination } from "./discrimination.ts";
import type { Measured } from "./measured.ts";

/** From this size on, a status is a judgement instead of an early indication. */
export const ENOUGH_PARTICIPANTS = 100;
const GOOD_DISCRIMINATION = 0.2;
const MASTERY_SHARE = 0.9;

export type QuestionStatus =
  | { readonly _tag: "CannotBeJudged" }
  | { readonly _tag: "CheckKey" }
  /** Fine only if the question is meant to check mastery, which the teacher decides. */
  | { readonly _tag: "UseForMastery" }
  | { readonly _tag: "EarlyIndication"; readonly verdict: "LooksGood" | "NeedsChecking" }
  | { readonly _tag: "Use" }
  | { readonly _tag: "Revise"; readonly offerDiscard: boolean };

export interface StatusFacts {
  readonly participants: number;
  readonly difficulty: Difficulty;
  readonly discrimination: Measured<Discrimination>;
  /** The status of the version that this one replaced, or `undefined` for a first version. */
  readonly replacedStatus: QuestionStatus["_tag"] | undefined;
}

const discriminatesWell = ({ discrimination }: StatusFacts) =>
  Predicate.isTagged(discrimination, "Measured") &&
  discrimination.value.correlation >= GOOD_DISCRIMINATION;

const isAboveZeroForSure = ({ discrimination }: StatusFacts) => {
  if (Predicate.isTagged(discrimination, "NotMeasurable")) return false;
  const { correlation, range } = discrimination.value;
  // Only a perfect correlation has no range, and its lower end tends to the
  // correlation itself.
  return (Predicate.isTagged(range, "Measured") ? range.value.lower : correlation) > 0;
};

interface StatusRule {
  readonly matches: (facts: StatusFacts) => boolean;
  readonly status: (facts: StatusFacts) => QuestionStatus;
}

/** The first rule that matches decides, so the order is part of the rules. */
const RULES: ReadonlyArray<StatusRule> = [
  {
    matches: ({ discrimination }) => Predicate.isTagged(discrimination, "NotMeasurable"),
    status: () => ({ _tag: "CannotBeJudged" }),
  },
  {
    matches: ({ discrimination }) =>
      Predicate.isTagged(discrimination, "Measured") && discrimination.value.correlation < 0,
    status: () => ({ _tag: "CheckKey" }),
  },
  {
    matches: ({ difficulty }) => difficulty.correctShare > MASTERY_SHARE,
    status: () => ({ _tag: "UseForMastery" }),
  },
  {
    matches: ({ participants }) => participants < ENOUGH_PARTICIPANTS,
    status: (facts) => ({
      _tag: "EarlyIndication",
      verdict: discriminatesWell(facts) ? "LooksGood" : "NeedsChecking",
    }),
  },
  {
    matches: (facts) => discriminatesWell(facts) && isAboveZeroForSure(facts),
    status: () => ({ _tag: "Use" }),
  },
];

const OTHERWISE: StatusRule["status"] = ({ replacedStatus }) => ({
  _tag: "Revise",
  offerDiscard: replacedStatus === "Revise",
});

export const questionStatus = (facts: StatusFacts) =>
  (RULES.find(({ matches }) => matches(facts))?.status ?? OTHERWISE)(facts);
