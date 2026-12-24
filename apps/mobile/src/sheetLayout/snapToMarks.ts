import type { Box } from "../scanner/LayoutDetection.ts";

/**
 * Where a box lands when the teacher lets go of it. The scanner does not tell the app where the
 * printed marks are yet, so the box stays where it was dropped.
 */
export const snapToMarks = (box: Box): Box => {
  "worklet";
  return box;
};
