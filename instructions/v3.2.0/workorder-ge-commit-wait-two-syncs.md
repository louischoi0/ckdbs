# Work order GE - the commit's two syncs: the wait for the sync in flight (W3) and the sync itself (W4), each long sync's cause found, and three changes tried as spikes - the log on a device of its own, a second sync in flight, and a write that is durable when it returns (exploratory)

Status: **WRITTEN 2026-12-02, not opened** (`raft-marks-2026-12-02.md`
§7). Written on the operator's words, each given in Korean and rendered
here: *"We must focus on reducing the W2 and W3 waits"*; then, to CLA's
answer that GC-S2 measured `w2_flush` at 0.0 to 0.1 % of the wait and that
W3's size follows W4's tail, with three levers named and an exploratory
order offered, *"W3, W4"*. **That GE's subject is W3 and W4 is the
operator's word; that an order is written is CLA's reading of that reply
to CLA's offer**, and the operator may discard it. Written by CLA in a
claude.ai session on `ge-commit-wait-two-syncs`, a branch of the session's
clone, from `f08882569` (`v3.6.1-6-gf08882569`, `origin/dev`), documents
only. **Nothing was built, run or measured.** §1 is read in the tree at
`f08882569`; every figure is GC's, quoted with its file. **No item of §5
carries a mark.**

**Exploratory, with spikes.** GE finds what makes a sync long, measures the
two spans where nothing else shares the device, tries each candidate as a
spike that reaches no `dev` tree (GE-R5), and builds one only on the
operator's word (GE-Q6).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `f08882569`; `[measured]` quoted, with its results
file; `[design]` CLA's, unbuilt; `[assumed]` unverified.

Related:
`instructions/v3.2.0/workorder-gc-commit-wait-outside-the-sync.md` (GC,
closed narrow: the five spans, their counters, and the reading this order
starts from); `bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`
(§0's figures);
`bench/v3.5.3/results-gc-close-commit-spans-overhead-v3.5.3-283-g2ea8e01b1.md`
(the close's spread, GE-R4's floor); `docs/inflight/known-gaps.md` KG-498,
KG-499, KG-500; FZ (`workorder-fz-run-queue-wait.md`, open: FZ-S4's levers,
the run queue beside the commit); DY (`workorder-dy-segment-roll-off-the-latch.md`,
open: the roll's sync under the append latch, KG-040), whose sync passes the
same gate; FA-S4 (the one-core inline sync's policy); ET
(`workorder-et-sync-only-what-was-written.md`: what a sync covers);
`docs/spec/wal.md` §3, §6, §8; `include/kds/wal/stream.hpp`'s protocol
header and `SyncDevice`; `include/kds/wal/file_log_device.hpp`;
`docs/spec/wait-events.md`, `commit.wal_flush`; `sim/README.md`
(`ckdbs-sim-mc`).

## 0. What GE is

`[measured]` GC-S2, second pass, `2ea8e01b1`, scenario 5, `group`, one run
a cell, the data file and the log on one xfs device shared with other
sessions' builds:

| cell | wait a parked commit, µs | `w3_sync_wait` | `w4_sync` | W1 + W2 + W5 | commits through two syncs | device syncs/s | a sync, mean µs |
|---|---|---|---|---|---|---|---|
| c4-t32 | 11,120 | 5,917 (53.2 %) | 5,126 (46.1 %) | 78 | 92 % | 752 | 1,324 |
| c8-t32 | 8,548 | 5,131 (60.0 %) | 3,358 (39.3 %) | 59 | 92 % | 1,056 | 905 |
| c1-t32 | 10,196 | 4,369 (42.8 %) | 5,716 (56.1 %) | 112 | 94 % | 174 | 5,739 |
| c4-t8 | 2,682 | 1,608 (59.9 %) | 1,053 (39.3 %) | 22 | 88 % | 1,539 | 626 |

- **The wait is W3 and W4.** Everything else - the park to the drain, the
  flush, the durable point to the resume - is 0.7 to 1.1 %. GC-S2 refuted
  GC's H1, H2 and H4 and spiked nothing (GC-R1).
- **W3 is one sync in flight waited out; W4 is the sync that covers the
  record.** 88 to 94 % of the commits waited through exactly two device
  syncs. GC's H3 stands: W3 is 0.76 to 1.53 of W4.
- **The long syncs carry both spans.** 2 to 8 % of the device's syncs last
  8.2 to 16.4 ms and carry 17 to 36 % of the syncs' time; under half a
  percent last 262 ms and over and carry 17 to 26 %. 8 to 31 % of the
  commits have a `w3_sync_wait` of 8.2 to 16.4 ms, which is 25 to 73 % of
  that span's time. In a second with 1,000 syncs or more a sync is 0.53 to
  0.68 ms; in a slower second it is 1.4 to 5.7 ms (the results file's
  "Fast seconds and slow seconds").
- **Why a sync is long is not established** (KG-498): the cells share the
  device with the data file and with other sessions' builds, and no record
  says what else the device was doing.
- **At one core the writer waits for the reactor's CPU** 2,877 µs a sync,
  66 % of `w3_sync_wait` in `c1-t32` (KG-499); above one core 9 to 31 µs.

**What W3's size says** `[design]`, CLA's reading, to be checked (H3): a
commit whose record is written while a sync runs waits out the rest of it.
If records arrive at random through time, the time left of the sync they
land in is weighted by that sync's length, so its mean is
`E[S²] / (2 E[S])` for sync length `S`, not `E[S] / 2`. A device whose
syncs are mostly short with a few long makes W3 as large as W4 or larger,
as measured. **Then W3 shrinks only two ways: fewer long syncs (W4's tail,
which shortens W3 with it), or a record not waiting for the sync in flight
at all (a second sync, or no separate sync).** GE's three candidates are
those two ways.

## 1. The tree as read `[source-read]`, at `f08882569`

- **One writer, one sync at a time, a snapshot target.** A writer pass
  waits for work, reads `requested_` as its target
  (`src/wal/writer.cpp:119`), syncs through `sync_(target)` with no lock
  held (`:146`), moves `durable_` forward only, by compare-exchange
  (`:151-157`), then notifies and kicks (`:172`). The snapshot rule
  (`:134-145`): the watermark moves to what was asked and no further, even
  though the sync may cover bytes written since.
- **One gate for every sync of the log.** `WalStream::SyncDevice` takes
  `sync_mutex_` (`src/wal/stream.cpp:122`) and holds it across
  `device_->SyncTimed` (`:138`). Its callers: the writer thread
  (`src/wal/manager.cpp:145`), `WalStream::Sync` (`src/wal/stream.cpp:641`,
  the inline sync of a one-core instance, `EnsureDurable`, `SyncAll`), and
  a roll under the stream latch (`:176`). **The header gives the reason as
  fail-stop** (`include/kds/wal/stream.hpp:310-320`): "two overlapping
  fsyncs on one descriptor can hand the error to one caller and OK to the
  other, and a sync that started after a failure can report OK over pages
  the failure dropped". A sync that fails stops the log before the gate is
  released (`src/wal/stream.cpp:149`). The span log's `NoteSync` is inside
  the gate so "no two syncs note at once" (`:150-152`).
- **What a sync covers** (ET): every segment whose `written` count differs
  from its `synced` count (`src/wal/file_log_device.cpp:781`), each by
  `fdatasync` (`:786`), then `synced` stored as the `written` it loaded
  (`:794`) - a store, not a maximum. Then the names of adopted segments
  (DY, P0.3). Segments are created at full size and prewritten, so the
  commit-path sync is data only (`:772-776`;
  `include/kds/wal/file_log_device.hpp:33`).
- **The log's writes are plain `pwrite`** (`src/wal/file_log_device.cpp`,
  `WriteAt`), no `O_DIRECT` (`include/kds/wal/file_log_device.hpp:38-40`:
  "bound up with the open I/O backend decision (wal.md section 2)"), no
  `O_DSYNC`, no `RWF_DSYNC`. A flush's write runs with no latch held on the
  thread that flushed (GC §1).
- **The log's directory is a setting**: `wal_dir`
  (`kds.conf.sample:24`), so the log can sit on another device with no
  code change. GC-S2's cells put both under one fresh directory a cell on
  `/dev/mapper/fedora-root`, xfs (its "Stamp").
- **The data file syncs on its own threads**: `DataSyncer` runs a sync
  thread and a writer thread (`src/storage/data_syncer.cpp:6-13`) and
  syncs by `fsync` (`src/storage/file_page_device.cpp:283-290`), counted
  as `Tally::kDataSyncs` (`src/storage/data_syncer.cpp:81`). The
  checkpoint's cadence defaults to 5,000 ms
  (`kds.conf.sample:248`). **No counter puts a data-file sync and a log
  sync on one timeline today**; GC's span log notes log syncs only.
- **The one-core policy** (FA-S4, `docs/spec/wal.md` §3): the drain syncs
  inline while an inline sync takes 5 ms or less, and hands the writer the
  next 64 syncs, doubling to 16,384, once one is slower. KG-499's cell
  confines the writer to the reactor's CPU, so the writer's own sync reads
  slow and the policy keeps giving it the syncs.
- **The simulator** steps the writer as one actor (`sim/README.md`, "The
  multi-core harness"); GC built no two-step flush (GC-S2's mark). **No
  schedule today has two syncs in flight** `[assumed]`, read from the
  README; GE-S0 verifies it.

## 2. The candidates `[design]`

Named in the order GE tries them, least change first (GE-R2).

**D - the log on a device of its own.** `wal_dir` on a second device, so
the log's `fdatasync` waits for nothing the data file or another process
put in the device's queue or the filesystem's journal. No code. What it
takes off: the long syncs that sharing makes, if H1 and H2 stand - W4's
tail and W3 with it. What it costs: a second device, which is an operator's
deployment choice, and a manual page; what GE builds, if anything, is
documentation and a startup line naming both devices. **D also fixes the
baseline**: every other candidate is measured with and without it, since a
change to the log's own sync cannot be read while another process sets the
sync's length.

**E - a second sync in flight.** The writer does not wait for the sync in
flight to end before it starts the one that covers the next asks: at most
two `fdatasync` calls in flight for the log, the second begun as soon as
an ask arrives above the first's target. What it takes off: W3, if the
device serves the second call while the first is in it (H4). What it must
keep, each `[quiet-wrong]`:
(a) **the fail-stop the gate exists for** (`stream.hpp:310-320`): an error
that reaches one call and not the other must stop the log before either
publishes, and no watermark is published above a range one failed call
covered - so a call's success is published only after every call begun
before it has returned OK;
(b) **`synced` only moves forward** (`file_log_device.cpp:794` stores, two
calls can store out of order);
(c) **a roll and a detach** wait out every sync in flight, not one, and the
names of adopted segments are made by one pass at a time (DY's lemmas);
(d) **the span log's notes** stay one writer's, or become safe for two.
What it costs: a second writer thread or an asynchronous sync, a table of
calls in flight, and the gate's rule rewritten. **It is not GC's A**
(several writes in flight): the writes stay one at a time.

**F - a write that is durable when it returns.** The flush writes with
`RWF_DSYNC` (`pwritev2`) or into a descriptor opened `O_DSYNC`, so a
record is durable when its write returns and no separate `fdatasync` is
waited for; the durable point is published by the writer of the bytes,
for what it wrote. What it takes off: W3 entirely, and W4 becomes the
write's own device time. What it costs: the flush's write now waits for
the device, on whichever thread flushes - a reactor today (GC §1) - so it
needs the write handed to the writer thread (GC's B', not built) or an
asynchronous submission (`io_uring`), and the group a sync covered becomes
the bytes one write carried. What it must keep, `[quiet-wrong]`: a write
that fails stops the log before any write above it publishes; the durable
point is contiguous (no write above an unfinished one publishes - GC's A's
watermark rule, in a smaller form since writes stay one at a time); a
roll's seal and the new segment's names still ordered (DY). **On xfs with a
device that honours FUA, a `RWF_DSYNC` write into blocks already written
needs no journal commit** `[assumed]`; GE-S0 states what the device in use
offers and H5 measures it.

**Outside the three, measured all the same: the one-core writer's CPU**
(KG-499). Giving the writer a CPU of its own at `cores = 1` is a placement
arm of GE-S2's grid, not a candidate; FA-S4's policy is not re-opened
(GE-Q5).

## 3. The hypotheses `[design]`, and what would refute each

None is measured. A share is of `commit.wal_flush`'s summed time in the
cell, as GC's.

- **H1 - sharing the device makes the long syncs.** **Refuted if**, with
  `wal_dir` on a second device and nothing else on it, the device syncs of
  8.2 ms and over carry more than half the share of the syncs' time they
  carry on the shared device.
- **H2 - the long syncs follow the data file's syncs.** **Refuted if** the
  log syncs of 8.2 ms and over begin inside a data-file sync, or within one
  long-sync length after one ends, no more often than syncs of under
  512 µs do.
- **H3 - W3 is the length-weighted rest of the sync in flight.** **Refuted
  if** `E[S²] / (2 E[S])`, computed from the device syncs of the cell,
  differs from the measured mean `w3_sync_wait` by more than a third.
  If H3 stands, a change that leaves the sync-length distribution alone
  leaves W3 alone, whatever it does elsewhere.
- **H4 - a second `fdatasync` on the same file is served while the first is
  in flight.** **Refuted if**, in a microbenchmark of two threads on the
  log's device (one appending, two syncing, preallocated segments), a sync
  begun during another ends no earlier, in the median, than the first's end
  plus a lone sync's length.
- **H5 - a `RWF_DSYNC` write of a flush's size is faster than an
  `fdatasync` after a plain write of the same bytes.** **Refuted if** its
  median is not below the plain write plus `fdatasync` median, on the same
  device, at the flush sizes GC-S2's cells wrote.
- **H6 - at one core the writer's CPU is most of W3.** **Refuted if**, with
  the writer on a second CPU at `cores = 1`, `w3_sync_wait` in `c1-t32`
  falls by less than half.

## 4. Rules

- **GE-R1. The cause first.** No spike is read before GE-S2 says, on a
  device of the log's own and on the shared one, how much of W3 and W4 the
  long syncs carry and whether H1 to H3 stand. A candidate whose take
  GE-S2 bounds under GE-Q2's bar is not spiked; the report says so.
- **GE-R2. Least change first, counted.** Each spike reports lines changed
  under `src/` and `include/` outside tests, threads, locks and shared
  words added, waiting paths added or removed, and entries added to
  `stream.hpp`'s protocol header. The trials run D, then E, then F; F only
  if D and E leave W3 + W4 above the bar. Of two within the run's floor of
  each other, the one that adds less is proposed.
- **GE-R3. Deterministic**, as GC-R3 (a) to (d): no clock, threshold,
  adaptive state, spin or yield decides when a record is written, synced or
  published; a candidate states its bound in events (how many syncs or
  writes may begin after a record is written before one covers it, E's
  being two in flight), and the bound is a debug assertion and a simulator
  verdict; no commit delay and no sibling count (`wal.md` §6-3).
- **GE-R4. The figure judged** is `w3_sync_wait` and `w4_sync` a commit,
  by core, with the commit's latency (p50, p99, max), the cell's rate, the
  device's sync-length histogram, the run queue's wait and the lock wait
  beside them. **Every cell runs twice with the same binary first (A/A)**,
  since GC's close read 96 % between cells of one binary at 4 cores; a
  difference inside the A/A spread is not reported as a result. The last
  run of a repeated cell collects its waits through ASH and the results
  file keeps them (`bench/README.md`).
- **GE-R5. A spike reaches no `dev` tree.** Each lives on a branch of its
  own cut from GE-S1's commit, is built `Release`, runs the suite and the
  simulator, is measured interleaved against GE-S1's binary on a scratch
  device, and is not merged. Nothing a spike wrote is mounted by another
  binary.
- **GE-R6. Nothing quiet-wrong lands on a measurement.** E's four items
  and F's three (§2) are proved on paper (GE-S4) and held by simulator and
  fault-injection cells written before the change, failing without it where
  they are meant to (DY-R5's order); each is the operator's own mark. In
  particular the sync gate's reason (`stream.hpp:310-320`) is answered in
  the proof, not by a measurement that saw no error.
- **GE-R7. The durability classes do not change meaning.** `strict`,
  `group` and `relaxed` promise what `wal.md` §1 says; `relaxed`'s window
  stays DY-Q6 (a)'s (`raft-marks-2026-12-02.md` §3). A candidate that would
  move what a commit is told is out of GE.
- **GE-R8. One core pays nothing.** Every grid has a one-core row; a
  candidate that moves it beyond the A/A floor is a regression. FA-S4's
  policy stands (GE-Q5).
- **GE-R9. The log's format does not move.** No record, segment header or
  superblock field changes.
- **GE-R10. Statistics cost the statement nothing it can wait on**
  (`docs/rules/rules.md` §3a): a data-file sync noted on the log sync's
  timeline is a stamp in memory, with no latch, fetch or wait, and its cost
  is measured at the close.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `docs/rules/rule-dev-branch.md`, `bench/README.md`,
  FN-R7's placement of the harness, the measurement budget.

## 5. Items for the operator (GE-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| GE-Q0 | Is GE opened, how far, and where against FZ, GB, GD and DY? | S0 to S2 at once - the census, one counter and the baseline change no behaviour - then a stop with S2's reading before any spike. Before DY-S2, since E and DY both rewrite who may hold the sync gate | (b) whole; (c) after FZ's close | - |
| GE-Q1 | The second device. | a second physical device on the measuring host for `wal_dir`, named with its model and filesystem in every results file; if the host has none, a tmpfs log as a floor only (no durability, labelled), and D left not determined | (b) the operator names the device; (c) tmpfs only | - |
| GE-Q2 | The bar a candidate must clear to be proposed for building. | `[provisional]`: `w3_sync_wait` + `w4_sync` a commit falls by a third at 4 and 8 cores, 32 terminals, `group`, beyond the A/A floor, with no one-core, `strict` or `relaxed` cell moved beyond it. The third is CLA's placeholder, not a measured value | (b) the operator's figure; (c) W3 alone by half | - |
| GE-Q3 | The grid. | scenario 5 at `cores` 1, 4 and 8, terminals 8 and 32, `group`, on the shared device and on the log's own; a cell with nothing but the commit in it (one-row autocommit inserts, 8, 32 and 64 clients, `cores` 1, 4 and 8); `strict` and `relaxed` at 32 for what must not move; A/A then A/B, two rounds; cut to the run's budget with each cut named (GC-Q3a's rule) | (b) scenario 5 only; (c) PostgreSQL beside the commit-only cell | - |
| GE-Q4 | E's form. | a second writer thread, both under one table of calls in flight, publishing in begin order | (b) the one writer submitting `fsync` through `io_uring` with two in flight; (c) E not tried | - |
| GE-Q5 | The one-core writer (KG-499). | measured as a placement arm (H6); FA-S4's policy not re-opened in GE | (b) re-opened in GE | - |
| GE-Q6 | Is the candidate that clears the bar built in GE? | yes, as GE-S5, after GE-S4's proof and its cells, on the operator's word given at S3's report; nothing `[quiet-wrong]` in it without the operator's own mark | (b) GE ends at S4 and the build is an order of its own | - |
| GE-Q7 | F's thread. | the writer thread takes the handed-over bytes, writes them `RWF_DSYNC` and publishes (GC's B' with the sync folded in) | (b) `io_uring` submission from the flusher; (c) the flusher writes `RWF_DSYNC` on its own thread, the reactor waiting the device | - |

## 6. Stages

| stage | what | ends in |
|---|---|---|
| **GE-S0** | the census. §1 re-read at the opening commit; every caller of `SyncDevice` with its thread and what it holds; what GC-S2's archive already says of H2 and H3 (H3's arithmetic over its `device_sync` histograms, stated as an estimate from buckets); the device in use - model, filesystem, whether it honours FUA, its queue settings; what Linux returns to two overlapping `fdatasync` calls on one file after a write error, read from the kernel's documentation and source and cited, for E's (a); whether `ckdbs-sim-mc` can hold two syncs in flight | a table a hypothesis: what bears on it today, and the cell that would refute it; E's (a) stated with its citation |
| **GE-S1** | one counter: each data-file sync noted, begin and end, on the span log's timeline (GE-R10), and the log sync's bytes covered; a cell for it | `sys` views carry both kinds of sync on one clock; `wait-events.md` says so |
| **GE-S2** | the baseline over GE-Q3's grid, A/A first, on the shared device and on the log's own (D), with the one-core placement arm (H6); H4's and H5's microbenchmarks on both devices | a results file; H1 to H6 each refuted, standing or not determined; which candidates GE-R1 leaves; **a stop for the operator** |
| **GE-S3** | the spikes in GE-R2's order, each on its branch (GE-R5): first the simulator given two syncs in flight and a failing sync after another's success, on GE's own branch; then E; then F if E leaves W3 + W4 above the bar. Each: the suite, the simulator over a stated number of seeds, fault injection of a failed `fdatasync` and a failed `RWF_DSYNC` write, the grid interleaved against S1's binary, GE-R2's count, GE-R3's bound | one results file with a row a candidate a cell; CLA's proposal; **a stop for the operator** |
| **GE-S4** | the proof, for the candidate proposed: the sync gate's rule restated as `stream.hpp`'s header would carry it; lemmas for E's (a) to (d) or F's three; the crash, schedule and fault cells, listed; each `[quiet-wrong]` item set out for the operator's own mark | documents only; the operator's marks |
| **GE-S5** | the build (GE-Q6), on the word: the cells first; then the change; `wal.md` §3 and §6 and `stream.hpp`'s header rewritten to what is built; D, if chosen, as the manual's deployment page | the suite and the simulator green at the stage's commit |
| **GE-S6** | the close: the interleaved A/A/B/B over GE's whole change with the last run's waits; the counter's overhead; `known-gaps.md` - KG-498 and KG-499 restated or retired, an entry for each cause that stands with no owner | the operator's word on landing |

Each stage that changes a build input lands carrying "overhead not
measured; measured at the milestone's close".

## 7. What GE does not do

- It does not touch W1, W2 or W5: GC measured them at 0.7 to 1.1 % of the
  wait together, and GC's A, B and C stay unspiked.
- It does not take the roll off the latch or change the segment header
  (KG-040, DY); E's (c) only keeps a roll correct beside two syncs.
- It does not shrink the log (FY, GA) or change which segments a sync
  covers (ET).
- It does not change the log's topology: one stream, one latch; no per-core
  log.
- It adds no commit delay, sibling count or adaptive batching (GE-R3).
- It does not change the durability classes' meaning (GE-R7) or FA-S4's
  one-core policy (GE-Q5).
- It does not move the data file's syncs or the checkpoint's cadence; H2
  only measures whether they lengthen the log's.
- It does not use `O_DIRECT` on the log (`file_log_device.hpp:38-40`'s
  backend decision stays open).

## 8. What must be met first, and what waits for it

**Before GE**: nothing for S0 and S1. For S2, a second device on the
measuring host (GE-Q1) and scenario 5's harness as FN and GC left it.

**GE before**: DY-S2, if E is spiked, since both rewrite what holds the
sync gate (GE-Q0). FZ's close reads the run queue beside a commit wait GE
may move.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-02

By CLA in a claude.ai session on `ge-commit-wait-two-syncs` from
`f08882569`, documents only: this file, `raft-marks-2026-12-02.md` §7,
`index.md`'s row, and `instructions/milestones.md`'s row. Nothing built,
run or measured.
