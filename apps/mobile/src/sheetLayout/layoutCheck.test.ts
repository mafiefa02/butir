import { expect, it } from "@effect/vitest";

import { LayoutDetection } from "../scanner/LayoutDetection.ts";
import { optionRange, questionsOf } from "./draft.ts";
import { rowBox } from "./geometry.ts";
import { LayoutCheck, LayoutCheckEvent as Event, layoutCheckReducer } from "./layoutCheck.ts";
import { boxAt, makeLayout, photo } from "./testLayout.ts";

const run = (...events: ReadonlyArray<Event>) =>
  events.reduce(layoutCheckReducer, LayoutCheck.Detecting());

const layout = makeLayout([5, 5]);
const found = Event.Detected({
  detection: LayoutDetection.cases.LayoutFound.make({ layout }),
  photo,
});
const unsure = Event.Detected({
  detection: LayoutDetection.cases.LayoutUnsure.make({
    guess: layout,
    doubts: ["question-numbers-unclear", "some-marks-not-found"],
  }),
  photo,
});

it("saves a sure layout at once", () => {
  expect(run(found, Event.SaveStarted())).toMatchObject({ _tag: "Saving" });
});

it("never saves an unsure layout before every doubt is checked", () => {
  const { DoubtChecked, SaveStarted, QuestionsChanged, QuestionOpened, EditDone } = Event;
  expect(run(unsure, SaveStarted())).toMatchObject({ _tag: "Unsure" });
  expect(run(unsure, DoubtChecked(), SaveStarted())).toMatchObject({ _tag: "Unsure" });
  // Corrections do not close a doubt.
  const corrected = run(
    unsure,
    QuestionsChanged({ by: -1 }),
    QuestionOpened({ index: 0 }),
    SaveStarted(),
    EditDone({ box: boxAt(100, 100) }),
    SaveStarted(),
  );
  expect(corrected).toMatchObject({
    _tag: "Unsure",
    doubts: ["question-numbers-unclear", "some-marks-not-found"],
  });
  expect(run(unsure, DoubtChecked(), DoubtChecked(), SaveStarted())).toMatchObject({
    _tag: "Saving",
  });
});

/** Moves question 1 to a height on the photo, then saves. */
const moveFirstTo = (y: number) =>
  run(
    found,
    Event.QuestionOpened({ index: 0 }),
    Event.EditDone({ box: rowBox([boxAt(100, y), boxAt(190, y)]) ?? boxAt(100, y) }),
    Event.SaveStarted(),
  );

it("does not save while two questions share a place, or one lies outside the photo", () => {
  // Question 2 is at 240.
  expect(moveFirstTo(236)).toMatchObject({ _tag: "Sure" });
  expect(moveFirstTo(995)).toMatchObject({ _tag: "Sure" });
  expect(moveFirstTo(203)).toMatchObject({ _tag: "Saving" });
});

it("goes back to where an edit started, with or without the new box", () => {
  const opened = run(unsure, Event.QuestionOpened({ index: 3 }));
  expect(opened).toMatchObject({ _tag: "Editing", index: 3 });
  expect(layoutCheckReducer(opened, Event.EditCancelled())).toEqual(run(unsure));

  const box = boxAt(500, 500);
  const done = layoutCheckReducer(opened, Event.EditDone({ box }));
  if (!LayoutCheck.$is("Unsure")(done)) throw new Error("Expected the doubts to stay open");
  const moved = rowBox(questionsOf(done.draft)[3]?.options ?? []);
  expect(moved?.topLeft.x).toBeCloseTo(box.topLeft.x);
  expect(moved?.bottomRight.y).toBeCloseTo(box.bottomRight.y);
});

it("makes uneven questions equal, down to the smallest or up to the largest", () => {
  const uneven = Event.Detected({
    detection: LayoutDetection.cases.LayoutFound.make({
      layout: {
        ...layout,
        questions: layout.questions.map(({ number, options }) => ({
          number,
          options: number === 1 ? options.slice(0, 3) : options,
        })),
      },
    }),
    photo,
  });
  const rangeAfter = (by: 1 | -1) => {
    const state = run(uneven, Event.OptionsChanged({ by }));
    return LayoutCheck.$is("Sure")(state) ? optionRange(state.draft) : undefined;
  };
  expect(rangeAfter(-1)).toEqual({ fewest: 3, most: 3 });
  expect(rangeAfter(1)).toEqual({ fewest: 4, most: 4 });
});

it("shows no layout for a photo without one", () => {
  const notFound = Event.Detected({
    detection: LayoutDetection.cases.LayoutNotFound.make({ reason: "no-answer-grid" }),
    photo,
  });
  expect(run(notFound, Event.QuestionsChanged({ by: 1 }), Event.SaveStarted())).toEqual(
    LayoutCheck.NotFound({ reason: "no-answer-grid" }),
  );
  expect(run(Event.PhotoFailed(), found)).toEqual(LayoutCheck.PhotoUnreadable());
});
