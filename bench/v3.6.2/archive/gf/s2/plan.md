# GF-S2: the one-core pass (H1b) and its reading rules, written before any cell ran

Written on `wf-gf` at `a87902f51` (`v3.6.2-35-ga87902f51`), before `s2_run.sh` was launched.
CLA's, `[design]`. The order is `instructions/v3.2.0/workorder-gf-segment-body-off-the-commits-sync.md`;
H1b is its §5a, "Recorded at GF-S1".

## Binaries (GF-S1's, not rebuilt)

- **A**: `bin-a`, `kds_server` at `8a5b2fb88` (sha256 `51f2df5a...`). `git diff 8a5b2fb88 a87902f51`
  outside `docs/`, `bench/`, `instructions/` is empty, so it is this commit's code.
- **arm**: `bin-s`, the spike branch `gf-s1-spikes` at `36c60e45c` (sha256 `90e5140d...`), with
  `KDS_GE_BODY_POOL_DIR` set: GE-S3's arm, a body by a hard link from a pool made outside the
  cell. Never merged (GF-R9). No other switch of the spike binary is set in this pass.

## The pass (one; 12 cells of about 62 s, each after a probe; a time gate cuts from the end)

Every cell: one core (the server on CPU 0), `group`, eqbench scenario 5, 32 terminals,
8 warehouses, a 30 s window, the harness on CPUs 16 to 23 (`bench/v3.6.2/archive/ge/cell.sh`,
unmodified).

- **Group `c1w`**: `cell.sh`'s mode `wcpu` - the WAL writer's thread moved to CPU 1, a P core of
  its own with no sibling thread (`lscpu`: CPUs 0 to 7 are eight cores), in both arms.
- **Group `c1`**: as built - every thread of the server on CPU 0. The control: it says whether
  the arm's one-core fall appears in this pass at all.

| round | cells, in order |
|---|---|
| 1 | `c1w-a1` A, `c1w-arm1`, `c1-a1` A, `c1-arm1` |
| 2 | `c1w-arm2`, `c1w-a2` A, `c1-arm2`, `c1-a2` A |
| 3 | `c1w-a3` A, `c1w-arm3`, `c1-a3` A, `c1-arm3` |

The order inside a pair alternates by round, so a drift of the device over the pass does not
fall on one arm. A cut by the time gate takes cells from the end of round 3; a round cut in part
is read with the runs it has, and the count of runs an arm is said.

**The device is probed before every cell** (GF-R8; `s1_probe.sh`, the lone syncer for 6 s):
under 33,000 syncs in 6 s the cell waits 75 s and probes again, twice at most; a cell run on a
device that still read slow, or with no time left to wait, is named. GF-S1 probed before each
group only, and its 4-core A/A spread was 91 % of the rate.

Every cell is run with `ash_interval_ms = 100` and keeps its waits; the last run of each arm of
each group is the "last run" of `bench/README.md`'s rule.

## Reading rules

A group's **A/A spread** is (max - min) / min over its A runs' rates in this pass; its **line**
is min(rate A) × (1 - spread). Two or three runs give a weak spread; GF-S1's and GE-S3's runs
of the same shape are quoted beside it and counted in nothing.

- **The control (`c1`)**: the arm's fall **appears** if every arm run of `c1` is under `c1`'s
  line; it **does not appear** if no arm run is; otherwise it is **mixed**.
- **H1b** (at one core the arm's cost is the hand-off: every sync a wake-up of the writer's
  thread on the reactor's one CPU):
  - **Refuted** if every arm run of `c1w` is under `c1w`'s line: with the writer on a CPU of
    its own in both arms the arm is still under A's lowest run by more than the spread (§5a's
    rule, read over every run).
  - **Standing** if the fall appears in `c1` and no arm run of `c1w` is under `c1w`'s line.
  - **Not determined** otherwise: the control's fall does not appear or is mixed (there is no
    fall in this pass for the placement to take away), or `c1w`'s arm runs are on both sides
    of its line. §5a's clause is then still read alone and said beside it, as GF-S1 did.
- **What is set beside the rule and decides nothing**: the writer's thread's timeslices and its
  time on a CPU, the log's syncs and how many were inline, the commit's p50 and p99,
  `app.lock_wait`, `sched.run_queue`, the flushes waited out a commit (KG-511) and the
  server's CPU an operation, each arm in each group. In `c1w` the server's CPU an operation
  counts the writer's thread on CPU 1 with the rest.
- **Voids**: a cell with failed transactions other than scenario 5's own conflicts, a failed
  check, a server that did not return alive, a `c1w` cell whose `wcpu.txt` does not show the
  writer placed, or an arm cell with a body built in its window is named and read apart; it is
  not a run of its arm.
- **What this pass cannot say**: why the arm waits flushes out at 4 and 8 cores (KG-511), and
  anything of `strict`, `relaxed`, 4 or 8 cores; those stay owed (§5a).
