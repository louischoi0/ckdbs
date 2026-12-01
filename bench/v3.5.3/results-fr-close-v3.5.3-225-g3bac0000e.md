# FR's close: a statement of a session with no lever set, base against head - the keyed update reads 0.8 to 1.3 % above the base, unattributed; the close stopped on it

| | |
|---|---|
| Measured | 2026-12-01 18:11 to 18:15 (KST), by the host's clock at the first run's start and the last run's end reading |
| Version | head `v3.5.3-225-g3bac0000e` (`wf-fr`, FR-S4's commit, the last that changes engine code; FR-S5 after it adds a script and documents); base `v3.5.3-216-gd0069db8f` (the commit `wf-fr` was cut from: FR's whole engine change is `d0069db8f..3bac0000e`) |
| Binaries | base: `kds_server` built Release from a detached worktree of `d0069db8f` under `/home/ukjin/bench-runs/wf-fr/base-src` (sha256 `7dc30269d4f5...`); head: the worktree's `build-release/kds_server` (sha256 `84462c20b190...`); target `kds_server` only, no counters |
| Driver | `tools/fo_close.py --rounds <r> --n 3000` (FO's close driver): a fresh server per arm and round, pinned to CPUs 0-7, one Python client on the same host, autocommit text statements over a 20,000-row btree; server CPU is every server thread's on-CPU time over a cell divided by its statements (`/proc/<pid>/task/*/schedstat`) |
| Config | the driver's: `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536`, data files on xfs under `/home/ukjin/bench-runs/wf-fr/`, `auth = off` |
| Host load | `/proc/loadavg` 1-minute: 4.28 before run 1, 3.93 after; 2.98 around run 2; 2.92 to 3.15 around run 3; 2.82 to 3.06 around run 4. **The host was shared**; no quiet gate was held |
| Time | four runs of 11 to 35 s each and two Release builds of `kds_server`, inside the stage budget |
| Cut to fit | one core, one client, one rung (`relaxed`); **no waits were collected**: the driver reads no `sys.ash`, so the rule that the last run of a repeated cell keeps its waits (`bench/README.md`) is not met here, and the cells are single-client autocommit statements that wait on no sync; no percentile table - the unit is a round's CPU per statement, not a statement's latency |
| Archive | `bench/v3.5.3/archive/fr-close-v3.5.3-225-g3bac0000e/`: `close.out`, `aa.out`, `ab16.out`, `swap.out` (every round of every run) with each run's load readings, and `proof.out` (FR-S5's 73 checks) |

Units: µs of server CPU per statement. A cell's three figures are the
minimum, median and maximum of its rounds. "Paired" is a round's second-arm
figure over its first-arm figure.

## 1. FR-R8: the three statements, four runs

| run | arms (first / second) | rounds | cell | first arm | second arm | second/first (medians) | median of the paired ratios | second above first |
|---|---|---|---|---|---|---|---|---|
| 1 | base / head | 8 | point read | 6.89 / 7.62 / 7.74 | 7.61 / 7.75 / 7.94 | 1.018 | 1.022 | 7 of 8 |
| 1 | base / head | 8 | keyed update | 7.25 / 7.48 / 7.63 | 7.50 / 7.57 / 7.78 | 1.012 | 1.013 | 7 of 8 |
| 1 | base / head | 8 | single-row insert | 5.87 / 6.01 / 6.15 | 5.92 / 6.02 / 6.13 | 1.002 | 1.006 | 6 of 8 |
| 2 (control) | base / base | 8 | point read | 6.91 / 7.45 / 7.58 | 6.76 / 7.36 / 7.67 | 0.988 | 0.975 | 3 of 8 |
| 2 (control) | base / base | 8 | keyed update | 7.41 / 7.55 / 7.91 | 7.45 / 7.58 / 7.98 | 1.003 | 1.006 | 4 of 8 |
| 2 (control) | base / base | 8 | single-row insert | 5.93 / 6.05 / 6.21 | 5.93 / 6.05 / 6.13 | 1.000 | 0.999 | 4 of 8 |
| 3 | base / head | 16 | point read | 6.98 / 7.51 / 7.82 | 6.95 / 7.59 / 7.83 | 1.010 | 1.010 | 10 of 16 |
| 3 | base / head | 16 | keyed update | 7.33 / 7.46 / 8.21 | 7.47 / 7.55 / 8.10 | 1.013 | 1.013 | 14 of 16 |
| 3 | base / head | 16 | single-row insert | 5.85 / 5.94 / 6.42 | 5.83 / 5.95 / 6.62 | 1.001 | 0.997 | 7 of 16 |
| 4 (swapped) | head / base | 16 | point read | 6.79 / 7.50 / 7.88 | 6.63 / 7.62 / 7.77 | 1.016 | 0.993 | 7 of 16 |
| 4 (swapped) | head / base | 16 | keyed update | 7.37 / 7.55 / 7.82 | 7.34 / 7.49 / 7.88 | 0.992 | 0.995 | 4 of 16 |
| 4 (swapped) | head / base | 16 | single-row insert | 5.78 / 5.97 / 6.02 | 5.86 / 5.98 / 6.31 | 1.002 | 1.012 | 10 of 16 |

**Reading.**

- **The single-row insert: no difference.** Head over base is 1.002, 1.001
  and, swapped, 0.998 by medians; the paired ratios go either way.
- **The point read: no difference readable.** Head over base is 1.018 and
  1.010 with head second and 0.984 with head first; the control's two arms
  of one binary differ by 1.2 % and its rounds span 6.76 to 7.67.
- **The keyed update: the head binary reads 0.8 to 1.3 % above the base,
  about 0.06 to 0.10 µs a statement, in either arm.** Head over base is
  1.012 (run 1), 1.013 (run 3) and 1.008 (run 4, where base over head is
  0.992); the head's figure is the higher in 7 of 8, 14 of 16 and 12 of 16
  rounds - 33 of 40 - where the control's two arms split 4 and 4 at 1.003.
  It is small beside a round's spread (a binary's own rounds span 5 to 12
  %) and consistent in sign, so it is a difference between the two
  binaries, not an arm's position.

## 2. What the difference is not attributed to

`[source-read]` at `3bac0000e`: what FR adds to a statement of a session
with no lever set is in the dispatcher's one authorization check -
`RequiredRole` returns a rank and a capability where it returned a rank,
with one more comparison reached only by `CREATE`, `ALTER`, `DROP` and
`ADVISE`, and `Admits` is the rank's comparison or one bit test
(`include/kds/server/role.hpp`). An `INSERT` and an `UPDATE` leave that
check by the same branch, and the insert shows nothing. Nothing else FR
changed is on an `UPDATE`'s path that is not on an `INSERT`'s: the write's
plan lookup asks `AdminPlans::any_single()`, the one relaxed load it asked
before, and no plan was enabled in any run.

**The server's instruction count does not show added work either**
`[measured]` (`archive/.../instr.py`, `instr.out`; `perf stat -e
instructions:u` over a server's whole life, P-cores, 18:16 (KST)): a load
of 20,000 rows and 20,000 keyed updates is 1.8864, 1.8887 and 1.8892
x 10^9 instructions on the base and 1.8886 and 1.8909 x 10^9 on the head -
about 71,400 an update on either, the means 0.08 % apart (about 80
instructions an update) inside the base's own spread of 0.15 %. **Four of
the twelve counts were partial and are discarded** (three of the no-update
baselines read 53 to 55 x 10^6 where the others read 460 x 10^6, and one
head total read 222 x 10^6), so the baselines are not subtracted and the
figures are totals. It is a weak instrument: two valid head totals.

**So neither the code read nor the instruction count accounts for 0.06 to
0.10 µs: the head does no measurable work the base does not, and the time
differs by about 1 %.** That points at where the code sits in the binary
rather than at what it does - **unverified**. What would check it: the two
binaries' cycles and front-end counters for the cell, and a head build with
only the dispatcher's translation unit laid out as the base's.

## 3. What this means for the close

FR-R8 says a session with no lever set pays nothing. For the insert and
the point read nothing is measured. **For the keyed update a cost of about
1 % is measured, is not explained and is not fixed, so the close's
measurement is not a pass**, and FR's close stopped on it
(`instructions/v3.2.0/workorder-fr-agent-role.md` §8).
