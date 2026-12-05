# Work order WAL-AD-002 - the checkpoint cadence read on C02: does the commit wait follow the device's bytes

Status: **CLOSED 2026-12-05** at S2 (runner run 1796455825014, auto gate
on; opened under the Marks of §4, Q5 left to the operator). **Q5 marked by
the operator 2026-12-05 after the close: the default is 15,000 ms, moved
with no measurement** (`raft-marks-2026-12-05.md` §2; §4, §8). As written:
**WRITTEN 2026-12-05, not opened.** Written by CLA in a Claude
Code session on worktree `c02-milestone-orders` from `5a2715905`
(`origin/dev`, `v3.6.11-75-g5a2715905`), documents only, on the operator's
words of 2026-12-05, given in Korean and rendered here: *"Look at the C02
report on dev now and create milestones appropriately."* **Nothing was
built, run or measured.** Inside this file `S0`, `R1`, `Q1` are
`WAL-AD-002-S0`, `-R1`, `-Q1`.

**Follows WAL-AD-001** (`workorder-wal-ad-001-page-images-and-checkpoint-cadence.md`),
closed 2026-12-04 with WAL-AD-001-Q4 marked "keep 5,000 ms", CLA's
proposal under auto gate and not the operator's word
(`raft-marks-2026-12-04.md` §7). That mark names what it does not settle:
*"eight cores (KG-034); a device the log's bytes bind"*. This order is that
reading: the same lever, at eight cores, on a cell whose device is 79 %
busy `[measured]` (`commit-path.verdict-correctness.json`, COMMIT-1, from
rep 1's `collect.json`).

**Source**: `c02-engine-levers-2026-12-05.md` (the research record), its
lever CKPT-1 (§4.1) and its proposal for a first measurement (§10.2), and
the commit-path verdicts that arrived after the record was begun
(`bench/v3.6.12/archive/c02-engine-levers-2026-12-05/commit-path.verdicts-ADDENDUM.md`,
COMMIT-1). The record decides nothing; this order decides nothing either
until the operator opens it.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree
at `5a2715905` (no file under `src/` or `include/` differs from
`90716c791`, `v3.6.12`, where the record read it); `[measured]` quoted from
the file named beside it; `[design]` CLA's, unbuilt; `[assumed]`
unverified; `[quiet-wrong]` a wrong choice gives a wrong answer with no
error.

## 0. What WAL-AD-002 is

C02's cycle is 5.25 ms a terminal transaction, and 2.51 ms of it is the
commit wait (record §3.1). The commit wait reads 8.6 to 9.2 times the mean
device sync in four runs (record §3.2 item 3). Whether that wait follows
the bytes the engine puts on the device decides whether the device term of
every package is near 0.85 ms or near 0.10 ms, and with it whether +40 %
NOPM is reachable from the engine's side at all (record §7 item 1, §9
item 1).

`checkpoint_interval_ms` is the cheapest test: a setting, no build, no
proof, and a page's image is still owed after every writeback copy. At
30 s the record estimates device bytes a transaction 35.3 -> about 22.5 KB
(-36 %) `[derived]`. Both commit-path verifiers confirmed the lever
(0.25 to 0.8 ms and 0.15 to 0.45 ms of cycle) and both found the record's
regression on the checkpoint fraction confounded by a two-state cycle of
about 17 s that is not locked to the 5 s cadence (ADDENDUM; the record's
§5.1). So a reading by phase inside a run is not enough: the arms must be
read against each other.

**Measurement only.** No code, default or setting lands. Whether the
default moves stays WAL-AD-001-Q4's, reopened here as Q5, the operator's.

## 1. What was read `[source-read]`, `[measured]`

- `kds.conf.sample:236-248`, parsed at `src/server/expeditor.cpp:346-352`:
  one cadence run a `checkpoint_interval_ms` for the instance.
- `docs/spec/wal.md` §10 (an image owed per writeback copy), §11 (the
  anchor, the replay range, `CHECKPOINT_BEGIN`'s cut).
- The perf archive (`~/workspaces/db-perf-archive`): `configs/KDS-0015.json`
  - `v3.6.12`, `cores = 8` on P-cores 0-7, driver on E-cores 8-11,
  `checkpoint_interval_ms = 5000`, data directory
  `~/bench-runs/dpa/KDS-0015`, binary `~/bench-runs/dpa/bin/kds_server-v3.6.12`;
  its `os_tuning_note`: a change of scheduler or governor is a new config id.
- `DBC-C02-ICR-KDS-0015` revision 2 `[measured]`, record §2: NOPM 85,757 /
  86,714 / 84,435; device 66.68 GB in rep 1's window, 35.3 KB a
  transaction; page images 7.83 GB, 39.1 % of the log; Delivery's rt90
  fails in reps 1 and 2.
- `bench/v3.6.9/results-wal-ad-001-s1-v3.6.9-3-gd00c1f838.md` `[measured]`:
  scenario 5, 1 and 4 cores, 45 s cells, `DEV-GATED`: 30 s took 83 to 85 %
  of the image bytes a commit off; nothing a commit pays moved outside an
  A/A pair; the mount 3.40 s against 1.30 to 1.76 s at four cores.

## 2. The hypotheses `[design]`, and what would refute each

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | At 30 s the engine's device bytes a transaction fall by a quarter or more | device bytes in the window over commits, by arm; `pool_fetch_image_bytes`, `contention_checkpoint_pages_written`, `wal_rolls` | 30 s's median rep above 0.75 x 5 s's median rep |
| H2 | The commit wait follows the bytes: at 30 s a writing commit's wait falls and NOPM rises | `sys.commit_wait_spans` (`w3_sync_wait` + `w4_sync` a commit), mean `device_sync` and its p99, NOPM by rep | H1 holds and NOPM's median is within 5 % of 5 s's (the investigator's falsifier, record §10.2), or the commit wait's median is inside 5 s's rep range |
| H3 | The mount after a `kill -9` under C02's load at 30 s and 8 cores is measured and reported, no bar set | wall time from start to accepting, `recovery_*` counters, the log directory's size at the kill | none: a reading for Q3 |
| H4 | 30 s adds no score penalty beyond today's | the archive's score inputs by arm: aborts, CV, rt90 by type, p99.9 of NewOrder and Payment | a new factor, or NewOrder's or Payment's p99.9 above 5 s's highest rep. Delivery's x0.90 is expected in every arm (record §6, package A) and is not this order's |

## 3. Rules

- **R1. Measure only.** No default, setting or code lands; a counter a stage
  needs is a spike on a branch of the run and is not landed.
- **R2. The method is the operator's** (`CLAUDE.md`, "A measurement names
  its method"), asked when S0 opens (Q1). The results file's Stamp carries
  the row **Method**, and no figure is set beside a figure of another
  method; the case reps of `KDS-0015` are cited, not compared.
- **R3. The arms are interleaved** in one set, the 5 s arm included: the
  device's state is an independent variable, so a 5 s figure from another
  day is not the control.
- **R4. The configs are the archive's.** Each arm is a config id of its own
  based on `KDS-0015`, differing in `checkpoint_interval_ms` alone (Q2);
  the binary is `KDS-0015`'s, checked by its sha256; nothing is rebuilt.
- **R5. ASH in every rep's last cell**, as `bench/README.md` requires;
  `sys.commit_wait_spans` and `sys.meta` read after every rep.
- **R6. Durability is not traded silently** `[quiet-wrong]`: every `kill -9`
  mount of S2 is followed by the archive's consistency checks; a failed
  check stops the order.
- **R7. The budget**: 25 minutes a stage and 80 the close (`CLAUDE.md`),
  unless the operator lifts it (Q4). One C02 rep of 120 s + 600 s is about
  13 minutes with the base restore and the gate's rest `[assumed]`; a rep
  that would end past the budget is not started, and the results file
  names what was cut.
- **R8. The host is held** (`mlock measure`), a 60 s watchdog polls the
  run's progress file, and only pids the run started are killed.
- **R9. Landing** is `rule-dev-branch.md`'s: each stage merged into
  `origin/dev`, `main` untouched, no tag from `dev`.

## 4. Items for the operator (WAL-AD-002-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only; (b) through the close | (b) | open |
| Q1 | The method | (a) `DEV-GATED`; (b) `DEV-FIXED` `L100`; (c) `DEV-ASIS` | (a): the question is whether the commit wait follows the real drive's write load; a `null_blk` device with a fixed completion delay holds exactly the variable H2 reads, so (b) cannot refute or support H2 | open |
| Q2 | The arms and their config ids | (a) 5 s, 15 s, 30 s, each a new id based on `KDS-0015`; (b) 5 s and 30 s only | (a) if Q4 lifts the budget, else (b) | open |
| Q3 `[quiet-wrong]` | What a mount may cost at 30 s and 8 cores | (a) no bar: H3 reports and Q5 weighs; (b) the operator's number now | (a), as WAL-AD-001-Q3 | open |
| Q4 | The budget | (a) 25 minutes a stage, the set cut to fit (one rep an arm per stage, three stages); (b) lifted to the set's estimate plus 30 minutes | (b): a C02 rep is 13 minutes, so (a) leaves one rep an arm a stage and no interleaving inside a stage | open; only the operator lifts it |
| Q5 | Whether the default or the cell's setting moves | on S1's figures | the operator's own, after the close; not adoptable by a run | **the default is 15,000 ms** `[operator]`, 2026-12-05, after the close (`raft-marks-2026-12-05.md` §2); the cell's setting not marked |

### Marks (2026-12-05, runner run 1796452121849, auto gate on)

- **Q0 (b)**, through the close: CLA's proposal, adopted under auto gate
  (runner run 1796452121849).
- **Q1 (a) `DEV-GATED`**: CLA's proposal, adopted under auto gate (runner
  run 1796452121849). The gate as run: 90 s idle, then the lone-syncer
  probe (`~/bench-runs/gf/bin/s1_probe.sh`), admitted at 73,332 syncs /
  6 s or more (90 % of the rested 81,480, `CLAUDE.md`), up to six tries
  60 s apart; the harness then restores the base and idles a further 90 s
  (`--idle 90`) before the cell, so the probe's own few MB precede 90 s of
  rest.
- **Q4 (a)**, the budget kept at 25 minutes a stage and 80 the close: not
  CLA's proposal (b). The run's own instructions restate the operator's
  budget of 2026-12-01 as binding, and `CLAUDE.md` says only the operator
  lifts it, so the auto gate does not adopt (b); adopted under auto gate
  (runner run 1796452121849) as the option the operator's standing word
  leaves.
- **Q2 (b)**, two arms, 5 s and 30 s, following Q4 (a) as the proposal
  reads: CLA's proposal, adopted under auto gate (runner run
  1796452121849). The 5 s arm is `KDS-0015` itself, not a new id: the
  archive issues a new config id "when anything that can move a result
  changes" (`db-perf-archive/README.md:18`, at `c59c530`), and for this arm
  nothing does. This departs from R4's "a config id of its own" in letter,
  not in what R4 holds fixed. The 30 s arm is the new `KDS-0016`
  (`checkpoint_interval_ms = 30000`, port 15626, data dir
  `~/bench-runs/dpa/KDS-0016`; nothing else differs; binary sha256
  `27983327...` checked equal to `KDS-0015`'s).
- **Q3 (a)**, no bar on the mount: CLA's proposal, adopted under auto gate
  (runner run 1796452121849). `[quiet-wrong]` stands for R6: the archive's
  consistency checks still gate the stage.
- **Q5** stays the operator's; a run does not adopt it.

### Marks (2026-12-05, runner run 1796454140723, auto gate on)

- **S1's set, cut to Q4 (a)'s 25 minutes**: one interleaved pair, 5 s
  (`KDS-0015`) then 30 s (`KDS-0016`), one rep an arm, each rep
  240 s ramp-up + 240 s window, each preceded by the S0 gate (90 s idle,
  probe >= 73,332), the harness's own `--idle 0`, `--attempts 1`, seed 1
  (driver seed 2) in both arms. CLA's proposal, adopted under auto gate
  (runner run 1796454140723). Basis: at 8 cores and 30 s a core's turn
  comes every 240 s (S0), so a ramp-up shorter than 240 s leaves the 30 s
  arm before its first full rotation and a window shorter than 240 s
  reads part of one; four shorter reps (60 s + 180 s) would read the
  30 s arm's warm-up, which favours it. Cut: the three reps an arm, the
  5, 30 / 30, 5 alternation, and the 120 s + 600 s rep shape. Effect: H1,
  H2 and H4 read one rep an arm, so "median rep" and "rep range" are a
  single rep, and no spread inside an arm is measured on this day; the
  case reps of `KDS-0015` r2 (NOPM 84,435 to 86,714) are cited for the
  spread only, not compared (R2).
- **R5's ASH read**: a sidecar (`rig/ash_sidecar.py`) reads `sys.ash` and
  `sys.checkpoints` when the driver writes `marks/measure_end`, before the
  harness stops the server; the window is the samples within 240 s of the
  newest one. CLA's design, adopted under auto gate (runner run
  1796454140723).

### Q5, CLA's proposal at the close (2026-12-05, runner run 1796455825014) - a proposal only, not adopted

**Proposal** `[design]`: (a) leave `KDS-0015`'s cell setting and the
engine's default at 5,000 ms on this order's figures; (b) set
the default question beside a 3-rep interleaved set of 5 s, 15 s and 30 s
at the scenario's 120 s + 600 s shape (Q4 (b)'s budget), with
`sys.commit_wait_span_histogram` read per rep and one `kill -9` an arm.

- **Basis**: at one rep an arm the 30 s arm gave 0.645 x the device's bytes
  a commit, -16.8 % commit wait and +9.5 % NOPM with no score factor added
  (the CV not readable; `bench/v3.6.12/results-wal-ad-002-s1-v3.6.12.md`
  §7). Its cost is the replay range: a 24.51 s mount at 30 s and eight
  cores (`bench/v3.6.12/results-wal-ad-002-s0-v3.6.12.md` §2a), against an
  unmeasured 5 s mount on the same cell. A default trades the two for every
  cell, and one rep an arm reads no spread, no 15 s point and no sync tail.
- **Trade-off**: (a) leaves +9.5 % NOPM unbanked on C02 until the set
  runs; moving only the cell's setting now would bank it for C02 with a
  mount near 25 s that the operator has set no bar for (Q3).
- Q5 stays the operator's; a run does not adopt it.

### Q5 marked by the operator (2026-12-05, after the close)

- The mark is the Q5 row's (`raft-marks-2026-12-05.md` §2). It is neither
  of CLA's proposals: (a) left 5,000 ms, and (b)'s 3-rep set of 5 s, 15 s
  and 30 s is not run, on the operator's word. 15 s was no arm of this
  order (Q2 (b)).
- R1 ("no default lands") bound this order's stages. The default moved on
  this mark after the close, outside them (§8).

## 5. Stages

Three stages: a small milestone. No tag from `dev` (R9).

| stage | what | gate |
|---|---|---|
| **S0** | The arms: Q1 and Q2 asked; the config ids written in the archive (R4); one 30 s smoke rep (45 s + 210 s) read for the byte counters; one `kill -9` at 30 s under load and the mount timed (H3) | the archive's checks pass after the mount (R6) |
| **S1** | The set: three reps an arm, interleaved (5, 15, 30 / 30, 15, 5 / 5, 15, 30 under Q2 (a)); H1, H2, H4 read | R2, R7 |
| **S2** | The close: `bench/<version>/results-wal-ad-002-s1-<describe>.md`, the version the measured binary's (`v3.6.12`) (Stamp with the Method row; full percentile table with p0 and p25; the waits from ASH; the device's bytes and its sync distribution by arm); the record's §9 item 1 answered; KG-034 restated with the 8-core mount; Q5 proposed | `critics-developer` review of every figure; no suite (no build input moves) |

**Estimate**: S0 30 minutes, S1 nine reps x 13 = 117 minutes, S2 30 minutes
(basis: 120 s + 600 s a rep plus restore and the gate's 90 s rest;
confidence: medium).

## 6. What WAL-AD-002 does not do

- It changes no code and no default (R1).
- It does not read BODY-1, CKPT-2, LOG-1 or REC-1 (record §4.1): each has
  its own order or decision (record §10.1).
- It does not lift Delivery's rt90 penalty: no arm can be a penalty-free
  result (record §10.2, trade-off).
- It does not open a six-area composition; that is the record's own
  continuation.

## 7. What must be met first, and what waits for it

- **The operator opens the order and answers Q1, Q2 and Q4** when S0 opens.
- **The binary and the base for `KDS-0015`** are on disk
  (`~/bench-runs/dpa/bin/kds_server-v3.6.12`, `~/bench-runs/dpa/KDS-0015`).
  Checked by S0.
- **Waits for this order**: the record's package arithmetic for the device
  term (§6, §7 item 1); whether BODY-1 or LOG-1 is worth reopening reads
  H2 first.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-05, not opened

- Written from `c02-engine-levers-2026-12-05.md` §4.1, §10.2 and the
  commit-path ADDENDUM on `c02-milestone-orders` from `5a2715905`,
  documents only.

### WAL-AD-002-S0 - landed 2026-12-05 (runner run 1796452121849, auto gate on)

- [opened] Opened on `wf-wal-ad-002` from `12e4eed3a` under the Marks
  above (Q0 (b), Q1 (a), Q2 (b), Q3 (a), Q4 (a)).
- [implemented] Arms: `KDS-0015` (5 s) and the new `KDS-0016` (30 s),
  written in db-perf-archive. The binary's sha256 was checked equal to
  `KDS-0015`'s.
- [measured] 30 s smoke rep, 45 s + 210 s, `DEV-GATED` (probe 77,717):
  NOPM 93,222, failed 0, checks pass. Per parked commit: 24,771 device B,
  8,160 log B, and a 2,255 µs commit wait. `device_sync` mean 279.1 µs;
  the device was 75.9 % busy
  (`bench/v3.6.12/results-wal-ad-002-s0-v3.6.12.md` §1).
- [error] `sys.meta`'s `wal_image_bytes` and `wal_packed_image_bytes` are
  per core, and the collector's start and end snapshots read cores 1
  and 3. Their window deltas are therefore invalid. H1 reads
  `wal_append_lsn`, `pool_*`, the contention census and the device
  (`rig/arm_read.py`).
- [refuted] A `kill -9` at 115 s of load does not read the 30 s steady
  state. Recovery starts at the fold, the lowest `redo_start` over the
  eight cores, and at 8 cores a core's turn comes every 240 s. That kill
  replayed 3.13 GB, the whole run since the start; mount 12.58 s.
- [measured] H3, the steady state: `kill -9` at 300.2 s of load. The log
  was 6,784 MiB and the replay range 6.98 GB, about 269 s of log; this
  kill fell at the rotation's worst point. Mount 24.51 s (analysis
  9.13 s, redo 14.60 s). The archive's four consistency checks pass
  (R6). Q3 (a) sets no bar.
- [verified] S0's gate holds: the archive's checks pass after both
  mounts.
- Reviews: two `critics-developer` passes over the figures and Marks.
  - Applied: the wait table had double-counted the NULL-core total row,
    and its figures are halved; the replay range and its mechanism, from
    the fold; `pool_*` settled as instance-wide from the source; the Q2
    wording against the archive's README; the log age read from the
    anchors.
  - Rejected: none.
  - Flagged for S1:
    - One full interleaved pair of reps is about 32 min, against
      Q4 (a)'s 25 min a stage.
    - Run `KDS-0015` unpublished.
    - Add an ASH read at each rep's end; the collector has none (R5).
    - The driver's writer transactions (666,857) and the parked commits
      (680,086) differ by 13,229; the window alignment is unverified.
- Suite: not run. No build input moved; the stage changes documents only
  (`bench/`, `instructions/`).
- Budget: 19 min of 25 under `mlock measure`, no wait for the lock.
- Overhead: not measured; this order measures nothing of its own build.

### WAL-AD-002-S1 - landed 2026-12-05 (runner run 1796454140723, auto gate on)

- [opened] On `wf-wal-ad-002` from `cedb59ae6`, the set as the Marks of
  run 1796454140723 cut it. Method `DEV-GATED`, probes 81,146 (before 5 s)
  and 78,438 (before 30 s) against 73,332. Harness `c59c530`, unpublished; binary `v3.6.12`;
  the settings read back as 5000 and 30000. The guard was clean in both reps.
  Raw data, rig and readings are in `bench/v3.6.12/archive/wal-ad-002-s1/`.
- [measured] By arm, 5 s -> 30 s, over the 240 s window. "A commit" is one
  parked commit as `sys.commit_wait_spans` counts it.

  | figure | 5 s | 30 s | 30 s / 5 s |
  |---|---|---|---|
  | NOPM | 83,627 | 91,542 | 1.095 |
  | parked commits | 689,158 | 741,269 | 1.076 |
  | bytes written to the device (`/proc/diskstats`) | 26.55 GB | 18.42 GB | 0.694 |
  | device bytes a commit | 38,527 | 24,856 | **0.645** |
  | log bytes a commit (`wal_append_lsn`) | 11,610 | 8,123 | 0.700 |
  | `pool_fetch_image_bytes` | 3.17 GB | 0.857 GB | 0.271 |
  | `contention_checkpoint_pages_written` | 936,976 | 395,060 | 0.422 |
  | `wal_rolls` | 119 | 90 | 0.756 |
  | commit wait a commit (`w3_sync_wait` + `w4_sync`) | 2,792.2 µs | 2,321.9 µs | **0.832** |
  | `device_sync`: count, mean | 583,362, 322.9 µs | 652,199, 282.0 µs | mean 0.873 |
  | device busy | 79.5 % | 76.9 % | |

- [verified] H1 holds at one rep an arm. Device bytes a commit came to
  0.645 of the 5 s arm's, below the 0.75 refutation line. Over the
  driver's writer transactions instead of the parked commits, the ratio is
  0.637.
- [verified] H2 is not refuted at one rep an arm. With H1 holding, NOPM
  rose 9.5 %, past the 5 % falsifier. The commit wait fell 16.8 %, and the
  5 s arm's single rep is its whole "range". `device_sync`'s p99 is not
  read, and S2 cannot read it from these reps. `collect.json` carries the
  spans' count, total and max only. Neither the collector nor the sidecar
  read `sys.commit_wait_span_histogram`.
- [measured] H4, by arm, 5 s -> 30 s:
  - NewOrder p99.9: 236.8 -> 213.4 ms.
  - Payment p99.9: 363.7 -> 355.1 ms.
  - Aborts: deadlock 9 -> 0, serialization 16 -> 27.
  - Failed: 0 and 0. The driver's `rt90_ok` holds for every type in both
    arms. The four consistency checks pass in both reps.
  - H4's refuter is therefore not met.
  - Not readable: CV (one rep an arm), p0 and p25 (the driver records none).
- [hypothesis] Three readings S2 must state and not weigh as H4:
  - Delivery's response time rose: p50 6.88 -> 18.21 s, p90 21.36 ->
    42.96 s. Delivery is queued, its time includes the queue, and the
    deliveries run fell 26,245 -> 25,276 while NewOrders rose 9.5 %. The
    queue grew through the window in both arms (`delivery_queue_1s`, first
    to last second: 361 -> 3,476 at 5 s, 345 -> 7,317 at 30 s), so a 240 s
    window understates Delivery's time against the 120 s + 600 s shape. It
    is the record's package A and not this order's (§6).
  - Both arms dip at the window's start (`series.tps_1s`): the 5 s arm ran
    22 and 38 tps in seconds 4 and 5, against 1,500 to 5,400 around them,
    about 0.9 % of its transactions; the 30 s arm holds the 4.8 s stall
    below at the same point. Both line up with the collector's start
    snapshot, which reads the sys views when `measure_start` appears.
    Cause unverified; S2 checks it before reading a NOPM difference below
    about 2 %.
  - The 30 s arm's max NewOrder and Payment are 4,578 ms and 4,543 ms,
    against 791 ms and 2,794 ms. Among runs started inside the window, the
    longest checkpoint run was longer in the 30 s arm (3.12 s against
    1.71 s, `sys.checkpoints`); the 5 s arm's 5.52 s run started in the
    ramp-up. The driver's oldest call peaks at 4,826 ms in the window's
    fifth second, so the stall began about 0.8 s before the window opened,
    beside core 7's 0.96 s run that ended 0.1 s before the window. Its
    cause is unverified.
- [measured] ASH (R5), samples in the last 240 s, 5 s -> 30 s. The
  sidecar polls for the `measure_end` mark every 0.5 s, and its read ended
  0.01 to 0.02 s after it saw the mark, so the read came at most about
  0.5 s after the window's end:
  - Total samples: 4,887 -> 4,513.
  - `commit.wal_flush`: 2,286 (46.8 %) -> 2,205 (48.9 %).
  - `app.lock_wait`: 1,668 (34.1 %) -> 1,664 (36.9 %).
  - Session RUNNABLE: 550 -> 572.
  - Background RUNNABLE: 361 -> 56.
  - `sysio.checkpoint`: 9 -> 6; `sysio.wal_write`: 13 -> 6.
  - Checkpoint runs since start: 95 -> 16.
- [hypothesis] The 13,229 gap S0 flagged is not settled. The collector's
  `window_ns` equals the driver's `window` by construction: `collect.rs`
  copies it from the mark files. The engine snapshots are taken after the
  collector sees each mark, within a 20 ms poll plus the snapshot's own
  read time, and that time is not recorded. Their alignment with the
  window is therefore unverified.
  Here the gaps are 8,622 (5 s) and 71 (30 s) parked commits over the
  driver's writer commits. `sys.commit_wait_spans` books every park,
  including a `COMMIT` that wrote nothing (`wait-events.md`,
  `commit.wal_flush`), and Order-Status and Stock-Level run as explicit
  transactions (`oltpc.rs:552`; 59,324 and 64,790 of them). Which parks
  make up the gap is unverified.
- Cut: as the Marks, by R7. Without the 30, 5 half, arm order is
  confounded with the device's history: the 30 s arm always ran 90 s
  after the 5 s arm wrote 26.5 GB (probe 78,438 against 81,146). If
  anything this works against the 30 s arm, so it does not weaken H1 or H2.
- Review: one `critics-developer` pass over every figure and the rig.
  Every table figure reproduced from the raw data.
  - Applied: the checkpoint-stall comparison was inverted (the 5 s arm's
    5.52 s run fell in the ramp-up); the window alignment was downgraded
    from verified to a hypothesis (`window_ns` is copied from the marks);
    the promise of `device_sync`'s p99 for S2 was withdrawn (no histogram
    was read); the sidecar's lag was restated as at most about 0.5 s; an
    R2-breaking comparison with `KDS-0015` r2 was removed; the
    window-start dip, the Delivery queue's growth and the arm-order
    confound were added; the duplicated set and cut text was cut.
  - Rejected: none.
- Budget: 19 min 52 s under `mlock measure` (07:04:15 to 07:24:07 UTC),
  no wait for the lock; about 23 min of 25 for the stage.
- Suite: not run. No build input moved; documents and bench data only.
- Overhead: not measured; this order measures nothing of its own build.

### WAL-AD-002-S2 - landed 2026-12-05 (runner run 1796455825014, auto gate on)

- [measured] The results file
  `bench/v3.6.12/results-wal-ad-002-s1-v3.6.12.md`, from S1's archived raw
  data: Stamp with the Method row (`DEV-GATED`), both arms' percentile
  tables (p0 and p25 not recorded by the driver, stated), the device's
  bytes and sync by arm, ASH by arm, server CPU beside (858.8 -> 842.2 µs
  a transaction), the cut and its effect, four open readings.
- [verified] The window-start dip does not move a figure: with the first
  10 s of the window removed from both arms the transaction ratio is
  1.089, as over the whole window. Its cause is unverified; the
  collector's start snapshot's time is not recorded.
- [refuted] S1's reading of `oldest_us_1s` as one call's age (§8, S1,
  "the stall began about 0.8 s before the window opened"): the driver sums
  every Delivery oldest-order read's time by the second it ended in
  (`harness/oltpc/src/oltpc.rs:868-879` at `c59c530`); the 4,826 ms is 502
  reads of about 9.6 ms. The 30 s arm's max NewOrder and Payment
  (4,578 ms, 4,543 ms) stay unexplained.
- [verified] The record's §9 item 1 answered
  (`c02-engine-levers-2026-12-05.md`): the commit wait follows the device's
  bytes at one rep an arm, -16.8 % (470 µs) at 0.645 x the bytes, about
  midway between the record's 0.10 and 0.85 ms device terms; the sync's
  tail not read.
- KG-034 restated in `docs/inflight/known-gaps.md` with S0's eight-core
  mount (24.51 s, 6.98 GB, about `cores + 1` = 9 intervals at 30 s).
- Q5 proposed (§4), not adopted: the operator's.
- Review: one `critics-developer` pass over every figure; every table
  figure reproduced from the raw data.
  - Applied: `oldest_us_1s` is a per-second sum (above); an R2-breaking
    comparison with `KDS-0015` r2's NOPM range removed; "nearer the high
    end" restated as about midway; 26.55 GB is the 5 s window's bytes, not
    the rep's, and the gap between reps about 96 s; the 59,324 and 64,790
    are both read types' totals; "bound the cycle" cut to "the two largest
    classes"; KG-034's 5 s estimate lowered to low confidence (a sixth in
    seconds of log, a fifth in bytes); "no score factor added" qualified
    by the unreadable CV; Q5's wording "leave at 5,000 ms"; this order's
    status header.
  - Not applied: moving the seconds-10-to-239 row from §1 to §6 (kept as
    the check against the dip); rewording H2's single-rep "range" (already
    quoted as such).
- Suite: not run. No build input moved; documents only (`bench/`,
  `docs/inflight/`, `instructions/`).
- Close measurement (overhead A/B): not executed; this order builds
  nothing, so there is no opening-against-closing build to measure. The
  order's own measurement is S1's set.
- Budget: S2 ran no measurement; the milestone used about 39 min 52 s
  under `mlock measure` (S0 19 min, S1 19 min 52 s) of 80, no lock wait.
- Left for the operator: Q5; whether db-perf-archive's local `4d809bf`
  (`KDS-0016`) is pushed; whether Q4 (b) is lifted for the full set.

### Q5 applied after the close - 2026-12-05 (interactive session, on the operator's word)

- [operator] Q5's mark: the default `checkpoint_interval_ms` is 15,000,
  moved with no measurement (`raft-marks-2026-12-05.md` §2).
- [implemented] On worktree `c02-milestone-orders`, branch
  `wal-ad-002-q5-checkpoint-default-15s`, from `b11d63b7a`:
  `Expeditor::Config::checkpoint_interval_ns` 5 s -> 15 s
  (`include/kds/server/expeditor.hpp`), `kds.conf.sample`, the settings
  rows of `manual/server/server.md` and `docs/spec/client-manual.md`, two
  comments naming the default (`config_file.hpp`,
  `tests/config_file_test.cpp`), `docs/spec/wal.md` §10, KG-034.
- Measurement: not executed, on the operator's word. No rep at 15 s, no
  `kill -9` mount at 15 s, and no overhead A/B of the change.
- Suite: 5,981 of 5,981 passed (3 disabled, 2 skipped), the hook's range
  (`ctest -LE bs-nightly`, `-j4`, Debug) on the build inputs of this
  commit, under `mlock build`, 09:31 to 09:36 UTC; and again, the same
  count, on the merge with `e319e6c54` (BTREE-AB-001-S0's build inputs),
  09:38 to 09:42 UTC. The later merge with `1f04151e4` brought documents
  only.
- Review: one `critics-developer` pass, report only. No test, simulator
  or rig that runs on the default waits on the cadence, and no constant
  derives from it; every figure matched its source.
  - Applied: KG-034's clause on which measurements ran at 5 s (the entry
    also cites interval-0 cells); the 15 s estimate restated as "12 s or
    more" (a mount follows records, and a shorter interval logs more a
    second); the register's `landed` form; `raft-marks` §1's mark kept
    apart from what CLA did; the mark stated once in §4; `wal.md` §10's
    sentence cut to one reading and a citation; eqbench's `kds-up` and a
    restore to a time recorded as moving with the default.
  - Not applied, both older than this change and outside it: "loss
    window" as the name of the interval in `config_file.hpp`,
    `tests/config_file_test.cpp` and `kds.conf.sample` (the log closes
    that gap; the interval sets the replay range) - a build input edited
    after the suite's run would void it; "about `cores` intervals" in the
    manual and the sample against `cores + 1` in `wal.md` §11 and KG-034.
- No tag: nothing is tagged from `dev` (R9).
