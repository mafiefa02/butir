#!/usr/bin/env bash
# Opens the built app and waits for the home screen. Then opens the diagnostics screen, and waits for
# the scanner version, the number of questions on the sample sheet and the storage check, which
# JavaScript can only get from native code. Saves what is on screen either way.
set -euo pipefail

screen="$RUNNER_TEMP/screen"
mkdir -p "$screen"
xcrun simctl boot "iPhone 17"
xcrun simctl bootstatus "iPhone 17"
xcrun simctl install booted apps/mobile/ios/build/Build/Products/Release-iphonesimulator/Butir.app
# Without this, iOS asks whether to open the link in Butir.
xcrun simctl spawn booted defaults write com.apple.launchservices.schemeapproval \
  "com.apple.CoreSimulator.CoreSimulatorBridge-->butir" com.mafiefa.butir

read_screen() {
  sleep 2
  xcrun simctl io booted screenshot "$screen/$1.png"
  swift .github/scripts/read-text.swift "$screen/$1.png" > "$screen/$1.txt"
}

fail() {
  echo "::error::$1 See the ios-screen artifact."
  exit 1
}

home=false
xcrun simctl launch booted com.mafiefa.butir
for _ in $(seq 15); do
  read_screen home
  if grep -q 'No exams yet' "$screen/home.txt"; then
    home=true
    break
  fi
done
[ "$home" = true ] || fail "The app did not show the home screen."

# On a busy machine, simctl stops waiting before the link has opened.
opened=false
for _ in $(seq 3); do
  if xcrun simctl openurl booted butir://diagnostics; then
    opened=true
    break
  fi
done
[ "$opened" = true ] || fail "The simulator did not open the link to the diagnostics screen."

for _ in $(seq 15); do
  read_screen diagnostics
  if grep -qE 'Scanner [0-9]' "$screen/diagnostics.txt" &&
    grep -q 'Layout check: 40 questions' "$screen/diagnostics.txt" &&
    grep -q 'Storage check: a sheet counts once' "$screen/diagnostics.txt"; then
    exit 0
  fi
done
fail "The app did not show the result of every check."
