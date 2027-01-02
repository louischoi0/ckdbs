# 33 - hunt: one statement, one answer, whichever path serves it

Read at `08b0c1efe` (`v3.7.12`) on `audit-whole-engine`. Lens: quiet-wrong only. Nothing was built or run.

## Coverage

- Read whole, `src/exec/`: `chain_frame.cpp`, `index_key.cpp`, `embedded_key.cpp`, `row_codec.cpp`, `step_vm.cpp`, `cabin_expr.cpp`, `functions.cpp`, `aggregate.cpp`, `kept_chain.cpp`, `query_layer.cpp`, `sort.cpp`, `type_literals.cpp`, `trail_replay.cpp`. Also `src/storage/tagged_cell.cpp`, `src/parser/kept_parse.cpp`, `src/wire/row_codec.cpp`, `include/kds/base/float64.hpp`, `interval.hpp`.
- Read in part: `step_compiler.cpp` (1-3560, 3640-4060, 4880-5884), `set_expr.cpp`, `kept_write.cpp`, `kwp_session.cpp` (bind), `parser.cpp` (select list, lock clause, subquery), `cabin_store.cpp`, `index_maintain.cpp` (1-110), and `command_dispatcher.cpp`'s `SelectBody`, query-layer entry, Cabin write hook, key-set and union collection, `WriteWalk`, `RunLockingRead`, `UPDATE` walk.
- Not read: `heap_store.cpp`, `tuple_verify.cpp`, the body of the inner build's map (`inner_build.hpp`), the rest of `index_maintain.cpp`, `heap_release.cpp`, the B+ tree's own walk. What is said below of these rests on their callers and on slices 13, 21 and 22.

## Findings

None. No new difference between two paths survived refutation with a concrete table, rows and statement. Equality below is by reading, not by a differential run.

## Recorded and still open

- H2 (`docs/pending/v3-4-and-architecture-audit.md:211`; also listed by slice 03): the one wrong answer by path that was traced and still stands. A `WHERE` holding a subquery goes through a collection pass, and the second pass takes a collected id without testing the `WHERE` again (`src/server/command_dispatcher.cpp:18819-18821`, `:18928-18945`, `:21158-21175`). With `t(7, v = 0)` committed and another session's undecided `UPDATE t SET v = 1 WHERE id = 7`, `SELECT * FROM t WHERE v = 1 AND id IN (SELECT t_id FROM s) FOR UPDATE` returns `(7, 0)` if that session rolls back between the passes; the same statement without the clause does not return it. `UPDATE` and `DELETE` write the row by the same path. `docs/spec/txn.md:1251-1260` still calls the residue "never a wrong answer".
- KG-202 (`docs/inflight/known-gaps.md:4437`): an aggregated join's `SUM` can overflow, and be refused, in one join order and not in another. An outcome by path, never a wrong value.

## Checked and sound

- NULL: nullable index keys are refused (`index_ddl.cpp:41-50`); the scan kernel leaves NULL cells to the residual; `IN`, `NOT IN`, an empty set and NULL join keys agree between chain and layer (`query_layer.cpp:1400-1423`, `:1484-1503`).
- Integers: sign-flipped index keys, the kernel's sign extension, embedded-code windows and literals outside the domain give the residual's answer (`step_compiler.cpp:3796-3900`, `embedded_key.cpp:55-90`); a literal outside `uint64` is refused on every path (`row_codec.cpp:1106-1112`).
- Decimal, char, varchar, float, interval, timestamp: a scale mismatch is refused by both compilers; trailing spaces count everywhere; prefix-only keys are always re-tested and never give an order; -0 is normalised on literal, wire and computed values; an interval compares by its fields; a timestamp has one parser and no zone.
- Every read arm (descent, embedded range, index, covering, key set, `OR` union, Cabin, build map, Waystone, ordered walk) keeps the whole `WHERE` as a residual judged in `AcceptTupleAt`; one seen-set stops a row met twice; `Find` refuses a Cabin set banked after the reader's snapshot (`cabin_store.cpp:127-144`).
- Ordered walk with `LIMIT` against a sort: same rows but for ties under a descending order, which is documented (`manual/sql/sql.md:2609`).
- Aggregates: the bytes fold, the decoded fold and the layer's `GroupRows` agree on `COUNT`, `SUM` overflow, `AVG` rounding, `MIN`/`MAX` and empty input.
- Native against layer: one snapshot, same NULL logic. The layer refuses mixed integer widths that the chain compares; that is a refusal under its stated rule of no implicit conversion (`parser-v2.md:350`, `types.md:566`).
- Kept parse, chain and write against a fresh compile, and literal against bound value: each hole re-coerces through the same routine, `EmptyBy` is judged again, and a changed kind or a NULL bind takes the full compile.
- `UPDATE`, `DELETE`, `FOR UPDATE` against `SELECT`: same `CompileWhere`; every key arm tests the whole `WHERE` in `Judge` (`command_dispatcher.cpp:18747-18860`); the collection pass is the exception (H2). `FOR UPDATE` emits in tuple key order, as documented.
- Old, moved, delete-marked and own-transaction rows: hints go through `VerifyTupleAt`, indexes keep an entry per reachable version, and the Cabin write hook appends at the write and discards the set on failure (`:17094-17246`).
