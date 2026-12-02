# GE-S2: the commit's two syncs - what makes a log sync long, the floor with no device under the log, and which candidates are left

Measured 2026-12-02, 19:31 to 19:58 (KST), on `wf-ge` at `3ddad5856`
(`v3.6.2-18-g3ddad5856`, GE-S1's commit) for
`instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md` GE-S2. The
server is GE-S1's binary throughout; no engine source changed in this
stage.

## Stamp

- **Binaries**: `kds_server` built `Release` with frame pointers by GC's
  recipe (`bench/v3.5.3/archive/gc/build.sh`) at `3ddad5856`, sha256
  `1ad3a74a...`; eqbench `release`, `cda601dd...`, GC's copy (its source is
  unchanged since `2ea8e01b1`) (`archive/ge/s2/binaries-sha256.txt`; each
  cell's own in its `binaries.txt`). `syncbench`
  (`archive/ge/s2/syncbench.cpp`) built `g++ -O2 -std=c++20`.
- **Host**: Intel Core Ultra 7 270K Plus (24 CPUs, P and E cores), Linux
  7.3.6. The server is confined to CPUs `0..cores-1`, every thread of it;
  the harness and every reader to CPUs 16-23 (`archive/ge/cell.sh`, GC's
  cell). In `c1-t32-wcpu` the writer's thread alone is moved to CPU 1.
- **Device**: one physical device, `nvme0n1` (Sandisk Optimus 5100 500GB,
  write-back cache, FUA accepted) under LVM `fedora-root`, xfs
  (`ge-s0-census.md` §2). **There is no second device, so "the log on a
  device of its own" (D) is measured two ways that are not D**:
  - **floor**: the log under `/dev/shm` (tmpfs) and the data file on the
    disk - no device under the log at all, **no durability**, the ceiling
    of any change to the log's syncs (GE-Q1 (a)'s fallback). The log held
    128 to 384 MiB there and was removed at each cell's end (`waldir.txt`).
  - **log alone**: the data file under `/dev/shm` and the log on the disk -
    the device carries the log and nothing of the data file. **The data
    file has no durability in this arm and its rate is not a rate of the
    engine**; it exists to read the log's syncs with the data file away
    (`datadir.txt`: 303 to 483 MiB). Both placements are rule exceptions
    for these arms only - `bench/README.md` rule 2 puts a run's data file
    and log on a block device - each recorded in the order's §5a, the
    floor's at GE-S0 and this arm's at GE-S2.
  Every other cell keeps the data file and the log in one fresh directory
  on the disk (`device.txt`).
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), `group`,
  `buffer_pool_frames = 262144`, `ash_interval_ms = 100`; a sample a second
  of `sys.commit_wait_spans`, `sys.commit_wait_span_histogram`, `sys.meta`
  and every thread's `schedstat` (`archive/ge/gesample.py`). A table is the
  mix's timed window, deltas between its first and last sample.
- **The device's own counters**: `/proc/diskstats` for `nvme0n1`, a sample
  a second (`archive/ge/devsample.py`), beside the cells and phases that
  say so. A first pass of that sampler read the wrong columns; its files
  are not kept and no figure here is from them (its cell and its syncbench
  lines are kept under `archive/ge/s2/x/`).
- **The locks**: six passes, each under the measure lock, waits 0, 3, 0, 5,
  0 and 0 s (`archive/ge/s2/lock-waits.txt`); `syncbench` was compiled
  under the build lock, three times as it grew (the first pass ran the
  source as `3ddad5856` carries it, the later ones the phases added to
  it since; the file here is the last). No cell's `host.txt` lists a compiler or test
  process (load average 0.3 to 5.2); two passes list this session's own
  shell, whose command line carried the pattern's text. With nothing
  running, the rest of the host wrote 0.06 MiB/s to the device and issued
  4 cache flushes a second (the `idle` row below).
- **Time**: 1,194 s of measurement (the 11 cells and the first
  microbenchmarks 711 s; the passes after them 136, 101, 160, 25 and 61 s)
  and three compiles of `syncbench` of about 1 s: **19.9 minutes of the
  stage's 25**, the milestone at about 36 of its 80.
- **What was cut from GE-Q3's grid** (the order's §5a, the budget): the
  cell with nothing but the commit in it (no driver, as GC-S2), `strict`
  and `relaxed`, the second round, `c1` and `c8` at 8 terminals, and A/A
  for `c4-t8`, the floor, the log-alone and the placement arms (one run
  each). **A figure here is from a cut grid and not the grid's.**
- **Waits**: every cell ran `ash_interval_ms = 100`; `Waits (last run)`
  below. `bench/README.md` has only a repeated cell's last run read under
  the sampler; here every run is, since the two runs of an A/A pair must
  be run alike to be a pair (GE-R4), and the floor's rates are therefore
  rates under the sampler too.
- **Where a table comes from**: every table but the one that quotes GC-S2
  and the two of verdicts is printed from the archive by
  `archive/ge/s2/summ.sh` (into its `summary.md`) and set into this
  file's prose (`results.tmpl.md`) by `results.py`, both beside it. A
  time a span is the server's exact sum; a time by length is an estimate
  from log2 buckets, each event at 1.5 times its bucket's lower edge, and
  is called one where it is used.
- **A cell's `host.txt` is the two stamps and load averages only**: the
  line that should say "no build or test process" when the list is empty
  was never printed (the cell script took the status of the wrong end of
  a pipe; corrected after the runs). An empty list is the reading.

## Result

**With no device under the log the two spans are gone** - 0 to 20 µs a
commit against 4,632 to 9,075 µs - **and the rate is 1.39 to 1.90 times the
best shared run's** (8,776 against 4,608 tps at 4 cores, 6,261 against
3,748 at 8, 3,947 against 2,838 at 1). That is the ceiling.

**On the device, 83 to 90 % of the two spans is spent in events of
8.2 ms and over** (an estimate from buckets; at 4 and 8 cores and 32
terminals, as every range of this section), behind log syncs that are 1.9
to 2.9 % of the syncs, and `commit.wal_flush` is 63 to 78 % of the
sampled session states where it is 3 to 4 % on the floor. **The events
fall in three classes of length, and each class goes mostly with one
cause**; the classes are of the commit's own wait and are not exclusive
(a commit that waits out the end of a long sync is counted in a shorter
class, and the syncs after a stall carry more).

1. **8.2 to 16.4 ms, 38 to 48 % of the two spans: the device's own cache
   flush, in a mode of 10 to 14 ms.** A lone thread doing `fdatasync` on a
   prewritten file, on a host that otherwise wrote 0.06 MiB/s, has the
   same class: 0 to 55 % of its syncs' time over eight phases, the
   device's own flush time at 93 to 94 % of the wall time. In the cells
   the class comes 25 to 33 times a second and 17 to 24 % of its syncs
   began beside a data-file sync. **Taking the data file off the device
   leaves it** (48 and 53 % of the two spans there): H1's refuter met, on
   an arm that is not a second device. What puts the device in that mode
   is not established, and **whether the engine's own writes add to it -
   a segment body's 64 MiB above all - is not determined**.
2. **262 ms and over, 20 to 30 % of the two spans (14 to 38 % by the
   buckets' edges): the next segment's body.** Once a segment (2.3 to
   3.0 s here) the log's preparer thread zeroes 64 MiB through the page
   cache and `fsync`s it on the log's device
   (`src/wal/file_log_device.cpp`, `BuildBody`), and a commit's sync then
   lasts 262 ms or more: 9 or 10 such syncs a cell against 9 to 12 rolls,
   none on the floor, and over every cell on the disk 92 of 106 of them
   at 0.5 to 0.8 of a segment, where the body is asked for. **They are 33
   to 55 % of `w4_sync`** (67 and 70 % with the data file off the
   device), and the longest transaction (eqbench's `max`) is 0.4 to 1.2 s
   on the device against 37 to 53 ms on the floor. A microbenchmark
   reproduces it outside the engine: beside a body built in one piece, 10
   of 10 syncs of 131 ms and over overlap a build. The bodies are as many
   bytes as the log itself (30.8 against 29.7 MiB/s in
   `c4-t32-logalone`).
3. **16.4 to 262 ms, 16 to 21 % of the two spans: the data file's
   syncs.** 67 to 90 % of the log syncs of that class began beside a
   data-file sync (H2 stands), and a log sync begun beside one lasts 4.3
   to 6.5 ms in the mean against 0.43 to 0.63 ms away from one. With the
   data file off the device the class is 6 and 9 % of the two spans, and
   `w3_sync_wait` + `w4_sync` is 35 % under the better shared run at 8
   cores, outside that pair's 18 % spread; 15 % under the best shared run
   at 4 cores and 10 % at 1, **both inside their cells' spreads** (38 %
   over the four runs, 11 %); one run each.

**Neither a second sync in flight (E) nor a durable write (F) is left by
GE-R1**: what either can take is the part of the two spans spent in events
under 8.2 ms, 11 to 17 % of them by the estimate and at most 15 to 25 % by
the buckets' upper edges, under GE-Q2's third in every cell; at the
device two flushes in flight take twice as long each (186 against 90 µs)
and no more complete a second (10,183 against 10,423), and an `RWF_DSYNC`
write takes what a write and an `fdatasync` take (115 against 115 µs).
**What is left is a candidate the order did not name: the body's build**
(cause 2). **Its take is bounded neither way**: its own class is 20 to
30 % of the two spans by the estimate and 28 to 38 % at the buckets'
upper edges, and what it adds to the shorter classes - the commits that
wait out a long sync's end, the larger syncs after a stall, and whatever
part of the 10 ms class its writes bring on - is not measured.

## Latency and rate

`-a` and `-b` are the A/A pair of one binary; `c4-t32-c` and `c4-t32-d` are
two runs more of the same cell, run beside the device sampler's passes;
`-floor`, `-logalone` and `-wcpu` are the arms of the Stamp.

{{LAT}}

**The A/A spread** (GE-R4), the larger over the smaller: at 4 cores the
pair differs by 3.8 % in rate and 1.5 % in `w3_sync_wait` + `w4_sync`, and
the four runs of that cell by 31 % and 38 %; at 8 cores 15 % and 18 %; at 1
core 8 % and 11 %. A difference inside those is not a result.

## The wait by span

µs a parked commit over the window; a share, in brackets, is of the five
spans together. The three events on the right are eqbench's exact
`sys.wait_stats` deltas over the mix.

{{SPAN}}

- **88 to 94 % of the commits wait through two syncs** on the device, as
  GC-S2 found (54 % with the one-core writer on its own CPU); 94 to 100 %
  through one on the floor.
- **On the floor what is left of a commit's wait is the engine's own**:
  53 to 136 µs a commit of `w1_drain`, `w2_flush` and `w5_resume`; the
  operation then waits on the run queue (782 to 3,039 µs) and on locks
  (757 to 1,554 µs) instead.
- **`c1-t32-wcpu`** (H6): the writer's wait for a CPU falls from 2,889 to
  2,947 µs a sync to 1 µs and `w4_sync` from 4,679 to 4,700 µs to
  1,474 µs, but `w3_sync_wait` is 4,147 µs against 3,510 and 4,376 µs,
  and the rate does not rise (2,593 against 2,628 and 2,838 tps): the
  operation waits 2,505 µs on the run queue against 1,106 to 1,127 µs and
  1,352 µs on locks against 335 to 348 µs. A releasing sync then releases 2.4
  commits where it released 14 (GC's table in `summary.md`), and the reactor is woken five times as
  often (1,067 against 187 to 202 log syncs a second).

## The log's device and the data file's syncs

{{DEVICE}}

`a data-file sync` on the floor is 51 to 126 ms against 13 to 27 ms on the
shared device, fewer and longer; it is the data file's own and outside GE
(the order's §7), not explained here. In the log-alone arm the data file
is on tmpfs, its syncs take no time, and the "beside" classification of
the tables below says nothing there.

## Each span's time by how long it was

{{REGIME}}

At 4 and 8 cores on the shared device, six cells: syncs of 8.2 ms and over
are 60.5 to 71.7 % of the log syncs' time, 84 to 91 % of `w3_sync_wait`'s and
81 to 87 % of `w4_sync`'s. `w3_sync_wait` is carried by the 8.2 to
16.4 ms class (55 to 64 %), `w4_sync` by the 262 ms class (33 to 55 %).

The two spans together, by class (`archive/ge/s2/classes.py`): each span's
exact time split in the proportions of its bucket estimate, then the split
bounded by the buckets' edges.

{{CLASSES}}

{{BOUNDS}}

- **Under 8.2 ms**, which is all a second sync in flight or a durable
  write can shorten: 10.5 to 16.7 % of the two spans at 4 and 8 cores and
  32 terminals, and at most 14.8 to 24.7 % with every event at its
  bucket's upper edge. At one core it is 48 and 54 %: there a sync is 4.9
  to 5.3 ms because the writer waits 2.9 ms of it for the reactor's CPU
  (H6's arm, below).
- **8.2 to 16.4 ms**: 37.8 to 48.1 % (27.9 to 57.0 % by the edges).
- **16.4 to 262 ms**: 15.6 to 20.6 % (11.5 to 30.9 %).
- **262 ms and over**: 19.6 to 29.9 % (14.3 to 37.6 %); the upper edge is
  under a third in five of the six cells (28.2 to 31.6 %) and over it in
  `c4-t32-c` (37.6 %), the slowest of the four runs of its cell.
- **A class is the commit's wait, not its cause.** A commit written late
  in a long sync waits its end and is counted in a shorter class, and
  the sync that follows a stall has what piled up behind it to cover.
  What a cause costs is therefore not its class's share, and only an arm
  without the cause measures it.

Which syncs of each class began beside a data-file sync, and what a second
of the window held:

{{CLASSBESIDE}}

{{SECONDS}}

## Cause 1: the device's flush, about 10 ms at a time

`syncbench` (`archive/ge/s2/syncbench.cpp`): a 256 MiB file created the way
a segment is - prewritten and synced - then one thread overwriting 4 KiB
every 200 µs through the page cache and one thread (`one`) or two (`two` on
one descriptor, `twofd` on two) calling `fdatasync` in a loop. The pass
beside the device's counters:

{{MICRODEV}}

The device's own counters over the same phases, an idle host, and the
cells that ran beside the sampler:

{{DEVSUMM}}

- **A lone syncer is one cache flush a sync** (10,423 flushes against
  10,796 syncs a second) and **the flush is the sync**: the device's flush
  time is 93.7 % of the wall time where the syncs sum to 100 %. Its
  median sync is 53 µs.
- **The 8.2 to 16.4 ms class is there with nothing of KDS on the device**:
  137 and 155 syncs of 86,368 and 82,703, 18 and 21 % of the syncs' time,
  in the two lone phases of this pass; 640, 321 and 220 syncs (44, 55 and
  37 %) in the three of the pass before it; 0, 42 and 305 syncs (0, 4 and
  28 %) in the three of the body passes below. **It comes and goes
  between phases of one binary on a quiet host**, 0 to 40 a second, a
  sync of the class 10.6 to 13.7 ms in the mean; the cells have 25 to 33
  a second, 17 to 24 % of them begun beside a data-file sync.
- **Whether a body's build brings the class on, the cells cannot say.**
  In the second a sync of 262 ms and over ended in and the one before it
  (17 to 20 of a window's 27 seconds) the class is 21 to 31 syncs a
  second against 25 to 46 in the others - but a stalled second holds
  fewer syncs of every length. As a share of the log syncs that ended
  there it is 1.77 to 2.15 % against 1.51 to 4.03 %, higher beside a body
  in three runs of six. In `syncbench` the class rose when bodies were
  added in both passes (0 to 376 syncs, 42 to 329) and stayed up in the
  lone phase after them (305). **Not determined.** What puts the device in that mode is not
  established: the session cannot trace the block layer (no privilege),
  and the counters do not say whether the time is the device's firmware
  or the filesystem's journal reaching the device ahead of the flush.
- **In a cell one cache flush a sync as well**: 1,841 flushes a second
  against 1,828 log syncs and 11 data-file syncs in `c4-t32-d`; a flush
  is 358 µs in the mean at the device where a log sync is 524 µs from its
  caller.
- **The rest of the host is not the cause**: idle, it wrote 0.06 MiB/s
  and flushed 4 times a second.

The log-alone arm (H1's refuter read on a stand-in: a tmpfs data file in
place of a second device, so H1 as written stays not determined): syncs of 8.2 ms and over carry 57.4 % of the syncs' time
at 4 cores against 60.5 to 67.3 % shared, 58.6 % against 68.5 and 71.7 %
at 8, and 34.4 % against 38.1 and 46.5 % at 1 - 0.74 to 0.95 of the shared
share, where H1 is refuted above 0.5.

## Cause 2: the next segment's body

Rolls and the longest syncs, second by second (`archive/ge/s2/rollsync.py`;
a sync is noted at its end, samples are a second apart, and a segment
lasts 2 to 4 samples, so a place is coarse):

{{ROLLS}}

- **A sync of 262 ms and over for nearly every roll, and none on the
  floor**: 6 to 12 a cell against 7 to 13 rolls on the disk; 0 against 10
  to 21 rolls on tmpfs.
- **They sit where the body is built, not at the roll**: of the 106
  placed after a roll, 92 are at 0.50 to 0.80 of their segment, 8 in the
  roll's own second and 6 at 0.33 to 0.40. The stream asks for the next
  body "past half a segment" (`src/wal/stream.cpp`, in `Append`); the
  rolls' own hold sums to 18 to 102 ms over a window
  (`wal_roll_hold_us`), a roll's sync is 0 to 459 µs in the mean, and
  every roll found its body ready (the table above).
- **What the body is** (`src/wal/file_log_device.cpp`, `BuildBody` and
  `Prewrite`, on the device's preparer thread): `posix_fallocate` of
  64 MiB, 64 writes of 1 MiB of zeros through the page cache, one `fsync`.
  It is off every commit's thread and on the commit's device.

`syncbench`'s lone syncer alone, then beside a thread that builds such a
body every two seconds (`one+body`), then with the body's writeback spread
out - `fdatasync` after each 1 MiB (`one+body-datasync`) or
`sync_file_range` after each (`one+body-range`):

{{BODY}}

- **Reproduced outside the engine**: in the two `one+body` phases every
  sync of 131 ms and over overlaps a body's build, 10 of 10, one a body;
  a body's `fsync` takes 406 to 488 ms. The lone phase before the first
  has none of that length. Over all four phases with bodies it is 13 of
  18: 3 of 3 with `fdatasync` after each 1 MiB, and **0 of 5 with
  `sync_file_range` after each**, whose five long syncs began and ended
  outside every build's calls (that call starts the writeback and does
  not wait for it, so the device is still writing a body after its build
  returned - `[assumed]` as the reason).
- **A lone phase stalled with no body beside it**: the second pass's
  first lone phase has four syncs of 131 ms and over - 145, 362, 994 and
  1,270 ms, 2.8 s in all - with nothing of this session writing the
  device but the syncer's own 4 KiB writes. **Not explained**; it follows
  the first body pass by 70 s. A sync of that length is therefore not a
  body's alone on this device, and the cells' evidence for the body is
  the count against the rolls, the place in the segment, and the floor.
- **The 8.2 to 16.4 ms class rises with the bodies in the first pass and
  not clearly in the second**: 0 syncs alone and 376 beside five bodies
  in the first; 42 alone, 329 beside five bodies, and 305 alone again
  after the body phases in the second. The cells cannot say (cause 1).
  Whether a body's 64 MiB brings that mode on is **not determined**.
- **Spreading the build out is not shown to help**: the syncs of 262 ms
  and over sum to 1.7 s in `one+body` against 0.4 and 0.6 s in the two
  paced phases, one pass, 4 or 5 bodies a phase, beside a lone phase that
  itself had 2.6 s of them in three syncs. Not determined.

In `c4-t32-logalone` the device was written 69.3 MiB/s where the log's
records are 29.7 MiB/s; 13 bodies of 64 MiB in 27 s are 30.8 MiB/s.

## Cause 3: the data file's syncs

{{H2}}

{{BESIDE}}

- **H2's refuter**: at 4 and 8 cores and 32 terminals 20.5 to 30.1 % of
  the log syncs of 8.2 ms and over began beside a data-file sync against
  1.4 to 2.5 % of those under 512 µs (15.4 against 0.8 % at 8 terminals;
  42.9 and 46.7 against 5.9 and 8.6 % at one core). H2 stands.
- **Which class is theirs**: of the syncs of 16.4 to 262 ms, 67 to 90 %
  began beside a data-file sync; of those of 8.2 to 16.4 ms, 17 to 24 %;
  of those of 262 ms and over, 1 or 2 of each cell's 9 or 10 (the table
  under "Each span's time by how long it was"). With the data file on
  tmpfs the 16.4 to 262 ms class is 34 and 38 syncs a window against 57
  to 135.
- **Its size**: 70 to 80 % of the long syncs begin with no data-file sync
  near. Those begun beside one are 4.3 to 6.5 ms in the mean against 0.43
  to 0.63 ms, and carry 16.7 to 28.1 % of the log syncs' time; were they
  as long as the others the syncs' time would be 74.5 to 85.1 % of what
  it was.
- **When**: the data file makes 10 syncs or more in 7 to 11 of a
  window's 27 seconds (the checkpoint's cadence is 5 s and a run of its
  syncs straddles samples), 10 to 85 of them in such a second; the
  second with the fewest log syncs is one of them in four of the six
  runs (41 to 250 log syncs against 453 to 1,503 in the fewest other
  second). A second is too coarse to say more.

What a sync covered, by its length - a long sync is not long for what it
carries (24,203 to 37,202 B in the 8.2 to 16.4 ms class against 14,713 to
17,641 B under 512 µs at 4 and 8 cores and 32 terminals, for a length 16
times as long at the least):

{{COVERED}}

## The writer's thread

{{WRITER}}

## The microbenchmarks for H4 and H5

The first pass, three write shapes (4 KiB and 16 KiB every 200 µs, 4 KiB
with no gap), each `one`, `two`, `twofd`, `one` again, then H5's rounds:

{{MICRO1}}

The pass before the device sampler's (`x/`), the lone syncer for 20 s and
then the four phases, with each phase's syncs by length:

{{MICROX}}

- **H4 as written**: a sync begun inside another ends 43 µs after the
  other's end in the median, in every pass at 4 KiB and 200 µs, where a
  lone sync is 53 µs. That is under "the first's end plus a lone sync's
  length" by 10 µs, so **H4 is not refuted**.
- **What H4 was asked for does not follow.** In the pass beside the
  device's counters two flushes are in flight (the flush time is 189.5 %
  of the wall time), each takes 186 µs against 90 and 94 µs, and the
  device completes 10,183 a second against 10,423 and 9,973: **the device
  serves them one after another**, as the census read in the block
  layer's source (`ge-s0-census.md` §3.4). From the caller each sync
  takes 88 to 94 µs in the median against 53 µs. Two syncers complete
  9,188, 7,914 and 10,176 syncs a second in the three passes where one
  completes 3,127 and 8,770, 5,763 to 5,901, and 10,338 and 10,796: no
  more in the pass with the counters, 5 % more than the better lone phase
  in the first, and 34 to 37 % more in the second, whose lone phases had
  the 10 ms class at 37 to 55 % of their time against 32 % in its `two`
  phase and 50 % in its `twofd`. The time from a write to the end of the
  first sync begun after it is not shorter with two syncers on one
  descriptor (mean 2,880 to 3,959 µs against 1,246 to 4,753 µs; p50 186
  to 917 µs against 146 to 4,223 µs), the phases differing more among
  themselves than the arms; on two descriptors its mean is 3,883 to
  91,635 µs.
  **E's bound above does not rest on this**: it is the time in events
  under 8.2 ms, whatever two syncers do with them.
- **The shapes that drown the device say nothing**: 4 KiB with no gap is
  one sync in 0.5 to 1.2 s in every phase, and the 16 KiB `two` phase ran 14
  syncs a second beside syncs of a second.
- **H5 is refuted**: the `RWF_DSYNC` write's median is the plain write
  plus `fdatasync`'s in 7 of 9 pairs (109 to 142 µs both), 1 µs above it
  in one and 6 µs above it in one, as the census read in the source
  (§3.5).

## H3's arithmetic on these cells

`E[S²] / (2 E[S])` from the log sync's buckets, as `ge-s0-census.md` §4.1
did on GC-S2's archive (`archive/ge/s0/ge-s0-h3.py`); the floor cells are
left out (a sync of 1 µs).

{{H3}}

The formula's lower edge, a true bound, is 4.3 to 13.6 times the measured
`w3_sync_wait`, against a refuter of a third.

## The hypotheses

| | verdict | the figure |
|---|---|---|
| H1, sharing the device makes the long syncs | **not determined as written** (no second device); **the stand-in arm reads as the refuter would** | with the data file on tmpfs and the log alone on the disk, syncs of 8.2 ms and over carry 0.74 to 0.95 of the share of the syncs' time they carry shared (the refuter: above half) |
| H2, the long syncs follow the data file's syncs | **stands**, for one class of them | 20.5 to 30.1 % of the long syncs at 4 and 8 cores began beside a data-file sync against 1.4 to 2.5 % of the short ones; of the 16.4 to 262 ms class 67 to 90 %, of the 8.2 to 16.4 ms class 17 to 24 % |
| H3, W3 is the length-weighted rest of the sync in flight | **refuted** again | the formula at its lower edge is 4.3 to 13.6 times the measured `w3_sync_wait` (refuted beyond a third) |
| H4, a second `fdatasync` is served while the first is in flight | **not refuted as written; the device serves the two one after another** | it ends 43 µs after the other's end against a lone sync's 53 µs; at the device two flushes in flight take 186 µs each against 90 µs and 10,183 complete a second against 10,423 (one pass with the counters) |
| H5, an `RWF_DSYNC` write is faster than a write and an `fdatasync` | **refuted** | medians, the `RWF_DSYNC` write first: 109 to 116 against 109 to 115 µs at 4 KiB, 111 to 112 against 111 to 112 µs at 16 KiB, 129 to 150 against 129 to 144 µs at 64 KiB |
| H6, at one core the writer's CPU is most of W3 | **refuted** | `w3_sync_wait` 4,147 µs with the writer on its own CPU against 3,510 and 4,376 µs (refuted under a fall of half); `w4_sync` falls 69 % and the rate does not rise |

## Which candidates GE-R1 leaves

The bar is GE-Q2 (a), `[provisional]`: `w3_sync_wait` + `w4_sync` a commit
down by a third at 4 and 8 cores and 32 terminals, beyond the A/A spread.

| candidate | what it can take, bounded here | spiked? |
|---|---|---|
| D, the log on a device of its own | **not determined**: no second device. The log-alone arm, which is not D: the two spans 35 % under the better shared run at 8 cores (4,110 against 6,315 µs; that pair's spread is 18 %); 15 % under the best shared run at 4 cores (3,959 against 4,632 µs; 23 % under the four runs' mean) and 10 % at 1 (7,397 against 8,189 µs), **both inside their cells' A/A spreads** (38 % and 11 %) and no result; one run a cell. On the floor they are gone | no code to spike. Not shown to clear the bar at 4 cores on this arm |
| E, a second sync in flight | **at most 15 to 25 %** of the two spans (11 to 17 % by the estimate): the part of them in events under 8.2 ms. An event of 8.2 ms and over is behind the device's flush mode, a body's build or a data-file sync, and a second `fdatasync` on the device waits for each as the first does - in `syncbench` two syncers have the 10 ms class at 11 to 50 % of their time as one has it at 0 to 55 % - `[assumed]` for the body and the data-file sync, measured for the flush mode | **no** (GE-R1: under the bar in every cell) |
| F, a write durable when it returns | no device time (H5); in the form of GE-Q7 (a), one write at a time on the writer's thread, a record still waits out the write in flight and then its own; several at once meet E's bound | **no** (GE-R1; GE-R2 puts F after E) |
| G (not in the order), the next segment's body not built beside the commit's syncs | **bounded neither way.** Its own class, 262 ms and over: 20 to 30 % of the two spans by the estimate, 14 to 38 % by the buckets' edges. Not in that class and not measured: the commits that wait out a long sync's end, the larger syncs after a stall, and whether the bodies' writes bring on the 10 ms class (38 to 48 %). Beside the mean: the longest transaction, 0.4 to 1.2 s against 37 to 53 ms on the floor | **not bounded under the bar.** CLA proposes GE-S3 measures it with a binary that builds no body inside a window (the order's §5a) |
| (not in the order) the one-core writer's CPU, KG-499 | the two spans 31 to 38 % down with the writer on a second CPU, the rate unchanged, the run-queue and lock waits doubled and more | a placement arm, measured; FA-S4's policy is not re-opened (GE-Q5 (a)) |

## Waits (last run)

Each cell ran `ash_interval_ms = 100` and kept its waits; for a cell run
more than once the last run is `-b` (`c4-t32-d` at 4 cores). `sys.ash` at
10 Hz over the timed window (the sampler never shows ON_CPU - CPU reads as
RUNNABLE `cpu.on_cpu` - and never samples `idle.client`), and eqbench's
exact `sys.wait_stats` deltas over the mix beside it. The raw reads are
each cell's `window.json` and `out.json`.

{{WAITS}}

`commit.wal_flush` is 63 to 78 % of the sampled states on the shared
device at 32 terminals, at 2,628 to 4,608 tps, and 3 to 4 % on the floor,
at 3,947 to 8,776 tps, where `cpu.on_cpu` is 67 to 76 % and
`app.lock_wait` 21 to 29 %: the floor's rate is bounded by CPU and locks,
the device's by the commit's wait. With the writer on its own CPU at one
core `commit.wal_flush` is 36 % and the rate is no higher (2,593 tps).

## Against GC-S2's cells of the same shapes

GC-S2's second pass (`2ea8e01b1`, `v3.5.3-283-g2ea8e01b1`,
`bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`),
62 commits and the milestone GA before `3ddad5856`; the same harness, build
recipe and cell, one run a cell there.

| cell | rate, GC-S2 | rate, here | `w3_sync_wait` + `w4_sync`, GC-S2 | here | a log sync, mean, GC-S2 | here |
|---|---|---|---|---|---|---|
| c4-t32 | 2,268 tps | 3,506 to 4,608 tps (four runs) | 11,043 µs | 4,632 to 6,380 µs | 1,324 µs | 524 to 750 µs |
| c8-t32 | 2,990 tps | 3,263 and 3,748 tps | 8,489 µs | 6,315 and 7,482 µs | 905 µs | 658 and 820 µs |
| c1-t32 | 2,390 tps | 2,628 and 2,838 tps | 10,085 µs | 8,189 and 9,075 µs | 5,739 µs | 4,921 and 5,303 µs |
| c4-t8 | 2,452 tps | 2,620 tps | 2,661 µs | 2,429 µs | 626 µs | 566 µs |

**No delta is attributed.** GC-S2's file reads two runs of one shape 32
to 40 % apart and gives its rates no weight; GA's packed row records,
which shorten the log, lie between the two commits; and this file's own
four runs of `c4-t32` differ by 31 % in rate. The spans' shares
agree: `w3_sync_wait` and `w4_sync` are 98.6 to 99.2 % of the wait here
and 98.9 to 99.3 % there.

## What it means for the engine

- **The commit's wait on this host is the device's**, and the engine's own
  part of it is 53 to 136 µs. With no device under the log the same
  binary does 1.4 to 1.9 times the transactions; no change to who syncs,
  how many sync at once or how a record is written can reach that, since
  each leaves the device its flushes.
- **The engine writes the device twice what its records are**: a 64 MiB
  body of zeros a segment, as many bytes as the log, built and synced in
  one piece on the log's device while commits wait on it. That one piece
  is a sync of a quarter to a full second once a segment (every 2.3 to
  3.0 s at 4 and 8 cores), a third to a half of `w4_sync`, an estimated
  fifth to three tenths of the two spans in its own class, and the
  longest transaction. It is
  the one cause found that is the engine's own to change; how (a body not
  built per segment, or built in pieces) is not measured, and a recycled
  segment raises what recovery reads at the log's tail, which is
  `[quiet-wrong]` and nobody's proof yet.
- **The largest class is the device's 10 ms flush**: 38 to 48 % of the
  two spans, there with nothing of KDS on the device and left by taking
  the data file away. Whether the engine's writes add to it is not
  determined; a binary that builds no body is the measurement.
- **A device whose cache flush costs nothing is a deployment's choice**;
  the floor, which takes the log off the device altogether, bounds what
  it could give. A second device of this kind for the log is not
  measured; the stand-in arm took 35 % of the two spans at 8 cores and
  nothing outside the spread at 4 and at 1.
- **At one core the writer's wait for the reactor's CPU is real and is
  not a loss**: with it gone the commit waits less and the operation
  waits as long, on the run queue and on locks.

## What is not established

- Why the device's flush takes about 10 ms at a time.
- What stalled a lone syncer for 2.8 s with no body beside it (one phase
  of eight), and the five long syncs outside every build in the
  `sync_file_range` phase.
- G's take, bounded neither way: its own class is an estimate from
  buckets whose edges span 14 to 38 %, what it adds to the shorter
  classes is unmeasured, and no binary without the body's build was run.
- Whether the bodies' writes bring on the 10 ms class.
- D itself: no second device on this host.
- Whether a paced body build shortens the long syncs (one pass, 4 or 5
  bodies a phase).
- Everything the grid cut: a cell with nothing but the commit in it,
  `strict`, `relaxed`, a second round, 32 warehouses.
- The floor and log-alone arms are one run a cell.
