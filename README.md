# Butir

Butir is an Android and iPhone app for teachers. It scans multiple-choice answer sheets, grades them, and shows which questions need fixing. After a question is revised and used again, it compares the two versions.

Butir is a working name. Teachers can create exams, enter answer keys, add classes, and read scores and item analysis. Scanning is not connected yet: the C++ scanner can find the answer layout in a photo, and the app can call it, but no screen uses the camera. In a development build, an exam has a row that fills it with made-up sheets. The stack and the code rules are in [AGENTS.md](AGENTS.md).

## Set up

1. Install Node.js 24.19.0 and pnpm.
2. Run `pnpm install`. This also installs the commit hook.
3. Run `pnpm fix && pnpm test` to check that everything works.

## Run the app

The app contains its own native code, so it does not run in Expo Go.

- **Android phone, without building:** open the latest [CI run](https://github.com/mafiefa02/butir/actions/workflows/ci.yml) that built Android, download `butir-android`, and install the APK.
- **Android, from your computer:** install Android Studio, connect a phone, and run `pnpm --filter @butir/mobile android`.
- **iPhone simulator:** install Xcode and CocoaPods, and run `pnpm --filter @butir/mobile ios`.

After the app is installed from your computer, `pnpm --filter @butir/mobile start` is enough for TypeScript changes.

## Try the scanner on a photo

These commands need CMake and a C++ compiler. On a Mac, install Xcode and run `brew install cmake`. The first build downloads a few pinned files.

1. Run `pnpm sheet:detect ~/Desktop/photo.jpg`. JPEG and PNG work everywhere, and HEIC works on a Mac.
2. Open `photo.layout.jpg`, which is saved beside the photo. It shows the layout that the scanner found, or says that it is not sure and why.

To see how often the scanner is right, run `pnpm sheet:score`. It makes 99 answer sheets with invented data, scores the scanner on them, and saves a picture of each failure in `packages/scanner/build/failures`.

To score real sheets:

1. Put the photos in `packages/scanner/real-sheets`. Git ignores this folder, because a sheet can identify a school.
2. Run `pnpm sheet:detect` on each photo. It writes what it found to a `.layout.txt` file.
3. Correct each `.layout.txt` file by hand, and then delete its line that starts with `tag result`. The score refuses a file that still has this line. To check your changes, run `packages/scanner/build/tools/draw_layout <photo> <layout file> <picture>`.
4. Run `packages/scanner/build/tools/score_layouts packages/scanner/real-sheets`.
