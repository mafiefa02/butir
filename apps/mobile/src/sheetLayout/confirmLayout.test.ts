import { expect, it } from "@effect/vitest";
import * as Effect from "effect/Effect";

import { Exams, LayoutDoesNotFit } from "../storage/Exams.ts";
import { Sheets } from "../storage/Sheets.ts";
import { makeExam, photoFilesLayer, readings, storageWith } from "../storage/testStorage.ts";
import { confirmLayout } from "./confirmLayout.ts";
import { draftFrom } from "./draft.ts";
import { fromSavedLayout, LayoutUnreadable, type SheetLayout } from "./SheetLayout.ts";
import { makeLayout, photo } from "./testLayout.ts";

const photoPath = "/tmp/camera.jpg";
const draft = draftFrom(makeLayout([2]), photo);

const savedLayout = Effect.fnUntraced(function* (examId: Parameters<Exams["Service"]["get"]>[0]) {
  const { layout } = yield* (yield* Exams).get(examId);
  if (layout === null) throw new Error("Expected a layout");
  return layout;
});

it.effect("stores the layout with the photo that it was found on", () => {
  const stored = new Set<string>();
  return Effect.gen(function* () {
    const { examId } = yield* makeExam({ questionCount: 2, names: [] });
    yield* confirmLayout({ examId, draft, photoPath, resizeExam: false });
    const layout = yield* fromSavedLayout(yield* savedLayout(examId));
    expect(layout).toEqual({
      ...makeLayout([2]),
      writingFields: draft.writingFields,
      nameField: 0,
      photo: { path: [...stored].join(), ...photo },
    } satisfies SheetLayout);
  }).pipe(Effect.provide(storageWith(photoFilesLayer(stored))));
});

it.effect("keeps no copy of the photo when the layout is refused", () => {
  const stored = new Set<string>();
  return Effect.gen(function* () {
    const { examId } = yield* makeExam({ questionCount: 3, names: [] });
    expect(
      yield* Effect.flip(confirmLayout({ examId, draft, photoPath, resizeExam: false })),
    ).toBeInstanceOf(LayoutDoesNotFit);
    expect(stored.size).toBe(0);
  }).pipe(Effect.provide(storageWith(photoFilesLayer(stored))));
});

it.effect("deletes the photo of a replaced layout, unless a scanned sheet uses it", () => {
  const stored = new Set<string>();
  return Effect.gen(function* () {
    const sheets = yield* Sheets;
    const { examId, studentIds } = yield* makeExam({ questionCount: 2, names: ["Ani Contoh"] });
    const [studentId] = studentIds;
    if (studentId === undefined) throw new Error("Expected a student");
    const confirm = confirmLayout({ examId, draft, photoPath, resizeExam: false });
    const currentPhoto = Effect.gen(function* () {
      return (yield* fromSavedLayout(yield* savedLayout(examId))).photo.path;
    });

    yield* confirm;
    yield* confirm;
    expect([...stored]).toEqual([yield* currentPhoto]);

    const scanned = yield* currentPhoto;
    yield* sheets.save({ examId, studentId, readings: readings("AB"), photoPath: scanned });
    yield* confirm;
    expect([...stored]).toEqual([scanned, yield* currentPhoto]);
  }).pipe(Effect.provide(storageWith(photoFilesLayer(stored))));
});

it.effect("does not guess what another version of the layout means", () =>
  Effect.gen(function* () {
    const { examId } = yield* makeExam({ questionCount: 2, names: [] });
    yield* confirmLayout({ examId, draft, photoPath, resizeExam: false });
    const { version, content } = yield* savedLayout(examId);
    expect(yield* Effect.flip(fromSavedLayout({ version: version + 1, content }))).toBeInstanceOf(
      LayoutUnreadable,
    );
    expect(yield* Effect.flip(fromSavedLayout({ version, content: {} }))).toBeInstanceOf(
      LayoutUnreadable,
    );
    const later = { ...Object(content), reference: "added later" };
    expect((yield* fromSavedLayout({ version, content: later })).nameField).toBe(0);
  }).pipe(Effect.provide(storageWith(photoFilesLayer(new Set())))),
);
