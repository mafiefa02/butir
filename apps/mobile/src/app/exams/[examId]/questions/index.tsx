import * as Predicate from "effect/Predicate";
import { Stack } from "expo-router";

import { analyseExam, type Exam, type ItemAnalysis } from "../../../../analysis/index.ts";
import {
  decimalText,
  percentText,
  reasonText,
  statusText,
} from "../../../../exams/questionText.ts";
import type { ExamResults } from "../../../../exams/results.ts";
import { counted } from "../../../../exams/score.ts";
import { examResultsAtom } from "../../../../storage/atoms.ts";
import { Heading, LongList, Row } from "../../../../ui/list.tsx";
import { Loaded } from "../../../../ui/Loaded.tsx";
import { Message } from "../../../../ui/Message.tsx";
import { NeedsScores } from "../../../../ui/NeedsScores.tsx";
import { useExamId } from "../../../../ui/params.ts";

const discriminationText = ({ discrimination }: ItemAnalysis) => {
  if (Predicate.isTagged(discrimination, "NotMeasurable")) return reasonText(discrimination.reason);
  const { correlation, range } = discrimination.value;
  const value = `Discrimination ${decimalText(correlation)}`;
  return Predicate.isTagged(range, "NotMeasurable")
    ? value
    : `${value} (${decimalText(range.value.lower)} to ${decimalText(range.value.upper)})`;
};

function QuestionList({ exam, results }: { readonly exam: Exam; readonly results: ExamResults }) {
  const analysis = analyseExam({ exam, replacedStatuses: new Map() });
  if (Predicate.isTagged(analysis, "NotMeasurable")) {
    return <Message title="No analysis yet" detail={reasonText(analysis.reason)} />;
  }
  const { items, participants, reliability } = analysis.value;
  const { toCheck } = results;
  return (
    <LongList
      rows={[
        {
          key: "reliability",
          row: (
            <Row
              title="Reliability"
              detail={
                toCheck === 0
                  ? `${counted(participants, "student")}. From 0 to 1, higher is better.`
                  : `${counted(toCheck, "answer")} to check. These numbers can change.`
              }
              detailTone={toCheck === 0 ? "secondary" : "warning"}
              value={
                Predicate.isTagged(reliability, "Measured")
                  ? decimalText(reliability.value)
                  : reasonText(reliability.reason)
              }
              valueTone="text"
            />
          ),
        },
        { key: "heading", row: <Heading value="Correct">Questions</Heading> },
        ...items.map((item) => {
          const { label, tone } = statusText(item);
          return {
            key: item.version,
            row: (
              <Row
                number={item.number}
                title={label}
                titleTone={tone === "secondary" ? "text" : tone}
                detail={discriminationText(item)}
                value={percentText(item.difficulty.correctShare)}
                valueTone="text"
                href={{
                  pathname: "/exams/[examId]/questions/[number]",
                  params: { examId: results.exam.id, number: item.number },
                }}
              />
            ),
          };
        }),
      ]}
    />
  );
}

export default function QuestionsScreen() {
  return (
    <>
      <Stack.Title>Questions</Stack.Title>
      <Loaded atom={examResultsAtom(useExamId())}>
        {(results) => (
          <NeedsScores results={results}>
            {(exam) => <QuestionList exam={exam} results={results} />}
          </NeedsScores>
        )}
      </Loaded>
    </>
  );
}
