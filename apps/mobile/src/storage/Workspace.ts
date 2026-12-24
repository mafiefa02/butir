import * as Context from "effect/Context";
import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Schema from "effect/Schema";
import * as SqlClient from "effect/sql/SqlClient";

import { migrate } from "./migrations.ts";
import { rowsOf, toStorageFailure, transactionsOn } from "./statements.ts";

const WorkspaceId = Schema.NonEmptyString.pipe(Schema.brand("WorkspaceId"));
export type WorkspaceId = typeof WorkspaceId.Type;

/**
 * The workspace whose data the app shows. `Exams`, `Classes` and `Sheets` take it when they are
 * built, so no caller can leave it out of a query.
 */
export class Workspace extends Context.Service<Workspace, { readonly id: WorkspaceId }>()(
  "@butir/mobile/storage/Workspace",
) {
  static readonly Id = WorkspaceId;

  /** Brings the database up to date, and creates the phone's own workspace on the first start. */
  static readonly layer = Layer.effect(
    Workspace,
    Effect.gen(function* () {
      const sql = yield* SqlClient.SqlClient;
      // SQLite ignores foreign keys unless each connection asks for them.
      yield* sql`PRAGMA foreign_keys = ON`;
      yield* migrate;

      const Row = Schema.Struct({ id: WorkspaceId });
      return yield* Effect.gen(function* () {
        const [existing] = yield* rowsOf(
          Row,
          sql`SELECT id FROM workspaces ORDER BY rowid LIMIT 1`,
        );
        if (existing) return existing;
        const [created] = yield* rowsOf(
          Row,
          sql`INSERT INTO workspaces DEFAULT VALUES RETURNING id`,
        );
        return created ?? (yield* toStorageFailure("The new workspace has no id"));
      }).pipe(transactionsOn(sql));
    }).pipe(Effect.mapError(toStorageFailure)),
  );
}
