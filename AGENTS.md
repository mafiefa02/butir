# Butir

Butir is an app, used from a phone, that scans multiple-choice answer sheets, grades them, and helps teachers fix weak questions. Butir is a working name.

Read [docs/prd.md](docs/prd.md) before you plan or build a feature. It is in Indonesian and is the source of truth for scope, formulas and thresholds. Items marked **(asumsi)** are unproven. If the code needs to differ from the PRD, raise it and update the PRD in the same change.

## Stack

Butir runs on Android and iPhone from one Expo codebase. No app code exists yet.

| Part | Choice |
|---|---|
| App | Expo with TypeScript |
| Standard controls | Expo UI |
| Camera | VisionCamera v5 |
| Scanner | C++, connected through Nitro Modules |
| Data on the phone | SQLite |
| Server | Go and Postgres |

- Build the scanner before any other screen. It must pass "Tahap 1: uji teknis" in the PRD on real Android phones and an iPhone.
- If the camera is the part that fails the test, replace only the camera with native code. Keep the C++ scanner.
- Keep the C++ scanner free of phone APIs, so that it can also run on a computer against test images.
- Scanning, scoring and item analysis work offline.
- The PDF maker and the scanner read the sheet layout from one shared definition.

## Rules that must never break

1. **No silent misreads.** A double, blank or faint answer is flagged for the teacher.
2. **A sheet counts once.** Scanning the same sheet twice never counts it twice.
3. **Photos stay on the phone.** Scanning works without uploading the photo. The only exception is rule 8.
4. **Names stay on the phone.** The server stores only student codes, multiple-choice answers and scores. Treat coded data as personal data too.
5. **Workspaces are isolated.** Every exam belongs to one workspace (*ruang kerja*), owned by one teacher or one school. No workspace can read another's data.
6. **AI never sees per-student data.** It receives only question text, the answer key, the indicator and combined statistics. The only exception is rule 8.
7. **A key change recalculates everything.** Scores and item analysis are redone, and the teacher sees whose score changed.
8. **Essay answers are used, not kept.** If essay scoring is built, the phone uploads only the cropped answer boxes, without names or codes sent to the AI. The server uses them for scoring only and never stores them, including in logs and backups. The teacher approves every score.

## Before real student data

Use made-up data only, in tests, fixtures and screenshots, until the three requirements in the PRD section "Data siswa dan privasi" are met.

## Scope

Version 1 is multiple choice only. Check "Tidak termasuk versi 1" in the PRD before you add a feature.
