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

shot() { sleep 2; adb exec-out screencap -p > "$screen/walk-$1.png"; }
tap() {
  adb exec-out uiautomator dump /dev/tty > "$screen/tap.xml" || true
  local b
  b="$(grep -oE "(text|content-desc)=\"$1\"[^>]*bounds=\"\[[0-9]+,[0-9]+\]\[[0-9]+,[0-9]+\]" "$screen/tap.xml" | head -1 | grep -oE '\[[0-9]+,[0-9]+\]\[[0-9]+,[0-9]+\]$' | tr -c '0-9\n' ' ')"
  [ -n "$b" ] || { echo "no $1"; return 0; }
  read -r x1 y1 x2 y2 <<< "$b"
  adb shell input tap $(((x1 + x2) / 2)) $(((y1 + y2) / 2))
  sleep 2
}
walk() {
  open_link butir://exams/new; sleep 3
  adb shell input text Science; adb shell input keyevent 61; adb shell input text 12; shot 1-new-exam
  adb shell input keyevent 111; tap Create; shot 2-exam
  tap "Answer key"; tap "Question 1, A"; tap "Question 2, C"; shot 3-key
  adb shell input keyevent 4; sleep 1; tap Classes; shot 4-classes-empty
  tap "New class"; sleep 1; adb shell input text 8A; adb shell input keyevent 61
  adb shell input text 'Ani%sContoh'; adb shell input keyevent 66; adb shell input text 'Budi%sContoh'; shot 5-new-class
  adb shell input keyevent 111; tap Create; shot 6-classes
  adb shell input keyevent 4; sleep 1; tap Scanned; shot 7-scanned
  adb shell input keyevent 4; sleep 1; shot 8-exam
  open_link butir:///classes; sleep 2; tap 8A; shot 9-class; tap "Ani Contoh"; shot 10-student
  adb shell cmd uimode night yes; open_link butir:///; shot 11-dark-home; tap Science; shot 12-dark-exam
  tap "Answer key"; shot 13-dark-key
  open_link butir:///; adb shell cmd uimode night no; tap Science; tap "Answer key"
  for q in 1 2 3 4 5 6 7 8 9; do tap "Question $q, B"; done; adb shell input swipe 200 600 200 100; sleep 1
  for q in 10 11 12; do tap "Question $q, D"; done; shot 14-key-done
  adb shell input keyevent 4; sleep 1; tap Scores; shot 15-scores-empty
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
    walk || true
    exit 0
  fi
  sleep 2
done
fail home "The app did not show the home screen."
