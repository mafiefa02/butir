import type { ReactNode } from "react";
import { StyleSheet, Text, View } from "react-native";

import { useColors } from "./colors.ts";

/** Fills a screen that has nothing to list. */
export function Message({
  title,
  detail,
  children,
}: {
  readonly title: string;
  readonly detail: string;
  readonly children?: ReactNode;
}) {
  const colors = useColors();
  return (
    <View style={styles.screen}>
      <Text accessibilityRole="header" style={[styles.title, { color: colors.text }]}>
        {title}
      </Text>
      <Text style={[styles.detail, { color: colors.secondaryText }]}>{detail}</Text>
      {children}
    </View>
  );
}

const styles = StyleSheet.create({
  screen: { flex: 1, alignItems: "center", justifyContent: "center", gap: 8, padding: 32 },
  title: { fontSize: 20, fontWeight: "600", textAlign: "center" },
  detail: { fontSize: 16, lineHeight: 22, textAlign: "center", marginBottom: 12, maxWidth: 320 },
});
