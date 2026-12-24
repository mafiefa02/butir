import { useAtomValue } from "@effect/atom-react";
import * as AsyncResult from "effect/reactivity/AsyncResult";
import { Stack } from "expo-router";
import { StyleSheet, Text, useColorScheme, View } from "react-native";

import { sampleLayoutAtom, scannerCoreVersionAtom } from "../scanner/atoms.ts";
import { LayoutDetection } from "../scanner/LayoutDetection.ts";
import { SaveResult } from "../storage/Sheets.ts";
import { storageCheckAtom } from "../storage/storageCheck.ts";

/** CI opens this screen with `butir://diagnostics` and reads it, so keep the texts in step. */
export default function DiagnosticsScreen() {
  const scheme = useColorScheme() === "dark" ? dark : light;
  const scannerStatus = AsyncResult.match(useAtomValue(scannerCoreVersionAtom), {
    onInitial: () => "Loading the scanner",
    onFailure: () => "The scanner is not available in this app",
    onSuccess: ({ value }) => `Scanner ${value}`,
  });
  const layoutStatus = AsyncResult.match(useAtomValue(sampleLayoutAtom), {
    onInitial: () => "Layout check: running",
    onFailure: () => "Layout check: failed",
    onSuccess: ({ value }) =>
      LayoutDetection.match(value, {
        LayoutFound: ({ layout }) => `Layout check: ${layout.questions.length} questions`,
        LayoutUnsure: ({ doubts }) => `Layout check: unsure, ${doubts.join(", ")}`,
        LayoutNotFound: ({ reason }) => `Layout check: not found, ${reason}`,
      }),
  });

  const storageStatus = AsyncResult.match(useAtomValue(storageCheckAtom), {
    onInitial: () => "Storage check: running",
    onFailure: () => "Storage check: failed",
    onSuccess: ({ value: { first, second } }) =>
      first.every(SaveResult.$is("Saved")) && second.every(SaveResult.$is("AlreadyScanned"))
        ? "Storage check: a sheet counts once"
        : "Storage check: failed",
  });

  return (
    <View style={styles.screen}>
      <Stack.Title>Diagnostics</Stack.Title>
      <Text style={[styles.status, scheme.text]}>{scannerStatus}</Text>
      <Text style={[styles.status, scheme.text]}>{layoutStatus}</Text>
      <Text style={[styles.status, scheme.text]}>{storageStatus}</Text>
    </View>
  );
}

const styles = StyleSheet.create({
  screen: { flex: 1, alignItems: "center", justifyContent: "center", gap: 8, padding: 24 },
  status: { fontSize: 17, textAlign: "center" },
});

const light = StyleSheet.create({ text: { color: "#111111" } });
const dark = StyleSheet.create({ text: { color: "#ffffff" } });
