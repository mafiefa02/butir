import { useAtomSet } from "@effect/atom-react";
import * as Cause from "effect/Cause";
import * as Exit from "effect/Exit";
import * as Option from "effect/Option";
import * as Predicate from "effect/Predicate";
import { useLocalSearchParams, useRouter } from "expo-router";
import { useState } from "react";
import { Alert } from "react-native";

import { counted } from "../../exams/score.ts";
import { createClassAtom, setExamClassAtom } from "../../storage/atoms.ts";
import { ExamId } from "../../storage/model.ts";
import { Field, Form } from "../../ui/form.tsx";
import { studentNames } from "../../ui/studentNames.ts";

/** Opened from an exam, the new class also sits that exam. */
export default function NewClassScreen() {
  const router = useRouter();
  const { examId } = useLocalSearchParams<{ examId?: string }>();
  const createClass = useAtomSet(createClassAtom, { mode: "promiseExit" });
  const setExamClass = useAtomSet(setExamClassAtom, { mode: "promiseExit" });
  const [name, setName] = useState("");
  const [text, setText] = useState("");
  const [nameTaken, setNameTaken] = useState(false);
  const names = studentNames(text);
  const trimmedName = name.trim();

  const submit = async () => {
    const created = await createClass({ name: trimmedName, studentNames: names });
    if (Exit.isFailure(created)) {
      const error = Cause.findErrorOption(created.cause);
      if (Option.exists(error, Predicate.isTagged("ClassNameTaken"))) setNameTaken(true);
      else Alert.alert("The class was not saved", "Try again.");
      return;
    }
    if (examId !== undefined) {
      const added = await setExamClass({
        examId: ExamId.make(examId),
        classId: created.value,
        sitsExam: true,
      });
      if (Exit.isFailure(added)) {
        Alert.alert("The class was saved, but not added to the exam", "Turn it on in the list.");
      }
    }
    router.back();
  };

  return (
    <Form title="New class" action="Create" onSubmit={trimmedName === "" ? undefined : submit}>
      <Field
        label="Name"
        placeholder="8A"
        autoFocus
        autoCorrect={false}
        autoCapitalize="characters"
        error={nameTaken ? "You already have a class with this name" : undefined}
        onChangeText={(value) => {
          setName(value);
          setNameTaken(false);
        }}
      />
      <Field
        label="Students"
        placeholder="One name on each line"
        hint={
          names.length === 0
            ? "Type or paste the list in attendance order"
            : `${counted(names.length, "student")}, numbered 1 to ${names.length}`
        }
        multiline
        autoCorrect={false}
        autoCapitalize="words"
        onChangeText={setText}
      />
    </Form>
  );
}
