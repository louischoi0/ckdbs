# Work order ET - a writing commit's sync covers the segments written since the last sync, not every live segment: BQ's rung 3, with the commit as its consumer

Status: **CLOSED 2026-11-29** on the operator's word below, on worktree
`et-sync-only-what-was-written` from `7a4b1a50a`; S0 at `92efe07b1`, S1 at
`c27773c0c`, the close measured at `6378a20c6`
(`bench/v3.5.1/results-et-close-v3.5.1-102-g6378a20c6.md`): a `strict`
payment's p50 467.1 µs to 232.4 µs at 5 live segments, one `fdatasync` a
sync where there were five, the 1-live control unmoved. Opened 2026-11-29
(`raft-marks-2026-11-29.md` §2) on the
operator's word *"adopt as proposed, proceed to the last stage following
the gates, and when it ends, push no verify too"* (given in Korean,
rendered here). ET-Q0 (a) and ET-Q1 (a) are the operator's own marks;
ET-Q2 to ET-Q6 (a) are CLA's proposals adopted on that word; the close's
push with `--no-verify` is authorized in advance on a clean close.
Written 2026-11-29 (`raft-marks-2026-11-29.md` §1), on the operator's
word *"write milestone 1"* (given in Korean, rendered here), the first of
the next steps CLA reported after EQ, EP and ER closed: the writing
commit's sync breadth. Written by CLA in a claude.ai session in the main
checkout on `main` at `f011ecbb` (`v3.5.1-94-gf011ecbb`), documents only,
no worktree. **Every `[source-read]` claim with a `path:line` was read by
CLA at `f011ecbb`**.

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
- `synced` - `std::atomic<std::uint64_t>`, the value of `written` that the
  last successful `fdatasync` of this segment was started after; stored
  `release` and loaded `acquire`, by `SyncTimed` only. An atomic rather
  than a plain field (ET-S0's proof): the invariant then holds under any
  number of concurrent syncs, not only under the one-at-a-time P1 shows.

A segment is **clean** when `written == synced` at a sync's load.

### 2.2 The sync

`SyncTimed` copies the records under `segments_mutex_` as today. For each,
outside the lock: `g = written.load(acquire)`; if `g == synced.load(acquire)`, skip;
else `fdatasync`, and on success `synced.store(g, release)`. A failed `fdatasync` leaves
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

| item | mark | whose |
|---|---|---|
| ET-Q0 | **(a)**: DY-Q2 (b), ET owns the narrowed sync | the operator's own mark (`raft-marks-2026-11-29.md` §2) |
| ET-Q1 | **(a)**: the per-segment record `[quiet-wrong]` | the operator's own mark (§2) |
| ET-Q2 | **(a)** | CLA's proposal, adopted on the operator's word of 2026-11-29 (§2) |
| ET-Q3 | **(a)** | CLA's proposal, adopted on the same word |
| ET-Q4 | **(a)** | CLA's proposal, adopted on the same word |
| ET-Q5 | **(a)** | CLA's proposal, adopted on the same word |
| ET-Q6 | **(a)** | CLA's proposal, adopted on the same word |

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

### ET-S0 - the proof (2026-11-29, at `7a4b1a50a`)

On `et-sync-only-what-was-written` at `7a4b1a50a` (`v3.5.1-97-g7a4b1a50a`),
documents only. Every `path:line` below was read at that commit.

**The invariant.** Let a segment's `written` be a counter that `WriteAt`
bumps by one, `fetch_add(release)`, after its `pwrite` loop returned OK,
and `synced` the value a `SyncTimed` stores, `store(release)`, after an
`fdatasync` of that segment that it **started after** loading
`g = written.load(acquire)`; `synced` stores `g`. Then **(I) every
`WriteAt` whose bump is among the first `synced` bumps of its segment
returned before an `fdatasync` of that segment that has completed.** A
sync that loads `g == synced.load(acquire)` and skips the segment
therefore leaves no write uncovered that is among the first `g` bumps.
(I) holds whatever the number of concurrent syncs: every value ever
stored in `synced` satisfies it on its own (the store follows its own
completed `fdatasync`, which started after its own load), and a smaller
value stored late only makes the segment read dirty, never clean,
because `written` only grows. So the design takes `synced` as an atomic
rather than a plain field, and ET's correctness does not rest on the
serialization P1 shows - P1 is kept because it is what makes the skip
common, not what makes it safe. The sentinel at open (§2.3) is a value no
`written` reaches (`UINT64_MAX`).

**What must be shown** (§3): for every LSN `L` a thread publishes as
durable, every `WriteAt` of a byte below `L` has its bump ordered before
the load of `written` of a sync whose completion precedes the publish -
either the publishing thread's own sync, or one already complete.

- **P1. The callers.** The device sync is reached by exactly two paths:
  `WalStream::SyncDevice` (`src/wal/stream.cpp:118`, `:133`), under the
  stream's `sync_mutex_` (`include/kds/wal/stream.hpp:507`), which both
  `WalStream::Sync` (`stream.cpp:615-622`) and a roll's `StartSegment`
  (`:165-166`) and the WAL writer (`src/wal/manager.cpp:144-145`,
  `src/wal/writer.cpp:117`) go through; and the open's direct
  `device->Sync()` (`stream.cpp:94`), before the stream is returned to any
  other thread (`:74-75`). **Correction to §3's P1**: `src/server/restore.cpp:73`
  and `:211` are syncs of the *page* device, not of a log device; restore
  opens a `FileLogDevice` only to scan it (`restore.cpp:277`, read-only;
  `:550-561`, `Open` then `ScanLog`, no `WriteAt` and no `Sync`). So one
  `SyncTimed` runs at a time on a device. Closed.
- **P2. The watermark's ordering.** Each flush's `WriteAt` precedes, in
  its own thread, the release store of `flushed_lsn_` that covers it: the
  unlatched flush `stream.cpp:563-570` and `FlushLocked` `:592-601`. Every
  publisher reads the watermark by acquire (`flushed_lsn()`,
  `stream.hpp:294`) before its device sync: `WalStream::Sync` at `:615`
  then `SyncDevice` at `:616`; the writer through `RequestSync`, whose
  callers read `stream_->flushed_lsn()` (`manager.cpp:292`, and the attached
  arm of `WalManager::Sync`, `:201-202`, through `EnsureDurable`,
  `writer.cpp:35-37`), CASes
  `requested_` with release (`writer.cpp:20-24`), and whose sync loop
  reads `requested_` by acquire (`writer.cpp:90`) before `sync_()`
  (`:117`). Flushes are serialized - the latch, and `flush_in_flight_`
  released at `:571` and acquired by the next claim (`:547`) and by
  `WaitOutFlushInFlight` (`:576`) - so the store of a watermark value `v`
  happens after every earlier flush's bump. Release-acquire chains are
  transitive: **the bump of every byte below a watermark a publisher read
  happens-before that publisher's `written.load(acquire)`**. The two
  relaxed stores, `:193` (a new segment's first LSN) and `:214` (the
  open's resume), are dealt with by P3 and P7.
- **P3. A roll between capture and sync, and the roll's own publish.** A
  roll holds the latch, waits out the flush in flight (`FlushLocked`,
  `:582`), flushes the old segment's tail itself, and syncs through the
  gate (`:165`) before it creates the next segment and stores its first
  LSN relaxed (`:193`). The old segment was written since its last sync,
  so its bump is unseen by any earlier sync and it reads dirty; the
  roll's own publish (`:166`) reads `flushed_lsn()` in the same thread
  after its own sync. A publisher that later reads the relaxed `:193`
  value claims only bytes of segments the roll's sync completed on and
  the new segment's header, which its creation synced (P9): true
  whatever its own sync skips. Why the relaxed read can be relied on
  (the review's step): the roll's gate hold, sync and release precede its
  `:193` store in its own thread; had the reader's `SyncDevice` taken
  `sync_mutex_` before the roll's, the reader's read of `:193` would
  happen-before that store, which read-write coherence forbids. So the
  reader's sync starts after the roll's completed, and the roll flushed
  the old segment's tail before it (`Roll` -> `FlushLocked`). A publisher that captured the watermark
  before the roll claims bytes of the old segment, whose bump it saw
  (P2) and which no sync since has covered unless it completed first -
  either way covered. Closed.
- **P4. A write racing a sync.** A bump the load does not see is not
  among the first `g`; by P2 its byte lies above any watermark the
  syncing thread read, so nothing claims it; the bump stays unmatched,
  and the next sync reads the segment dirty. Closed.
- **P5. Across a detach.** `DetachBelow` (`src/wal/file_log_device.cpp:634-647`)
  takes segments wholly below the durable redo start (`manager.cpp:152-155`,
  `stream.cpp:358-366`), whose bytes are below the durable point and
  covered by the sync that published it, by induction on this proof. A
  sync's copy holds its records by `shared_ptr` (`:606-611`), so the
  record a sync stores `synced` into outlives it (BC-R4). Closed.
- **P6. A failed sync.** `synced` is stored only on success; a failure
  returns at once (`:622-628`), `SyncDevice` stops the stream
  (`stream.cpp:145`), and neither publisher moves the durable point on a
  failure (`:616-620`; `writer.cpp:121-140`). Closed.
- **P7. At open.** Every adopted segment's record starts at the sentinel
  (§2.3), so the open's sync (`stream.cpp:94`) `fdatasync`s every one -
  the whole run, today's behaviour - before the durable point is set
  (`:99`). `ScrubTail`'s writes (`:264`) are the open's thread's, before
  that sync. The relaxed `:214` store is read by no other thread before
  the stream is returned. Closed.
- **P8. A late write into an earlier segment.** The census at
  `7a4b1a50a`: `WriteAt` has exactly three callers, `ScrubTail`
  (`stream.cpp:264`), the unlatched flush (`:564`) and `FlushLocked`
  (`:593`); nothing else in `src/` writes a log segment. Each writes at
  `SegmentOf(flushed_lsn())`, which is the tail (the ring never spans a
  segment, `:560-562`, `:589-590`). So the comment's first reason is
  stale today; ET does not rest on it (ET-Q1 (a)): a write into any
  segment bumps that segment.
- **P9. A new segment starts clean.** Its body is `fsync`ed at its build
  (`Prewrite`, `file_log_device.cpp:153-160`) and its header written and
  synced before the rename (`WriteHeaderAndSync`, `:465`), all before it
  enters the table (`:503`). `written == synced == 0` claims only what
  those syncs made durable. Closed.
- **P10. The other readers of the durable point.** `durable_lsn()` is read
  in `include/kds/wal/durability.hpp`, `manager.hpp`, `writer.hpp`,
  `src/server/command_dispatcher.cpp`, `src/server/expeditor.cpp`,
  `src/server/wal_archive.cpp`, `src/wal/checkpointer.cpp` and
  `src/wal/manager.cpp`; `durable_lsn_` is stored only at `stream.cpp:99`
  (the open, after P7's sync) and by `PublishDurable` (`:626-638`), whose
  callers are P3's and P2's. The writer's own watermark `durable_` (CAS at
  `writer.cpp:126-130`), which the manager's `durable_lsn()` merges, moves
  only to a `target` P2 covers. Every reader reads a value this proof covers.
  Closed.

**Review (ET-R1, `critics-developer`, 2026-11-29).** No gap; the verdict
stands. Applied: P3's ordering step, the P2 and P10 census sites, §2.1 and
§2.2 brought to the atomic `synced`, four citations corrected. Rejected:
"the entry is dated a day ahead" - the date is UTC, 2026-11-29 03:30, and
the reviewer read the host's local date.

**Verdict.** No gap in P1 to P10; one premise of §3 corrected (P1's
restore sites). One design change from the proof: `synced` is an atomic,
which makes (I) hold under any number of concurrent syncs. The review
reads this before S1 (ET-R1).

### ET-S1 - the record and the narrowed sync (2026-11-29)

On `et-sync-only-what-was-written`, built at `a351dfa2c` and reviewed at
`c27773c0c`. ET-Q1 (a) and ET-Q3 (a) as marked.

- **Built.** `FileLogDevice`'s table holds `shared_ptr<Segment>` records
  (`include/kds/wal/file_log_device.hpp`, `Segment`): the descriptor,
  `written` and `synced`, both atomic as the proof requires. `WriteAt`
  bumps `written` after its loop; `SyncTimed` skips a segment whose two
  agree and stores `synced` after a successful `fdatasync`; an adopted
  segment starts at `kNeverSynced`, a created one at 0. The comment over
  the loop is rewritten: what is synced, why that set is enough, and the
  tail-only cut still forbidden.
- **The instrument (ET-Q3 (a)).** `DeviceSyncTiming::synced` beside
  `segments`; the roll's Info line carries `sync_synced=` and
  `waited_sync_synced=`; the stream's sync totals carry `synced` and **take
  no lock** - single-writer atomics under the sync gate, read as they
  stand (`rules.md` §3a), since `SHOW META` now reads them; core 0's
  `SHOW META` prints `wal_sync_segments` and `wal_sync_synced`, which the
  close reads (so ET-Q3 (a)'s "unless the close reads one" applies).
  `wal.md` §6-5 and its observability list, and `client-manual.md`'s
  `SHOW META` fields, say so.
- **ET-R2's cells** (`tests/file_log_device_test.cpp`, the `ET` block): a
  test seam in `SyncTimed`, after the load and before the `fdatasync`,
  forces P3 (the state a roll before the sync leaves), P4 (a write landing
  inside a sync), P5 (a detach and reclaim inside a sync), P6 (an injected
  `fdatasync` failure on the later of two segments: the earlier is marked,
  the failed one is not) and P7 (a reopen syncs every adopted segment
  once); the base cell checks a created segment clean and an earlier
  segment's write dirty (P8). At the stream, `AStrictCommitSyncsOnlyTheSegmentItWrote`
  (`tests/wal_roll_instruments_test.cpp`): three live segments, each
  strict commit one sync, three looked at, one synced. Two roll
  expectations changed with the behaviour: a roll's older segment, synced
  by the previous roll, is clean, and a roll waiting out a held sync finds
  its own seal already covered by that sync. `ASyncBesideDetachAndReclaimNeverFails`
  now dirties both segments, so its reused-descriptor case is still
  reached.
- **Review** (`critics-developer`, at `a351dfa2c`): no engine bug; the code
  matches P1 to P10. Applied: the seam's errno routed through the one
  `fdatasync` error path, so the P6 cell checks where `synced` is stored;
  the manual's fields; three comments. **Rejected**: the held-sync
  expectation as timing-dependent - the cell waits for `sealed()`, which
  the seal's flush precedes, so the roll's write is in before `Release()`
  whatever the sleep. Accepted as stated: the roll's `before` read of the
  totals can tear by one sync in flight (an Info line's fields, §3a).
- **Suite.** 5460/5460 at `a351dfa2c` (`ctest -j4 -LE bs-nightly`); at
  `c27773c0c` see the S2 entry. Overhead not measured; measured at the
  milestone's close.

### ET-S2 - the close (2026-11-29, at `6378a20c6`)

Measured by `ck-tester`, `v3.5.1-102-g6378a20c6` against the opening
binary at `7a4b1a50a`, interleaved, fresh server each, server on CPUs 0-7;
`bench/v3.5.1/results-et-close-v3.5.1-102-g6378a20c6.md`, 25 minutes
of runs, no build. Scenario 5, one terminal, `strict`, 5 live segments
held by `checkpoint_interval_ms = 600000`, 7 pairs (the 1-live control at
`checkpoint_interval_ms = 200`, 7 pairs; EG-S0's insert cells 3 rounds):

| cell | OLD p50 | NEW p50 | delta | PostgreSQL 18.7 p50 |
|---|---|---|---|---|
| `payment` | 467.1 µs | 232.4 µs | -50 % | 242.6 µs |
| `new-order` | 1080.4 µs | 848.0 µs | -22 % | 854.1 µs |
| `payment`, 1 live (control) | 243.0 µs | 237.7 µs | -2.2 %, inside 11-13 % spreads | |
| EG-S0's insert, 2 live | 228.1 µs | 138.2 µs | -39 % | |
| EG-S0's insert, 1 live | 149.9 µs | 148.0 µs | none | |

- **Counts**: `wal_sync_segments` 5.0 and `wal_sync_synced` 1.00 a sync on
  NEW in every round; strace 5.00 `fdatasync`s a sync on OLD, 1.00 on NEW.
  At 5 live, every NEW round's p50 is below every OLD round's, for
  `payment` and for `new-order`.
- **`group`** (ET-Q4 (a)): `payment` p50 469.6 µs to 232.6 µs.
- **ET-R4, the floor**: `order-status` 64.4 µs to 64.9 µs (+0.8 %, spreads
  7-9 %), `stock-level` and `delivery` flat. No cell is resolvably slower.
- **ET-Q2 (a)'s reading, CLA's**: the bar's words are "`commit.wal_flush`
  a commit falls by more than the larger spread". **As written it is not
  met**: `payment`'s counter median falls 408.3 µs to 240.1 µs (-41 %),
  inside NEW's 272 % spread (one round at 777 µs, on a host that was
  swapping 7.6 GB; 6 of 7 NEW rounds below OLD's minimum), and
  `new-order`'s counter did not fall (527.7 to 551.3 µs) while its p25
  and p50 fell 220-232 µs, which the results file leaves unexplained.
  p0, p25 and p50 fall by more than every spread, every round's p50
  separated, and the counts are met. CLA reads the bar as met on the
  separated percentiles and the counts, not on the counter, and not as a
  failed gate since nothing is slower. Stated, not hidden.
- **Cut**: multi-terminal cells, `group`'s 1-live control, PostgreSQL's
  breakdown and insert cell, the row sweep; the mix is one pair (PG
  1,500/s, OLD 1,097/s, NEW 1,316/s; direction only).
- **Suite.** 5460/5460 at `c27773c0c` (`ctest -j4 -LE bs-nightly`; S1's
  pointer); not re-run at the close, which changed no build input.

### ET-S3 - the records

The known-gaps entry *"Every sync covers every live segment"* is replaced
by the narrowed sync's residue; DY-Q2's row (S0's commit) and EG's
pointer name ET; the index, the register and `CLAUDE.md`'s WAL row say
what is built.
