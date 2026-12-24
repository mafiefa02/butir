import * as Effect from "effect/Effect";
import * as Schema from "effect/Schema";
import type * as SqlClient from "effect/sql/SqlClient";
import * as SqlError from "effect/sql/SqlError";

/** The database could not be read or written, or holds a row that the app does not understand. */
export class StorageFailure extends Schema.TaggedError<StorageFailure>()("StorageFailure", {
  cause: Schema.Defect(),
}) {}

export const toStorageFailure = (cause: unknown) => new StorageFailure({ cause });

type SqlStatement = Effect.Effect<ReadonlyArray<unknown>, SqlError.SqlError>;

/** Runs a statement and parses its rows. Code past this point trusts the types. */
export const rowsOf = <Row extends Schema.Codec<unknown, unknown>>(
  row: Row,
  statement: SqlStatement,
) => {
  const decode = Schema.decodeUnknownEffect(Schema.Array(row));
  return statement.pipe(Effect.flatMap(decode), Effect.mapError(toStorageFailure));
};

/** Runs a statement that returns nothing of interest. */
export const run = (statement: SqlStatement) =>
  statement.pipe(Effect.asVoid, Effect.mapError(toStorageFailure));

export const transactionsOn =
  (sql: SqlClient.SqlClient) =>
  <A, E, R>(effect: Effect.Effect<A, E, R>) =>
    sql.withTransaction(effect).pipe(Effect.catchIf(SqlError.isSqlError, toStorageFailure));
