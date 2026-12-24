import { Button, type ButtonProps, Host } from "@expo/ui";

import { SEED_COLOR, useColors } from "./colors.ts";

/** A single button between React Native views, as wide as its label. */
export function ActionButton({
  isDestructive = false,
  ...button
}: Pick<ButtonProps, "label" | "onPress" | "variant"> & { readonly isDestructive?: boolean }) {
  const { destructive } = useColors();
  return (
    <Host matchContents seedColor={isDestructive ? destructive : SEED_COLOR}>
      <Button {...button} />
    </Host>
  );
}
