import { expect, it } from "@effect/vitest";
import * as Result from "effect/Result";

import { CLASSES, KEY, ONE_CLASS, RELIABILITY, TWO_CLASSES } from "./crossCheck.fixture.ts";
import { analyseExam, changeKey, combinedStatistics, type Exam, type Measured } from "./index.ts";
import { notMeasurable } from "./measured.ts";
import { exam, key, times } from "./testExam.ts";

const valueOf = <A>(result: Measured<A>) => {
  if ("value" in result) return result.value;
  throw new Error(`Not measurable: ${result.reason}`);
};

const analyse = (answers: Exam) =>
  valueOf(analyseExam({ exam: answers, replacedStatuses: new Map() }));

const firstItem = (answers: Exam) => {
  const [item] = analyse(answers).items;
  if (item === undefined) throw new Error("No questions");
  return item;
};

it("matches the numbers worked out by hand", () => {
  // Scores: 3, 2, 1, 0.
  const answers = exam(key("ABA", 3), { "7A": "ABA ABC A-C CCC" });
  const { participants, reliability, items } = analyse(answers);
  expect(participants).toBe(4);
  // Correct per question: 3, 2, 1 of 4.
  // Question variances: 3/16 + 4/16 + 3/16 = 10/16. Score variance: 14/4 - 1.5² = 20/16.
  // Reliability: 3/2 · (1 - 10/20) = 0.75
  expect(reliability).toEqual({ _tag: "Measured", value: 0.75 });

  expect(items[0]).toMatchObject({
    number: 1,
    version: "question-1",
    difficulty: { correctShare: 3 / 4, level: "Easy" },
    // Question 1, 1, 1, 0 against rest 2, 1, 0, 0. Averages 3/4 and 3/4.
    // Products: 3 - 4·3/4·3/4 = 3/4. Squares: 3 - 9/4 = 3/4 and 5 - 9/4 = 11/4.
    discrimination: { value: { correlation: expect.closeTo(0.75 / Math.sqrt(33 / 16), 11) } },
    options: [
      { option: 0, isKey: true, count: 3, share: 3 / 4, averageScore: { value: (3 + 2 + 1) / 3 } },
      { option: 1, isKey: false, count: 0, share: 0, averageScore: { reason: "NobodyChoseIt" } },
      { option: 2, isKey: false, count: 1, share: 1 / 4, averageScore: { value: 0 } },
    ],
    blank: { count: 0, share: 0 },
  });
  expect(items[1]).toMatchObject({ number: 2, blank: { count: 1, share: 1 / 4 } });
});

it.each([
  ["two classes", CLASSES, TWO_CLASSES],
  ["one class", { "7A": Object.values(CLASSES).join(" ") }, ONE_CLASS],
])("matches an independent calculation for 30 students in %s", (_, classes, expected) => {
  const { reliability, items } = analyse(exam(key(KEY), classes));
  expect(valueOf(reliability)).toBeCloseTo(RELIABILITY, 10);
  const calculated = items.map(({ discrimination }) => {
    const { correlation, range } = valueOf(discrimination);
    const { lower, upper } = valueOf(range);
    return [correlation, lower, upper];
  });
  expect(calculated).toEqual(expected.map((row) => row.map((value) => expect.closeTo(value, 8))));
});

it("redoes the analysis with a corrected key", () => {
  const wrong = exam(key("CBAA"), { "7A": "ABAA ABAB ABBB BCBB CCCC BAAA" });
  const { exam: corrected } = Result.getOrThrow(changeKey(wrong, key("ABAA")));
  expect(firstItem(wrong).status).toEqual({ _tag: "CheckKey" });
  expect(firstItem(corrected).status).toEqual({ _tag: "EarlyIndication", verdict: "LooksGood" });
});

it("passes on the status of the version that a question replaced", () => {
  // Question 1 is unrelated to question 2, so it gets Revise.
  const answers = exam(key("AA"), { "7A": times(25, "AA AB BA BB") });
  const [first, second] = valueOf(
    analyseExam({
      exam: answers,
      replacedStatuses: new Map(
        answers.key.slice(0, 1).map(({ version }) => [version, "Revise" as const]),
      ),
    }),
  ).items;
  expect(first?.status).toEqual({ _tag: "Revise", offerDiscard: true });
  expect(second?.status).toEqual({ _tag: "Revise", offerDiscard: false });
});

it("has no analysis without students", () => {
  expect(analyseExam({ exam: exam(key("AB"), {}), replacedStatuses: new Map() })).toEqual(
    notMeasurable("TooFewStudents"),
  );
});

it.each([
  ["one student", "AB", { "7A": "AB" }, "TooFewStudents", "TooFewStudents"],
  ["everyone correct", "AB", { "7A": times(5, "AB") }, "SameQuestionScore", "SameTotalScore"],
  ["everyone wrong", "AB", { "7A": times(5, "BA") }, "SameQuestionScore", "SameTotalScore"],
  ["one question", "A", { "7A": "A A B B B" }, "SameRestScore", "SingleQuestion"],
] as const)("says what cannot be calculated with %s", (_, correct, classes, item, test) => {
  const answers = exam(key(correct), classes);
  expect(analyse(answers).reliability).toEqual(notMeasurable(test));
  expect(firstItem(answers)).toMatchObject({
    discrimination: notMeasurable(item),
    status: { _tag: "CannotBeJudged" },
  });
});

it("still measures discrimination when all totals are the same", () => {
  // Every student has 1 of 2, so whoever gets one question right misses the other.
  const answers = exam(key("AA"), { "7A": "AB AB BA BA" });
  expect(analyse(answers).reliability).toEqual(notMeasurable("SameTotalScore"));
  expect(firstItem(answers)).toMatchObject({
    discrimination: { value: { correlation: -1 } },
    status: { _tag: "CheckKey" },
  });
});

it("finds distractors that fewer than 5% choose, from 100 students on", () => {
  // Question 1: 60 choose A (the key), 31 B, 5 C and 4 D.
  const rows = [times(60, "AA"), times(31, "BB"), times(5, "CB"), times(4, "DB")];
  const rare = { _tag: "DistractorRarelyChosen", option: 3 };
  expect(firstItem(exam(key("AA"), { "7A": rows.join("") })).findings).toEqual([rare]);
  // The same shares of C and D, but with 99 students.
  const smaller = [times(59, "AA"), ...rows.slice(1)].join("");
  expect(firstItem(exam(key("AA"), { "7A": smaller })).findings).toEqual([]);
  // 75 correct makes it an easy question.
  const easy = [times(75, "AA"), times(16, "BB"), ...rows.slice(2)].join("");
  expect(firstItem(exam(key("AA"), { "7A": easy })).findings).toEqual([{ _tag: "Easy" }]);
});

it("finds a distractor that at least 10 stronger students chose", () => {
  // Average score: 3 of 4 for those who chose B, 1 of 4 for those who chose the key.
  const stronger = { _tag: "DistractorChosenByStrongerStudents", option: 1 };
  const ten = exam(key("AAAA"), { "7A": times(10, "BAAA") + times(10, "ABBB") });
  expect(firstItem(ten).findings).toContainEqual(stronger);
  const nine = exam(key("AAAA"), { "7A": times(9, "BAAA") + times(10, "ABBB") });
  expect(firstItem(nine).findings).not.toContainEqual(stronger);
  // The same average on both sides: 1 of 2.
  const equal = exam(key("AA"), { "7A": times(10, "BA") + times(10, "AB") });
  expect(firstItem(equal).findings).toEqual([{ _tag: "NegativeDiscrimination" }]);
});

it("finds negative discrimination and a hard question", () => {
  const answers = exam(key("AAA"), { "7A": "ABB BAA BAA BAB BAB" });
  expect(firstItem(answers).findings).toEqual([
    { _tag: "NegativeDiscrimination" },
    { _tag: "Hard" },
  ]);
});

it("keeps everything about one student out of the combined statistics", () => {
  // One student chose C, so the average score for C is that student's own score.
  const item = firstItem(exam(key("AAAA"), { "7A": "AAAA AAAB BABB BBBB CAAB" }));
  expect(item.options[2]?.averageScore).toEqual({ _tag: "Measured", value: 2 });
  const { options, ...rest } = valueOf(combinedStatistics(item));
  expect(options[2]).toEqual({ option: 2, isKey: false, count: 1, share: 1 / 5 });
  expect(Object.keys(rest).toSorted()).toEqual([
    "blank",
    "difficulty",
    "discrimination",
    "findings",
    "participants",
  ]);

  const alone = firstItem(exam(key("AAAA"), { "7A": "AAAB" }));
  expect(combinedStatistics(alone)).toEqual(notMeasurable("TooFewStudents"));
});
