# WAL-AI-001-S0 - the census and the argument for H1

Written by CLA on `goal-1796863935153-r11` at `5fbd413b0`
(`v3.7.5-27-g5fbd413b0`), goal run G1797592469616, 2026-12-18. **No build:
nothing was compiled, no suite was run, no cell was run.** Every line is
`[source-read]` at `5fbd413b0` with its `path:line`, or `[design]`, CLA's
reasoning.

## 0. Result

**H2 is refuted as the order states it. The build stops here** (the order's
S0 row; the run's instruction).

- **The assertion snapshot run is carried by core 0's checkpoints alone.**
  A peer core's checkpointer is handed no snapshot source
  (`src/server/core_runtime.cpp:363` to `:376`;
  `include/kds/server/core_runtime.hpp:288`, default null, set by nothing
  in `src/`). The mount's assertion pass scans from the anchor's redo start
  and needs a whole `ASSERT_SNAPSHOT` run in the range
  (`src/server/expeditor.cpp:1557` to `:1567`). Under the order's bound the
  redo start can pass core 0's latest `CHECKPOINT_BEGIN`; the pass then
  finds no base and every assertion is `NoteUnenforceable`: its relation
  refuses writes for the mount. That is a refusal, not a wrong answer, but
  it is state "one core's checkpoint alone" carries, which is H2's refuting
  condition.
- Two more findings change the design without refuting it (§3, §4): where
  `F_c` is read, and a second thing today's fold covers, a record appended
  and not yet stamped on its page.
- H3 is not refuted (§2). R5 holds: no format or field meaning has to
  change (§5).
- §6 gives the design as amended. It is CLA's proposal, unbuilt; its items
  are the operator's.

## 1. H2: what a `CHECKPOINT_BEGIN` or a checkpoint-written record carries

| What | Whose | Left out by the order's bound? |
|---|---|---|
| Active transactions and undo heads (`src/txn/manager.cpp:746`) | the core's | no, by the order's argument as amended in §3 |
| Dirty pages (`src/wal/checkpointer.cpp:282`) | the instance's (one pool) | no |
| Pending leaves (`src/server/expeditor.cpp:1914`, `:2561`) | the instance's: one retire queue, listed by every core's begin record | no |
| `ASSERT_SNAPSHOT` run and its `ASSERT_PENDING` list (`src/wal/checkpointer.cpp:188`, `:170`) | **core 0's alone** (`core_runtime.cpp:363`) | **yes** |
| Transaction id high-water | page 0's carved ceiling; analysis' `max_txn_id` only raises | no |
| The publish's cover of a page logged below the begin record (`checkpointer.cpp:858` to `:875`) | the publishing run's, in the run task only | see §4 |

The assertion case in full: core 0 runs once every `cores` periods
(`docs/spec/wal.md` §11). A run `R` of core 3 publishes with a redo start up
to its own begin record, above core 0's last. A crash then mounts from
there. The `ASSERT_*` records in the range have no base
(`src/exec/assertion_recover.cpp:318` to `:331`), and the registry is not
resumed. Today the fold keeps the redo start at or below every core's begin
record, core 0's among them (`expeditor.cpp:1562`).

## 2. H3: records that name a transaction

- **Every transaction's first record is `TXN_BEGIN`**, appended in
  `TransactionManager::Begin` before the transaction is in the live set
  (`src/txn/manager.cpp:154`, `:164`). So a bound at or below the begin
  record covers every record of the transaction, whichever kinds they are.
  H3's case cannot arise for a transaction the bound counts.
- A second appender of `TXN_BEGIN` exists for a write with no
  `TransactionManager` transaction (`src/server/command_dispatcher.cpp:9563`,
  `own_txn`, called at `:12260`). A served instance does not reach it
  (item A4).
- Kinds appended with a transaction id (grep of `RecordSpec` in `src/`):
  `TXN_BEGIN`, `TXN_ABORT`, the commit, heap and btree row kinds,
  `UNDO_WRITE`, `UPDATE_ROW` and its packed and delta forms, var-heap
  append and release, `INDEX_INSERT`, `SLOT_RETIRE`, delete mark and unmark,
  `ASSERT_ROLLBACK`, `ASSERT_PENDING`, a packed page image.
- **A record that names a transaction after its terminal record** would
  make a winner a loser when the scan starts between the two. `ASSERT_PENDING`
  was that case and analysis excepts it (`src/wal/analysis.cpp:108`). The
  class exists today at any redo start and the bound does not add to it;
  the kinds above were not each read for it. **Unverified.**
- A transaction that wrote nothing ends through `Abort`, with a `TXN_ABORT`
  (`command_dispatcher.cpp:18972`). A deferred commit stays active after its
  record is staged and is left out of the active table
  (`manager.cpp:756` to `:766`).
- `Abort` clears the transaction even when its `TXN_ABORT` append failed
  (`manager.cpp:603` to `:609`). A build must not raise the core's word in
  that case.

## 3. Where `F_c` is read `[design]`

R2 lets `F_c` rise once the terminal record is **appended**. Read at the
anchor's encode, that is unsafe: a commit appended after the run's
`CHECKPOINT_END` became durable can be lost by the crash while the anchor
that passed its begin record lands. The transaction is then a loser with
records below the range.

**The words are read once, after the run's `CHECKPOINT_BEGIN` is appended
and before its `CHECKPOINT_END` is.** Then:

- a terminal record appended before the read is below the end record, which
  is durable before the anchor is encoded (`checkpointer.cpp:839`);
- a transaction that begins after the read has every record above the
  begin record, which is at or above the redo start;
- a core that stores its word before its first append, sequentially
  consistent, is either seen by the read or appends after it.

This is the reasoning the active table already rests on for a deferred
commit (`manager.cpp:760`).

## 4. A second thing the fold covers: a record not yet stamped

`checkpointer.cpp:351` to `:359` names two covers for a page another core
logs below the begin record and outside the snapshot: the fold, and the
publish's writes. The publish writes a page whose recLSN is below the begin
record (`:881`), and a dirty page with no recLSN (`:875`). A write fetch
marks its frame dirty before the append
(`src/storage/device_page_store.cpp:1198`), and the record's change is in
the frame at the append or under a page hold kept to the stamp
(`:2424` to `:2431`), so a frame with no stamp at all is written. **What the
publish cannot see is a frame whose recLSN reads at or above the begin
record, from another record's stamp, while an older record of it is
appended and not yet stamped**: the stamp lowers the recLSN only when it
comes (`:2424`).

- The rule "no core yields between an append and its stamp"
  (`include/kds/wal/stamp_audit.hpp`) is about coroutine suspension. It does
  not bound a thread the operating system holds off its CPU.
- An idle instance's run is a begin record, an end record and one log sync.
  A reactor thread held off for that long between an append and a stamp,
  on such a frame, is enough. Which paths put two records on one frame
  with the older one's stamp last was not audited: **the exposure is
  narrow and unverified, not shown**.
- Today the fold covers it: the stalled core's own last redo start is below
  the record, and that core cannot run again before it stamps.
- Under the order's bound the transaction term covers it only for a record
  appended inside a live transaction. A record with no transaction (a
  retire, a free, a system task's) is not covered.
- **The synchronous publish** (`Checkpointer::Complete`, `:477`: mount,
  shutdown, `SYNC`, a backup's) writes no page below its begin record. For
  it the fold is the only cover of the snapshot-to-append gap.

Run 10's diagnostic had both exposures. This is a `[quiet-wrong]` class
finding about the diagnostic, not about `dev`.

## 5. The anchor's four fields (Q4, R5, R7)

| Field | Readers | Under Q4 (a) |
|---|---|---|
| `redo_start_lsn` | the scan (`mount_recovery.cpp`, `expeditor.cpp:1566`), recycling's `D`, the reclaim bound (`expeditor.cpp:1927`), a restore | any valid start serves each |
| `segment_no` | the pool's seed (`expeditor.cpp:1160`) | derived from the landing redo start |
| `durable_lsn` | analysis' end check (`analysis.cpp:252`), a restore's stop (`expeditor.cpp:1298`) | the publishing run's: higher than today's, and true |
| `checkpoint_lsn` | no reader in `src/` but the encode, the decode and log lines | the publishing run's |

No field changes meaning. `CheckpointAnchorRecord`
(`include/kds/wal/checkpointer.hpp:291`) is memory only. R5 holds.

## 6. The design as amended `[design]`, unbuilt

The redo start a **run task** lands is the lowest of:

1. `P`, the publishing run's page redo start;
2. for each core `c`, `max(B_c, W_c)`, with `W_c` read as §3 says;
3. **core 0's latest begin record, while an assertion is declared** (the
   term H2's refutation adds; item A1 below). Not "the latest begin that
   carried a run": `CREATE ASSERTION` writes its own base outside any
   checkpoint (`src/exec/assertion_catalog.cpp:371`), and a begin record
   older than that base does not cover it.

and never below what was encoded before (BC-R1). A synchronous publish
keeps today's fold. The warm-up stands.

**`W_c` replaces `F_c`**: a lower bound on every record core `c` appended
since its last quiet point, and on the first record of every transaction of
`c` not yet ended. One word a core, written on that core's thread (R3).

- Armed in the core's `WalManager` before an append when the word is
  "none", from the stream's append point.
- Raised only where a transaction ends, after its terminal record's append
  succeeded: to the oldest remaining transaction's begin record, or "none".
  That point is no append-to-stamp region of the same thread.
- `max(B_c, W_c)` is sound for §4: core `c` appended `B_c` itself, so every
  record it appended below `B_c` was stamped before it.
- A core that appends with no transaction and ends none keeps `B_c`, as
  today.

**The argument for H1**, for a crash after such an anchor lands, per
transaction `T` of core `c`:

- `T` began after the read: every record is above the begin record of the
  publishing run. In range.
- `T`'s terminal record was appended before the read: it is durable. `T` is
  no loser.
- `T` was live at the read: `W_c` is at or below its `TXN_BEGIN`. If
  `W_c >= B_c` every record of `T` is in range and analysis builds the
  state it builds today. If not, the start is at or below `B_c`; `T` either
  began above `B_c` or is in `B_c`'s table with its undo head, as today.
- A rollback in progress is a live transaction until its `TXN_ABORT`.
- A commit whose records straddle the start is a winner by its commit
  record; its page changes below the start are on the device by term 1.
- The new start is never below today's: each term is at or above the
  fold's. H7 follows.

## 7. Items for the operator (CLA's proposals; marked 2026-12-24)

**Marked by the operator on 2026-12-24 (KST): A1 (b), A2 (a), A3 (a), A4 (a)**,
A2 in §8.2's form (`raft-marks-2026-12-24.md` §1). The marks lift the S0
stop for the amended design; nothing is built by them.

| | item | options | CLA's proposal |
|---|---|---|---|
| A1 | The assertion term | (a) the start is always at or below core 0's latest begin record; (b) only while an assertion is declared, read after the run's begin record is appended; (c) every core's run writes the snapshot run, ordered by the gate | (b). With none declared the mount scans nothing (`src/server/mount_recovery.cpp:225`), and assertion DDL is not transactional, so no rollback brings one back (`src/exec/assertion_catalog.cpp:152`). (a) alone keeps the log at core 0's age, up to `cores` periods: not the diagnostic's. (c) reverses AT-S5d in a subsystem with no contract suite. **Under (b) an instance with an assertion gains little** |
| A2 | `W_c` in place of `F_c` (§4) | (a) as §6; (b) the order's `F_c`, the unstamped record accepted | (a) |
| A3 | The synchronous publish | (a) keeps today's fold; (b) gains the publish's writes | (a) |
| A4 | The `own_txn` appender (§2) | (a) leave: it is reached only by a dispatcher with no manager (`command_dispatcher.cpp:19338`), and both served constructions pass one (`expeditor.cpp:1529`, `core_runtime.cpp:284`); (b) remove it | (a) |

A second read of this census was made by a sub-agent at `89262c596`, source
only. It confirmed §0, §3 and the synchronous publish of §4, corrected §4's
first form ("that page reads clean") and settled A1 (b)'s test and A4; its
citations for A1 and §4 were re-read here.

Unverified, each by the method named:

- the post-terminal record class of §2: none found in the commit, abort,
  purge and release paths; `RetireLogged` with a transaction id
  (`src/catalog/catalog.cpp:2602`, `:4833`) and
  `src/exec/assertion_build.cpp:137` were not traced;
- which paths leave an older record's stamp behind a newer one on a frame
  (§4; read every `StampPageLsn` caller against its append);
- whether a `BTREE_UNLINK` append and its retire-queue note can straddle
  another core's pending-leaf read (`expeditor.cpp:1914`): the same class
  as §4, for leaves, and today's fold would cover it;
- that the durable point is a prefix of the one stream (taken from
  `docs/spec/wal.md`, not traced);
- the whole of §6 by build: unit cells, power-loss and `kill -9` cells (S1).

## 8. Third read, goal run G1798040935977 (run 13), 2026-12-23

Written by CLA on `goal-1796863935153-r13` from `3b0b5bafe`
(`v3.7.5-31-g3b0b5bafe`, `dev`, run 9 merged), source read only. **No build,
no suite, no cell.** The bound is still unbuilt on this branch.

### 8.1 H2 stays refuted at this commit

Run 9's merge touched the page store and the undo log, none of it here.
Core 0 is still the one core whose checkpointer is handed a snapshot source
(`src/server/core_runtime.cpp:373` to `:376`, `src/server/expeditor.cpp:1815`),
and the mount names the fold as what puts that run in range
(`expeditor.cpp:1557` to `:1563`). The S0 row's stop applies.

### 8.2 A simpler `W_c` `[design]`

§6 armed the word before an append that found it "none". The form below
needs no work on the append path and has no "none". It is run 12's
(G1798039101191), read in its uncommitted census addendum and re-derived
here from source:

- `W_c` is stored only where a transaction ends, after its terminal
  record's append returned OK (`src/txn/manager.cpp:321`, `:603`): the
  lowest `TXN_BEGIN` LSN of the core's transactions still active, a deferred
  commit included, or with none the stream's append point read after that
  append.
- It starts at 0, so a core that has ended no transaction has `B_c` as its
  term, as today. An idle core's word stays where it was, below every record
  the core appends later, inside a transaction or not.
- **It covers §4's unstamped record.** The store and the core's begin record
  both run on the core's thread, where no append-to-stamp region is open
  (`include/kds/wal/stamp_audit.hpp`). A record of `c` appended and not yet
  stamped is therefore above both `W_c` and `B_c`.
- A transaction whose `TXN_ABORT` append failed is inactive and no longer
  counted. Today's active table leaves it out too (`manager.cpp:765`): the
  same exposure, not a new one.
- `B_c` must be read in the same step as the words, between the run's begin
  and end records, or a core that publishes in between lifts its term past
  what was read.

### 8.3 §7's unverified readings

| Reading | State |
|---|---|
| An older record's stamp behind a newer one on a frame | made irrelevant by 8.2: the term is below the unstamped record whatever the order on the frame |
| `BTREE_UNLINK` and its queue note straddling a run's pending-leaf read | not a wrong answer: a missed leaf is a page left allocated, which the census counts and no answer reads (`src/wal/checkpointer.cpp:30` to `:32`, stated there for a cut entry). The straddle itself was not traced |
| `RetireLogged` with a transaction id (`src/catalog/catalog.cpp:2602`, `:4833`) | closed: both calls sit behind `trx_id == kBootstrapXid` (`:2587`, `:4800`), which is no transaction's id and is left out of the undecided set (`src/server/mount_recovery.cpp:62`) |
| `src/exec/assertion_build.cpp:137` | closed: a build logs under `kNoTxnId` (`:269`); a reservation logs under its writer (`src/exec/assertion_check.cpp:664`) |
| The durable point is a prefix of the one stream | still taken from `docs/spec/wal.md` |

### 8.4 Readers of the redo start that §5 did not name

- **Analysis recomputes a redo start that can fall below the scan start**,
  from an older `CHECKPOINT_BEGIN` in range; recovery floors it at the scan
  start (`src/wal/recovery.cpp:66` to `:77`). The floor's premise is that
  the anchor is valid, so H1 carries it and no change is needed.
- **Two page frees are gated on `D`**: a removed leaf
  (`src/exec/tombstone_retire.cpp:384`) and a dropped relation's pages
  (`src/server/page_reclaim.cpp:156`, `:185`). A higher `D` frees earlier.
  Sound for a valid start, and a wrong bound would reach a reused page
  here. **S1 owes a crash cell that drops a relation and removes leaves
  under the new bound**; no stage of the order names one.

### 8.5 What is left for the operator

A1 to A4 stand as §7 has them, A2 with 8.2's form. Left open by
reading: the last row of 8.3 and the leaf row's trace.
H1 is proven only by the crash cells, which need the build this stop holds.

## 9. As built, goal run G1798075849017 (run 14), 2026-12-24

On `goal-1796863935153-r14` at `eca104f2e`. Three points differ from §6 and
§8.2, each toward a lower start or a readable one:

- **`W_c` with no unended transaction is the terminal record's own LSN, not
  the append point.** The append point can be a segment's first byte, or lie
  past a roll's `PAD`; no record starts there, the scan refuses it, and the
  next mount is refused. Reproduced by a program on the segment's boundary,
  and pinned by `InsertWalTest.AScanStartsAtTheLogWordWhereTheTerminalRecordFilledItsSegment`.
- **The words and `B_c` are read before the run's begin record**, in the call
  that appends it and before the pending leaves are listed. Every term only
  rises, so the earlier read is the lower one, and a leaf a peer unlinks
  after the list is read has its record in range. This closes 8.3's second
  row for a bounded landing.
- **A1 (b) keeps the fold whole** while an assertion is declared, asked
  after the begin record's append and under the directory's latch, since a
  create appends its base and adopts under it. The fold is at or below core
  0's begin, so it satisfies the mark's inequality.

8.4's crash cell is built (`ckdbs-sim-mc --churn`). It found that undo
refused a mount over a page reused behind the crash, at the base commit too:
a leaf's free asked whether the transactions it waited for had ended, not
whether their ends were durable.

## 10. The word raised on the core's tick, goal run G1798500869939 (run 6), 2026-12-29

On `goal-1798104020786-r6` over `432bb8e2f`. §6 leaves a core that ends no
transaction at `B_c`, or at its last end. With one terminal (C04 of TPC-C)
three cores idle, and each anchor kept 147 to 1,009 MB of log behind it. So
`W_c` is stored at a second place, by the same thread: at the core's two
checkpoint ticks, to the lower of

- `N`, the highest word any core has stored, and
- the begin record of the core's oldest unended transaction.

Per record of core `c`, against §6's argument:

- **Appended after the tick**: above `N`, which was appended before it.
- **Appended before, by an unended transaction**: at or above its begin
  record, which caps the word.
- **Appended before, by an ended transaction or by none**: stamped, since the
  tick runs as a task's own poll, where the thread has no record between its
  append and its stamp (§4; `PublishLogFloor` asserts it). Its page is term
  1's.
- **A rollback whose abort record was not appended** leaves no unended
  transaction to cap the word. The failed append has fail-stopped the log, so
  no later anchor lands.
- **`N`'s own durability**: `N` is read before the run's end record is
  appended, and the anchor is encoded after that record is durable, as §3.

`N` is some record's LSN, so a scan can start at it (§9). It adds no tick:
both exist (`wal.md` §11), and the store is one load a core and one compare
where the word is already there.
