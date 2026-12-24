import * as Effect from "effect/Effect";
import * as Atom from "effect/reactivity/Atom";
import * as Reactivity from "effect/reactivity/Reactivity";

import { EXAM_LIST, examKey, storageRuntime } from "../storage/atoms.ts";
import { Exams } from "../storage/Exams.ts";
import type { ExamId } from "../storage/model.ts";
import { confirmLayout } from "./confirmLayout.ts";
import { fromSavedLayout } from "./SheetLayout.ts";

/** The confirmed layout of an exam, or `null` before there is one. */
export const sheetLayoutAtom = Atom.family((id: ExamId) =>
  storageRuntime
    .atom(
      Effect.gen(function* () {
        const { layout } = yield* (yield* Exams).get(id);
        return layout === null ? null : yield* fromSavedLayout(layout);
      }),
    )
    .pipe(Atom.withReactivity([examKey(id)])),
);

/** Saves even when the screen closes before it is done. */
export const confirmLayoutAtom = storageRuntime
  .fn((confirmed: Parameters<typeof confirmLayout>[0]) =>
    confirmLayout(confirmed).pipe(Reactivity.mutation([EXAM_LIST, examKey(confirmed.examId)])),
  )
  .pipe(Atom.keepAlive);
