import { useColorScheme } from "react-native";

const light = {
  background: "#ffffff",
  text: "#000000",
  secondaryText: "#6b6b70",
  faint: "#b4b4ba",
  separator: "#d6d6da",
  control: "#ededf0",
  tint: "#007aff",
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
  tint: "#0a84ff",
  onTint: "#ffffff",
  warning: "#ffb340",
  success: "#4cd964",
  destructive: "#ff6961",
};

export const useIsDark = () => useColorScheme() === "dark";

export const useColors = () => (useIsDark() ? dark : light);
