import type { Box, Layout, Question } from "../scanner/LayoutDetection.ts";
import { nextOption, nextQuestion } from "./extendGrid.ts";
import { boundsOf, reshape, rowBox, type Size } from "./geometry.ts";

/** Why a count did not change. A box is never placed where it may be wrong. */
export type CountProblem =
  | "no-place-for-question"
  | "no-place-for-option"
  | "last-question"
  | "two-options";

/** A layout that the teacher is still correcting. */
export interface Draft {
  readonly photo: Size;
  /** Every known box. The counts say which ones are used, so that a removed box can come back. */
  readonly known: ReadonlyArray<Question>;
  readonly questionCount: number;
  /** `null` while the questions have different numbers of options, as the scanner found them. */
  readonly optionCount: number | null;
  readonly writingFields: Layout["writingFields"];
  readonly numberGrids: Layout["numberGrids"];
  /** The position in `writingFields`, or `null` when the sheet has no writing field. */
  readonly nameField: number | null;
  readonly isEdited: boolean;
  /** The last count change was refused for this reason. */
  readonly problem: CountProblem | null;
}

export interface Counts {
  readonly questionCount: number;
  readonly optionCount: number;
}

/** A name is usually the first thing to fill in. The teacher sees the choice and can change it. */
const topField = (fields: Layout["writingFields"]) => {
  const tops = fields.map(({ area }) => boundsOf(area).top);
  return tops.length === 0 ? null : tops.indexOf(Math.min(...tops));
};

export const draftFrom = (layout: Layout, photo: Size): Draft => {
  const counts = new Set(layout.questions.map(({ options }) => options.length));
  const [first] = counts;
  return {
    photo,
    known: layout.questions,
    questionCount: layout.questions.length,
    optionCount: counts.size === 1 && first !== undefined ? first : null,
    writingFields: layout.writingFields,
    numberGrids: layout.numberGrids,
    nameField: topField(layout.writingFields),
    isEdited: false,
    problem: null,
  };
};

/** The questions with the boxes that count. */
export const questionsOf = ({
  known,
  questionCount,
  optionCount,
}: Draft): ReadonlyArray<Question> =>
  known.slice(0, questionCount).map(({ number, options }) => ({
    number,
    options: options.slice(0, optionCount ?? undefined),
  }));

/** The smallest and the largest number of options. */
export const optionRange = (draft: Draft) => {
  const counts = questionsOf(draft).map(({ options }) => options.length);
  return { fewest: Math.min(...counts), most: Math.max(...counts) };
};

const refuse = (draft: Draft, problem: CountProblem): Draft => ({ ...draft, problem });

const surroundingsOf = (draft: Draft) => ({
  photo: draft.photo,
  taken: [
    ...questionsOf(draft).flatMap(({ options }) => options),
    ...draft.numberGrids.flatMap(({ columns }) => columns.flat()),
    ...draft.writingFields.map(({ area }) => area),
  ],
});

/** Removes the last questions, or adds questions where the printed grid would go on. */
export const withQuestionCount = (draft: Draft, questionCount: number): Draft => {
  if (questionCount < 1) return refuse(draft, "last-question");
  const known = [...draft.known];
  while (known.length < questionCount) {
    const all = { ...draft, known, questionCount: known.length };
    const added = nextQuestion(questionsOf(all), surroundingsOf(all));
    if (added === undefined) return refuse(draft, "no-place-for-question");
    known.push(added);
  }
  return { ...draft, known, questionCount, isEdited: true, problem: null };
};

/** Gives every question this many options, by removing the last ones or adding some after them. */
export const withOptionCount = (draft: Draft, optionCount: number): Draft => {
  if (optionCount < 2) return refuse(draft, "two-options");
  const surroundings = surroundingsOf(draft);
  const known: Array<Question> = [];
  // A question that was removed stays known only while it has enough boxes.
  for (const [index, question] of draft.known.entries()) {
    const options = [...question.options];
    while (options.length < optionCount) {
      const added = nextOption(options, surroundings);
      if (added === undefined) break;
      options.push(added);
    }
    if (options.length >= optionCount) known.push({ ...question, options });
    else if (index < draft.questionCount) return refuse(draft, "no-place-for-option");
    else break;
  }
  return { ...draft, known, optionCount, isEdited: true, problem: null };
};

export const withCounts = (draft: Draft, { questionCount, optionCount }: Counts): Draft => {
  const resized = withOptionCount(draft, optionCount);
  if (resized.problem !== null) return refuse(draft, resized.problem);
  const recounted = withQuestionCount(resized, questionCount);
  return recounted.problem === null ? recounted : refuse(draft, recounted.problem);
};

/** Moves one question's boxes along with the box around them. */
export const withRowBox = (draft: Draft, index: number, to: Box): Draft => {
  const from = rowBox(questionsOf(draft)[index]?.options ?? []);
  if (from === undefined) return draft;
  return {
    ...draft,
    known: draft.known.map((question, position) =>
      position === index
        ? { ...question, options: reshape(question.options, { from, to }) }
        : question,
    ),
    isEdited: true,
    problem: null,
  };
};
