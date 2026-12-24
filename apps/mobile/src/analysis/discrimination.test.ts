import { expect, it } from "@effect/vitest";

import { discriminationOf } from "./discrimination.ts";
import { notMeasurable } from "./measured.ts";

const pairs = (...values: ReadonlyArray<readonly [question: number, rest: number]>) =>
  values.map(([question, rest]) => ({ question, rest }));

it("correlates the question with the rest of the test", () => {
  // Averages: question 1/2, rest 1.
  // Products:  1/2·1 + 1/2·0 + (-1/2)·0 + (-1/2)·(-1) = 1
  // Squares:   question 4·1/4 = 1, rest 1 + 0 + 0 + 1 = 2
  // r = 1 / √(1·2)
  // z = atanh(r) = 0.881374, margin = 1.959964 / √(4 - 3)
  // range = tanh(-1.078590) to tanh(2.841338)
  expect(discriminationOf([pairs([1, 2], [1, 1], [0, 1], [0, 0])])).toEqual({
    _tag: "Measured",
    value: {
      correlation: expect.closeTo(1 / Math.sqrt(2), 11),
      range: {
        _tag: "Measured",
        value: { lower: expect.closeTo(-0.792676, 6), upper: expect.closeTo(0.993214, 6) },
      },
    },
  });
});

it("does not read a gap between a strong and a weak class as discrimination", () => {
  // Inside each class, a correct answer says nothing about the rest: the average
  // rest is 8.5 in the strong class and 1.5 in the weak class, whether the
  // answer is correct or not.
  const strong = pairs([1, 9], [1, 8], [1, 9], [1, 8], [1, 9], [1, 8], [0, 9], [0, 8]);
  const weak = pairs([0, 2], [0, 1], [0, 2], [0, 1], [0, 2], [0, 1], [1, 2], [1, 1]);
  expect(discriminationOf([strong, weak])).toMatchObject({ value: { correlation: 0 } });

  // Read as one class, the gap alone looks like good discrimination:
  // products 14, squares 4 and 200, so r = 14 / √800.
  expect(discriminationOf([[...strong, ...weak]])).toMatchObject({
    value: { correlation: expect.closeTo(14 / Math.sqrt(800), 12) },
  });
});

it("is not changed by a class with one student", () => {
  const classA = pairs([1, 2], [1, 1], [0, 1], [0, 0]);
  expect(discriminationOf([classA, pairs([1, 0])])).toEqual(discriminationOf([classA]));
});

it("gives no range for a perfect correlation", () => {
  const range = notMeasurable("PerfectCorrelation");
  expect(discriminationOf([pairs([1, 3], [1, 3], [0, 1], [0, 1])])).toMatchObject({
    value: { correlation: 1, range },
  });
  expect(discriminationOf([pairs([1, 1], [1, 1], [0, 3], [0, 3])])).toMatchObject({
    value: { correlation: -1, range },
  });
});

it.each([
  ["no student", [], "TooFewStudents"],
  ["one student", [pairs([1, 3])], "TooFewStudents"],
  ["three students", [pairs([1, 3], [0, 1], [0, 2])], "TooFewStudents"],
  [
    "only classes with one student",
    [pairs([1, 3]), pairs([0, 1]), pairs([1, 1]), pairs([0, 4]), pairs([1, 0])],
    "TooFewStudents",
  ],
  ["everyone correct", [pairs([1, 3], [1, 2], [1, 1], [1, 0])], "SameQuestionScore"],
  ["everyone wrong", [pairs([0, 3], [0, 2], [0, 1], [0, 0])], "SameQuestionScore"],
  [
    "one class all correct and the other all wrong",
    [pairs([1, 3], [1, 2], [1, 1]), pairs([0, 2], [0, 1], [0, 0])],
    "SameQuestionScore",
  ],
  ["the same rest score", [pairs([1, 2], [1, 2], [0, 2], [0, 2])], "SameRestScore"],
] as const)("cannot be calculated with %s", (_, classes, reason) => {
  expect(discriminationOf(classes)).toEqual(notMeasurable(reason));
});
