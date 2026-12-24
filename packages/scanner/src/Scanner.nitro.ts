import type { HybridObject } from "react-native-nitro-modules";

// These types mirror core/include/butir/layout.hpp. Positions are pixels of the upright photo.

export interface Point {
  x: number;
  y: number;
}

// The corners are named as printed on the sheet, which can differ from how the photo shows them.
export interface Box {
  topLeft: Point;
  topRight: Point;
  bottomRight: Point;
  bottomLeft: Point;
}

export interface Question {
  number: number;
  options: Box[];
}

export interface WritingField {
  area: Box;
}

export interface NumberGrid {
  columns: Box[][];
}

export interface Layout {
  questions: Question[];
  writingFields: WritingField[];
  numberGrids: NumberGrid[];
}

export type Doubt =
  | "answers-may-be-cut-off"
  | "option-letters-unclear"
  | "question-numbers-unclear"
  | "some-marks-not-found"
  | "some-options-left-out"
  | "number-grid-unclear"
  | "no-identity-fields";

export type NoLayoutReason = "photo-too-small" | "photo-unclear" | "no-answer-grid";

// Nitro cannot express a literal such as `kind: "found"`, so each case has a field name that no
// other case has.
export interface LayoutFound {
  layout: Layout;
}

export interface LayoutUnsure {
  guess: Layout;
  doubts: Doubt[];
}

export interface LayoutNotFound {
  reason: NoLayoutReason;
}

export type LayoutDetection = LayoutFound | LayoutUnsure | LayoutNotFound;

export interface Scanner extends HybridObject<{ ios: "c++"; android: "c++" }> {
  readonly coreVersion: string;
  /** Rejects when the file is missing or is not a JPEG or PNG. HEIC is not supported. */
  detectLayout(photoPath: string): Promise<LayoutDetection>;
}
