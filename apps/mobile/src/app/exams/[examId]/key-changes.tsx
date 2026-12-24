import { useAtomSet } from "@effect/atom-react";
import * as Exit from "effect/Exit";
import * as Option from "effect/Option";
import * as Result from "effect/Result";
import * as Schema from "effect/Schema";
import { Stack, useLocalSearchParams, useRouter } from "expo-router";
import { Alert } from "react-native";

import { type DraftKey, DraftKeyParam } from "../../../exams/draftKey.ts";
import { optionLetter } from "../../../exams/optionLetter.ts";
import { type ExamResults, keyChangePreview } from "../../../exams/results.ts";
import { grade } from "../../../exams/score.ts";
import { examResultsAtom, saveKeyAtom } from "../../../storage/atoms.ts";
import { Heading, LongList, Row } from "../../../ui/list.tsx";
import { Loaded } from "../../../ui/Loaded.tsx";
import { Message } from "../../../ui/Message.tsx";
import { useExamId } from "../../../ui/params.ts";

const letterOf = (option: number | null | undefined) =>
  option === null || option === undefined ? "–" : optionLetter(option);

function KeyChanges({
  results,
  draft,
}: {
  readonly results: ExamResults;
  readonly draft: DraftKey;
}) {
  const router = useRouter();
  const saveKey = useAtomSet(saveKeyAtom, { mode: "promiseExit" });
  const { exam } = results;
  const preview = Option.flatMap(keyChangePreview(results, draft), Result.getSuccess);
  if (Option.isNone(preview)) {
    return <Message title="This key does not fit the exam" detail="Go back and enter it again." />;
  }
  const changes = preview.value;

  const save = async () => {
    const saved = await saveKey({ examId: exam.id, correctOptions: draft });
    if (Exit.isSuccess(saved)) router.back();
    else Alert.alert("The key was not saved", "Try again.");
  };

  return (
    <>
      <Stack.Toolbar placement="right">
        <Stack.Toolbar.Button variant="done" onPress={save}>
          Save key
        </Stack.Toolbar.Button>
      </Stack.Toolbar>
      <LongList
        rows={[
          { key: "key", row: <Heading>New key</Heading> },
          ...exam.questions.flatMap(({ version, correctOption }, position) =>
            correctOption === draft[position]
              ? []
              : [
                  {
                    key: version,
                    row: (
                      <Row
                        number={position + 1}
                        title={`${letterOf(correctOption)} → ${letterOf(draft[position])}`}
                      />
                    ),
                  },
                ],
          ),
          {
            key: "scores",
            row: (
              <Heading value={`${changes.length} of ${results.scannedCount}`}>
                Scores that change
              </Heading>
            ),
          },
          ...changes.map(({ student, before, after }) => ({
            key: student.id,
            row: (
              <Row
                title={student.name}
                detail={student.code}
                value={`${grade(before, exam.questions.length)} → ${grade(after, exam.questions.length)}`}
                valueTone={after > before ? "success" : "warning"}
              />
            ),
          })),
        ]}
      />
    </>
  );
}

export default function KeyChangesScreen() {
  const { key } = useLocalSearchParams<{ key: string }>();
  const draft = Schema.decodeOption(DraftKeyParam)(key);
  return (
    <>
      <Stack.Title>Check the new key</Stack.Title>
      <Loaded atom={examResultsAtom(useExamId())}>
        {(results) => (
          <KeyChanges results={results} draft={Option.getOrElse(draft, (): DraftKey => [])} />
        )}
      </Loaded>
    </>
  );
}
