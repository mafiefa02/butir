import { useAtomValue } from "@effect/atom-react";
import * as Data from "effect/Data";
import * as AsyncResult from "effect/reactivity/AsyncResult";
import { useRouter } from "expo-router";
import { useState } from "react";
import { Alert } from "react-native";

import { SheetCamera } from "../../../camera/SheetCamera.tsx";
import type { ExamResults } from "../../../exams/results.ts";
import { counted } from "../../../exams/score.ts";
import { sheetLayoutAtom } from "../../../sheetLayout/atoms.ts";
import { LayoutCheckScreen } from "../../../sheetLayout/LayoutCheckScreen.tsx";
import { SavedLayoutScreen } from "../../../sheetLayout/SavedLayoutScreen.tsx";
import { examResultsAtom } from "../../../storage/atoms.ts";
import { discardCameraPhoto } from "../../../storage/expoPhotoFiles.ts";
import { ActionButton } from "../../../ui/ActionButton.tsx";
import { DarkHeader } from "../../../ui/DarkHeader.tsx";
import { Loaded } from "../../../ui/Loaded.tsx";
import { Message } from "../../../ui/Message.tsx";
import { useExamId } from "../../../ui/params.ts";

type Step = Data.TaggedEnum<{
  Saved: {};
  Camera: {};
  Check: { readonly photoPath: string };
}>;
const Step = Data.taggedEnum<Step>();

function LayoutSteps({ results: { exam, scannedCount } }: { readonly results: ExamResults }) {
  const router = useRouter();
  const saved = useAtomValue(sheetLayoutAtom(exam.id));
  // Saving the layout must not bring up the saved one while the screen closes.
  const [step, setStep] = useState<Step>(() =>
    exam.layout === null ? Step.Camera() : Step.Saved(),
  );
  const openCamera = () => setStep(Step.Camera());

  const replace = () => {
    if (scannedCount === 0) {
      openCamera();
      return;
    }
    Alert.alert(
      "Retake the layout?",
      `${counted(scannedCount, "sheet")} already used this layout. Their answers stay as they are, and the next sheets use the new one.`,
      [
        { text: "Cancel", style: "cancel" },
        { text: "Retake", onPress: openCamera },
      ],
    );
  };

  return Step.$match(step, {
    Saved: () => {
      if (AsyncResult.isInitial(saved)) return null;
      if (AsyncResult.isSuccess(saved) && saved.value !== null) {
        return <SavedLayoutScreen layout={saved.value} onRetake={replace} />;
      }
      return (
        <Message
          title="This layout could not be opened"
          detail="Photograph one sheet again to set a new layout."
        >
          <ActionButton label="Retake" onPress={replace} />
        </Message>
      );
    },
    Camera: () => (
      <>
        <DarkHeader title="Photograph one sheet" />
        <SheetCamera onPhoto={(photoPath) => setStep(Step.Check({ photoPath }))} />
      </>
    ),
    Check: ({ photoPath }) => (
      <LayoutCheckScreen
        exam={exam}
        hasSheets={scannedCount > 0}
        photoPath={photoPath}
        onRetake={() => {
          discardCameraPhoto(photoPath);
          openCamera();
        }}
        onSaved={() => {
          discardCameraPhoto(photoPath);
          router.dismissTo({ pathname: "/exams/[examId]", params: { examId: exam.id } });
        }}
      />
    ),
  });
}

export default function SheetLayoutScreen() {
  return (
    <Loaded atom={examResultsAtom(useExamId())}>
      {(results) => <LayoutSteps results={results} />}
    </Loaded>
  );
}
