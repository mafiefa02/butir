import { Skia, type SkImage } from "@shopify/react-native-skia";
import * as Data from "effect/Data";
import { useEffect, useState } from "react";

export type SheetPhoto = Data.TaggedEnum<{
  Loading: {};
  Failed: {};
  /** The size is that of the upright photo, as the scanner uses it. */
  Loaded: { readonly image: SkImage };
}>;
export const SheetPhoto = Data.taggedEnum<SheetPhoto>();

const LOADING = SheetPhoto.Loading();

/** Skia's own `useImage` never says that a file is missing. */
export const useSheetPhoto = (uri: string) => {
  const [photo, setPhoto] = useState<SheetPhoto>(LOADING);
  useEffect(() => {
    let isCurrent = true;
    let loaded: SkImage | null = null;
    const load = async () => {
      try {
        const image = Skia.Image.MakeImageFromEncoded(await Skia.Data.fromURI(uri));
        if (isCurrent) {
          loaded = image;
          setPhoto(image === null ? SheetPhoto.Failed() : SheetPhoto.Loaded({ image }));
        } else {
          image?.dispose();
        }
      } catch {
        if (isCurrent) setPhoto(SheetPhoto.Failed());
      }
    };
    void load();
    return () => {
      isCurrent = false;
      // A decoded photo takes about 50 MB, so it does not wait for the garbage collector.
      loaded?.dispose();
    };
  }, [uri]);
  return photo;
};
