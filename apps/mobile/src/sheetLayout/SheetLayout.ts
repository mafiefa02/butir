import * as Effect from "effect/Effect";
import * as Schema from "effect/Schema";

import { Layout } from "../scanner/LayoutDetection.ts";
import type { SavedLayout } from "../storage/model.ts";
import { type Draft, questionsOf } from "./draft.ts";

const VERSION = 1;

/**
 * The layout of an exam's sheets, as the teacher confirmed it. Positions are pixels of the upright
 * photo.
 *
 * Decoding ignores a field that it does not know, so an optional field can be added without a new
 * version. Any other change needs one.
 */
export const SheetLayout = Schema.Struct({
  ...Layout.fields,
  /** The position in `writingFields` of the name, which identifies a student later. */
  nameField: Schema.NullOr(Schema.Int),
  photo: Schema.Struct({
    /** From `PhotoFiles`, so it starts inside the photos folder. */
    path: Schema.String,
    width: Schema.Finite,
    height: Schema.Finite,
  }),
}).check(
  Schema.makeFilter(
    ({ nameField, writingFields }) => nameField === null || nameField in writingFields,
    { message: "The name field is not one of the writing fields" },
  ),
);
export type SheetLayout = typeof SheetLayout.Type;

/** A newer version of the app saved this layout, or it is damaged. */
export class LayoutUnreadable extends Schema.TaggedError<LayoutUnreadable>()(
  "LayoutUnreadable",
  {},
) {}

const encode = Schema.encodeEffect(SheetLayout);
const decode = Schema.decodeUnknownEffect(SheetLayout);

export const sheetLayoutFrom = Effect.fnUntraced(function* (draft: Draft, photoPath: string) {
  const { photo, writingFields, numberGrids, nameField } = draft;
  return yield* decode({
    questions: questionsOf(draft),
    writingFields,
    numberGrids,
    nameField,
    photo: { path: photoPath, ...photo },
  });
});

export const toSavedLayout = (
  layout: SheetLayout,
): Effect.Effect<SavedLayout, Schema.SchemaError> =>
  Effect.map(encode(layout), (content) => ({ version: VERSION, content }));

export const fromSavedLayout = ({ version, content }: SavedLayout) =>
  version === VERSION
    ? decode(content).pipe(Effect.mapError(() => new LayoutUnreadable()))
    : Effect.fail(new LayoutUnreadable());
