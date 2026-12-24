import * as Schema from "effect/Schema";

import { OptionIndex } from "../analysis/index.ts";

/** One correct option for each question, in sheet order. `null` is not entered yet. */
export type DraftKey = ReadonlyArray<OptionIndex | null>;

/** Carries a key that is not saved yet from the key screen to the screen that confirms it. */
export const DraftKeyParam = Schema.fromJsonString(Schema.Array(Schema.NullOr(OptionIndex)));
