import type { Box, Point } from "../scanner/LayoutDetection.ts";

// The functions marked as worklets also run on the UI thread, while the teacher drags a box.

export interface Size {
  readonly width: number;
  readonly height: number;
}

export type Corner = keyof Box;
export const CORNERS = [
  "topLeft",
  "topRight",
  "bottomRight",
  "bottomLeft",
] as const satisfies ReadonlyArray<Corner>;

export const mapCorners = (box: Box, change: (point: Point) => Point): Box => {
  "worklet";
  return {
    topLeft: change(box.topLeft),
    topRight: change(box.topRight),
    bottomRight: change(box.bottomRight),
    bottomLeft: change(box.bottomLeft),
  };
};

export const moveBox = (box: Box, by: Point): Box => {
  "worklet";
  return mapCorners(box, ({ x, y }) => ({ x: x + by.x, y: y + by.y }));
};

export const centerOf = ({ topLeft, topRight, bottomRight, bottomLeft }: Box): Point => {
  "worklet";
  return {
    x: (topLeft.x + topRight.x + bottomRight.x + bottomLeft.x) / 4,
    y: (topLeft.y + topRight.y + bottomRight.y + bottomLeft.y) / 4,
  };
};

export const boundsOf = ({ topLeft, topRight, bottomRight, bottomLeft }: Box) => {
  "worklet";
  const xs = [topLeft.x, topRight.x, bottomRight.x, bottomLeft.x];
  const ys = [topLeft.y, topRight.y, bottomRight.y, bottomLeft.y];
  return {
    left: Math.min(...xs),
    right: Math.max(...xs),
    top: Math.min(...ys),
    bottom: Math.max(...ys),
  };
};

/** 0 inside the box. A tilted box is much smaller than its bounds, so this follows its sides. */
export const distanceTo = (box: Box, point: Point) => {
  "worklet";
  const corners = [box.topLeft, box.topRight, box.bottomRight, box.bottomLeft];
  let isOutside = false;
  let nearest = Infinity;
  for (const [index, from] of corners.entries()) {
    const to = corners[(index + 1) % 4] ?? from;
    const along = { x: to.x - from.x, y: to.y - from.y };
    const away = { x: point.x - from.x, y: point.y - from.y };
    if (along.x * away.y - along.y * away.x < 0) isOutside = true;
    const share = (along.x * away.x + along.y * away.y) / (along.x ** 2 + along.y ** 2);
    const reached = Math.min(Math.max(share, 0), 1);
    nearest = Math.min(nearest, Math.hypot(away.x - along.x * reached, away.y - along.y * reached));
  }
  return isOutside ? nearest : 0;
};

export const isInside = (box: Box, { width, height }: Size) => {
  const { left, right, top, bottom } = boundsOf(box);
  return left >= 0 && top >= 0 && right <= width && bottom <= height;
};

/** Boxes that only touch, or overlap by a sliver because the sheet is tilted, do not count. */
export const overlap = (a: Box, b: Box) => {
  const first = boundsOf(a);
  const second = boundsOf(b);
  const width = Math.min(first.right, second.right) - Math.max(first.left, second.left);
  const height = Math.min(first.bottom, second.bottom) - Math.max(first.top, second.top);
  if (width <= 0 || height <= 0) return false;
  const smaller = Math.min(
    (first.right - first.left) * (first.bottom - first.top),
    (second.right - second.left) * (second.bottom - second.top),
  );
  return width * height > smaller * 0.2;
};

/** The box around all the options of one question, whose sides follow the print. */
export const rowBox = (options: ReadonlyArray<Box>): Box | undefined => {
  const first = options[0];
  const last = options.at(-1);
  return (
    first &&
    last && {
      topLeft: first.topLeft,
      topRight: last.topRight,
      bottomRight: last.bottomRight,
      bottomLeft: first.bottomLeft,
    }
  );
};

/** Whether the corners still go around clockwise, without a dent. A box that does not is useless. */
export const isConvex = (box: Box) => {
  "worklet";
  const corners = [box.topLeft, box.topRight, box.bottomRight, box.bottomLeft];
  return corners.every((corner, index) => {
    const next = corners[(index + 1) % 4] ?? corner;
    const afterNext = corners[(index + 2) % 4] ?? corner;
    return (
      (next.x - corner.x) * (afterNext.y - next.y) - (next.y - corner.y) * (afterNext.x - next.x) >
      0
    );
  });
};

/** The distance from a side, or less than 0 outside the box. The sides run clockwise. */
const awayFrom = (from: Point, to: Point, point: Point) => {
  "worklet";
  const area = (to.x - from.x) * (point.y - from.y) - (to.y - from.y) * (point.x - from.x);
  return area / Math.hypot(to.x - from.x, to.y - from.y);
};

/**
 * Moves boxes along when the box around them changes shape. Each point follows the nearest corners
 * the most, so the options stay evenly spread when the teacher pulls one corner.
 */
export const reshape = (
  boxes: ReadonlyArray<Box>,
  { from, to }: { readonly from: Box; readonly to: Box },
): ReadonlyArray<Box> => {
  "worklet";
  const { topLeft, topRight, bottomRight, bottomLeft } = from;
  const follow = (point: Point): Point => {
    const left = awayFrom(bottomLeft, topLeft, point);
    const right = awayFrom(topRight, bottomRight, point);
    const top = awayFrom(topLeft, topRight, point);
    const bottom = awayFrom(bottomRight, bottomLeft, point);
    const across = left / (left + right);
    const down = top / (top + bottom);
    const moved = (axis: "x" | "y") =>
      (1 - across) * (1 - down) * (to.topLeft[axis] - topLeft[axis]) +
      across * (1 - down) * (to.topRight[axis] - topRight[axis]) +
      across * down * (to.bottomRight[axis] - bottomRight[axis]) +
      (1 - across) * down * (to.bottomLeft[axis] - bottomLeft[axis]);
    return { x: point.x + moved("x"), y: point.y + moved("y") };
  };
  return boxes.map((box) => mapCorners(box, follow));
};
