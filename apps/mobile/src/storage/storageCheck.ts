import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Atom from "effect/reactivity/Atom";
import * as Reactivity from "effect/reactivity/Reactivity";

import { Classes } from "./Classes.ts";
import { Exams } from "./Exams.ts";
import { expoPhotoFilesLayer } from "./expoPhotoFiles.ts";
import { expoSqliteLayer } from "./expoSqliteClient.ts";
import { repositoriesLayer } from "./repositories.ts";
import { Sheets } from "./Sheets.ts";

const checkLayer = repositoriesLayer.pipe(
  Layer.provide(expoPhotoFilesLayer),
  Layer.provide(expoSqliteLayer(":memory:")),
  Layer.provide(Reactivity.layer),
);

/**
 * Saves one made-up sheet twice, in a database that only exists for this check.
 *
 * The tests run against the SQLite in Node. This is the proof that the SQLite in the phone, and the
 * code that connects to it, keep the same rule. CI reads the result on screen.
 */
export const storageCheckAtom = Atom.make(
  Effect.gen(function* () {
    const exams = yield* Exams;
    const classes = yield* Classes;
    const sheets = yield* Sheets;
    const examId = yield* exams.create({ name: "Check", questionCount: 1, optionCount: 2 });
    const classId = yield* classes.create({ name: "Check", studentNames: ["Student Contoh"] });
    yield* exams.setClass({ examId, classId, sitsExam: true });
    const save = Effect.flatMap(exams.students(examId), (students) =>
      Effect.forEach(students, ({ id }) =>
        sheets.save({
          examId,
          studentId: id,
          readings: [{ _tag: "Blank" }],
          photoPath: "check.jpg",
        }),
      ),
    );
    return { first: yield* save, second: yield* save };
  }).pipe(Effect.provide(checkLayer, { local: true })),
);
