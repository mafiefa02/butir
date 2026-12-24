import * as Haptics from "expo-haptics";
import { type ReactNode, useState } from "react";
import {
  type LayoutChangeEvent,
  Pressable,
  ScrollView,
  StyleSheet,
  Text,
  View,
} from "react-native";
import Animated, { useReducedMotion } from "react-native-reanimated";
import { useSafeAreaInsets } from "react-native-safe-area-context";

import { useColors } from "../ui/colors.ts";
import { PRESS_TRANSITION } from "../ui/motion.ts";

/** Beyond twice the size, a single row would fill the panel. */
const LARGEST_TEXT = 2;

/**
 * What the teacher does with the photo above it. With large text the content scrolls, so that at
 * least half of the screen stays free for the photo.
 */
export function CheckPanel({
  children,
  button,
  onLayout,
}: {
  readonly children: ReactNode;
  /** The main button. It never scrolls away. */
  readonly button?: ReactNode;
  readonly onLayout: (event: LayoutChangeEvent) => void;
}) {
  const colors = useColors();
  const insets = useSafeAreaInsets();
  return (
    <View
      onLayout={onLayout}
      style={[
        styles.panel,
        { backgroundColor: colors.background, paddingBottom: insets.bottom + 8 },
      ]}
    >
      <ScrollView alwaysBounceVertical={false} style={styles.content}>
        {children}
      </ScrollView>
      {button !== undefined && <View style={styles.button}>{button}</View>}
    </View>
  );
}

function PressableText({
  label,
  text,
  color,
  background,
  isDisabled = false,
  onPress,
}: {
  /** What VoiceOver reads. */
  readonly label: string;
  readonly text: string;
  readonly color: string;
  readonly background: string;
  readonly isDisabled?: boolean;
  readonly onPress: () => void;
}) {
  const [isPressed, setIsPressed] = useState(false);
  const isStill = useReducedMotion();
  return (
    <Pressable
      accessibilityRole="button"
      accessibilityLabel={label}
      accessibilityState={{ disabled: isDisabled }}
      disabled={isDisabled}
      hitSlop={4}
      onPressIn={() => setIsPressed(true)}
      onPressOut={() => setIsPressed(false)}
      onPress={onPress}
    >
      <Animated.View
        style={[
          styles.key,
          {
            backgroundColor: background,
            opacity: isDisabled ? 0.4 : 1,
            transform: [{ scale: isPressed && !isStill ? 0.94 : 1 }],
          },
          PRESS_TRANSITION,
        ]}
      >
        <Text maxFontSizeMultiplier={LARGEST_TEXT} style={[styles.keyText, { color }]}>
          {text}
        </Text>
      </Animated.View>
    </Pressable>
  );
}

/** A value with a button on each side. */
export function StepRow({
  title,
  note,
  value,
  less,
  more,
}: {
  readonly title: string;
  /** Something about the value that the teacher should know. */
  readonly note?: string | undefined;
  readonly value: string;
  readonly less: StepButton;
  readonly more: StepButton;
}) {
  const colors = useColors();
  const step = ({ text, label, isDisabled, onPress }: StepButton) => (
    <PressableText
      text={text}
      label={label}
      color={colors.text}
      background={colors.control}
      isDisabled={isDisabled ?? false}
      onPress={() => {
        void Haptics.selectionAsync();
        onPress();
      }}
    />
  );
  return (
    <View style={styles.row}>
      <View style={styles.rowTitle}>
        <Text maxFontSizeMultiplier={LARGEST_TEXT} style={[styles.text, { color: colors.text }]}>
          {title}
        </Text>
        {note !== undefined && (
          <Text
            maxFontSizeMultiplier={LARGEST_TEXT}
            style={[styles.note, { color: colors.warning }]}
          >
            {note}
          </Text>
        )}
      </View>
      {step(less)}
      <Text
        maxFontSizeMultiplier={LARGEST_TEXT}
        accessibilityLiveRegion="polite"
        style={[styles.value, { color: colors.text }]}
      >
        {value}
      </Text>
      {step(more)}
    </View>
  );
}

interface StepButton {
  readonly text: string;
  readonly label: string;
  readonly isDisabled?: boolean;
  readonly onPress: () => void;
}

/** One thing that the scanner is not sure about, until the teacher says that they looked. */
export function DoubtRow({
  text,
  othersLeft,
  onChecked,
}: {
  readonly text: string;
  readonly othersLeft: number;
  readonly onChecked: () => void;
}) {
  const colors = useColors();
  return (
    <View style={styles.row}>
      <View style={styles.rowTitle}>
        <Text
          maxFontSizeMultiplier={LARGEST_TEXT}
          accessibilityLiveRegion="polite"
          style={[styles.text, { color: colors.warning }]}
        >
          {text}
        </Text>
        {othersLeft > 0 && (
          <Text
            maxFontSizeMultiplier={LARGEST_TEXT}
            style={[styles.note, { color: colors.secondaryText }]}
          >
            {othersLeft === 1 ? "1 more after this" : `${othersLeft} more after this`}
          </Text>
        )}
      </View>
      <PressableText
        text="Checked"
        label="I checked this"
        color={colors.text}
        background={colors.control}
        onPress={() => {
          void Haptics.selectionAsync();
          onChecked();
        }}
      />
    </View>
  );
}

export function PanelText({
  children,
  tone = "text",
}: {
  readonly children: string;
  readonly tone?: "text" | "warning";
}) {
  const colors = useColors();
  return (
    <Text
      maxFontSizeMultiplier={LARGEST_TEXT}
      accessibilityLiveRegion="polite"
      style={[styles.text, styles.paragraph, { color: colors[tone] }]}
    >
      {children}
    </Text>
  );
}

const styles = StyleSheet.create({
  panel: {
    position: "absolute",
    maxHeight: "50%",
    left: 0,
    right: 0,
    bottom: 0,
    paddingTop: 8,
    paddingHorizontal: 16,
  },
  content: { flexGrow: 0, flexShrink: 1 },
  button: { paddingTop: 8 },
  row: { flexDirection: "row", alignItems: "center", minHeight: 52, gap: 4 },
  rowTitle: { flex: 1, paddingRight: 8, gap: 2 },
  text: { fontSize: 17, lineHeight: 22 },
  paragraph: { paddingVertical: 8 },
  note: { fontSize: 14, lineHeight: 18 },
  value: {
    minWidth: 52,
    fontSize: 17,
    fontWeight: "600",
    textAlign: "center",
    fontVariant: ["tabular-nums"],
  },
  key: {
    minWidth: 44,
    minHeight: 40,
    paddingHorizontal: 12,
    borderRadius: 10,
    alignItems: "center",
    justifyContent: "center",
  },
  keyText: { fontSize: 17, fontWeight: "600" },
});
