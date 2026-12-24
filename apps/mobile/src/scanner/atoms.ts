import * as Effect from "effect/Effect";
import * as Atom from "effect/reactivity/Atom";

import { createNativeScanner } from "./nativeScanner.ts";
import { loadSampleSheet } from "./sampleSheet.ts";
import { Scanner } from "./Scanner.ts";

const scannerRuntime = Atom.runtime(Scanner.layer(createNativeScanner));

export const scannerCoreVersionAtom = scannerRuntime.atom(
  Effect.map(Scanner, (scanner) => scanner.coreVersion),
);

/** CI reads the result on screen to prove that the app gets a layout from the C++ core. */
export const sampleLayoutAtom = scannerRuntime.atom(
  Effect.gen(function* () {
    const scanner = yield* Scanner;
    const photoPath = yield* Effect.promise(loadSampleSheet);
    return yield* scanner.detectLayout(photoPath);
  }),
);

export const detectLayoutAtom = scannerRuntime.fn((photoPath: string) =>
  Effect.flatMap(Scanner, (scanner) => scanner.detectLayout(photoPath)),
);
