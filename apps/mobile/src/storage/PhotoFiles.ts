import * as Context from "effect/Context";
import type * as Effect from "effect/Effect";
import * as Schema from "effect/Schema";

import type { ExamId } from "./model.ts";

/** A photo could not be copied or deleted, for example because the phone is full. */
export class PhotoFailure extends Schema.TaggedError<PhotoFailure>()("PhotoFailure", {
  cause: Schema.Defect(),
}) {}

/**
 * The photos that belong to exams, in a folder that only this app can open.
 *
 * A stored path starts inside that folder, because an update of the app can move the folder.
 */
export class PhotoFiles extends Context.Service<
  PhotoFiles,
  {
    /** Copies a photo from the camera into the exam's folder, and returns the path to store. */
    readonly keep: (examId: ExamId, photoPath: string) => Effect.Effect<string, PhotoFailure>;
    /** Deleting a photo that does not exist succeeds. */
    readonly remove: (storedPath: string) => Effect.Effect<void, PhotoFailure>;
    readonly removeExam: (examId: ExamId) => Effect.Effect<void, PhotoFailure>;
  }
>()("@butir/mobile/storage/PhotoFiles") {}
