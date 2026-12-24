import { Column, Host, Text, TextInput, type TextInputProps } from "@expo/ui";
import { font } from "@expo/ui/swift-ui/modifiers";
import { Stack, useRouter } from "expo-router";
import type { ReactNode } from "react";
import { ScrollView, StyleSheet, View } from "react-native";

import { SEED_COLOR, useColors } from "./colors.ts";
import { HeaderButtons } from "./HeaderButtons.tsx";

const SMALL_TEXT = [font({ textStyle: "subheadline" })];

/** A screen that asks for a few things, then saves or cancels. */
export function Form({
  title,
  action,
  onSubmit,
  children,
}: {
  readonly title: string;
  readonly action: string;
  /** Leave it out while the form is not complete. */
  readonly onSubmit: (() => void) | undefined;
  readonly children: ReactNode;
}) {
  const router = useRouter();
  return (
    <>
      <Stack.Title>{title}</Stack.Title>
      <HeaderButtons
        isDone
        action={{ label: action, onPress: onSubmit }}
        cancel={{ label: "Cancel", onPress: () => router.back() }}
      />
      <ScrollView
        contentInsetAdjustmentBehavior="automatic"
        keyboardShouldPersistTaps="handled"
        contentContainerStyle={styles.fields}
      >
        {children}
      </ScrollView>
    </>
  );
}

export function Field({
  label,
  hint,
  error,
  ...input
}: Omit<TextInputProps, "accessibilityLabel" | "style" | "textStyle"> & {
  readonly label: string;
  readonly hint?: string | undefined;
  /** Replaces the hint. */
  readonly error?: string | undefined;
}) {
  const colors = useColors();
  const help = error ?? hint;
  return (
    <View style={[styles.field, { borderBottomColor: colors.separator }]}>
      <Host matchContents={{ vertical: true }} seedColor={SEED_COLOR}>
        <Column spacing={6}>
          <Text modifiers={SMALL_TEXT} textStyle={{ color: colors.secondaryText }}>
            {label}
          </Text>
          <TextInput {...input} accessibilityLabel={label} textStyle={{ color: colors.text }} />
          {help !== undefined && (
            <Text
              modifiers={SMALL_TEXT}
              textStyle={{ color: error === undefined ? colors.secondaryText : colors.destructive }}
            >
              {help}
            </Text>
          )}
        </Column>
      </Host>
    </View>
  );
}

const styles = StyleSheet.create({
  fields: { paddingHorizontal: 16, paddingBottom: 32 },
  field: { paddingVertical: 14, borderBottomWidth: StyleSheet.hairlineWidth },
});
