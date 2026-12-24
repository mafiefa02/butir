import { useAtomValue } from "@effect/atom-react";
import * as AsyncResult from "effect/reactivity/AsyncResult";
import { StatusBar } from "expo-status-bar";
import { StyleSheet, Text, useColorScheme } from "react-native";
import { SafeAreaProvider, SafeAreaView } from "react-native-safe-area-context";

import { sampleLayoutAtom, scannerCoreVersionAtom } from "./scanner/atoms.ts";
import { LayoutDetection } from "./scanner/LayoutDetection.ts";
import { SaveResult } from "./storage/Sheets.ts";
import { storageCheckAtom } from "./storage/storageCheck.ts";

export function App() {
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
    <SafeAreaProvider>
      <SafeAreaView style={[styles.screen, scheme.screen]}>
        <Text accessibilityRole="header" style={[styles.title, scheme.text]}>
          Butir
        </Text>
        <Text style={[styles.status, scheme.text]}>{scannerStatus}</Text>
        <Text style={[styles.status, scheme.text]}>{layoutStatus}</Text>
        <Text style={[styles.status, scheme.text]}>{storageStatus}</Text>
      </SafeAreaView>
      <StatusBar style="auto" />
    </SafeAreaProvider>
  );
}

const styles = StyleSheet.create({
  screen: { flex: 1, alignItems: "center", justifyContent: "center", gap: 8, padding: 24 },
  title: { fontSize: 34, fontWeight: "700" },
  status: { fontSize: 17, textAlign: "center" },
});

const light = StyleSheet.create({
  screen: { backgroundColor: "#ffffff" },
  text: { color: "#111111" },
});

const dark = StyleSheet.create({
  screen: { backgroundColor: "#111111" },
  text: { color: "#ffffff" },
});
