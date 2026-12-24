import { Stack } from "expo-router";

import { Message } from "../../../ui/Message.tsx";

export default function CheckScreen() {
  return (
    <>
      <Stack.Title>To check</Stack.Title>
      <Message title="Not built yet" detail="Unclear answers will wait here for you." />
    </>
  );
}
