import * as Arr from "effect/Array";
import * as Data from "effect/Data";

import { type Doubt, LayoutDetection, type NoLayoutReason } from "../scanner/LayoutDetection.ts";
import {
  type Counts,
  type Draft,
  draftFrom,
  misplacedQuestions,
  optionRange,
  questionsOf,
  withCounts,
  withOptionCount,
  withQuestionCount,
  withRowBox,
} from "./draft.ts";
import type { Size } from "./geometry.ts";
import type { Box } from "../scanner/LayoutDetection.ts";

/**
 * One photo on its way to a confirmed layout.
 *
 * Only `Sure` can start saving. A layout that the scanner was unsure about gets there when the
 * teacher has checked the last doubt, so no doubt can be skipped. Boxes in an impossible place
 * stop it too.
 */
export type LayoutCheck = Data.TaggedEnum<{
  Detecting: {};
  PhotoUnreadable: {};
  NotFound: { readonly reason: NoLayoutReason };
  Unsure: { readonly draft: Draft; readonly doubts: Arr.NonEmptyReadonlyArray<Doubt> };
  Sure: { readonly draft: Draft };
  /** The teacher corrects the box of one question, then goes back to where they came from. */
  Editing: { readonly index: number; readonly from: Checked };
  Saving: { readonly draft: Draft };
}>;
type Checked = Data.TaggedEnum.Value<LayoutCheck, "Unsure" | "Sure">;
export const LayoutCheck = Data.taggedEnum<LayoutCheck>();

export type LayoutCheckEvent = Data.TaggedEnum<{
  Detected: { readonly detection: LayoutDetection; readonly photo: Size };
  PhotoFailed: {};
  DoubtChecked: {};
  QuestionsChanged: { readonly by: 1 | -1 };
  OptionsChanged: { readonly by: 1 | -1 };
  /** The teacher said that the exam's numbers are right, not the sheet's. */
  ExamCountsChosen: Counts;
  NameFieldChosen: { readonly index: number };
  QuestionOpened: { readonly index: number };
  EditCancelled: {};
  EditDone: { readonly box: Box };
  SaveStarted: {};
  SaveFailed: {};
}>;
export const LayoutCheckEvent = Data.taggedEnum<LayoutCheckEvent>();

const detected = (detection: LayoutDetection, photo: Size): LayoutCheck =>
  LayoutDetection.match(detection, {
    LayoutFound: ({ layout }) => LayoutCheck.Sure({ draft: draftFrom(layout, photo) }),
    LayoutUnsure: ({ guess, doubts }) =>
      LayoutCheck.Unsure({ draft: draftFrom(guess, photo), doubts }),
    LayoutNotFound: ({ reason }) => LayoutCheck.NotFound({ reason }),
  });

/** With different numbers of options, minus takes the smallest one and plus the largest. */
const changeOptions = (draft: Draft, by: 1 | -1) => {
  const { fewest, most } = optionRange(draft);
  if (fewest !== most) return withOptionCount(draft, by === 1 ? most : fewest);
  return withOptionCount(draft, most + by);
};

const whileChecking = (state: Checked, event: LayoutCheckEvent): LayoutCheck => {
  const { draft } = state;
  const withDraft = (changed: Draft): LayoutCheck => ({ ...state, draft: changed });
  const ignore = () => state;
  return LayoutCheckEvent.$match(event, {
    DoubtChecked: () => {
      if (LayoutCheck.$is("Sure")(state)) return state;
      const doubts = state.doubts.slice(1);
      return Arr.isReadonlyArrayNonEmpty(doubts)
        ? LayoutCheck.Unsure({ draft, doubts })
        : LayoutCheck.Sure({ draft });
    },
    QuestionsChanged: ({ by }) => withDraft(withQuestionCount(draft, draft.questionCount + by)),
    OptionsChanged: ({ by }) => withDraft(changeOptions(draft, by)),
    ExamCountsChosen: (counts) => withDraft(withCounts(draft, counts)),
    NameFieldChosen: ({ index }) =>
      index in draft.writingFields
        ? withDraft({ ...draft, nameField: index, isEdited: true })
        : state,
    QuestionOpened: ({ index }) =>
      index in questionsOf(draft) ? LayoutCheck.Editing({ index, from: state }) : state,
    SaveStarted: () =>
      LayoutCheck.$is("Sure")(state) && misplacedQuestions(draft).length === 0
        ? LayoutCheck.Saving({ draft })
        : state,
    Detected: ignore,
    PhotoFailed: ignore,
    EditCancelled: ignore,
    EditDone: ignore,
    SaveFailed: ignore,
  });
};

/** An event that does not belong to the state, such as a late tap, changes nothing. */
export const layoutCheckReducer = (state: LayoutCheck, event: LayoutCheckEvent): LayoutCheck =>
  LayoutCheck.$match(state, {
    Detecting: () => {
      if (LayoutCheckEvent.$is("PhotoFailed")(event)) return LayoutCheck.PhotoUnreadable();
      return LayoutCheckEvent.$is("Detected")(event)
        ? detected(event.detection, event.photo)
        : state;
    },
    Unsure: (checked) => whileChecking(checked, event),
    Sure: (checked) => whileChecking(checked, event),
    Editing: ({ index, from }) => {
      if (LayoutCheckEvent.$is("EditCancelled")(event)) return from;
      return LayoutCheckEvent.$is("EditDone")(event)
        ? { ...from, draft: withRowBox(from.draft, index, event.box) }
        : state;
    },
    Saving: ({ draft }) =>
      LayoutCheckEvent.$is("SaveFailed")(event) ? LayoutCheck.Sure({ draft }) : state,
    PhotoUnreadable: () => state,
    NotFound: () => state,
  });
