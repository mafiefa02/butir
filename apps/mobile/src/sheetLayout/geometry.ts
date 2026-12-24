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

type Projection = readonly [number, number, number, number, number, number, number, number, number];

/** Maps the square from (0, 0) to (1, 1) onto the box, as a camera sees a flat square. */
const fromSquare = ({
  topLeft: a,
  topRight: b,
  bottomRight: c,
  bottomLeft: d,
}: Box): Projection => {
  "worklet";
  const bcx = b.x - c.x;
  const bcy = b.y - c.y;
  const dcx = d.x - c.x;
  const dcy = d.y - c.y;
  const sx = a.x - b.x + c.x - d.x;
  const sy = a.y - b.y + c.y - d.y;
  const size = bcx * dcy - dcx * bcy;
  const g = (sx * dcy - dcx * sy) / size;
  const h = (bcx * sy - sx * bcy) / size;
  return [
    b.x - a.x + g * b.x,
    d.x - a.x + h * d.x,
    a.x,
    b.y - a.y + g * b.y,
    d.y - a.y + h * d.y,
    a.y,
    g,
    h,
    1,
  ];
};

const project = ([a, b, c, d, e, f, g, h, i]: Projection, { x, y }: Point): Point => {
  "worklet";
  const depth = g * x + h * y + i;
  return { x: (a * x + b * y + c) / depth, y: (d * x + e * y + f) / depth };
};

/** The inverse, apart from a scale, which `project` divides out. */
const invert = ([a, b, c, d, e, f, g, h, i]: Projection): Projection => {
  "worklet";
  return [
    e * i - f * h,
    c * h - b * i,
    b * f - c * e,
    f * g - d * i,
    a * i - c * g,
    c * d - a * f,
    d * h - e * g,
    b * g - a * h,
    a * e - b * d,
  ];
};

/** Moves boxes along when the box around them changes shape. Both shapes must be convex. */
export const reshape = (
  boxes: ReadonlyArray<Box>,
  { from, to }: { readonly from: Box; readonly to: Box },
): ReadonlyArray<Box> => {
  "worklet";
  const toSquare = invert(fromSquare(from));
  const toBox = fromSquare(to);
  return boxes.map((box) => mapCorners(box, (point) => project(toBox, project(toSquare, point))));
};
