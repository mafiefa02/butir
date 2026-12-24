#!/usr/bin/env bash
# Opens the diagnostics screen of the built app, and waits for the scanner version, the number of
# questions on the sample sheet and the storage check, which JavaScript can only get from native
# code. Then waits for the home screen. Saves what is on screen either way.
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

checked=false
xcrun simctl openurl booted butir://diagnostics
for _ in $(seq 15); do
  read_screen diagnostics
  if grep -qE 'Scanner [0-9]' "$screen/diagnostics.txt" &&
    grep -q 'Layout check: 40 questions' "$screen/diagnostics.txt" &&
    grep -q 'Storage check: a sheet counts once' "$screen/diagnostics.txt"; then
    checked=true
    break
  fi
done
if [ "$checked" = false ]; then
  echo "::error::The app did not show the result of every check. See the ios-screen artifact."
  exit 1
fi

xcrun simctl openurl booted butir:///
for _ in $(seq 10); do
  read_screen home
  if grep -q 'No exams yet' "$screen/home.txt"; then
    exit 0
  fi
done
echo "::error::The app did not show the home screen. See the ios-screen artifact."
exit 1
