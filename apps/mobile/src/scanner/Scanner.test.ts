import type { LayoutDetection } from "@butir/scanner";
import { expect, it } from "@effect/vitest";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Schema from "effect/Schema";

import { PhotoUnreadable, Scanner, ScannerUnavailable } from "./Scanner.ts";

const box = {
  topLeft: { x: 10, y: 20 },
  topRight: { x: 30, y: 21 },
  bottomRight: { x: 29, y: 41 },
  bottomLeft: { x: 9, y: 40 },
};

const layoutWithDigits = (digits: number) => ({
  questions: [{ number: 1, options: [box, box] }],
  writingFields: [{ area: box }],
  numberGrids: [{ columns: [Array.from({ length: digits }, () => box)] }],
});

const detectWith = (detectLayout: (photoPath: string) => Promise<LayoutDetection>) =>
  Effect.flatMap(Scanner, (scanner) => scanner.detectLayout("/photos/sheet.jpg")).pipe(
    Effect.provide(Scanner.layer(() => Promise.resolve({ coreVersion: "1.2.3", detectLayout }))),
  );

it.effect("fails with ScannerUnavailable when the native code is missing", () =>
  Effect.gen(function* () {
    const missing = new Error("no native code");
    const error = yield* Effect.flip(
      Effect.scoped(Layer.build(Scanner.layer(() => Promise.reject(missing)))),
    );
    expect(error).toBeInstanceOf(ScannerUnavailable);
    expect(error.cause).toBe(missing);
  }),
);

it.effect("tags each kind of detection", () =>
  Effect.gen(function* () {
    const layout = layoutWithDigits(10);
    expect(yield* detectWith(() => Promise.resolve({ layout }))).toEqual({
      _tag: "LayoutFound",
      layout,
    });
    expect(
      yield* detectWith(() =>
        Promise.resolve({ guess: layout, doubts: ["answers-may-be-cut-off"] }),
      ),
    ).toEqual({ _tag: "LayoutUnsure", guess: layout, doubts: ["answers-may-be-cut-off"] });
    expect(yield* detectWith(() => Promise.resolve({ reason: "no-answer-grid" }))).toEqual({
      _tag: "LayoutNotFound",
      reason: "no-answer-grid",
    });
  }),
);

it.effect("fails with PhotoUnreadable when the photo cannot be decoded", () =>
  Effect.gen(function* () {
    const undecodable = new Error("not a readable JPEG or PNG");
    const error = yield* Effect.flip(detectWith(() => Promise.reject(undecodable)));
    expect(error).toBeInstanceOf(PhotoUnreadable);
    expect(error.cause).toBe(undecodable);
  }),
);

it.effect("rejects a number grid without a box for every digit", () =>
  Effect.gen(function* () {
    const error = yield* Effect.flip(
      detectWith(() => Promise.resolve({ layout: layoutWithDigits(9) })),
    );
    expect(Schema.isSchemaError(error)).toBe(true);
  }),
);
