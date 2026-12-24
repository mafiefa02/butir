import type { KeyQuestion } from "../storage/model.ts";
import type { Question } from "../scanner/LayoutDetection.ts";
import { counted } from "../exams/score.ts";
import type { Counts } from "./draft.ts";

/** How the numbers of the sheet differ from those that the teacher gave the exam. */
export interface CountMismatch {
  readonly sheet: string;
  readonly exam: string;
  readonly questionsDiffer: boolean;
  readonly optionsDiffer: boolean;
  /** Answers in the key that are lost when the exam takes the numbers of the sheet. */
  readonly lostAnswers: number;
  /** Missing when the exam has questions with different numbers of options. */
  readonly examCounts: Counts | undefined;
}

const rangeOf = (counts: ReadonlyArray<number>) => ({
  fewest: Math.min(...counts),
  most: Math.max(...counts),
});

const describe = (optionCounts: ReadonlyArray<number>) => {
  const { fewest, most } = rangeOf(optionCounts);
  const options = fewest === most ? `${most} options` : `${fewest} to ${most} options`;
  return `${counted(optionCounts.length, "question")} with ${options}`;
};

/** `undefined` when the sheet and the exam agree. */
export const countMismatch = (
  sheet: ReadonlyArray<Question>,
  exam: ReadonlyArray<KeyQuestion>,
): CountMismatch | undefined => {
  const onSheet = sheet.map(({ options }) => options.length);
  const inExam = exam.map(({ optionCount }) => optionCount);
  const questionsDiffer = onSheet.length !== inExam.length;
  const optionsDiffer = onSheet.some(
    (count, position) => count !== (inExam[position] ?? inExam.at(-1)),
  );
  if (!questionsDiffer && !optionsDiffer) return undefined;
  const { fewest, most } = rangeOf(inExam);
  return {
    sheet: describe(onSheet),
    exam: describe(inExam),
    questionsDiffer,
    optionsDiffer,
    lostAnswers: exam.filter(
      ({ correctOption }, position) =>
        correctOption !== null && correctOption >= (onSheet[position] ?? 0),
    ).length,
    examCounts: fewest === most ? { questionCount: inExam.length, optionCount: most } : undefined,
  };
};
