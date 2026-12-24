import {
  Column,
  Host,
  Icon,
  List,
  ListItem,
  type ListItemProps,
  Row as Line,
  Spacer,
  Switch,
  Text,
} from "@expo/ui";
import { font, frame, listStyle, monospacedDigit } from "@expo/ui/swift-ui/modifiers";
import { type Href, useRouter } from "expo-router";
import type { ReactElement, ReactNode } from "react";
import { Platform } from "react-native";

import { SEED_COLOR, useColors } from "./colors.ts";

type Tone = "text" | "secondary" | "tint" | "warning" | "success" | "destructive";

// Android ignores these iOS settings and uses the Material sizes of the row.
const PLAIN_LIST = [listStyle("plain")];
const SMALL_TEXT = [font({ textStyle: "subheadline" })];
const NUMBER_TEXT = [monospacedDigit(), frame({ width: 28, alignment: "leading" })];
const HEADING_TEXT = [font({ textStyle: "headline" })];

const toneColor = (colors: ReturnType<typeof useColors>, tone: Tone) =>
  tone === "secondary" ? colors.secondaryText : colors[tone];

export function PlainList({ children }: { readonly children: ReactNode }) {
  return (
    <Host seedColor={SEED_COLOR} style={{ flex: 1 }}>
      <Column modifiers={PLAIN_LIST}>
        <List>{children}</List>
      </Column>
    </Host>
  );
}

function Note({
  children,
  tone = "secondary",
}: {
  readonly children: string;
  readonly tone?: Tone;
}) {
  const color = toneColor(useColors(), tone);
  return (
    <Text modifiers={SMALL_TEXT} textStyle={{ color }}>
      {children}
    </Text>
  );
}

/** Android puts a tinted panel behind each row, unless the row has the color of the screen. */
function PlainItem(props: ListItemProps) {
  return <ListItem {...props} colors={{ containerColor: useColors().background }} />;
}

interface RowProps {
  readonly title: string;
  /** A question number or an attendance number, before the title. */
  readonly number?: number;
  readonly detail?: string | undefined;
  readonly detailTone?: Tone;
  /** Short, at the end of the row. */
  readonly value?: string | undefined;
  readonly valueTone?: Tone;
  readonly titleTone?: Tone;
  /** The screen that the row opens. */
  readonly href?: Href;
  /** For a row that does something else. */
  readonly onPress?: () => void;
}

export function Row({
  title,
  number,
  detail,
  detailTone,
  value,
  valueTone,
  titleTone = "text",
  onPress,
  href,
}: RowProps) {
  const colors = useColors();
  const router = useRouter();
  // Only iOS marks a row that opens a screen.
  const opensScreen = href !== undefined && Platform.OS === "ios";
  const press = href === undefined ? onPress : () => router.push(href);
  const text = (
    <>
      <Text textStyle={{ color: toneColor(colors, titleTone) }}>{title}</Text>
      {detail !== undefined && <Note {...(detailTone && { tone: detailTone })}>{detail}</Note>}
    </>
  );
  return (
    <PlainItem
      {...(press && { onPress: press })}
      {...((value !== undefined || opensScreen) && {
        trailing: (
          <Line spacing={8} alignment="center">
            {value !== undefined && <Note {...(valueTone && { tone: valueTone })}>{value}</Note>}
            {opensScreen && <Icon name="chevron.forward" size={12} color={colors.faint} />}
          </Line>
        ),
      })}
    >
      {number === undefined ? (
        <Column spacing={2}>{text}</Column>
      ) : (
        <Line spacing={12}>
          <Text
            modifiers={NUMBER_TEXT}
            style={{ width: 28 }}
            textStyle={{ color: colors.secondaryText }}
          >
            {String(number)}
          </Text>
          <Column spacing={2}>{text}</Column>
        </Line>
      )}
    </PlainItem>
  );
}

export function SwitchRow({
  title,
  detail,
  value,
  onChange,
}: {
  readonly title: string;
  readonly detail: string;
  readonly value: boolean;
  readonly onChange: (value: boolean) => void;
}) {
  const text = (
    <Column spacing={2}>
      <Text textStyle={{ color: useColors().text }}>{title}</Text>
      <Note>{detail}</Note>
    </Column>
  );
  const control = <Switch value={value} onValueChange={onChange} />;
  // On iOS a `ListItem` is a button, which takes some of the taps that are meant for the switch.
  return Platform.OS === "ios" ? (
    <Line alignment="center">
      {text}
      <Spacer flexible />
      {control}
    </Line>
  ) : (
    <PlainItem trailing={control}>{text}</PlainItem>
  );
}

/** A heading inside a list. */
export function Heading({
  children,
  value,
}: {
  readonly children: string;
  readonly value?: string;
}) {
  return (
    <PlainItem {...(value !== undefined && { trailing: <Note>{value}</Note> })}>
      <Text modifiers={HEADING_TEXT} textStyle={{ color: useColors().text, fontWeight: "600" }}>
        {children}
      </Text>
    </PlainItem>
  );
}

export interface LongListItem {
  readonly key: string;
  readonly row: ReactElement;
}

const rowOf = ({ item }: { readonly item: LongListItem }) => item.row;

/** For a list that can reach hundreds of rows. It draws only the rows near the screen. */
export function LongList({ rows }: { readonly rows: ReadonlyArray<LongListItem> }) {
  return (
    <PlainList>
      <List.ForEach data={rows} keyExtractor={({ key }) => key} estimatedItemSize={56}>
        {rowOf}
      </List.ForEach>
    </PlainList>
  );
}
