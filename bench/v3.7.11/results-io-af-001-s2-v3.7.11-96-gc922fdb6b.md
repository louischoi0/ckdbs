# IO-AF-001-S2 - an index step's rows' pages asked for ahead of it: the window swept, and the build that landed

**With a window of 8 pages, 64 scattered cold rows by an index are read 4.4 to 5.4 times faster at p50, with 32 pages 6.4
to 7.9 times** (the sweep's build, closed, a btree: 5,262 µs off, 1,119 and 773 µs), and the sessions of the core that never miss
wait 3.5 to 4.3 and 4.7 to 6.0 times less at p99 beside such a statement in the landed build. **H3 stands for 64 and 512 scattered
rows**; clustered rows gain at most 1.64 times at p50 and stay nearer the cold cell than the warm one. H4: with every page in the pool no
throughput or p50 is shown to move and one p99 of eight does, by 1 %; where the operating system's cache holds them, the window
reads 0.7 to 3.1 % less throughput in three of eight shapes. H6 stands at 8 pages; 32 was not read for it. At p50, cold, 32 is the best
kernel width of the four in or within 4 % of every shape, so nothing here refutes H5, which the close reads.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md`, S2: H3, H4, H6; Q6, Q10 |
| Worktree | `wf-io-af-001`. **The sweep** at `203fa23d9` (`v3.7.11-95-g203fa23d9`), both hand-ons and both forms of Q6 behind a sweep key. **The landed build** at `c922fdb6b` (`v3.7.11-96-gc922fdb6b`): the kernel's hand-on with Q6 (b), and an inner page's wait the sweep's build had not |
| Servers | `Release`; sha256 `95c21e6a6b2fd599...` (sweep), `824bd486beab05f8...` (landed), `436f2c71c9415558...` (the opening's, `97f5f75c2`) |
| Method | **`DEV-ASIS`**, the device's read latency stamped (order Q4; adopted under auto gate, not the operator's) |
| Device | the host's NVMe, xfs. Random 8 KiB `O_DIRECT` reads, p50 before and after each round: 95.0, 89.8, 94.0, 92.7 µs (sweep); 92.2, 91.9, 92.0, 92.9 µs (landed). **Twice S0's 46 to 49 µs on the same evening, so no figure here is set beside one of S0's** |
| Host | the ukjin workstation; the server on CPU 1 (`cores = 1`), clients on CPUs 3 to 7; load average 1.1 before and 1.0 after, 0.6 to 1.9 at the slices (sweep), 2.9 falling to 1.1 (landed, a suite having just ended) |
| Shape | S0's volume: a btree and a heap of 114,688 rows each, 7 a page; pool 4,096 frames (32 MiB), 57,344 in the cell `pool` |
| Window | sweep 672 s, 2027-01-01 06:42 to 06:54 (KST); landed 163 s, 07:20 to 07:23 (KST); three rounds each, the arms' order shuffled; under `mlock measure`, no long wait |
| Replies | 957 slices, 0 errors, 0 wrong |
| Budget | about 21 of 25 minutes for the Release builds and the measuring. **The Debug builds and the two suites added about 18: the stage is over its budget** |
| Raw | `archive/io-af-001-s2/`: `slices.jsonl`, `run.json`, `run.log`, `read.py`, `read.txt` (sweep); `landed/` the same. The rig is `tools/io_af_s2_window.py`, whose first three parts run only on the sweep's binary |

## 1. The cells

`cold`, `warm`, `pool`, `s<N>`, `c<N>`, `b:`, `h:` and `closed` are S0's (`results-io-af-001-s0-v3.7.11-92-g97f5f75c2.md` §1).
An arm is a hand-on and a width: `k` asks the kernel (`posix_fadvise`, `WILLNEED`), `t` queues to the disk queue's four threads,
`r` to its ring with a submission of its own; a trailing `y` gives the core back once at the window's first asks (Q6 (b)).
`w` is the landed build. A figure is the median of three rounds; a range is the lowest and the highest round's ratio.

## 2. The statement, cold and alone (sweep, `closed`)

p50, µs:

| shape | off | k4 | k8 | k16 | k32 | t8 | r8 | r16 | off / k8 | off / k32 |
|---|---|---|---|---|---|---|---|---|---|---|
| `b:s8` | 705 | 355 | 289 | 285 | 286 | 377 | 302 | 294 | 2.31 to 2.49 | 2.39 to 2.47 |
| `b:s64` | 5,262 | 1,712 | 1,119 | 884 | 773 | 1,964 | 1,115 | 886 | 4.45 to 5.42 | 6.43 to 7.88 |
| `b:s512` | 41,848 | 11,865 | 7,090 | 5,214 | 4,065 | 14,110 | 6,960 | 5,132 | 5.48 to 6.39 | 9.56 to 11.19 |
| `h:s64` | 5,414 | 1,652 | 1,082 | 831 | 764 | 2,017 | 1,118 | 882 | 4.92 to 5.07 | 6.99 to 7.21 |
| `b:c8` | 237 | 212 | 208 | 211 | 210 | 244 | 221 | 234 | 1.06 to 1.21 | 1.05 to 1.20 |
| `b:c64` | 697 | 557 | 444 | 435 | 432 | 539 | 864 | 862 | 1.49 to 1.62 | 1.55 to 1.64 |
| `h:c64` | 529 | 457 | 375 | 349 | 346 | 420 | 525 | 528 | 1.35 to 1.44 | 1.49 to 1.54 |
| `b:c512` | 1,620 | 1,821 | 1,656 | 1,506 | 1,358 | 1,597 | 1,712 | 1,677 | **0.96 to 1.00** | 1.19 to 1.20 |

p99, µs (`b:s512` runs under 100 statements in a slice of the narrow arms, so its p99 is the slowest and is left out):

| shape | off | k4 | k8 | k16 | k32 | t8 | r8 | r16 |
|---|---|---|---|---|---|---|---|---|
| `b:s8` | 1,395 | 756 | 655 | 652 | 645 | 701 | 669 | 671 |
| `b:s64` | 6,678 | 2,516 | 1,679 | 1,423 | 1,314 | 2,799 | 1,603 | 1,410 |
| `h:s64` | 7,710 | 2,427 | 1,720 | 1,334 | 1,214 | 3,287 | 1,800 | 1,468 |
| `b:c8` | 598 | 605 | 580 | 579 | 556 | 579 | 613 | 646 |
| `b:c64` | 1,311 | 1,168 | 1,003 | 960 | 924 | 1,136 | 1,442 | 1,479 |
| `h:c64` | 1,063 | 972 | 846 | 786 | 789 | 775 | 1,076 | 1,062 |
| `b:c512` | 2,440 | 2,700 | 2,583 | 2,166 | 2,131 | 2,661 | 2,469 | 2,425 |

- **S1's forecast of a loss at 512 clustered rows holds for a narrow window**: `k4` is 0.88 to 0.90 times off's speed, `k8` 0.96
  to 1.00. From 16 pages on it is a gain (1.05 to 1.09, 1.19 to 1.20): the kernel's own read-ahead serves these rows, and a window
  narrower than what it reads ahead disturbs it (inferred; the device's own requests were not traced).
- **Against the best width in the same round**, `k32` is at most 1.04 times the best of the kernel's four at p50 in any round of any shape. `k16` gives up 28 % at `b:s512`, `k8` 40 to 78 % at
  64 and 512 scattered rows. The ceiling of the setting is 32, so whether a wider one is better still was not read.

## 3. The hand-on (Q10) and the core given back once (Q6)

- **The kernel's hand-on is as good as the ring's for scattered rows up to 16 pages, and better for clustered ones from 8 on** (`r8` is 0.76 to 0.84 times off's
  speed at `b:c64`, `k8` 1.49 to 1.62); four threads stop at 2.5 to 3.3 times for 64 and 512 scattered rows whatever the width. The ring's 32 is worse than its 16
  (1,329 against 886 µs at `b:s64`); it is the one arm that had asks refused (26,663). It also needs no thread, slot or phase. **The disk queue's arm was taken out.**
- **Giving the core back costs the statement's p50 nothing shown in one direction** and shortens the neighbours' tail in four of five shapes (`k8` / `k8y`, their p99):
  1.23 to 1.50 (`b:s8`), 1.05 to 1.12 (`b:s64`), 1.11 to 1.15 (`b:s512`), 1.01 to 1.17 (`h:s64`), 0.88 to 1.11 (`b:c64`). The statement's own
  p50 beside them: 0.85 to 1.16; at `b:s8` it is worse in two rounds of three (475 against 540 µs in the median), and closed, alone, 0.98 to 1.03.
  Its p99 swings 0.61 to 1.50 and shows nothing either way. Read at 8 pages only. Adopted.

## 4. The landed build, paced, two sessions beside it that never miss

µs; in brackets off / arm, lowest to highest round. 51 statements a slice at 64 rows and 7 at 512, so the statement's p99 is close to its slowest.

| shape | statement p50: off | w8 | w32 | never-miss p99: off | w8 | w32 |
|---|---|---|---|---|---|---|
| `b:s8` | 1,023 | 562 (1.68 to 1.87) | 570 (1.68 to 1.80) | 1,680 | 641 (1.90 to 2.72) | 788 (1.93 to 2.50) |
| `b:s64` | 5,419 | 1,534 (3.46 to 3.69) | 1,235 (4.22 to 4.95) | 5,233 | 1,302 (3.96 to 4.26) | 1,020 (5.02 to 5.43) |
| `b:s512` | 43,865 | 7,806 (5.34 to 5.79) | 4,733 (8.60 to 9.60) | 29,710 | 4,542 (5.65 to 6.72) | 3,054 (8.42 to 10.13) |
| `h:s64` | 6,045 | 1,625 (3.55 to 3.75) | 1,190 (4.87 to 5.12) | 5,458 | 1,421 (3.46 to 4.23) | 1,056 (4.74 to 5.97) |
| `b:c64` | 1,228 | 956 (1.26 to 1.39) | 871 (1.32 to 1.50) | 1,036 | 825 (1.10 to 1.35) | 797 (1.24 to 1.41) |

**The never-miss figure's backlog, split** (S0's review asked): the wait is counted from the due instant. Counted from the send, the p99 is the same
within 1.2 % everywhere but at `b:s512`, where the two differ by 24,364 of off's 29,710 µs, the session's own queue: a hold there is 5,346 µs from the send, 3,474
with `w8`, 2,713 with `w32`. So at `b:s512` the window's gain on one hold is 1.45 to 2.04 times, not 5.7 to 10.
Their p50 shows no gain: medians of 155 to 335 µs, with rounds of one arm up to 3.8 times apart. At `b:s512` `w8` is the worse in all three rounds (217 against 335 µs, off / arm 0.65 to 1.00).

## 5. H6: sessions parked on their own reads (sweep, `beside`)

Their p99, off against `k8y`: 1,882 and 1,045 µs (`b:s8`), 5,243 and 1,455 (`b:s64`), 8,705 and 4,864 (`b:s512`), 5,717 and 1,546 (`h:s64`), 1,393 and 1,352
(`b:c64`, 0.99 to 1.09). Not worse in any shape; p50 1.0 to 1.25 times better but for one round of `b:c64` (0.95). The kernel's hand-on puts nothing in their queue.
At `b:s512` the p99 counted from the send is 1.20 to 1.69 times better, not 1.50 to 1.81. **Read at 8 pages on the sweep's build only**: the parked sessions beside
a window of 32, and the landed build beside them, were not read.

## 6. H4: nothing cold (landed build against the opening's, `closed`, eight shapes)

A figure counts as worse where all three rounds are worse than the opening's worst round. With no difference at all that happens once in 20 readings, so 24
readings an arm (throughput, p50 and p99 of eight shapes) give about one.

| cell | off | w32 | what |
|---|---|---|---|
| `pool` | 2 of 24 | **1 of 24** | `w32`: `b:c8` p99, 25.0 to 25.3 µs. Off: p99 of `h:s64` (5 %) and `h:c64` (2 %). Throughput and p50 nowhere |
| `warm` | 4 of 24 | **8 of 24** | `w32`: `h:s64` throughput -3.1 %, p99 +6.4 %; `b:c8` throughput -2.5 %; `h:c64` -0.7 %. Off: `h:s64` throughput -1.2 %, `b:c8` p50 +2.2 % |

- **H4 is read as standing** (every page in the pool): no throughput or p50 is shown to move, and no page is asked for. Its refuting line as
  written, a resident cell outside the spread in each of three pairs, is met by one p99 (`b:c8`, +0.3 µs); that is the one in 24 chance gives, and off shows two.
- **It would not where the operating system's cache answers.** A pool miss is then asked for without waiting before it is read, and
  throughput is 3.1, 2.5 and 0.7 % lower in three of eight shapes, 8 readings of 24 against the one chance gives. Off has 4 of 24 itself (`h:s64` -1.2 %), so
  not all of it is the window's. No page is asked for there either. The close weighs it for the default (Q5).

## 7. Waits (the last round, with ASH at 10 Hz; landed build, paced, a slice of 51 statements)

| shape | wait | off | w8 | w32 |
|---|---|---|---|---|
| `b:s64` | `io.page_read` | 258 ms | 62 ms | 39 ms |
| | `sched.run_queue` | 202 ms | 31 ms | 26 ms |
| `b:c64` | `io.page_read` | 57 ms | 41 ms | 37 ms |
| | `sched.run_queue` | 20 ms | 22 ms | 18 ms |

ASH holds only `cpu.on_cpu` samples (12 to 15 a slice): a read that holds its core holds what would be sampled there, as S0 found.

## 8. What the engine learns

1. **What the statement paid for was waiting for its reads one at a time.** The same pages, asked for 32 at a time, cost a sixth to an eleventh for 64
   and 512 scattered rows, closed; a fourth to a tenth paced.
2. **A narrow window loses at 512 clustered rows and a wide one gains**; 8 and 64 clustered rows gain at every width. One wide width serves both.
3. **At 64 rows the neighbours' p99 gains about as much as the statement's p50**, because the core is held for the reads. At 512 scattered rows one hold is
   1.9 to 2.0 times shorter with 32 pages where the statement is 8.6 to 9.6 times faster.

## 9. What this does not show

- `cores = 1`, one device, one evening. `cold` empties the file's cache before each statement: the worst case.
- **The sweep's build is not the landed one.** The sweep read closed statements at four widths; the landed build was read paced and at 8 and 32 only, to
  stay near the budget, and `b:c8`, `h:c64` and `b:c512` cold were not read on it. What differs is the inner page's wait; in this volume the inner pages are resident.
- The sweep's warm cells had uncached pages in the first warm mount of a round (round 1 off, round 2 `k8`, round 3 off): they show as throughput ratios near
  0.1 or 25 in `read.txt` and nothing is taken from them. The rig then warmed until 99.99 % was cached, and §6 is read after that.
- S1's forecast (2.8 to 4.7 times at 8 pages for scattered rows) was made at S0's device; it reads 2.3 to 6.4 here and is not a test of the model.
- Against this engine's previous number for the shape: the opening's build was not read cold, so off, the same binary with the window at 0, stands in for it. No comparison with PostgreSQL was made.
- Server CPU an operation was not read. Overhead against the opening is §6's cells only; the milestone's own A/B is the close's.
