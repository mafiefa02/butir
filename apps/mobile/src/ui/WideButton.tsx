import { Button, type ButtonProps, Host, Text } from "@expo/ui";
import { controlSize, frame } from "@expo/ui/swift-ui/modifiers";

import { SEED_COLOR } from "./colors.ts";

/** The main button at the bottom of a screen. */
export function WideButton({
  label,
  ...button
}: Pick<ButtonProps, "onPress" | "variant" | "disabled"> & { readonly label: string }) {
  return (
    <Host matchContents={{ vertical: true }} seedColor={SEED_COLOR}>
      <Button {...button} modifiers={[controlSize("large")]} style={{ width: "100%" }}>
        {/* On iOS the button is as wide as its text. */}
        <Text modifiers={[frame({ maxWidth: Infinity })]} textStyle={{ fontWeight: "600" }}>
          {label}
        </Text>
      </Button>
    </Host>
  );
}
