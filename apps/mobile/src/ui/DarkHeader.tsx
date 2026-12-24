import { Stack } from "expo-router";

/** The header above a photo or the camera, which are dark in light mode too. */
export function DarkHeader({ title }: { readonly title: string }) {
  return (
    <Stack.Screen
      options={{
        title,
        headerStyle: { backgroundColor: "#000000" },
        headerTintColor: "#ffffff",
        headerShadowVisible: false,
        headerUserInterfaceStyle: "dark",
        statusBarStyle: "light",
        contentStyle: { backgroundColor: "#000000" },
        // Swiping back would take over a finger that moves the photo.
        gestureEnabled: false,
      }}
    />
  );
}
