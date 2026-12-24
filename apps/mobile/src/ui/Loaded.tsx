import { Button, Host } from "@expo/ui";
import { useAtomRefresh, useAtomValue } from "@effect/atom-react";
import * as Option from "effect/Option";
import * as Predicate from "effect/Predicate";
import * as AsyncResult from "effect/reactivity/AsyncResult";
import type * as Atom from "effect/reactivity/Atom";
import type { ReactNode } from "react";

import { Message } from "./Message.tsx";

const wasDeleted = Predicate.or(
  Predicate.isTagged("ExamNotFound"),
  Predicate.isTagged("ClassNotFound"),
);

/**
 * Shows what an atom loaded. Reading from the phone takes a moment too short for a spinner, so
 * nothing shows until then.
 */
export function Loaded<A, E>({
  atom,
  children,
}: {
  readonly atom: Atom.Atom<AsyncResult.AsyncResult<A, E>>;
  readonly children: (value: A) => ReactNode;
}) {
  const refresh = useAtomRefresh(atom);
  const result = useAtomValue(atom);
  if (AsyncResult.isInitial(result)) return null;
  if (AsyncResult.isSuccess(result)) return children(result.value);
  // After a delete, the screen keeps what it showed until it has closed.
  if (
    Option.exists(AsyncResult.error(result), wasDeleted) &&
    Option.isSome(result.previousSuccess)
  ) {
    return children(result.previousSuccess.value.value);
  }
  return (
    <Message title="This could not be opened" detail="It may have been deleted.">
      <Host matchContents>
        <Button label="Try again" variant="outlined" onPress={refresh} />
      </Host>
    </Message>
  );
}
