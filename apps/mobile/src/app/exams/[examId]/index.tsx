import { Button, Host, Text } from "@expo/ui";
import { controlSize, frame } from "@expo/ui/swift-ui/modifiers";
import { useAtomSet } from "@effect/atom-react";
import * as Exit from "effect/Exit";
import * as Option from "effect/Option";
import { Stack, useRouter } from "expo-router";
import { Alert, StyleSheet, View } from "react-native";
import { useSafeAreaInsets } from "react-native-safe-area-context";

import { fillExamAtom } from "../../../dev/fillExam.ts";
import type { ExamResults } from "../../../exams/results.ts";
import { averageGrade, counted } from "../../../exams/score.ts";
import { examResultsAtom, removeExamAtom } from "../../../storage/atoms.ts";
import { useColors } from "../../../ui/colors.ts";
import { PlainList, Row } from "../../../ui/list.tsx";
import { Loaded } from "../../../ui/Loaded.tsx";
import { useExamId } from "../../../ui/params.ts";

const keyState = ({ keyedCount, exam: { questions } }: ExamResults) => {
  if (keyedCount === 0) return "Not entered";
  return keyedCount === questions.length
    ? counted(questions.length, "question")
    : `${keyedCount} of ${questions.length}`;
};

function ExamDetails({ results }: { readonly results: ExamResults }) {
  const router = useRouter();
  const insets = useSafeAreaInsets();
  const colors = useColors();
  const removeExam = useAtomSet(removeExamAtom, { mode: "promiseExit" });
  const fillExam = useAtomSet(fillExamAtom);
  const { exam, scannedCount, expectedCount, toCheck } = results;
  const params = { examId: exam.id };

  const confirmDelete = () =>
    Alert.alert(
      `Delete ${exam.name}?`,
      scannedCount === 0
        ? "This cannot be undone."
        : `This also deletes ${counted(scannedCount, "scanned sheet")}. It cannot be undone.`,
      [
        { text: "Cancel", style: "cancel" },
        {
          text: "Delete",
          style: "destructive",
          onPress: async () => {
            const removed = await removeExam(exam.id);
            if (Exit.isSuccess(removed)) router.dismissTo("/");
            else Alert.alert("The exam was not deleted", "Try again.");
          },
        },
      ],
    );

  return (
    <>
      <Stack.Title>{exam.name}</Stack.Title>
      <PlainList>
        <Row
          title="Answer key"
          value={keyState(results)}
          href={{ pathname: "/exams/[examId]/key", params }}
        />
        <Row
          title="Classes"
          value={exam.classes.map(({ name }) => name).join(", ") || "None"}
          href={{ pathname: "/exams/[examId]/classes", params }}
        />
        <Row
          title="Sheet layout"
          value={exam.layout === null ? "Not set" : "Confirmed"}
          href={{ pathname: "/exams/[examId]/layout", params }}
        />
        <Row
          title="Scanned"
          value={`${scannedCount} of ${expectedCount}`}
          href={{ pathname: "/exams/[examId]/scanned", params }}
        />
        <Row
          title="To check"
          value={toCheck === 0 ? "None" : counted(toCheck, "answer")}
          valueTone={toCheck === 0 ? "secondary" : "warning"}
          href={{ pathname: "/exams/[examId]/check", params }}
        />
        <Row
          title="Scores"
          value={Option.match(averageGrade(results), {
            onNone: () => "None yet",
            onSome: (average) => `Average ${average}`,
          })}
          href={{ pathname: "/exams/[examId]/scores", params }}
        />
        <Row
          title="Questions"
          value={Option.isSome(results.averageCorrect) ? "Analysis" : "None yet"}
          href={{ pathname: "/exams/[examId]/questions", params }}
        />
        {__DEV__ && (
          <Row
            title="Fill with made-up sheets"
            value="Development only"
            onPress={() => fillExam(exam)}
          />
        )}
        <Row title="Delete exam" titleTone="destructive" onPress={confirmDelete} />
      </PlainList>
      <View style={[styles.footer, { paddingBottom: insets.bottom + 8 }]}>
        <Host matchContents={{ vertical: true }} seedColor={colors.tint}>
          <Button
            modifiers={[controlSize("large")]}
            style={{ width: "100%" }}
            onPress={() => router.push({ pathname: "/exams/[examId]/scan", params })}
          >
            {/* On iOS the button is as wide as its text. */}
            <Text
              modifiers={[frame({ maxWidth: Infinity })]}
              textStyle={{ color: colors.onTint, fontWeight: "600" }}
            >
              Scan sheets
            </Text>
          </Button>
        </Host>
      </View>
    </>
  );
}

export default function ExamScreen() {
  return (
    <Loaded atom={examResultsAtom(useExamId())}>
      {(results) => <ExamDetails results={results} />}
    </Loaded>
  );
}

const styles = StyleSheet.create({
  footer: { paddingHorizontal: 16, paddingTop: 8 },
});
