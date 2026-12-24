import { useAtomSet } from "@effect/atom-react";
import * as Exit from "effect/Exit";
import { Stack } from "expo-router";
import { Alert } from "react-native";

import { type ExamResults, Outcome, type StudentResult } from "../../../exams/results.ts";
import { examResultsAtom, setAbsentAtom } from "../../../storage/atoms.ts";
import type { ExamStudent } from "../../../storage/Exams.ts";
import { Heading, LongList, type LongListItem, Row } from "../../../ui/list.tsx";
import { Loaded } from "../../../ui/Loaded.tsx";
import { Message } from "../../../ui/Message.tsx";
import { useExamId } from "../../../ui/params.ts";

function ScannedList({ results: { exam, students } }: { readonly results: ExamResults }) {
  const setAbsent = useAtomSet(setAbsentAtom, { mode: "promiseExit" });

  const mark = async (student: ExamStudent, absent: boolean) => {
    const saved = await setAbsent({ examId: exam.id, studentId: student.id, absent });
    if (Exit.isFailure(saved)) Alert.alert(`${student.name} was not changed`, "Try again.");
  };

  const rowFor = ({ student, outcome }: StudentResult): LongListItem => {
    const canBeAbsent = Outcome.$is("NotScanned")(outcome) || Outcome.$is("Absent")(outcome);
    return {
      key: student.id,
      row: canBeAbsent ? (
        <Row
          title={student.name}
          detail={student.code}
          value={student.absent ? "Not absent" : "Mark absent"}
          valueTone="tint"
          onPress={() => mark(student, !student.absent)}
        />
      ) : (
        <Row title={student.name} value={student.code} />
      ),
    };
  };

  const section = (title: string, members: ReadonlyArray<StudentResult>): Array<LongListItem> =>
    members.length === 0
      ? []
      : [
          { key: title, row: <Heading value={String(members.length)}>{title}</Heading> },
          ...members.map(rowFor),
        ];

  return (
    <LongList
      rows={[
        ...section(
          "Not scanned",
          students.filter(({ outcome }) => Outcome.$is("NotScanned")(outcome)),
        ),
        ...section(
          "Absent",
          students.filter(({ outcome }) => Outcome.$is("Absent")(outcome)),
        ),
        ...section(
          "Scanned",
          students.filter(
            ({ outcome }) => Outcome.$is("Scored")(outcome) || Outcome.$is("Scanned")(outcome),
          ),
        ),
      ]}
    />
  );
}

export default function ScannedScreen() {
  return (
    <>
      <Stack.Title>Scanned</Stack.Title>
      <Loaded atom={examResultsAtom(useExamId())}>
        {(results) =>
          results.students.length === 0 ? (
            <Message title="No students yet" detail="Add a class to this exam first." />
          ) : (
            <ScannedList results={results} />
          )
        }
      </Loaded>
    </>
  );
}
