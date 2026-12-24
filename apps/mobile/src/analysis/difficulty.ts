export interface Difficulty {
  /** The share of students who were correct, so a high number is an easy question. */
  readonly correctShare: number;
  readonly level: "Hard" | "Medium" | "Easy";
}

export const difficultyOf = (correctShare: number): Difficulty => {
  if (correctShare < 0.3) return { correctShare, level: "Hard" };
  if (correctShare > 0.7) return { correctShare, level: "Easy" };
  return { correctShare, level: "Medium" };
};
