import {
  Canvas,
  Circle,
  DashPathEffect,
  FilterMode,
  Group,
  Image,
  matchFont,
  MipmapMode,
  Path,
  Skia,
  type SkImage,
  Text,
} from "@shopify/react-native-skia";
import { useEffect, useMemo } from "react";
import { Platform, StyleSheet, View } from "react-native";
import { GestureDetector } from "react-native-gesture-handler";
import {
  type SharedValue,
  useDerivedValue,
  useSharedValue,
  withTiming,
} from "react-native-reanimated";

import type { Box, Layout, Point, Question } from "../scanner/LayoutDetection.ts";
import { EASE_OUT } from "../ui/motion.ts";
import type { Doubtful } from "./doubts.ts";
import { distanceTo, type Corner, CORNERS, reshape, rowBox, type Size } from "./geometry.ts";
import { useSheetView } from "./useSheetView.ts";

// These lie on paper, which is light in dark mode too.
const SURE = "#15803d";
const DOUBTFUL = "#c2410c";
const QUIET = "#64748b";
const SELECTED = "#2563eb";

const NO_DOUBTS: Doubtful = { questions: new Set(), foundOptions: [], numberGrids: false };

/** What to draw over the photo. */
export interface SheetParts {
  readonly questions: ReadonlyArray<Question>;
  readonly writingFields: Layout["writingFields"];
  readonly numberGrids: Layout["numberGrids"];
  readonly nameField: number | null;
}

const outline = (boxes: ReadonlyArray<Box>) => {
  "worklet";
  const path = Skia.PathBuilder.Make();
  for (const { topLeft, topRight, bottomRight, bottomLeft } of boxes) {
    path
      .moveTo(topLeft.x, topLeft.y)
      .lineTo(topRight.x, topRight.y)
      .lineTo(bottomRight.x, bottomRight.y)
      .lineTo(bottomLeft.x, bottomLeft.y)
      .close();
  }
  return path.build();
};

/** Keeps a line equally thick at every zoom. */
const useLineWidth = (scale: SharedValue<number>, points: number) =>
  useDerivedValue(() => points / scale.get());

function Outlines({
  boxes,
  color,
  width,
}: {
  readonly boxes: ReadonlyArray<Box>;
  readonly color: string;
  readonly width: SharedValue<number>;
}) {
  const path = useMemo(() => outline(boxes), [boxes]);
  return (
    <>
      <Path path={path} color={color} opacity={0.14} />
      <Path path={path} color={color} style="stroke" strokeWidth={width} />
    </>
  );
}

const fontOf = (size: number) =>
  matchFont({
    fontFamily: Platform.OS === "ios" ? "Helvetica" : "sans-serif",
    fontSize: size,
    fontWeight: "bold",
  });

/** Where a label goes: right of a box, on the line of its print. */
const labelBeside = ({ topRight, bottomRight }: Box, size: number) => ({
  x: (topRight.x + bottomRight.x) / 2 + size * 0.35,
  y: (topRight.y + bottomRight.y) / 2 + size * 0.36,
});

const labelSize = ({ topLeft, bottomLeft }: Box) =>
  Math.hypot(bottomLeft.x - topLeft.x, bottomLeft.y - topLeft.y) * 0.62;

/** The number that the app gives each question, so that it can be compared with the print. */
function QuestionNumbers({
  questions,
  colorOf,
}: {
  readonly questions: ReadonlyArray<Question>;
  readonly colorOf: (index: number) => string;
}) {
  const size = Math.max(...questions.map(({ options: [box] }) => (box ? labelSize(box) : 0)));
  const font = useMemo(() => fontOf(size), [size]);
  return questions.map(({ number, options }, index) => {
    const last = options.at(-1);
    if (last === undefined) return null;
    const { x, y } = labelBeside(last, size);
    return (
      <Text
        // Two unclear numbers can be the same.
        // oxlint-disable-next-line react/no-array-index-key -- The position is what identifies a question.
        key={index}
        text={String(number)}
        x={x}
        y={y}
        font={font}
        color={colorOf(index)}
      />
    );
  });
}

function Handle({
  corner,
  box,
  scale,
}: {
  readonly corner: Corner;
  readonly box: SharedValue<Box | null>;
  readonly scale: SharedValue<number>;
}) {
  const cx = useDerivedValue(() => box.get()?.[corner].x ?? 0);
  const cy = useDerivedValue(() => box.get()?.[corner].y ?? 0);
  return (
    <>
      <Circle cx={cx} cy={cy} r={useLineWidth(scale, 9)} color={SELECTED} />
      <Circle cx={cx} cy={cy} r={useLineWidth(scale, 6.5)} color="#ffffff" />
    </>
  );
}

/** The question that the teacher is correcting. Its options follow the box around them. */
function OpenRow({
  options,
  from,
  box,
  scale,
}: {
  readonly options: ReadonlyArray<Box>;
  readonly from: Box;
  readonly box: SharedValue<Box | null>;
  readonly scale: SharedValue<number>;
}) {
  const row = useDerivedValue(() => outline([box.get() ?? from]));
  const inside = useDerivedValue(() => outline(reshape(options, { from, to: box.get() ?? from })));
  return (
    <>
      <Path path={row} color={SELECTED} opacity={0.12} />
      <Path path={inside} color={SELECTED} style="stroke" strokeWidth={useLineWidth(scale, 1.25)} />
      <Path path={row} color={SELECTED} style="stroke" strokeWidth={useLineWidth(scale, 2)} />
      {CORNERS.map((corner) => (
        <Handle key={corner} corner={corner} box={box} scale={scale} />
      ))}
    </>
  );
}

function WritingFields({
  fields,
  nameField,
  scale,
}: {
  readonly fields: Layout["writingFields"];
  readonly nameField: number | null;
  readonly scale: SharedValue<number>;
}) {
  const others = useMemo(
    () => outline(fields.flatMap(({ area }, index) => (index === nameField ? [] : [area]))),
    [fields, nameField],
  );
  const name = nameField === null ? undefined : fields[nameField]?.area;
  const size = name ? labelSize(name) : 1;
  const font = useMemo(() => fontOf(size), [size]);
  const quietLine = useLineWidth(scale, 1);
  const nameLine = useLineWidth(scale, 1.25);
  return (
    <>
      <Path path={others} color={QUIET} style="stroke" strokeWidth={quietLine}>
        <DashPathEffect intervals={[10, 8]} />
      </Path>
      {name && (
        <>
          <Path path={outline([name])} color={SELECTED} opacity={0.1} />
          <Path path={outline([name])} color={SELECTED} style="stroke" strokeWidth={nameLine} />
          <Text text="Name" {...labelBeside(name, size)} font={font} color={SELECTED} />
        </>
      )}
    </>
  );
}

/** Points between a finger and a box that still count as a tap on it. */
const TAP_REACH = 22;

/**
 * The photo of a sheet with the layout drawn on it. One Skia canvas draws both, so that hundreds of
 * boxes move with the photo in the same frame and stay sharp at every zoom.
 */
export function SheetView({
  image,
  photo,
  area,
  parts,
  doubtful = NO_DOUBTS,
  open,
  onQuestionTap,
  onFieldTap,
  onDragEnd,
}: {
  readonly image: SkImage;
  readonly photo: Size;
  /** The part of the canvas that no panel covers. */
  readonly area: Size;
  /** Leave it out while the scanner is still looking. */
  readonly parts: SheetParts | undefined;
  readonly doubtful?: Doubtful;
  /** The question that the teacher is correcting. */
  readonly open?: { readonly index: number; readonly box: SharedValue<Box | null> } | undefined;
  readonly onQuestionTap?: (index: number) => void;
  readonly onFieldTap?: (index: number) => void;
  readonly onDragEnd?: () => void;
}) {
  const nothingOpen = useSharedValue<Box | null>(null);
  const openQuestion = open && parts?.questions[open.index];
  const openBox = useMemo(() => openQuestion && rowBox(openQuestion.options), [openQuestion]);

  const tap = (point: Point, pixelsPerPoint: number) => {
    if (parts === undefined || open !== undefined) return;
    const targets = [
      ...parts.questions.map(({ options }, index) => ({
        box: rowBox(options),
        select: () => onQuestionTap?.(index),
      })),
      ...parts.writingFields.map(({ area: box }, index) => ({
        box,
        select: () => onFieldTap?.(index),
      })),
    ];
    let reach = TAP_REACH * pixelsPerPoint;
    let select: (() => void) | undefined;
    for (const target of targets) {
      const away = target.box ? distanceTo(target.box, point) : Infinity;
      if (away < reach) {
        reach = away;
        select = target.select;
      }
    }
    select?.();
  };

  const { transform, scale, gesture } = useSheetView({
    photo,
    area,
    openBox,
    draggedBox: open?.box ?? nothingOpen,
    onTap: tap,
    onDragEnd: () => onDragEnd?.(),
  });

  const hasParts = parts !== undefined;
  const opacity = useSharedValue(0);
  useEffect(() => {
    if (hasParts) opacity.set(withTiming(1, { duration: 200, easing: EASE_OUT }));
  }, [hasParts, opacity]);

  const line = useLineWidth(scale, 1);
  const { sure, unsure } = useMemo(() => {
    const boxesOf = (isDoubtful: boolean) =>
      (parts?.questions ?? []).flatMap(({ options }, index) => {
        if (index === open?.index) return [];
        const found = doubtful.questions.has(index)
          ? 0
          : (doubtful.foundOptions[index] ?? Infinity);
        return isDoubtful ? options.slice(found) : options.slice(0, found);
      });
    return { sure: boxesOf(false), unsure: boxesOf(true) };
  }, [parts?.questions, doubtful, open?.index]);
  const grids = useMemo(
    () => (parts?.numberGrids ?? []).flatMap(({ columns }) => columns.flat()),
    [parts?.numberGrids],
  );

  return (
    <GestureDetector gesture={gesture}>
      <View
        accessible
        accessibilityRole="image"
        accessibilityLabel="Photo of the sheet"
        style={StyleSheet.absoluteFill}
      >
        <Canvas style={StyleSheet.absoluteFill}>
          <Group transform={transform}>
            <Image
              image={image}
              x={0}
              y={0}
              width={photo.width}
              height={photo.height}
              fit="fill"
              sampling={{ filter: FilterMode.Linear, mipmap: MipmapMode.Linear }}
            />
            {parts && (
              <Group opacity={opacity}>
                {/* While one question is open, the others only help to place it. */}
                <Group opacity={open ? 0.35 : 1}>
                  <Outlines
                    boxes={grids}
                    color={doubtful.numberGrids ? DOUBTFUL : QUIET}
                    width={line}
                  />
                  <WritingFields
                    fields={parts.writingFields}
                    nameField={parts.nameField}
                    scale={scale}
                  />
                  <Outlines boxes={sure} color={SURE} width={line} />
                  <Outlines boxes={unsure} color={DOUBTFUL} width={line} />
                  <QuestionNumbers
                    questions={parts.questions}
                    colorOf={(index) =>
                      doubtful.questions.has(index) || doubtful.foundOptions[index] === 0
                        ? DOUBTFUL
                        : SURE
                    }
                  />
                </Group>
                {open && openQuestion && openBox && (
                  <OpenRow
                    options={openQuestion.options}
                    from={openBox}
                    box={open.box}
                    scale={scale}
                  />
                )}
              </Group>
            )}
          </Group>
        </Canvas>
      </View>
    </GestureDetector>
  );
}
