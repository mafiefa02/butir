import { Platform, useColorScheme } from "react-native";

/** Expo UI takes its accent from this: the exact color on iOS, a Material palette on Android. */
export const SEED_COLOR = "#007aff";

const light = {
  background: "#ffffff",
  text: "#000000",
  secondaryText: "#6b6b70",
  faint: "#b4b4ba",
  separator: "#d6d6da",
  control: "#ededf0",
  // On Android, these are the accents that Material makes from the seed.
  tint: Platform.OS === "ios" ? SEED_COLOR : "#445e91",
  onTint: "#ffffff",
  warning: "#a34b00",
  success: "#1f7a34",
  destructive: "#d70015",
};

const dark: typeof light = {
  background: "#000000",
  text: "#ffffff",
  secondaryText: "#a0a0a8",
  faint: "#5c5c61",
  separator: "#38383a",
  control: "#2c2c2e",
  tint: Platform.OS === "ios" ? "#0a84ff" : "#adc6ff",
  onTint: Platform.OS === "ios" ? "#ffffff" : "#112f60",
  warning: "#ffb340",
  success: "#4cd964",
  destructive: "#ff6961",
};

export const useIsDark = () => useColorScheme() === "dark";

export const useColors = () => (useIsDark() ? dark : light);
