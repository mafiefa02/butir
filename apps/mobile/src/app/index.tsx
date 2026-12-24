import { Button, Host } from "@expo/ui";
import { useAtomValue } from "@effect/atom-react";
import * as Option from "effect/Option";
import * as AsyncResult from "effect/reactivity/AsyncResult";
import { Stack, useRouter } from "expo-router";

import { averageGrade, counted } from "../exams/score.ts";
import type { ExamResults } from "../exams/results.ts";
import { examResultsAtom, examsAtom } from "../storage/atoms.ts";
import type { ExamSummary } from "../storage/Exams.ts";
import { PlainList, Row } from "../ui/list.tsx";
import { Loaded } from "../ui/Loaded.tsx";
import { Message } from "../ui/Message.tsx";

/** What the teacher has to do next, or the average when nothing is left. */
const examState = (results: ExamResults) => {
  if (results.toCheck > 0)
    return { value: `${results.toCheck} to check`, valueTone: "warning" } as const;
  if (results.keyedCount < results.exam.questions.length) return { value: "No key yet" };
  return {
    value: Option.match(averageGrade(results), {
      onNone: () => "Not scanned",
      onSome: (average) => `Avg ${average}`,
    }),
  };
};

function ExamRow({ exam }: { readonly exam: ExamSummary }) {
  const results = useAtomValue(examResultsAtom(exam.id));
  const classes = exam.classNames.length === 0 ? "No class" : exam.classNames.join(", ");
  return (
    <Row
      title={exam.name}
      detail={`${classes} · ${counted(exam.questionCount, "question")}`}
      {...(AsyncResult.isSuccess(results) && examState(results.value))}
      href={{ pathname: "/exams/[examId]", params: { examId: exam.id } }}
    />
  );
}

export default function ExamsScreen() {
  const router = useRouter();
  const newExam = () => router.push("/exams/new");
  return (
    <>
      <Stack.Title large>Exams</Stack.Title>
      <Stack.Toolbar placement="left">
        <Stack.Toolbar.Button onPress={() => router.push("/classes")}>Classes</Stack.Toolbar.Button>
      </Stack.Toolbar>
      <Stack.Toolbar placement="right">
        <Stack.Toolbar.Button onPress={newExam}>New</Stack.Toolbar.Button>
      </Stack.Toolbar>
      <Loaded atom={examsAtom}>
        {(exams) =>
          exams.length === 0 ? (
            <Message
              title="No exams yet"
              detail="Create an exam, enter its answer key, then scan the sheets."
            >
              <Host matchContents>
                <Button label="New exam" onPress={newExam} />
              </Host>
            </Message>
          ) : (
            <PlainList>
              {exams.map((exam) => (
                <ExamRow key={exam.id} exam={exam} />
              ))}
            </PlainList>
          )
        }
      </Loaded>
    </>
  );
}
