import { Button, Host, Row } from "@expo/ui";
import { Stack } from "expo-router";
import { Platform } from "react-native";

import { SEED_COLOR } from "./colors.ts";

interface HeaderButton {
  readonly label: string;
  /** Leave it out to turn the button off. */
  readonly onPress: (() => void) | undefined;
}

interface HeaderButtonsProps {
  /** The main button of the screen, unless that is at the bottom. */
  readonly action?: HeaderButton;
  /** Set on a button that saves, so that it stands out. */
  readonly isDone?: boolean;
  readonly cancel?: HeaderButton;
  readonly secondary?: HeaderButton;
}

/**
 * Expo Router's own header button shows only an icon on Android, and leaves out a button that has
 * just a text. Android therefore gets Expo UI buttons.
 */
const AndroidButton = ({ label, onPress }: HeaderButton) => (
  <Button
    label={label}
    variant="text"
    disabled={onPress === undefined}
    {...(onPress && { onPress })}
  />
);

function IosHeaderButtons({ action, isDone = false, cancel, secondary }: HeaderButtonsProps) {
  const start = cancel ?? secondary;
  return (
    <>
      {start && (
        <Stack.Toolbar placement="left">
          <Stack.Toolbar.Button {...(start.onPress && { onPress: start.onPress })}>
            {start.label}
          </Stack.Toolbar.Button>
        </Stack.Toolbar>
      )}
      {action && (
        <Stack.Toolbar placement="right">
          <Stack.Toolbar.Button
            variant={isDone ? "done" : "plain"}
            disabled={action.onPress === undefined}
            {...(action.onPress && { onPress: action.onPress })}
          >
            {action.label}
          </Stack.Toolbar.Button>
        </Stack.Toolbar>
      )}
    </>
  );
}

function AndroidHeaderButtons({ action, cancel, secondary }: HeaderButtonsProps) {
  return (
    <>
      {cancel && (
        <Stack.Toolbar placement="left" asChild>
          <Host matchContents seedColor={SEED_COLOR}>
            <AndroidButton {...cancel} />
          </Host>
        </Stack.Toolbar>
      )}
      {(action ?? secondary) && (
        <Stack.Toolbar placement="right" asChild>
          <Host matchContents seedColor={SEED_COLOR}>
            <Row alignment="center">
              {secondary && <AndroidButton {...secondary} />}
              {action && <AndroidButton {...action} />}
            </Row>
          </Host>
        </Stack.Toolbar>
      )}
    </>
  );
}

export const HeaderButtons = Platform.OS === "ios" ? IosHeaderButtons : AndroidHeaderButtons;
