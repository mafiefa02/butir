import { useAtomSet } from "@effect/atom-react";
import * as Exit from "effect/Exit";
import * as Option from "effect/Option";
import { useRouter } from "expo-router";
import { useState } from "react";
import { Alert } from "react-native";

import { optionLetter } from "../../exams/optionLetter.ts";
import { createExamAtom } from "../../storage/atoms.ts";
import { Field, Form } from "../../ui/form.tsx";
import { wholeNumber } from "../../ui/wholeNumber.ts";

export default function NewExamScreen() {
  const router = useRouter();
  const createExam = useAtomSet(createExamAtom, { mode: "promiseExit" });
  const [name, setName] = useState("");
  const [questions, setQuestions] = useState("");
  const [options, setOptions] = useState("4");

  const questionCount = wholeNumber(questions, { min: 1 });
  const optionCount = wholeNumber(options, { min: 2 });
  const trimmedName = name.trim();
  const isComplete =
    trimmedName !== "" && Option.isSome(questionCount) && Option.isSome(optionCount);

  const submit = async () => {
    if (!isComplete) return;
    const created = await createExam({
      name: trimmedName,
      questionCount: questionCount.value,
      optionCount: optionCount.value,
    });
    if (Exit.isFailure(created)) {
      Alert.alert("The exam was not saved", "Try again.");
      return;
    }
    router.replace({ pathname: "/exams/[examId]", params: { examId: created.value } });
  };

  return (
    <Form title="New exam" action="Create" onSubmit={isComplete ? submit : undefined}>
      <Field label="Name" placeholder="Science mid-term" autoFocus onChangeText={setName} />
      <Field
        label="Number of questions"
        placeholder="40"
        keyboardType="number-pad"
        onChangeText={setQuestions}
      />
      <Field
        label="Options for each question"
        hint={Option.match(optionCount, {
          onNone: () => "At least 2",
          onSome: (count) => `A to ${optionLetter(count - 1)}`,
        })}
        defaultValue={options}
        keyboardType="number-pad"
        onChangeText={setOptions}
      />
    </Form>
  );
}
