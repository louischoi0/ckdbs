# FZ close: the cost of the run-queue statistics - base against FZ's change, scenario 5, `group`, 4 cores and 1 core

**Finding.** FZ's statistics in the scheduler's poll path cost **+3.5 µs of
server CPU an operation at 1 core (+1.65 %, 3 of 3 pairs the same sign, the
two arms' ranges disjoint)** and **+2.7 µs at 4 cores (+0.78 %, inside the
arms' own spread)**. Throughput moved by nothing this run can resolve at
1 core (-0.5 %, spread 0.6 %) and by nothing at 4 cores (the 4-core cell's
rate spread is 20 to 30 % of each arm's mean, set by the commit sync, not by CPU). FZ-R1's
claim - no fetch, latch or wait - is not tested by this file; its *cost*
is, and it is a measurable but small per-resume addition.

## Stamp

| | |
|---|---|
| Date and time | 2026-12-02, cells 15:56 to 16:08 (KST) (06:56 to 07:08 UTC); builds 15:41 to 15:42 (KST) |
| Worktree, branch | `wf-fz`, `/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-fz` (not modified; both arms built from `git archive` copies under `~/bench-runs/fz/ab/`) |
| **A (base)** | `142f66a87` = `v3.5.3-308-g142f66a87`, the commit FZ opened from (`origin/dev`); committed 2026-12-02 00:32 -05:00 |
| **B (close)** | `fad71348d` = `v3.5.3-316-gfad71348d`, branch `wf-fz`; committed 01:40 -05:00 |
| Tree | clean (`git status` empty; builds are from `git archive`, so no dirty state exists in either arm) |
| Build-input change | `src/sched/wait_state.cpp` (`WaitOnPollEnter`, `WaitOnRoundBegin`, `RecordPoll`), `src/sched/scheduler.cpp` (`Submit`, `RunReadyTasks`, `poll_one`), `include/kds/sched/{task,wait_state}.hpp`, `include/kds/server/command_dispatcher.hpp`, `src/server/command_dispatcher.cpp`, `src/server/sys_views.cpp` (the `sys` views); 188 lines added, 6 removed (`git diff --stat 142f66a87 fad71348d -- src include`) |
| Binary provenance | A `kds_server` sha256 `c5f8cd3d9dfb57e2...`, source binary mtime 2026-12-02 01:42:08 -05:00; B `3b0838f402dcbedf...`, mtime 01:42:49 -05:00; both newer than both commits. Both arms ran the **copy** in `bin-base/` and `bin-close/`. One `eqbench` for both (`4085d53bfdccba35...`, copied from FZ-S1b's `bin-s1b`; `tools/eqbench` is unchanged between the commits). Full hashes: `archive/fz/close-overhead-v3.5.3-316-gfad71348d/sha256-{base,close}.txt` |
| Build | `Release`, `-DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF`, no other flags, identical for both arms (no frame pointers, unlike `archive/gc/build.sh`); one build of each, so **a code-layout difference between two builds is inside every delta here and cannot be told from the statistics' own cost** |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T` in every cell's `device.txt`), data file and WAL under `~/bench-runs/fz/ab/cells/<cell>/data/`; not tmpfs |
| Server config | `cores` 4 or 1, `durability = group`, `buffer_pool_frames = 262144`, `log_level = warn`; `ash_interval_ms = 100` **only in the last run of each shape** (below), otherwise the default |
| Placement | server on CPUs `0..cores-1` (`taskset`), harness on CPUs 16-23; the host is a P/E hybrid (Intel Core Ultra 7 270K Plus, governor `performance`) |
| Workload | eqbench scenario 5 (`--scenario s5 --seed 1`), 8 warehouses, 32 terminals, warm-up 10 per kind, 30 s mix, `alone` 50; a fresh server and data file per cell. Driver: `archive/fz/close-overhead-v3.5.3-316-gfad71348d/scripts/cell.sh` (`archive/fz/cell.sh` less `fzsample.py`, which reads FZ's own view and is refused by A) |
| Order | 4 cores: A, B, B, A, A\*, B\*; 1 core: A, B, B, A, A\*, B\* (\* = the last run, with ASH) |
| Measure lock | `mlock measure`, **waited for 790 s**, held for 745 s (12 cells); no other session's measurement overlapped. |
| Build lock | `mlock build`, **waited for 0 s**; both builds ran in 84 s together (`build.lock.txt`) |
| Host load | load average at each cell's start 1.56 to 3.50 (`host.txt`); no compiler ran during the cells under the measure lock. `host.txt`'s process list of `c4-a1` shows the measuring shell's own command line, not a build |
| Correctness | every cell: `transactions_failed = 0`, all five scenario-5 consistency checks `ok` (`out.json` `checks`) |
| Time | the measurement, building included and the lock wait excluded: about 22 minutes against the 30 requested |

**Cut**: one repeat count of three a shape (two when ASH's last run is set
aside), no 8-core row, no `strict` or `relaxed` cell, no point-SELECT
micro-shape, no A/A pair, no row-set sweep (rule 9: the statistic is
charged per scheduler resume, not per row, so scenario 5's three table
sizes would not separate anything here; it is not swept). **PostgreSQL's
floor was not measured for this shape.** The baseline is this engine's own
last commit, `142f66a87`.

## Result

Server CPU an operation is `server_cpu_us_per_op` of eqbench's `mix` phase
(the server's process CPU over the timed mix, divided by completed
operations); an operation is one scenario-5 transaction. Rate is
`throughput_ops`.

| shape | arm | runs | server CPU an operation | spread (sd, range) | delta B against A | rate, mean (range) |
|---|---|---|---|---|---|---|
| 1 core, 32 terminals | A `142f66a87` | 3 | 210.1 µs | 1.0 µs, 209.2 to 211.2 | | 2,486 tps (2,474 to 2,502) |
| 1 core, 32 terminals | B `fad71348d` | 3 | 213.6 µs | 0.2 µs, 213.4 to 213.8 | **+3.5 µs, +1.65 %** (pairs +2.1, +1.9, +1.0 %) | 2,474 tps (2,464 to 2,480), -0.5 % |
| 4 cores, 32 terminals | A `142f66a87` | 3 | 348.8 µs | 2.9 µs, 346.7 to 352.0 | | 2,775 tps (2,500 to 3,242) |
| 4 cores, 32 terminals | B `fad71348d` | 3 | 351.5 µs | 2.1 µs, 349.5 to 353.6 | **+2.7 µs, +0.78 %** (pairs +0.5, +1.3, +0.5 %) | 3,066 tps (2,743 to 3,356), +10 % |

Reading it:

- **1 core: a cost above the floor.** The floor from inside the run is A's
  own spread, 2.0 µs end to end over three runs; the delta, 3.5 µs, is 1.7
  times that, and B's three runs (213.4 to 213.8) sit wholly above A's
  (209.2 to 211.2) in an A, B, B, A, A, B order, so a drift that rose
  through the run would not give it. Three runs a side is a small sample:
  it is a cost of about 1 to 2 %, not a value of 1.65 %.
- **4 cores: inside the noise.** The arms' ranges overlap (A's 352.0 is above
  B's 349.5) and the delta is about one standard deviation of A. It is not
  reported as a cost. The same sign at both shapes is what a small real
  cost would give, and what a shared drift would too.
- **Rate is not a finding at 4 cores.** The 4-core rate splits into two bands
  (2,500 to 2,743 tps and 3,098 to 3,356 tps) in both arms, tracking
  `commit.wal_flush` an operation (6.8 to 10.1 ms): the commit's sync binds
  the cell, not CPU. B's higher mean is that split falling B's way (the first
  pair's A and the second pair's B are in the low band). Equal work was not
  attempted; operations completed range 75,013 to 100,720.
- **A per-resume figure, derived.** `sys.wait_stats` counts `sched.run_queue`
  records at 1 core in the ASH runs: 2,007,495 (A, 75,060 operations) and
  2,021,188 (B, 74,966) over the 28 s window, against 69,709 and 70,188
  commits in it: about 29 an operation (28.8; the client's own count over
  its 30 s mix is 28.6), equal in both arms. 3.5 µs over 29 is about
  0.12 µs a record, which is the right size for one clock
  read and four relaxed adds (FZ-R1's description) plus whatever the layout
  contributes; this is a quotient of two measured figures, not a measurement
  of the poll's cost.
- **Frequency is a source of the noise.** `window.json` of the 4-core ASH
  runs reads core frequencies from 0.7 to 5.4 GHz across cores 0-3 at the
  start and end of the window (A's `server_khz` core 0: 983 to 734 MHz; B's
  core 0: 800 to 5,308 MHz), and CPU an operation is CPU time, not cycles.
  The non-ASH cells have no reading. This is the likeliest reason the 4-core
  spread is three times the 1-core one; it was not isolated.

## Every cell

Latency of the `mix` phase, in ms; operations are the mix's completed
transactions; waits are eqbench's `events` over the mix, in µs an operation,
the commit's sync and the lock wait beside the queue's wait (FZ-R4). The
last run of each shape (marked \*) ran with `ash_interval_ms = 100`; its
figures are inside the pairs above and are not separated from them (CPU an
operation of A\* and B\* is inside each arm's range).

| cell | ops | rate | p0 | p25 | p50 | p95 | p99 | server CPU an op | commit.wal_flush an op | sched.run_queue an op | app.lock_wait an op |
|---|---|---|---|---|---|---|---|---|---|---|---|
| c1-a1 | 74,517 | 2,483 tps | 0.45 | 6.59 | 7.80 | 21.64 | 40.95 | 209.2 µs | 9,869 µs | 1,104 µs | 337 µs |
| c1-b1 | 75,094 | 2,480 tps | 0.33 | 6.71 | 7.87 | 21.35 | 52.02 | 213.6 µs | 9,769 µs | 1,131 µs | 351 µs |
| c1-b2 | 73,941 | 2,464 tps | 0.35 | 6.74 | 7.92 | 21.45 | 48.58 | 213.8 µs | 9,877 µs | 1,143 µs | 350 µs |
| c1-a2 | 75,057 | 2,502 tps | 0.60 | 6.63 | 7.80 | 21.44 | 52.62 | 209.9 µs | 9,746 µs | 1,118 µs | 342 µs |
| c1-a3\* | 75,060 | 2,474 tps | 0.58 | 6.64 | 7.84 | 21.18 | 48.15 | 211.2 µs | 9,817 µs | 1,121 µs | 360 µs |
| c1-b3\* | 74,966 | 2,478 tps | 0.56 | 6.67 | 7.89 | 21.58 | 40.32 | 213.4 µs | 9,841 µs | 1,130 µs | 344 µs |
| c4-a1 | 75,013 | 2,500 tps | 0.09 | 1.77 | 4.82 | 26.50 | 109.09 | 347.6 µs | 10,122 µs | 671 µs | 474 µs |
| c4-b1 | 100,720 | 3,356 tps | 0.12 | 1.75 | 3.88 | 20.56 | 53.17 | 349.5 µs | 6,817 µs | 693 µs | 480 µs |
| c4-b2 | 82,321 | 2,743 tps | 0.11 | 1.85 | 4.47 | 24.18 | 97.32 | 351.3 µs | 9,013 µs | 660 µs | 468 µs |
| c4-a2 | 97,300 | 3,242 tps | 0.10 | 1.72 | 3.95 | 20.70 | 62.06 | 346.7 µs | 7,133 µs | 691 µs | 492 µs |
| c4-a3\* | 77,487 | 2,583 tps | 0.10 | 1.91 | 4.79 | 27.26 | 105.50 | 352.0 µs | 9,687 µs | 680 µs | 480 µs |
| c4-b3\* | 92,964 | 3,098 tps | 0.12 | 1.71 | 4.07 | 21.43 | 64.30 | 353.6 µs | 7,553 µs | 702 µs | 491 µs |

`sched.run_queue` an operation is the sum over the operation's resumes of
the wait before each (about 29 of them): 1.1 ms at 1 core and 0.7 ms at 4. It does not differ between the arms outside the
cells' spread (1,104 to 1,143 µs at 1 core, both arms interleaved).

## Waits (last run)

The last run of each shape ran under ASH at 10 Hz (`ash_interval_ms = 100`),
A\* then B\*, over the 30 s mix window (`window.json` in each cell's
archive: `ash`, and the deltas of `sys.wait_stats`). Shares are of the
samples taken; ASH never samples `ON_CPU` (the `cpu.on_cpu` row is RUNNABLE,
`sys-views.md` §6.7) and never `idle.client`. The throughput of the four ASH
cells is inside the spread of their shape's other runs.

| cell | samples | late | commit.wal_flush | cpu.on_cpu (RUNNABLE) | app.lock_wait | sysio.wal_write | sysio.checkpoint | `ash_busy`, dropped |
|---|---|---|---|---|---|---|---|---|
| c1-a3 (A) | 8,913 | 33 | 75.5 % | 19.8 % | 3.3 % | 1.2 % | 0.2 % | 0, 0 |
| c1-b3 (B) | 8,921 | 0 | 76.2 % | 19.6 % | 2.7 % | 1.2 % | 0.3 % | 0, 0 |
| c4-a3 (A) | 8,704 | 0 | 79.4 % | 15.2 % | 4.4 % | 0.9 % | 0.2 % | 0, 0 |
| c4-b3 (B) | 8,658 | 0 | 78.0 % | 16.4 % | 4.7 % | 0.7 % | 0.1 % | 0, 0 |

The wait that binds both shapes is the commit's sync (75 to 79 % of
samples); the run queue appears as RUNNABLE, which is also where the
statistics' own CPU would sit, and ASH cannot separate the two. The
exact figures are in `wait_stats`: `sched.run_queue` at 1 core, 78.8 s over
2,007,495 records in A\* (39.2 µs a record) and 80.0 s over 2,021,188 in
B\* (39.6 µs); at 4 cores 48.9 s over 2,035,667 (A\*) and 61.4 s over
2,497,926 (B\*), the record count following the operations completed (the two 4-core
runs' 28 s windows hold 67,483 and 82,426 commits, about 30 records a
commit in both).

## What it says about the engine

- The statistics are a per-resume charge, and a scenario that resumes
  29 times a transaction pays it 29 times: about 0.12 µs a resume by the
  quotient above, 1.7 % of a 210 µs operation at 1 core. The 4-core shape's
  per-operation CPU is 1.7 times the 1-core one for the same work, so the same 3 µs is a smaller
  share and below what the spread resolves.
- A cost of this size is inside the weights `CLAUDE.md` gives a direction
  rather than a bar (operator, 2026-11-28); nothing here passes or fails
  on it. It is reported so the milestone does not close with the overhead
  unmeasured.
- What this run cannot say: whether the +3.5 µs is the statistics or the two
  builds' layout (one build each, no counter-build of the base with the
  statistics' code present but disabled); whether a shape with fewer
  resumes an operation (a point `SELECT` at one session) pays less in
  proportion; and the cost under `strict` or `relaxed`, where the resume
  count an operation differs.
