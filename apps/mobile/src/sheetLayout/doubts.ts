import type { Doubt, NoLayoutReason } from "../scanner/LayoutDetection.ts";
import type { CountProblem, Draft } from "./draft.ts";
import { misplacedQuestions, questionsOf } from "./draft.ts";

/** What the teacher has to look at. The scanner does not say which boxes it doubts. */
export const doubtText: Record<Doubt, string> = {
  "answers-may-be-cut-off":
    "Some answers may be outside the photo. If the sheet goes on, retake it.",
  "option-letters-unclear": "The options are unclear. Is there one box for each printed letter?",
  "question-numbers-unclear":
    "The question numbers are unclear. Do the numbers beside the boxes match the sheet?",
  "some-marks-not-found": "Some boxes may lie on blank paper. Is something printed in each one?",
  "some-options-left-out": "Some printed answers may have no box. Does every answer have one?",
  "number-grid-unclear": "The student number is unclear. Does each printed digit have a box?",
  "no-identity-fields": "No place for a name or a student number was found on this sheet.",
};

export const reasonText: Record<NoLayoutReason, string> = {
  "photo-too-small": "The photo is too small to read.",
  "photo-unclear": "The photo is too dark or too blurry. Hold still, in better light.",
  "no-answer-grid":
    "No answers were found. Lay the sheet flat, and get all of it in a sharp photo.",
};

export const problemText: Record<CountProblem, string> = {
  "no-place-for-question": "There is no clear place for another question on this photo.",
  "no-place-for-option": "There is no clear place for another option on this photo.",
  "last-question": "A sheet needs at least one question.",
  "two-options": "A question needs at least two options.",
};

export const misplacedText = (draft: Draft) => {
  const questions = questionsOf(draft);
  const [first, second] = misplacedQuestions(draft).map((index) => questions[index]?.number);
  if (first === undefined) return undefined;
  return second === undefined
    ? `Question ${first} is partly outside the photo. Retake it, or tap the question to move it.`
    : `Questions ${first} and ${second} overlap. Tap the wrong one to move it.`;
};

/** The boxes to draw as doubtful. */
export interface Doubtful {
  /** Positions of questions. */
  readonly questions: ReadonlySet<number>;
  /** For each question, the options from this position on are doubtful too. */
  readonly foundOptions: ReadonlyArray<number>;
  readonly numberGrids: boolean;
}

/** A question is doubtful until each doubt that touches it is checked, and while it is misplaced. */
export const doubtfulParts = (draft: Draft, doubts: ReadonlyArray<Doubt>): Doubtful => {
  const questions = questionsOf(draft);
  const every = questions.map((_, index) => index);
  const most = Math.max(...questions.map(({ options }) => options.length));
  const uneven = every.filter((index) => (questions[index]?.options.length ?? 0) < most);
  const touched: Record<Doubt, ReadonlyArray<number>> = {
    "answers-may-be-cut-off": every.slice(-1),
    "option-letters-unclear": uneven.length === 0 ? every : uneven,
    "question-numbers-unclear": every,
    "some-marks-not-found": every,
    "some-options-left-out": every,
    "number-grid-unclear": [],
    "no-identity-fields": [],
  };
  return {
    questions: new Set([
      ...doubts.flatMap((doubt) => touched[doubt]),
      ...misplacedQuestions(draft),
    ]),
    foundOptions: draft.known.map(({ foundOptions }) => foundOptions),
    numberGrids: doubts.includes("number-grid-unclear"),
  };
};
