import * as Match from "effect/Match";
import * as Predicate from "effect/Predicate";

import type { Finding, ItemAnalysis, Measured } from "../analysis/index.ts";
import { optionLetter } from "./optionLetter.ts";

type Reason = Extract<Measured<unknown>, { readonly _tag: "NotMeasurable" }>["reason"];

const REASONS: Record<Reason, string> = {
  TooFewStudents: "Too few students",
  SingleQuestion: "The exam has only one question",
  SameQuestionScore: "In each class, everyone got the same result on this question",
  SameRestScore: "In each class, everyone got the same score on the other questions",
  SameTotalScore: "Everyone got the same score",
  PerfectCorrelation: "The scores match this question exactly, so there is no range",
  NobodyChoseIt: "Nobody chose it",
};

export const reasonText = (reason: Reason) => REASONS[reason];

export const percentText = (share: number) => `${Math.round(100 * share)}%`;

export const decimalText = (value: number) => {
  const rounded = value.toFixed(2);
  return rounded === "-0.00" ? "0.00" : rounded.replace("-", "−");
};

interface StatusText {
  readonly label: string;
  readonly tone: "secondary" | "warning" | "success";
  readonly explanation: string;
}

export const statusText = ({ status, discrimination }: ItemAnalysis) =>
  Match.valueTags(status, {
    CannotBeJudged: (): StatusText => ({
      label: "Cannot be judged",
      tone: "secondary",
      explanation: Predicate.isTagged(discrimination, "NotMeasurable")
        ? `${reasonText(discrimination.reason)}.`
        : "There is not enough to go on.",
    }),
    CheckKey: (): StatusText => ({
      label: "Check the key",
      tone: "warning",
      explanation:
        "Weaker students did better here than stronger ones. The key may be wrong, or the question may have two meanings.",
    }),
    UseForMastery: (): StatusText => ({
      label: "Very easy",
      tone: "secondary",
      explanation:
        "Almost everyone was correct. Keep it if it checks something all students must know.",
    }),
    EarlyIndication: ({ verdict }): StatusText =>
      verdict === "LooksGood"
        ? {
            label: "Looks good",
            tone: "success",
            explanation: "An early sign. 100 students or more give a firm result.",
          }
        : {
            label: "Needs checking",
            tone: "warning",
            explanation:
              "It hardly tells strong and weak students apart. This is an early sign: 100 students or more give a firm result.",
          },
    Use: (): StatusText => ({
      label: "Use",
      tone: "success",
      explanation: "It tells strong and weak students apart.",
    }),
    Revise: (): StatusText => ({
      label: "Revise",
      tone: "warning",
      explanation: "It does not clearly tell strong and weak students apart.",
    }),
  });

export const findingText = (finding: Finding) =>
  Match.valueTags(finding, {
    NegativeDiscrimination: () => "Check the answer key, and look for a double meaning.",
    DistractorRarelyChosen: ({ option }) =>
      `Almost nobody chose ${optionLetter(option)}. Replace it with a mistake that students really make.`,
    DistractorChosenByStrongerStudents: ({ option }) =>
      `Students who chose ${optionLetter(option)} scored higher than those who chose the key. Check whether ${optionLetter(option)} is also correct.`,
    Hard: () =>
      "The question is hard. Check that the wording is clear and that you taught the material.",
    Easy: () => "The question is easy. Make it harder only if it should ask for more.",
  });
