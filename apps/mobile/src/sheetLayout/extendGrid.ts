import * as Arr from "effect/Array";
import * as Order from "effect/Order";

import type { Box, Point, Question } from "../scanner/LayoutDetection.ts";
import { centerOf, isInside, moveBox, overlap, type Size } from "./geometry.ts";

/** Everything that a new box must stay clear of, and the edge of the photo. */
export interface Surroundings {
  readonly photo: Size;
  readonly taken: ReadonlyArray<Box>;
}

const difference = (to: Point, from: Point): Point => ({ x: to.x - from.x, y: to.y - from.y });

const middleOf = (values: ReadonlyArray<number>) =>
  Arr.sort(values, Order.Number)[Math.floor(values.length / 2)] ?? 0;

const startOf = ({ options: [first] }: Question): Point =>
  first ? centerOf(first) : { x: 0, y: 0 };

const stepBetween = (from: Question, to: Question) => difference(startOf(to), startOf(from));

/** Splits the questions into printed columns. A new column starts where the numbers jump back up. */
const columnsOf = (questions: ReadonlyArray<Question>) => {
  const steps = questions.slice(1).map((question, index) => {
    const previous = questions[index];
    return previous ? stepBetween(previous, question) : { x: 0, y: 0 };
  });
  const usual = { x: middleOf(steps.map(({ x }) => x)), y: middleOf(steps.map(({ y }) => y)) };
  const columns: Array<Array<Question>> = [];
  questions.forEach((question, index) => {
    const step = steps[index - 1];
    const current = columns.at(-1);
    if (current === undefined || (step && step.x * usual.x + step.y * usual.y <= 0)) {
      columns.push([question]);
    } else {
      current.push(question);
    }
  });
  return columns;
};

/**
 * Where the next question would be printed, as the question to copy and how far to move it. The
 * column before the last one shows how long a column is and where its gaps are.
 */
const nextPlace = (questions: ReadonlyArray<Question>) => {
  const columns = columnsOf(questions);
  const column = columns.at(-1) ?? [];
  const before = columns.at(-2);
  const last = column.at(-1);
  if (last === undefined) return undefined;
  if (before && column.length >= before.length) {
    const [top] = column;
    const [topBefore] = before;
    return top && topBefore && { copy: top, by: stepBetween(topBefore, top) };
  }
  const from = before?.[column.length - 1] ?? column.at(-2);
  const to = before?.[column.length] ?? last;
  return from && { copy: last, by: stepBetween(from, to) };
};

const fits = (boxes: ReadonlyArray<Box>, { photo, taken }: Surroundings) =>
  boxes.every((box) => isInside(box, photo) && !taken.some((other) => overlap(box, other)));

/** The question after the last one, or nothing if the photo has no clear place for it. */
export const nextQuestion = (
  questions: ReadonlyArray<Question>,
  surroundings: Surroundings,
): Question | undefined => {
  const last = questions.at(-1);
  const place = nextPlace(questions);
  if (last === undefined || place === undefined) return undefined;
  const options = place.copy.options.map((box) => moveBox(box, place.by));
  return fits(options, surroundings) ? { number: last.number + 1, options } : undefined;
};

/** The option after the last one, or nothing if the photo has no clear place for it. */
export const nextOption = (
  options: ReadonlyArray<Box>,
  surroundings: Surroundings,
): Box | undefined => {
  const first = options[0];
  const last = options.at(-1);
  if (first === undefined || last === undefined || options.length < 2) return undefined;
  const { x, y } = difference(centerOf(last), centerOf(first));
  const box = moveBox(last, { x: x / (options.length - 1), y: y / (options.length - 1) });
  return fits([box], surroundings) ? box : undefined;
};
