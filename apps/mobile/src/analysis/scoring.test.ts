import { expect, it } from "@effect/vitest";
import * as Result from "effect/Result";
import * as Schema from "effect/Schema";

import { AnswerKey, changeKey, Exam, KeyDoesNotFitExam, scoreExam } from "./index.ts";
import { exam, key } from "./testExam.ts";

const scoresOf = (scores: ReturnType<typeof scoreExam>) =>
  scores.map(({ student, score }) => [student, score]);

it("counts correct answers, and counts a blank as wrong", () => {
  const scores = scoreExam(exam(key("ABA"), { "7A": "ABA AB- ---", "7B": "CCA" }));
  expect(scoresOf(scores)).toEqual([
    ["7A-1", 3],
    ["7A-2", 2],
    ["7A-3", 0],
    ["7B-1", 1],
  ]);
});

it("reports only the students whose score changed with the key", () => {
  // Question 2 changes from B to C.
  const change = Result.getOrThrow(
    changeKey(exam(key("ABA"), { "7A": "ABA ACA AD-", "7B": "BC-" }), key("ACA")),
  );
  expect(scoresOf(change.scores)).toEqual([
    ["7A-1", 2],
    ["7A-2", 3],
    ["7A-3", 1],
    ["7B-1", 1],
  ]);
  expect(change.changes).toEqual([
    { student: "7A-1", before: 3, after: 2 },
    { student: "7A-2", before: 2, after: 3 },
    { student: "7B-1", before: 0, after: 1 },
  ]);
  expect(change.exam.key).toEqual(key("ACA"));
});

it("does not report a student whose gain and loss cancel out", () => {
  const change = Result.getOrThrow(changeKey(exam(key("AB"), { "7A": "AC" }), key("BC")));
  expect(change.changes).toEqual([]);
});

it.each([
  ["another number of questions", key("ABAA")],
  ["another number of options", key("ABA", 5)],
  [
    "another version of a question",
    Schema.decodeUnknownSync(AnswerKey)(
      key("ABA").map(({ version, optionCount, correctOption }) => ({
        version: `${version}-revised`,
        optionCount,
        correctOption,
      })),
    ),
  ],
])("refuses a new key with %s", (_, newKey) => {
  const result = changeKey(exam(key("ABA"), { "7A": "ABA" }), newKey);
  expect(Result.isFailure(result) && result.failure).toBeInstanceOf(KeyDoesNotFitExam);
});

const student = {
  student: "7A-1",
  classId: "7A",
  answers: [{ _tag: "Blank" }, { _tag: "Chosen", option: 3 }],
};

it.each([
  ["a student who appears twice", [student, { ...student, classId: "7B" }]],
  ["a missing answer", [{ ...student, answers: [{ _tag: "Blank" }] }]],
  [
    "an option that the question does not have",
    [{ ...student, answers: [{ _tag: "Blank" }, { _tag: "Chosen", option: 4 }] }],
  ],
])("does not accept an exam with %s", (_, students) => {
  const decode = Schema.decodeUnknownResult(Exam);
  expect(Result.isSuccess(decode({ key: key("AB"), students: [student] }))).toBe(true);
  expect(Result.isFailure(decode({ key: key("AB"), students }))).toBe(true);
});
