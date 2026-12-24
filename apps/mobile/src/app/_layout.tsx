import { DarkTheme, DefaultTheme, Stack, ThemeProvider } from "expo-router";
import { StatusBar } from "expo-status-bar";
import { StyleSheet } from "react-native";
import { GestureHandlerRootView } from "react-native-gesture-handler";

import { useColors, useIsDark } from "../ui/colors.ts";

export default function RootLayout() {
  const colors = useColors();
  const theme = useIsDark() ? DarkTheme : DefaultTheme;
  return (
    <GestureHandlerRootView style={styles.root}>
      <ThemeProvider
        value={{
          ...theme,
          colors: { ...theme.colors, background: colors.background, primary: colors.tint },
        }}
      >
        {/* Without a title, a screen that is still loading shows the path of its file. */}
        <Stack screenOptions={{ headerBackButtonDisplayMode: "minimal", title: "" }}>
          <Stack.Screen name="exams/new" options={{ presentation: "modal" }} />
          <Stack.Screen name="classes/new" options={{ presentation: "modal" }} />
          <Stack.Screen name="classes/[classId]/add" options={{ presentation: "modal" }} />
          <Stack.Screen name="students/[studentId]" options={{ presentation: "modal" }} />
        </Stack>
        <StatusBar style="auto" />
      </ThemeProvider>
    </GestureHandlerRootView>
  );
}

const styles = StyleSheet.create({ root: { flex: 1 } });
