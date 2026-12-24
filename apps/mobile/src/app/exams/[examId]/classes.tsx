import { Button, Host } from "@expo/ui";
import { useAtomSet, useAtomValue } from "@effect/atom-react";
import * as Cause from "effect/Cause";
import * as Exit from "effect/Exit";
import * as Option from "effect/Option";
import * as Predicate from "effect/Predicate";
import * as AsyncResult from "effect/reactivity/AsyncResult";
import { Stack, useRouter } from "expo-router";
import { Alert } from "react-native";

import type { ClassId } from "../../../analysis/index.ts";
import { counted } from "../../../exams/score.ts";
import { classesAtom, examResultsAtom, setExamClassAtom } from "../../../storage/atoms.ts";
import { PlainList, SwitchRow } from "../../../ui/list.tsx";
import { Loaded } from "../../../ui/Loaded.tsx";
import { Message } from "../../../ui/Message.tsx";
import { useExamId } from "../../../ui/params.ts";

export default function ExamClassesScreen() {
  const router = useRouter();
  const examId = useExamId();
  const results = useAtomValue(examResultsAtom(examId));
  const setExamClass = useAtomSet(setExamClassAtom, { mode: "promiseExit" });
  const newClass = () => router.push({ pathname: "/classes/new", params: { examId } });

  const choose = async (classId: ClassId, sitsExam: boolean) => {
    const saved = await setExamClass({ examId, classId, sitsExam });
    if (Exit.isSuccess(saved)) return;
    const error = Cause.findErrorOption(saved.cause);
    if (Option.isSome(error) && Predicate.isTagged(error.value, "ClassHasSheets")) {
      Alert.alert(
        `${error.value.className} stays on this exam`,
        "Some of its sheets are already scanned.",
      );
    } else {
      Alert.alert("The class was not changed", "Try again.");
    }
  };

  return (
    <>
      <Stack.Title>Classes</Stack.Title>
      <Stack.Toolbar placement="right">
        <Stack.Toolbar.Button onPress={newClass}>New</Stack.Toolbar.Button>
      </Stack.Toolbar>
      <Loaded atom={classesAtom}>
        {(classes) => {
          if (classes.length === 0) {
            return (
              <Message title="No classes yet" detail="Create a class and paste its student names.">
                <Host matchContents>
                  <Button label="New class" onPress={newClass} />
                </Host>
              </Message>
            );
          }
          if (!AsyncResult.isSuccess(results)) return null;
          const chosen = new Set(results.value.exam.classes.map(({ id }) => id));
          return (
            <PlainList>
              {classes.map(({ id, name, studentCount }) => (
                <SwitchRow
                  key={id}
                  title={name}
                  detail={counted(studentCount, "student")}
                  value={chosen.has(id)}
                  onChange={(sitsExam) => choose(id, sitsExam)}
                />
              ))}
            </PlainList>
          );
        }}
      </Loaded>
    </>
  );
}
