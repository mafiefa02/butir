import { Stack } from "expo-router";

import { Message } from "../../../ui/Message.tsx";

export default function SheetLayoutScreen() {
  return (
    <>
      <Stack.Title>Sheet layout</Stack.Title>
      <Message
        title="Not built yet"
        detail="The app will find the answers on the first sheet, and you will confirm them."
      />
    </>
  );
}
