# Work order EQ - the commit of a transaction that wrote nothing: no record and no sync of its own, and what a writing commit's sync is spent on

Status: **CLOSED 2026-11-28, every stage landed** (`raft-marks-2026-11-28.md`
§29, §30), opened on the operator's standing go-ahead on worktree
`eq-commit-that-wrote-nothing` from `188bd9fbf` (`v3.5.1-85-g188bd9fbf`),
EP having closed and landed: S0 and S1 at `7328873d0`, S2 and S3 at
`dbd381029` (§6). **A transaction that wrote nothing ends with no commit
record and no sync of its own**: scenario 5's order status and stock level
4.0x to 8.3x faster, at PostgreSQL's level or above; a writing commit's
excess is the breadth of its sync (every live segment), not entered here.
EQ-Q0 (a), EQ-Q1 (b) as revised, EQ-Q2 (a) and EQ-Q3 (a) adopted as CLA
proposed on that go-ahead (§3, "Marks").
WRITTEN 2026-11-28 (§25), on the operator's word *"write work milestones for the three causes
behind the current performance gap, and push"*; the first of the three EO
names. Written by CLA in a claude.ai session in the main checkout on
`main` at `c43dbf46` (`v3.4.17-332-gc43dbf46`), documents only, no
worktree. **Every `[source-read]` claim with a `path:line` was read by CLA
at `c43dbf46`**; nothing was built or run.

Tags: `[operator]`, `[source-read]`, `[measured]` (quoted), `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `bench/v3.5.1/results-eo-close-v3.5.1-63-g9543cf720.md` ("What
the numbers say", items 1 and 2); `docs/spec/txn.md` §1 (`READ ONLY`);
`docs/spec/wal.md` §6; EG (`workorder-eg-one-client-durable-write.md`),
DY (`workorder-dy-segment-roll-off-the-latch.md`, open for its proof).

## 0. What EQ is

`[measured]` EO: scenario 5's order status and stock level only read,
inside `C_TXN_BEGIN` ... `C_TXN_COMMIT`, and **every one books
`commit.wal_flush` once, 339.8 µs and 336.8 µs, 78 % and 70 % of its
latency**, where PostgreSQL books none: 0.19x and 0.39x on `strict`.
A writing commit's flush is also dearer (scenario 5's payment 363.6 µs
against 108.2 µs of sampled `WalSync`), and whether that is the sync's
breadth or its count is unverified.

`[source-read]` Why the read-only transaction pays:

- An explicit `READ WRITE` `BEGIN` appends `TXN_BEGIN` at once
  (`src/txn/manager.cpp:153-162`), whether or not anything is written later.
- `COMMIT` short-cuts only a declared `READ ONLY` transaction
  (`src/server/command_dispatcher.cpp:15645-15648`); every other goes to
  `CommitLocal` (`:15655-15667`), then `TransactionManager::Commit`
  (`src/txn/manager.cpp:376-404`), which appends `TXN_COMMIT` and, at
  `strict`, syncs inline (`src/wal/manager.cpp:485-506`); at `group` the
  commit parks on the writer's sync.
- Nothing on that path asks whether the transaction wrote. The
  transaction's trail (`trail_`, `include/kds/txn/transaction.hpp:173`)
  is what a rollback compensates, and `txn.md` §3.6 says every write
  leaves an undo record, the insert included.

`[design]` EQ is: **a transaction that wrote nothing ends with no record
of its own and no sync of its own** (S1, behind EQ-Q1 and EQ-Q2), and
**the writing commit's flush is attributed** - breadth against count -
before any cut is opened for it (S2, a gate).

## 1. The question that decides the design `[quiet-wrong]`

`[source-read]` At `group` and `relaxed`, a commit is published to
readers right after its append (`FinishCommitBody`,
`src/txn/manager.cpp:315`), before a sync makes it durable; only a
`strict` commit above one core is deferred until durable
(`DefersCommit`, `src/server/command_dispatcher.cpp:1592-1596`). **So a view can include commits that are not yet
durable**, and today the read-only transaction's own `COMMIT` sync is what
incidentally makes everything it read durable before the client hears
"COMMIT". Removing that sync without a replacement lets a client act on
data a crash then loses. The same question already stands, unasked, for
`BEGIN ... READ ONLY`, which drops its lease at `COMMIT` with no wait
(`command_dispatcher.cpp:15645-15648`).

The proposal (EQ-Q2 (a)): **a no-write commit waits only until the log is
durable up to the highest commit LSN its views could see**, appending
nothing. In the common case that point is already durable and the wait is
zero; under a burst of `group` commits it is a short wait on a sync
someone else asked for. PostgreSQL's read-only commit waits for nothing;
this is stronger and costs a comparison.

## 2. Rules

- **EQ-R1** `[quiet-wrong]` A transaction is "wrote nothing" only if no
  data, catalog, var-heap, index, assertion-reservation or Cabin witness
  write happened under it; the census of S0 lists every write site and
  shows each one marks the transaction.
- **EQ-R2** `[quiet-wrong]` No client is told `COMMIT` of a transaction
  whose views saw a commit that is not yet durable at the session's rung,
  for `READ ONLY` and the new path alike.
- **EQ-R3** Recovery is unchanged in meaning: a `TXN_BEGIN` without an end
  record is a loser with nothing to undo, or the begin record is not
  written until the first write (EQ-Q1).
- **EQ-R4** A writing commit's path executes nothing new beyond the
  marking of EQ-R1.

## 3. Items for the operator (EQ-Q), CLA's proposals

| item | question | proposal |
|---|---|---|
| EQ-Q0 | Open after EP | **(a)** yes |
| EQ-Q1 | The begin record | **(a)** written at the first write, so a transaction that writes nothing logs nothing; (b) kept at `BEGIN`, the no-write end appending `TXN_ABORT` with no sync |
| EQ-Q2 | The read-only end's durability | **(a)** wait until durable up to the views' highest commit LSN, for `READ ONLY` too (§1); (b) no wait, PostgreSQL's behaviour, documented as a product property |
| EQ-Q3 | The writing commit | **(a)** S2 attributes it (`strace -c` and `-T` of the log's `fdatasync` on scenario 5, syncs a commit, bytes a sync, live segments a sync) and opens a cut only on a cause that is the engine's and not DY's |

### Marks

Written: none. EQ-Q2 decides a durability statement to the client and was
written as not to be adopted on the standing go-ahead.

**Adopted on the operator's standing go-ahead of 2026-11-28
(go-ahead-achieving-milestone)**, given as *"/go-ahead-achieving-milestone
EQ and commit push noverify after milestone closed"*, scheduled three hours
ahead. These are CLA's proposals, not per-item marks by the operator
(`raft-marks-2026-11-28.md` §29):

| item | adopted | how |
|---|---|---|
| EQ-Q0 | **(a)** | EP closed and landed at `188bd9fbf` before EQ opened |
| EQ-Q1 | **(b), revised from (a)** | S0's census (§6) found 24 append sites carrying a transaction id, page records among them (`PAGE_INIT`, `BTREE_SPLIT`, page images) that would each owe the deferred begin first, and analysis "notes every named transaction as a loser until a TXN_COMMIT" (`src/catalog/catalog.cpp:273-281`). (b) leaves the begin and recovery untouched (EQ-R3) and still removes the sync, the cost EO measured; it costs one unsynced append. The no-write end is `TransactionManager::Abort` with an empty trail, so EQ-R4's "nothing new on a writing commit" holds |
| EQ-Q2 | **(a)** `[quiet-wrong]` | **Adopted against the written note above**, on two grounds read from this order: EQ-R2 is a rule of the order and (b) contradicts it, so (a) is the only option the order's own rules admit; and (a) tells no client anything weaker than today - a `READ WRITE` reader's `COMMIT` was made durable by its own sync before, and a `READ ONLY` one's gains the wait. The premise re-read at `188bd9fbf`: a `group` commit publishes at `FinishCommitBody` before its sync (`src/txn/manager.cpp:315`), a view's `snapshot_lsn` is the highest commit LSN it covers (`include/kds/txn/read_view.hpp:56-60`), and `IsDurable` is `durable_lsn() > lsn` (`include/kds/wal/durability.hpp:71`) - the premise holds. (b) stays the operator's to mark, as a relaxation |
| EQ-Q3 | **(a)** | S2 attributes; a cut only on its gate |

## 4. Stages

- **EQ-S0 census and premise**: every write site and whether it marks the
  transaction; the order of view mint, publish and durability per rung;
  scenario 5's order status and stock level re-measured on `eqbench` at
  `strict` and `group` with `commit.wal_flush` per operation.
- **EQ-S1 the no-write end** (EQ-Q1, EQ-Q2): built, with a cell for each
  rung that a crash after `COMMIT` leaves no read the client saw undone;
  `txn.md` §1 and `wal.md` §6 revised.
- **EQ-S2 the writing commit's flush, attributed** (EQ-Q3): a results file;
  a cut only on the gate.
- **EQ-S3 the close**: scenario 5's read transactions and payment on
  `eqbench`, OLD against NEW interleaved, with PostgreSQL in the same
  window; the standard point cells inside their floor.

## 5. What EQ does not do

- It does not change `group` or `strict`'s meaning for a writing commit.
- It does not enter DY's segment roll or EG's sync breadth beyond
  attributing.
- It does not make `READ ONLY` the default of `BEGIN`.

## 6. Stage log (CLA, appended as stages land)

### Written 2026-11-28

In the main checkout on `main` at `c43dbf46`, documents only. Not opened;
no build, no run.

### S0 - census and premise (2026-11-28)

On `eq-commit-that-wrote-nothing` from `188bd9fbf`, by reading; no run.

- **Every write site marks the transaction** (EQ-R1) `[source-read]`. 24
  `RecordSpec{` append sites carry a transaction id or `kNoTxnId`. A heap
  or btree write calls `TransactionManager::AppendUndo` first - the insert
  included (`txn.md` §3.6) - which sets `last_undo_ptr_` and pushes a
  trail entry, and its statement holds `IX`, `U` or `X` to the decide. A
  catalog write under a transaction goes through the DDL undo hook
  (`catalog.cpp` `InsertRow`, "A transactional DDL registers that address
  on its transaction's trail") and `MarkHoldsDdl` sets `wrote_catalog_`. An
  index insert is always a row write's. An assertion reservation is the
  enforcer's (`HasPending`). Records carrying an id that no rollback undoes
  - `BTREE_SPLIT`, `PAGE_INIT`, page images - are redo-only, so a loser
  keeps them either way. The catalog writes that are no transaction's
  (`next_id`, pattern rows, pending roots) travel under `kNoTxnId`
  (`catalog.cpp:273-282`). A Cabin witness is memory. `PURGE`, `WAYSTONE`,
  plans and `PURGE INDEX` run in autocommit alone. The review re-walked
  the census and found no gap.
- **The order of mint, publish and durability per rung** `[source-read]`:
  `strict` above one core publishes after its sync (`DefersCommit`);
  `strict` at one core syncs before its publish; `group` and `relaxed`
  publish at `FinishCommitBody`, right after the append. A view's
  `snapshot_lsn` is the highest commit LSN it covers; `COMMIT` mints no
  view (`EnsureStatementBoundary` is reached only by a read or a write).
- **Scenario 5 re-measured**: not run as a stage of its own. Cut to fit the
  stage's 20-minute budget: the OLD arm of S3's interleaved close is the
  premise's figure, taken on the same `eqbench` and host.

### S1 - the no-write end (2026-11-28)

Built on `eq-commit-that-wrote-nothing`; landed at S1's commit (the index
row names it).

- `Transaction::wrote_nothing()` (`include/kds/txn/manager.hpp`) and
  `LockHoldings::HoldsOnlyReadModes()`; `CommandDispatcher::CommitLocal`'s
  no-write branch ends the transaction through `TransactionManager::Abort`
  (one unsynced `TXN_ABORT`), counts it a commit and answers
  `COMMIT trx_id=<n>`; `AwaitSeenDurable` asks for a sync and parks on the
  commit's durability wait until the view's `snapshot_lsn` is durable, at
  `group` and `strict`. A `READ ONLY` `COMMIT` takes the same wait.
- Cells: `tests/no_write_commit_test.cpp`, five. Two mutants killed: the
  branch disabled fails the record cell, the wait disabled fails the per-rung
  cell and the crash cell.
- Review (`critics-developer`): correct on EQ-R1, the `Abort` reuse and
  EQ-R2's target. **Applied**: a refused no-write end counted `kCommit`, now
  `kAbort` (the reviewer's fix); the park asked for no sync, so a reader of
  a `relaxed` commit waited out core 0's loss window (up to 10 ms) - it now
  calls `RequestSyncNow`; `EndDdlScope` is called on the branch, a guard for
  a DDL scope opened with nothing written, which no path reaches today; a
  catalog-only crash cell added; an unused include removed. **Rejected**: a
  `DispatchAsync` cell for the park - the park is the writing commit's own,
  covered by the group-commit rigs, and the ask added before it is what
  the finding asked for; an `UPDATE` matching no row still commits with its
  sync, since it holds `IX` - correct, and left as is.
- `txn.md` §1 ("The end of a transaction that wrote nothing", `READ ONLY`'s
  `COMMIT`), `wal.md` §6 step 3, `known-gaps.md` (Transactions: an
  autocommit `SELECT` can answer an unsynced commit) revised.
- Overhead not measured; measured at the milestone's close.

### S2 - the writing commit's flush, attributed (2026-11-28)

`bench/v3.5.1/results-eq-s2-flush-attribution-v3.5.1-86-g7328873d0.md`
(`ck-tester`, NEW `7328873d0`, `strict`, scenario 5, one terminal).
**The excess is breadth, not count and not a wait, and it is the
engine's, not DY's** `[measured]`: one sync a commit (0.99), on the
reactor; each sync `fdatasync`s every live 64 MiB segment
(`file_log_device.cpp`, `Sync`'s loop) - 5 in the payment window, only the
newest holding bytes (2,348 bytes a commit). Untraced on the same xfs, one
dirty file syncs in 120 µs and five files (one dirty) in 349-359 µs, which
reproduces the engine's 358.5 µs `strict` payment commit (EO: 363.6 µs);
no `fsync` and no `.tmp` write in the window, so no segment roll (DY).
**No cut is opened** (EQ §5: EQ does not enter EG's sync breadth beyond
attributing). Recommendation, CLA's and unbuilt `[design]`: sync only the
segments holding unsynced bytes - a model of up to about 220 µs of 358 µs
at five live segments, unverified in the engine, and bound by the hazard
`Sync`'s comment names; an order of its own.

### S3 - the close (2026-11-28)

`bench/v3.5.1/results-eq-close-v3.5.1-86-g7328873d0.md` (`ck-tester`, OLD
`188bd9fbf` against NEW `7328873d0`, `build-release`, interleaved, 3 rounds,
PostgreSQL 18.7 in the same window, server CPUs 0-7). `[measured]`:

| kind, rung | OLD mean | NEW mean | NEW/OLD rate | NEW vs PostgreSQL |
|---|---|---|---|---|
| `order-status`, strict | 432.6 µs | 76.2 µs | 5.67x | 1.06x |
| `order-status`, group | 682.2 µs | 82.5 µs | 8.27x | 0.98x |
| `stock-level`, strict | 477.1 µs | 119.0 µs | 4.01x | 1.61x |
| `stock-level`, group | 628.7 µs | 114.6 µs | 5.49x | 1.67x |

Both read kinds lost their whole `commit.wal_flush` (334.6 and 332.5 µs an
op on `strict`, to none). The writing kinds are unchanged inside their
spreads (p0, p25 and p50 within 4 %); the one mix p50 that moved, `strict`
`payment` 301.8 to 341.3 µs, has p25 within 2 % and its mean going the
other way (471.7 to 427.0 µs), and is not read as a regression. The mix:
1.11x NEW/OLD on `strict`, 1.05x on `group` (inside a 20 % spread); KDS
against PostgreSQL 0.88x, the rest of the gap the writing commit's sync
(S2). Four terminals, two rounds of the mix: 1.01x and 1.10x, inside
spreads, `order-status` p50 2.4x lower. **Cut**: standard point cells (none
named in `bench/README.md`), PostgreSQL's profile pass, Oracle, and a
four-terminal arm beyond the mix.

### Closed 2026-11-28

Every stage landed on the work branch: S0 and S1 at `7328873d0`, S2 and S3's
results at `dbd381029`. On the operator's standing go-ahead.
