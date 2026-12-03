# FA-S4 - the commit, the carve and the checkpoint's residue: an interleaved A/B on the census's cells

Measured 2026-11-30 on worktree `fa-what-still-stops-a-core`, for
`instructions/v3.5.0/workorder-fa-what-still-stops-a-core.md` §4 (FA-S4).
Arm **A** is the base, `eec5268ae` (`v3.5.2-6-geec5268ae`); arm **B** is the
stage's closing commit, `ed0ffce03` (`v3.5.2-10-ged0ffce03`). Driver
`tools/fa_s0_census.py`, tables by `tools/fa_ab_report.py`; records under
`archive/fa-s4-ab-v3.5.2-10-ged0ffce03/` and, for §4,
`archive/fa-s4-ab-v3.5.2-9-g491564dfb/`.

**What this file is**: FA-S0's commit and carve cells run on both binaries in
turn, so that what the stage changed is read beside what it did not. **What
it is not**: the milestone's overhead measurement, which is taken at the
close (`ck-tester`, server CPU), nor a throughput benchmark - a cell is 8
closed-loop sessions for 5 s, and its statement count is given because a
change that frees a reactor by slowing its committers is not a gain.

## 1. The run

| | |
|---|---|
| Binaries | `build-release/kds_server` built at each commit and copied: A sha256 `ca58a1c20d17840de9c11a68b9c19272e0d9671899b85554f45d4e21a1dee0c6`, B sha256 `125faca5cd02b20e9fa1296f704ec21a5802eda28ccd493dfb92bdb01d8fa57f` |
| Host, pinning, device, volume, settings | as FA-S0's (`results-fa-s0-census-v3.5.2-6-geec5268ae.md` §1): one shared host and one shared NVMe, reactors on CPU 1 or CPUs 0-3, the probe on CPUs 6-7, the 400,000-row volume, `relaxed` but in the `strict` and `group` cells |
| Design | **interleaved**: a round is one pass of arm A over every cell, then one of arm B; 4 rounds, 03:34:02 to 03:40:59 UTC, 6 min 57 s; the 1-minute load was 1.26 to 1.99 before every cell and no build or suite ran |
| Cells | `floor`, `group` (one core), `strict` and `carve` (one core and four): 8 sessions' autocommit statements for 5 s beside the probe |
| Time | 16 min 30 s of measurement against the stage's 20 min: 5 min 17 s and 1 min 20 s in the A/B of §4, about 3 min in two probes of an uncommitted tree that are not reported, 6 min 57 s here |

**The device is the largest variable in every table below, and it is not
controlled.** Its log sync ran from 0.14 ms to tens of milliseconds between
adjacent passes. **The `strict` one-core cell is the control for it**: its
commit path is the same code in both arms (a `strict` commit syncs on its
statement's stack at one core, by FA-Q3 as revised), so where its two arms
differ in a round the device differed. They differ twofold in rounds 2 and 3.
No ratio in this file is averaged for that reason; every round is given.

**What was cut**: 4 rounds; one relation size; no `cores = 4` cell for
`group` (above one core the path is unchanged); the checkpoint and the frame
table not re-run (FA-S0 read them at 262,144 frames and the stage changed
neither).

## 2. Every round

`held, longest` is the longest reactor hold that grew over the cell and the
core it was read on (`<=`: none grew, with the bound). `carves` counts
raises of the persisted transaction-id ceiling, `longest carve` the longest
of them on a reactor. `mean commit wait` is `commit.wal_flush`'s total over
its count. The probe is one session at 200 statements a second on the same
core, its latency from the due instant.

**`group-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 13.46 ms on core 0 | 41 holds | 84,581 statements | 21,855 syncs | 1 syncs | 20 carves | - | - | 213 µs | 320 µs | 12.47 ms | 13.36 ms |
| 1 | B | 22.33 ms on core 0 | 7 holds | 34,470 statements | 273 syncs | 10,267 syncs | 0 carves | - | - | 965 µs | 211 µs | 7.31 ms | 22.46 ms |
| 2 | A | 11.02 ms on core 0 | 1 holds | 94,203 statements | 23,965 syncs | 1 syncs | 23 carves | 0.02 ms | - | 195 µs | 265 µs | 2.69 ms | 7.33 ms |
| 2 | B | 12.37 ms on core 0 | 1 holds | 92,580 statements | 23,254 syncs | 220 syncs | 1 carves | - | - | 207 µs | 274 µs | 2.62 ms | 9.97 ms |
| 3 | A | 11.30 ms on core 0 | 1 holds | 93,558 statements | 23,448 syncs | 1 syncs | 23 carves | - | - | 196 µs | 263 µs | 1.28 ms | 7.70 ms |
| 3 | B | 17.09 ms on core 0 | 1 holds | 90,929 statements | 22,766 syncs | 284 syncs | 1 carves | - | - | 217 µs | 296 µs | 1.58 ms | 14.52 ms |
| 4 | A | 12.29 ms on core 0 | 1 holds | 92,818 statements | 23,315 syncs | 1 syncs | 22 carves | - | - | 200 µs | 269 µs | 2.02 ms | 9.73 ms |
| 4 | B | 12.46 ms on core 0 | 1 holds | 93,811 statements | 23,506 syncs | 292 syncs | 1 carves | - | - | 205 µs | 301 µs | 1.72 ms | 10.63 ms |

Statements, B over A, by round: 0.41, 0.98, 0.97, 1.01.

**`strict-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 22.12 ms on core 0 | 214 holds | 12,895 statements | 12,895 syncs | 1 syncs | 3 carves | - | - | 365 µs | 12138 µs | 146.31 ms | 157.56 ms |
| 1 | B | 23.92 ms on core 0 | 238 holds | 14,505 statements | 14,505 syncs | 1 syncs | 0 carves | - | - | 328 µs | 9834 µs | 55.07 ms | 60.30 ms |
| 2 | A | 27.24 ms on core 0 | 10 holds | 33,007 statements | 33,007 syncs | 1 syncs | 8 carves | - | - | 141 µs | 1694 µs | 26.03 ms | 41.21 ms |
| 2 | B | 22.85 ms on core 0 | 243 holds | 14,590 statements | 14,590 syncs | 1 syncs | 0 carves | - | - | 327 µs | 9291 µs | 35.79 ms | 39.56 ms |
| 3 | A | 18.32 ms on core 0 | 6 holds | 33,355 statements | 33,355 syncs | 1 syncs | 8 carves | - | - | 139 µs | 1694 µs | 21.56 ms | 32.82 ms |
| 3 | B | 29.38 ms on core 0 | 242 holds | 14,545 statements | 14,545 syncs | 1 syncs | 0 carves | - | - | 327 µs | 7215 µs | 16.84 ms | 28.15 ms |
| 4 | A | 21.70 ms on core 0 | 10 holds | 33,071 statements | 33,071 syncs | 1 syncs | 8 carves | - | - | 141 µs | 1673 µs | 23.70 ms | 42.38 ms |
| 4 | B | 16.45 ms on core 0 | 9 holds | 33,232 statements | 33,232 syncs | 1 syncs | 0 carves | - | - | 140 µs | 1701 µs | 19.77 ms | 25.24 ms |

Statements, B over A, by round: 1.12, 0.44, 0.44, 1.00.

**`strict-c4`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 15.13 ms on core 3 | 2 holds | 27,575 statements | 0 syncs | 8,504 syncs | 15 carves | 9.34 ms | - | 1003 µs | 274 µs | 0.52 ms | 13.03 ms |
| 1 | B | 1.37 ms on core 2 | 0 holds | 39,248 statements | 0 syncs | 14,770 syncs | 1 carves | - | - | 662 µs | 74 µs | 0.43 ms | 0.49 ms |
| 2 | A | 1.34 ms on core 0 | 0 holds | 72,217 statements | 0 syncs | 26,932 syncs | 34 carves | 0.92 ms | - | 357 µs | 68 µs | 0.38 ms | 0.57 ms |
| 2 | B | 1.43 ms on core 1 | 0 holds | 64,455 statements | 0 syncs | 22,672 syncs | 1 carves | - | - | 411 µs | 73 µs | 0.39 ms | 1.35 ms |
| 3 | A | 15.51 ms on core 0 | 1 holds | 72,757 statements | 0 syncs | 27,039 syncs | 40 carves | 15.40 ms | - | 355 µs | 70 µs | 0.34 ms | 0.51 ms |
| 3 | B | 1.34 ms on core 1 | 0 holds | 29,413 statements | 0 syncs | 10,543 syncs | 1 carves | - | - | 886 µs | 219 µs | 0.42 ms | 0.65 ms |
| 4 | A | 13.49 ms on core 1 | 3 holds | 29,260 statements | 0 syncs | 11,093 syncs | 19 carves | 13.47 ms | - | 892 µs | 274 µs | 0.50 ms | 0.54 ms |
| 4 | B | 1.93 ms on core 1 | 0 holds | 71,661 statements | 0 syncs | 26,468 syncs | 1 carves | - | - | 359 µs | 66 µs | 0.39 ms | 0.92 ms |

Statements, B over A, by round: 1.42, 0.89, 0.40, 2.45.

**`carve-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 122.87 ms on core 0 | 9 holds | 297,970 statements | 1 syncs | 468 syncs | 77 carves | 122.60 ms | 11.80 ms | - | 70 µs | 87.81 ms | 121.58 ms |
| 1 | B | <= 3.10 ms | 0 holds | 346,934 statements | 2 syncs | 398 syncs | 2 carves | - | 0.86 ms | - | 68 µs | 0.37 ms | 4.75 ms |
| 2 | A | 371.59 ms on core 0 | 6 holds | 286,788 statements | 2 syncs | 448 syncs | 75 carves | 371.25 ms | 11.29 ms | - | 72 µs | 335.24 ms | 374.43 ms |
| 2 | B | <= 3.38 ms | 0 holds | 349,588 statements | 2 syncs | 532 syncs | 2 carves | - | 0.85 ms | - | 89 µs | 0.36 ms | 5.69 ms |
| 3 | A | 340.05 ms on core 0 | 5 holds | 291,113 statements | 2 syncs | 456 syncs | 75 carves | 339.75 ms | 9.85 ms | - | 253 µs | 317.44 ms | 344.05 ms |
| 3 | B | 1.34 ms on core 0 | 0 holds | 355,587 statements | 2 syncs | 428 syncs | 2 carves | - | 1.31 ms | - | 67 µs | 0.36 ms | 3.88 ms |
| 4 | A | 14.46 ms on core 0 | 1 holds | 339,274 statements | 2 syncs | 543 syncs | 85 carves | 1.97 ms | 0.80 ms | - | 89 µs | 0.55 ms | 14.67 ms |
| 4 | B | <= 3.02 ms | 0 holds | 348,254 statements | 2 syncs | 534 syncs | 2 carves | - | 0.64 ms | - | 91 µs | 0.35 ms | 2.54 ms |

Statements, B over A, by round: 1.16, 1.22, 1.22, 1.03.

**`carve-c4`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 1053.76 ms on core 1 | 9 holds | 268,326 statements | 0 syncs | 447 syncs | 72 carves | 1053.59 ms | 1.42 ms | - | 69 µs | 992.79 ms | 1041.67 ms |
| 1 | B | 6.42 ms on core 0 | 0 holds | 342,226 statements | 0 syncs | 473 syncs | 2 carves | - | 6.00 ms | - | 65 µs | 0.38 ms | 4.74 ms |
| 2 | A | 79.62 ms on core 3 | 5 holds | 333,484 statements | 0 syncs | 538 syncs | 83 carves | 13.47 ms | 2.67 ms | - | 218 µs | 28.07 ms | 77.75 ms |
| 2 | B | 255.41 ms on core 0 | 4 holds | 327,328 statements | 0 syncs | 431 syncs | 2 carves | 254.92 ms | 0.66 ms | - | 66 µs | 160.05 ms | 204.50 ms |
| 3 | A | 164.52 ms on core 3 | 11 holds | 327,212 statements | 0 syncs | 512 syncs | 92 carves | 164.40 ms | 2.75 ms | - | 239 µs | 119.38 ms | 161.32 ms |
| 3 | B | 1.24 ms on core 1 | 0 holds | 345,542 statements | 0 syncs | 602 syncs | 2 carves | - | 0.90 ms | - | 86 µs | 0.38 ms | 2.20 ms |
| 4 | A | 1.41 ms on core 1 | 0 holds | 337,178 statements | 0 syncs | 599 syncs | 86 carves | 1.39 ms | 0.89 ms | - | 68 µs | 0.37 ms | 0.89 ms |
| 4 | B | 13.78 ms on core 3 | 4 holds | 342,531 statements | 0 syncs | 439 syncs | 2 carves | 0.02 ms | 13.41 ms | - | 67 µs | 0.37 ms | 12.28 ms |

Statements, B over A, by round: 1.28, 0.98, 1.06, 1.02.

`floor`, the probe alone: no hold over 4.05 ms and a probe p99 of 0.36 ms to
0.54 ms in every pass of either arm.

## 3. What the stage changed, read from the rounds

**The carve (KG-124).** A `BEGIN` that drains its 4,096-id window no longer
persists the ceiling on its own path.

- **One core**: arm A raised the ceiling 75 to 85 times in 5 s and held its
  reactor 14.5 ms to 371.6 ms for the longest; arm B raised it twice, ahead,
  and no hold grew past the cell's floor (1.34 ms the one that did). The
  probe's p99 is 0.35 ms to 0.37 ms against 0.55 ms to 335 ms, and the 8
  inserters completed 1.03 to 1.22 times A's statements.
- **Four cores**: arm A, 72 to 92 raises and a longest hold of 1.4 ms to
  1,054 ms; arm B, 2 raises and 1.2 ms, 6.4 ms and 13.8 ms in three rounds -
  the last a segment roll's (13.41 ms), not a carve's - **and 255.4 ms in one**
  (round 2: a carve of 254.9 ms, 4 holds over 10 ms, probe p99 160 ms). That
  is the case `known-gaps.md` names: a burst from idle starts on the floor
  lead of 65,536 ids, about a second at this rate, and the first raise's sync
  did not land before a core ran out and persisted for itself. Once; the lead
  doubles for the run after it.
- Beside 8 `strict` sessions at four cores the early carve's hold outside any
  poll (9.3 ms to 15.4 ms in three of A's rounds) is gone: no hold over 1.93
  ms in B.

**A one-core `group` commit (KG-039).** The drain keeps a batch's sync while
it takes 5 ms or less and gives the writer the syncs that follow one that
did not (§4 for why not always).

- Rounds 2 to 4, where neither arm's device was slow: B completed 0.97 to
  1.01 times A's statements, with the same single hold over 10 ms a round and
  the same mean commit wait (205 µs to 217 µs against 195 µs to 200 µs). **A
  clean device sees no change.**
- Round 1: B gave the writer 10,267 syncs and kept 273: 7 holds over 10 ms
  against A's 41, the probe's p99 7.31 ms against 12.47 ms, and **0.41 of
  A's statements**. The device had turned in
  between: A's `group` cell ran first (41 holds), then A's `strict` (214
  holds over 10 ms and 12,895 statements, where a clean round gives 33,000),
  then B's `group`, then B's `strict` (238 holds, 14,505). **Estimate**: B's
  `group` cell ran beside the slower device and A's did not (basis: the
  `strict` cells on either side of it; confidence: medium). Beside a device
  in that state arm A's own `group` cell completed 27,525 to 51,509
  statements with 108 to 226 holds over 10 ms (§4's rounds and FA-S0's), which
  is where B's 34,470 with 7 holds belongs - **not established in one round
  by a same-instant control**.
- What the rule cannot do is in its design: it learns from a sync it made, so
  a spike of an otherwise fast device is met inline once at its full length
  (B's longest hold is 12.4 ms to 22.3 ms, as A's is 11.0 ms to 13.5 ms).

**A one-core `strict` commit is unchanged**, as decided: one inline sync a
commit in both arms (12,895 to 33,355 of them in A, 14,505 to 33,232 in B),
6 to 243 holds over 10 ms a round in either, by the device's state alone.

**FA-R3 is not shown met for `group`**: a same-binary control cannot show
that the committers lose nothing while the writer has the syncs - they pay
two thread wake-ups a batch for as long as it does (§4). For the carve the
cells complete more statements in seven rounds of eight (1.02 to 1.28 of
A's), and 0.98 in the one where a raise was lost.

## 4. Why the hand-off is not taken always: the first A/B

Step A as first landed (`0379c7d81`) handed **every** one-core `group`
batch's sync to the writer. Measured at `491564dfb` (`v3.5.2-9-g491564dfb`,
which holds that and step B) against the same base, 02:53:51 to 02:59:08 UTC,
then five more rounds of the one cell to 03:01:44:

**`group-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 177.94 ms on core 0 | 69 holds | 54,436 statements | 15,025 syncs | 1 syncs | 13 carves | - | - | 321 µs | 434 µs | 140.72 ms | 182.91 ms |
| 1 | B | <= 2.89 ms | 0 holds | 42,653 statements | 2 syncs | 12,074 syncs | 1 carves | - | - | 813 µs | 77 µs | 0.41 ms | 0.87 ms |
| 2 | A | 449.08 ms on core 0 | 196 holds | 27,525 statements | 8,746 syncs | 1 syncs | 6 carves | - | - | 632 µs | 4361 µs | 426.18 ms | 454.60 ms |
| 2 | B | <= 3.22 ms | 0 holds | 34,320 statements | 1 syncs | 9,545 syncs | 0 carves | - | - | 1048 µs | 243 µs | 0.42 ms | 0.94 ms |
| 3 | A | 13.18 ms on core 0 | 2 holds | 93,400 statements | 23,801 syncs | 1 syncs | 23 carves | - | - | 196 µs | 282 µs | 3.90 ms | 10.12 ms |
| 3 | B | <= 2.95 ms | 0 holds | 69,515 statements | 2 syncs | 18,682 syncs | 1 carves | - | - | 487 µs | 102 µs | 0.40 ms | 0.48 ms |

Statements, B over A, by round: 0.78, 1.25, 0.74.

**`group-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 11.54 ms on core 0 | 1 holds | 93,563 statements | 23,683 syncs | 1 syncs | 23 carves | - | - | 198 µs | 297 µs | 2.43 ms | 11.66 ms |
| 1 | B | <= 3.63 ms | 0 holds | 35,324 statements | 0 syncs | 10,728 syncs | 0 carves | - | - | 966 µs | 80 µs | 0.38 ms | 0.82 ms |
| 2 | A | 43.39 ms on core 0 | 13 holds | 72,310 statements | 18,433 syncs | 1 syncs | 17 carves | - | - | 259 µs | 355 µs | 49.64 ms | 78.57 ms |
| 2 | B | 9.75 ms on core 0 | 0 holds | 64,990 statements | 1 syncs | 17,304 syncs | 1 carves | - | - | 530 µs | 75 µs | 0.44 ms | 7.70 ms |
| 3 | A | 25.98 ms on core 0 | 190 holds | 36,567 statements | 10,561 syncs | 1 syncs | 9 carves | - | - | 459 µs | 2081 µs | 14.88 ms | 26.04 ms |
| 3 | B | <= 3.04 ms | 0 holds | 35,111 statements | 0 syncs | 10,709 syncs | 0 carves | - | - | 1039 µs | 87 µs | 0.44 ms | 0.55 ms |
| 4 | A | 13.26 ms on core 0 | 108 holds | 51,509 statements | 13,337 syncs | 1 syncs | 12 carves | - | - | 378 µs | 462 µs | 10.80 ms | 11.71 ms |
| 4 | B | <= 3.17 ms | 0 holds | 36,156 statements | 2 syncs | 11,033 syncs | 0 carves | - | - | 941 µs | 260 µs | 0.39 ms | 0.48 ms |
| 5 | A | 11.58 ms on core 0 | 1 holds | 92,948 statements | 23,390 syncs | 1 syncs | 22 carves | - | - | 198 µs | 278 µs | 2.54 ms | 11.75 ms |
| 5 | B | <= 3.20 ms | 0 holds | 33,595 statements | 2 syncs | 10,091 syncs | 0 carves | - | - | 1034 µs | 86 µs | 0.37 ms | 1.59 ms |

Statements, B over A, by round: 0.38, 0.90, 0.96, 0.70, 0.36.

The reactor is never held (no hold over 10 ms in any of B's eight rounds; the
probe's p99 0.37 ms to 0.44 ms), **and the committers pay for it in every
round**: a mean commit wait of 487 µs to 1,048 µs against 196 µs to 632 µs,
and 0.36 to 1.25 of A's statements - lower in seven rounds of eight, and 0.36
to 0.38 where A's device synced in 0.2 ms. A hand-off is two thread wake-ups
a batch, the writer's and then the reactor's on its kick, and beside a fast
device that is most of a batch's time. The amendment (`ed0ffce03`) keeps the
sync inline until one is slow.

## 5. Beside FA-S0's figures for the same cells

FA-S0 read the base alone (`results-fa-s0-census-v3.5.2-6-geec5268ae.md`),
two runs a cell.

| cell | FA-S0, the base | here, arm A | here, arm B |
|---|---|---|---|
| `carve`, 1 core, longest hold | 327.1 ms - 359.9 ms | 14.5 ms - 371.6 ms | <= 3.4 ms (1.34 ms the one that grew) |
| `carve`, 4 cores, longest hold | 381.2 ms - 1,025.1 ms | 1.4 ms - 1,053.8 ms | 1.2 ms - 255.4 ms |
| `carve`, raises of the ceiling in 5 s | 77 - 86 raises | 72 - 92 raises | 2 raises |
| `group`, 1 core, holds over 10 ms | 221 - 226 holds | 1 - 41 holds | 1 - 7 holds |
| `strict`, 1 core, holds over 10 ms | 89 - 127 holds | 6 - 214 holds | 9 - 243 holds |
| `strict`, 4 cores, longest hold | 1.6 ms - 13.9 ms | 1.3 ms - 15.5 ms | 1.3 ms - 1.9 ms |

Arm A's own range across the two files is the device's: the base's `group`
cell had 221 to 226 holds over 10 ms in FA-S0's runs and 1 to 41 here.

## 6. What it says about the engine

**A stall that is a device sync is removed by not waiting for it, and only
where that is free.** The carve could be moved entirely: the ceiling is an
upper bound, so it can be made durable seconds before it is needed, and a
`BEGIN` then pays nothing: 72 to 92 persists on a `BEGIN`'s path in 5 s
down to two raises made ahead, with one persist on a `BEGIN`'s path left in
one cell of eight, and more statements in seven. A commit's sync cannot be made early, so taking it off the
reactor moves the wait to the committers and adds two wake-ups; that is a
gain only while the sync is the longer of the two, which is why the rule is
conditional and why its worth depends on a device this host does not hold
still. **The second thing is the measurement itself**: on a shared device
whose sync time flips between passes, an interleaved A/B of four rounds does
not separate a 60 % swing in one round from the device, and the cell whose
code did not change is the only thing that says so.
