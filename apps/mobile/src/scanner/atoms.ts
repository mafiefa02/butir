import * as Effect from "effect/Effect";
import * as Atom from "effect/reactivity/Atom";

import { createNativeScanner } from "./nativeScanner.ts";
import { Scanner } from "./Scanner.ts";

const scannerRuntime = Atom.runtime(Scanner.layer(createNativeScanner));

export const scannerCoreVersionAtom = scannerRuntime.atom(
  Effect.map(Scanner, (scanner) => scanner.coreVersion),
);
