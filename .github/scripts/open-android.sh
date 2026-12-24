#!/usr/bin/env bash
# Opens the diagnostics screen of the built app, and waits for the scanner version, the number of
# questions on the sample sheet and the storage check, which JavaScript can only get from native
# code. Then waits for the home screen. Saves what is on screen either way.
set -euo pipefail

screen="$RUNNER_TEMP/screen"
mkdir -p "$screen"
adb install app-release.apk

open_link() {
  adb shell am start -W -a android.intent.action.VIEW -d "$1" com.mafiefa.butir
}

read_screen() {
  adb exec-out uiautomator dump /dev/tty > "$screen/$1.xml" || true
}

fail() {
  adb exec-out screencap -p > "$screen/$1.png"
  adb logcat -d > "$screen/logcat.txt"
  echo "::error::$2 See the android-screen artifact."
  exit 1
}

checked=false
open_link butir://diagnostics
for _ in $(seq 30); do
  read_screen diagnostics
  if grep -qE 'text="Scanner [0-9]' "$screen/diagnostics.xml" &&
    grep -q 'text="Layout check: 40 questions"' "$screen/diagnostics.xml" &&
    grep -q 'text="Storage check: a sheet counts once"' "$screen/diagnostics.xml"; then
    checked=true
    break
  fi
  sleep 2
done
[ "$checked" = true ] || fail diagnostics "The app did not show the result of every check."
adb exec-out screencap -p > "$screen/diagnostics.png"

open_link butir:///
for _ in $(seq 15); do
  read_screen home
  if grep -q 'text="No exams yet"' "$screen/home.xml"; then
    adb exec-out screencap -p > "$screen/home.png"
    exit 0
  fi
  sleep 2
done
fail home "The app did not show the home screen."
