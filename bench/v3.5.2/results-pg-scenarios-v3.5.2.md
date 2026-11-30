# The scenario drivers against PostgreSQL 18.7, at v3.5.2

Measured by CLA for the website's two PostgreSQL posts (`web-ckdbs`
`site/src/content/blog/kdbs-vs-postgresql-18.md` and
`kdbs-vs-postgresql-18-statements.md`, re-measured in its commit `c147271`),
which quoted the v3.3.0 run (`bench/v3.3.0/summary-scenarios-v3.3.0-38-ga40882af.md`,
held at `e571ae574`). This file was written in the worktree
`bench-v3.5.2-pg-scenarios`, cut from `origin/main` at `eec5268ae`; the run itself
was made outside the tree, under `$HOME/bench-runs/bench-v3.5.2/`.

## What ran

- **Engine:** v3.5.2, `4af2dd09` (`git describe`: `v3.5.2`), Release, `-DKDS_BUILD_TESTS=OFF`,
  built in a detached worktree of the tag. Every server started from a copy of the
  binary in the run directory, sha256 `776a926dafd45b69d80cf1307f6f26e31194a6f5ad1a3187f2b1686bee9b1979`
  (rule 3; `archive/.../run/binary.sha256`).
- **Drivers:** the Python scenario drivers `tools/scenario{1..4}_*.py` and their twins
  `tools/pg_scenario*.py`, unmodified, taken with `git archive 4af2dd09 tools` (`tools.sha256`).
  Since EF-S1/EF-S2 (v3.5.1) the KDS drivers time the same client work as their twins; per
  phase, what each side's client does is the drivers' own `meta.timed_client` record in every
  JSON summary, and this file does not restate it.
- **PostgreSQL:** 18.7 (Debian 18.7-1.pgdg13+5), the `docker.io/library/postgres:18` image in a
  podman container with host networking, at its defaults (`shared_buffers` 128 MB,
  `synchronous_commit` on, `fsync` on; `run/logs/pg-settings.txt`). 18.6, which the v3.3.0 run
  used, is not installed on this host.
- **Host:** Intel Core Ultra 7 270K Plus, 24 CPUs (`run/host.txt`). Servers pinned to CPUs 0-7
  (the P-cores), drivers to CPUs 8-23.
- **Device (rule 2):** `/dev/mapper/fedora-root`, xfs, for both engines' data
  (`run/device.txt`); never tmpfs.
- **Cells:** the v3.3.0 run's cell set (its `run_all.sh` at `e571ae574`) less five of its parts:
  scenario 3 at cores = 8, the `cd2-s4` cell, the 8-booker `s2-c1-s` cell and the sampled
  `sat-b16`/`sat-b32` cells are not run, and scenario 4 runs three times instead of once. Paired as
  EF-S2 pairs them: three rounds, each KDS cell beside its PostgreSQL twin, the order alternating
  by round; a fresh KDS server and data file per cell, one PostgreSQL container for the run with
  fresh table names per cell. KDS-only cells: 8 bookers (c1-g, c8-g, c8-s), repeatable-read (c1,
  c8) and the c8 booker sweep at 1, 2, 4, 16 and 32 bookers under `group` and `strict` (`run.sh`).
- **Schedule:** 2026-11-30, `run` 04:11:28 to 05:00:16 UTC (48 min 48 s), then two scenario-2
  series run to check a commit stall: `run-s2b` 05:01:31 to 05:04:34 and `run-s2c` 05:04:56 to
  05:05:55.

## Host load (rule 4)

Before each cell a gate waited for no `cc1plus`, `cmake --build`, `ctest` or `kds_tests` process
and at most 8% CPU busy, up to 900 s, and wrote `/proc/loadavg` and that process list to
`logs/<cell>.precheck`. No cell reached the 900 s timeout; the gate held 11 cells for 1,290 s in
all, the longest 240 s. **The gate samples only at a cell's start**: another session built and
tested in this repository from about 04:12 to 04:47 UTC, so overlap inside a cell is not measured,
and the v3.3.0 script's per-cell monitor that re-ran an overlapped cell was not carried over.

| series | cells | exit status | gate hold | 1-min load at cell start |
|---|---|---|---|---|
| `run` | 102 | all 0 | 1,290 s over 11 cells, longest 240 s | 0.41 to 7.96 |
| `run-s2b` | 30 | 27 at 0; the three PostgreSQL `s2-b1` twins failed on a table-name collision (`ERR 42P07`) | 0 s | 0.80 to 1.58 |
| `run-s2c` | 9 | all 0: the six one-booker KDS cells and the three PostgreSQL twins `s2b` lost, re-run | 0 s | 1.01 to 1.23 |

**Five `run` cells started with another session's build or test process already running**, a
process that began after the gate passed: `r1-pg-s3-n1000-all` (`cmake --build` and `cc1plus`),
`r1-pg-s3-n10000-none` (`cmake --build`), `r1-pg-s1s-n252` (`ctest`), `r3-pg-s3-n200-none`
(`ctest`), all PostgreSQL cells, and the KDS cell `r2-s3-n1000-all` (`kds_tests`, at a 1-min load
of 7.96). Each is one of three runs whose median is reported; they were not re-run, and their
spreads below are as measured. A table that rests on one of them is to be read with that in mind.

## How to read the tables

Each cell is the median of its runs; the percentage beside a figure is its spread across the
runs. Rates are queries per second (KDS qps and PG qps); latency columns (p50, p99) are in
microseconds; elapsed columns are seconds. A ratio is KDS over PostgreSQL (rates) or PostgreSQL
time over KDS time, so above 1 means KDS is ahead. A ratio whose cells spread over 20% is not read
(the posts' rule, carried from the v3.3.0 run). Rates are 1e6 / mean latency for scenarios 2 to 4
and the driver's own qps for scenario 1. `analyze.py -v` in the archive rebuilds the results
below from `run/json/` alone, and writes `analysis.md` beside itself: run it from a copy.

## The scenario-2 stall series (`run-s2b`, `run-s2c`)

`analyze.py` does not read them. In the main run some one-booker cells showed a commit p99 near
11 ms against a p50 of 130 µs; the two series repeated those cells to see which engine it
followed. It follows neither: the same tail appears on PostgreSQL (`c1-pg-s2-b1`, p99 10,811 µs)
and comes and goes between rounds on both, so it is read as the host's or the device's.
`iostat-s2b.log` was taken beside `run-s2b`; no script in the archive starts it, and how it was
started is not recorded. The commit phase of each one-booker cell (the PostgreSQL twins write no booking rate, hence 0):

| series | cell | bookings/s | commit p50 µs | commit p99 µs | commit max µs |
|---|---|---|---|---|---|
| run | r1-b1-s2-c1-g | 2,366 | 130.0 | 178.1 | 1,377.8 |
| run | r1-b1-s2-c1-s | 2,378 | 129.4 | 172.1 | 1,599.1 |
| run | r1-pg-s2-b1 | 0 | 133.3 | 172.6 | 6,402.2 |
| run | r1-s2-c1-g | 4,763 | 194.2 | 380.6 | 1,449.5 |
| run | r2-b1-s2-c1-g | 1,687 | 129.8 | 10,947.8 | 12,673.6 |
| run | r2-b1-s2-c1-s | 1,607 | 129.7 | 13,504.9 | 13,875.9 |
| run | r2-pg-s2-b1 | 0 | 133.2 | 266.1 | 24,387.6 |
| run | r2-s2-c1-g | 4,333 | 203.3 | 714.3 | 11,070.5 |
| run | r3-b1-s2-c1-g | 1,716 | 129.9 | 10,776.4 | 11,306.5 |
| run | r3-b1-s2-c1-s | 1,550 | 129.9 | 13,095.9 | 41,394.8 |
| run | r3-pg-s2-b1 | 0 | 132.8 | 1,048.0 | 2,670.6 |
| run | r3-s2-c1-g | 4,593 | 200.4 | 404.6 | 9,353.8 |
| run | rr-s2-c1-g | 2,585 | 207.5 | 11,119.9 | 15,778.2 |
| run-s2b | r1-b1-s2-c1-g | 2,375 | 129.9 | 182.6 | 783.5 |
| run-s2b | r1-b1-s2-c1-s | 2,342 | 129.4 | 214.8 | 3,494.6 |
| run-s2b | r1-s2-c1-g | 2,649 | 206.4 | 11,090.8 | 32,978.8 |
| run-s2b | r2-b1-s2-c1-g | 2,044 | 130.0 | 2,142.8 | 3,287.5 |
| run-s2b | r2-b1-s2-c1-s | 1,717 | 129.6 | 10,878.1 | 11,467.0 |
| run-s2b | r2-s2-c1-g | 2,634 | 201.3 | 13,041.5 | 13,850.9 |
| run-s2b | r3-b1-s2-c1-g | 2,028 | 130.1 | 1,983.2 | 2,372.4 |
| run-s2b | r3-b1-s2-c1-s | 1,697 | 129.9 | 10,798.2 | 11,333.5 |
| run-s2b | r3-s2-c1-g | 3,486 | 203.1 | 2,272.9 | 6,014.7 |
| run-s2b | rr-s2-c1-g | 4,610 | 199.6 | 395.7 | 769.0 |
| run-s2c | c1-b1-s2-c1-g | 2,270 | 129.9 | 520.8 | 4,823.1 |
| run-s2c | c1-b1-s2-c1-s | 2,278 | 129.8 | 420.8 | 4,465.4 |
| run-s2c | c1-pg-s2-b1 | 0 | 134.0 | 10,811.3 | 11,126.0 |
| run-s2c | c2-b1-s2-c1-g | 1,674 | 129.8 | 10,851.9 | 32,930.6 |
| run-s2c | c2-b1-s2-c1-s | 2,362 | 129.5 | 176.4 | 472.0 |
| run-s2c | c2-pg-s2-b1 | 0 | 133.6 | 2,170.5 | 6,343.1 |
| run-s2c | c3-b1-s2-c1-g | 2,309 | 129.7 | 392.3 | 4,148.4 |
| run-s2c | c3-b1-s2-c1-s | 2,398 | 129.1 | 157.9 | 651.4 |
| run-s2c | c3-pg-s2-b1 | 0 | 131.9 | 164.7 | 498.6 |

## Rules this file does not meet

- **EO, "Three engines on one client"** (`bench/README.md`): a number set beside another
  engine's is `tools/eqbench`'s from EO on. These are the Python drivers beside PostgreSQL,
  because the posts they replace quoted the Python drivers' v3.3.0 run and the posts compare
  like with like. The operator asked for this file's merge and push on 2026-11-30 without ruling on this exception
  separately; it stands as an exception stated here, not as a precedent.
- **Units in cells** (`bench/README.md`): the body's cells are bare numbers; the units are
  stated once above ("How to read the tables") rather than in each cell.
- **Server CPU per phase** (`bench/README.md`) is not recorded.
- **The 60 s watchdog and the stage time budget** (`CLAUDE.md`): no watchdog ran, and the main
  run took 48 min 48 s, past the 20-minute stage budget, with no recorded lift.
- **No-delta statement:** this run is set beside no earlier v3.5.x number; its only comparison is
  each KDS cell against its PostgreSQL twin in the same round.

## Archive

`archive/pg-scenarios-v3.5.2/`: `run/`, `run-s2b/`, `run-s2c/` (per-cell JSON summaries, driver
stdout, configs, prechecks, exit codes, timeline, PostgreSQL version, settings and server log), the
three run scripts, `analyze.py`, `tools.sha256`, `describe.txt` and `iostat-s2b.log`. Data files,
the binary copy and the drivers' copy are not kept. The prechecks name another session's
worktree and shell command lines, as `bench/v3.5.1/archive/ef-s0-v3.5.1-6-g72580aa04/` already
does. Each `pg.serverlog` carries `FATAL: role "root" does not exist` lines from `pg_isready`
probes run without `-U`; they are harmless.

# Results (`analyze.py -v`)

## S1 60,480 bars, cores=1 group: s1-c1-g (3 runs) vs pg-s1 (3 runs)

| phase | ops | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | KDS elapsed | PG elapsed |
|---|---|---|---|---|---|---|---|---|---|---|
| load-exchanges | 2 | 1,291.9 (24.4%) | 4,392.3 (10.9%) | 0.29x | 324.5 (31.4%) | 1,305.1 (27.3%) | 167.8 (14.1%) | 287.6 (10.3%) | 0.002 s | 0.000 s |
| load-symbols | 8 | 4,755.3 (45.0%) | 5,852.8 (49.9%) | 0.81x | 206.9 (73.5%) | 349.6 (76.4%) | 149.8 (3.7%) | 246.8 (465.6%) | 0.002 s | 0.001 s |
| load-sessions | 7560 | 55,442.9 (9.4%) | 46,595.0 (7.8%) | 1.19x | 17.4 (0.0%) | 32.7 (119.0%) | 20.7 (1.0%) | 29.4 (110.9%) | 0.136 s | 0.162 s |
| load-bars | 60480 | 51,184.5 (2.7%) | 37,982.6 (3.7%) | 1.35x | 18.2 (0.5%) | 48.0 (25.4%) | 24.5 (1.6%) | 70.8 (41.2%) | 1.182 s | 1.592 s |
| load-stats | 60480 | 52,969.0 (1.8%) | 37,873.7 (9.0%) | 1.40x | 18.2 (0.5%) | 29.0 (14.1%) | 25.5 (1.6%) | 33.9 (255.2%) | 1.142 s | 1.597 s |
| load-models | 8 | 6,731.0 (17.4%) | 5,031.1 (37.9%) | 1.34x | 134.3 (3.1%) | 222.3 (16.1%) | 166.1 (58.4%) | 314.7 (15.7%) | 0.001 s | 0.002 s |
| backtest-read | 360 | 1,265.3 (19.4%) | 755.2 (1.9%) | 1.68x | 781.5 (8.2%) | 1,054.6 (46.9%) | 1,296.3 (2.1%) | 1,668.3 (31.6%) | 0.285 s | 0.477 s |
| result-insert | 2872 | 2,911.8 (120.6%) | 3,073.7 (99.8%) | 0.95x | 143.3 (14.2%) | 10,992.6 (81.9%) | 155.9 (12.1%) | 2,099.6 (496.4%) | 0.986 s | 0.934 s |
| backtest-replay | 360 | 1,363.7 (6.1%) | 746.6 (3.7%) | 1.83x | 733.6 (5.7%) | 766.4 (11.2%) | 1,268.8 (2.1%) | 1,710.6 (13.7%) | 0.264 s | 0.482 s |
| compare-all | 1 | 102.7 (69.4%) | 97.7 (16.4%) | 1.05x | 9,739.1 (58.3%) | 9,739.1 (58.3%) | 10,236.7 (15.0%) | 10,236.7 (15.0%) | 0.010 s | 0.010 s |
| compare-one | 32 | 1,413.9 (4.6%) | 1,412.3 (9.9%) | 1.00x | 726.9 (1.8%) | 803.3 (12.1%) | 729.0 (8.2%) | 890.0 (17.2%) | 0.023 s | 0.023 s |
| read-bar-lookup | 200 | 39,669.9 (22.9%) | 33,006.4 (49.5%) | 1.20x | 24.1 (3.7%) | 34.3 (461.2%) | 24.4 (1.6%) | 220.5 (105.5%) | 0.005 s | 0.006 s |
| read-bar-range | 200 | 1,682.9 (2.8%) | 1,715.6 (2.3%) | 0.98x | 624.5 (2.3%) | 703.1 (13.0%) | 599.8 (0.5%) | 691.1 (19.4%) | 0.119 s | 0.117 s |
| read-symbol-history | 10 | 40.7 (2.5%) | 46.6 (0.9%) | 0.87x | 24,395.4 (2.0%) | 25,988.7 (6.9%) | 21,111.8 (0.2%) | 22,547.6 (5.5%) | 0.246 s | 0.215 s |
| read-day-slice | 200 | 1,377.2 (1.8%) | 775.1 (5.0%) | 1.78x | 697.7 (3.7%) | 1,049.1 (8.0%) | 1,259.6 (7.1%) | 1,649.0 (29.9%) | 0.145 s | 0.258 s |
| read-join-point | 200 | 23,719.0 (19.3%) | 13,286.5 (8.8%) | 1.79x | 40.1 (11.5%) | 50.4 (393.5%) | 64.0 (21.1%) | 309.9 (22.8%) | 0.008 s | 0.015 s |
| read-join-exists | 10 | 483.4 (1.9%) | 228.0 (2.8%) | 2.12x | 1,946.6 (1.5%) | 2,741.7 (8.6%) | 4,287.4 (6.5%) | 4,698.0 (1.4%) | 0.021 s | 0.044 s |
| agg-global | 10 | 564.7 (7.7%) | 427.7 (2.9%) | 1.32x | 1,764.7 (7.9%) | 1,823.0 (10.6%) | 2,311.7 (5.3%) | 2,489.2 (20.3%) | 0.018 s | 0.023 s |
| agg-by-symbol | 10 | 260.7 (3.5%) | 271.9 (0.9%) | 0.96x | 3,847.4 (6.0%) | 3,912.9 (2.9%) | 3,675.0 (2.8%) | 3,778.3 (1.1%) | 0.038 s | 0.037 s |
| agg-by-session | 10 | 76.6 (3.8%) | 79.4 (1.4%) | 0.96x | 11,897.8 (4.7%) | 19,701.6 (2.9%) | 11,853.7 (1.5%) | 18,647.4 (14.9%) | 0.131 s | 0.126 s |
| agg-day-slice | 200 | 1,392.5 (0.9%) | 764.1 (10.1%) | 1.82x | 702.9 (0.7%) | 1,041.1 (4.0%) | 1,252.2 (16.9%) | 1,652.6 (8.0%) | 0.144 s | 0.262 s |
| agg-distinct | 10 | 355.2 (1.6%) | 418.0 (7.7%) | 0.85x | 2,765.4 (1.6%) | 3,033.6 (10.1%) | 2,279.4 (2.8%) | 2,742.3 (9.2%) | 0.028 s | 0.024 s |

sum of common phases: KDS 4.96 s (84.5%) PG 6.51 s (8.7%) ratio(PG/KDS time) 1.31x
load phases: KDS 2.47 s (1.9%) PG 3.40 s (3.7%) ratio 1.37x

| shape | detail | KDS warm | PG warm | ratio | KDS cabin | PG cabin(index) | ratio | KDS warm p50 | PG warm p50 |
|---|---|---|---|---|---|---|---|---|---|
| bar-lookup | pk equality, a btree descent | 28,369.8 (28.2%) | 22,488.8 (94.8%) | 1.26x | - | - | - | 34.5 µs | 32.9 µs |
| bar-range | pk BETWEEN, 200 wide - a Range step | 1,676.9 (2.9%) | 1,705.0 (6.9%) | 0.98x | - | - | - | 621.4 µs | 600.7 µs |
| day-slice | one session's features - a FilterScan | 1,380.2 (3.0%) | 767.5 (2.4%) | 1.80x | 11,388.7 (37.0%) | 7,249.0 (17.5%) | 1.57x | 720.3 µs | 1,271.8 µs |
| symbol-history | one symbol's whole 30 years - a FilterScan | 40.6 (4.4%) | 46.3 (1.7%) | 0.88x | 40.0 (3.2%) | 48.5 (1.0%) | 0.82x | 24,446.7 µs | 21,594.9 µs |
| cross-join | the backtest read - FilterScan + Probe + Probe | 1,376.2 (5.7%) | 754.4 (4.9%) | 1.82x | 9,785.0 (25.1%) | 5,065.8 (6.3%) | 1.93x | 729.6 µs | 1,289.8 µs |
| point-join | bar -> symbol -> exchange, anchored on a pk | 28,829.0 (29.3%) | 16,491.3 (13.0%) | 1.75x | - | - | - | 30.1 µs | 53.8 µs |
| model-join | one model's results joined to its model | 1,467.0 (2.5%) | 1,393.7 (8.0%) | 1.05x | 1,458.5 (2.2%) | 1,451.3 (2.5%) | 1.00x | 711.6 µs | 727.8 µs |

| write batch | KDS rows/s | PG rows/s | ratio |
|---|---|---|---|
| 1 | 2,838 (10.9%) | 5,798 (55.4%) | 0.49x |
| 10 | 18,342 (85.3%) | 27,488 (38.1%) | 0.67x |
| 100 | 37,765 (3.2%) | 47,508 (2.4%) | 0.79x |
| 1000 | 52,962 (6.3%) | 50,797 (26.2%) | 1.04x |

| connections | KDS qps | PG qps | ratio |
|---|---|---|---|
| 1 | 1,344.7 (1.7%) | 715.3 (8.0%) | 1.88x |
| 2 | 1,540.3 (1.8%) | 1,358.5 (2.9%) | 1.13x |
| 4 | 1,531.0 (0.9%) | 2,644.7 (4.5%) | 0.58x |
| 8 | 1,540.4 (1.4%) | 4,889.4 (11.1%) | 0.32x |

verify_problems KDS: [[], [], []] PG: [[], [], []]

## S1 60,480 bars, cores=1 strict: s1-c1-s (3 runs) vs pg-s1 (3 runs)

| phase | ops | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | KDS elapsed | PG elapsed |
|---|---|---|---|---|---|---|---|---|---|---|
| load-exchanges | 2 | 1,237.8 (101.3%) | 4,392.3 (10.9%) | 0.28x | 327.1 (30.1%) | 1,368.6 (63.6%) | 167.8 (14.1%) | 287.6 (10.3%) | 0.002 s | 0.000 s |
| load-symbols | 8 | 4,200.8 (37.9%) | 5,852.8 (49.9%) | 0.72x | 204.5 (68.5%) | 405.6 (56.8%) | 149.8 (3.7%) | 246.8 (465.6%) | 0.002 s | 0.001 s |
| load-sessions | 7560 | 54,957.9 (8.9%) | 46,595.0 (7.8%) | 1.18x | 17.5 (0.6%) | 34.1 (83.0%) | 20.7 (1.0%) | 29.4 (110.9%) | 0.138 s | 0.162 s |
| load-bars | 60480 | 51,651.0 (1.6%) | 37,982.6 (3.7%) | 1.36x | 18.2 (1.1%) | 38.9 (49.1%) | 24.5 (1.6%) | 70.8 (41.2%) | 1.171 s | 1.592 s |
| load-stats | 60480 | 53,247.1 (1.5%) | 37,873.7 (9.0%) | 1.41x | 18.3 (0.5%) | 27.3 (27.8%) | 25.5 (1.6%) | 33.9 (255.2%) | 1.136 s | 1.597 s |
| load-models | 8 | 5,178.2 (54.0%) | 5,031.1 (37.9%) | 1.03x | 135.5 (34.2%) | 248.3 (307.5%) | 166.1 (58.4%) | 314.7 (15.7%) | 0.002 s | 0.002 s |
| backtest-read | 360 | 1,355.4 (4.0%) | 755.2 (1.9%) | 1.79x | 731.7 (2.8%) | 898.2 (31.3%) | 1,296.3 (2.1%) | 1,668.3 (31.6%) | 0.266 s | 0.477 s |
| result-insert | 2872 | 5,304.4 (31.9%) | 3,073.7 (99.8%) | 1.73x | 142.0 (3.7%) | 1,074.9 (78.8%) | 155.9 (12.1%) | 2,099.6 (496.4%) | 0.541 s | 0.934 s |
| backtest-replay | 360 | 1,354.8 (1.1%) | 746.6 (3.7%) | 1.81x | 728.3 (3.0%) | 898.9 (34.5%) | 1,268.8 (2.1%) | 1,710.6 (13.7%) | 0.266 s | 0.482 s |
| compare-all | 1 | 114.0 (45.5%) | 97.7 (16.4%) | 1.17x | 8,770.3 (41.6%) | 8,770.3 (41.6%) | 10,236.7 (15.0%) | 10,236.7 (15.0%) | 0.009 s | 0.010 s |
| compare-one | 32 | 1,422.4 (3.7%) | 1,412.3 (9.9%) | 1.01x | 720.4 (3.1%) | 871.4 (9.9%) | 729.0 (8.2%) | 890.0 (17.2%) | 0.022 s | 0.023 s |
| read-bar-lookup | 200 | 38,395.8 (1.5%) | 33,006.4 (49.5%) | 1.16x | 24.2 (0.4%) | 59.8 (2.8%) | 24.4 (1.6%) | 220.5 (105.5%) | 0.005 s | 0.006 s |
| read-bar-range | 200 | 1,620.0 (3.1%) | 1,715.6 (2.3%) | 0.94x | 644.1 (1.6%) | 756.4 (13.0%) | 599.8 (0.5%) | 691.1 (19.4%) | 0.123 s | 0.117 s |
| read-symbol-history | 10 | 40.6 (3.4%) | 46.6 (0.9%) | 0.87x | 24,536.2 (4.4%) | 25,623.8 (2.3%) | 21,111.8 (0.2%) | 22,547.6 (5.5%) | 0.246 s | 0.215 s |
| read-day-slice | 200 | 1,351.5 (0.6%) | 775.1 (5.0%) | 1.74x | 709.3 (1.6%) | 1,474.2 (45.8%) | 1,259.6 (7.1%) | 1,649.0 (29.9%) | 0.148 s | 0.258 s |
| read-join-point | 200 | 25,577.6 (30.0%) | 13,286.5 (8.8%) | 1.93x | 38.9 (2.3%) | 61.6 (370.6%) | 64.0 (21.1%) | 309.9 (22.8%) | 0.008 s | 0.015 s |
| read-join-exists | 10 | 483.0 (3.9%) | 228.0 (2.8%) | 2.12x | 1,949.3 (3.8%) | 2,636.3 (10.2%) | 4,287.4 (6.5%) | 4,698.0 (1.4%) | 0.021 s | 0.044 s |
| agg-global | 10 | 562.9 (0.8%) | 427.7 (2.9%) | 1.32x | 1,769.2 (1.4%) | 1,815.0 (2.7%) | 2,311.7 (5.3%) | 2,489.2 (20.3%) | 0.018 s | 0.023 s |
| agg-by-symbol | 10 | 276.3 (3.7%) | 271.9 (0.9%) | 1.02x | 3,554.8 (2.6%) | 3,832.9 (2.6%) | 3,675.0 (2.8%) | 3,778.3 (1.1%) | 0.036 s | 0.037 s |
| agg-by-session | 10 | 77.5 (2.6%) | 79.4 (1.4%) | 0.98x | 11,973.1 (2.4%) | 18,974.3 (9.0%) | 11,853.7 (1.5%) | 18,647.4 (14.9%) | 0.129 s | 0.126 s |
| agg-day-slice | 200 | 1,401.9 (7.1%) | 764.1 (10.1%) | 1.83x | 696.9 (3.7%) | 969.2 (20.4%) | 1,252.2 (16.9%) | 1,652.6 (8.0%) | 0.143 s | 0.262 s |
| agg-distinct | 10 | 361.8 (2.7%) | 418.0 (7.7%) | 0.87x | 2,765.3 (2.4%) | 2,842.3 (6.2%) | 2,279.4 (2.8%) | 2,742.3 (9.2%) | 0.028 s | 0.024 s |

sum of common phases: KDS 4.47 s (3.4%) PG 6.51 s (8.7%) ratio(PG/KDS time) 1.46x
load phases: KDS 2.44 s (0.7%) PG 3.40 s (3.7%) ratio 1.39x

| shape | detail | KDS warm | PG warm | ratio | KDS cabin | PG cabin(index) | ratio | KDS warm p50 | PG warm p50 |
|---|---|---|---|---|---|---|---|---|---|
| bar-lookup | pk equality, a btree descent | 34,488.7 (48.2%) | 22,488.8 (94.8%) | 1.53x | - | - | - | 23.9 µs | 32.9 µs |
| bar-range | pk BETWEEN, 200 wide - a Range step | 1,696.4 (9.1%) | 1,705.0 (6.9%) | 0.99x | - | - | - | 610.0 µs | 600.7 µs |
| day-slice | one session's features - a FilterScan | 1,325.4 (6.4%) | 767.5 (2.4%) | 1.73x | 12,180.2 (46.8%) | 7,249.0 (17.5%) | 1.68x | 710.6 µs | 1,271.8 µs |
| symbol-history | one symbol's whole 30 years - a FilterScan | 40.5 (3.2%) | 46.3 (1.7%) | 0.87x | 40.3 (3.2%) | 48.5 (1.0%) | 0.83x | 24,589.4 µs | 21,594.9 µs |
| cross-join | the backtest read - FilterScan + Probe + Probe | 1,359.6 (5.9%) | 754.4 (4.9%) | 1.80x | 12,904.5 (53.9%) | 5,065.8 (6.3%) | 2.55x | 708.2 µs | 1,289.8 µs |
| point-join | bar -> symbol -> exchange, anchored on a pk | 27,784.3 (43.0%) | 16,491.3 (13.0%) | 1.68x | - | - | - | 31.1 µs | 53.8 µs |
| model-join | one model's results joined to its model | 1,488.4 (8.3%) | 1,393.7 (8.0%) | 1.07x | 1,499.9 (7.9%) | 1,451.3 (2.5%) | 1.03x | 701.8 µs | 727.8 µs |

| write batch | KDS rows/s | PG rows/s | ratio |
|---|---|---|---|
| 1 | 5,571 (37.2%) | 5,798 (55.4%) | 0.96x |
| 10 | 28,817 (25.7%) | 27,488 (38.1%) | 1.05x |
| 100 | 48,880 (16.5%) | 47,508 (2.4%) | 1.03x |
| 1000 | 52,724 (9.8%) | 50,797 (26.2%) | 1.04x |

| connections | KDS qps | PG qps | ratio |
|---|---|---|---|
| 1 | 1,331.5 (7.7%) | 715.3 (8.0%) | 1.86x |
| 2 | 1,514.8 (7.2%) | 1,358.5 (2.9%) | 1.12x |
| 4 | 1,526.0 (5.7%) | 2,644.7 (4.5%) | 0.58x |
| 8 | 1,508.7 (8.1%) | 4,889.4 (11.1%) | 0.31x |

verify_problems KDS: [[], [], []] PG: [[], [], []]

## S1 60,480 bars, cores=8 group: s1-c8-g (3 runs) vs pg-s1 (3 runs)

| phase | ops | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | KDS elapsed | PG elapsed |
|---|---|---|---|---|---|---|---|---|---|---|
| load-exchanges | 2 | 1,836.5 (151.6%) | 4,392.3 (10.9%) | 0.42x | 367.1 (107.7%) | 721.9 (119.8%) | 167.8 (14.1%) | 287.6 (10.3%) | 0.001 s | 0.000 s |
| load-symbols | 8 | 4,017.5 (100.9%) | 5,852.8 (49.9%) | 0.69x | 216.1 (62.7%) | 338.9 (163.2%) | 149.8 (3.7%) | 246.8 (465.6%) | 0.002 s | 0.001 s |
| load-sessions | 7560 | 54,593.7 (6.5%) | 46,595.0 (7.8%) | 1.17x | 17.6 (2.3%) | 28.9 (76.5%) | 20.7 (1.0%) | 29.4 (110.9%) | 0.138 s | 0.162 s |
| load-bars | 60480 | 50,325.0 (8.6%) | 37,982.6 (3.7%) | 1.32x | 18.4 (4.9%) | 47.4 (39.7%) | 24.5 (1.6%) | 70.8 (41.2%) | 1.202 s | 1.592 s |
| load-stats | 60480 | 52,520.6 (6.5%) | 37,873.7 (9.0%) | 1.39x | 18.5 (3.8%) | 31.9 (52.0%) | 25.5 (1.6%) | 33.9 (255.2%) | 1.152 s | 1.597 s |
| load-models | 8 | 4,315.6 (16.7%) | 5,031.1 (37.9%) | 0.86x | 187.0 (10.5%) | 397.2 (68.4%) | 166.1 (58.4%) | 314.7 (15.7%) | 0.002 s | 0.002 s |
| backtest-read | 360 | 1,226.8 (15.9%) | 755.2 (1.9%) | 1.62x | 801.9 (12.1%) | 1,171.9 (55.2%) | 1,296.3 (2.1%) | 1,668.3 (31.6%) | 0.293 s | 0.477 s |
| result-insert | 2872 | 5,745.7 (64.8%) | 3,073.7 (99.8%) | 1.87x | 142.9 (12.2%) | 629.9 (1674.1%) | 155.9 (12.1%) | 2,099.6 (496.4%) | 0.500 s | 0.934 s |
| backtest-replay | 360 | 1,344.0 (2.6%) | 746.6 (3.7%) | 1.80x | 754.9 (6.1%) | 844.2 (32.2%) | 1,268.8 (2.1%) | 1,710.6 (13.7%) | 0.268 s | 0.482 s |
| compare-all | 1 | 141.1 (42.5%) | 97.7 (16.4%) | 1.44x | 7,086.1 (68.2%) | 7,086.1 (68.2%) | 10,236.7 (15.0%) | 10,236.7 (15.0%) | 0.007 s | 0.010 s |
| compare-one | 32 | 1,327.2 (6.5%) | 1,412.3 (9.9%) | 0.94x | 762.8 (4.4%) | 908.4 (13.5%) | 729.0 (8.2%) | 890.0 (17.2%) | 0.024 s | 0.023 s |
| read-bar-lookup | 200 | 38,170.0 (10.3%) | 33,006.4 (49.5%) | 1.16x | 24.6 (3.3%) | 46.8 (373.1%) | 24.4 (1.6%) | 220.5 (105.5%) | 0.005 s | 0.006 s |
| read-bar-range | 200 | 1,655.8 (5.4%) | 1,715.6 (2.3%) | 0.97x | 546.7 (17.8%) | 807.6 (0.5%) | 599.8 (0.5%) | 691.1 (19.4%) | 0.121 s | 0.117 s |
| read-symbol-history | 10 | 40.7 (4.7%) | 46.6 (0.9%) | 0.87x | 24,259.9 (3.6%) | 26,112.1 (8.8%) | 21,111.8 (0.2%) | 22,547.6 (5.5%) | 0.246 s | 0.215 s |
| read-day-slice | 200 | 1,331.4 (2.4%) | 775.1 (5.0%) | 1.72x | 721.5 (4.8%) | 1,143.2 (61.5%) | 1,259.6 (7.1%) | 1,649.0 (29.9%) | 0.150 s | 0.258 s |
| read-join-point | 200 | 29,423.3 (43.5%) | 13,286.5 (8.8%) | 2.21x | 28.1 (56.9%) | 52.7 (349.3%) | 64.0 (21.1%) | 309.9 (22.8%) | 0.007 s | 0.015 s |
| read-join-exists | 10 | 469.1 (5.2%) | 228.0 (2.8%) | 2.06x | 2,028.8 (1.2%) | 2,713.6 (29.3%) | 4,287.4 (6.5%) | 4,698.0 (1.4%) | 0.021 s | 0.044 s |
| agg-global | 10 | 554.2 (5.6%) | 427.7 (2.9%) | 1.30x | 1,803.2 (3.6%) | 1,831.6 (10.0%) | 2,311.7 (5.3%) | 2,489.2 (20.3%) | 0.018 s | 0.023 s |
| agg-by-symbol | 10 | 276.9 (8.8%) | 271.9 (0.9%) | 1.02x | 3,615.9 (9.0%) | 3,631.8 (11.3%) | 3,675.0 (2.8%) | 3,778.3 (1.1%) | 0.036 s | 0.037 s |
| agg-by-session | 10 | 75.2 (1.3%) | 79.4 (1.4%) | 0.95x | 12,051.0 (7.7%) | 21,815.6 (25.3%) | 11,853.7 (1.5%) | 18,647.4 (14.9%) | 0.133 s | 0.126 s |
| agg-day-slice | 200 | 1,363.3 (5.1%) | 764.1 (10.1%) | 1.78x | 723.7 (6.0%) | 1,081.3 (12.2%) | 1,252.2 (16.9%) | 1,652.6 (8.0%) | 0.147 s | 0.262 s |
| agg-distinct | 10 | 356.3 (1.1%) | 418.0 (7.7%) | 0.85x | 2,768.9 (0.5%) | 3,009.1 (4.9%) | 2,279.4 (2.8%) | 2,742.3 (9.2%) | 0.028 s | 0.024 s |

sum of common phases: KDS 4.64 s (11.9%) PG 6.51 s (8.7%) ratio(PG/KDS time) 1.40x
load phases: KDS 2.49 s (7.2%) PG 3.40 s (3.7%) ratio 1.37x

| shape | detail | KDS warm | PG warm | ratio | KDS cabin | PG cabin(index) | ratio | KDS warm p50 | PG warm p50 |
|---|---|---|---|---|---|---|---|---|---|
| bar-lookup | pk equality, a btree descent | 41,706.3 (8.9%) | 22,488.8 (94.8%) | 1.85x | - | - | - | 23.9 µs | 32.9 µs |
| bar-range | pk BETWEEN, 200 wide - a Range step | 1,671.5 (11.3%) | 1,705.0 (6.9%) | 0.98x | - | - | - | 627.5 µs | 600.7 µs |
| day-slice | one session's features - a FilterScan | 1,376.8 (6.9%) | 767.5 (2.4%) | 1.79x | 18,222.3 (18.2%) | 7,249.0 (17.5%) | 2.51x | 720.5 µs | 1,271.8 µs |
| symbol-history | one symbol's whole 30 years - a FilterScan | 41.0 (2.0%) | 46.3 (1.7%) | 0.89x | 40.6 (0.2%) | 48.5 (1.0%) | 0.84x | 24,276.8 µs | 21,594.9 µs |
| cross-join | the backtest read - FilterScan + Probe + Probe | 1,319.7 (12.0%) | 754.4 (4.9%) | 1.75x | 8,638.3 (154.8%) | 5,065.8 (6.3%) | 1.71x | 753.2 µs | 1,289.8 µs |
| point-join | bar -> symbol -> exchange, anchored on a pk | 28,285.8 (48.4%) | 16,491.3 (13.0%) | 1.72x | - | - | - | 35.1 µs | 53.8 µs |
| model-join | one model's results joined to its model | 1,363.8 (6.0%) | 1,393.7 (8.0%) | 0.98x | 1,382.5 (2.7%) | 1,451.3 (2.5%) | 0.95x | 761.2 µs | 727.8 µs |

| write batch | KDS rows/s | PG rows/s | ratio |
|---|---|---|---|
| 1 | 4,574 (88.7%) | 5,798 (55.4%) | 0.79x |
| 10 | 25,055 (47.2%) | 27,488 (38.1%) | 0.91x |
| 100 | 47,880 (25.7%) | 47,508 (2.4%) | 1.01x |
| 1000 | 54,619 (12.7%) | 50,797 (26.2%) | 1.08x |

| connections | KDS qps | PG qps | ratio |
|---|---|---|---|
| 1 | 1,322.2 (5.1%) | 715.3 (8.0%) | 1.85x |
| 2 | 2,232.8 (15.3%) | 1,358.5 (2.9%) | 1.64x |
| 4 | 2,968.7 (34.9%) | 2,644.7 (4.5%) | 1.12x |
| 8 | 2,878.7 (19.5%) | 4,889.4 (11.1%) | 0.59x |

verify_problems KDS: [[], [], []] PG: [[], [], []]

## S1 252 bars, cores=1 group: s1s-n252-c1-g (3 runs) vs pg-s1s-n252 (3 runs)

| phase | ops | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | KDS elapsed | PG elapsed |
|---|---|---|---|---|---|---|---|---|---|---|
| load-exchanges | 1 | 2,162.4 (77.8%) | 3,108.9 (23.5%) | 0.70x | 462.5 (170.8%) | 462.5 (170.8%) | 321.7 (29.3%) | 321.7 (29.3%) | 0.000 s | 0.000 s |
| load-symbols | 1 | 5,248.7 (109.5%) | 4,020.0 (8.7%) | 1.31x | 190.5 (476.2%) | 190.5 (476.2%) | 248.8 (8.8%) | 248.8 (8.8%) | 0.000 s | 0.000 s |
| load-sessions | 252 | 51,305.3 (42.8%) | 46,615.1 (12.6%) | 1.10x | 17.7 (64.4%) | 30.8 (60.4%) | 20.7 (1.9%) | 32.0 (187.2%) | 0.005 s | 0.005 s |
| load-bars | 252 | 51,251.8 (0.8%) | 33,662.3 (24.0%) | 1.52x | 18.4 (1.1%) | 36.4 (20.9%) | 24.9 (0.8%) | 280.9 (55.5%) | 0.005 s | 0.007 s |
| load-stats | 252 | 54,181.5 (4.4%) | 37,095.5 (6.8%) | 1.46x | 18.4 (4.9%) | 28.9 (8.0%) | 25.8 (1.6%) | 62.8 (33.9%) | 0.005 s | 0.007 s |
| load-models | 8 | 5,564.3 (63.9%) | 6,077.6 (38.3%) | 0.92x | 146.0 (16.4%) | 320.8 (247.6%) | 153.8 (62.2%) | 222.8 (36.7%) | 0.001 s | 0.001 s |
| backtest-read | 12 | 10,584.5 (31.3%) | 7,506.4 (13.4%) | 1.41x | 48.5 (19.2%) | 397.9 (32.3%) | 111.7 (20.2%) | 293.7 (7.8%) | 0.001 s | 0.002 s |
| result-insert | 88 | 6,914.9 (42.6%) | 3,062.2 (163.5%) | 2.26x | 133.6 (0.7%) | 292.2 (649.3%) | 145.1 (11.2%) | 8,961.9 (120.1%) | 0.013 s | 0.029 s |
| backtest-replay | 12 | 25,573.0 (50.1%) | 9,276.0 (60.7%) | 2.76x | 37.7 (1.9%) | 49.4 (342.1%) | 107.0 (48.5%) | 123.8 (74.2%) | 0.000 s | 0.001 s |
| compare-all | 1 | 3,629.2 (28.8%) | 1,548.4 (162.8%) | 2.34x | 275.5 (38.7%) | 275.5 (38.7%) | 645.8 (121.1%) | 645.8 (121.1%) | 0.000 s | 0.001 s |
| compare-one | 32 | 21,503.1 (24.6%) | 11,181.8 (109.7%) | 1.92x | 45.0 (1.8%) | 75.6 (192.5%) | 87.2 (88.0%) | 135.9 (141.8%) | 0.001 s | 0.003 s |
| read-bar-lookup | 200 | 42,064.1 (10.7%) | 27,083.6 (38.7%) | 1.55x | 23.6 (3.0%) | 25.8 (295.0%) | 28.0 (15.7%) | 65.5 (306.6%) | 0.005 s | 0.007 s |
| read-bar-range | 200 | 1,662.0 (0.1%) | 1,759.5 (6.3%) | 0.94x | 633.3 (0.3%) | 708.4 (7.9%) | 597.2 (5.1%) | 690.1 (9.3%) | 0.120 s | 0.114 s |
| read-symbol-history | 10 | 1,035.7 (5.0%) | 1,161.6 (5.9%) | 0.89x | 954.5 (5.0%) | 1,107.6 (5.8%) | 844.4 (2.6%) | 987.6 (36.0%) | 0.010 s | 0.009 s |
| read-day-slice | 200 | 33,025.8 (6.2%) | 30,848.6 (9.4%) | 1.07x | 27.3 (1.8%) | 153.5 (92.2%) | 28.2 (1.1%) | 171.1 (43.5%) | 0.006 s | 0.006 s |
| read-join-point | 200 | 38,375.7 (1.9%) | 22,080.3 (23.0%) | 1.74x | 25.8 (2.3%) | 29.9 (14.4%) | 44.6 (2.7%) | 71.9 (295.4%) | 0.005 s | 0.009 s |
| read-join-exists | 10 | 38,004.9 (0.9%) | 31,586.6 (2.5%) | 1.20x | 23.7 (1.7%) | 46.1 (1.7%) | 29.8 (0.7%) | 44.6 (3.1%) | 0.000 s | 0.000 s |
| agg-global | 10 | 30,342.7 (1.2%) | 23,273.2 (2.5%) | 1.30x | 30.7 (2.3%) | 51.3 (2.7%) | 33.7 (0.6%) | 124.4 (11.2%) | 0.000 s | 0.000 s |
| agg-by-symbol | 10 | 25,462.1 (0.7%) | 24,006.1 (1.0%) | 1.06x | 37.8 (0.5%) | 51.5 (2.1%) | 40.3 (2.0%) | 49.9 (2.0%) | 0.000 s | 0.000 s |
| agg-by-session | 10 | 3,332.6 (1.1%) | 2,294.5 (17.4%) | 1.45x | 296.2 (0.7%) | 323.1 (5.0%) | 465.5 (31.7%) | 507.8 (4.9%) | 0.003 s | 0.004 s |
| agg-day-slice | 200 | 36,743.2 (7.1%) | 32,120.3 (50.1%) | 1.14x | 25.4 (1.2%) | 37.3 (26.3%) | 29.3 (1.7%) | 70.7 (428.9%) | 0.005 s | 0.006 s |
| agg-distinct | 10 | 29,792.4 (1.8%) | 30,397.1 (1.6%) | 0.98x | 32.1 (3.1%) | 41.5 (8.0%) | 29.9 (1.7%) | 56.6 (12.2%) | 0.000 s | 0.000 s |

sum of common phases: KDS 0.19 s (5.2%) PG 0.21 s (26.7%) ratio(PG/KDS time) 1.13x
load phases: KDS 0.02 s (20.0%) PG 0.02 s (6.2%) ratio 1.24x

| shape | detail | KDS warm | PG warm | ratio | KDS cabin | PG cabin(index) | ratio | KDS warm p50 | PG warm p50 |
|---|---|---|---|---|---|---|---|---|---|
| bar-lookup | pk equality, a btree descent | 42,677.5 (1.1%) | 36,579.1 (1.0%) | 1.17x | - | - | - | 23.3 µs | 27.4 µs |
| bar-range | pk BETWEEN, 200 wide - a Range step | 1,663.9 (3.9%) | 1,685.0 (3.2%) | 0.99x | - | - | - | 629.9 µs | 608.4 µs |
| day-slice | one session's features - a FilterScan | 35,878.5 (5.8%) | 35,927.6 (3.7%) | 1.00x | 40,838.8 (3.9%) | 32,765.1 (3.7%) | 1.25x | 27.0 µs | 27.9 µs |
| symbol-history | one symbol's whole 30 years - a FilterScan | 1,114.1 (4.9%) | 1,195.3 (0.5%) | 0.93x | 1,066.6 (2.6%) | 1,208.9 (2.4%) | 0.88x | 911.5 µs | 839.2 µs |
| cross-join | the backtest read - FilterScan + Probe + Probe | 27,742.5 (4.2%) | 14,630.3 (1.8%) | 1.90x | 29,850.0 (2.0%) | 13,960.3 (1.5%) | 2.14x | 35.9 µs | 68.0 µs |
| point-join | bar -> symbol -> exchange, anchored on a pk | 38,947.4 (2.1%) | 22,000.2 (3.2%) | 1.77x | - | - | - | 25.6 µs | 45.3 µs |
| model-join | one model's results joined to its model | 22,638.0 (2.6%) | 20,127.7 (3.7%) | 1.12x | 23,114.1 (4.3%) | 20,896.0 (39.8%) | 1.11x | 43.7 µs | 49.5 µs |

| write batch | KDS rows/s | PG rows/s | ratio |
|---|---|---|---|
| 1 | 5,897 (48.0%) | 5,798 (82.5%) | 1.02x |
| 10 | 30,390 (38.7%) | 26,820 (84.9%) | 1.13x |
| 100 | 48,166 (15.5%) | 40,020 (71.2%) | 1.20x |
| 1000 | 53,645 (7.8%) | 50,219 (12.7%) | 1.07x |

| connections | KDS qps | PG qps | ratio |
|---|---|---|---|
| 1 | 22,897.3 (4.9%) | 12,524.4 (6.3%) | 1.83x |
| 2 | 40,176.1 (13.4%) | 17,491.7 (32.0%) | 2.30x |
| 4 | 45,716.1 (23.0%) | 21,733.8 (15.4%) | 2.10x |
| 8 | 38,769.4 (4.9%) | 31,699.8 (55.4%) | 1.22x |

verify_problems KDS: [[], [], []] PG: [[], [], []]

## S1 1008 bars, cores=1 group: s1s-n1008-c1-g (3 runs) vs pg-s1s-n1008 (3 runs)

| phase | ops | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | KDS elapsed | PG elapsed |
|---|---|---|---|---|---|---|---|---|---|---|
| load-exchanges | 2 | 5,207.7 (56.2%) | 4,080.8 (13.3%) | 1.28x | 140.6 (79.7%) | 244.2 (144.9%) | 186.0 (15.4%) | 304.1 (10.9%) | 0.000 s | 0.000 s |
| load-symbols | 4 | 4,155.5 (110.8%) | 6,042.1 (8.5%) | 0.69x | 227.4 (60.4%) | 340.7 (3231.0%) | 145.2 (2.5%) | 215.9 (13.2%) | 0.001 s | 0.001 s |
| load-sessions | 252 | 52,305.7 (42.5%) | 47,830.5 (12.2%) | 1.09x | 17.6 (25.6%) | 56.6 (53.2%) | 20.5 (1.0%) | 29.9 (168.2%) | 0.005 s | 0.005 s |
| load-bars | 1008 | 43,196.3 (15.5%) | 34,157.8 (7.2%) | 1.26x | 18.7 (2.7%) | 189.1 (96.6%) | 24.8 (0.0%) | 204.6 (23.6%) | 0.023 s | 0.030 s |
| load-stats | 1008 | 53,290.7 (2.2%) | 38,005.8 (2.5%) | 1.40x | 18.6 (2.2%) | 27.1 (1.1%) | 25.8 (0.8%) | 35.4 (22.0%) | 0.019 s | 0.027 s |
| load-models | 8 | 7,340.0 (91.7%) | 6,257.1 (18.8%) | 1.17x | 134.0 (9.3%) | 150.1 (7133.4%) | 144.2 (7.9%) | 273.2 (26.2%) | 0.001 s | 0.001 s |
| backtest-read | 12 | 9,607.2 (36.9%) | 6,055.9 (4.7%) | 1.59x | 72.9 (24.0%) | 308.5 (38.8%) | 147.0 (1.5%) | 346.2 (8.3%) | 0.001 s | 0.002 s |
| result-insert | 88 | 3,758.1 (128.7%) | 6,770.8 (69.3%) | 0.56x | 135.2 (3.4%) | 3,144.4 (335.1%) | 140.0 (1.7%) | 207.8 (6451.6%) | 0.023 s | 0.013 s |
| backtest-replay | 12 | 16,704.6 (32.1%) | 8,339.6 (18.6%) | 2.00x | 57.7 (49.7%) | 72.8 (37.8%) | 117.3 (22.4%) | 141.2 (25.8%) | 0.001 s | 0.001 s |
| compare-all | 1 | 3,512.9 (33.7%) | 3,774.6 (49.4%) | 0.93x | 284.7 (38.7%) | 284.7 (38.7%) | 264.9 (94.9%) | 264.9 (94.9%) | 0.000 s | 0.000 s |
| compare-one | 32 | 19,831.5 (24.9%) | 19,295.8 (40.3%) | 1.03x | 49.0 (26.9%) | 79.3 (29.4%) | 50.5 (66.5%) | 81.7 (58.1%) | 0.002 s | 0.002 s |
| read-bar-lookup | 200 | 38,852.4 (14.7%) | 35,130.9 (24.8%) | 1.11x | 24.6 (23.2%) | 33.5 (67.2%) | 23.9 (13.0%) | 40.5 (346.4%) | 0.005 s | 0.006 s |
| read-bar-range | 200 | 1,706.9 (6.8%) | 1,706.5 (0.7%) | 1.00x | 613.8 (6.6%) | 693.9 (11.9%) | 608.6 (1.4%) | 682.8 (1.9%) | 0.117 s | 0.117 s |
| read-symbol-history | 10 | 1,116.7 (11.6%) | 1,215.5 (4.6%) | 0.92x | 881.9 (15.0%) | 992.5 (10.9%) | 840.1 (1.6%) | 894.6 (1.3%) | 0.009 s | 0.008 s |
| read-day-slice | 200 | 20,267.3 (5.0%) | 17,294.7 (17.3%) | 1.17x | 44.8 (2.0%) | 223.6 (45.4%) | 50.9 (0.6%) | 269.9 (79.1%) | 0.010 s | 0.012 s |
| read-join-point | 200 | 37,300.3 (11.5%) | 20,183.2 (1.4%) | 1.85x | 26.4 (1.9%) | 28.7 (624.0%) | 48.5 (1.6%) | 60.8 (14.1%) | 0.005 s | 0.010 s |
| read-join-exists | 10 | 17,116.8 (1.4%) | 14,517.6 (0.6%) | 1.18x | 56.0 (2.0%) | 81.4 (3.7%) | 66.9 (1.2%) | 81.0 (1.5%) | 0.001 s | 0.001 s |
| agg-global | 10 | 18,270.0 (0.9%) | 15,001.2 (1.4%) | 1.22x | 52.4 (0.4%) | 73.3 (1.6%) | 57.5 (1.0%) | 143.2 (4.5%) | 0.001 s | 0.001 s |
| agg-by-symbol | 10 | 11,301.2 (35.4%) | 11,480.0 (1.7%) | 0.98x | 86.7 (0.5%) | 100.9 (199.9%) | 84.7 (2.0%) | 98.5 (4.1%) | 0.001 s | 0.001 s |
| agg-by-session | 10 | 2,977.8 (8.6%) | 2,341.5 (14.6%) | 1.27x | 333.3 (3.3%) | 365.4 (41.8%) | 392.4 (37.0%) | 612.3 (7.2%) | 0.003 s | 0.004 s |
| agg-day-slice | 200 | 26,471.0 (20.9%) | 20,009.3 (1.2%) | 1.32x | 37.4 (0.3%) | 56.0 (380.0%) | 47.9 (0.4%) | 88.2 (4.6%) | 0.008 s | 0.010 s |
| agg-distinct | 10 | 14,853.5 (2.6%) | 17,357.4 (2.0%) | 0.86x | 66.1 (2.6%) | 75.1 (5.9%) | 54.7 (0.9%) | 77.8 (13.0%) | 0.001 s | 0.001 s |

sum of common phases: KDS 0.25 s (17.0%) PG 0.25 s (11.1%) ratio(PG/KDS time) 1.01x
load phases: KDS 0.05 s (44.2%) PG 0.06 s (5.1%) ratio 1.26x

| shape | detail | KDS warm | PG warm | ratio | KDS cabin | PG cabin(index) | ratio | KDS warm p50 | PG warm p50 |
|---|---|---|---|---|---|---|---|---|---|
| bar-lookup | pk equality, a btree descent | 41,920.2 (3.6%) | 42,044.8 (0.8%) | 1.00x | - | - | - | 23.7 µs | 23.7 µs |
| bar-range | pk BETWEEN, 200 wide - a Range step | 1,694.7 (2.6%) | 1,707.7 (7.0%) | 0.99x | - | - | - | 619.8 µs | 612.9 µs |
| day-slice | one session's features - a FilterScan | 22,284.5 (1.8%) | 19,703.4 (2.2%) | 1.13x | 28,616.7 (8.9%) | 27,596.8 (1.4%) | 1.04x | 44.5 µs | 50.5 µs |
| symbol-history | one symbol's whole 30 years - a FilterScan | 1,073.5 (1.9%) | 1,206.5 (3.0%) | 0.89x | 1,056.2 (1.9%) | 1,213.8 (2.3%) | 0.87x | 937.2 µs | 830.3 µs |
| cross-join | the backtest read - FilterScan + Probe + Probe | 18,828.4 (1.0%) | 8,979.1 (2.5%) | 2.10x | 23,513.8 (21.9%) | 10,051.9 (1.2%) | 2.34x | 52.7 µs | 111.1 µs |
| point-join | bar -> symbol -> exchange, anchored on a pk | 38,165.9 (1.5%) | 20,863.4 (2.7%) | 1.83x | - | - | - | 26.1 µs | 47.9 µs |
| model-join | one model's results joined to its model | 22,605.9 (10.1%) | 20,155.4 (2.2%) | 1.12x | 22,818.8 (1.0%) | 20,717.7 (2.3%) | 1.10x | 43.9 µs | 49.3 µs |

| write batch | KDS rows/s | PG rows/s | ratio |
|---|---|---|---|
| 1 | 3,311 (98.0%) | 5,960 (61.9%) | 0.56x |
| 10 | 28,074 (34.6%) | 28,658 (39.7%) | 0.98x |
| 100 | 45,324 (25.9%) | 48,238 (2.9%) | 0.94x |
| 1000 | 52,890 (9.4%) | 50,170 (7.0%) | 1.05x |

| connections | KDS qps | PG qps | ratio |
|---|---|---|---|
| 1 | 16,529.1 (15.7%) | 7,880.4 (15.2%) | 2.10x |
| 2 | 30,404.7 (3.6%) | 12,298.1 (17.2%) | 2.47x |
| 4 | 30,309.0 (8.1%) | 14,960.8 (43.4%) | 2.03x |
| 8 | 27,144.5 (10.6%) | 17,073.5 (35.8%) | 1.59x |

verify_problems KDS: [[], [], []] PG: [[], [], []]

## S1 10080 bars, cores=1 group: s1s-n10080-c1-g (3 runs) vs pg-s1s-n10080 (3 runs)

| phase | ops | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | KDS elapsed | PG elapsed |
|---|---|---|---|---|---|---|---|---|---|---|
| load-exchanges | 2 | 2,177.6 (141.9%) | 3,113.8 (116.7%) | 0.70x | 233.7 (83.1%) | 584.4 (77.3%) | 260.8 (44.9%) | 381.5 (2761.2%) | 0.001 s | 0.001 s |
| load-symbols | 8 | 3,986.1 (94.4%) | 4,071.4 (61.2%) | 0.98x | 213.4 (52.3%) | 373.5 (71.2%) | 171.1 (39.3%) | 328.8 (155.8%) | 0.002 s | 0.002 s |
| load-sessions | 1260 | 47,989.9 (9.7%) | 45,278.1 (8.4%) | 1.06x | 17.6 (0.6%) | 48.3 (43.3%) | 20.7 (1.4%) | 51.4 (232.3%) | 0.026 s | 0.028 s |
| load-bars | 10080 | 46,109.9 (13.6%) | 34,547.9 (10.4%) | 1.33x | 18.3 (1.6%) | 39.3 (31.0%) | 24.8 (2.4%) | 77.9 (24.1%) | 0.219 s | 0.292 s |
| load-stats | 10080 | 53,373.4 (0.9%) | 37,832.3 (4.6%) | 1.41x | 18.3 (1.1%) | 26.5 (1.1%) | 25.6 (2.3%) | 32.0 (23.1%) | 0.189 s | 0.266 s |
| load-models | 8 | 5,398.3 (36.3%) | 4,094.3 (106.6%) | 1.32x | 156.1 (41.9%) | 280.2 (46.3%) | 168.9 (61.0%) | 310.2 (3340.7%) | 0.001 s | 0.002 s |
| backtest-read | 60 | 5,166.9 (2.3%) | 3,029.5 (17.1%) | 1.71x | 181.8 (5.8%) | 473.6 (24.7%) | 322.3 (16.5%) | 586.2 (16.2%) | 0.012 s | 0.020 s |
| result-insert | 472 | 6,530.2 (7.3%) | 5,328.2 (72.5%) | 1.23x | 139.8 (4.8%) | 318.2 (63.3%) | 145.6 (12.5%) | 1,053.0 (999.3%) | 0.072 s | 0.089 s |
| backtest-replay | 60 | 6,125.3 (4.1%) | 3,448.7 (17.3%) | 1.78x | 162.6 (2.8%) | 175.4 (49.3%) | 286.9 (9.0%) | 367.3 (99.8%) | 0.010 s | 0.017 s |
| compare-all | 1 | 911.2 (4.7%) | 866.4 (13.4%) | 1.05x | 1,097.4 (4.8%) | 1,097.4 (4.8%) | 1,154.1 (13.8%) | 1,154.1 (13.8%) | 0.001 s | 0.001 s |
| compare-one | 32 | 8,084.2 (2.9%) | 5,465.5 (44.5%) | 1.48x | 119.8 (2.3%) | 164.1 (28.1%) | 147.9 (17.8%) | 337.5 (50.8%) | 0.004 s | 0.006 s |
| read-bar-lookup | 200 | 41,593.4 (2.2%) | 41,030.5 (1.5%) | 1.01x | 23.8 (1.7%) | 25.8 (13.6%) | 24.2 (1.7%) | 26.7 (4.1%) | 0.005 s | 0.005 s |
| read-bar-range | 200 | 1,660.8 (1.6%) | 1,679.6 (3.3%) | 0.99x | 627.4 (9.0%) | 727.7 (12.9%) | 611.7 (2.1%) | 689.5 (10.5%) | 0.120 s | 0.119 s |
| read-symbol-history | 10 | 235.5 (2.9%) | 272.6 (0.9%) | 0.86x | 4,218.9 (4.1%) | 4,367.6 (4.2%) | 3,654.8 (1.2%) | 3,793.8 (2.7%) | 0.042 s | 0.037 s |
| read-day-slice | 200 | 5,608.9 (10.3%) | 3,980.6 (18.2%) | 1.41x | 150.9 (0.4%) | 461.6 (13.4%) | 226.0 (5.0%) | 528.1 (8.7%) | 0.036 s | 0.050 s |
| read-join-point | 200 | 36,964.6 (0.5%) | 19,946.9 (2.6%) | 1.85x | 26.7 (1.5%) | 30.8 (19.8%) | 49.1 (1.4%) | 74.1 (17.5%) | 0.005 s | 0.010 s |
| read-join-exists | 10 | 2,805.1 (2.5%) | 1,411.2 (0.8%) | 1.99x | 343.9 (2.4%) | 437.2 (2.4%) | 704.8 (2.4%) | 752.6 (2.7%) | 0.004 s | 0.007 s |
| agg-global | 10 | 3,232.3 (2.2%) | 2,820.5 (1.6%) | 1.15x | 303.9 (2.3%) | 343.5 (3.0%) | 345.9 (2.0%) | 439.7 (1.9%) | 0.003 s | 0.004 s |
| agg-by-symbol | 10 | 1,645.6 (1.3%) | 1,730.3 (0.9%) | 0.95x | 599.0 (2.0%) | 626.6 (6.7%) | 571.4 (1.6%) | 620.7 (5.8%) | 0.006 s | 0.006 s |
| agg-by-session | 10 | 454.7 (5.8%) | 443.9 (3.8%) | 1.02x | 1,981.5 (7.8%) | 3,844.1 (0.9%) | 2,264.4 (4.6%) | 2,503.7 (8.6%) | 0.022 s | 0.023 s |
| agg-day-slice | 200 | 7,321.9 (1.9%) | 4,581.4 (23.4%) | 1.60x | 133.9 (1.0%) | 170.5 (64.9%) | 214.5 (8.6%) | 276.4 (98.8%) | 0.027 s | 0.044 s |
| agg-distinct | 10 | 2,108.0 (1.8%) | 2,816.4 (6.2%) | 0.75x | 475.2 (2.3%) | 490.1 (0.9%) | 350.7 (4.2%) | 383.7 (18.5%) | 0.005 s | 0.004 s |

sum of common phases: KDS 0.81 s (3.9%) PG 1.05 s (12.2%) ratio(PG/KDS time) 1.29x
load phases: KDS 0.44 s (6.8%) PG 0.60 s (2.8%) ratio 1.37x

| shape | detail | KDS warm | PG warm | ratio | KDS cabin | PG cabin(index) | ratio | KDS warm p50 | PG warm p50 |
|---|---|---|---|---|---|---|---|---|---|
| bar-lookup | pk equality, a btree descent | 42,151.2 (0.7%) | 37,146.0 (28.5%) | 1.13x | - | - | - | 23.4 µs | 27.0 µs |
| bar-range | pk BETWEEN, 200 wide - a Range step | 1,734.5 (2.2%) | 1,701.1 (11.9%) | 1.02x | - | - | - | 579.5 µs | 609.1 µs |
| day-slice | one session's features - a FilterScan | 6,545.0 (2.5%) | 4,058.2 (11.4%) | 1.61x | 20,962.7 (7.9%) | 15,976.5 (87.6%) | 1.31x | 148.9 µs | 222.3 µs |
| symbol-history | one symbol's whole 30 years - a FilterScan | 235.2 (1.4%) | 270.9 (0.7%) | 0.87x | 229.7 (2.4%) | 271.0 (2.7%) | 0.85x | 4,251.9 µs | 3,689.2 µs |
| cross-join | the backtest read - FilterScan + Probe + Probe | 6,120.8 (3.3%) | 3,659.4 (0.4%) | 1.67x | 17,359.1 (24.9%) | 8,110.8 (62.5%) | 2.14x | 161.8 µs | 271.8 µs |
| point-join | bar -> symbol -> exchange, anchored on a pk | 37,854.2 (12.1%) | 20,131.3 (10.0%) | 1.88x | - | - | - | 26.3 µs | 49.4 µs |
| model-join | one model's results joined to its model | 7,805.7 (10.6%) | 7,606.8 (8.9%) | 1.03x | 8,398.1 (1.8%) | 7,433.3 (35.8%) | 1.13x | 119.9 µs | 125.3 µs |

| write batch | KDS rows/s | PG rows/s | ratio |
|---|---|---|---|
| 1 | 5,994 (53.8%) | 5,927 (61.0%) | 1.01x |
| 10 | 30,378 (35.8%) | 29,165 (78.4%) | 1.04x |
| 100 | 49,685 (26.7%) | 47,269 (11.4%) | 1.05x |
| 1000 | 54,037 (5.1%) | 50,289 (3.7%) | 1.07x |

| connections | KDS qps | PG qps | ratio |
|---|---|---|---|
| 1 | 5,991.5 (3.3%) | 3,353.5 (10.3%) | 1.79x |
| 2 | 7,728.9 (3.9%) | 5,538.9 (3.6%) | 1.40x |
| 4 | 7,733.9 (2.9%) | 7,662.0 (54.5%) | 1.01x |
| 8 | 7,848.4 (1.7%) | 10,535.0 (53.3%) | 0.74x |

verify_problems KDS: [[], [], []] PG: [[], [], []]

## S2 one booker

| cell | runs | tps | ratio | reads/attempt | writes/attempt | commit/attempt | booking mean | commit mean | commit p50 | commit p99 | verify failures | rejected % |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| b1-s2-c1-g | 3 | 1,513.1 (39.6%) | 0.78x | 116.0 (7.1%) | 146.6 (2.7%) | 266.8 (58.4%) | 566.1 (30.0%) | 302.5 (58.4%) | 129.9 (0.2%) | 10,776.4 (99.9%) | [0, 0, 0] | [11.8, 11.8, 11.8] |
| b1-s2-c1-s | 3 | 1,417.3 (51.5%) | 0.73x | 117.7 (10.8%) | 146.9 (5.8%) | 303.6 (65.4%) | 605.9 (37.0%) | 344.3 (65.4%) | 129.7 (0.4%) | 13,095.9 (101.8%) | [0, 0, 0] | [11.8, 11.8, 11.8] |
| pg-s2-b1 | 3 | 1,933.4 (16.3%) | 1.00x | 109.9 (6.1%) | 166.3 (2.3%) | 155.8 (40.7%) | 462.7 (16.6%) | 173.5 (40.7%) | 133.2 (0.4%) | 266.1 (329.0%) | [0, 0, 0] | [10.2, 10.2, 10.2] |

per statement, mean / p50 / p99 (median of runs):

| phase | KDS g mean | KDS g p50 | KDS g p99 | KDS s p50 | PG mean | PG p50 | PG p99 |
|---|---|---|---|---|---|---|---|
| cargo-lookup | 27.9 | 24.9 | 170.5 | 25.0 | 25.8 | 24.3 | 54.6 |
| credit-lookup | 24.4 | 21.7 | 165.8 | 21.8 | 23.0 | 22.5 | 39.3 |
| capacity-read | 23.4 | 21.2 | 117.0 | 21.2 | 22.4 | 21.6 | 35.3 |
| recipe-read | 40.2 | 37.8 | 146.3 | 38.1 | 38.7 | 37.7 | 58.5 |
| freight-insert | 22.2 | 20.3 | 48.2 | 20.3 | 29.4 | 28.0 | 56.0 |
| charge-insert | 18.4 | 17.5 | 30.4 | 17.5 | 19.7 | 18.9 | 32.9 |
| operation-update | 21.0 | 20.2 | 31.0 | 20.2 | 23.6 | 22.6 | 36.5 |
| org-update | 19.2 | 18.8 | 26.7 | 18.8 | 21.2 | 20.8 | 28.6 |
| commit | 302.5 | 129.9 | 10,776.4 | 129.7 | 173.5 | 133.2 | 266.1 |
| booking | 566.1 | 429.3 | 11,007.5 | 430.9 | 462.7 | 449.3 | 1,523.7 |

### KDS multi-booker cells

| cell | runs | tps | verify failures | conflicted | retries |
|---|---|---|---|---|---|
| s2-c1-g (8 bookers) | 3 | 4,151.9 (9.5%) | [23, 31, 32] | [0, 0, 0] | [0, 0, 0] |
| s2-c8-g (8 bookers) | 3 | 4,092.8 (165.1%) | [23, 24, 31] | [0, 0, 0] | [0, 0, 0] |
| s2-c8-s (8 bookers) | 3 | 4,813.1 (131.1%) | [19, 22, 21] | [37, 57, 205] | [37, 57, 185] |
| rr-s2-c1-g | 1 | 2,314.8 | 0 of 400 | 126 | 126 |
| rr-s2-c8-g | 1 | 6,981.7 | 0 of 400 | 68 | 68 |
| x-b1-s2-c8-g | 1 | 1,566.1 | 0 of 400 | 0 | 0 |
| x-b1-s2-c8-s | 1 | 325.6 | 0 of 400 | 0 | 0 |
| x-b2-s2-c8-g | 1 | 1,753.4 | 10 of 400 | 0 | 0 |
| x-b2-s2-c8-s | 1 | 1,857.4 | 4 of 400 | 0 | 0 |
| x-b4-s2-c8-g | 1 | 2,336.2 | 12 of 400 | 0 | 0 |
| x-b4-s2-c8-s | 1 | 478.5 | 9 of 400 | 36 | 31 |
| x-b16-s2-c8-g | 1 | 7,023.4 | 39 of 400 | 0 | 0 |
| x-b16-s2-c8-s | 1 | 6,503.6 | 30 of 400 | 111 | 111 |
| x-b32-s2-c8-g | 1 | 4,890.4 | 77 of 400 | 0 | 0 |
| x-b32-s2-c8-s | 1 | 5,662.2 | 56 of 400 | 366 | 346 |

## S3 library (rate = 1e6/mean)


### 200 loans, index none (KDS 3 runs, PG 3 runs)

| shape | KDS mean | PG mean | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | read |
|---|---|---|---|---|---|---|---|---|---|---|
| pk-user | 52.9 (39.5%) µs | 47.6 (60.3%) µs | 18,904 | 21,008 | 0.90x | 32.3 | 114.7 | 52.7 | 78.6 | no claim |
| loans-by-user | 36.7 (52.6%) µs | 30.3 (17.5%) µs | 27,248 | 33,003 | 0.83x | 31.2 | 60.5 | 29.9 | 38.6 | no claim |
| loans-by-book | 27.0 (1.1%) µs | 28.2 (1.1%) µs | 37,037 | 35,461 | 1.04x | 27.1 | 31.4 | 28.1 | 34.4 | KDS ahead |
| resv-by-user | 23.1 (22.1%) µs | 23.1 (24.7%) µs | 43,290 | 43,290 | 1.00x | 23.1 | 26.2 | 22.7 | 26.9 | no claim |
| books-by-author | 24.0 (15.8%) µs | 29.7 (29.6%) µs | 41,667 | 33,670 | 1.24x | 23.4 | 28.2 | 23.5 | 238.2 | no claim |
| books-by-genre | 22.5 (5.3%) µs | 22.4 (2.2%) µs | 44,444 | 44,643 | 1.00x | 22.7 | 25.6 | 22.1 | 25.3 | inside spread |
| loans-by-daterange | 31.3 (11.2%) µs | 33.6 (2.1%) µs | 31,949 | 29,762 | 1.07x | 30.3 | 40.5 | 32.9 | 41.0 | inside spread |
| overdue | 28.5 (4.6%) µs | 31.2 (5.1%) µs | 35,088 | 32,051 | 1.09x | 28.3 | 42.4 | 31.6 | 36.1 | KDS ahead |
| join-loan-user | 31.0 (23.9%) µs | 36.4 (31.3%) µs | 32,258 | 27,473 | 1.17x | 30.7 | 36.1 | 35.9 | 42.7 | no claim |
| join-no-literal | 85.1 (17.9%) µs | 120.4 (39.0%) µs | 11,751 | 8,306 | 1.41x | 84.6 | 96.2 | 104.3 | 383.1 | no claim |
| exists-correlated | 45.4 (10.8%) µs | 76.7 (29.5%) µs | 22,026 | 13,038 | 1.69x | 44.7 | 50.6 | 66.5 | 298.9 | no claim |
| count-by-user | 23.6 (26.7%) µs | 24.4 (12.7%) µs | 42,373 | 40,984 | 1.03x | 22.2 | 35.0 | 24.1 | 26.7 | no claim |

geometric mean 1.103x over 12 shapes; verify_problems [[], [], []]

### 200 loans, index all (KDS 3 runs, PG 3 runs)

| shape | KDS mean | PG mean | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | read |
|---|---|---|---|---|---|---|---|---|---|---|
| create-index | 492.9 (82.6%) µs | 408.0 (40.9%) µs | 2,029 | 2,451 | 0.83x | 433.9 | 686.4 | 383.0 | 597.6 | no claim |
| pk-user | 44.4 (71.2%) µs | 36.9 (49.3%) µs | 22,523 | 27,100 | 0.83x | 30.2 | 80.0 | 35.0 | 54.5 | no claim |
| loans-by-user | 28.1 (19.9%) µs | 33.3 (21.0%) µs | 35,587 | 30,030 | 1.19x | 27.6 | 35.4 | 32.1 | 63.1 | no claim |
| loans-by-book | 26.7 (1.5%) µs | 29.9 (3.7%) µs | 37,453 | 33,445 | 1.12x | 26.8 | 32.9 | 30.1 | 35.4 | KDS ahead |
| resv-by-user | 23.0 (2.6%) µs | 23.7 (0.8%) µs | 43,478 | 42,194 | 1.03x | 22.8 | 27.0 | 23.5 | 27.5 | KDS ahead |
| books-by-author | 24.7 (1.6%) µs | 26.6 (29.3%) µs | 40,486 | 37,594 | 1.08x | 24.0 | 29.7 | 25.3 | 37.5 | no claim |
| books-by-genre | 23.2 (1.3%) µs | 24.3 (10.3%) µs | 43,103 | 41,152 | 1.05x | 23.3 | 26.6 | 24.5 | 27.4 | inside spread |
| loans-by-daterange | 31.2 (1.3%) µs | 34.7 (8.6%) µs | 32,051 | 28,818 | 1.11x | 30.7 | 38.3 | 33.8 | 43.0 | KDS ahead |
| overdue | 27.5 (1.5%) µs | 34.5 (62.3%) µs | 36,364 | 28,986 | 1.25x | 27.8 | 33.1 | 34.8 | 39.2 | no claim |
| join-loan-user | 30.9 (2.6%) µs | 39.2 (48.7%) µs | 32,362 | 25,510 | 1.27x | 30.8 | 37.3 | 38.7 | 45.7 | no claim |
| join-no-literal | 98.4 (13.5%) µs | 114.8 (3.0%) µs | 10,163 | 8,711 | 1.17x | 97.5 | 104.8 | 110.6 | 290.7 | KDS ahead |
| exists-correlated | 52.1 (1.9%) µs | 74.5 (23.8%) µs | 19,194 | 13,423 | 1.43x | 52.0 | 54.9 | 72.4 | 110.9 | no claim |
| count-by-user | 21.6 (3.2%) µs | 27.0 (25.2%) µs | 46,296 | 37,037 | 1.25x | 21.6 | 24.6 | 26.6 | 29.4 | no claim |

geometric mean 1.111x over 13 shapes; verify_problems [[], [], []]

### 1000 loans, index none (KDS 3 runs, PG 3 runs)

| shape | KDS mean | PG mean | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | read |
|---|---|---|---|---|---|---|---|---|---|---|
| pk-user | 32.8 (45.7%) µs | 30.8 (40.9%) µs | 30,488 | 32,468 | 0.94x | 35.7 | 46.7 | 29.9 | 36.7 | no claim |
| loans-by-user | 40.9 (8.3%) µs | 45.1 (4.2%) µs | 24,450 | 22,173 | 1.10x | 38.4 | 50.2 | 44.3 | 61.4 | KDS ahead |
| loans-by-book | 37.0 (8.6%) µs | 41.3 (2.2%) µs | 27,027 | 24,213 | 1.12x | 36.6 | 49.9 | 41.3 | 46.5 | KDS ahead |
| resv-by-user | 28.2 (0.7%) µs | 30.4 (3.0%) µs | 35,461 | 32,895 | 1.08x | 28.1 | 33.6 | 30.2 | 34.7 | KDS ahead |
| books-by-author | 26.6 (0.8%) µs | 26.8 (12.7%) µs | 37,594 | 37,313 | 1.01x | 26.4 | 31.4 | 26.7 | 31.9 | inside spread |
| books-by-genre | 33.4 (20.4%) µs | 34.8 (57.5%) µs | 29,940 | 28,736 | 1.04x | 33.0 | 40.8 | 34.7 | 43.0 | no claim |
| loans-by-daterange | 71.8 (1.0%) µs | 81.4 (0.6%) µs | 13,928 | 12,285 | 1.13x | 71.2 | 86.8 | 80.8 | 97.7 | KDS ahead |
| overdue | 60.0 (0.8%) µs | 70.1 (2.3%) µs | 16,667 | 14,265 | 1.17x | 60.0 | 68.4 | 70.8 | 80.0 | KDS ahead |
| join-loan-user | 40.7 (7.1%) µs | 51.5 (1.6%) µs | 24,570 | 19,417 | 1.27x | 39.6 | 64.2 | 50.6 | 57.9 | KDS ahead |
| join-no-literal | 100.9 (7.9%) µs | 140.8 (5.3%) µs | 9,911 | 7,102 | 1.40x | 100.4 | 105.3 | 139.5 | 156.8 | KDS ahead |
| exists-correlated | 63.0 (23.8%) µs | 138.7 (2.5%) µs | 15,873 | 7,210 | 2.20x | 62.6 | 67.7 | 136.5 | 181.9 | no claim |
| count-by-user | 31.3 (1.0%) µs | 37.2 (0.5%) µs | 31,949 | 26,882 | 1.19x | 31.2 | 34.1 | 36.9 | 43.0 | KDS ahead |

geometric mean 1.189x over 12 shapes; verify_problems [[], [], []]

### 1000 loans, index all (KDS 3 runs, PG 3 runs)

| shape | KDS mean | PG mean | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | read |
|---|---|---|---|---|---|---|---|---|---|---|
| create-index | 681.1 (280.4%) µs | 609.6 (7.1%) µs | 1,468 | 1,640 | 0.90x | 581.9 | 1,214.6 | 459.0 | 1,548.1 | no claim |
| pk-user | 29.7 (23.6%) µs | 24.4 (73.0%) µs | 33,670 | 40,984 | 0.82x | 28.3 | 43.3 | 23.7 | 29.4 | no claim |
| loans-by-user | 31.0 (8.4%) µs | 30.5 (38.7%) µs | 32,258 | 32,787 | 0.98x | 29.2 | 41.2 | 30.1 | 40.6 | no claim |
| loans-by-book | 27.8 (8.6%) µs | 28.6 (11.9%) µs | 35,971 | 34,965 | 1.03x | 27.1 | 34.5 | 28.6 | 34.7 | inside spread |
| resv-by-user | 24.4 (2.9%) µs | 24.3 (4.5%) µs | 40,984 | 41,152 | 1.00x | 24.1 | 31.0 | 24.3 | 29.8 | inside spread |
| books-by-author | 25.6 (2.3%) µs | 28.9 (40.8%) µs | 39,062 | 34,602 | 1.13x | 25.4 | 32.0 | 28.5 | 35.0 | no claim |
| books-by-genre | 34.6 (2.0%) µs | 36.9 (1.4%) µs | 28,902 | 27,100 | 1.07x | 34.1 | 44.0 | 36.6 | 46.6 | KDS ahead |
| loans-by-daterange | 72.1 (5.8%) µs | 84.3 (4.6%) µs | 13,870 | 11,862 | 1.17x | 71.4 | 91.5 | 82.8 | 100.2 | KDS ahead |
| overdue | 52.8 (2.7%) µs | 57.4 (6.1%) µs | 18,939 | 17,422 | 1.09x | 52.6 | 64.9 | 56.3 | 99.3 | KDS ahead |
| join-loan-user | 31.0 (9.0%) µs | 41.6 (24.3%) µs | 32,258 | 24,038 | 1.34x | 30.3 | 40.1 | 40.9 | 59.5 | no claim |
| join-no-literal | 102.0 (17.8%) µs | 156.9 (24.7%) µs | 9,804 | 6,373 | 1.54x | 101.6 | 108.6 | 153.4 | 317.4 | no claim |
| exists-correlated | 53.4 (2.2%) µs | 88.4 (1.5%) µs | 18,727 | 11,312 | 1.66x | 53.1 | 58.0 | 86.3 | 111.4 | KDS ahead |
| count-by-user | 22.1 (17.6%) µs | 26.1 (3.1%) µs | 45,249 | 38,314 | 1.18x | 21.9 | 24.8 | 25.8 | 29.0 | KDS ahead |

geometric mean 1.124x over 13 shapes; verify_problems [[], [], []]

### 10000 loans, index none (KDS 3 runs, PG 3 runs)

| shape | KDS mean | PG mean | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | read |
|---|---|---|---|---|---|---|---|---|---|---|
| pk-user | 26.5 (25.3%) µs | 22.8 (74.6%) µs | 37,736 | 43,860 | 0.86x | 25.3 | 30.9 | 20.8 | 56.4 | no claim |
| loans-by-user | 136.8 (0.5%) µs | 189.3 (16.2%) µs | 7,310 | 5,283 | 1.38x | 136.1 | 154.9 | 188.0 | 241.5 | KDS ahead |
| loans-by-book | 134.8 (6.2%) µs | 200.3 (19.6%) µs | 7,418 | 4,993 | 1.49x | 134.7 | 143.8 | 191.5 | 424.4 | KDS ahead |
| resv-by-user | 79.8 (8.6%) µs | 113.1 (13.0%) µs | 12,531 | 8,842 | 1.42x | 77.9 | 95.1 | 105.3 | 323.3 | KDS ahead |
| books-by-author | 55.2 (12.0%) µs | 60.4 (3.6%) µs | 18,116 | 16,556 | 1.09x | 48.5 | 141.7 | 59.7 | 69.4 | inside spread |
| books-by-genre | 148.5 (4.5%) µs | 196.3 (16.8%) µs | 6,734 | 5,094 | 1.32x | 147.8 | 201.2 | 176.3 | 360.3 | KDS ahead |
| loans-by-daterange | 616.6 (0.9%) µs | 667.4 (1.8%) µs | 1,622 | 1,498 | 1.08x | 633.8 | 831.3 | 691.9 | 796.1 | KDS ahead |
| overdue | 468.1 (2.3%) µs | 584.1 (1.7%) µs | 2,136 | 1,712 | 1.25x | 448.6 | 665.8 | 554.9 | 756.8 | KDS ahead |
| join-loan-user | 139.3 (2.3%) µs | 194.8 (1.6%) µs | 7,179 | 5,133 | 1.40x | 137.9 | 152.9 | 193.1 | 264.8 | KDS ahead |
| join-no-literal | 225.8 (3.0%) µs | 342.7 (2.2%) µs | 4,429 | 2,918 | 1.52x | 225.0 | 234.5 | 319.5 | 559.8 | KDS ahead |
| exists-correlated | 238.9 (4.6%) µs | 686.7 (5.4%) µs | 4,186 | 1,456 | 2.87x | 235.8 | 295.8 | 679.5 | 934.2 | KDS ahead |
| count-by-user | 133.4 (11.5%) µs | 196.9 (5.5%) µs | 7,496 | 5,079 | 1.48x | 133.0 | 140.3 | 195.1 | 219.2 | KDS ahead |

geometric mean 1.371x over 12 shapes; verify_problems [[], [], []]

### 10000 loans, index all (KDS 3 runs, PG 3 runs)

| shape | KDS mean | PG mean | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | read |
|---|---|---|---|---|---|---|---|---|---|---|
| create-index | 7,168.1 (86.3%) µs | 2,178.1 (11.3%) µs | 140 | 459 | 0.30x | 6,910.4 | 19,626.9 | 1,619.7 | 6,709.5 | no claim |
| pk-user | 54.5 (28.4%) µs | 41.9 (44.6%) µs | 18,349 | 23,866 | 0.77x | 38.1 | 182.2 | 28.2 | 69.2 | no claim |
| loans-by-user | 31.9 (13.8%) µs | 36.3 (10.2%) µs | 31,348 | 27,548 | 1.14x | 29.1 | 50.3 | 32.5 | 53.7 | KDS ahead |
| loans-by-book | 28.0 (23.6%) µs | 28.7 (7.3%) µs | 35,714 | 34,843 | 1.02x | 27.4 | 37.7 | 28.4 | 37.1 | no claim |
| resv-by-user | 24.6 (13.4%) µs | 24.3 (14.0%) µs | 40,650 | 41,152 | 0.99x | 24.2 | 30.9 | 23.9 | 31.0 | inside spread |
| books-by-author | 26.6 (32.3%) µs | 27.2 (30.5%) µs | 37,594 | 36,765 | 1.02x | 26.3 | 35.5 | 26.9 | 36.9 | no claim |
| books-by-genre | 163.5 (16.0%) µs | 154.3 (17.2%) µs | 6,116 | 6,481 | 0.94x | 156.9 | 332.3 | 144.4 | 350.8 | inside spread |
| loans-by-daterange | 627.1 (2.3%) µs | 664.8 (4.2%) µs | 1,595 | 1,504 | 1.06x | 655.8 | 822.2 | 694.9 | 842.7 | KDS ahead |
| overdue | 384.8 (8.1%) µs | 416.7 (6.2%) µs | 2,599 | 2,400 | 1.08x | 363.5 | 567.3 | 455.0 | 566.3 | KDS ahead |
| join-loan-user | 32.3 (0.6%) µs | 42.6 (62.7%) µs | 30,960 | 23,474 | 1.32x | 31.8 | 43.8 | 38.1 | 230.4 | no claim |
| join-no-literal | 100.2 (2.0%) µs | 342.1 (8.5%) µs | 9,980 | 2,923 | 3.41x | 99.8 | 106.8 | 326.9 | 534.5 | KDS ahead |
| exists-correlated | 53.8 (1.3%) µs | 85.9 (23.4%) µs | 18,587 | 11,641 | 1.60x | 53.6 | 57.3 | 85.2 | 104.2 | no claim |
| count-by-user | 22.1 (1.4%) µs | 25.5 (66.3%) µs | 45,249 | 39,216 | 1.15x | 22.1 | 24.5 | 25.2 | 28.5 | no claim |

geometric mean 1.072x over 13 shapes; verify_problems [[], [], []]

## S4 trading days (rate = 1e6/mean; KDS 3 runs, PG 3 runs)

| day | group | arm | KDS mean | PG mean (day 1) | KDS qps | PG qps | ratio vs PG | arm over off | KDS p50 | read |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | open | off | 155.6 (150.3%) µs | 142.8 (10.8%) | 6,427 | 7,003 | 0.92x | 1.00x | 148.0 µs | no claim |
| 1 | open | on | 157.0 (148.7%) µs | 142.8 (10.8%) | 6,369 | 7,003 | 0.91x | 0.99x | 144.4 µs | no claim |
| 1 | open | declared | 168.0 (144.4%) µs | 142.8 (10.8%) | 5,952 | 7,003 | 0.85x | 0.93x | 146.5 µs | no claim |
| 1 | board | off | 210.5 (7.4%) µs | 250.0 (3.2%) | 4,751 | 4,000 | 1.19x | 1.00x | 155.4 µs | KDS ahead |
| 1 | board | on | 154.2 (1.2%) µs | 250.0 (3.2%) | 6,485 | 4,000 | 1.62x | 1.37x | 146.2 µs | KDS ahead |
| 1 | board | declared | 83.5 (2.3%) µs | 250.0 (3.2%) | 11,976 | 4,000 | 2.99x | 2.52x | 32.9 µs | KDS ahead |
| 1 | tape200 | off | 28.1 (16.7%) µs | 33.6 (0.6%) | 35,587 | 29,762 | 1.20x | 1.00x | 26.5 µs | KDS ahead |
| 1 | tape200 | on | 26.7 (6.4%) µs | 33.6 (0.6%) | 37,453 | 29,762 | 1.26x | 1.05x | 25.1 µs | KDS ahead |
| 1 | tape200 | declared | 24.2 (4.1%) µs | 33.6 (0.6%) | 41,322 | 29,762 | 1.39x | 1.16x | 23.5 µs | KDS ahead |
| 1 | tape1k | off | 37.1 (5.4%) µs | 48.2 (1.2%) | 26,954 | 20,747 | 1.30x | 1.00x | 35.3 µs | KDS ahead |
| 1 | tape1k | on | 34.7 (2.9%) µs | 48.2 (1.2%) | 28,818 | 20,747 | 1.39x | 1.07x | 34.3 µs | KDS ahead |
| 1 | tape1k | declared | 27.5 (2.9%) µs | 48.2 (1.2%) | 36,364 | 20,747 | 1.75x | 1.35x | 23.6 µs | KDS ahead |
| 1 | tape10k | off | 136.3 (1.8%) µs | 231.4 (1.0%) | 7,337 | 4,322 | 1.70x | 1.00x | 133.0 µs | KDS ahead |
| 1 | tape10k | on | 140.7 (3.1%) µs | 231.4 (1.0%) | 7,107 | 4,322 | 1.64x | 0.97x | 137.8 µs | KDS ahead |
| 1 | tape10k | declared | 70.1 (1.6%) µs | 231.4 (1.0%) | 14,265 | 4,322 | 3.30x | 1.94x | 23.7 µs | KDS ahead |
| 1 | pk | off | 20.4 (6.9%) µs | 21.5 (10.2%) | 49,020 | 46,512 | 1.05x | 1.00x | 19.5 µs | inside spread |
| 1 | pk | on | 19.6 (1.5%) µs | 21.5 (10.2%) | 51,020 | 46,512 | 1.10x | 1.04x | 19.2 µs | inside spread |
| 1 | pk | declared | 19.5 (4.6%) µs | 21.5 (10.2%) | 51,282 | 46,512 | 1.10x | 1.05x | 19.1 µs | KDS ahead |
| 1 | close | off | 749.1 (42.7%) µs | 493.9 (21.3%) | 1,335 | 2,025 | 0.66x | 1.00x | 464.4 µs | no claim |
| 1 | close | on | 686.9 (29.8%) µs | 493.9 (21.3%) | 1,456 | 2,025 | 0.72x | 1.09x | 418.4 µs | no claim |
| 1 | close | declared | 563.8 (0.8%) µs | 493.9 (21.3%) | 1,774 | 2,025 | 0.88x | 1.33x | 389.3 µs | no claim |
| 2 | open | off | 191.9 (154.8%) µs | - | 5,211 | - | - | 1.00x | 160.7 µs |  |
| 2 | open | on | 172.3 (112.1%) µs | - | 5,804 | - | - | 1.11x | 156.4 µs |  |
| 2 | open | declared | 182.8 (126.9%) µs | - | 5,470 | - | - | 1.05x | 157.7 µs |  |
| 2 | board | off | 193.5 (3.7%) µs | - | 5,168 | - | - | 1.00x | 149.5 µs |  |
| 2 | board | on | 152.7 (3.1%) µs | - | 6,549 | - | - | 1.27x | 143.9 µs |  |
| 2 | board | declared | 79.4 (1.5%) µs | - | 12,594 | - | - | 2.44x | 33.0 µs |  |
| 2 | tape200 | off | 28.5 (14.0%) µs | - | 35,088 | - | - | 1.00x | 26.4 µs |  |
| 2 | tape200 | on | 26.1 (5.4%) µs | - | 38,314 | - | - | 1.09x | 25.3 µs |  |
| 2 | tape200 | declared | 23.9 (3.3%) µs | - | 41,841 | - | - | 1.19x | 23.7 µs |  |
| 2 | tape1k | off | 38.1 (10.2%) µs | - | 26,247 | - | - | 1.00x | 34.4 µs |  |
| 2 | tape1k | on | 34.7 (4.3%) µs | - | 28,818 | - | - | 1.10x | 34.1 µs |  |
| 2 | tape1k | declared | 25.6 (7.8%) µs | - | 39,062 | - | - | 1.49x | 23.7 µs |  |
| 2 | tape10k | off | 135.5 (2.8%) µs | - | 7,380 | - | - | 1.00x | 130.8 µs |  |
| 2 | tape10k | on | 136.7 (3.6%) µs | - | 7,315 | - | - | 0.99x | 134.2 µs |  |
| 2 | tape10k | declared | 55.7 (1.6%) µs | - | 17,953 | - | - | 2.43x | 23.8 µs |  |
| 2 | pk | off | 20.2 (14.9%) µs | - | 49,505 | - | - | 1.00x | 19.4 µs |  |
| 2 | pk | on | 20.2 (12.4%) µs | - | 49,505 | - | - | 1.00x | 19.2 µs |  |
| 2 | pk | declared | 20.2 (4.5%) µs | - | 49,505 | - | - | 1.00x | 19.1 µs |  |
| 2 | close | off | 616.6 (20.5%) µs | - | 1,622 | - | - | 1.00x | 410.1 µs |  |
| 2 | close | on | 497.3 (10.9%) µs | - | 2,011 | - | - | 1.24x | 347.7 µs |  |
| 2 | close | declared | 479.9 (8.5%) µs | - | 2,084 | - | - | 1.28x | 307.7 µs |  |
| 3 | open | off | 173.2 (126.6%) µs | - | 5,774 | - | - | 1.00x | 153.7 µs |  |
| 3 | open | on | 160.5 (74.2%) µs | - | 6,231 | - | - | 1.08x | 148.6 µs |  |
| 3 | open | declared | 163.4 (95.9%) µs | - | 6,120 | - | - | 1.06x | 147.2 µs |  |
| 3 | board | off | 200.2 (14.8%) µs | - | 4,995 | - | - | 1.00x | 157.9 µs |  |
| 3 | board | on | 158.5 (5.7%) µs | - | 6,309 | - | - | 1.26x | 147.3 µs |  |
| 3 | board | declared | 66.3 (0.8%) µs | - | 15,083 | - | - | 3.02x | 33.4 µs |  |
| 3 | tape200 | off | 27.0 (14.4%) µs | - | 37,037 | - | - | 1.00x | 26.2 µs |  |
| 3 | tape200 | on | 26.6 (2.3%) µs | - | 37,594 | - | - | 1.02x | 25.2 µs |  |
| 3 | tape200 | declared | 24.1 (17.0%) µs | - | 41,494 | - | - | 1.12x | 23.6 µs |  |
| 3 | tape1k | off | 38.1 (3.1%) µs | - | 26,247 | - | - | 1.00x | 35.2 µs |  |
| 3 | tape1k | on | 35.0 (4.6%) µs | - | 28,571 | - | - | 1.09x | 34.2 µs |  |
| 3 | tape1k | declared | 24.9 (18.9%) µs | - | 40,161 | - | - | 1.53x | 23.7 µs |  |
| 3 | tape10k | off | 140.2 (0.5%) µs | - | 7,133 | - | - | 1.00x | 136.1 µs |  |
| 3 | tape10k | on | 142.9 (6.1%) µs | - | 6,998 | - | - | 0.98x | 134.5 µs |  |
| 3 | tape10k | declared | 61.6 (2.8%) µs | - | 16,234 | - | - | 2.28x | 23.8 µs |  |
| 3 | pk | off | 20.7 (2.9%) µs | - | 48,309 | - | - | 1.00x | 19.4 µs |  |
| 3 | pk | on | 20.3 (2.5%) µs | - | 49,261 | - | - | 1.02x | 19.3 µs |  |
| 3 | pk | declared | 19.3 (1.6%) µs | - | 51,813 | - | - | 1.07x | 19.1 µs |  |
| 3 | close | off | 583.3 (40.0%) µs | - | 1,714 | - | - | 1.00x | 342.2 µs |  |
| 3 | close | on | 520.4 (37.1%) µs | - | 1,922 | - | - | 1.12x | 324.5 µs |  |
| 3 | close | declared | 545.7 (23.1%) µs | - | 1,833 | - | - | 1.07x | 332.8 µs |  |

server CPU s (per run):
  {"off": {"d1-board": 0.38, "d1-close": 0.01, "d1-open": 0.0, "d1-tape": 0.08, "d2-board": 0.38, "d2-close": 0.0, "d2-open": 0.0, "d2-tape": 0.02, "d3-board": 0.39, "d3-close": 0.01, "d3-open": 0.0, "d3-tape": 0.08}, "on": {"d1-board": 0.3, "d1-close": 0.01, "d1-open": 0.0, "d1-tape": 0.06, "d2-board": 0.28, "d2-close": 0.02, "d2-open": 0.01, "d2-tape": 0.07, "d3-board": 0.31, "d3-close": 0.0, "d3-open": 0.01, "d3-tape": 0.04}, "declared": {"d1-board": 0.13, "d1-close": 0.01, "d1-open": 0.02, "d1-tape": 0.04, "d2-board": 0.13, "d2-close": 0.0, "d2-open": 0.0, "d2-tape": 0.03, "d3-board": 0.11, "d3-close": 0.0, "d3-open": 0.01, "d3-tape": 0.03}}
  {"off": {"d1-board": 0.33, "d1-close": 0.01, "d1-open": 0.0, "d1-tape": 0.08, "d2-board": 0.35, "d2-close": 0.01, "d2-open": 0.02, "d2-tape": 0.07, "d3-board": 0.31, "d3-close": 0.01, "d3-open": 0.0, "d3-tape": 0.08}, "on": {"d1-board": 0.3, "d1-close": 0.01, "d1-open": 0.0, "d1-tape": 0.05, "d2-board": 0.32, "d2-close": 0.0, "d2-open": 0.01, "d2-tape": 0.06, "d3-board": 0.29, "d3-close": 0.01, "d3-open": 0.01, "d3-tape": 0.07}, "declared": {"d1-board": 0.15, "d1-close": 0.0, "d1-open": 0.01, "d1-tape": 0.04, "d2-board": 0.12, "d2-close": 0.0, "d2-open": 0.0, "d2-tape": 0.04, "d3-board": 0.11, "d3-close": 0.0, "d3-open": 0.0, "d3-tape": 0.04}}
  {"off": {"d1-board": 0.32, "d1-close": 0.0, "d1-open": 0.0, "d1-tape": 0.06, "d2-board": 0.31, "d2-close": 0.0, "d2-open": 0.01, "d2-tape": 0.07, "d3-board": 0.31, "d3-close": 0.0, "d3-open": 0.0, "d3-tape": 0.08}, "on": {"d1-board": 0.32, "d1-close": 0.0, "d1-open": 0.01, "d1-tape": 0.05, "d2-board": 0.33, "d2-close": 0.01, "d2-open": 0.01, "d2-tape": 0.05, "d3-board": 0.34, "d3-close": 0.0, "d3-open": 0.0, "d3-tape": 0.08}, "declared": {"d1-board": 0.11, "d1-close": 0.0, "d1-open": 0.01, "d1-tape": 0.04, "d2-board": 0.16, "d2-close": 0.0, "d2-open": 0.01, "d2-tape": 0.02, "d3-board": 0.12, "d3-close": 0.01, "d3-open": 0.0, "d3-tape": 0.03}}

verify: [[(1, 18, 0), (2, 18, 0), (3, 18, 0)], [(1, 18, 0), (2, 18, 0), (3, 18, 0)], [(1, 18, 0), (2, 18, 0), (3, 18, 0)]]
final on header: {'managed': '5', 'pages_committed': '5', 'creates': '5', 'extends': '0', 'drops': '0'}
  on entries: [('board_a_a', 'symbol', 'ACTIVE', '1'), ('board_b_a', 'symbol', 'DECAYING', '1'), ('tape_200_a', 'symbol', 'ACTIVE', '1'), ('tape_1k_a', 'symbol', 'ACTIVE', '1'), ('tape_10k_a', 'symbol', 'ACTIVE', '1')]
  first create seen: [(9.5, 1, 'trading-block-3', '4')]
final on header: {'managed': '5', 'pages_committed': '5', 'creates': '5', 'extends': '0', 'drops': '0'}
  on entries: [('board_a_a', 'symbol', 'ACTIVE', '1'), ('board_b_a', 'symbol', 'DECAYING', '1'), ('tape_200_a', 'symbol', 'ACTIVE', '1'), ('tape_1k_a', 'symbol', 'ACTIVE', '1'), ('tape_10k_a', 'symbol', 'ACTIVE', '1')]
  first create seen: [(9.5, 1, 'trading-block-3', '4')]
final on header: {'managed': '5', 'pages_committed': '5', 'creates': '5', 'extends': '0', 'drops': '0'}
  on entries: [('board_a_a', 'symbol', 'ACTIVE', '1'), ('board_b_a', 'symbol', 'DECAYING', '1'), ('tape_200_a', 'symbol', 'ACTIVE', '1'), ('tape_1k_a', 'symbol', 'ACTIVE', '1'), ('tape_10k_a', 'symbol', 'ACTIVE', '1')]
  first create seen: [(10.1, 1, 'trading-block-3', '4')]
PG explain: {"board": ["Seq Scan on board_a_r1_pg_s4  (cost=0.00..168.15 rows=37 width=56) (actual time=0.022..0.210 rows=34.00 loops=1)", "  Filter: (symbol = 'A0978'::text)", "  Rows Removed by Filter: 10206", "  Buffers: shared hit=76", "Planning Time: 0.007 ms", "Execution Time: 0.212 ms"], "tape_10k": ["Seq Scan on tape_10k_r1_pg_s4  (cost=0.00..163.73 rows=36 width=56) (actual time=0.001..0.203 rows=10.00 loops=1)", "  Filter: (symbol = 'T0000'::text)", "  Rows Removed by Filter: 9990", "  Buffers: shared hit=74", "Planning Time: 0.005 ms", "Execution Time: 0.204 ms"], "zero_row": ["Seq Scan on boar
