import type { Scanner } from "@butir/scanner";
import { TurboModuleRegistry } from "react-native";

export const createNativeScanner = async () => {
  // Check before importing Nitro. Without its native code, Nitro throws while its module loads, and
  // Metro reports that as a fatal error, which no catch can stop.
  if (TurboModuleRegistry.get("NitroModules") === null) {
    throw new Error("This app was built without NitroModules.");
  }
  const { NitroModules } = await import("react-native-nitro-modules");
  return NitroModules.createHybridObject<Scanner>("Scanner");
};
