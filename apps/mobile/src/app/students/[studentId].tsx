import { Button, Host } from "@expo/ui";
import { useAtomSet } from "@effect/atom-react";
import * as Cause from "effect/Cause";
import * as Exit from "effect/Exit";
import * as Option from "effect/Option";
import * as Predicate from "effect/Predicate";
import { useLocalSearchParams, useRouter } from "expo-router";
import { useState } from "react";
import { Alert, View } from "react-native";

import { counted } from "../../exams/score.ts";
import { classAtom, removeStudentAtom, updateStudentAtom } from "../../storage/atoms.ts";
import type { SchoolClass } from "../../storage/Classes.ts";
import { AttendanceNumber } from "../../storage/model.ts";
import { useColors } from "../../ui/colors.ts";
import { Field, Form } from "../../ui/form.tsx";
import { Loaded } from "../../ui/Loaded.tsx";
import { useClassId } from "../../ui/params.ts";
import { wholeNumber } from "../../ui/wholeNumber.ts";

function EditStudent({ student }: { readonly student: SchoolClass["students"][number] }) {
  const router = useRouter();
  const updateStudent = useAtomSet(updateStudentAtom, { mode: "promiseExit" });
  const removeStudent = useAtomSet(removeStudentAtom, { mode: "promiseExit" });
  const [name, setName] = useState(student.name);
  const [numberText, setNumberText] = useState(String(student.number));
  const [numberTakenBy, setNumberTakenBy] = useState<string>();
  const number = wholeNumber(numberText, { min: 1 });
  const trimmedName = name.trim();
  const isComplete = trimmedName !== "" && Option.isSome(number);

  const submit = async () => {
    if (!isComplete) return;
    const saved = await updateStudent({
      id: student.id,
      number: AttendanceNumber.make(number.value),
      name: trimmedName,
    });
    if (Exit.isSuccess(saved)) {
      router.back();
      return;
    }
    const error = Cause.findErrorOption(saved.cause);
    if (Option.isSome(error) && Predicate.isTagged(error.value, "NumberTaken")) {
      setNumberTakenBy(error.value.studentName);
    } else {
      Alert.alert("The student was not saved", "Try again.");
    }
  };

  const confirmDelete = () =>
    Alert.alert(
      `Delete ${student.name}?`,
      student.sheetCount === 0
        ? "This cannot be undone."
        : `This also deletes ${counted(student.sheetCount, "scanned sheet")}. It cannot be undone.`,
      [
        { text: "Cancel", style: "cancel" },
        {
          text: "Delete",
          style: "destructive",
          onPress: async () => {
            if (Exit.isSuccess(await removeStudent(student.id))) router.back();
            else Alert.alert("The student was not deleted", "Try again.");
          },
        },
      ],
    );

  return (
    <Form title={student.code} action="Save" onSubmit={isComplete ? submit : undefined}>
      <Field label="Name" defaultValue={student.name} autoCorrect={false} onChangeText={setName} />
      <Field
        label="Attendance number"
        defaultValue={String(student.number)}
        keyboardType="number-pad"
        error={numberTakenBy === undefined ? undefined : `${numberTakenBy} has this number`}
        onChangeText={(text) => {
          setNumberText(text);
          setNumberTakenBy(undefined);
        }}
      />
      <View style={{ paddingTop: 24, alignItems: "flex-start" }}>
        <Host matchContents seedColor={useColors().destructive}>
          <Button label="Delete student" variant="outlined" onPress={confirmDelete} />
        </Host>
      </View>
    </Form>
  );
}

export default function StudentScreen() {
  const { studentId } = useLocalSearchParams<{ studentId: string }>();
  return (
    <Loaded atom={classAtom(useClassId())}>
      {({ students }) => {
        const student = students.find(({ id }) => id === studentId);
        return student ? <EditStudent student={student} /> : null;
      }}
    </Loaded>
  );
}
