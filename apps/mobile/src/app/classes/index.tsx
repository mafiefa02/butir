import { Stack, useRouter } from "expo-router";

import { counted } from "../../exams/score.ts";
import { classesAtom } from "../../storage/atoms.ts";
import { PlainList, Row } from "../../ui/list.tsx";
import { Loaded } from "../../ui/Loaded.tsx";
import { Message } from "../../ui/Message.tsx";
import { HeaderButtons } from "../../ui/HeaderButtons.tsx";
import { ActionButton } from "../../ui/ActionButton.tsx";

export default function ClassesScreen() {
  const router = useRouter();
  const newClass = () => router.push("/classes/new");
  return (
    <>
      <Stack.Title>Classes</Stack.Title>
      <HeaderButtons action={{ label: "New", onPress: newClass }} />
      <Loaded atom={classesAtom}>
        {(classes) =>
          classes.length === 0 ? (
            <Message title="No classes yet" detail="Create a class and paste its student names.">
              <ActionButton label="New class" onPress={newClass} />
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
