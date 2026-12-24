import * as Haptics from "expo-haptics";
import { lazy, type ReactNode, Suspense, useState } from "react";
import { Alert, Linking, Pressable, StyleSheet, Text, View } from "react-native";
import Animated, {
  useAnimatedStyle,
  useReducedMotion,
  useSharedValue,
  withSequence,
  withTiming,
} from "react-native-reanimated";
import { useSafeAreaInsets } from "react-native-safe-area-context";
import {
  Camera,
  type CameraDevice,
  CommonResolutions,
  useCameraDevice,
  useCameraPermission,
  usePhotoOutput,
} from "react-native-vision-camera";

import { ActionButton } from "../ui/ActionButton.tsx";
import { EASE_OUT, PRESS_TRANSITION } from "../ui/motion.ts";

interface SheetCameraProps {
  /** Gets the path of a JPEG in the app's temporary folder. */
  readonly onPhoto: (photoPath: string) => void;
}

// The condition keeps the made-up photos out of a release build.
const SampleSheets = __DEV__ ? lazy(() => import("../dev/SampleSheets.tsx")) : null;

/** The camera screen without a picture, and why. */
function NoPicture({
  title,
  detail,
  children,
}: {
  readonly title: string;
  readonly detail: string;
  readonly children?: ReactNode;
}) {
  return (
    <View style={styles.noPicture}>
      <Text accessibilityRole="header" style={styles.title}>
        {title}
      </Text>
      <Text style={styles.detail}>{detail}</Text>
      {children}
    </View>
  );
}

function Shutter({ isBusy, onPress }: { readonly isBusy: boolean; readonly onPress: () => void }) {
  const [isPressed, setIsPressed] = useState(false);
  const isStill = useReducedMotion();
  return (
    <Pressable
      accessibilityRole="button"
      accessibilityLabel="Take the photo"
      accessibilityState={{ busy: isBusy, disabled: isBusy }}
      disabled={isBusy}
      hitSlop={12}
      onPressIn={() => setIsPressed(true)}
      onPressOut={() => setIsPressed(false)}
      onPress={onPress}
      style={styles.ring}
    >
      <Animated.View
        style={[
          styles.disc,
          {
            opacity: isBusy ? 0.4 : 1,
            transform: [{ scale: isPressed && !isStill ? 0.9 : 1 }],
          },
          PRESS_TRANSITION,
        ]}
      />
    </Pressable>
  );
}

function Viewfinder({ device, onPhoto }: SheetCameraProps & { readonly device: CameraDevice }) {
  const insets = useSafeAreaInsets();
  const [isBusy, setIsBusy] = useState(false);
  // The scanner cannot read HEIC, which an iPhone saves by default. A larger photo than this needs
  // more memory to read than a cheap phone has.
  const photoOutput = usePhotoOutput({
    containerFormat: "jpeg",
    targetResolution: CommonResolutions.UHD_4_3,
  });
  const blink = useSharedValue(0);
  const blinkStyle = useAnimatedStyle(() => ({ opacity: blink.get() }));

  const takePhoto = async () => {
    setIsBusy(true);
    void Haptics.impactAsync(Haptics.ImpactFeedbackStyle.Light);
    try {
      const { filePath } = await photoOutput.capturePhotoToFile(
        { flashMode: "off" },
        {
          onWillCapturePhoto: () =>
            blink.set(
              withSequence(
                withTiming(0.8, { duration: 40 }),
                withTiming(0, { duration: 160, easing: EASE_OUT }),
              ),
            ),
        },
      );
      onPhoto(filePath);
    } catch {
      setIsBusy(false);
      Alert.alert("The photo was not taken", "Try again.");
    }
  };

  return (
    <>
      <View style={styles.preview}>
        <Camera
          style={styles.picture}
          device={device}
          isActive
          outputs={[photoOutput]}
          // The photo is upright however the phone is held, also when its rotation is locked.
          orientationSource="device"
          resizeMode="cover"
          enableNativeTapToFocusGesture
        />
        <Animated.View style={[styles.blink, blinkStyle]} pointerEvents="none" />
      </View>
      <View style={[styles.controls, { paddingBottom: insets.bottom + 16 }]}>
        <Text style={styles.guidance}>Lay the sheet flat and fit all of it in the photo.</Text>
        <Shutter isBusy={isBusy} onPress={takePhoto} />
      </View>
    </>
  );
}

function CameraContent({ onPhoto }: SheetCameraProps) {
  const { hasPermission, canRequestPermission, requestPermission } = useCameraPermission();
  const device = useCameraDevice("back");
  if (hasPermission && device !== undefined) {
    return <Viewfinder device={device} onPhoto={onPhoto} />;
  }
  if (hasPermission) {
    return <NoPicture title="No camera" detail="This phone has no camera that Butir can use." />;
  }
  if (canRequestPermission) {
    return (
      <NoPicture
        title="Photograph the sheets"
        detail="Butir needs the camera to read answer sheets. The photos stay on this phone."
      >
        <ActionButton label="Continue" onPress={requestPermission} />
      </NoPicture>
    );
  }
  return (
    <NoPicture
      title="The camera is off for Butir"
      detail="Turn on the camera for Butir in Settings, then come back."
    >
      <ActionButton label="Open Settings" onPress={() => Linking.openSettings()} />
    </NoPicture>
  );
}

/** Fills the screen with the camera, to photograph one answer sheet. */
export function SheetCamera({ onPhoto }: SheetCameraProps) {
  return (
    <View style={styles.screen}>
      <CameraContent onPhoto={onPhoto} />
      {SampleSheets && (
        <Suspense>
          <SampleSheets onPhoto={onPhoto} />
        </Suspense>
      )}
    </View>
  );
}

const styles = StyleSheet.create({
  screen: { flex: 1, backgroundColor: "#000000" },
  noPicture: { flex: 1, alignItems: "center", justifyContent: "center", gap: 8, padding: 32 },
  title: { color: "#ffffff", fontSize: 20, fontWeight: "600", textAlign: "center" },
  detail: {
    color: "#a0a0a8",
    fontSize: 16,
    lineHeight: 22,
    textAlign: "center",
    marginBottom: 12,
    maxWidth: 320,
  },
  preview: { flex: 1, alignItems: "center", justifyContent: "center" },
  // The shape of the photo, so that the teacher sees exactly what will be in it.
  picture: { width: "100%", maxHeight: "100%", aspectRatio: 3 / 4 },
  blink: { ...StyleSheet.absoluteFill, backgroundColor: "#000000" },
  controls: { alignItems: "center", gap: 16, paddingTop: 16, paddingHorizontal: 24 },
  guidance: { color: "#ffffff", fontSize: 16, textAlign: "center" },
  ring: {
    width: 76,
    height: 76,
    borderRadius: 38,
    borderWidth: 4,
    borderColor: "#ffffff",
    alignItems: "center",
    justifyContent: "center",
  },
  disc: { width: 60, height: 60, borderRadius: 30, backgroundColor: "#ffffff" },
});
