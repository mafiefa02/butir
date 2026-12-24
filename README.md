# Butir

Butir is an Android and iPhone app for teachers. It scans multiple-choice answer sheets, grades them, and shows which questions need fixing. After a question is revised and used again, it compares the two versions.

Butir is a working name. The app currently opens one screen that proves the C++ scanner is connected. The product requirements are in [docs/prd.md](docs/prd.md), in Indonesian. The stack and the code rules are in [AGENTS.md](AGENTS.md).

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
