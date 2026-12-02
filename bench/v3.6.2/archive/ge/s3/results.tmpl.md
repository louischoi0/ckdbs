# GE-S3: the next segment's body kept out of a cell's window - the commit's two spans fall 57 to 81 % at 4 and 8 cores, the one-core rate falls 26 %, and the bar is not shown cleared

[benchmark] Measured 2026-12-02, 20:34 to 21:26 (KST), on `wf-ge` for
`instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md` GE-S3. **A** is
GE-S1's binary at `3ddad5856` (`v3.6.2-18-g3ddad5856`); **B** is a
measurement arm on the branch `ge-s3-arm-no-body-in-window`, cut from
`3ddad5856` and never merged (GE-R5): `7b5b8b8f9`
(`v3.6.2-20-g7b5b8b8f9`) in the pass that is read, `82713f502` in a first
pass that is void. No engine source changed on `wf-ge` in this stage.

## Stamp

- **Binaries**: `kds_server` built `Release` with frame pointers by GC's
  recipe (`bench/v3.5.3/archive/gc/build.sh`), in one build tree, the arm's
  by rebuilding the one file that differs. A: sha256 `1ad3a74a...`; B, first
  pass: `d9ea7b6b...`; B, second pass: `0e5294b1...`; eqbench `release`,
  `cda601dd...`, in every cell (`archive/ge/s3/binaries-sha256.txt`,
  `binaries-describe.txt`; each cell's own in its `binaries.txt`).
- **What the arm is** (`archive/ge/s3/arm.diff`, 41 lines in
  `src/wal/file_log_device.cpp`; no thread, no lock, one counter): with
  `KDS_GE_BODY_POOL_DIR` naming a directory of 64 MiB files written through
  and synced once, outside every cell (`launchers/s3_pool.sh`: 40 files,
  2,561 MiB, 20.4 s; 24 files, 1,537 MiB, 3.8 s for the pair run after the
  review), `BuildBody` takes the next file **by a hard link** where the
  base reserves 64 MiB, writes it as zeros and `fsync`s it. The arm
  therefore writes no body; the rolls, the headers, the names and every
  sync of the log are the base's code.
  **It is no form of G**: a pooled body is not zeroed after its first use,
  it is not crash-safe, and nothing it wrote is mounted again. The suite
  and the simulator were not run on it (the order's §5a at GE-S2). Each
  body the arm took is noted with its wall-clock time in `<cell>.bodies`;
  **no arm cell built a body** (0 built, 15 to 23 pooled a cell, 6 to 13 of
  them inside the window).
- **How the arm differs from A beside the body's write**, read in the
  source and none of it measured: (1) a segment the log's recycling
  unlinks keeps its extents, the pool's link holding the file, so B frees
  no 64 MiB extents where A frees 7 to 9 a window - for B; (2) the link
  changes the file's inode after its last sync, so the header's
  `fdatasync` carries that too - against B; (3) a pooled body's pages may
  be out of the page cache where A's were just written, so a log write
  into one may first read it - against B; (4) the arm appends a line to
  its note a body; (5) from the continued pass on, 40 writes of 64 KiB
  (24 in the last pair), each synced, go to the pool's files before each
  arm cell, outside its window. **That the arm is near the ceiling of a
  form of G is therefore `[assumed]`, not measured.**
- **Host**: Intel Core Ultra 7 270K Plus (24 CPUs, P and E cores), Linux
  7.3.6. The server on CPUs `0..cores-1`, the harness and every reader on
  CPUs 16-23 (`archive/ge/cell.sh`).
- **Device**: one physical device, `nvme0n1` (Sandisk Optimus 5100 500GB)
  under LVM `fedora-root`, xfs; the data file and the log in one fresh
  directory a cell on it (`device.txt`), the arm's pool on the same
  filesystem.
- **Cell**: eqbench scenario 5 (`--seed 1`, 8 warehouses, 50 alone
  operations a kind, 10 s warm-up, 30 s mix), `group`, 32 terminals,
  `buffer_pool_frames = 262144`, `ash_interval_ms = 100`; a sample a second
  of the span views and `sys.meta` (`archive/ge/gesample.py`) and of the
  block device's row of `/proc/diskstats` (`archive/ge/devsample.py`). A
  table is the mix's timed window, deltas between its first and last
  sample.
- **Four runs of the launcher, and what each is** (`pass1/progress`, `progress`; their
  clock is UTC, nine hours behind the times of this file):
  1. **First pass, 20:34 to 20:41, void as an A/B.** Its arm (`82713f502`)
     zeroed a 2.5 GiB pool of bodies at each start, before the load. The
     device slowed cell after cell whatever the binary (below, "The first
     pass"); stopped by the session after five cells. Its `c4-t32-a1` ran
     before any pool was built and counts as a run of A in the spread; its
     `c4-t32-a2` and `c8-t32-a1` are left out for that cause and printed.
     A sixth cell had begun its pool as the pass was stopped; its server
     was stopped by its pid and the cell is void (`pass1/c8-t32-b1/FAIL`).
  2. **Second pass, 20:46 to 20:52**: A B at `c4-t32`, then **the arm
     refused its second cell at startup** (below, "The arm's refusal"),
     then A at `c4-t32` and A at `c8-t32`; halted by the session there.
  3. **Second pass, continued, 20:52 to 21:00**: the pool's files given
     64 KiB of zeros at their head before each arm cell (40 writes of
     64 KiB), the refused cell run again, then B B A at `c8-t32` and A B
     at `c1-t32`.
  4. **The one-core pair after the review, 21:24 to 21:26**: B A at
     `c1-t32`, on a pool of 24 files built 90 s before its probe. The
     review found the one-core row resting on one run an arm; the pair
     was run before the row was re-read, with the opposite order.
  **The order the read cells ran in**: `c4-t32` A B A B; `c8-t32` A, a gap
  of 3 minutes, B B A; `c1-t32` A B, a gap of 24 minutes, B A.
- **The device's state between groups**: GE-S2's `syncbench`, phase "one"
  (a lone thread calling `fdatasync` after 4 KiB writes), 6 s, before each
  group (`launchers/s3_probe.sh`; `probe.txt`). A group whose probe read
  under 33,000 syncs waited 75 s and probed again; it did so twice, each
  time after a cell of A.
- **The locks**: every run of the launcher was under the measure lock,
  taken around it, and **none waited**: each began in the second it asked
  (`lock-waits.txt`). The pool's two builds, the three probes outside the
  launchers and the builds went through the lock as well (`mlock measure`,
  `mlock build`); the archive keeps no record of those. No cell's
  `host.txt` lists a compiler or test process (load average 0.4 to 4.6).
- **Time**: 1,401 s - the first pass 423 s, the second 348 s and 441 s
  (150 s of the two is the two waits of 75 s), the one-core pair 122 s,
  the pool 20 s and 4 s, three probes outside the launchers 24 s, two
  builds and two smoke starts 19 s - **23.3 minutes of the stage's 25**,
  the milestone at about 59 of its 80. **Not in that figure**: 166 s the
  device was left idle outside a launcher (81 s before the second pass,
  85 s before the one-core pair); with it the stage is at 26.1 minutes,
  1.1 over.
- **What was cut** (the budget): the adjacent first A at `c8-t32` (its A
  ran 3 minutes before its B's),
  `strict` and `relaxed`, 8 terminals, and every cell GE-S2 cut. **A figure
  here is from a cut grid and not the grid's.**
- **Waits**: every cell ran under the ASH sampler; "Waits (last run)"
  below.
- **Where a table comes from**: `archive/ge/s3/summ.sh` prints every table
  but three into `summary.md` and `results.py` sets them into this file's
  prose (`results.tmpl.md`); the verdicts, the forms of G and the table
  against GE-S2 are typed. A time a span is the server's exact sum; a time by
  length is an estimate from log2 buckets, each event at 1.5 times its
  bucket's lower edge, and is called one where it is used.

## Result

**With no body built beside the commit's syncs, `w3_sync_wait` + `w4_sync`
a commit falls 80.7 % at 4 cores (7,606 to 1,472 µs, two runs an arm) and
56.8 % at 8 cores (8,368 to 3,617 µs)**, each a third or more and larger
than the A/A spread of its cell over every counted run of A (74.6 % over 7
runs, 42.7 % over 4). No run of B overlaps a run of A of any pass. **H7
holds, on the means**: run against run it is thinner - B's highest run is
60 % under A's lowest at 4 cores (1,846 against 4,632 µs) and 39 % under
at 8 (3,847 against 6,315 µs), a third or more and under the spreads.

**What went is more than the body's own class** (a class's figure is an
estimate from buckets). The log syncs of 262 ms and over are gone - 0 in
every arm cell against 8 to 10 in every cell of A at 4 and 8 cores - and
that class was 1,831 to 2,574 µs of the two spans; the fall is 6,135 µs at
4 cores and 4,751 µs at 8, 3.1 and 2.1 times it. The rest came mostly out
of the 8.2 to 16.4 ms class (2,740 and 1,529 µs) and out of the 16.4 to
262 ms class (1,217 and 959 µs), **while the device made as many syncs of
10 ms**: 850 to 892 a window in A, 923 to 1,078 in B. GE-S2 left open
whether a body's 64 MiB brings the device's 10 ms mode on: **it does not
add syncs of that length; it makes each one cost the commits more.**

**Beside the bar, and no bar**: at 8 cores the rate rises 56 % (2,890 to
4,511 tps; B's lowest run is 18 % above A's highest of any pass) and the
commit's p99 halves (72.3 to 34.9 ms); at 4 cores the rate is inside the
spread (+7.5 %) - the sessions are on a CPU or waiting for a lock where
they waited for the log (CPU 63 to 65 % of the sampled states against 18
to 19 %, `app.lock_wait` 1,480 to 1,507 µs an operation against 482 to
488, the server's CPU an operation 810 to 863 µs against 343 to 347). **The
longest transaction falls in every cell**: 164 to 294 ms in B against 751
to 1,597 ms in A.

**At one core the two spans fall 73 % and the rate falls 26 %** (7,681 to
2,065 µs; 2,960 to 2,190 tps), two runs an arm, each arm once after the
other: both runs of B (2,009 and 2,371 tps) are under every run of A of
any pass (2,628 to 2,969 tps), and the commit's p99 is 61.3 ms against
32.7. With the long syncs gone the log is synced 5.8 and 7.3 times as
often (33,099 and 42,175 syncs against 5,736 and 5,758), 3,196 and 7,632
of them inline on the one reactor against 51 and 96, and a session waits
2,679 to 2,792 µs for the CPU and 2,161 to 2,472 µs for a lock an
operation where it waited 1,126 to 1,139 and 347 to 348. Which of those
costs the rate is not established.

**GE-Q2 (a)'s bar is not shown cleared.** Its first clause is met at 4 and
8 cores, on the means, by an arm that writes no body. Its guard - "no
one-core, `strict` or `relaxed` cell moved beyond it" - **is unrun for
`strict` and `relaxed`** (cut at GE-S2 and again here), and the order's §6
runs GE-S4 and GE-S5 only if the arm clears the bar. Separately, under
GE-R8: the one-core rate fell 26 %, which a form of G behaving as the arm
does would carry as a regression - a projection, the arm being no
candidate. **CLA's proposal: G is not built in GE**; GE-S4 and GE-S5 are
not run, GE-S6 closes GE, and the body's build goes to an order of its
own. The cut cells are the operator's option before that order.

## The judged figure

A is GE-S1's binary, B the arm. "A, another pass" is the first pass's cell
that ran before any pool was built; "left out for cause" are the first
pass's two cells of A on the device that pass slowed (a device write of
40.8 and 51.9 ms in the mean against 5.8 ms in that pass's first cell).

{{RUNS}}

The rule: the fall is `1 - mean(B) / mean(A)`; the A/A spread is `(max -
min) / min` over GE-S2's runs of the cell and this stage's counted runs
of A; the bar's first clause, set at 4 and 8 cores, is a fall of a third
or more that is larger than that spread. **When it was written**: the
hypothesis and the rule before the first pass ran (noted with the runner
at 20:34 (KST)); **the two runs "left out for cause" were left out after
the first pass was read** and before the second ran (noted at 20:47
(KST)), for a cause that pass measured. Both notes are in the runner's
store, not in the tree; the order's §5a carries them from this stage's
commit.

{{READING}}

- **The clause is met on the means, and not run against run.** The spread
  is wide because A was slower in this stage than in GE-S2 (7,127 to
  9,013 µs of the two spans at 4 and 8 cores here, 4,632 to 7,482 µs
  there, one binary). Against A's *lowest* run of any pass the mean of B
  is 68.2 % lower at 4 cores and 42.7 % at 8 - a third or more, and at 8
  cores equal to the spread and not larger; B's *highest* run against A's
  lowest is 60.1 % and 39.1 % lower, under both spreads.
- **Where the order of the cells may favour B, and where A**: at 8 cores
  A's first run began on a device the probe read at 37,022 syncs and B's
  two after one of 46,864, which may enlarge that fall; at 4 cores B's
  first run followed a cell of A with no probe between, which may work
  against B.
- **With the two cells left out for cause counted** the spread is 416 %
  and 259 % and no cell meets the clause; that reading is the first
  pass's, whose cause is measured below.
- **B's two runs differ by 68 % at 4 cores** (1,846 and 1,097 µs) **and
  by 47 % at one** (2,457 and 1,672 µs): in each the higher run followed a
  cell of A and the lower a probe on an idle device; the 16.4 to 262 ms
  class is 441 against 43 µs and 156 against 61 µs (estimates).

{{BESIDE}}

## What the arm took: the classes

The two spans by the length class of the event they were spent in
(`archive/ge/s2/classes.py`; a class is of the commit's own wait, and the
split is an estimate):

{{CLASSES}}

{{BOUNDS}}

- **262 ms and over**: 22.7 to 29.2 % of A's two spans at 4 and 8 cores
  by the estimate (15.0 to 36.2 % by the buckets' edges), nothing of B's.
- **8.2 to 16.4 ms**: down 76 to 83 % at 4 cores, 32 to 46 % at 8 and 43
  to 74 % at 1, **with no fewer syncs of that length**. Of `w3_sync_wait`'s events
  26.6 to 30.4 % are of that length in A and 3.7 to 4.7 % (4 cores) and
  17.9 to 20.6 % (8 cores) in B (the table of spans by length, below).
  CLA's reading, `[assumed]`: in A a stalled group of commits is released
  together and meets the next sync at its start, so a 10 ms sync is waited
  out whole by many; no figure here tests that.
- **16.4 to 262 ms** (the data file's syncs, GE-S2's cause 3): 1,071 to
  1,847 µs in A at 4 and 8 cores, 43 to 671 µs in B; a data-file sync
  lasts 20.1 to 26.9 ms in the mean in A there and 7.7 to 14.6 ms in B.

Second by second (`classes.py`; the rolls and the long syncs a second are
in `summary.md`, from `rollsync.py`):

{{SECONDS}}

Every roll of every cell found its body ready, in A as in B: the body's
cost in A is not a roll that waits for it but the commits' syncs beside
its build.

## The spans, the latency and the device

{{SPAN}}

- In B the commits go through more syncs each (three or more: 27 to 32 %
  at 4 cores and 41 to 43 % at 1, against 0 to 3 %), and `w1_drain` +
  `w2_flush` + `w5_resume`, 0.6 to 1.3 % of the wait in A, is 363 to
  383 µs at 4 cores and 259 to 346 µs at 1 (12 to 25 %): with the two syncs short, the spans
  GC measured as nothing are no longer nothing.

{{LAT}}

{{DEVICE}}

The block device's own counters over each cell's window
(`archive/ge/devsumm.py`):

{{DEVSUMM}}

- **At 4 and 8 cores the device writes 59 to 74 MiB/s in A where the
  log's records are 19 to 23 MiB/s**, and a device write takes 9.0 to
  13.0 ms in the mean; in B 46 to 63 MiB/s and 1.3 to 3.5 ms, with 1.6 to
  2.4 times the cache flushes a second. 9 bodies of 64 MiB in 27 s are
  21 MiB/s.

`w3_sync_wait`'s events and time by length (the log sync's and
`w4_sync`'s rows are in `summary.md`; a time is an estimate):

{{REGIME}}

## One core (GE-R8)

Two runs an arm: A B, then 24 minutes later B A, so each arm once follows
the other. The second pair was run after the review, which found the row
resting on one run an arm.

The two spans fall 73.1 % (7,681 to 2,065 µs), beyond the cell's 18.4 %
spread over four runs of A. **The rate falls 26.0 %** (2,960 to 2,190
tps): A's two runs are 0.6 % apart and B's 18 % (2,009 and 2,371 tps),
and both runs of B are under every run of A of any pass (GE-S2's are
2,838 and 2,628 tps; 13.0 % over the four). The p50 goes from 7.67 to
11.16 ms and the p99 from 32.68 to 61.29 ms; the longest transaction
falls from 751 and 753 ms to 233 and 179 ms.

{{ONECORE}}

- **What is measured**: with the long syncs gone the one-core instance
  syncs the log 5.8 and 7.3 times as often, 63 and 80 times as many of
  the syncs inline on its one reactor, and its sessions wait 2.4 to 2.5 times
  as long for the CPU and 6.2 to 7.1 times as long for a lock. The server's
  CPU an operation is 230 µs against 210 to 211.
- **B's faster run is the one with more syncs**: 2,371 tps with 42,175
  syncs, 7,632 of them inline, against 2,009 tps with 33,099 and 3,196.
  Over these two runs the rate does not go down as the inline syncs go
  up; the faster run is also the one that began on an idle device.
- **What is not established**: which of these costs the rate. FA-S4's
  policy (`docs/spec/wal.md` §3) keeps the syncs inline while an inline
  sync takes 5 ms or less; in A the body's long syncs keep handing them to
  the writer. Whether B's rate is that policy's, the lock waits' or
  something else's is not determined, and FA-S4 is outside GE (GE-Q5).
- **GE-R8's reading**: the one-core row moved beyond its floor - the two
  spans down, and the rate, which is no bar, down as well. The arm is no
  candidate; a form of G that behaved as the arm does at one core would
  carry that as a regression, which is a projection.

## The first pass: the arm's own writes slowed the device

{{RUNS1}}

{{READING1}}

- **The pool's build slowed with the device**: 2.5 GiB in 19.8 s before
  the first arm cell and in 47.8 s before the second.
- **A's cells after it ran on that device**: 23,909 µs of the two spans at
  4 cores (1,260 tps) and 22,640 µs at 8 (1,368 tps), a device write at
  40.8 and 51.9 ms in the mean and a cache flush at 3.0 to 3.6 ms, against
  5,007 µs, 4,215 tps, 5.8 ms and 0.37 ms in that pass's first cell.
- **The pass is void as an A/B** - by the rule its clause is not met, the
  spread being 416 % over the six runs it counts (377 % between the pass's
  own two) - **and it is a finding about the bench**: a
  burst of 2.5 GiB written through the page cache before a cell changes
  what the next four cells measure, whatever binary they run.

The first pass's device counters, a cell's window a row:

{{DEVSUMM1}}

The device's state by the lone syncer, 6 s a line (the first four lines
follow the first pass and the pool's first build):

{{PROBE}}

- **The device recovers most of the way in about 80 s of idle**: 22,608
  syncs in 6 s right after the pool's build and 56,428 syncs 81 s later;
  after a cell of A, 13,449 then 46,523 and 10,119 then 42,625, each 83 s
  apart.
- **A cell of A can leave it slow**: 13,449 and 10,119 syncs after
  `c8-t32-a1` and `c8-t32-a2` (a device write at 72.8 and 66.8 ms), 37,022
  after `c4-t32-a2`, 41,663 after `c1-t32-a2`; 46,864 and 44,363 after the
  two arm cells a probe followed. Each probe under 33,000 was waited out
  before the next group; **inside a group no probe ran**, and a cell that
  follows a cell of A may have begun on a slow device.
- **GE-S2's cells ran back to back with no probe.** Its A/A spreads (38 %
  at 4 cores over four runs) may carry this.

## The arm's refusal: a recycled body is read as the log

The second pass's second arm cell did not start
(`archive/ge/s3/c4-t32-b2-refused.stdout.log`):

```
startup failed: WalManager: lsn 67108776 is at or past the append point 22328; no such record was logged
```

**What is measured**: the pool's first file had been segment 0 of the
cell before and still held that cell's records; taken again as segment 0
of a fresh instance, the instance refused to start, naming an LSN 88
bytes under 64 MiB with its own append point at 22,328. **CLA's reading,
not traced**: the stale records sit at the positions their LSNs name, so a
record's check (`lsn == position` and a CRC, `docs/spec/wal.md` §4.2)
passes them, and a reader at startup took one up while the append point
stayed where the fresh log ended; which reader - a page's write-back or
the checkpoint's end asking for that LSN to be durable - is not
determined. A loud refusal here, on a fresh data file.

**What it shows for G**: the shape of the hazard the order's §5a marks
`[quiet-wrong]` for a recycled segment - a stale record at the position
its LSN names. The arm made that shape by giving one instance's segment 0
to another instance as its segment 0; a recycled segment inside one
instance's run comes from a lower segment number and would not (the forms
table, `[design]`). It is not a failure of that form; it is what its
proof must exclude. The pass was continued with 64 KiB of zeros at each
pooled file's head; that no stale record past them was read is inferred
from every later cell starting and passing eqbench's five checks.

## The hypothesis, the bar, and what follows

| item | verdict | by |
|---|---|---|
| H7: with no body built inside a cell's window the two spans fall by a third at `c4-t32` and `c8-t32`, beyond the A/A spread | **stands, on the means** | 80.7 % against a spread of 74.6 %; 56.8 % against 42.7 % |
| GE-Q2 (a), first clause: a third at 4 and 8 cores, beyond the floor | met by the arm, `[assumed]` near the ceiling of a form (the Stamp lists how the arm differs) | the same |
| GE-Q2 (a), guard: no one-core, `strict` or `relaxed` cell moved beyond it | **not established**: `strict` and `relaxed` were not run. At one core the judged figure moved down 73.1 %, beyond its 18.4 % spread | "One core" above |
| GE-R8: one core pays nothing | **not kept by the arm**: the rate fell 26.0 % over two pairs (beyond the 13.0 % between A's four runs) and the p99 went from 32.7 to 61.3 ms; the rate and the p99 are no bar under GE-Q2 | "One core" above |
| Does the body's 64 MiB bring the device's 10 ms mode on (GE-S2's open item) | it adds no syncs of that length (850 to 892 against 923 to 1,078 a window); it raises what each costs the commits | the classes above |

**CLA's proposal, adopted under auto gate** (the order's §5a, from this
stage's commit): **no form of G is built in GE.**

- The bar is not shown cleared: its guard is unrun for two durability
  classes, and the order runs GE-S4 and GE-S5 only on a cleared bar.
- At one core the arm's rate fell 26 % over two pairs, by a cause not
  determined; one candidate, FA-S4's inline policy, is outside GE (GE-Q5,
  the order's §7).
- The form that would take the arm's fall, a recycled segment, is
  `[quiet-wrong]` at recovery, and this stage showed the shape of the
  hazard its proof must exclude.
- What is left of the milestone's budget (about 21 minutes) does not hold
  a proof's cells, the suite and the close's A/B over a change of the
  log's device.

GE-S4 and GE-S5 are not run; GE-S6 closes GE with the body's build
recorded in `docs/inflight/known-gaps.md` and a recommendation for an
order of its own. **Passed over**: (1) GE-S4 on paper now for the
recycled form - the proof is owed to the order that builds it; (2)
running `strict` and `relaxed` first and deciding after - the cells are
the operator's option, and the milestone's remaining minutes go to its
close.

**The forms of G, as far as this stage reads them** (`[design]`, CLA's,
unbuilt; GE-R2's count is an estimate from the source at `3ddad5856`):

| form | what it is | what it would take off | what it must keep | estimated change |
|---|---|---|---|---|
| a recycled segment | a segment the log's recycling would unlink (`ReclaimDetached`) is kept and taken as the next body; only a header is written | the arm's whole fall: no body is written at all. The cells removed 7 to 9 segments a window against 9 to 10 rolls, so recycling supplies about what the rolls ask for once the first checkpoints have passed | `[quiet-wrong]`: no stale record at the position its LSN names - within one instance's run a recycled file comes from a lower segment number, so none can (`[design]`, unproved); a mount, a restore and a point-in-time recovery must not find a kept file of a number they then write; GE-R9 (no format change) | about 60 to 100 lines in `src/wal/file_log_device.cpp`, no thread, no lock beyond `prepare_mutex_`, one table of kept files |
| a paced build | the body written and synced a piece at a time | not shown to take anything: GE-S2's `syncbench` had long syncs beside 3 of 3 bodies built with `fdatasync` after each 1 MiB, and the phase with `sync_file_range` proved nothing either way | nothing quiet-wrong; the device still takes 64 MiB a segment | about 10 lines |
| a body built when the device is idle | the preparer waits for a quiet device | nothing in a loaded cell, which has no quiet time; and a clock or a threshold would decide when the log's device is written (GE-R3) | - | not counted |

## Waits (last run)

Every cell is read under the sampler, so the two runs of a pair are run
alike (GE-R4); `archive/ge/s3/<cell>/window.json`.

{{WAITS}}

- **4 cores**: `commit.wal_flush` is 74 to 76 % of the sampled states in A
  and 16 to 20 % in B, where a session is on a CPU 63 to 65 % of the time
  and waiting for a lock 16 to 18 %. The wait moved off the log.
- **8 cores**: 77 to 81 % in A, 53 to 60 % in B; the log is still the
  first wait there, at 3,111 to 3,503 µs an operation against 7,775 to
  9,248 µs.
- **1 core**: 72 to 73 % in A, 14 to 19 % in B, where a session is on a
  CPU 65 to 69 % of the time and waiting for a lock 16 to 17 %.

## Against GE-S2's cells of the same shapes

GE-S2's runs of the same binary and shape, at `3ddad5856`
(`bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`),
and this stage's:

| cell | GE-S2, A: the two spans | this stage, A | this stage, B | GE-S2, A: rate | this stage, A | this stage, B | GE-S2's floor (the log on tmpfs): rate |
|---|---|---|---|---|---|---|---|
| c4-t32 | 4,632 to 6,380 µs (4 runs) | 7,127 and 8,085 µs | 1,097 and 1,846 µs | 3,506 to 4,608 tps (4 runs) | 3,127 and 3,288 tps | 3,343 and 3,554 tps | 8,776 tps |
| c8-t32 | 6,315 and 7,482 µs | 7,724 and 9,013 µs | 3,386 and 3,847 µs | 3,263 and 3,748 tps | 2,708 and 3,072 tps | 4,430 and 4,591 tps | 6,261 tps |
| c1-t32 | 8,189 and 9,075 µs | 7,668 and 7,694 µs | 1,672 and 2,457 µs | 2,628 and 2,838 tps | 2,952 and 2,969 tps | 2,009 and 2,371 tps | 3,947 tps |

- **A is slower here than in GE-S2 at 4 and 8 cores** - 6 to 32 % in the
  rate at 4 cores against GE-S2's four runs - one binary, a later hour.
  **Why is not established**: the first pass's writes ended 5 minutes
  before this pass's first cell and the pool's build 2 minutes before it,
  and the probe at that cell's start read the device's best of the stage
  (58,979 syncs). A figure of this stage is not set beside GE-S2's as a
  change of the engine.
- **B is 38 to 40 % of the floor's rate at 4 cores, 71 to 73 % at 8 and 51
  to 60 % at 1** (A is 75 % there):
  taking the body out leaves the device's 10 ms flush (593 to 2,540 µs a
  commit) and, at 4 cores, the CPU and the locks.

## What it means for the engine

- **The next segment's body is the largest single thing the engine itself
  puts beside a commit's sync.** One 64 MiB build a segment costs a commit
  4.8 to 6.1 ms of the two spans in the mean at 4 and 8 cores, 53 to 68 %
  of it outside the class of the body's own long syncs (an estimate from
  buckets), and it goes with the longest transactions (1.4 to 1.6 s in A
  against 0.16 to 0.29 s in B there).
- **It is worth an order, and not a line in GE's close.** The form that
  would take it is a recycled segment, whose safety is a statement about
  recovery; this stage met, in an arm, the shape that statement must
  exclude.
- **Shortening the commit's wait moves the wait, it does not remove it**:
  at 4 cores the rate is +7.5 % for 81 % less commit wait, with the CPU an
  operation at 2.3 to 2.5 times; at one core the rate falls. A change to the
  log's syncs is to be judged on the rate and the one-core row beside the
  spans, as GE-R4 and GE-R8 already ask.
- **The device's 10 ms flush stays** (as many syncs of that length with
  no body): 44 to 66 % of what is left of the two spans in B at 4 and 8
  cores, by the estimate. It has no candidate (the order's §5a at GE-S2).

## What is not established

- **Why the one-core rate falls** (two runs an arm): the inline syncs and
  the lock waits are not separated, and B's two runs are 18 % apart.
- **Why the server's CPU an operation is 2.3 to 2.5 times at 4 cores in B** (810
  to 863 µs against 343 to 347) and 1.2 to 1.4 times at 8. Not profiled.
- **Why a 10 ms sync costs the commits less with no body beside it** at
  as many such syncs; the reading given is `[assumed]`.
- **How much of the fall a buildable form keeps**: the arm writes no
  body, and differs from A in four more ways the Stamp lists, none of
  them measured; a recycled segment writes a header, and a kept file's
  supply at a start, after a checkpoint's pause or under an archive's hold
  is not measured.
- **`strict`, `relaxed` and 8 terminals**: not run; the bar's guard is
  unread for the two classes.
- **What slows the device after a burst**, and for how long under load:
  read from outside only (the lone syncer and `/proc/diskstats`); the
  session cannot trace the block layer.
