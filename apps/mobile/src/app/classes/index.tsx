import { Button, Host } from "@expo/ui";
import { Stack, useRouter } from "expo-router";

import { counted } from "../../exams/score.ts";
import { classesAtom } from "../../storage/atoms.ts";
import { PlainList, Row } from "../../ui/list.tsx";
import { Loaded } from "../../ui/Loaded.tsx";
import { Message } from "../../ui/Message.tsx";

export default function ClassesScreen() {
  const router = useRouter();
  const newClass = () => router.push("/classes/new");
  return (
    <>
      <Stack.Title>Classes</Stack.Title>
      <Stack.Toolbar placement="right">
        <Stack.Toolbar.Button onPress={newClass}>New</Stack.Toolbar.Button>
      </Stack.Toolbar>
      <Loaded atom={classesAtom}>
        {(classes) =>
          classes.length === 0 ? (
            <Message title="No classes yet" detail="Create a class and paste its student names.">
              <Host matchContents>
                <Button label="New class" onPress={newClass} />
              </Host>
            </Message>
          ) : (
            <PlainList>
              {classes.map(({ id, name, studentCount }) => (
                <Row
                  key={id}
                  title={name}
                  value={counted(studentCount, "student")}
                  href={{ pathname: "/classes/[classId]", params: { classId: id } }}
                />
              ))}
            </PlainList>
          )
        }
      </Loaded>
    </>
  );
}
