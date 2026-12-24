import * as Predicate from "effect/Predicate";

import type { Difficulty } from "./difficulty.ts";
import type { Discrimination } from "./discrimination.ts";
import type { Measured } from "./measured.ts";
import type { OptionIndex } from "./model.ts";
import { ENOUGH_PARTICIPANTS } from "./status.ts";

const RARELY_CHOSEN_SHARE = 0.05;
const ENOUGH_CHOOSERS = 10;

export interface OptionStatistics {
  readonly option: OptionIndex;
  readonly isKey: boolean;
  readonly count: number;
  readonly share: number;
  /**
   * The average exam score of the students who chose this option. If one student
   * chose it, this is that student's score, so treat it as per-student data.
   */
  readonly averageScore: Measured<number>;
}

/** Carries no scores, because findings may be sent to AI. */
export type Finding =
  | { readonly _tag: "NegativeDiscrimination" }
  | { readonly _tag: "DistractorRarelyChosen"; readonly option: OptionIndex }
  | { readonly _tag: "DistractorChosenByStrongerStudents"; readonly option: OptionIndex }
  | { readonly _tag: "Hard" }
  | { readonly _tag: "Easy" };

interface FindingFacts {
  readonly participants: number;
  readonly difficulty: Difficulty;
  readonly discrimination: Measured<Discrimination>;
  readonly options: ReadonlyArray<OptionStatistics>;
}

const averageIsHigher = (one: Measured<number>, other: Measured<number> | undefined) =>
  Predicate.isTagged(one, "Measured") &&
  Predicate.isTagged(other, "Measured") &&
  one.value > other.value;

export const findingsFor = (facts: FindingFacts): ReadonlyArray<Finding> => {
  const { participants, difficulty, discrimination, options } = facts;
  const findings: Array<Finding> = [];
  if (Predicate.isTagged(discrimination, "Measured") && discrimination.value.correlation < 0) {
    findings.push({ _tag: "NegativeDiscrimination" });
  }
  const keyAverage = options.find(({ isKey }) => isKey)?.averageScore;
  for (const { option, isKey, count, share, averageScore } of options) {
    if (isKey) continue;
    if (
      share < RARELY_CHOSEN_SHARE &&
      participants >= ENOUGH_PARTICIPANTS &&
      difficulty.level !== "Easy"
    ) {
      findings.push({ _tag: "DistractorRarelyChosen", option });
    }
    if (count >= ENOUGH_CHOOSERS && averageIsHigher(averageScore, keyAverage)) {
      findings.push({ _tag: "DistractorChosenByStrongerStudents", option });
    }
  }
  if (difficulty.level !== "Medium") findings.push({ _tag: difficulty.level });
  return findings;
};
