import { Button, Host } from "@expo/ui";
import { useAtomSet } from "@effect/atom-react";
import * as Exit from "effect/Exit";
import { Stack, useRouter } from "expo-router";
import { Alert } from "react-native";

import { counted } from "../../../exams/score.ts";
import { classAtom, removeClassAtom } from "../../../storage/atoms.ts";
import type { SchoolClass } from "../../../storage/Classes.ts";
import { PlainList, Row } from "../../../ui/list.tsx";
import { Loaded } from "../../../ui/Loaded.tsx";
import { Message } from "../../../ui/Message.tsx";
import { useClassId } from "../../../ui/params.ts";

function ClassDetails({ found }: { readonly found: SchoolClass }) {
  const router = useRouter();
  const removeClass = useAtomSet(removeClassAtom, { mode: "promiseExit" });
  const sheetCount = found.students.reduce((sum, student) => sum + student.sheetCount, 0);
  const addStudents = () =>
    router.push({ pathname: "/classes/[classId]/add", params: { classId: found.id } });

  const confirmDelete = () =>
    Alert.alert(
      `Delete ${found.name}?`,
      `This also deletes ${counted(found.students.length, "student")} and ${counted(sheetCount, "scanned sheet")}. It cannot be undone.`,
      [
        { text: "Cancel", style: "cancel" },
        {
          text: "Delete",
          style: "destructive",
          onPress: async () => {
            router.back();
            if (Exit.isFailure(await removeClass(found.id))) {
              Alert.alert("The class was not deleted", "Try again.");
            }
          },
        },
      ],
    );

  return (
    <>
      <Stack.Title>{found.name}</Stack.Title>
      <Stack.Toolbar placement="right">
        <Stack.Toolbar.Button onPress={addStudents}>Add</Stack.Toolbar.Button>
      </Stack.Toolbar>
      {found.students.length === 0 ? (
        <Message title="No students yet" detail="Paste the class list, one name on each line.">
          <Host matchContents>
            <Button label="Add students" onPress={addStudents} />
          </Host>
          <Host matchContents>
            <Button label="Delete class" variant="text" onPress={confirmDelete} />
          </Host>
        </Message>
      ) : (
        <PlainList>
          {found.students.map(({ id, number, name }) => (
            <Row
              key={id}
              number={number}
              title={name}
              href={{
                pathname: "/students/[studentId]",
                params: { studentId: id, classId: found.id },
              }}
            />
          ))}
          <Row title="Delete class" titleTone="destructive" onPress={confirmDelete} />
        </PlainList>
      )}
    </>
  );
}

export default function ClassScreen() {
  return (
    <Loaded atom={classAtom(useClassId())}>{(found) => <ClassDetails found={found} />}</Loaded>
  );
}
