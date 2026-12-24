import * as Effect from "effect/Effect";

import { Exams } from "../storage/Exams.ts";
import type { ExamId, SavedLayout } from "../storage/model.ts";
import { PhotoFiles } from "../storage/PhotoFiles.ts";
import { Sheets } from "../storage/Sheets.ts";
import { type Draft, questionsOf } from "./draft.ts";
import { fromSavedLayout, sheetLayoutFrom, toSavedLayout } from "./SheetLayout.ts";

/** Deletes the photo of a replaced layout, unless it is also the photo of a scanned sheet. */
const removeOldPhoto = Effect.fnUntraced(function* (examId: ExamId, old: SavedLayout) {
  const sheets = yield* Sheets;
  const photos = yield* PhotoFiles;
  const { photo } = yield* fromSavedLayout(old);
  const scanned = yield* sheets.forExam(examId);
  if (scanned.every(({ photoPath }) => photoPath !== photo.path)) yield* photos.remove(photo.path);
});

/** Saves the layout that the teacher confirmed, together with its photo. */
export const confirmLayout = Effect.fn("confirmLayout")(function* ({
  examId,
  draft,
  photoPath,
  resizeExam,
}: {
  readonly examId: ExamId;
  readonly draft: Draft;
  /** Where the camera left the photo. */
  readonly photoPath: string;
  readonly resizeExam: boolean;
}) {
  const exams = yield* Exams;
  const photos = yield* PhotoFiles;
  const before = yield* exams.get(examId);
  const keptPath = yield* photos.keep(examId, photoPath);
  yield* sheetLayoutFrom(draft, keptPath).pipe(
    Effect.flatMap(toSavedLayout),
    Effect.flatMap((layout) =>
      exams.saveLayout({
        examId,
        layout,
        optionCounts: questionsOf(draft).map(({ options }) => options.length),
        resizeExam,
      }),
    ),
    // Without a saved layout, nothing would ever delete this copy before the exam goes.
    Effect.onError(() => Effect.ignore(photos.remove(keptPath))),
  );
  // The new layout is safe by now. An old photo that stays behind goes when the exam is deleted.
  if (before.layout !== null) yield* Effect.ignore(removeOldPhoto(examId, before.layout));
});
