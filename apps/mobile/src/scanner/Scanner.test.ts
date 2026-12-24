import { expect, it } from "@effect/vitest";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";

import { Scanner, ScannerUnavailable } from "./Scanner.ts";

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
