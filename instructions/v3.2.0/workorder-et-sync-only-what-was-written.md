# Work order ET - a writing commit's sync covers the segments written since the last sync, not every live segment: BQ's rung 3, with the commit as its consumer

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md`
§1), on the operator's word *"write milestone 1"* (given in Korean,
rendered here), the first of the next steps CLA reported after EQ, EP and
ER closed: the writing commit's sync breadth. Written by CLA in a claude.ai
session in the main checkout on `main` at `f011ecbb`
(`v3.5.1-94-gf011ecbb`), documents only, no worktree. **Every
`[source-read]` claim with a `path:line` was read by CLA at `f011ecbb`**;
nothing was built or run.

Tags: `[operator]`, `[source-read]`, `[measured]` (quoted), `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `bench/v3.5.1/results-eq-s2-flush-attribution-v3.5.1-86-g7328873d0.md`
(the attribution this order exists for); `bench/v3.5.1/results-eq-close-v3.5.1-86-g7328873d0.md`
("The mix, and what is left behind PostgreSQL");
`bench/v3.5.1/results-eg-s0-premise-v3.5.1-26-gd50d304f8.md` (the second
segment's price on an insert); `docs/inflight/known-gaps.md` WAL, *"Every
sync covers every live segment"*; BQ (`instructions/v3.0.0/workorder-bq-wal-segment-roll.md`
H3, rung 3, BQ-Q6); DY (`workorder-dy-segment-roll-off-the-latch.md`,
DY-Q2, open for DY-S0 only); EG (`workorder-eg-one-client-durable-write.md`,
EG-R2, EG-Q1); `docs/spec/wal.md` §3, §6.

## 0. What ET is

`[measured]` EQ-S2, scenario 5 at `strict` on `eqbench`: a `payment` commit
issues **0.99 syncs, on one thread, with no sync overlapping it**, and the
one sync is `fdatasync` on **every live segment, 5 of them, of which 4 hold
no unsynced byte**. Inside a payment's sync (strace's clock) the newest
segment's `fdatasync` is 127.5 us and the four older ones 264.9 us
together. The engine's own figure reproduces it: `commit.wal_flush` 358.5
us a payment (EO: 363.6 us) against PostgreSQL's sampled `WalSync` of
108.2 us. That is why `payment` is **0.53x** PostgreSQL alone and
`new-order` 0.61x (EQ close), and why the scenario 5 mix stops at 0.88x
after EQ.

`[measured]` EG-S0, a second consumer of the same cost: one client's
autocommit insert is 145.8 us with one live segment and 210.6 us with two
(`strict`), PostgreSQL 143.8 us; the second segment's own price is 52.0 to
61.0 us.

`[measured]` The live count is a state of the log, not of the commit
(EQ-S2): 5 in a window right after a load, 1 to 3 (mean 2.77) in the mix
once the checkpoint cadence had recycled. **So a writing commit's price
today depends on how long ago the log was last recycled**, and nothing the
operator reads names that.

`[source-read]` Why every segment: `FileLogDevice::SyncTimed`
(`src/wal/file_log_device.cpp:581-632`) copies the live run's descriptors
under `segments_mutex_` and `fdatasync`s each. Its comment
(`:582-597`) gives two reasons and forbids narrowing the loop to the tail:

- a late write into an earlier segment is pending until that segment's own
  descriptor is synced;
- `WalStream::Sync` captures `flushed_lsn()` and only then calls the device
  sync (`src/wal/stream.cpp:605-624`), so a roll can land in between, and a
  tail-only sync would publish a watermark whose bytes sit unsynced in the
  previous segment.

Both reasons forbid **the tail only**. Neither forbids **the segments
written since their last sync**, which is what the known-gaps entry already
names as enough, and what BQ wrote as rung 3 (H3) without building it.

`[design]` ET is: **a sync `fdatasync`s exactly the segments that hold a
byte written since that segment's last successful sync**, by a per-segment
record the device keeps itself; the device contract (`log_device.hpp:140-142`,
"makes every prior write ... durable") does not change; the proof BQ's H3
owes is written and reviewed **before any code** (S0), and each of its
interleavings gets a cell that forces it (S1).

## 1. History: why this was not built before, and why it is now

`[source-read]` This cut was priced three times and declined each time
against a bar it was not aimed at:

| when | order | bar | verdict |
|---|---|---|---|
| 2026-10-12 | BQ (H3, rung 3; BQ-Q6 (a)) | a segment roll's hold p99 at `relaxed` | non-tail syncs 39.8-72.0 % of step c, but with all removed the hold p99 stays 652-780 ms; recorded unable to meet BQ's bar, not built |
| 2026-11-27 | DY-S0 (DY-Q2, CLA's proposal revised to (b), **unmarked**) | rung 4's need | a per-segment durable record is not what rung 4 needs; "about 50 us a live segment a sync" judged not worth a second `[quiet-wrong]` proof inside DY |
| 2026-11-28 | EG (EG-R2, EG-Q1 (a)) | one client's insert | the gap found, but "the breadth of a sync is DY's", so EG's cut (S2) was not opened |

`[design]` What is new: **the consumer is the writing commit**, measured
at 0.99 syncs a commit with no overlap, so every clean segment's
`fdatasync` lands on a client's latency in full. EQ-S2 met EQ-Q3's gate
("a cut only on a cause that is the engine's and not DY's"; no roll in the
payment window) and left the opening to the operator. The model from its
microbenchmark is **up to about 220 us of a 358 us `strict` commit at 5
live segments**, unverified in the engine.

**The ownership collision.** EG-R2 places "the breadth of a sync" in DY,
and DY-Q2 is unmarked. ET cannot open while DY-Q2 could still take the
same code. ET-Q0 settles it.

## 2. The design `[design]`

### 2.1 The per-segment record

The table `segments_` (`include/kds/wal/file_log_device.hpp:246`) holds
`std::shared_ptr<const FileDescriptor>`. ET replaces the element with a
small owned record, still held by `shared_ptr` so BC-R4 ("a descriptor
outlives every `Sync` that copied it", `file_log_device.hpp:57-63`) holds
unchanged:

- `fd` - the descriptor, as today;
- `written` - `std::atomic<std::uint64_t>`, bumped by `WriteAt` **after**
  its `pwrite` loop returns OK, `memory_order_release`;
- `synced` - the value of `written` that the last successful `fdatasync`
  of this segment was started after; read and written only by `SyncTimed`.

A segment is **clean** when `written == synced` at a sync's load.

### 2.2 The sync

`SyncTimed` copies the records under `segments_mutex_` as today. For each,
outside the lock: `g = written.load(acquire)`; if `g == synced`, skip;
else `fdatasync`, and on success `synced = g`. A failed `fdatasync` leaves
`synced` alone and returns the error (the stream fail-stops, `stream.cpp`
`SyncDevice`), as today.

### 2.3 Where a record starts

- **At open (`OpenImpl`)**: every adopted segment starts **dirty**
  (`synced` a sentinel no `written` equals). After a process crash the
  previous run's page-cache bytes in any segment are durable only after a
  sync of that segment; `WalStream`'s open syncs the device before it
  claims the scanned tail durable (`stream.cpp:84-96`), and that first sync
  then covers the whole run, as today (BQ H3, "at open").
- **At creation (`CreateSegmentTimed`)**: the body and the header are
  synced before the rename (`file_log_device.cpp:445-465`), so a new
  segment starts **clean** (`written == synced == 0`).
- **`OpenReadOnly`**: no `WriteAt`, no change.

### 2.4 What does not change

- The `LogDevice` interface and its contract; `MemoryLogDevice`; every test
  device (`tests/wal_*_test.cpp`, `tests/checkpoint_*_test.cpp`).
- `WalStream`, `WalWriter`, the durability ladder (`wal.md` §6), the roll,
  `DetachBelow`, `ReclaimDetached`.
- `SyncDirectory` (a roll's and a reclaim's directory sync).
- The comment's two reasons stay true; the comment is rewritten to say
  what is synced and why that set is enough, and keeps forbidding the tail
  only.

### 2.5 The instrument

`DeviceSyncTiming` (`include/kds/wal/log_device.hpp:82-86`) already
carries `segments`, "the segments the sync covered", printed per roll as
`sync_segs` (`src/wal/manager.cpp:368`) and totalled by the stream.
**One quantity, one name**: ET keeps `segments` as the live run the sync
looked at and adds `synced`, the `fdatasync` calls it issued, beside it in
the same three places. The consumers are the roll record (BQ-S1's), and
ET-S2's close, which must show `synced` falling to 1 a commit where
`segments` stays at the live count.

## 3. The proof owed before any code `[quiet-wrong]`

BQ's H3 wrote the obligations; ET adopts them as written and adds two the
per-segment record introduces. **Every byte below a published durable LSN
must be covered by an `fdatasync` of its segment that started after that
byte's `pwrite` returned.** S0 writes a proof for each, with its
`path:line`, and the review reads it before S1:

- **P1. Both callers' paths to the device sync.** `WalStream::Sync`
  (`stream.cpp:605-624`) and `SyncDevice` from a roll; the open's direct
  `device->Sync()` (`stream.cpp:94`); `restore.cpp:73`, `:211`. P1 also
  shows **one `SyncTimed` at a time per device** (the stream's
  `sync_mutex_`, and the open and restore paths being single-threaded),
  since `synced` is a plain field.
- **P2. The watermark's ordering.** Each `WriteAt` that a flush issues is
  followed in its own thread by `flushed_lsn_.store(..., release)`
  (`stream.cpp:570`, `:601`), and `WalStream::Sync` reads `flushed_lsn()`
  before the device sync. So the `written` bump of every byte below the
  captured watermark happens-before the sync's `written.load(acquire)`.
  This is the lemma the whole cut rests on; it must also hold for the
  relaxed stores at `stream.cpp:193` and `:214` (the open's resume), or
  show those precede the open's sync with no concurrent flush.
- **P3. A roll between capture and sync.** The previous segment was
  written and not synced, so it is dirty and is synced; the new segment
  holds no byte below the watermark.
- **P4. A write racing a sync.** A `pwrite` whose bump is not seen by the
  load is above the captured watermark (P2) and is not claimed; the next
  sync sees it dirty.
- **P5. Across `DetachBelow`.** A detached segment leaves the table; a
  sync's copy keeps its record alive (BC-R4). Detaching never makes a
  durable byte depend on a skipped sync, since only segments wholly below
  the durable redo start are detached (`wal.md` §11-4).
- **P6. Across a failed sync.** `synced` does not move on failure, and the
  stream is stopped before any watermark moves (`SyncDevice`).
- **P7. At open.** §2.3: every adopted segment starts dirty.
- **P8. The comment's first reason, a late write into an earlier
  segment.** The census of `WriteAt` callers at `f011ecbb` is three:
  `ScrubTail` (`stream.cpp:264`, at open, before the open's sync), the
  unlatched flush (`:564`) and `FlushLocked` (`:593`), each into the
  segment of `flushed_lsn()`. Under §2.1 a late write into any segment
  marks that segment dirty, so ET does **not** depend on the reason being
  stale; S0 records which it is.
- **P9. The prepared body and the header.** A segment's creation
  `fsync`s its body and header before its name exists
  (`file_log_device.cpp:445-465`); starting clean claims nothing those
  syncs did not make durable.
- **P10. Page writeback and the archiver.** Every other reader of the
  durable point (DY-R1's list: the page writeback gate, the archiver, the
  checkpoint's fold) reads only `durable_lsn`, which P1 to P9 keep
  truthful. S0 confirms the list at `f011ecbb`.

## 4. Rules

- **ET-R1** `[quiet-wrong]` No code before S0's proof is written and its
  review has read it; a gap in any of P1 to P10 stops ET at S0.
- **ET-R2** `[quiet-wrong]` No `durable_lsn` is published that a skipped
  `fdatasync` would have covered. Each interleaving of P3 to P7 gets a
  cell that forces it with a barrier and is repeated (BQ H3's form).
- **ET-R3** The device contract and every other `LogDevice` are
  unchanged (§2.4).
- **ET-R4** Zero overhead at one core: the cut adds one atomic increment
  per `WriteAt` (one a flush, not one a record) and one load per live
  segment per sync. The standard point cells (`bench/README.md`) are run
  and must sit inside their floor.
- **ET-R5** Nothing of DY's roll, and nothing of the checkpoint cadence
  (§6): ET changes which descriptors a sync visits and nothing else.
- **ET-R6** Every figure in ET's results is from the engine's own counters
  (`commit.wal_flush`, `synced`, `segments`), with strace used only to
  confirm counts, since its clock inflates a sync (EQ-S2, "What the
  instrument adds").

## 5. Items for the operator (ET-Q), CLA's proposals

| item | question | proposal |
|---|---|---|
| ET-Q0 | Ownership against DY-Q2 and EG-R2 | **(a)** DY-Q2 is marked (b), the narrowed sync left out of DY, and ET owns it; EG's reading of EG-R2 stands for EG. (b) ET folds into DY as DY-S1. **The operator's own mark**: it settles an unmarked item of an open order |
| ET-Q1 | The record | **(a)** per segment, §2.1: correct whatever writes into which segment (P8). (b) one watermark, "every segment below N is clean", set when a sealed segment is synced: smaller, but true only if P8's reason is stale, which ET would then have to keep true forever. `[quiet-wrong]` |
| ET-Q2 | The bar | **(a)** at `strict`, scenario 5's `payment` and `new-order` alone at the live count EQ-S2 measured (5): `commit.wal_flush` a commit falls by more than the larger spread, and `synced` a commit is 1.00 where `segments` is 5; the same cells at 1 live segment do not move (control). Nothing set in advance beyond that; PostgreSQL in the same window for the ratio |
| ET-Q3 | The instrument | **(a)** `synced` beside `segments` in `DeviceSyncTiming`, the roll record and the stream's totals (§2.5); no new `SHOW META` key unless the close reads one. (b) also a live-segment gauge in `SHOW META`, which EQ-S2 found no statistic for |
| ET-Q4 | `group` | **(a)** in scope: the writer thread's sync is the same `SyncTimed`, so `group` commits and D3's tick gain the same cut; the close measures `group` beside `strict` |
| ET-Q5 | The live count itself | **(a)** not ET's: how fast the fold recycles (the checkpoint cadence, `wal.md` §11) is a separate lever, recorded in known-gaps; ET makes the count cost nothing rather than making it smaller |
| ET-Q6 | Open after | **(a)** ET-Q0 marked; may run beside ES, before EN's S1 does not matter (EN touches the wake, not the device) |

### Marks

Written: none. **ET-Q0 and ET-Q1 are written as not to be adopted on the
standing go-ahead**: ET-Q0 settles another open order's unmarked item, and
ET-Q1 is `[quiet-wrong]`. If a go-ahead reaches them, CLA stops at S0's end
and reports, rather than adopting them as EQ-Q2 was (`raft-marks-2026-11-28.md`
§29).

## 6. Stages

- **ET-S0 the proof and the premise** (ET-R1): P1 to P10 written with
  `path:line` at the opening commit; the census of `WriteAt` and `Sync`
  callers; EQ-S2's payment window re-run on the opening binary with
  `segments` read per sync, so S2 has its own OLD. A review reads the proof.
  No engine code.
- **ET-S1 the record and the narrowed sync** (ET-Q1, ET-Q3): built; the
  cells of ET-R2 (roll between capture and sync, write racing a sync,
  detach during a sync, a failed sync stopping the log, open over dirty
  segments - the last by a device seam that reports which segments a sync
  visited, since a process kill does not lose the page cache); the
  comment at `file_log_device.cpp:582-597` rewritten; `wal.md` §3 and §6
  revised; the full suite green.
- **ET-S2 the close** (ET-Q2, ET-Q4): scenario 5's `payment` and
  `new-order` alone and the 60 s mix on `eqbench`, `strict` and `group`, at
  5 live segments and at 1, OLD against NEW interleaved, a fresh server
  each, PostgreSQL 18.7 in the same window; EG-S0's insert cell at one and
  two live segments; the standard point cells (ET-R4). A results file
  `bench/v3.5.1/results-et-close-<describe>.md`.
- **ET-S3 the records**: the known-gaps entry *"Every sync covers every
  live segment"* closed or narrowed with the figure; DY-Q2's row and EG's
  pointer updated; the register and the index.

## 7. What ET does not do

- It does not touch the roll, its latch or its body build (DY, DG).
- It does not change how often the log is recycled (ET-Q5).
- It does not change any durability rung's meaning (`wal.md` §6) or what a
  client is told at `COMMIT`.
- It does not address the autocommit read of a not-yet-durable commit
  (`known-gaps.md`, *"An autocommit `SELECT` can answer a commit a crash
  would lose"*), which is EQ-Q2's question and stays the operator's.
- It does not narrow the sync to the tail. That stays forbidden.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-11-29

In the main checkout on `main` at `f011ecbb`, documents only. Not opened;
no build, no run.
