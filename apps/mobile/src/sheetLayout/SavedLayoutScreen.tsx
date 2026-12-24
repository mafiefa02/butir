import { useMemo } from "react";
import { StyleSheet, View } from "react-native";

import { counted } from "../exams/score.ts";
import { storedPhotoUri } from "../storage/expoPhotoFiles.ts";
import { DarkHeader } from "../ui/DarkHeader.tsx";
import { HeaderButtons } from "../ui/HeaderButtons.tsx";
import { CheckPanel, PanelText } from "./CheckPanel.tsx";
import { useFreeArea } from "./LayoutCheckScreen.tsx";
import type { SheetLayout } from "./SheetLayout.ts";
import { SheetPhoto, useSheetPhoto } from "./sheetPhoto.ts";
import { SheetView } from "./SheetView.tsx";

/** The layout that the teacher confirmed, over the photo that it was found on. */
export function SavedLayoutScreen({
  layout,
  onRetake,
}: {
  readonly layout: SheetLayout;
  readonly onRetake: () => void;
}) {
  const { questions, photo: saved } = layout;
  const photo = useSheetPhoto(storedPhotoUri(saved.path));
  const { area, onScreenLayout, onPanelLayout } = useFreeArea();
  const size = useMemo(
    () => ({ width: saved.width, height: saved.height }),
    [saved.width, saved.height],
  );
  const optionCount = Math.max(...questions.map(({ options }) => options.length));
  return (
    <View style={styles.screen} onLayout={onScreenLayout}>
      <DarkHeader title="Sheet layout" />
      <HeaderButtons action={{ label: "Retake", onPress: onRetake }} />
      {SheetPhoto.$is("Loaded")(photo) && area && (
        <SheetView image={photo.image} photo={size} area={area} parts={layout} />
      )}
      <CheckPanel onLayout={onPanelLayout}>
        <PanelText>
          {`${counted(questions.length, "question")}, ${counted(optionCount, "option")} each`}
        </PanelText>
        {SheetPhoto.$is("Failed")(photo) && (
          <PanelText tone="warning">The photo of this layout could not be opened.</PanelText>
        )}
      </CheckPanel>
    </View>
  );
}

const styles = StyleSheet.create({ screen: { flex: 1, backgroundColor: "#000000" } });
