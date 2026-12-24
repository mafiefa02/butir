# Butir

Butir is an app, used from a phone, that scans multiple-choice answer sheets, grades them, and helps teachers fix weak questions. Butir is a working name.

Read `docs/prd.md` before you plan or build a feature. It is the source of truth for scope, formulas and thresholds. Items marked **(assumption)** are unproven. If the code needs to differ from the PRD, raise it and update the PRD in the same change.

This repository is public, but the PRD is private and Git ignores it. The file lives in the main checkout on the owner's computer, and T3 Code links it into each new worktree. Never commit it, and never quote it in a commit, pull request, issue or code comment. If `docs/prd.md` is missing, ask the owner for it instead of guessing what it says.

## Stack

Butir runs on Android and iPhone from one Expo codebase. All text in the app is in English.

| Part                   | Choice                                                 |
| ---------------------- | ------------------------------------------------------ |
| App                    | Expo SDK 58 and React, with TypeScript                 |
| Logic, data and errors | Effect, connected to screens with `@effect/atom-react` |
| Standard controls      | Expo UI                                                |
| Navigation             | Expo Router                                            |
| Camera                 | VisionCamera v5                                        |
| Scanner                | C++, connected through Nitro Modules                   |
| Data on the phone      | SQLite, through `expo-sqlite`                          |
| Server                 | Effect and Postgres                                    |

VisionCamera and the server are chosen but not added yet. Add each one with the first feature that needs it.

- Do not use Effect UI for screens. It draws native views without React, so Expo UI, VisionCamera's camera view and Reanimated do not work inside it.
- Build the scanner first, then the app. The scanner must reach the targets of "Stage 1: technical test" in the PRD on made-up sheets before a screen depends on it.
- The test on real phones and real paper runs before the pilot. Until it passes, nobody uses the app for grades that count.
- If the camera is the part that fails the test, replace only the camera with native code. Keep the C++ scanner.
- Keep the C++ scanner free of phone APIs, so that it can also run on a computer against test images.
- Scanning, scoring and item analysis work offline.
- Butir prints no answer sheet of its own. It reads the sheets that schools already use.
- The scanner always reads from a saved sheet layout. The phone detects the layout from the first scan, and the teacher corrects and confirms it.
- A sheet carries no exam code, so the teacher picks the exam before scanning.
- The scanner reads JPEG and PNG photos, not HEIC. Set the camera to save JPEG.

## Code

| Folder                        | Contents                                                                         |
| ----------------------------- | -------------------------------------------------------------------------------- |
| `apps/mobile`                 | The Expo app                                                                     |
| `packages/scanner/core`       | The scanner in plain C++, with tests that run on a computer                      |
| `packages/scanner/core/tools` | Computer-only programs that make, scan and score test sheets                     |
| `packages/scanner/cpp`        | The bridge: photo decoding, which the tools share, and conversion to Nitro types |
| `packages/scanner/vendor`     | Third-party C++ headers, unmodified                                              |
| `packages/scanner` (the rest) | The Nitro module that connects the core to the app                               |

Run these from the root before you push. CI runs the same commands.

| Command                                  | What it does                                                                   |
| ---------------------------------------- | ------------------------------------------------------------------------------ |
| `pnpm fix`                               | Formats the code, fixes what it can, and reports lint and type errors          |
| `pnpm test`                              | Runs the TypeScript tests                                                      |
| `pnpm knip`                              | Finds unused files, exports and dependencies                                   |
| `pnpm --filter @butir/scanner core:test` | Builds and tests the C++ core                                                  |
| `pnpm sheet:score`                       | Scores layout detection on 99 made-up sheets                                   |
| `pnpm sheet:detect <photo>`              | Draws the layout that the scanner finds on a copy of the photo                 |
| `pnpm --filter @butir/scanner generate`  | Updates the Nitro files after you change a `.nitro.ts` file. Commit the result |

- Before you write Effect code, read `apps/mobile/node_modules/effect/AGENTS.md`. Effect 4 differs from older versions.
- When a native file or an app file changes, CI also builds both apps, opens them in an emulator and a simulator, and checks that the C++ core answers. CI reads the texts on `apps/mobile/src/app/diagnostics.tsx`. Change that screen and the scripts in `.github/scripts` together.
- Never edit a shipped migration in `apps/mobile/src/storage/migrations.ts`. Add the next number.
- Use `apps/mobile/src/ui/HeaderButtons.tsx` for header buttons. Expo Router hides text-only header buttons on Android.
- `detectLayout` must never return `LayoutFound` for a wrong layout. After you change it, run `score_layouts` on seeds that you did not use while you worked, and compare the "WRONG, NO FLAG" column first.
- Never edit `packages/scanner/nitrogen/generated`, or commit `apps/mobile/ios` or `apps/mobile/android`. Tools generate them.
- A lint rule is an error or it is off. If you must suppress one, write the reason after `--` in the same comment.

## Rules that must never break

1. **No silent misreads.** A double, blank or faint answer is flagged for the teacher. So is an unclear, unknown or repeated student number, and a sheet that does not match the saved layout.
2. **A sheet counts once.** Scanning the same sheet twice never counts it twice. For an exam with several pages, this applies to each student's page.
3. **Photos stay on the phone.** Scanning works without uploading the photo. The only exceptions are rules 8 and 9.
4. **Names are stored only on the phone.** The server stores only student codes, multiple-choice answers and scores. Treat coded data as personal data too.
5. **Workspaces are isolated.** Every exam belongs to one workspace (_ruang kerja_), owned by one teacher or one school. No workspace can read another's data.
6. **AI never sees per-student data.** It receives only question text, the answer key, the indicator and combined statistics. The only exceptions are rules 8 and 9.
7. **A key change recalculates everything.** Scores and item analysis are redone, and the teacher sees whose score changed.
8. **Essay answers are used, not kept.** If essay scoring is built, the phone uploads only the cropped answer boxes, without names or codes sent to the AI. The server uses them for scoring only and never stores them, including in logs and backups. The teacher approves every score.
9. **Layout photos are used, not kept.** If the phone cannot detect a layout, the teacher can send one full sheet photo to cloud AI, with the student's identity visible. The server uses it only to detect the layout and never stores it, including in logs and backups. Build this only if tests show that detection on the phone is not enough.

## Before real student data

Use made-up data only, in tests, fixtures and screenshots, until the three requirements in the PRD section "Student data and privacy" are met.

## Scope

Version 1 is multiple choice only. Check "Not in version 1" in the PRD before you add a feature.
