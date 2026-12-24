#!/usr/bin/env bash
# Opens the built app and waits for the scanner version, the number of questions on the sample
# sheet and the storage check, which JavaScript can only get from native code. Saves what is on
# screen either way.
set -euo pipefail

screen="$RUNNER_TEMP/screen"
mkdir -p "$screen"
adb install app-release.apk
adb shell am start -W -n com.mafiefa.butir/.MainActivity

for _ in $(seq 30); do
  adb exec-out uiautomator dump /dev/tty > "$screen/layout.xml" || true
  if grep -qE 'text="Scanner [0-9]' "$screen/layout.xml" &&
    grep -q 'text="Layout check: 40 questions"' "$screen/layout.xml" &&
    grep -q 'text="Storage check: a sheet counts once"' "$screen/layout.xml"; then
    adb exec-out screencap -p > "$screen/android.png"
    exit 0
  fi
  sleep 2
done

adb exec-out screencap -p > "$screen/android.png"
adb logcat -d > "$screen/logcat.txt"
echo "::error::The app did not show the result of every check. See the android-screen artifact."
exit 1
