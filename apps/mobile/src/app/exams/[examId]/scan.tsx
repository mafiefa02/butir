import { Stack } from "expo-router";

import { Message } from "../../../ui/Message.tsx";

export default function ScanScreen() {
  return (
    <>
      <Stack.Title>Scan sheets</Stack.Title>
      <Message title="Not built yet" detail="The camera will open here." />
    </>
  );
}
