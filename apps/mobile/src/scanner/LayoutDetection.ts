import * as Schema from "effect/Schema";
import * as SchemaTransformation from "effect/SchemaTransformation";

const Point = Schema.Struct({ x: Schema.Finite, y: Schema.Finite });
export type Point = typeof Point.Type;

/** The corners are named as printed on the sheet. It is not a rectangle on a tilted photo. */
const Box = Schema.Struct({
  topLeft: Point,
  topRight: Point,
  bottomRight: Point,
  bottomLeft: Point,
});

export type Box = typeof Box.Type;

const Question = Schema.Struct({ number: Schema.Int, options: Schema.Array(Box) });
export type Question = typeof Question.Type;

const WritingField = Schema.Struct({ area: Box });

// A column has one box for each of the digits 0 to 9.
const NumberGrid = Schema.Struct({
  columns: Schema.Array(Schema.Array(Box).check(Schema.isBetweenLength(10, 10))),
});

export const Layout = Schema.Struct({
  questions: Schema.Array(Question),
  writingFields: Schema.Array(WritingField),
  numberGrids: Schema.Array(NumberGrid),
});
export type Layout = typeof Layout.Type;

const LayoutFound = Schema.Struct({
  _tag: Schema.tagDefaultOmit("LayoutFound"),
  layout: Layout,
});

const Doubt = Schema.Literals([
  "answers-may-be-cut-off",
  "option-letters-unclear",
  "question-numbers-unclear",
  "some-marks-not-found",
  "some-options-left-out",
  "number-grid-unclear",
  "no-identity-fields",
]);
export type Doubt = typeof Doubt.Type;

/** The layout is a guess. Never use it before the teacher has checked it. */
const LayoutUnsure = Schema.Struct({
  _tag: Schema.tagDefaultOmit("LayoutUnsure"),
  guess: Layout,
  doubts: Schema.Array(Doubt).pipe(
    Schema.decodeTo(Schema.NonEmptyArray(Doubt), SchemaTransformation.passthroughSupertype()),
  ),
});

const NoLayoutReason = Schema.Literals(["photo-too-small", "photo-unclear", "no-answer-grid"]);
export type NoLayoutReason = typeof NoLayoutReason.Type;

const LayoutNotFound = Schema.Struct({
  _tag: Schema.tagDefaultOmit("LayoutNotFound"),
  reason: NoLayoutReason,
});

/** The native scanner sends the cases without a tag. Decoding adds it. */
export const LayoutDetection = Schema.Union([LayoutFound, LayoutUnsure, LayoutNotFound]).pipe(
  Schema.toTaggedUnion("_tag"),
);
export type LayoutDetection = typeof LayoutDetection.Type;
