import * as Clock from "effect/Clock";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import { Directory, File, Paths } from "expo-file-system";

import { fileUri } from "./fileUri.ts";
import { PhotoFailure, PhotoFiles } from "./PhotoFiles.ts";

const photosFolder = () => new Directory(Paths.document, "photos");

const catchFailure = (cause: unknown) => new PhotoFailure({ cause });

const removeFrom = (find: () => File | Directory) =>
  Effect.try({
    try: () => {
      const item = find();
      if (item.exists) item.delete();
    },
    catch: catchFailure,
  });

/** The address that an image view needs for a stored photo. */
export const storedPhotoUri = (storedPath: string) => new File(photosFolder(), storedPath).uri;

/**
 * Deletes the camera's own copy of a photo. If that fails, the phone clears it later, because it is
 * in the temporary folder.
 */
export const discardCameraPhoto = (photoPath: string) =>
  Effect.runSync(Effect.ignore(removeFrom(() => new File(fileUri(photoPath)))));

export const expoPhotoFilesLayer = Layer.succeed(
  PhotoFiles,
  PhotoFiles.of({
    keep: Effect.fn("PhotoFiles.keep")(function* (examId, photoPath) {
      const storedPath = `${examId}/${yield* Clock.currentTimeMillis}.jpg`;
      yield* Effect.tryPromise({
        try: () => {
          new Directory(photosFolder(), examId).create({ intermediates: true, idempotent: true });
          return new File(fileUri(photoPath)).copy(new File(photosFolder(), storedPath));
        },
        catch: catchFailure,
      });
      return storedPath;
    }),
    remove: Effect.fn("PhotoFiles.remove")(function* (storedPath) {
      yield* removeFrom(() => new File(photosFolder(), storedPath));
    }),
    removeExam: Effect.fn("PhotoFiles.removeExam")(function* (examId) {
      yield* removeFrom(() => new Directory(photosFolder(), examId));
    }),
  }),
);
