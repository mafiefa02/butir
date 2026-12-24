import { expect, it } from "@effect/vitest";

import { centerOf } from "./geometry.ts";
import {
  type Draft,
  draftFrom,
  questionsOf,
  withCounts,
  withOptionCount,
  withQuestionCount,
  withRowBox,
} from "./draft.ts";
import { makeLayout, photo } from "./testLayout.ts";

const draftOf = (...columnLengths: ReadonlyArray<number>) =>
  draftFrom(makeLayout(columnLengths), photo);

const centers = (draft: Draft, index: number) =>
  questionsOf(draft)[index]?.options.map((box) => centerOf(box));

it("removes the last questions, and brings the same boxes back", () => {
  const draft = draftOf(5, 5);
  const fewer = withQuestionCount(draft, 8);
  expect(questionsOf(fewer).map(({ number }) => number)).toEqual([1, 2, 3, 4, 5, 6, 7, 8]);
  expect(questionsOf(withQuestionCount(fewer, 10))).toEqual(questionsOf(draft));
});

it("removes the last option of every question, and brings the same boxes back", () => {
  const draft = draftOf(5);
  const fewer = withOptionCount(draft, 3);
  expect(questionsOf(fewer).every(({ options }) => options.length === 3)).toBe(true);
  expect(questionsOf(withOptionCount(fewer, 4))).toEqual(questionsOf(draft));
});

it("adds a question below the last one, with the gap that the column before it has", () => {
  // Question 15 is the fifth in its column, and a gap follows it.
  const draft = withQuestionCount(draftOf(10, 5), 16);
  expect(draft.problem).toBeNull();
  expect(centers(draft, 15)?.[0]).toEqual({ x: 400, y: 200 + 5 * 40 + 25 });
  expect(questionsOf(draft).at(-1)?.number).toBe(16);
});

it("starts a new column when the last one is as long as the one before", () => {
  const draft = withQuestionCount(draftOf(5, 5), 11);
  expect(centers(draft, 10)?.[0]).toEqual({ x: 700, y: 200 });
});

it("adds an option at the distance of the others", () => {
  const draft = withOptionCount(draftOf(5), 5);
  expect(centers(draft, 2)?.at(-1)).toEqual({ x: 100 + 4 * 30, y: 280 });
});

it("refuses a question or an option that would leave the photo or cover another box", () => {
  // A column of 18 ends at the bottom of the photo.
  const long = draftOf(18);
  const tooMany = withQuestionCount(long, 19);
  expect(tooMany.problem).toBe("no-place-for-question");
  expect(questionsOf(tooMany)).toEqual(questionsOf(long));

  // The next column starts 300 pixels to the right, where the eleventh option would be.
  const wide = draftFrom(makeLayout([5, 5], { optionCount: 10 }), photo);
  expect(withOptionCount(wide, 11).problem).toBe("no-place-for-option");
  expect(withOptionCount(wide, 1).problem).toBe("two-options");
  expect(withQuestionCount(wide, 0).problem).toBe("last-question");
});

it("changes nothing when only one of the exam's two numbers can be reached", () => {
  const draft = draftOf(18);
  const matched = withCounts(draft, { questionCount: 30, optionCount: 3 });
  expect(matched.problem).toBe("no-place-for-question");
  expect(questionsOf(matched)).toEqual(questionsOf(draft));
});

it("moves only the corrected question, with all its options in proportion", () => {
  const draft = draftOf(5);
  // The box around question 2 goes from x 90 to 200 and y 230 to 250. It becomes twice as wide.
  const wider = withRowBox(draft, 1, {
    topLeft: { x: 90, y: 230 },
    topRight: { x: 310, y: 230 },
    bottomRight: { x: 310, y: 250 },
    bottomLeft: { x: 90, y: 250 },
  });
  const xs = centers(wider, 1)?.map(({ x }) => Math.round(x));
  expect(xs).toEqual([110, 170, 230, 290]);
  expect(questionsOf(wider)[0]).toEqual(questionsOf(draft)[0]);
  expect(questionsOf(wider)[2]).toEqual(questionsOf(draft)[2]);
});

it("keeps the options evenly spread when one corner is pulled", () => {
  const draft = draftOf(5);
  const pulled = withRowBox(draft, 1, {
    topLeft: { x: 90, y: 230 },
    topRight: { x: 200, y: 190 },
    bottomRight: { x: 200, y: 250 },
    bottomLeft: { x: 90, y: 250 },
  });
  expect(centers(pulled, 1)?.map(({ x }) => Math.round(x))).toEqual([100, 130, 160, 190]);
  expect(questionsOf(pulled)[1]?.options.at(-1)?.topRight).toEqual({ x: 200, y: 190 });
});

it("suggests the topmost writing field as the name", () => {
  const { writingFields, nameField } = draftOf(1);
  expect(writingFields.map(({ area }) => centerOf(area).y)).toEqual([60, 120]);
  expect(nameField).toBe(0);
  expect(draftFrom({ ...makeLayout([1]), writingFields: [] }, photo).nameField).toBeNull();
});
