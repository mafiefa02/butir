import { Button, Host } from "@expo/ui";
import * as Option from "effect/Option";
import { useRouter } from "expo-router";
import type { ReactNode } from "react";

import type { Exam } from "../analysis/index.ts";
import type { ExamResults } from "../exams/results.ts";
import { Message } from "./Message.tsx";

/** Says what is missing while an exam has no scores. */
export function NeedsScores({
  results: { exam, keyedCount, scannedCount, scorable },
  children,
}: {
  readonly results: ExamResults;
  readonly children: (scorable: Exam) => ReactNode;
}) {
  const router = useRouter();
  if (Option.isNone(scorable)) {
    return (
      <Message
        title="The answer key is not complete"
        detail={`${keyedCount} of ${exam.questions.length} questions have an answer.`}
      >
        <Host matchContents>
          <Button
            label="Enter the key"
            onPress={() =>
              router.push({ pathname: "/exams/[examId]/key", params: { examId: exam.id } })
            }
          />
        </Host>
      </Message>
    );
  }
  if (scannedCount === 0) {
    return <Message title="No sheets yet" detail="Scan the sheets to see the results." />;
  }
  return children(scorable.value);
}
