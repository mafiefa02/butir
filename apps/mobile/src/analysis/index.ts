export {
  analyseExam,
  combinedStatistics,
  type CombinedStatistics,
  type ItemAnalysis,
} from "./analysis.ts";
export type { Finding } from "./findings.ts";
export type { Measured } from "./measured.ts";
export * from "./model.ts";
export { changeKey, KeyDoesNotFitExam, scoreExam } from "./scoring.ts";
export type { QuestionStatus } from "./status.ts";
