import type { HybridObject } from "react-native-nitro-modules";

export interface Scanner extends HybridObject<{ ios: "c++"; android: "c++" }> {
  readonly coreVersion: string;
}
