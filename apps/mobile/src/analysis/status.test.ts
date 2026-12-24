import { expect, it } from "@effect/vitest";

import { difficultyOf } from "./difficulty.ts";
import { measured, notMeasurable } from "./measured.ts";
import { questionStatus, type StatusFacts } from "./status.ts";

const discrimination = (correlation: number, lower: number) =>
  measured({ correlation, range: measured({ lower, upper: 0.9 }) });

const good: StatusFacts = {
  participants: 100,
  difficulty: difficultyOf(0.5),
  discrimination: discrimination(0.2, 0.01),
  replacedStatus: undefined,
};
const perfect = (correlation: number) =>
  measured({ correlation, range: notMeasurable("PerfectCorrelation") });
const none = notMeasurable("SameQuestionScore");

it.each([
  ["cannot be judged without discrimination", { discrimination: none }, "CannotBeJudged"],
  ["check the key", { discrimination: discrimination(-0.01, -0.2) }, "CheckKey"],
  ["check the key, perfect", { discrimination: perfect(-1) }, "CheckKey"],
  ["mastery above 90%", { difficulty: difficultyOf(0.91) }, "UseForMastery"],
  ["not mastery at 90%", { difficulty: difficultyOf(0.9) }, "Use"],
  ["early below 100", { participants: 99 }, "EarlyIndication"],
  ["use", {}, "Use"],
  ["use, perfect", { discrimination: perfect(1) }, "Use"],
  ["revise below 0.20", { discrimination: discrimination(0.19, 0.01) }, "Revise"],
  ["revise if the range reaches 0", { discrimination: discrimination(0.2, 0) }, "Revise"],
  ["revise at 0, which is not negative", { discrimination: discrimination(0, -0.2) }, "Revise"],

  // Each of these also matches the next rule, so it fails if two rules swap.
  [
    "1 before 3 and 4",
    { discrimination: none, difficulty: difficultyOf(1), participants: 20 },
    "CannotBeJudged",
  ],
  [
    "2 before 3",
    { discrimination: discrimination(-0.1, -0.3), difficulty: difficultyOf(0.95) },
    "CheckKey",
  ],
  ["2 before 4", { discrimination: discrimination(-0.1, -0.3), participants: 20 }, "CheckKey"],
  ["3 before 4", { difficulty: difficultyOf(0.95), participants: 20 }, "UseForMastery"],
  ["3 before 5", { difficulty: difficultyOf(0.95) }, "UseForMastery"],
  ["4 before 5", { participants: 20 }, "EarlyIndication"],
] as const)("%s", (_, facts, tag) => {
  expect(questionStatus({ ...good, ...facts })).toMatchObject({ _tag: tag });
});

it.each([
  [0.2, "LooksGood"],
  [0.19, "NeedsChecking"],
] as const)("reads a discrimination of %s early as %s", (correlation, verdict) => {
  // The range reaches below 0, which does not matter before 100 participants.
  const facts = { ...good, participants: 99, discrimination: discrimination(correlation, -0.1) };
  expect(questionStatus(facts)).toEqual({ _tag: "EarlyIndication", verdict });
});

const offer = (facts: StatusFacts) => {
  const status = questionStatus(facts);
  return "offerDiscard" in status && status.offerDiscard;
};

it("offers to discard only when the replaced version also got Revise", () => {
  const weak = { ...good, discrimination: discrimination(0.1, -0.1) };
  expect(offer({ ...weak, replacedStatus: "Revise" })).toBe(true);
  expect(offer({ ...weak, replacedStatus: undefined })).toBe(false);
  expect(offer({ ...weak, replacedStatus: "EarlyIndication" })).toBe(false);
  expect(offer({ ...weak, replacedStatus: "Revise", participants: 99 })).toBe(false);
  expect(offer({ ...good, replacedStatus: "Revise" })).toBe(false);
});

it.each([
  [0.29, "Hard"],
  [0.3, "Medium"],
  [0.7, "Medium"],
  [0.71, "Easy"],
])("labels a correct share of %s as %s", (share, level) => {
  expect(difficultyOf(share).level).toBe(level);
});
