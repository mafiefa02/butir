import { useAtomSet } from "@effect/atom-react";
import * as Exit from "effect/Exit";
import { useRouter } from "expo-router";
import { useState } from "react";
import { Alert } from "react-native";

import { counted } from "../../../exams/score.ts";
import { addStudentsAtom } from "../../../storage/atoms.ts";
import { Field, Form } from "../../../ui/form.tsx";
import { useClassId } from "../../../ui/params.ts";
import { studentNames } from "../../../ui/studentNames.ts";

export default function AddStudentsScreen() {
  const router = useRouter();
  const classId = useClassId();
  const addStudents = useAtomSet(addStudentsAtom, { mode: "promiseExit" });
  const [text, setText] = useState("");
  const names = studentNames(text);

  const submit = async () => {
    const added = await addStudents({ classId, names });
    if (Exit.isSuccess(added)) router.back();
    else Alert.alert("The students were not added", "Try again.");
  };

  return (
    <Form title="Add students" action="Add" onSubmit={names.length === 0 ? undefined : submit}>
      <Field
        label="Students"
        placeholder="One name on each line"
        hint={
          names.length === 0
            ? "New students get the next numbers"
            : counted(names.length, "new student")
        }
        autoFocus
        multiline
        autoCorrect={false}
        autoCapitalize="words"
        onChangeText={setText}
      />
    </Form>
  );
}
