# Work order WAL-AD-002 - the checkpoint cadence read on C02: does the commit wait follow the device's bytes

Status: **WRITTEN 2026-12-05, not opened.** Written by CLA in a Claude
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
| Q5 | Whether the default or the cell's setting moves | on S1's figures | the operator's own, after the close; not adoptable by a run | open |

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
