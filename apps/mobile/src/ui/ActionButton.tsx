import { Button, type ButtonProps, Host } from "@expo/ui";

import { useColors } from "./colors.ts";

/** A single button between React Native views, as wide as its label. */
export function ActionButton({
  tone = "tint",
  ...button
}: Pick<ButtonProps, "label" | "onPress" | "variant"> & {
  readonly tone?: "tint" | "destructive";
}) {
  return (
    <Host matchContents seedColor={useColors()[tone]}>
      <Button {...button} />
    </Host>
  );
}
