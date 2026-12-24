import * as Effect from "effect/Effect";
import * as Layer from "effect/Layer";
import * as Semaphore from "effect/Semaphore";
import * as SqlClient from "effect/sql/SqlClient";
import type * as SqlConnection from "effect/sql/SqlConnection";
import * as SqlError from "effect/sql/SqlError";
import * as Statement from "effect/sql/Statement";
import * as Stream from "effect/Stream";
import { openDatabaseAsync, type SQLiteBindValue, type SQLiteDatabase } from "expo-sqlite";

const failure = (operation: string) => (cause: unknown) =>
  new SqlError.SqlError({ reason: SqlError.classifySqliteError(cause, { operation }) });

const isBindValue = (value: unknown): value is SQLiteBindValue =>
  value === null ||
  typeof value === "string" ||
  typeof value === "number" ||
  typeof value === "boolean" ||
  value instanceof Uint8Array;

const bindValues = (params: ReadonlyArray<unknown>) =>
  params.map((param) => {
    if (!isBindValue(param)) throw new TypeError(`SQLite cannot store a ${typeof param}`);
    return param;
  });

/**
 * Effect ships a client for `op-sqlite` but none for `expo-sqlite`, so this connects the two.
 *
 * Statements cannot be interrupted. Expo keeps running a statement whose promise nobody waits for,
 * so an interrupted one would still be on the connection when the next one starts.
 */
const connectionTo = (database: SQLiteDatabase): SqlConnection.Connection => {
  const rows = (sql: string, params: ReadonlyArray<unknown>) =>
    Effect.tryPromise({
      try: () => database.getAllAsync<Record<string, unknown>>(sql, bindValues(params)),
      catch: failure("execute"),
    }).pipe(Effect.uninterruptible);

  const execute: SqlConnection.Connection["execute"] = (sql, params, transformRows) =>
    transformRows === undefined
      ? rows(sql, params)
      : Effect.map(rows(sql, params), (found) => transformRows(found));

  const executeValues: SqlConnection.Connection["executeValues"] = (sql, params) =>
    Effect.map(rows(sql, params), (found) => found.map((row) => Object.values(row)));

  return {
    execute,
    executeUnprepared: execute,
    executeRaw: rows,
    executeValues,
    executeValuesUnprepared: executeValues,
    executeStream: () => Stream.die("Streaming from expo-sqlite is not supported"),
  };
};

const makeClient = Effect.fnUntraced(function* (fileName: string) {
  const database = yield* Effect.acquireRelease(
    Effect.tryPromise({ try: () => openDatabaseAsync(fileName), catch: failure("connect") }),
    (opened) => Effect.promise(() => opened.closeAsync()),
  );
  const { acquirer, borrower, isTransaction, onCommitFailure, transactionAcquirer } =
    SqlClient.makeSqliteAcquirers({
      connection: Effect.succeed(connectionTo(database)),
      semaphore: yield* Semaphore.make(1),
      isTransaction: () => database.isInTransactionSync(),
    });
  return yield* SqlClient.make({
    driver: "expo-sqlite",
    acquirer,
    borrower,
    compiler: Statement.makeCompilerSqlite(),
    transactionAcquirer,
    beginTransaction: "BEGIN IMMEDIATE",
    onCommitFailure,
    ...(isTransaction && { isTransaction }),
    spanAttributes: [["db.system.name", "sqlite"]],
  });
});

export const expoSqliteLayer = (fileName: string) =>
  Layer.effect(SqlClient.SqlClient, makeClient(fileName));
