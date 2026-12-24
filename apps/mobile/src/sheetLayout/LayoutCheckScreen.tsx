import { useAtomSet } from "@effect/atom-react";
import type { SkImage } from "@shopify/react-native-skia";
import * as Exit from "effect/Exit";
import * as Haptics from "expo-haptics";
import { useCallback, useEffect, useMemo, useReducer, useState } from "react";
import {
  ActivityIndicator,
  Alert,
  BackHandler,
  type LayoutChangeEvent,
  StyleSheet,
  View,
} from "react-native";
import { useSharedValue } from "react-native-reanimated";

import type { Box } from "../scanner/LayoutDetection.ts";
import { detectLayoutAtom } from "../scanner/atoms.ts";
import type { SavedExam } from "../storage/Exams.ts";
import { fileUri } from "../storage/fileUri.ts";
import { DarkHeader } from "../ui/DarkHeader.tsx";
import { HeaderButtons } from "../ui/HeaderButtons.tsx";
import { WideButton } from "../ui/WideButton.tsx";
import { confirmLayoutAtom } from "./atoms.ts";
import { CheckPanel, DoubtRow, PanelText, StepRow } from "./CheckPanel.tsx";
import { doubtfulParts, doubtText, misplacedText, problemText, reasonText } from "./doubts.ts";
import { type Draft, optionRange, questionsOf } from "./draft.ts";
import { countMismatch } from "./examCounts.ts";
import { rowBox, type Size } from "./geometry.ts";
import { LayoutCheck, LayoutCheckEvent, layoutCheckReducer } from "./layoutCheck.ts";
import { SheetPhoto, useSheetPhoto } from "./sheetPhoto.ts";
import { SheetView } from "./SheetView.tsx";

type Dispatch = (event: LayoutCheckEvent) => void;

/** The draft and what is still open about it, in every state that has one. */
const draftIn = (check: LayoutCheck): Draft | undefined => {
  if (LayoutCheck.$is("Editing")(check)) return check.from.draft;
  return "draft" in check ? check.draft : undefined;
};

/** The space above a panel, which the photo has to itself. */
export const useFreeArea = () => {
  const [whole, setWhole] = useState<Size | null>(null);
  const [panelHeight, setPanelHeight] = useState<number | null>(null);
  const area = useMemo(
    () =>
      whole === null || panelHeight === null
        ? undefined
        : { width: whole.width, height: whole.height - panelHeight },
    [whole, panelHeight],
  );
  return {
    area,
    onScreenLayout: ({ nativeEvent: { layout } }: LayoutChangeEvent) =>
      setWhole({ width: layout.width, height: layout.height }),
    onPanelLayout: ({ nativeEvent: { layout } }: LayoutChangeEvent) =>
      setPanelHeight(layout.height),
  };
};

function Counts({
  draft,
  exam,
  dispatch,
}: {
  readonly draft: Draft;
  readonly exam: SavedExam;
  readonly dispatch: Dispatch;
}) {
  const { fewest, most } = optionRange(draft);
  const mismatch = countMismatch(questionsOf(draft), exam.questions);
  const examOptions = mismatch?.examCounts?.optionCount;
  const { nameField, writingFields } = draft;
  const chooseField = (by: 1 | -1) =>
    dispatch(
      LayoutCheckEvent.NameFieldChosen({
        index: ((nameField ?? 0) + by + writingFields.length) % writingFields.length,
      }),
    );
  return (
    <>
      <StepRow
        title="Questions"
        note={mismatch?.questionsDiffer ? `The exam has ${exam.questions.length}` : undefined}
        value={String(draft.questionCount)}
        less={{
          text: "−",
          label: "Remove the last question",
          onPress: () => dispatch(LayoutCheckEvent.QuestionsChanged({ by: -1 })),
        }}
        more={{
          text: "+",
          label: "Add a question",
          onPress: () => dispatch(LayoutCheckEvent.QuestionsChanged({ by: 1 })),
        }}
      />
      <StepRow
        title="Options"
        note={
          mismatch?.optionsDiffer ? `The exam has ${examOptions ?? "other numbers"}` : undefined
        }
        value={fewest === most ? String(most) : `${fewest}–${most}`}
        less={{
          text: "−",
          label: "Remove the last option",
          onPress: () => dispatch(LayoutCheckEvent.OptionsChanged({ by: -1 })),
        }}
        more={{
          text: "+",
          label: "Add an option",
          onPress: () => dispatch(LayoutCheckEvent.OptionsChanged({ by: 1 })),
        }}
      />
      {nameField !== null && (
        <StepRow
          title="Name"
          value={`${nameField + 1} of ${writingFields.length}`}
          less={{
            text: "‹",
            label: "Use the previous field for the name",
            isDisabled: writingFields.length < 2,
            onPress: () => chooseField(-1),
          }}
          more={{
            text: "›",
            label: "Use the next field for the name",
            isDisabled: writingFields.length < 2,
            onPress: () => chooseField(1),
          }}
        />
      )}
    </>
  );
}

const DETECTING = LayoutCheck.Detecting();

function LayoutPanel({
  check,
  exam,
  dispatch,
  onRetake,
  onConfirm,
  onEditDone,
  onLayout,
}: {
  readonly check: LayoutCheck;
  readonly exam: SavedExam;
  readonly dispatch: Dispatch;
  readonly onRetake: () => void;
  readonly onConfirm: (draft: Draft) => void;
  readonly onEditDone: () => void;
  readonly onLayout: (event: LayoutChangeEvent) => void;
}) {
  if (LayoutCheck.$is("Detecting")(check)) {
    return (
      <CheckPanel onLayout={onLayout}>
        <View style={styles.waiting}>
          <ActivityIndicator />
          <PanelText>Finding the answers…</PanelText>
        </View>
      </CheckPanel>
    );
  }
  if (LayoutCheck.$is("PhotoUnreadable")(check) || LayoutCheck.$is("NotFound")(check)) {
    return (
      <CheckPanel onLayout={onLayout} button={<WideButton label="Retake" onPress={onRetake} />}>
        <PanelText>
          {LayoutCheck.$is("NotFound")(check)
            ? reasonText[check.reason]
            : "This photo could not be opened. Take it again."}
        </PanelText>
      </CheckPanel>
    );
  }
  if (LayoutCheck.$is("Editing")(check)) {
    return (
      <CheckPanel onLayout={onLayout} button={<WideButton label="Done" onPress={onEditDone} />}>
        <PanelText>Drag the box or a corner until the lines are on the printed marks.</PanelText>
      </CheckPanel>
    );
  }
  const { draft } = check;
  const misplaced = misplacedText(draft);
  const isSure = LayoutCheck.$is("Sure")(check);
  return (
    <CheckPanel
      onLayout={onLayout}
      button={
        isSure && misplaced === undefined ? (
          <WideButton label="Looks right" onPress={() => onConfirm(draft)} />
        ) : (
          <WideButton
            label={LayoutCheck.$is("Saving")(check) ? "Saving…" : "Looks right"}
            variant="outlined"
            disabled
          />
        )
      }
    >
      {LayoutCheck.$is("Unsure")(check) && (
        <DoubtRow
          text={doubtText[check.doubts[0]]}
          othersLeft={check.doubts.length - 1}
          onChecked={() => dispatch(LayoutCheckEvent.DoubtChecked())}
        />
      )}
      {draft.problem !== null && <PanelText tone="warning">{problemText[draft.problem]}</PanelText>}
      {isSure && misplaced !== undefined && <PanelText tone="warning">{misplaced}</PanelText>}
      <Counts draft={draft} exam={exam} dispatch={dispatch} />
    </CheckPanel>
  );
}

/**
 * The teacher compares the layout that the scanner found with the photo, corrects it and confirms
 * it.
 */
export function LayoutCheckScreen({
  exam,
  hasSheets,
  photoPath,
  onRetake,
  onSaved,
}: {
  readonly exam: SavedExam;
  readonly hasSheets: boolean;
  /** Where the camera left the photo. */
  readonly photoPath: string;
  readonly onRetake: () => void;
  readonly onSaved: () => void;
}) {
  const [check, dispatch] = useReducer(layoutCheckReducer, DETECTING);
  const detectLayout = useAtomSet(detectLayoutAtom, { mode: "promiseExit" });
  const saveLayout = useAtomSet(confirmLayoutAtom, { mode: "promiseExit" });
  const photo = useSheetPhoto(fileUri(photoPath));
  const { area, onScreenLayout, onPanelLayout } = useFreeArea();
  const openBox = useSharedValue<Box | null>(null);

  const image: SkImage | undefined = SheetPhoto.$is("Loaded")(photo) ? photo.image : undefined;
  const size = useMemo(() => image && { width: image.width(), height: image.height() }, [image]);

  useEffect(() => {
    if (SheetPhoto.$is("Failed")(photo)) dispatch(LayoutCheckEvent.PhotoFailed());
  }, [photo]);

  useEffect(() => {
    if (size === undefined) return;
    const detect = async () => {
      const found = await detectLayout(photoPath);
      dispatch(
        Exit.isSuccess(found)
          ? LayoutCheckEvent.Detected({ detection: found.value, photo: size })
          : LayoutCheckEvent.PhotoFailed(),
      );
    };
    void detect();
  }, [size, photoPath, detectLayout]);

  const draft = draftIn(check);
  const editing = LayoutCheck.$is("Editing")(check) ? check : undefined;
  const isEditing = editing !== undefined;
  const isSaving = LayoutCheck.$is("Saving")(check);

  const retake = useCallback(() => {
    if (draft === undefined || !draft.isEdited) {
      onRetake();
      return;
    }
    Alert.alert("Retake the photo?", "Your corrections to this layout are lost.", [
      { text: "Cancel", style: "cancel" },
      { text: "Retake", style: "destructive", onPress: onRetake },
    ]);
  }, [draft, onRetake]);
  const cancelEdit = useCallback(() => dispatch(LayoutCheckEvent.EditCancelled()), []);

  // The back button on Android does the same as the button at the top left.
  useEffect(() => {
    const pressed = BackHandler.addEventListener("hardwareBackPress", () => {
      if (isEditing) cancelEdit();
      else if (!isSaving) retake();
      return true;
    });
    return () => pressed.remove();
  }, [isEditing, isSaving, cancelEdit, retake]);

  const save = async (confirmed: Draft, resizeExam: boolean) => {
    dispatch(LayoutCheckEvent.SaveStarted());
    const saved = await saveLayout({ examId: exam.id, draft: confirmed, photoPath, resizeExam });
    if (Exit.isSuccess(saved)) {
      void Haptics.notificationAsync(Haptics.NotificationFeedbackType.Success);
      onSaved();
      return;
    }
    dispatch(LayoutCheckEvent.SaveFailed());
    Alert.alert("The layout was not saved", "Try again, or retake the photo.");
  };

  const confirm = (confirmed: Draft) => {
    const mismatch = countMismatch(questionsOf(confirmed), exam.questions);
    if (mismatch === undefined) {
      void save(confirmed, false);
      return;
    }
    const { sheet, exam: inExam, lostAnswers, examCounts } = mismatch;
    const consequence = hasSheets
      ? " Sheets were already scanned, so the exam cannot change."
      : lostAnswers > 0
        ? ` With the sheet's numbers, the key loses ${lostAnswers === 1 ? "1 answer" : `${lostAnswers} answers`}.`
        : "";
    Alert.alert(
      "Which numbers are right?",
      `This sheet has ${sheet}. The exam has ${inExam}.${consequence}`,
      [
        ...(hasSheets
          ? []
          : [{ text: "Change the exam", onPress: () => void save(confirmed, true) }]),
        ...(examCounts === undefined
          ? []
          : [
              {
                text: "Keep the exam's numbers",
                onPress: () => dispatch(LayoutCheckEvent.ExamCountsChosen(examCounts)),
              },
            ]),
        { text: "Cancel", style: "cancel" as const },
      ],
    );
  };

  const openQuestion = (index: number) => {
    const row = rowBox((draft && questionsOf(draft)[index]?.options) ?? []);
    if (row === undefined || isEditing || isSaving) return;
    void Haptics.selectionAsync();
    openBox.set(row);
    dispatch(LayoutCheckEvent.QuestionOpened({ index }));
  };

  const chooseName = (index: number) => {
    void Haptics.selectionAsync();
    dispatch(LayoutCheckEvent.NameFieldChosen({ index }));
  };

  const finishEdit = () => {
    const box = openBox.get();
    if (box === null) return;
    void Haptics.impactAsync(Haptics.ImpactFeedbackStyle.Light);
    dispatch(LayoutCheckEvent.EditDone({ box }));
  };

  const parts = useMemo(
    () =>
      draft && {
        questions: questionsOf(draft),
        writingFields: draft.writingFields,
        numberGrids: draft.numberGrids,
        nameField: draft.nameField,
      },
    [draft],
  );
  const checked = editing?.from ?? check;
  const doubts = LayoutCheck.$is("Unsure")(checked) ? checked.doubts : undefined;
  const doubtful = useMemo(() => draft && doubtfulParts(draft, doubts ?? []), [draft, doubts]);
  const openNumber = editing && parts?.questions[editing.index]?.number;

  return (
    <View style={styles.screen} onLayout={onScreenLayout}>
      <DarkHeader
        title={openNumber === undefined ? "Check the layout" : `Question ${openNumber}`}
      />
      <HeaderButtons
        cancel={
          isEditing
            ? { label: "Cancel", onPress: cancelEdit }
            : { label: "Retake", onPress: isSaving ? undefined : retake }
        }
      />
      {image && size && area && (
        <SheetView
          image={image}
          photo={size}
          area={area}
          parts={parts}
          {...(doubtful && { doubtful })}
          open={editing && { index: editing.index, box: openBox }}
          onQuestionTap={openQuestion}
          onFieldTap={chooseName}
          onDragEnd={() => void Haptics.impactAsync(Haptics.ImpactFeedbackStyle.Light)}
        />
      )}
      <LayoutPanel
        check={check}
        exam={exam}
        dispatch={dispatch}
        onRetake={onRetake}
        onConfirm={confirm}
        onEditDone={finishEdit}
        onLayout={onPanelLayout}
      />
    </View>
  );
}

const styles = StyleSheet.create({
  screen: { flex: 1, backgroundColor: "#000000" },
  waiting: { flexDirection: "row", alignItems: "center", justifyContent: "center", gap: 10 },
});
