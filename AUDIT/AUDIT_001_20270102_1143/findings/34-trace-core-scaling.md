# 34 - Trace: four statements at `cores > 1`, scaling lens then perf lens

Read on worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Nothing was
built or run. Every count below is read from the code `[source-read]`; every
struct offset is arithmetic over the declarations, not a compiler's output.
**No cost, share or order of contention here is measured.**

## Coverage

Traced, with the settings of `kds.conf.sample` and `cores > 1`:

- reactor and listener: `src/sched/scheduler.cpp` (`RunOnce`), `waker_table.hpp`,
  `core_load.hpp`, `unit_stamps.hpp`; `src/server/tcp_server.cpp` (the read,
  drain, submit, complete and flush paths); `kwp_session.cpp` (bind, execute,
  deliver); `load_placer.cpp`.
- dispatcher: the `DispatchAsync` path, statement scope and record, `BeginWrite`,
  `SnapshotFor`, `RunWalkWrite`, `UpdateParsed`'s point arm, `InsertOneRow`,
  `LogInsert`, `BorrowChain`, `EndWrite`, `HandleBegin`, `CommitLocal`.
- `instance_visibility.*`, `txn/manager.cpp`, `trx_id.cpp`, `undo_log.cpp`,
  `lock_table.cpp` (acquire, release, wake), `read_borrow.hpp`.
- `device_page_store.*` (armed hit, pin, grant, unpin, stamp, no-refuse window),
  `btree.cpp` (descent, lookup), `index_tree.cpp` (insert), `index_maintain.cpp`.
- `wal/manager.cpp`, `wal/stream.cpp` (append, flush), `wal/writer.cpp`.

Not traced: page misses, splits, checkpoints, the text protocol, TLS, `strict`
and `relaxed`, refusals and re-runs, the cores' 50 ms ticks. The statistics
parts (`AccessStats`, `StatementStats`, `RelationStats`, `TxnStats`) were read
for who writes them (each core its own part; H35 has the layout), not line by
line.

Terms: **h** is the height of the clustered tree and of the index; the totals
take h = 3 (root, one inner, leaf). **k** is the core count. A latch hold is a
`std::mutex` lock and unlock, two atomic read-modify-writes (RMW) uncontended.

Paths: cd = `src/server/command_dispatcher.cpp`, DPS / DPH =
`device_page_store.cpp` / `.hpp`, IV = `src/txn/instance_visibility.cpp`,
LT = `src/txn/lock_table.cpp`, TM = `src/txn/manager.cpp`.

### The unit costs the tables use

| Unit | Shared writes | Where |
|---|---|---|
| **Read fetch** of a resident page | 2 holds of the page's stripe (one of 16); 2 page-latch CAS; `live_pins_` +1 and -1; `hits_` +1; `pins` and `usage` in the frame node | DPS:1227, :3374, :3550-3580 |
| **Write fetch** | 3 stripe holds (the third marks the frame after the grant); 2 CAS; `live_pins_` x2; `hits_`; `dirty_gens_` x2 | the same, DPS:1228, :3497-3505 |
| **Stamp** | 1 stripe hold | DPS:2004 |
| **WAL append** | 1 hold of the one stream latch, over the copy, the CRC and the tag (17-2) | `stream.cpp:496-560` |
| **Lock unit** | 1 partition hold to take, 2 to give back (`ReleaseHeld`, then `WakeWaiters` whenever a holder went) | LT:181, :566, :456 |
| **Mint** of a held view | 2 walks of k `pending_commit_bound` slots; own-slot store | TM:126-130 |
| **`PublishCoreBounds`** | own slot: 2 stores and 1 exchange; `slots_in_use_` loaded 2 or 3 times; 2 scans of this core's `live_` | TM:806-830, IV:37-62 |

**What sits on one line in the page store.** `StripedLatch`'s stripes are
`alignas(64)`, so the store object is 64-aligned and the offsets after
`frames_latch_` follow from the declarations (DPH:1935-2094):
`clock_hand_`, `capacity_`, `window_promised_`, `live_pins_` and `dirty_gens_`
fall on **one** line. `pin_high_water_` and `slot_count_` are on the next,
the `frames_` table's bucket pointer and count on the one after, and `hits_`
on the line after that, with `misses_`. So the page table's header is not
invalidated by the hit counter, and 20-7's "medium that they share a line" is
confirmed by arithmetic. That line is called **the gauge line** below.

## The traces

### (S) point `SELECT` by tuple key, autocommit

| # | Shared access, in order | Where | Per statement | Scope | Held across | Needed |
|---|---|---|---|---|---|---|
| 1 | loop: every core's `CoreLoad` slot read at the statement's head (each slot its own line, stored by its core every iteration) | `load_placer.cpp:58` | k slots | instance | - | only for placement; H57 |
| 2 | loop: `CeilingCovers`, only where the session holds an acknowledged commit | cd:2031 | 0 or k slots | instance | - | yes (read your own commit) |
| 3 | own statement epoch: store and a seq_cst fence | cd:1725 | 1 | own line | - | yes (`DROP TABLE` reclaim) |
| 4 | DDL count, generation and schema word, loads | cd `ResolveNames` | ~6 loads | instance, read-mostly; **on the window latch's line (34-1)** | - | yes |
| 5 | mint | TM:126-130 | 2 x k slots | instance | - | yes, both (H40) |
| 6 | lease register | TM:977 | 1 `PublishCoreBounds` | own slot, which others walk | - | the snapshot half only (H60) |
| 7 | relation `IS` taken | LT:181, `read_borrow.hpp` | 1 hold | **per relation**: one of 64 partitions | entry and holder vector growth | yes as built (H45) |
| 8 | root read fetch | `btree.cpp` `DescendTo` | 2 stripe holds, 2 CAS, 3 counter RMW | **per page, every core's** | latch over the child search | latch yes; counters no (20-6) |
| 9 | inner read fetch | the same | the same | per page | the same | the same |
| 10 | leaf read fetch | the same | the same | per page | over decode and emit | the same |
| 11 | visibility of the row's writer: `floor_` load; the **window latch** if the writer is at or above the floor | `read_view.hpp:106-116`, IV:361-373 | 0 or 1 hold | instance | hash find | 34-3 |
| 12 | relation `IS` given back | LT:566, :456 | 2 holds | per relation | vector erase, free | the second only with a waiter (H45) |
| 13 | lease release | TM `UnregisterReader` | 1 `PublishCoreBounds` | own slot | - | the snapshot half only (H60) |
| 14 | statistics | H35 | own parts | own, unpadded | - | yes |

**Totals, h = 3: 9 latch holds** (6 stripe, 3 partition), one more where the
row was written recently; **15 RMW** outside latches (6 page-latch CAS, 6 on
the gauge line, 3 on `hits_`); **2 walks of k visibility slots**, 1 of k load
slots, and 1 more after the session's own commit.

### (U) autocommit `UPDATE` of one row by key, unindexed column, `group`

Rows 1 to 4 of (S) first.

| # | Shared access, in order | Where | Per statement | Scope | Held across | Needed |
|---|---|---|---|---|---|---|
| 1 | `Begin`: mint; `TXN_BEGIN` append | TM:155-168 | 2 x k slots; **stream latch 1** | instance | - | the mint yes; the record as designed |
| 2 | in-flight table, unit stamp, `PublishCoreBounds` | TM:175-186 | own lines | own, read by others | - | yes |
| 3 | `cores_with_unresolved_` +1, where the core had no other open transaction | IV:53-57 | 1 RMW | instance, 34-1's line | - | yes (Cabin gate) |
| 4 | **a second mint and a lease taken and dropped** | cd:17488 | 2 x k slots, 2 `PublishCoreBounds` | instance / own | - | **no: 34-2** |
| 5 | relation `IS` | cd:19823 | partition 1 | per relation | - | yes as built |
| 6 | root and inner read fetches | `btree.cpp` `DescendTo` | 4 stripe holds, 4 CAS | per page | - | as (S) |
| 7 | leaf write fetch | the same | 3 stripe holds | per page | **everything to row 17** | yes |
| 8 | the head's writer judged | cd `Judge` | 0 or 1 **window latch** | instance | under the leaf | 34-3 |
| 9 | relation `IX`, tuple `U` | cd:22124 | partition 2 (two partitions) | per relation; per key | under the leaf | yes |
| 10 | the same writer judged again | TM:235 | 0 or 1 **window latch** | instance | under the leaf | no: 34-3 |
| 11 | no-refuse window opened | DPS:1116 | 1 stripe hold, 1 CAS on the gauge line | instance | - | yes |
| 12 | undo tail write fetch | `undo_log.cpp:98` | 3 stripe holds | own page; counters instance | held to row 15 | yes |
| 13 | the leaf fetched for write again | cd:20769 | 3 stripe holds | per page | - | no (H53) |
| 14 | `UPDATE_ROW` append | cd:20787 | **stream latch 2** | instance | under leaf and undo page | yes |
| 15 | two stamps | cd:20791-20794 | 2 stripe holds | per page | the same | yes |
| 16 | window closed | DPS:1143 | 1 RMW on the gauge line | instance | - | yes |
| 17 | relation `IS` given back | LT:566, :456 | partition 2 | per relation | - | as (S) |
| 18 | commit marker | IV `BeginCommit` | **window latch** 1 | instance | vector push | yes |
| 19 | `TXN_COMMIT` append | `manager.cpp` `Commit` | **stream latch 3** | instance | - | yes |
| 20 | assertion registry `CommitTxn` | cd `EndWrite` | 1 hold | instance | map lookup | no with none declared (04-1, 14-1) |
| 21 | `PublishCommit` | IV:329-358 | **window latch** 1 | instance | hash node allocation (19-5) | yes |
| 22 | `txn_floor_[core]` stored | TM:803 | 1 store | own word, **8 cores a line (34-4)** | - | yes |
| 23 | stamp, bounds, `cores_with_unresolved_` -1 | TM:374-376 | 1 RMW | as rows 2 and 3 | - | yes |
| 24 | loop: every core's `ceiling_waiters` | IV `EndCommit` | k slots | instance | - | yes (BA-R1c) |
| 25 | relation `IX`, tuple `U` given back | LT:612 | partition 4 | as row 9 | - | 2 of 4 only with a waiter |
| 26 | waiter count up, parked count, waiter count down | `writer.hpp:209-222` | 3 RMW and a fence | instance, 16 cores a line (18-5) | - | one shared write is enough |
| 27 | **per drain pass, not per statement**: flush and sync request | `manager.cpp` `DrainOnce`, `writer.cpp:21-38` | ≥ 1 stream latch, ≥ 1 writer mutex | instance | the log `write` runs outside the latch, and another core's is **spun for** (KG-511) | 18-4 |
| 28 | wake: the writer's round over 64 slots, one kick a waiting core | `writer.cpp:215-227` | per sync | instance, 25-8 | `kick_mutex_` | yes |

**Totals, h = 3: 31 latch holds** on the statement's own path: 16 stripe, 9
partition (6 of them the relation's one partition), 3 stream, 2 window, 1
assertion; up to 2 more window holds (rows 8 and 10); then at least 2 more a
drain pass, shared by the pass's commits. **18 RMW on the gauge line**, 5 on
`hits_`, 10 page-latch CAS, 2 on the unresolved count, 3 on the writer's lines.
**4 walks of k visibility slots for the two mints, 1 at the commit**, plus (S)'s
rows 1 and 2.

### (I) `INSERT` of one row, issued key, btree with one secondary index

Rows 1 to 4 of (S), rows 1 to 3 of (U), then:

| # | Shared access, in order | Where | Per statement | Scope | Held across | Needed |
|---|---|---|---|---|---|---|
| 1 | relation `IS`, then `IX` | cd:12225, cd `BorrowOrWait` | partition 2 | per relation | - | 34-5 |
| 2 | no-refuse window | DPS:1116 | 1 stripe hold, 1 CAS | instance | - | yes |
| 3 | **`sys.tables`, page 7 on, write fetch** | `catalog.cpp:3210`, `:246` | 3 stripe holds a page walked | **instance: one page for every relation in its first page** | rows 4 and 5 | the order, not the page (BA-R8) |
| 4 | the mark's record | `catalog.cpp:330` | **stream latch** | instance | under page 7 | one in N would do (BA-R8) |
| 5 | its stamp | `catalog.cpp:289` | 1 stripe hold | page 7's stripe | under page 7 | yes |
| 6 | relation `IX` **asked again**, tuple `X` | cd:22124 | partition 2 | per relation; per key | - | the re-ask no: 34-5 |
| 7 | root and inner read fetches | `DescendTo` | 4 stripe holds | per page | - | as (S) |
| 8 | **rightmost leaf**, write fetch | the same | 3 stripe holds | per relation, every core's | **rows 9 to 13** (22-4) | the latch yes, the length no |
| 9 | index root and inner read fetches | `index_tree.cpp:162` | 4 stripe holds | per page | under the leaf | yes |
| 10 | index leaf write fetch, then a read fetch of the page it holds | `index_tree.cpp:162`, `index_maintain.cpp:250` | 3 + 2 stripe holds | per page | under the leaf | the second no |
| 11 | `INDEX_INSERT` and its stamp | cd:11024 | **stream latch**, 1 stripe hold | instance | under both leaves | yes |
| 12 | undo tail write fetch, `UNDO_WRITE`, stamp | cd:13876 | 3 + 1 stripe holds, **stream latch** | own page; instance | under the leaf | the record could ride in the row's, as `UPDATE_ROW`'s does |
| 13 | `BTREE_INSERT` and its stamp | cd:11195 | **stream latch**, 1 stripe hold | instance | under the leaf | yes |
| 14 | relation `IS` given back | LT:566, :456 | partition 2 | per relation | - | as (S) |
| 15 | the commit: (U)'s rows 18 to 28 | | stream 1, window 2, assertion 1, partition 4 | | | |

**Totals, h = 3: 46 latch holds**: 27 stripe, 10 partition (7 of them the
relation's one partition), 6 stream, 2 window, 1 assertion; then the drain
pass. **28 RMW on the gauge line**, 9 on `hits_`, 18 page-latch CAS. **3 walks
of k visibility slots**, plus (S)'s rows 1 and 2. A relation whose `sys.tables`
row is on a later page of the chain adds one write fetch a page walked.

### (T) `BEGIN` and `COMMIT` of an explicit transaction

| # | Shared access, in order | Where | Count | Scope | Needed |
|---|---|---|---|---|---|
| 1 | `BEGIN`: placement | `load_placer.cpp:58` | k slots | instance | H57 |
| 2 | mint, `TXN_BEGIN` | TM:155-168 | 2 x k slots; stream latch 1 | instance | the record also for a transaction that only reads (`docs/pending/lazy-id-assignment-census.md`) |
| 3 | in-flight, stamp, bounds, unresolved +1 | TM:175-186 | own lines; 1 RMW | own; instance | yes |
| 4 | (each statement inside, `READ COMMITTED`) a new mint and publish | TM:216-224 | 2 x k slots, 1 publish | instance; own | yes by the level |
| 5 | `COMMIT`: marker, `TXN_COMMIT`, assertion, `PublishCommit` | (U) 18-21 | window 2, stream 1, assertion 1 | instance | as (U) |
| 6 | floor word, bounds, unresolved -1, waiters' loop | (U) 22-24 | 1 store, 1 RMW, k slots | instance | as (U) |
| 7 | every unit given back | LT:612 | 2 partition holds a unit | per relation, per key | half only with a waiter |
| 8 | the wait and the wake | (U) 26-28 | as (U) | instance | as (U) |

**Totals: `BEGIN` 1 latch hold** (stream), 1 RMW, 2 walks of k slots.
**`COMMIT` 4 + 2n latch holds** for n units (stream 1, window 2, assertion 1):
16 for three rows written in three relations. Neither touches a page.

### Allocations, clock reads, system calls

Counts are what was met on the path, so they are **lower bounds** for
allocations (small strings and vectors may fit or grow).

| | S | U adds to S's frame and session work | I adds | T (`BEGIN` / `COMMIT`) |
|---|---|---|---|---|
| Heap allocations | the statement's coroutine frame, task and 2 `std::function`s (`tcp_server.cpp:780`); the bound portal: text, values, `make_shared`, map node, and the text copied again at execute (`kwp_session.cpp`); `SelectRun` and the chain's copy (`kept_chain.cpp`; H46); `ReadBorrow`'s vectors; result batch (H43) | `Transaction`; `payload_copy`, encoded row, record buffer, trail entry and its image (19-2, H53); **under latches**: a holder vector for the tuple entry and, where nobody else holds it, the relation's; the window's hash node (19-5); the commit wait's `std::function` | the encoded row, record payloads, `IndexWrite::entry`, the catalog row encoded twice (`catalog.cpp:330`, `:283`); the same two under latches | `Transaction`, the hash node / none for a page |
| Clock reads | reactor: about 8 an iteration (25-7); statement: start, CPU flush, head, record, access shapes, and bind, execute and deliver - about 8 | 3 for a parked commit: park, first drain after it, resume | as U | 1 to stamp the transaction / 1 for its life, 3 for the park |
| System calls | `epoll_wait`, `read`, `send` | a log `write` by the core's drain; a second `epoll_wait`; the writer's `fdatasync` and an `eventfd` write where the core slept - the last three shared by a batch | as U | as S / as U |

## Findings

### 34-1. The mutex every writing commit takes twice shares its cache line with four words every statement on every core loads

Lens: scaling
Severity: medium
Confidence: high for the offsets (arithmetic); the effect is unmeasured
Where: `include/kds/txn/instance_visibility.hpp:752-792`: `cores_with_unresolved_`, `open_ddl_`, `ddl_generation_`, `slots_in_use_`, then `window_latch_storage_`, whose first member is its `std::mutex` (`include/kds/base/latch.hpp`); loads of `slots_in_use_` at `IV` `NoteSlot` and `SnapshotCeiling`, of the DDL words at cd `ResolveNames` and `ViewFor`
Scenario: a mixed load on k cores. `slots_in_use_` ends 4 bytes before the mutex word begins. Each writing commit locks and unlocks that mutex twice (4 RMW), and a core with no other open transaction moves `cores_with_unresolved_` twice more. Each of those takes the line exclusive. Every statement, a `SELECT` included, loads `slots_in_use_` at each slot publication and at each of its two or more ceiling walks, and the two DDL words at its resolve. So a read-only session's head misses on a line written up to 6 times per commit anywhere in the instance. A lookup of a recent writer (34-3) adds 2 more writes.
Checked: 19-4 records `cores_with_unresolved_` beside `slots_in_use_`, and `floor_` beside `commit_ceiling_`; it does not name the mutex, which is the heavier writer, or the DDL words. H27, H38 and H40 are about the per-core slots. The line is shared unless the object's base falls at exactly 40 mod 64, and then `slots_in_use_` still shares with `cores_with_unresolved_`. `InstanceVisibility` has no `alignas` and is an `std::optional` member of `Expeditor` (`expeditor.hpp:1115`).
Proposal: in 19-4's change, start the latch on a line of its own and put `slots_in_use_`, `open_ddl_`, `ddl_generation_` and `floor_` together on a read-mostly line. Trade-off: about 128 bytes an instance. The class then needs `alignas(64)`, which `Expeditor` inherits.

### 34-2. An autocommit `UPDATE` or `DELETE` mints a second read view, and registers and drops a reader lease for it, though its own transaction already holds one

Lens: scaling, perf
Severity: medium
Confidence: high for the path; medium that the first view can serve (the trade-off below)
Where: cd:17472 (`BeginWrite`, whose `Begin` mints and publishes, TM:155 and :186), cd:17488 (`SnapshotFor`, whose autocommit arm is `AutocommitSnapshot`, `include/kds/txn/manager.hpp:1105-1116`)
Scenario: every autocommit `UPDATE` and `DELETE`. The second mint walks the k slots twice more; the lease publishes this core's bounds twice, each time exchanging a word other cores read and scanning `live_` twice. The comment at cd:17480-17487 says the lease protects nothing here: what keeps the horizon down is the owned transaction. So 2 of the statement's 4 mint walks and 2 of its 4 publications are for a view the transaction could have given. Inside `BEGIN` the same statement reads through the transaction's own view (cd:21838-21841). Cost: 2k slot loads and 2 publications a statement.
Checked: no entry was found for it in `known-gaps.md`, `docs/pending/` or the bh work order; H40 and H60 price one mint and one lease, not the second pair. The `INSERT` path takes no second view.
Proposal: on the owned arm, take `txn_->SnapshotFor(*scope.txn)`. Trade-offs, each `[quiet-wrong]` if missed: (a) that view carries the writer's own id, so a walk would see the rows it has just written, as it already does inside `BEGIN`, where the cursor is what prevents a second write - start with the point arm, which offers a row once; (b) the view is older by the `TXN_BEGIN` append, so a commit that lands in between is refused or re-run instead of seen. Minting after the append inside `Begin` closes (b).

### 34-3. Reading a row written in the last thousand or so commits takes the instance's window latch, and a write asks it twice about the same writer

Lens: scaling
Severity: medium
Confidence: high for the path; how often a row is that recent depends on the load
Where: `include/kds/txn/read_view.hpp:106-116` (at or above `floor_` the answer is `LookupCommit`, IV:361-373, under the latch); the floor moves only in `RunReclaim`: from `PublishCommit` once the window holds at least 1,024 entries (IV:355-357), or from `HorizonReclaim`; cd `Judge` (`txn::Classify`) and TM:235 (`CheckWriteConflict`) ask about one `trx_id`
Scenario: a hot set updated and read by all cores. A read of a row whose last writer is above the floor takes the same mutex the commits take, so a point `SELECT`, otherwise free of it, queues behind `PublishCommit`'s allocation (19-5) and behind a reclaim pass over the window. An `UPDATE` of such a row takes it twice, both times with the leaf held exclusive.
Checked: known and priced for scans: `VisibilityMemo` (`include/kds/txn/visibility.hpp:97-140`) exists because of it, and `known-gaps.md:3653` reads the window latch's share on a scan core. The write walk uses no memo (cd `Judge` calls `Classify` without one), and the point read's single ask cannot be memoised. The two asks of a write go to two different views today (34-2), so neither answer may stand for the other until they are one view.
Proposal: (a) after 34-2, hand `Judge`'s answer to `CheckWriteConflict`; (b) give the floor a cheaper way up, since a committed writer below every live snapshot needs no lookup - a smaller reclaim bound raises the floor sooner. Trade-off of (b): more passes, each a walk of the window under the same latch, so it wants a measurement of `window_lookups` against the passes. Measure first: the `kWindowLookups` tally a statement on an update cell with a hot set.

### 34-4. The per-core log floor words are packed eight to a line, and every commit and abort stores one

Lens: scaling
Severity: low
Confidence: high for the layout; the effect is unmeasured
Where: `include/kds/server/superblock_checkpoint_anchor.hpp:272` (`std::array<std::atomic<Lsn>, 64> txn_floor_`), stored at TM:803 from TM:373 and :698, read at `src/server/superblock_checkpoint_anchor.cpp:64`
Scenario: commits on cores 0 to 7 store eight different words of one or two lines, so each store takes the line from another core. The only reader is a checkpoint run. Cost: one line transfer per commit, with no latch.
Checked: no entry for `txn_floor_` in `docs/` or in these findings. The other per-core words of the same kind (`CoreLoad`, `UnitStamps`, `StatementEpochs`) are `alignas(64)`. 18-5 is the same shape in the WAL writer.
Proposal: keep the word in a padded per-core slot, for instance the one `UnitStamps::PublishTxns` has just written at the same point (TM:374). Trade-off: 4 KiB, or a second meaning in that slot.

### 34-5. A one-row `INSERT` takes its relation's one lock partition seven times and an `UPDATE` six; one of the seven asks for a unit the line above has just found held

Lens: scaling, perf
Severity: medium
Confidence: high
Where: cd:22150-22153 (`first_intention = !holdings.HoldsCovering(relation, intention)`, then `locks_->TryAcquire(relation, ...)` whatever it answered); LT:181-193 (the covered answer, given under the partition latch); `include/kds/server/read_borrow.hpp` (the `IS` under a second holder id) at cd:19823 and cd:12225
Scenario: k cores inserting into one relation. `IS` taken, `IX` taken, `IX` asked again at the tuple's borrow, and two holds to give back each of the first two: 7 holds of one mutex, each a linear scan of the partition and of the relation's holders (two a running writer). A statement of N rows asks N more times, each granted from its own hold.
Checked: H45 records three holds a unit and the unconditional wake; 19-3 records the scans and proposes folding `HoldsCovering` into the table. Neither names the re-ask, whose answer the caller holds already. Skipping it is sound: only its own transaction gives a hold back, and a covered unit has no registration to consume.
Proposal: (a) skip the table where `first_intention` is false: 1 hold fewer a row for every `INSERT` and for every row after a statement's first; (b) H45's conditional wake: 2 fewer for an `INSERT` or `UPDATE`; (c) for an `INSERT`, ask the `IX` at the resolve in place of the `IS`: 3 fewer before (b). Trade-off of (c): `ReadBorrow` never refuses and the `IX` can, so the resolve would gain a wait, and a refused statement would have taken its relation's `IX`. (a) and (b) change no protocol.

### 34-6. Lock partitions sit two to a cache line, and each new entry allocates and frees under its partition's latch

Lens: scaling
Severity: low
Confidence: high for the code; the effect is unmeasured
Where: `include/kds/txn/lock_table.hpp:979-982` (`Partition` is a pointer and a vector, 32 bytes, no alignment); LT:303-307 (`push_back` of the entry and of its first holder), LT:139-141 (the erase, which frees the holder vector)
Scenario: every tuple unit is a new entry, so each one-row write allocates a holder vector in the take's hold and frees it in the release's. Two cores under two different latches also write neighbouring `entries` headers on one line.
Checked: no entry found by grep for the padding or the allocation; 12-5's template table is the same shape. H45 and 19-3 name scans and re-takes only.
Proposal: align `Partition` to 64 bytes and hold the first one or two tenants inline in `Entry`. Trade-off: 2 KiB and a wider `Entry`, which makes 19-3's linear scan touch more lines; do it after 19-3.

### 34-7. The stream's durable watermark, which parked commits poll, shares a line with the append point every append stores

Lens: scaling
Severity: low
Confidence: high that they are 16 bytes apart; low for the weight
Where: `include/kds/wal/stream.hpp:560-575`: `ring_used_`, `append_lsn_`, `flushed_lsn_`, `durable_lsn_`, `stopped_`, `update_delta_`, then `sync_mutex_`; polled through `WalManager::durable_lsn` (`include/kds/wal/manager.hpp:276-280`) and `stopped()` by the predicate at cd:1617-1619, and by `ResolveBatches` on every drain
Scenario: a core with commits parked reads `durable_lsn_` and `stopped_` for each of them every iteration, while every append on every core stores `ring_used_` and `append_lsn_` beside them. The reads happen outside the stream latch, so the reader also takes the line from the appender inside it.
Checked: no entry found by grep. The writer's own `durable_` (`writer.hpp:281-287`) likewise sits beside `requested_` and `commits_parked_`, which every parked commit writes; 18-5 names `commits_parked_` but not that neighbour.
Proposal: put the two watermarks and the flags on a line apart from `ring_used_` and `append_lsn_`, and the writer's `durable_` apart from `commits_parked_`. Trade-off: two lines. Take it with 34-1's change, not alone.

## Which shared write would cap first

**Every rank here is unmeasured.** The basis is the count above, whether the
write is a mutex hold or one RMW, what runs inside the hold, and how many
statements share it. At `cores = 1` every latch is null, so nothing below
applies. The pending note's k4 / k2 reading is not evidence for any rank: it
names no cause, and its harness has known limits.

**Read-only** (point reads of one relation, all cores)

| Rank | Shared write | Basis | Likely from | Would be confirmed by |
|---|---|---|---|---|
| 1 | the relation's lock partition (H45) | 3 holds a statement on one mutex; each scans holders, whose number grows with k | 4 | the lock-partition kind of the `contention_*` tallies; one relation against k relations |
| 2 | root page: its stripe, frame node and page latch (KG-133) | 2 holds and 2 CAS a statement on one page; inner pages add on small trees | 4 | the frame-table kind; the same cell on a one-leaf and a three-level relation |
| 3 | the gauge line (20-6) | 6 RMW a statement, **whatever the relation** | 8 | `perf c2c`; an A/B with the gauge compiled out |
| 4 | visibility slots (H27, H38, H40, H60) | each core writes its own about 7 times, and every mint walks k twice: the cost a statement grows with k | 8 to 16 | `perf c2c`; an A/B of H60's compare before store |
| 5 | `hits_` and the load slots (H57) | 3 RMW a statement; k loads of lines written every iteration | 16 | as rank 3 |

With reads spread over many relations, ranks 1 and 2 dissolve and the gauge
line is first.

**Update** (autocommit, `group`, keys spread over one relation). With few
sessions the sync is the limit; the ranks are for enough sessions to fill it.

| Rank | Shared write | Basis | Likely from | Would be confirmed by |
|---|---|---|---|---|
| 1 | WAL stream latch | 3 holds a statement and 1 a drain pass, the longest hold that is instance-wide (copy, CRC, tag: 17-2), one of them under the leaf | 4 | the stream kind's waits; KG-511's wait-out read apart from it |
| 2 | the relation's lock partition | 6 holds a statement | 4 | as above |
| 3 | window latch and its line (34-1, 34-3, 19-5) | 2 to 4 holds, an allocation inside one, and the line every statement loads | 8 | the window kind; `window_lookups` |
| 4 | the gauge line (20-6, 20-7) | 18 RMW a statement | 8 | `perf c2c` |
| 5 | root page | as for reads | 8 | as above |

The assertion latch (04-1) is next: one short hold, and the cheapest to remove.

**Insert** (issued keys, one secondary index)

| Rank | Shared write | Basis | Likely from | Would be confirmed by |
|---|---|---|---|---|
| 1 | the rightmost leaf (22-4) | one exclusive hold a statement across an index descent, 3 appends and 3 stamps: the longest hold in the four traces, and a serial section a relation | 2 to 4 | `kPageLatchWaits` and `kPageLatchSpinTurns`; one relation against k |
| 2 | page 7 (BA-R8) | one exclusive hold a row across 1 append, **shared by unrelated relations** | 4 | the same tallies with **one relation a core**: the leaves, roots and undo pages are then private, so the page-latch waits left are page 7's |
| 3 | WAL stream latch | 6 holds a statement, 4 of them under a page latch, so its wait lengthens ranks 1 and 2 | 4 | the stream kind |
| 4 | the relation's lock partition (34-5) | 7 holds a statement | 4 to 8 | as above |
| 5 | the gauge line | 28 RMW a statement | 8 | `perf c2c` |

With one relation a core, rank 1 dissolves and page 7 is first.

**How to measure.** Interleaved A/B in `build-release` at `cores` 2, 4, 8 and
16, sessions placed evenly and pinned to cores of one kind, with the method
the operator names; the delta is the claim, never a figure by itself. For
each step read the `contention_*` waits by latch kind, the page-latch tallies, ASH in the last
run, server CPU a statement, and one `perf c2c` pass outside the timed cells.
The waits say nothing about ranks that are RMW: only `perf c2c` or an A/B does.

## Proposed order of work `[design]`

1. **Measure the three shapes first**, one relation against k relations. It
   separates the per-relation ranks from the instance-wide ones at no
   engineering cost. Trade-off: it delays step 2, which is small anyway.
2. **Take away work with no reader.** 20-6 (pin gauge out of release), 04-1 /
   14-1 (the gate the registry's other calls already have), 34-5 (a), H45's
   conditional wake, H53, and the index page read again under its own hold.
   Counted from the tables, together: `INSERT` from 46 holds to 39, `UPDATE`
   from 31 to 24, `SELECT` from 9 to 8; gauge-line RMW 28, 18 and 6 down to
   10, 6 and 0. Trade-off: several small edits on the hottest paths, each
   needing its contract suite; H53's rests on the pool no longer moving frames.
3. **One layout change**: 34-1, 34-4, 34-7, 19-4, 18-5, H27 and H38. No
   protocol moves. Trade-off: about 8 KiB, and the gain shows only from about
   4 cores, so it is measured at 8 and 16 or not claimed.
4. **34-2, then 34-3 (a).** Trade-off: a `[quiet-wrong]` change, for 2 of an
   autocommit write's 5 visibility walks.
5. **The row-id cursor, BA-R8 as written** (BA-S11): an instance-wide atomic
   under a logged ceiling keeps issue order across cores, which a per-core
   block would not. Takes page 7 and one append off all but one in 32 rows.
   Trade-off: up to 32 ids burned a crash, and two sentences of the Keystone
   rules restated by the operator (BA-Q8).
6. **22-4's leaf hold**, with the insert's undo record folded into its row
   record as `UPDATE_ROW` does: one append and two stripe-held steps fewer
   under the leaf. Trade-off: a new record kind, so a superblock question.
7. **Only if step 1 still shows them**: relation intentions counted per core
   (H45's structural step) and a latch-free or optimistic inner-page read
   (KG-133 says it is not built). Both are protocol changes with proofs owed.

## Recorded and still open

- Page 7 exclusive a row issued, over its log append: BA-R8 and BA-S11 (`instructions/v3.0.0/workorder-ba-parallelism.md:53`, `:939-966`, `:1102`), **not opened because the page-latch counters name no page** (`:1676-1680`). `docs/spec/wait-events.md` has no page-latch event either, so the one-relation-a-core cell above is the way to read it without a new counter. `known-gaps.md` has no entry for it beyond KG-133's pricing. 15-5 is its named-key arm.
- The per-fetch stripe holds, `live_pins_` and `hits_`: KG-133, 20-6, 20-7.
- Relation entry, three holds a unit: H45. Linear scans: 19-3.
- Assertion latch a commit: 04-1, 14-1. Window hash node: 19-5.
- Visibility slots, double ceiling walk, lease republication: H27, H38, H40, H60. Load slots: H57.
- Statistics parts unpadded: H35. Kick counters: 25-8. Writer's waiter counts and repeated request: 18-5, 18-4.
- CRC under the stream latch: 17-2. A flush that spins for another core's `write`: KG-511.
- Leaf fetched twice by an `UPDATE`: H53. Reply copies: H43. `SELECT` frames: H46. Id and `TXN_BEGIN` drawn at an undeclared `BEGIN`: `docs/pending/lazy-id-assignment-census.md`.
- Not on these four paths: 04-2, 14-7, 13-5, 21-5 (no assertion, heap or spill), H51 (planned joins), 20-1 to 20-5 (misses and writeback).

## Checked and sound

- `StripedLatch` pads each stripe to a line, and `CoreLoad`, `UnitStamps`, `StatementEpochs` and the contention slots are padded per core.
- Transaction ids: `Next()` is core-local for 4,096 ids, then one latched cut from a durable lead; no sync on the statement's path.
- The undo tail is a page per core: its write fetch contends on counters and its stripe only.
- The no-refuse window takes the core's own stripe, not the whole latch.
- With no fence on the relation, a tuple take reads one counter and scans no other partition; a single-key window declares no range (cd:22298).
- The stream latch is not held over the log `write` or the sync outside a roll.
- Commit order (marker, append, entry, ceiling, in-flight, borrows) was followed end to end and matches `instance_visibility.hpp`'s argument.
