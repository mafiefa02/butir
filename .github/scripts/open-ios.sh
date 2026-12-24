#!/usr/bin/env bash
# Opens the built app and waits for the scanner version and the number of questions on
# the sample sheet, which JavaScript can only get from the C++ core. Saves what is on screen either way.
set -euo pipefail

screen="$RUNNER_TEMP/screen"
mkdir -p "$screen"
xcrun simctl boot "iPhone 17"
xcrun simctl bootstatus "iPhone 17"
xcrun simctl install booted apps/mobile/ios/build/Build/Products/Release-iphonesimulator/Butir.app
xcrun simctl launch booted com.mafiefa.butir

for _ in $(seq 15); do
  sleep 2
  xcrun simctl io booted screenshot "$screen/ios.png"
  swift .github/scripts/read-text.swift "$screen/ios.png" > "$screen/text.txt"
  if grep -qE 'Scanner [0-9]' "$screen/text.txt" &&
    grep -q 'Layout check: 40 questions' "$screen/text.txt"; then
    exit 0
  fi
done

echo "::error::The app did not show the scanner version and the layout of the sample sheet. See the ios-screen artifact."
exit 1
