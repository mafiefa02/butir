import * as Predicate from "effect/Predicate";

import { type Difficulty, difficultyOf } from "./difficulty.ts";
import { type Discrimination, discriminationOf, type ScorePair } from "./discrimination.ts";
import { type Finding, findingsFor, type OptionStatistics } from "./findings.ts";
import { type Measured, measured, notMeasurable } from "./measured.ts";
import {
  type ClassId,
  type Exam,
  OptionIndex,
  QuestionNumber,
  type QuestionVersionId,
} from "./model.ts";
import { reliabilityOf } from "./reliability.ts";
import { isCorrect, scoreExam } from "./scoring.ts";
import { questionStatus, type QuestionStatus } from "./status.ts";

interface AnswerShare {
  readonly count: number;
  readonly share: number;
}

/** For the teacher's own screens. Use `combinedStatistics` for anything sent to AI. */
export interface ItemAnalysis {
  readonly number: QuestionNumber;
  readonly version: QuestionVersionId;
  readonly participants: number;
  readonly difficulty: Difficulty;
  readonly discrimination: Measured<Discrimination>;
  readonly options: ReadonlyArray<OptionStatistics>;
  readonly blank: AnswerShare;
  readonly status: QuestionStatus;
  readonly findings: ReadonlyArray<Finding>;
}

interface ExamAnalysis {
  readonly participants: number;
  readonly reliability: Measured<number>;
  readonly items: ReadonlyArray<ItemAnalysis>;
}

/** Without any student there is nothing to analyse, so the whole result is missing. */
export const analyseExam = ({
  exam,
  replacedStatuses,
}: {
  readonly exam: Exam;
  /**
   * For a question that replaced an earlier version: the new version's id, with
   * the status that the earlier version got.
   */
  readonly replacedStatuses: ReadonlyMap<QuestionVersionId, QuestionStatus["_tag"]>;
}): Measured<ExamAnalysis> => {
  const scores = scoreExam(exam);
  const participants = scores.length;
  if (participants === 0) return notMeasurable("TooFewStudents");

  const items = exam.key.map((question, position): ItemAnalysis => {
    const classes = new Map<ClassId, Array<ScorePair>>();
    const choices = Array.from({ length: question.optionCount }, () => ({ count: 0, total: 0 }));
    let correct = 0;
    let blanks = 0;
    scores.forEach(({ classId, score }, row) => {
      const answer = exam.students[row]?.answers[position];
      const point = isCorrect(question, answer) ? 1 : 0;
      correct += point;
      const pairs = classes.get(classId) ?? [];
      pairs.push({ question: point, rest: score - point });
      classes.set(classId, pairs);
      const choice = Predicate.isTagged(answer, "Chosen") ? choices[answer.option] : undefined;
      if (choice === undefined) {
        blanks += 1;
      } else {
        choice.count += 1;
        choice.total += score;
      }
    });

    const options = choices.map(({ count, total }, index): OptionStatistics => ({
      option: OptionIndex.make(index),
      isKey: index === question.correctOption,
      count,
      share: count / participants,
      averageScore: count === 0 ? notMeasurable("NobodyChoseIt") : measured(total / count),
    }));
    const facts = {
      participants,
      difficulty: difficultyOf(correct / participants),
      discrimination: discriminationOf([...classes.values()]),
      options,
    };
    return {
      number: QuestionNumber.make(position + 1),
      version: question.version,
      ...facts,
      blank: { count: blanks, share: blanks / participants },
      status: questionStatus({ ...facts, replacedStatus: replacedStatuses.get(question.version) }),
      findings: findingsFor(facts),
    };
  });

  return measured({
    participants,
    reliability: reliabilityOf({
      totals: scores.map(({ score }) => score),
      correctCounts: items.map(({ options }) => options.find(({ isKey }) => isKey)?.count ?? 0),
    }),
    items,
  });
};

export interface CombinedStatistics {
  readonly participants: number;
  readonly difficulty: Difficulty;
  readonly discrimination: Measured<Discrimination>;
  readonly options: ReadonlyArray<Omit<OptionStatistics, "averageScore">>;
  readonly blank: AnswerShare;
  readonly findings: ReadonlyArray<Finding>;
}

/**
 * The only statistics that may be sent to AI. It names every field it copies, so
 * that a field added to `ItemAnalysis` later does not leak by default. With one
 * participant the "combined" numbers are that student's answer, so there are none.
 */
export const combinedStatistics = (item: ItemAnalysis): Measured<CombinedStatistics> =>
  item.participants < 2
    ? notMeasurable("TooFewStudents")
    : measured({
        participants: item.participants,
        difficulty: item.difficulty,
        discrimination: item.discrimination,
        options: item.options.map(({ option, isKey, count, share }) => ({
          option,
          isKey,
          count,
          share,
        })),
        blank: item.blank,
        findings: item.findings,
      });
