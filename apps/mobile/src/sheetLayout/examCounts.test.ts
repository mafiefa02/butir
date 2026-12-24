import { expect, it } from "@effect/vitest";

import { OptionIndex, QuestionVersionId } from "../analysis/index.ts";
import { countMismatch } from "./examCounts.ts";
import { makeLayout } from "./testLayout.ts";

const examWith = (optionCounts: ReadonlyArray<number>, correct: ReadonlyArray<number> = []) =>
  optionCounts.map((optionCount, position) => {
    const option = correct[position];
    return {
      version: QuestionVersionId.make(`q${position}`),
      optionCount,
      correctOption: option === undefined ? null : OptionIndex.make(option),
    };
  });

const sheet = makeLayout([3], { optionCount: 4 }).questions;

it("finds nothing when the sheet and the exam agree", () => {
  expect(countMismatch(sheet, examWith([4, 4, 4]))).toBeUndefined();
});

it("says what differs, and how many answers in the key would be lost", () => {
  // Question 2 has E as its answer, and the sheet has no question 4.
  const exam = examWith([5, 5, 5, 5], [0, 4, 1, 1]);
  expect(countMismatch(sheet, exam)).toEqual({
    sheet: "3 questions with 4 options",
    exam: "4 questions with 5 options",
    questionsDiffer: true,
    optionsDiffer: true,
    lostAnswers: 2,
    examCounts: { questionCount: 4, optionCount: 5 },
  });
  expect(countMismatch(sheet, examWith([4, 4]))).toMatchObject({
    questionsDiffer: true,
    optionsDiffer: false,
    lostAnswers: 0,
  });
  expect(countMismatch(sheet, examWith([4, 4, 5]))).toMatchObject({
    questionsDiffer: false,
    optionsDiffer: true,
    examCounts: undefined,
  });
});
