import * as Predicate from "effect/Predicate";
import { Stack, useLocalSearchParams } from "expo-router";
import type { ReactNode } from "react";
import { ScrollView, StyleSheet, Text, View } from "react-native";

import { analyseExam, type ItemAnalysis } from "../../../../analysis/index.ts";
import { optionLetter } from "../../../../exams/optionLetter.ts";
import {
  decimalText,
  findingText,
  percentText,
  reasonText,
  statusText,
} from "../../../../exams/questionText.ts";
import { counted, grade } from "../../../../exams/score.ts";
import { examResultsAtom } from "../../../../storage/atoms.ts";
import { useColors } from "../../../../ui/colors.ts";
import { Loaded } from "../../../../ui/Loaded.tsx";
import { NeedsScores } from "../../../../ui/NeedsScores.tsx";
import { useExamId } from "../../../../ui/params.ts";

function Section({ title, children }: { readonly title: string; readonly children: ReactNode }) {
  return (
    <View style={styles.section}>
      <Text accessibilityRole="header" style={[styles.sectionTitle, { color: useColors().text }]}>
        {title}
      </Text>
      {children}
    </View>
  );
}

function Choice({
  label,
  isKey,
  count,
  share,
  note,
}: {
  readonly label: string;
  readonly isKey: boolean;
  readonly count: number;
  readonly share: number;
  readonly note: string;
}) {
  const colors = useColors();
  return (
    <View accessible style={styles.choice}>
      <View style={styles.line}>
        <Text style={[styles.body, isKey && styles.strong, { color: colors.text }]}>
          {isKey ? `${label} · key` : label}
        </Text>
        <Text style={[styles.body, styles.number, { color: colors.text }]}>
          {percentText(share)}
        </Text>
      </View>
      <View style={[styles.track, { backgroundColor: colors.control }]}>
        <View
          style={[
            styles.bar,
            {
              width: `${100 * share}%`,
              backgroundColor: isKey ? colors.tint : colors.secondaryText,
            },
          ]}
        />
      </View>
      <Text style={[styles.small, { color: colors.secondaryText }]}>
        {`${counted(count, "student")}${note}`}
      </Text>
    </View>
  );
}

function QuestionDetails({
  item,
  toCheck,
  questionCount,
}: {
  readonly item: ItemAnalysis;
  readonly toCheck: number;
  readonly questionCount: number;
}) {
  const colors = useColors();
  const body = [styles.body, { color: colors.text }];
  const small = [styles.small, { color: colors.secondaryText }];
  const status = statusText(item.status);
  const { discrimination, difficulty, options, blank, findings } = item;
  return (
    <ScrollView contentInsetAdjustmentBehavior="automatic" contentContainerStyle={styles.screen}>
      <Text
        style={[
          styles.status,
          { color: status.tone === "secondary" ? colors.text : colors[status.tone] },
        ]}
      >
        {status.label}
      </Text>
      <Text style={body}>{status.explanation}</Text>
      {toCheck > 0 && (
        <Text style={[styles.small, { color: colors.warning }]}>
          {`${counted(toCheck, "answer")} in this exam to check. These numbers can change.`}
        </Text>
      )}

      {findings.length > 0 && (
        <Section title="What to do">
          {findings.map((finding) => (
            <Text key={findingText(finding)} style={body}>
              {findingText(finding)}
            </Text>
          ))}
        </Section>
      )}

      <Section title="Answers">
        {options.map(({ option, isKey, count, share, averageScore }) => (
          <Choice
            key={option}
            label={optionLetter(option)}
            isKey={isKey}
            count={count}
            share={share}
            note={
              Predicate.isTagged(averageScore, "Measured")
                ? `, average ${grade(averageScore.value, questionCount)}`
                : ""
            }
          />
        ))}
        <Choice
          // An open doubt counts as blank until the teacher checks it.
          label={toCheck === 0 ? "Blank" : "Blank or not checked"}
          isKey={false}
          count={blank.count}
          share={blank.share}
          note=""
        />
      </Section>

      <Section title="Difficulty">
        <Text style={body}>
          {`${percentText(difficulty.correctShare)} of students were correct. ${difficulty.level}.`}
        </Text>
      </Section>

      <Section title="Discrimination">
        {Predicate.isTagged(discrimination, "NotMeasurable") ? (
          <Text style={body}>{`Cannot be calculated. ${reasonText(discrimination.reason)}.`}</Text>
        ) : (
          <>
            <Text style={body}>
              {Predicate.isTagged(discrimination.value.range, "Measured")
                ? `${decimalText(discrimination.value.correlation)}, and with 95% certainty between ${decimalText(discrimination.value.range.value.lower)} and ${decimalText(discrimination.value.range.value.upper)}.`
                : `${decimalText(discrimination.value.correlation)}. ${reasonText(discrimination.value.range.reason)}.`}
            </Text>
            <Text style={small}>
              How well the question tells strong and weak students apart. 0.20 or more is good.
              Below 0, weaker students did better.
            </Text>
          </>
        )}
      </Section>
    </ScrollView>
  );
}

export default function QuestionScreen() {
  const { number } = useLocalSearchParams<{ number: string }>();
  return (
    <>
      <Stack.Title>{`Question ${number}`}</Stack.Title>
      <Loaded atom={examResultsAtom(useExamId())}>
        {(results) => (
          <NeedsScores results={results}>
            {(exam) => {
              const analysis = analyseExam({ exam, replacedStatuses: new Map() });
              if (Predicate.isTagged(analysis, "NotMeasurable")) return null;
              const item = analysis.value.items.find((other) => String(other.number) === number);
              return item ? (
                <QuestionDetails
                  item={item}
                  toCheck={results.toCheck}
                  questionCount={exam.key.length}
                />
              ) : null;
            }}
          </NeedsScores>
        )}
      </Loaded>
    </>
  );
}

const styles = StyleSheet.create({
  screen: { padding: 16, gap: 8 },
  status: { fontSize: 22, fontWeight: "600" },
  body: { fontSize: 17, lineHeight: 23 },
  small: { fontSize: 15, lineHeight: 20 },
  strong: { fontWeight: "600" },
  number: { fontVariant: ["tabular-nums"] },
  section: { marginTop: 20, gap: 8 },
  sectionTitle: { fontSize: 17, fontWeight: "600" },
  choice: { gap: 4, paddingBottom: 6 },
  line: { flexDirection: "row", justifyContent: "space-between" },
  track: { height: 6, borderRadius: 3, overflow: "hidden" },
  bar: { height: 6 },
});
