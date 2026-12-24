import { Pressable, StyleSheet, Text, View } from "react-native";
import { useSafeAreaInsets } from "react-native-safe-area-context";

import clear from "../../assets/sample-sheet.jpg";
import { bundledPhotoPath } from "../scanner/sampleSheet.ts";
import cutOff from "./sheets/cut-off.jpg";
import notFound from "./sheets/not-found.jpg";
import sideways from "./sheets/sideways.jpg";
import unsure from "./sheets/unsure.jpg";

const SHEETS = [
  { name: "Clear", image: clear },
  { name: "Unsure", image: unsure },
  { name: "Cut off", image: cutOff },
  { name: "Sideways", image: sideways },
  { name: "No answers", image: notFound },
];

/** Stands in for the camera in a development build, because a simulator has none. */
export default function SampleSheets({
  onPhoto,
}: {
  readonly onPhoto: (photoPath: string) => void;
}) {
  const insets = useSafeAreaInsets();
  return (
    <View style={[styles.bar, { paddingBottom: insets.bottom + 8 }]}>
      <Text style={styles.label}>Development only: use a made-up sheet</Text>
      <View style={styles.names}>
        {SHEETS.map(({ name, image }) => (
          <Pressable
            key={name}
            accessibilityRole="button"
            onPress={async () => onPhoto(await bundledPhotoPath(image))}
          >
            <Text style={styles.name}>{name}</Text>
          </Pressable>
        ))}
      </View>
    </View>
  );
}

const styles = StyleSheet.create({
  bar: { gap: 4, paddingHorizontal: 24 },
  label: { color: "#a0a0a8", fontSize: 13, textAlign: "center" },
  names: { flexDirection: "row", flexWrap: "wrap", justifyContent: "center", columnGap: 20 },
  name: { color: "#ffffff", fontSize: 15, fontWeight: "600", paddingVertical: 10 },
});
