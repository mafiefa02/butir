import * as Context from "effect/Context";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Schema from "effect/Schema";

export class ScannerUnavailable extends Schema.TaggedError<ScannerUnavailable>()(
  "ScannerUnavailable",
  { cause: Schema.Defect() },
) {}

export class Scanner extends Context.Service<Scanner, { readonly coreVersion: string }>()(
  "@butir/mobile/scanner/Scanner",
) {
  static readonly layer = (load: () => Promise<{ readonly coreVersion: string }>) =>
    Layer.effect(
      Scanner,
      Effect.tryPromise({
        try: load,
        catch: (cause) => new ScannerUnavailable({ cause }),
      }).pipe(Effect.map(({ coreVersion }) => ({ coreVersion }))),
    );
}
