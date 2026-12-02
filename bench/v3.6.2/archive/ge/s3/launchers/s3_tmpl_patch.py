#!/usr/bin/env python3
"""GE-S3: the review's corrections and the second one-core pair, applied to results.tmpl.md once."""
import sys
p = sys.argv[1]
s = open(p).read()


def sub(old, new):
    global s
    assert s.count(old) == 1, (s.count(old), old[:90])
    s = s.replace(old, new)


def section(start, end, new):
    """Replace from the heading `start` up to (not including) the marker `end`."""
    global s
    a = s.index(start)
    b = s.index(end, a)
    s = s[:a] + new + s[b:]


# ---- title and head
sub("the one-core rate falls 32 %, and the bar is not cleared whole",
    "the one-core rate falls 26 %, and the bar is not shown cleared")
sub("[benchmark] Measured 2026-12-02, 20:34 to 21:00 (KST)", "[benchmark] Measured 2026-12-02, 20:34 to 21:26 (KST)")

# ---- Stamp: the arm
sub('''  and synced once, outside every cell (`launchers/s3_pool.sh`: 40 files,
  2,561 MiB, 20.4 s), `BuildBody` takes the next file **by a hard link**
  where the base reserves 64 MiB, writes it as zeros and `fsync`s it. The
  arm therefore writes nothing for a body, in a cell or before it; the
  rolls, the headers, the names and every sync of the log are the base's.
  **It is no form of G**''', '''  and synced once, outside every cell (`launchers/s3_pool.sh`: 40 files,
  2,561 MiB, 20.4 s; 24 files, 1,537 MiB, 3.8 s for the pair run after the
  review), `BuildBody` takes the next file **by a hard link** where the
  base reserves 64 MiB, writes it as zeros and `fsync`s it. The arm
  therefore writes no body; the rolls, the headers, the names and every
  sync of the log are the base's code.
  **It is no form of G**''')
sub('''  **no arm cell built a body** (0 built, 15 to 23 pooled a cell, 6 to 13 of
  them inside the window).
''', '''  **no arm cell built a body** (0 built, 15 to 23 pooled a cell, 6 to 13 of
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
''')

# ---- Stamp: the passes
sub("- **Three passes, and what each is**", "- **Four runs of the launcher, and what each is**")
sub('''     64 KiB), the refused cell run again, then B B A at `c8-t32` and A B
     at `c1-t32`.
  **The order the read cells ran in**: `c4-t32` A B A B; `c8-t32` A, a gap
  of 3 minutes, B B A; `c1-t32` A B.''', '''     64 KiB), the refused cell run again, then B B A at `c8-t32` and A B
     at `c1-t32`.
  4. **The one-core pair after the review, 21:24 to 21:26**: B A at
     `c1-t32`, on a pool of 24 files built 96 s before its probe. The
     review found the one-core row resting on one run an arm; the pair
     was run before the row was re-read, with the opposite order.
  **The order the read cells ran in**: `c4-t32` A B A B; `c8-t32` A, a gap
  of 3 minutes, B B A; `c1-t32` A B, a gap of 24 minutes, B A.''')

# ---- Stamp: locks, time, cuts, tables
sub('''- **The locks**: every pass, the pool's build and every probe ran under the
  measure lock, and every build under the build lock; **no wait**: each was
  given the lock in the second it asked (`lock-waits.txt`). No cell's''', '''- **The locks**: every run of the launcher was under the measure lock,
  taken around it, and **none waited**: each began in the second it asked
  (`lock-waits.txt`). The pool's two builds, the three probes outside the
  launchers and the builds went through the lock as well (`mlock measure`,
  `mlock build`); the archive keeps no record of those. No cell's''')
sub('''- **Time**: 1,275 s - the first pass 423 s, the second 348 s and 441 s
  (150 s of the two is the two waits of 75 s), the pool 20 s, three probes
  outside the passes 24 s, two builds and two smoke starts 19 s - **21.3
  minutes of the stage's 25**, the milestone at about 57 of its 80.
- **What was cut** (the budget): the second run of A and of B at one core,
  the adjacent first A at `c8-t32` (its A ran 3 minutes before its B's),''', '''- **Time**: 1,401 s - the first pass 423 s, the second 348 s and 441 s
  (150 s of the two is the two waits of 75 s), the one-core pair 122 s,
  the pool 20 s and 4 s, three probes outside the launchers 24 s, two
  builds and two smoke starts 19 s - **23.3 minutes of the stage's 25**,
  the milestone at about 59 of its 80. **Not in that figure**: 166 s the
  device was left idle outside a launcher (81 s before the second pass,
  85 s before the one-core pair); with it the stage is at 26.1 minutes,
  1.1 over.
- **What was cut** (the budget): the adjacent first A at `c8-t32` (its A
  ran 3 minutes before its B's),''')
sub('''- **Where a table comes from**: `archive/ge/s3/summ.sh` prints every table
  into `summary.md` and `results.py` sets them into this file's prose
  (`results.tmpl.md`).''', '''- **Where a table comes from**: `archive/ge/s3/summ.sh` prints every table
  but three into `summary.md` and `results.py` sets them into this file's
  prose (`results.tmpl.md`); the verdicts, the forms of G and the table
  against GE-S2 are typed.''')

# ---- Result, whole
section("## Result\n", "## The judged figure\n", '''## Result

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

''')

# ---- The judged figure
sub('''pass's two cells of A on the device that pass slowed (a device write of
40.8 and 51.9 ms in the mean against 5.8 ms in GE-S2).''', '''pass's two cells of A on the device that pass slowed (a device write of
40.8 and 51.9 ms in the mean against 5.8 ms in that pass's first cell).''')
sub('''The rule, written before the cells were read (the order's §5a at GE-S3;
the runner's notes of 20:34 and 20:47): the fall is `1 - mean(B) /
mean(A)`; the A/A spread is `(max - min) / min` over GE-S2's runs of the
cell and this stage's counted runs of A; the bar's first clause is a fall
of a third or more that is larger than that spread.''', '''The rule: the fall is `1 - mean(B) / mean(A)`; the A/A spread is `(max -
min) / min` over GE-S2's runs of the cell and this stage's counted runs
of A; the bar's first clause, set at 4 and 8 cores, is a fall of a third
or more that is larger than that spread. **When it was written**: the
hypothesis and the rule before the first pass ran (noted with the runner
at 20:34 (KST)); **the two runs "left out for cause" were left out after
the first pass was read** and before the second ran (noted at 20:47
(KST)), for a cause that pass measured. Both notes are in the runner's
store, not in the tree; the order's §5a carries them from this stage's
commit.''')
sub('''- **The spread is wide because the device was slower under A in this
  stage than in GE-S2**: A's two spans are 7,127 to 9,013 µs at 4 and 8
  cores here against 4,632 to 7,482 µs there, one binary. Against A's
  *lowest* run of any pass the mean of B is 68.2 % lower at 4 cores and
  42.7 % at 8: a third or more either way.''', '''- **The clause is met on the means, and not run against run.** The spread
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
  against B.''')
sub('''  and 259 % and nothing clears it; that reading is the first pass's, whose
  cause is measured below.''', '''  and 259 % and no cell meets the clause; that reading is the first
  pass's, whose cause is measured below.''')
sub('''- **B's two runs differ by 68 % at 4 cores** (1,846 and 1,097 µs): the
  first followed a cell of A, the second a probe on an idle device; its
  16.4 to 262 ms class is 441 against 43 µs.''', '''- **B's two runs differ by 68 % at 4 cores** (1,846 and 1,097 µs) **and
  by 47 % at one** (2,457 and 1,672 µs): in each the higher run followed a
  cell of A and the lower a probe on an idle device; the 16.4 to 262 ms
  class is 441 against 43 µs and 156 against 61 µs (estimates).''')

# ---- the classes
sub('''- **262 ms and over**: 22.7 to 29.2 % of A's two spans at 4 and 8 cores
  (15.0 to 36.2 % by the buckets' edges), nothing of B's.
- **8.2 to 16.4 ms**: down 76 to 83 % at 4 cores, 32 to 46 % at 8 and 47 %
  at 1, **with no fewer syncs of that length**.''', '''- **262 ms and over**: 22.7 to 29.2 % of A's two spans at 4 and 8 cores
  by the estimate (15.0 to 36.2 % by the buckets' edges), nothing of B's.
- **8.2 to 16.4 ms**: down 76 to 83 % at 4 cores, 32 to 46 % at 8 and 43
  to 74 % at 1, **with no fewer syncs of that length**.''')
sub('''- **16.4 to 262 ms** (the data file's syncs, GE-S2's cause 3): 1,071 to
  1,847 µs in A, 43 to 671 µs in B; a data-file sync lasts 15.9 to 26.9 ms
  in the mean in A and 7.7 to 14.6 ms in B.

Rolls and the longest syncs, second by second (`archive/ge/s2/rollsync.py`):

{{ROLLS}}

{{SECONDS}}
''', '''- **16.4 to 262 ms** (the data file's syncs, GE-S2's cause 3): 1,071 to
  1,847 µs in A at 4 and 8 cores, 43 to 671 µs in B; a data-file sync
  lasts 20.1 to 26.9 ms in the mean in A there and 7.7 to 14.6 ms in B.

Second by second (`classes.py`; the rolls and the long syncs a second are
in `summary.md`, from `rollsync.py`):

{{SECONDS}}
''')

# ---- spans, latency, device
sub('''- In B the commits go through more syncs each (three or more: 27 to 32 %
  at 4 cores and 43 % at 1, against 0 to 3 %), and `w1_drain` + `w2_flush`
  + `w5_resume`, 0.6 to 1.3 % of the wait in A, is 363 to 383 µs at 4
  cores and 346 µs at 1 (12 to 25 %)''', '''- In B the commits go through more syncs each (three or more: 27 to 32 %
  at 4 cores and 41 to 43 % at 1, against 0 to 3 %), and `w1_drain` +
  `w2_flush` + `w5_resume`, 0.6 to 1.3 % of the wait in A, is 363 to
  383 µs at 4 cores and 259 to 346 µs at 1 (12 to 25 %)''')
sub('''The block device's own counters over each cell's window
(`archive/ge/devsumm.py`; the last five rows are the first pass's):

{{DEVSUMM}}

- **In A the device writes 59 to 74 MiB/s where the log's records are 19
  to 23 MiB/s**, and a device write takes 9.0 to 12.9 ms in the mean; in B
  46 to 63 MiB/s and 1.3 to 3.5 ms, with 1.6 to 2.4 times the cache
  flushes a second. 9 bodies of 64 MiB in 27 s are 21 MiB/s.

Each span's events and time by length:
''', '''The block device's own counters over each cell's window
(`archive/ge/devsumm.py`):

{{DEVSUMM}}

- **At 4 and 8 cores the device writes 59 to 74 MiB/s in A where the
  log's records are 19 to 23 MiB/s**, and a device write takes 9.0 to
  13.0 ms in the mean; in B 46 to 63 MiB/s and 1.3 to 3.5 ms, with 1.6 to
  2.4 times the cache flushes a second. 9 bodies of 64 MiB in 27 s are
  21 MiB/s.

`w3_sync_wait`'s events and time by length (the log sync's and
`w4_sync`'s rows are in `summary.md`; a time is an estimate):
''')

# ---- One core, whole
section("## One core (GE-R8)\n", "## The first pass: the arm's own writes slowed the device\n", '''## One core (GE-R8)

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
  the syncs inline on its one reactor, and its sessions wait 2.4 times as
  long for the CPU and 6.2 to 7.1 times as long for a lock. The server's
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

''')

# ---- the first pass
sub('''- **The pass is void as an A/B** - by the rule it is "not cleared", the
  spread of A being 377 % - **and it is a finding about the bench**:''', '''- **The pass is void as an A/B** - by the rule its clause is not met, the
  spread being 416 % over the six runs it counts (377 % between the pass's
  own two) - **and it is a finding about the bench**:''')
section("The device's state by the lone syncer, 6 s a line (the first four lines\n", "- **GE-S2's cells ran back to back with no probe.**", '''The first pass's device counters, a cell's window a row:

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
''')

# ---- the refusal
section("The pool's first file had been segment 0 of the cell before and still held\n", "## The hypothesis, the bar, and what follows\n", '''**What is measured**: the pool's first file had been segment 0 of the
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

''')

# ---- hypothesis, bar, proposal
section("## The hypothesis, the bar, and what follows\n", "**The forms of G, as far as this stage reads them**", '''## The hypothesis, the bar, and what follows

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

''')

# ---- waits
sub("- **1 core**: 72 % in A, 19 % in B, CPU 65 %.",
    "- **1 core**: 72 to 73 % in A, 14 to 19 % in B, where a session is on a\n  CPU 65 to 69 % of the time and waiting for a lock 16 to 17 %.")

# ---- against GE-S2
sub("| c4-t32 | 4,632 to 6,380 µs (4 runs) | 7,127 and 8,085 µs | 1,097 and 1,846 µs | 4,438 and 4,608 tps |",
    "| c4-t32 | 4,632 to 6,380 µs (4 runs) | 7,127 and 8,085 µs | 1,097 and 1,846 µs | 3,506 to 4,608 tps (4 runs) |")
sub("| c1-t32 | 8,189 and 9,075 µs | 7,668 µs | 2,457 µs | 2,628 and 2,838 tps | 2,969 tps | 2,009 tps | 3,947 tps |",
    "| c1-t32 | 8,189 and 9,075 µs | 7,668 and 7,694 µs | 1,672 and 2,457 µs | 2,628 and 2,838 tps | 2,952 and 2,969 tps | 2,009 and 2,371 tps | 3,947 tps |")
sub('''- **A is slower here than in GE-S2 at 4 and 8 cores** - 26 to 32 % in the
  rate at 4 cores against GE-S2's pair - one binary, a later hour and a
  device that had taken the first pass's writes in the 15 minutes before. A
  figure of this stage is not set beside GE-S2's as a change of the
  engine.
- **B is 38 to 40 % of the floor's rate at 4 cores and 71 to 73 % at 8**:''', '''- **A is slower here than in GE-S2 at 4 and 8 cores** - 6 to 32 % in the
  rate at 4 cores against GE-S2's four runs - one binary, a later hour.
  **Why is not established**: the first pass's writes ended 5 minutes
  before this pass's first cell and the pool's build 2 minutes before it,
  and the probe at that cell's start read the device's best of the stage
  (58,979 syncs). A figure of this stage is not set beside GE-S2's as a
  change of the engine.
- **B is 38 to 40 % of the floor's rate at 4 cores, 71 to 73 % at 8 and 51
  to 60 % at 1** (A is 75 % there):''')

# ---- what it means
sub('''  4.8 to 6.1 ms of the two spans in the mean at 4 and 8 cores, 53 to 68 %
  of it outside the class of the body's own long syncs, and it is the
  longest transaction's whole length (1.4 to 1.6 s against 0.16 to 0.29
  s).
- **It is worth an order, and not a line in GE's close.** The form that
  takes all of it is a recycled segment, whose safety is a statement about
  recovery that this stage saw fail once in the shape it must exclude.''', '''  4.8 to 6.1 ms of the two spans in the mean at 4 and 8 cores, 53 to 68 %
  of it outside the class of the body's own long syncs (an estimate from
  buckets), and it goes with the longest transactions (1.4 to 1.6 s in A
  against 0.16 to 0.29 s in B there).
- **It is worth an order, and not a line in GE's close.** The form that
  would take it is a recycled segment, whose safety is a statement about
  recovery; this stage met, in an arm, the shape that statement must
  exclude.''')
sub('''  no body): 44 to 66 % of what is left of the two spans in B at 4 and 8
  cores. It has no candidate''', '''  no body): 44 to 66 % of what is left of the two spans in B at 4 and 8
  cores, by the estimate. It has no candidate''')

# ---- what is not established
sub('''- **Why the one-core rate falls** (one run an arm): the inline syncs, the
  lock waits and the run itself are not separated.''', '''- **Why the one-core rate falls** (two runs an arm): the inline syncs and
  the lock waits are not separated, and B's two runs are 18 % apart.''')
sub("- **`strict`, `relaxed`, 8 terminals and a second one-core run**: not run.",
    "- **`strict`, `relaxed` and 8 terminals**: not run; the bar's guard is\n  unread for the two classes.")
sub('''- **How much of the fall a buildable form keeps**: the arm writes nothing
  for a body;''', '''- **How much of the fall a buildable form keeps**: the arm writes no
  body, and differs from A in four more ways the Stamp lists, none of
  them measured;''')
open(p, "w").write(s)
print("patched", len(s.splitlines()), "lines")
