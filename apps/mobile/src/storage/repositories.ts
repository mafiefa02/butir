import * as Layer from "effect/Layer";

import { Classes } from "./Classes.ts";
import { Exams } from "./Exams.ts";
import { Sheets } from "./Sheets.ts";
import { Workspace } from "./Workspace.ts";

/** Needs a database, which it brings up to date first, and a place for photos. */
export const repositoriesLayer = Layer.mergeAll(Exams.layer, Classes.layer, Sheets.layer).pipe(
  Layer.provideMerge(Workspace.layer),
);
