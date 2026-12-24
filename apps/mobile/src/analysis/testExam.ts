import * as Schema from "effect/Schema";

import { AnswerKey, Exam } from "./index.ts";

const LETTERS = "ABCDEFGH";

/** `key("AB")` is a key for two questions with four options each. */
export const key = (correct: string, optionCount = 4) =>
  Schema.decodeUnknownSync(AnswerKey)(
    correct.split("").map((letter, position) => question(letter, position, optionCount)),
  );

const question = (letter: string, position: number, optionCount: number) => ({
  version: `question-${position + 1}`,
  optionCount,
  correctOption: LETTERS.indexOf(letter),
});

/**
 * Each class is a list of answer rows, such as `"ABC AB-"` for two students,
 * where `-` is a blank. Students are named after the class: `7A-1`, `7A-2`.
 */
export const exam = (answerKey: AnswerKey, classes: Readonly<Record<string, string>>) =>
  Schema.decodeUnknownSync(Exam)({
    key: answerKey,
    students: Object.entries(classes).flatMap(([classId, rows]) =>
      rows
        .split(/\s+/)
        .filter((row) => row !== "")
        .map((row, position) => ({
          student: `${classId}-${position + 1}`,
          classId,
          answers: row
            .split("")
            .map((letter) =>
              letter === "-"
                ? { _tag: "Blank" }
                : { _tag: "Chosen", option: LETTERS.indexOf(letter) },
            ),
        })),
    ),
  });

export const times = (count: number, row: string) => `${row} `.repeat(count);
