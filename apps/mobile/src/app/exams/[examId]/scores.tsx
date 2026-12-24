import * as Option from "effect/Option";
import { Stack } from "expo-router";

import { type ExamResults, Outcome, type StudentResult } from "../../../exams/results.ts";
import { averageGrade, counted, grade } from "../../../exams/score.ts";
import { examResultsAtom } from "../../../storage/atoms.ts";
import type { ClassRef } from "../../../storage/model.ts";
import { Heading, LongList, type LongListItem, Row } from "../../../ui/list.tsx";
import { Loaded } from "../../../ui/Loaded.tsx";
import { NeedsScores } from "../../../ui/NeedsScores.tsx";
import { useExamId } from "../../../ui/params.ts";

const scoreRow = ({ student, outcome }: StudentResult, questionCount: number): LongListItem => {
  const { number, name } = student;
  return {
    key: student.id,
    row: Outcome.$match(outcome, {
      Scored: ({ correct, toCheck }) => (
        <Row
          number={number}
          title={name}
          {...(toCheck > 0 && {
            detail: `${counted(toCheck, "answer")} to check`,
            detailTone: "warning",
          })}
          value={String(grade(correct, questionCount))}
          valueTone={toCheck === 0 ? "text" : "warning"}
        />
      ),
      Scanned: () => <Row number={number} title={name} value="No key yet" />,
      NotScanned: () => <Row number={number} title={name} value="Not scanned" />,
      Absent: () => <Row number={number} title={name} value="Absent" />,
    }),
  };
};

function ScoreList({ results }: { readonly results: ExamResults }) {
  const { exam, students, scannedCount, expectedCount, toCheck } = results;
  const classRows = ({ id, name }: ClassRef): Array<LongListItem> => [
    { key: id, row: <Heading>{name}</Heading> },
    ...students
      .filter(({ student }) => student.classId === id)
      .map((result) => scoreRow(result, exam.questions.length)),
  ];
  return (
    <LongList
      rows={[
        {
          key: "average",
          row: (
            <Row
              title={`Average ${Option.getOrElse(averageGrade(results), () => "–")}`}
              detail={
                toCheck === 0
                  ? `Out of 100, from ${scannedCount} of ${counted(expectedCount, "student")}`
                  : `${counted(toCheck, "answer")} to check. Scores can still go up.`
              }
              detailTone={toCheck === 0 ? "secondary" : "warning"}
            />
          ),
        },
        ...exam.classes.flatMap(classRows),
      ]}
    />
  );
}

export default function ScoresScreen() {
  return (
    <>
      <Stack.Title>Scores</Stack.Title>
      <Loaded atom={examResultsAtom(useExamId())}>
        {(results) => (
          <NeedsScores results={results}>{() => <ScoreList results={results} />}</NeedsScores>
        )}
      </Loaded>
    </>
  );
}
