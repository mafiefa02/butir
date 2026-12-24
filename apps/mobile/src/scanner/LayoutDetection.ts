import * as Schema from "effect/Schema";

const Point = Schema.Struct({ x: Schema.Finite, y: Schema.Finite });

const Box = Schema.Struct({
  topLeft: Point,
  topRight: Point,
  bottomRight: Point,
  bottomLeft: Point,
});

const Question = Schema.Struct({ number: Schema.Int, options: Schema.Array(Box) });

const WritingField = Schema.Struct({ area: Box });

// A column has one box for each of the digits 0 to 9.
const NumberGrid = Schema.Struct({
  columns: Schema.Array(Schema.Array(Box).check(Schema.isBetweenLength(10, 10))),
});

const Layout = Schema.Struct({
  questions: Schema.Array(Question),
  writingFields: Schema.Array(WritingField),
  numberGrids: Schema.Array(NumberGrid),
});

const LayoutFound = Schema.Struct({
  _tag: Schema.tagDefaultOmit("LayoutFound"),
  layout: Layout,
});

/** The layout is a guess. Never use it before the teacher has checked it. */
const LayoutUnsure = Schema.Struct({
  _tag: Schema.tagDefaultOmit("LayoutUnsure"),
  guess: Layout,
  doubts: Schema.Array(
    Schema.Literals([
      "answers-may-be-cut-off",
      "option-letters-unclear",
      "question-numbers-unclear",
      "some-marks-not-found",
      "some-options-left-out",
      "number-grid-unclear",
      "no-identity-fields",
    ]),
  ),
});

const LayoutNotFound = Schema.Struct({
  _tag: Schema.tagDefaultOmit("LayoutNotFound"),
  reason: Schema.Literals(["photo-too-small", "photo-unclear", "no-answer-grid"]),
});

/** The native scanner sends the cases without a tag. Decoding adds it. */
export const LayoutDetection = Schema.Union([LayoutFound, LayoutUnsure, LayoutNotFound]).pipe(
  Schema.toTaggedUnion("_tag"),
);
export type LayoutDetection = typeof LayoutDetection.Type;
