import type { Box, Layout, Question } from "../scanner/LayoutDetection.ts";

/** A square of 20 by 20 around a point. */
export const boxAt = (x: number, y: number): Box => ({
  topLeft: { x: x - 10, y: y - 10 },
  topRight: { x: x + 10, y: y - 10 },
  bottomRight: { x: x + 10, y: y + 10 },
  bottomLeft: { x: x - 10, y: y + 10 },
});

export const photo = { width: 1000, height: 1000 };

const questionAt = (number: number, x: number, y: number, optionCount: number): Question => ({
  number,
  options: Array.from({ length: optionCount }, (_, option) => boxAt(x + option * 30, y)),
});

const COLUMN_LEFT = [100, 400, 700];

/** Columns of questions, 40 pixels apart, with a gap after every fifth one. */
export const makeLayout = (
  columnLengths: ReadonlyArray<number>,
  { optionCount = 4 }: { readonly optionCount?: number } = {},
): Layout => {
  let number = 0;
  const questions = columnLengths.flatMap((length, column) =>
    Array.from({ length }, (_, row) => {
      number += 1;
      const y = 200 + row * 40 + Math.floor(row / 5) * 25;
      return questionAt(number, COLUMN_LEFT[column] ?? 0, y, optionCount);
    }),
  );
  return {
    questions,
    writingFields: [{ area: boxAt(300, 120) }, { area: boxAt(300, 60) }],
    numberGrids: [],
  };
};
