import { useAtomSet } from "@effect/atom-react";
import * as Exit from "effect/Exit";
import * as Option from "effect/Option";
import * as Schema from "effect/Schema";
import { Stack, usePreventRemove, useNavigation, useRouter } from "expo-router";
import { memo, useCallback, useRef, useState } from "react";
import { Alert, FlatList, Pressable, StyleSheet, Text, View } from "react-native";

import { OptionIndex } from "../../../analysis/index.ts";
import { type DraftKey, DraftKeyParam } from "../../../exams/draftKey.ts";
import { optionLetter } from "../../../exams/optionLetter.ts";
import type { ExamResults } from "../../../exams/results.ts";
import { examResultsAtom, saveKeyAtom } from "../../../storage/atoms.ts";
import { useColors } from "../../../ui/colors.ts";
import { Loaded } from "../../../ui/Loaded.tsx";
import { useExamId } from "../../../ui/params.ts";
import { HeaderButtons } from "../../../ui/HeaderButtons.tsx";

const encodeDraft = Schema.encodeSync(DraftKeyParam);

const KeyRow = memo(function KeyRow({
  position,
  optionCount,
  chosen,
  onChoose,
}: {
  readonly position: number;
  readonly optionCount: number;
  readonly chosen: OptionIndex | null;
  readonly onChoose: (position: number, option: OptionIndex) => void;
}) {
  const colors = useColors();
  return (
    <View style={[styles.row, { borderBottomColor: colors.separator }]}>
      <Text style={[styles.number, { color: colors.secondaryText }]}>{position + 1}</Text>
      <View accessibilityRole="radiogroup" style={styles.options}>
        {Array.from({ length: optionCount }, (_, index) => {
          const isChosen = index === chosen;
          return (
            <Pressable
              key={index}
              accessibilityRole="radio"
              accessibilityState={{ checked: isChosen }}
              accessibilityLabel={`Question ${position + 1}, ${optionLetter(index)}`}
              onPress={() => onChoose(position, OptionIndex.make(index))}
              style={styles.target}
            >
              {({ pressed }) => (
                <View
                  style={[
                    styles.option,
                    { backgroundColor: isChosen ? colors.tint : colors.control },
                    pressed && !isChosen && { backgroundColor: colors.separator },
                  ]}
                >
                  <Text
                    maxFontSizeMultiplier={1.3}
                    style={[styles.letter, { color: isChosen ? colors.onTint : colors.text }]}
                  >
                    {optionLetter(index)}
                  </Text>
                </View>
              )}
            </Pressable>
          );
        })}
      </View>
    </View>
  );
});

/**
 * Each tap saves, until a new key could change a score. From then on the teacher sees whose score
 * changes before anything is saved.
 */
function KeyGrid({ results }: { readonly results: ExamResults }) {
  const { exam, scannedCount, scorable } = results;
  const router = useRouter();
  const navigation = useNavigation();
  const saveKey = useAtomSet(saveKeyAtom, { mode: "promiseExit" });
  const [draft, setDraft] = useState<DraftKey>(() =>
    exam.questions.map(({ correctOption }) => correctOption),
  );
  // Two quick taps can come before the next render, so the second must build on the first. It must
  // also know that the first one completed the key, because from then on a change can move scores.
  const latest = useRef(draft);
  const mustConfirm = scannedCount > 0 && Option.isSome(scorable);
  const isChanged = exam.questions.some(
    ({ correctOption }, position) => correctOption !== draft[position],
  );

  usePreventRemove(mustConfirm && isChanged, ({ data }) =>
    Alert.alert("Discard the new key?", "The old key stays.", [
      { text: "Keep editing", style: "cancel" },
      { text: "Discard", style: "destructive", onPress: () => navigation.dispatch(data.action) },
    ]),
  );

  const choose = useCallback(
    async (position: number, option: OptionIndex) => {
      const isComplete = latest.current.every((current) => current !== null);
      const next = latest.current.with(position, option);
      latest.current = next;
      setDraft(next);
      if (scannedCount > 0 && isComplete) return;
      const saved = await saveKey({ examId: exam.id, correctOptions: next });
      if (Exit.isFailure(saved)) Alert.alert("The key was not saved", "Try again.");
    },
    [exam.id, saveKey, scannedCount],
  );

  const entered = draft.filter((option) => option !== null).length;
  return (
    <>
      <Stack.Title>
        {entered === draft.length ? "Answer key" : `Answer key · ${entered} of ${draft.length}`}
      </Stack.Title>
      {mustConfirm && (
        <HeaderButtons
          isDone
          action={{
            label: "Next",
            onPress: isChanged
              ? () =>
                  router.push({
                    pathname: "/exams/[examId]/key-changes",
                    params: { examId: exam.id, key: encodeDraft(draft) },
                  })
              : undefined,
          }}
        />
      )}
      <FlatList
        contentInsetAdjustmentBehavior="automatic"
        data={exam.questions}
        extraData={draft}
        keyExtractor={({ version }) => version}
        renderItem={({ item, index }) => (
          <KeyRow
            position={index}
            optionCount={item.optionCount}
            chosen={draft[index] ?? null}
            onChoose={choose}
          />
        )}
      />
    </>
  );
}

export default function KeyScreen() {
  return (
    <Loaded atom={examResultsAtom(useExamId())}>
      {(results) => <KeyGrid results={results} />}
    </Loaded>
  );
}

const styles = StyleSheet.create({
  row: {
    flexDirection: "row",
    alignItems: "flex-start",
    paddingHorizontal: 16,
    paddingVertical: 4,
    borderBottomWidth: StyleSheet.hairlineWidth,
  },
  number: {
    width: 44,
    lineHeight: 48,
    fontSize: 17,
    fontVariant: ["tabular-nums"],
  },
  options: { flex: 1, flexDirection: "row", flexWrap: "wrap" },
  target: { width: 52, height: 48, alignItems: "center", justifyContent: "center" },
  option: {
    width: 40,
    height: 40,
    borderRadius: 20,
    alignItems: "center",
    justifyContent: "center",
  },
  letter: { fontSize: 17, fontWeight: "600" },
});
