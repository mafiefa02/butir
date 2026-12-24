import { Asset } from "expo-asset";
import { Image } from "react-native";

import sampleSheet from "../../assets/sample-sheet.jpg";

/** Puts an image that is part of the app in a file, and returns the path of that file. */
export const bundledPhotoPath = async (image: number) => {
  // Not `Asset.fromModule`. For an image in an Android release build, it returns the name of a
  // resource inside the app instead of a file.
  const source = Image.resolveAssetSource(image);
  if (source === undefined) {
    throw new Error("The photo is not in this app.");
  }
  const { localUri } = await Asset.fromURI(source.uri).downloadAsync();
  if (localUri === null) {
    throw new Error("The photo has no file.");
  }
  return decodeURIComponent(localUri.replace("file://", ""));
};

/** A sheet with only made-up data. The diagnostics screen reads it. */
export const loadSampleSheet = () => bundledPhotoPath(sampleSheet);
