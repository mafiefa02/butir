import * as Option from "effect/Option";

import type { ExamResults } from "./results.ts";

/** Out of 100, as teachers in Indonesia write it. */
export const grade = (correct: number, questionCount: number) =>
  Math.round((100 * correct) / questionCount);

export const averageGrade = ({ averageCorrect, exam }: ExamResults) =>
  Option.map(averageCorrect, (correct) => grade(correct, exam.questions.length));

export const counted = (count: number, one: string, many = `${one}s`) =>
  `${count} ${count === 1 ? one : many}`;
