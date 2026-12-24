import { useEffect, useRef } from "react";
import {
  useCompetingGestures,
  usePanGesture,
  usePinchGesture,
  useSimultaneousGestures,
  useTapGesture,
} from "react-native-gesture-handler";
import {
  type SharedValue,
  useDerivedValue,
  useSharedValue,
  withDecay,
  withTiming,
} from "react-native-reanimated";
import { scheduleOnRN, scheduleOnUI } from "react-native-worklets";

import type { Box, Point } from "../scanner/LayoutDetection.ts";
import { EASE_IN_OUT } from "../ui/motion.ts";
import {
  boundsOf,
  centerOf,
  type Corner,
  CORNERS,
  distanceTo,
  isConvex,
  mapCorners,
  moveBox,
  type Size,
} from "./geometry.ts";
import { snapToMarks } from "./snapToMarks.ts";

const MARGIN = 12;
const MOST_ZOOM = 12;
/** How near to a corner a finger must land, in points. */
const CORNER_REACH = 28;
/** A row is low, so a finger may land this far above or below it. */
const ROW_REACH = 16;
const ZOOM = { duration: 280, easing: EASE_IN_OUT };

interface View {
  readonly x: number;
  readonly y: number;
  readonly scale: number;
}

type Grip = Corner | "row";

const fitted = (photo: Size, area: Size): View => {
  const scale = Math.min(
    (area.width - 2 * MARGIN) / photo.width,
    (area.height - 2 * MARGIN) / photo.height,
  );
  return {
    x: (area.width - photo.width * scale) / 2,
    y: (area.height - photo.height * scale) / 2,
    scale,
  };
};

/** Shows a row of answers across most of the width, in the middle of the free area. */
const zoomedTo = (box: Box, area: Size): View => {
  const { left, right } = boundsOf(box);
  const scale = (area.width * 0.72) / (right - left);
  const { x, y } = centerOf(box);
  return { x: area.width / 2 - x * scale, y: area.height / 2 - y * scale, scale };
};

/** How far the photo may move on one axis. While a box is open, its row can reach the middle. */
const limits = (content: number, area: number, isEditing: boolean): [number, number] => {
  "worklet";
  if (isEditing) return [area / 2 - content, area / 2];
  if (content + 2 * MARGIN <= area) return [(area - content) / 2, (area - content) / 2];
  return [area - content - MARGIN, MARGIN];
};

const distance = (a: Point, b: Point) => {
  "worklet";
  return Math.hypot(a.x - b.x, a.y - b.y);
};

/** Past the edge of the photo, it follows the finger at half the speed. */
const pull = (value: SharedValue<number>, by: number, [low, high]: [number, number]) => {
  "worklet";
  const now = value.get();
  const isOutside = (now <= low && by < 0) || (now >= high && by > 0);
  value.set(now + (isOutside ? by / 2 : by));
};

/** What a touch takes hold of: the nearest corner within reach, or else the row. */
const gripAt = (touch: Point, box: Box, view: View): Grip | null => {
  "worklet";
  const onScreen = mapCorners(box, (point) => ({
    x: view.x + point.x * view.scale,
    y: view.y + point.y * view.scale,
  }));
  let nearest: Grip | null = null;
  let reach = CORNER_REACH;
  for (const corner of CORNERS) {
    const away = distance(touch, onScreen[corner]);
    if (away < reach) {
      nearest = corner;
      reach = away;
    }
  }
  if (nearest !== null) return nearest;
  return distanceTo(onScreen, touch) < ROW_REACH ? "row" : null;
};

/**
 * Where the photo is on the screen, and what fingers do to it. Everything here runs on the UI
 * thread, so React does not render while a finger moves.
 */
export const useSheetView = ({
  photo,
  area,
  openBox,
  draggedBox,
  onTap,
  onDragEnd,
}: {
  readonly photo: Size;
  /** The part of the screen that no panel covers. */
  readonly area: Size;
  /** The box that the teacher is correcting, as it was when they opened it. */
  readonly openBox: Box | undefined;
  /** That box as it is now. */
  readonly draggedBox: SharedValue<Box | null>;
  /** Gets a position in the photo, and how many of its pixels one point on the screen covers. */
  readonly onTap: (point: Point, pixelsPerPoint: number) => void;
  readonly onDragEnd: () => void;
}) => {
  const start = fitted(photo, area);
  const x = useSharedValue(start.x);
  const y = useSharedValue(start.y);
  const scale = useSharedValue(start.scale);
  const grip = useSharedValue<Grip | null>(null);
  /** The teacher has zoomed or moved the photo, so only they may move it back. */
  const isMoved = useSharedValue(false);
  /** What to go back to after a correction. Without a view, that is the whole photo. */
  const returnTo = useRef<{ readonly view: View | null } | null>(null);
  const isEditing = openBox !== undefined;
  const smallest = start.scale;
  const { width, height } = area;

  useEffect(() => {
    // The three must start in the same frame. Set from here, they can start in different ones, and
    // the photo then swings to the side on its way.
    const move = (view: View) => {
      "worklet";
      x.set(withTiming(view.x, ZOOM));
      y.set(withTiming(view.y, ZOOM));
      scale.set(withTiming(view.scale, ZOOM));
    };
    const goTo = (view: View) => scheduleOnUI(move, view);
    if (openBox !== undefined) {
      returnTo.current ??= {
        view: isMoved.get() ? { x: x.get(), y: y.get(), scale: scale.get() } : null,
      };
      goTo(zoomedTo(openBox, { width, height }));
    } else if (returnTo.current !== null) {
      const { view } = returnTo.current;
      returnTo.current = null;
      isMoved.set(view !== null);
      goTo(view ?? fitted(photo, { width, height }));
    } else if (!isMoved.get()) {
      // The panel below has changed its height.
      goTo(fitted(photo, { width, height }));
    }
  }, [openBox, photo, width, height, x, y, scale, isMoved]);

  const settle = (velocity: Point) => {
    "worklet";
    const [left, right] = limits(photo.width * scale.get(), width, isEditing);
    const [top, bottom] = limits(photo.height * scale.get(), height, isEditing);
    const decay = { rubberBandEffect: true, rubberBandFactor: 0.6 } as const;
    x.set(
      left === right
        ? withTiming(left, ZOOM)
        : withDecay({ ...decay, velocity: velocity.x, clamp: [left, right] }),
    );
    y.set(
      top === bottom
        ? withTiming(top, ZOOM)
        : withDecay({ ...decay, velocity: velocity.y, clamp: [top, bottom] }),
    );
  };

  const pan = usePanGesture({
    averageTouches: true,
    minDistance: 4,
    onBegin: (event) => {
      "worklet";
      const box = draggedBox.get();
      const view = { x: x.get(), y: y.get(), scale: scale.get() };
      grip.set(box === null ? null : gripAt(event, box, view));
    },
    onUpdate: ({ changeX, changeY, numberOfPointers }) => {
      "worklet";
      const box = draggedBox.get();
      const held = grip.get();
      if (box === null || held === null || numberOfPointers > 1) {
        isMoved.set(true);
        pull(x, changeX, limits(photo.width * scale.get(), width, isEditing));
        pull(y, changeY, limits(photo.height * scale.get(), height, isEditing));
        return;
      }
      const by = { x: changeX / scale.get(), y: changeY / scale.get() };
      const moved =
        held === "row"
          ? moveBox(box, by)
          : { ...box, [held]: { x: box[held].x + by.x, y: box[held].y + by.y } };
      if (isConvex(moved)) draggedBox.set(moved);
    },
    onDeactivate: ({ velocityX, velocityY }) => {
      "worklet";
      const box = draggedBox.get();
      if (box !== null && grip.get() !== null) {
        draggedBox.set(snapToMarks(box));
        scheduleOnRN(onDragEnd);
      } else {
        settle({ x: velocityX, y: velocityY });
      }
    },
  });

  const pinch = usePinchGesture({
    onUpdate: ({ scaleChange, focalX, focalY }) => {
      "worklet";
      const before = scale.get();
      const after = Math.min(Math.max(before * scaleChange, smallest * 0.7), smallest * MOST_ZOOM);
      x.set(focalX - ((focalX - x.get()) * after) / before);
      y.set(focalY - ((focalY - y.get()) * after) / before);
      scale.set(after);
      isMoved.set(true);
    },
    onDeactivate: () => {
      "worklet";
      if (scale.get() >= smallest) {
        settle({ x: 0, y: 0 });
        return;
      }
      isMoved.set(false);
      scale.set(withTiming(start.scale, ZOOM));
      x.set(withTiming(start.x, ZOOM));
      y.set(withTiming(start.y, ZOOM));
    },
  });

  const tap = useTapGesture({
    onActivate: (event) => {
      "worklet";
      const point = {
        x: (event.x - x.get()) / scale.get(),
        y: (event.y - y.get()) / scale.get(),
      };
      scheduleOnRN(onTap, point, 1 / scale.get());
    },
  });

  return {
    scale,
    transform: useDerivedValue(() => [
      { translateX: x.get() },
      { translateY: y.get() },
      { scale: scale.get() },
    ]),
    gesture: useCompetingGestures(useSimultaneousGestures(pan, pinch), tap),
  };
};
