import { Asset } from "expo-asset";
import { Image } from "react-native";

import sampleSheet from "../../assets/sample-sheet.jpg";

/** Puts the sample sheet, which has only made-up data, in a file and returns its path. */
export const loadSampleSheet = async () => {
  // Not `Asset.fromModule`. For an image in an Android release build, it returns the name of a
  // resource inside the app instead of a file.
  const source = Image.resolveAssetSource(sampleSheet);
  if (source === undefined) {
    throw new Error("The sample sheet is not in this app.");
  }
  const { localUri } = await Asset.fromURI(source.uri).downloadAsync();
  if (localUri === null) {
    throw new Error("The sample sheet has no file.");
  }
  return decodeURIComponent(localUri.replace("file://", ""));
};
