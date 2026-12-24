import type { Scanner as NativeScanner } from "@butir/scanner";
import * as Context from "effect/Context";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Schema from "effect/Schema";

import { LayoutDetection } from "./LayoutDetection.ts";

export class ScannerUnavailable extends Schema.TaggedError<ScannerUnavailable>()(
  "ScannerUnavailable",
  { cause: Schema.Defect() },
) {}

/** The photo is missing, or is not a JPEG or PNG that the scanner can decode. */
export class PhotoUnreadable extends Schema.TaggedError<PhotoUnreadable>()("PhotoUnreadable", {
  cause: Schema.Defect(),
}) {}

export class Scanner extends Context.Service<
  Scanner,
  {
    readonly coreVersion: string;
    /** Takes a file path, not a `file://` address. */
    readonly detectLayout: (
      photoPath: string,
    ) => Effect.Effect<LayoutDetection, PhotoUnreadable | Schema.SchemaError>;
  }
>()("@butir/mobile/scanner/Scanner") {
  static readonly layer = (
    load: () => Promise<Pick<NativeScanner, "coreVersion" | "detectLayout">>,
  ) =>
    Layer.effect(
      Scanner,
      Effect.tryPromise({
        try: load,
        catch: (cause) => new ScannerUnavailable({ cause }),
      }).pipe(
        Effect.map((native) => ({
          coreVersion: native.coreVersion,
          detectLayout: Effect.fn("Scanner.detectLayout")(function* (photoPath: string) {
            const detection = yield* Effect.tryPromise({
              try: () => native.detectLayout(photoPath),
              catch: (cause) => new PhotoUnreadable({ cause }),
            });
            return yield* Schema.decodeEffect(LayoutDetection)(detection);
          }),
        })),
      ),
    );
}
