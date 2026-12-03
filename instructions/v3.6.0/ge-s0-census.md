# GE-S0 - the census: who syncs the log and under what, what a sync is on this device, what the kernel answers two syncs with, and what bears on H1 to H6 today

Written by CLA on worktree `wf-ge` from `5168f2ee3`
(`v3.6.2-16-g5168f2ee3`, `origin/dev` plus GA's close), in workflow mode
under auto gate. Documents
and two arithmetic scripts (`bench/v3.6.2/archive/ge/s0/`); no build input
changed, nothing built, no cell run. The order is
`workorder-ge-commit-wait-two-syncs.md`; GC's census
(`gc-s0-census.md`) is cited where it already holds a table and not
repeated.

Tags as the order's. A kernel citation is `[source-read]` of Linux
**v6.12** as fetched from `raw.githubusercontent.com/torvalds/linux/v6.12/`,
by a research agent of this session; **the host runs 7.3.6-300.fc45 and its
own source was not read** - every kernel statement below is v6.12's and
`[assumed]` to hold on the host until GE-S2's microbenchmarks measure the
behaviour (H4, H5).

## 1. The tree at the opening commit

### 1.1 The order's §1, re-read at `5168f2ee3`

The order cites `f08882569`. Between the two commits only
`src/wal/manager.cpp` changed among the files §1 cites (+17 lines, below
every cited line), so no citation moved, and every claim of §1 stands.
Four of its line numbers are corrected here:

- the writer's compare-exchange is `src/wal/writer.cpp:154-159`, under the
  lock taken at `:149` (§1: `:151-157`); the notify and the kick are
  `:171-172`;
- the header's reason is `include/kds/wal/stream.hpp:311-320` (§1:
  `:310-320`);
- the gate is `WalStream::SyncDevice`, `src/wal/stream.cpp:117-154`: taken
  at `:122`, the device sync at `:138`, the fail-stop at `:149`, the span
  note at `:152`;
- `DataSyncer::SyncOnce` is `src/storage/data_syncer.cpp:74-97`, one at a
  time under `sync_mu_`, `Tally::kDataSyncs` at `:81`.

### 1.2 Every caller of `SyncDevice`

Three call sites; the callers behind each are `gc-s0-census.md` §1.2's
rows, re-read.

| call site | who reaches it | thread | what it holds at the gate | what it does with OK |
|---|---|---|---|---|
| `src/wal/manager.cpp:145` (the function handed to `WalWriter`) | the writer's pass, `src/wal/writer.cpp:146` | `kds-wal-writer`; in the simulator the actor that calls `StepManual` | nothing: the writer's `mutex_` is released before the sync | moves `durable_` to its snapshot target (`:151-157`), notifies, kicks |
| `src/wal/stream.cpp:641` (`WalStream::Sync`) | `WalManager::Sync`'s owner arm (`src/wal/manager.cpp:236`): **at any core count** core 0's `strict` commit (`manager.cpp:646`), core 0's `EnsureDurable` (the writeback gate, a synchronous checkpoint's end) and `SyncAll` (a DDL, a backup); at one core the inline `group` sync as well | core 0's reactor; the startup and shutdown threads acting as core 0 (mount, recovery, the shutdown tail, `manager.cpp:217-223`); a test's thread | no stream latch (`Flush` took and released it); whatever its caller holds above the log | `PublishDurable(flushed)` (`stream.cpp:647`) |
| `src/wal/stream.cpp:176` (`StartSegment`, a roll) | `Roll`, called from the append path alone (`stream.cpp:481`); a flush does not roll | an appender: a reactor, or the startup thread at mount. **The writer thread cannot reach it**: its pass calls only its sync and `Reclaim` (`writer.cpp:146`, `:173`) | **the stream latch**, so every appender waits behind the gate with it (KG-040, DY) | `PublishDurable(flushed)` (`:177`), then the next segment |

Not through the gate, and correctly so: `WalStream::Open`'s sync of the
scanned tail (`stream.cpp:94`), single-threaded before any other holder.

**What follows for E**: three kinds of thread sync today, not one. A
second sync in flight is therefore not "a second writer thread" alone: core
0's reactor (its `strict` commits among them) and a roll already contend
for the gate with the writer above one core, and E's rule must say which
of them may overlap. The order's §1 lists the owner arm; **none of E's (a)
to (d) names it, and E's rule must cover it** - (c) names the roll only.

### 1.3 Whether `ckdbs-sim-mc` can hold two syncs in flight

**It cannot, and it cannot hold one in flight beside another actor.**
`[source-read]` The harness is one thread (`sim/README.md`, "The multi-core
harness"); the writer has no thread (`WalWriter::Threading::kManual`,
`include/kds/wal/writer.hpp:85-98`), and its pass - wait, sync, publish,
kick - is one call of `StepManual` inside one scheduled step
(`sim/mc_loop.cpp:338-339`). `MemoryLogDevice::Sync` merges its overlay
into its base in one call under its mutex
(`src/wal/memory_log_device.cpp:168-198`), and a `kManual` writer's
`EnsureDurable` pass and core 0's owner-arm sync each run inside one
`TurnCore`. So a sync begins and ends inside one actor's step: no schedule has a record appended, a core turned or a second sync
begun while a sync is in flight. The order's §1 `[assumed]` holds.

What a schedule with two in flight needs `[design]`: the device's sync made
two steps (begin: what it will cover is fixed; end: it becomes durable, or
fails), the writer's pass split at the same seam, and the scheduler given
"a sync ends" as an actor of its own. That is GE-S3's first item and is
not built for no spike (GE-R1).

## 2. The device in use

`[measured]`, read on the host on 2026-12-02 without privilege:

| | |
|---|---|
| device | `nvme0n1`, "Sandisk Optimus 5100 500GB", firmware `3530M0WD`, one namespace |
| layout | `nvme0n1p3` -> LVM `fedora-root` (`dm-0`, linear) -> xfs `/`; `/boot` (xfs) and the EFI partition are the same device; swap is `zram0` |
| filesystem | xfs, `crc=1`, `reflink=1`, 4 KiB blocks, internal log of 18,815 blocks (73.5 MiB), mounted `rw,relatime,inode64,logbufs=8,logbsize=32k` |
| volatile cache | `/sys/block/nvme0n1/queue/write_cache` = `write back`: a sync must flush the device's cache |
| FUA | `/sys/block/nvme0n1/queue/fua` = `1`: the driver accepts FUA writes |
| queue | scheduler `none`, `nr_requests` 1023, `max_sectors_kb` 512, `nomerges` 0, `wbt_lat_usec` 2000 |
| a second device | **none**: the host has one physical device. `/dev/shm` and `/tmp` are tmpfs. A loop device or a second filesystem needs privilege, which the session is refused |

**GE-Q1 (a)'s fallback is the one left** (CLA's proposal; its mark is the
order's §5a, written at this stage): the log on tmpfs as a floor only,
labelled, with no durability; **D is not determined on
this host**, and H1 cannot be refuted or held here - only bounded from
below by the floor.

## 3. What Linux answers two overlapping `fdatasync` calls with (E's (a), F)

Linux v6.12, `[source-read]` by the research agent; lines are that tag's.

**3.1 One open file description, two calls: one caller gets the error.**
A writeback error is recorded on the mapping (`mapping_set_error`,
`fs/iomap/buffered-io.c:1545-1546`, in `iomap_finish_ioend`), and reported
through a cursor each open file description owns: `file->f_wb_err`,
advanced under `file->f_lock` by `errseq_check_and_advance`
(`mm/filemap.c:735-761`, `file_check_and_advance_wb_err`; `lib/errseq.c:175-206`).
The second caller finds its cursor already equal to the mapping's value
and returns 0. `Documentation/filesystems/vfs.rst:767-770`: "After an error
has been reported on one request, subsequent requests on the same file
descriptor should return 0, unless further writeback errors have occurred".
**This is the first half of `stream.hpp:311-320`'s reason, confirmed in
the source**: on the segment's one descriptor, an error reaches one of two
overlapping calls, and a call begun after the report returns 0. The
header's second half - that the later OK is "over pages the failure
dropped" - is not confirmed here (below). One exception read: an error
returned directly by `__filemap_fdatawrite_range` is not cursor-gated
(`mm/filemap.c:779-798`). **Not read**: what becomes of the failed pages
(clean or dropped) and the fsync(2) manual page's wording.

**3.2 Two open file descriptions: each gets it once.** Each description's
cursor is sampled at its open (`fs/open.c:917`, `filemap_sample_wb_err`);
`vfs.rst:778-784`: "reporting errors to fsync on all file descriptions that
were open at the time that the error occurred". A description opened after
an error nobody has seen still gets it (`errseq_sample`,
`lib/errseq.c:123-131`); one opened after it was seen does not.

**What this gives E `[design]`**: (i) with one descriptor a segment, E's
(a) can rest on nothing the kernel returns to the second call - the rule
"a call's success is published only after every call begun before it has
returned OK" is necessary as the order writes it, and **not sufficient for
a call begun after the failed one returned**: that one returns 0 over the
pages the failure covered, so the stop must be visible to it before it
publishes (today the gate gives this: the stop is set before the gate is
released). (ii) A descriptor a syncing thread (two opens of a segment)
would hand each call its own report, which narrows (a) to a kernel
guarantee for descriptors opened before the error alone (§3.2: one opened
after an error was seen gets nothing), so (i)'s stop-before-publish is
still owed; it adds descriptors, and a segment's `written`/`synced` pair
then needs a rule for two. Neither is chosen here; GE-S4 owns the choice.

**3.3 xfs's `fdatasync` on an overwrite: no journal, one cache flush, no
exclusion between two calls.** `xfs_file_fsync` (`fs/xfs/xfs_file.c:124-185`)
runs `file_write_and_wait_range` (which waits on every folio under
writeback in the range, `mm/filemap.c:511-538`), forces the log only if the
inode is pinned and, for a data sync, has fields dirty beyond the
timestamps (`xfs_fsync_seq`, `:76-86`), and otherwise issues one
`blkdev_issue_flush` to the data device (`:177-182`; its comment at
`:170-176`: "This can only happen for fdatasync/O_DSYNC if we were
overwriting an already allocated file"). It takes only `XFS_ILOCK_SHARED`,
inside the log force: **two calls on one inode do not exclude each other in
the filesystem.** KDS's segments are created at full size and prewritten,
so a commit-path sync is this overwrite case: **the no-journal half of the
order's §2 `[assumed]` holds for `fdatasync` in v6.12's source**; its FUA
half is §3.5's, and does not.

**3.4 The block layer runs one cache flush at a time.**
`blkdev_issue_flush` submits an empty `REQ_PREFLUSH` bio a caller
(`block/blk-flush.c:468-474`); the flush machinery queues them and issues
one device flush for all that are pending - its header: "C1. At any given
time, only one flush shall be in progress" (`:39`) and "all the requests
which were pending are proceeded to the next step. This allows arbitrary
merging" (`:28-34`). Inferred from that, not read as a sentence: a caller
that arrives while a flush runs is served by the next one. **This bears on
H4 before any measurement**: on a write-back-cache device a second
`fdatasync` begun inside the first's cache flush ends no earlier than the
flush after it. E gains only what part of a sync is the data's writeback
and not the cache flush - which no counter separates today; GE-S2's
microbenchmark measures the sum.

**3.5 A buffered `RWF_DSYNC` write is a write and an `fdatasync` of its
range.** `xfs_file_buffered_write` ends in `generic_write_sync`
(`fs/xfs/xfs_file.c:826-830`; `include/linux/fs.h:2868-2879`), which calls
`vfs_fsync_range` on the bytes written with the data-sync flag - §3.3's
path, cache flush included. **The FUA write that needs no flush exists for
`O_DIRECT` only** (`IOMAP_DIO_WRITE_THROUGH`, `fs/iomap/direct-io.c:332-335`,
`:636-649`); no `REQ_FUA` is set in `fs/iomap/buffered-io.c`. The order's
§7 keeps `O_DIRECT` out of GE. **So F, as GE can try it, buys no device
time**: its write costs a write plus the sync GE already pays. What it
changes is structure - the thread that wrote the bytes syncs them, and no
record waits for a sync that began before its write - which is W3, and
which, inferred from §3.4, the device takes back whenever two such writes
overlap.
H5's microbenchmark stands as the measurement.

## 4. What GC-S2's archive already says

`bench/v3.5.3/archive/gc/s2b/` (four cells, `2ea8e01b1`), read by
`bench/v3.6.2/archive/ge/s0/ge-s0-h3.py` and `ge-s0-h2.py`.

### 4.1 H3's arithmetic - an estimate from buckets

`E[S]` is exact (the view's total over its count). `E[S²]` is estimated
from log2-microsecond buckets three ways: every sync at its bucket's lower
edge, spread evenly inside it, and at its upper edge. The rest is
`E[S²] / (2 E[S])`.

| cell | device syncs | `E[S]` µs | rest, lower edge µs | rest, even µs | rest, upper edge µs | `w3_sync_wait` measured µs | measured / even |
|---|---|---|---|---|---|---|---|
| c4-t32 | 20,300 | 1,324 | 59,803 | 139,541 | 239,214 | 5,917 | 0.04 |
| c8-t32 | 28,526 | 905 | 43,655 | 101,861 | 174,618 | 5,131 | 0.05 |
| c1-t32 | 4,698 | 5,739 | 41,344 | 96,470 | 165,377 | 4,369 | 0.05 |
| c4-t8 | 41,567 | 626 | 30,658 | 71,536 | 122,633 | 1,608 | 0.02 |

**H3 as the order writes it is refuted on this estimate, in every cell and
at the lower edge, which is a true bound**: the formula gives 31 to 239 ms
and the commits waited 1.6 to 5.9 ms - the formula over the measurement is
8.5 to 19 at the lower edge, 20 to 44 spread evenly and 40 to 76 at the
upper - against a refuter of a third. The lower edge bounds `E[S²]` from
below and `E[S]` is exact, so no placement of a sync inside its bucket
closes a factor of eight; the upper edge is no bound (the last bucket is
open-ended). **The verdict does not rest on the few longest syncs**: 8 to
12 syncs a cell (0.02 to 0.19 % of them) carry 86 to 92 % of the evenly
spread `E[S²]`, and without them the formula still gives 9.4 to 14.3 ms, 2
to 7 times the measured `w3_sync_wait` (the review's re-computation from
the same archive; no script of the stage prints it).

**Why, CLA's reading `[design]`, to be checked at GE-S2**: the formula
assumes records arrive at random through time. They do not: the cells are
closed - 8 or 32 terminals, each of which sends its next transaction only
when its commit is answered. A sync of 300 ms is not met by 300 ms' worth
of arrivals; it is met by at most the terminals there are, once each, and
then nothing arrives. The long syncs therefore weigh on the commits in
proportion to the terminals they park, not to their length squared. Two
readings follow, and they change what GE's candidates can take:

- **W3 is bounded by the population, and a second sync in flight does not
  shorten a long sync for those already inside it.** Of a long sync's
  waiters, those whose records were written before it began wait its whole
  length as W4; only those written during it wait its rest as W3 and then
  another sync.
- **The device is in a sync 96 to 100 % of the window** (the script's last
  column: the syncs' summed time over the window). A record is therefore
  almost never written with no sync in flight, which is consistent with
  the 88 to 94 % of commits through two syncs - H3's weaker half (GC's: W3 is 0.76 to 1.53
  of W4) stands as measured, the formula does not.

### 4.2 H2 - nothing on one timeline

The archive carries no data-file sync and no checkpoint counter a second
(`ge-s0-h2.py` finds no such `sys.meta` key in the samples). One fact it
does hold, c4-t32: syncs of 8.2 ms and over occur in 26 of the window's 27
one-second intervals, 2 to 68 a second, while the checkpoint's cadence is
5,000 ms; and the seconds with few syncs come in runs (six consecutive
seconds with 0 to 109 syncs). That reads against the cadence alone and
decides nothing: the data file is also synced off the cadence
(`DevicePageStore`'s `PersistPage`, `PersistMaps` and the headerless
staging each ask for one, `src/storage/device_page_store.cpp:2796`, `:774`,
`:726`). **Not determined; GE-S1's counter is what decides it.**

## 5. A table a hypothesis

| | what bears on it today | verdict today | the cell that would refute it |
|---|---|---|---|
| H1 - sharing the device makes the long syncs | nothing: every GC cell shared the device and recorded nothing else on it | not determined | the grid with `wal_dir` on a device of the log's own. **This host has none** (§2): the tmpfs floor bounds what any device could give and refutes nothing |
| H2 - the long syncs follow the data file's syncs | §4.2: long syncs in 26 of 27 seconds against a 5 s checkpoint cadence | not determined | GE-S1's counter over any shared-device cell: the share of log syncs of 8.2 ms and over that run beside a data-file sync against the share of those under 512 µs |
| H3 - W3 is the length-weighted rest of the sync in flight | §4.1 | **refuted as written, on an estimate from buckets** (measured / formula 0.02 to 0.05); the weaker reading - W3 is one sync in flight waited out - stands | already run; GE-S2 repeats the arithmetic on its own cells |
| H4 - a second `fdatasync` on one file is served while the first is in flight | §3.3 (no exclusion in xfs) and §3.4 (one cache flush at a time in the block layer) | not determined; the source predicts it is refuted for the cache-flush part of a sync | the two-thread microbenchmark on the log's device |
| H5 - an `RWF_DSYNC` write is faster than a write and an `fdatasync` | §3.5: for a buffered write they are the same path | not determined; the source predicts no difference beyond one system call | the microbenchmark at the flush sizes GC-S2 wrote |
| H6 - at one core the writer's CPU is most of W3 | GC-S2: the writer waited 2,877 µs a sync for the reactor's CPU, 66 % of `w3_sync_wait` in `c1-t32` | consistent, not tested | `c1-t32` with the writer on a second CPU |

## 6. What the census changes in the plan

Stated here and recorded in the order's §5a; no stage is dropped by it.

1. **D cannot be determined on this host** (§2).
2. **E's expected take is smaller than §0's reading suggested**, on two
   grounds found here: the block layer's one flush at a time (§3.4) and the
   closed population (§4.1). H4's microbenchmark is therefore run before
   any cell of the grid that exists for E, and decides whether E is spiked
   (GE-R1).
3. **F, without `O_DIRECT`, is a restructuring and not a faster sync**
   (§3.5). It stays last in GE-R2's order.
4. **E's rule must cover core 0's owner-arm sync** (§1.2), which (a) to
   (d) do not name.
5. **GE-S1's counter answers H2 in the server, not through a reader of
   events**: the sync ring holds 16,384 events
   (`include/kds/wal/commit_span_log.hpp`, `kEntries`) and turns over in 11
   to 22 s at the 752 to 1,539 syncs a second the multi-core cells measured
   (94 s in c1-t32), so a sampler would have to read it whole every few
   seconds on a reactor.
