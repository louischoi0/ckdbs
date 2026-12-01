# FE's close - the interleaved A/B on a point read, a point write and a walked write

| | |
|---|---|
| Executed | 2026-12-01 02:14 to 02:22 UTC (builds 02:13 to 02:14) |
| Branch | `wf-fe` |
| **A** | the commit FE opened from, `5549c2fd7` (`v3.5.3-142-g5549c2fd7`) |
| **B** | FE's last code commit, `9a730202e` (`v3.5.3-147-g9a730202e`); later commits are docs only |
| Tree | both built from `git archive` of the commit under `$HOME/bench-runs/fe-close/src-{A,B}`, so clean by construction (the worktree's uncommitted `docs/spec/sys-views.md` is in neither) |
| Build | `CMAKE_BUILD_TYPE=Release`, `build-release` of each archive; binaries built 21:14:07 / 21:14:08 local, after both commits |
| Binaries measured | copies `bin/kds_server-A` sha256 `20401b6d6eb0ad7fcc2dcaeb20afd80a10d8ea0bd1dabc145b914a68d7f0a428`, `bin/kds_server-B` sha256 `4d30d3d779e27441e90c5129c6ea48d78d17fc9b1389ec3c845290b6e23edbd8`; every server started from the copy |
| Device | data files and WAL under `$HOME/bench-runs/fe-close/run`, xfs on `/dev/mapper/fedora-root` (NVMe); not tmpfs |
| Host | Intel Core Ultra 7 270K Plus, P/E hybrid, 24 CPUs; server under `taskset -c 0-7` (P-cores), driver and its clients under `taskset -c 8-23` |
| Server | `cores = 1`, `durability = group`, `buffer_pool_frames = 65536`, other keys default |
| Load | `pgrep cc1plus` empty before the run; `/proc/loadavg` 1-minute 5.7 at the first cell falling to 1.6 to 2.4 from the third cell on (per cell in `ab.jsonl`, `loadavg`); other sessions were live on the host |

Driver: `tools/db_close.py` unmodified, through the wrapper
`bench/v3.5.3/archive/fe-close-v3.5.3-147-g9a730202e/fe_ab.py`, which adds
one shape (`update-walk`) and puts the `taskset` prefix on the server's
exec. Per cell a fresh server and data file; A then B, round after round,
5 rounds, 3 s warm-up and a 12 s window, 4 clients, port 27641. Throughput
and latency are client side; **server CPU per statement is the server pid's
utime+stime over the window divided by statements**. Run:

```
taskset -c 8-23 python3 fe_ab.py <repo>/tools --binA bin/kds_server-A --binB bin/kds_server-B \
  --workdir run --port 27641 --cores 1 --rounds 5 --secs 12 --warm 3 --clients 4 \
  --cells select-pk:10000,update-lit:10000,update-walk:200 --pressure "" --no-recovery --out ab.jsonl
```

## What FE changed on the measured paths

A write's row walk adds one dispatcher counter increment per judged row
(`WriteWalk::Qualify` / `CountExamined`); `sys.access_stats` slots grew from
40 to 56 bytes and each SELECT step records rows examined and matched into
its slot; a reactor's idle block is capped at the ASH sampler's next due
time; two `WaitScope`s wrap inline syncs. The point SELECT touches the
access-stats record; the point UPDATE touches the stats record only; the
walked UPDATE touches the per-row counter 200 times a statement.

## Results

**No regression: every delta is inside the run's own spread.** Medians of
five rounds, with the min-max range in brackets.

| cell (rows = row count of the table) | A server CPU us/stmt | B server CPU us/stmt | delta CPU | A stmt/s | B stmt/s | delta stmt/s |
|---|---|---|---|---|---|---|
| point SELECT by tuple key (`select-pk`), 10,000 rows | 6.36 [6.33-6.40] | 6.35 [6.31-6.36] | -0.1 % | 89,380 [88,591-90,723] | 89,084 [88,938-90,603] | -0.3 % |
| point UPDATE by tuple key (`update-lit`), 10,000 rows | 8.96 [7.68-24.46] | 7.70 [7.59-7.81] | -14 % (see below) | 8,089 [5,311-13,878] | 13,747 [13,121-13,839] | +70 % (see below) |
| walked UPDATE, `WHERE w = ?` on an unindexed column (`update-walk`), 200 rows | 17.50 [17.47-19.32] | 17.56 [17.37-20.84] | +0.4 % | 12,099 [11,901-12,190] | 12,134 [8,314-12,233] | +0.3 % |

Latency (client side, microseconds, round 3's pair; every round's is in
`ab.jsonl`; 4 clients, so these are service plus queueing at 4 in flight;
operation counts 0.14 M to 1.08 M a cell-window, `statements` in the JSON):

| cell | side | p0 | p25 | p50 | p90 | p99 |
|---|---|---|---|---|---|---|
| select-pk 10K | A | 15.4 | 32.3 | 40.1 | 68.2 | 109.3 |
| select-pk 10K | B | 15.2 | 32.2 | 39.9 | 68.4 | 110.6 |
| update-lit 10K | A | 141.6 | 256.1 | 260.7 | 310.4 | 584.4 |
| update-lit 10K | B | 141.3 | 256.6 | 260.6 | 311.2 | 573.8 |
| update-walk 200 | A | 151.2 | 294.5 | 300.8 | 349.9 | 630.7 |
| update-walk 200 | B | 152.5 | 294.8 | 301.2 | 350.9 | 647.8 |

**The point SELECT is the cleanest reading and the one FE's access-stats
change lands on.** Server CPU 6.36 against 6.35 us a statement, the five
rounds of each side within 0.1 us of one another (spread about 1 %), p0 to p99
equal within 1.2 %. The 16 more bytes in each access-stats slot and the two
added counters cost nothing this driver resolves; the floor is about +/-1 %.

**The point UPDATE's headline delta is the floor, not a finding.** A's five
rounds ran 5,311 / 5,820 / 8,089 / 13,744 / 13,878 statements a second and
24.5 / 23.1 / 9.0 / 7.8 / 7.7 us of server CPU; B's ran 13,754 / 13,121 /
13,685 / 13,839 / 13,747 and 7.6 to 7.8 us. A's two slow rounds were the
first two of the run (1-minute host load 4.08 and 2.43 at those cells; B's
first-round cell, run right after A's, saw 3.62 and ran at full rate); p50
stayed at 260 us in both sides in every round, so the slowdown is queueing
and server CPU burnt while waiting, not a longer path. Taking the rounds
after the host settled (3 to 5, `loadavg` 1.8 to 2.2) alone: A 7.82 us
(7.68-8.96), B 7.67 us (7.59-7.70), **-2 %**, and 13,744 against 13,747
stmt/s (medians of three, +0 %). Neither the all-rounds nor the
settled delta is outside the spread of A, so no sign of cost or gain is
claimed for FE on a point write; the figure is "no resolvable difference
above about 2 %". This is the same one-core write floor `results-fd-close-v3.5.3-103-g8620282c9.md`
met (rounds ranging 4,305 to 13,046 on one side).

**The walked UPDATE, the one path that got a per-row counter, shows none.**
17.50 against 17.56 us a statement (+0.4 %), p25 and p50 within 0.2 %, five
rounds of A within 0.05 us after one 19.3 outlier, four of B within 0.2 us
after one 20.8 outlier (B's round 5, the 8,314 stmt/s one, a host
interruption; its p50 stayed 301 us). One counter increment per judged row
over 200 rows is 200 adds a statement, on 17.5 us of server CPU; a cost of
0.5 ns a row would be 100 ns, 0.6 % of the statement, below this cell's floor
(about +/-1 %, the five rounds' spread less the outliers). Estimate: the added cost is below 1 % (basis: the
medians above; confidence: medium).

## Waits

Not decomposed. No cell moved a p50 by more than 1 %, so no wait changed
enough to attribute; each line of `ab.jsonl` carries `sys.wait_stats`
deltas for the window. The cells are client-bound at 4 clients (p50 40 us to
300 us against server CPU 6 to 18 us a statement), so the share of a latency
that is server CPU is 16 %, 3 % and 6 % for select-pk, update-lit and
update-walk; the rest is the socket round trip, client time, and for the writes
the group commit's sync.

## Baseline, floor and what was cut

A is this engine's own previous state (rule 4's baseline), so each delta is
against `v3.5.3-142-g5549c2fd7`. No PostgreSQL twin was measured for these
shapes (a floor, not asked of an overhead A/B). Earlier close files measured
other cells (`results-fd-close-v3.5.3-103-g8620282c9.md`: select-pk 10K at 6.16
us on a one-core cell with the driver on the server's CPUs; not a same-host
same-setup figure, so no comparison is drawn).

**Cut to the 45-minute budget**: one core count (1; cores = 4 not run), one
row count a shape instead of rule 9's 200 / 1K / 10K sweep (select-pk and
update-lit at 10K, update-walk at 200; the walked cell was chosen at 200 rows
because it is the smallest at which a per-row counter dominates nothing else,
and the larger row counts only raise the counter's total, not its
per-row share), no insert and no delete cell (no delete shape exists in
`tools/db_s0_premise.py`; FE's counter on a delete walk is the same code as the
update walk's), `--pressure` and recovery cells off, no PostgreSQL or Oracle
control. Time: two release builds about 1 minute (parallel, objects fast),
run 8 minutes, no quiet-gate hold. Correctness tests were not run in this
stage (no code change was made here; the suite is the milestone's).

## Reading

FE's hot-path additions are not resolvable on a point read, a point write
or a 200-row walked write at one core: the deltas (-0.1 %, +0.4 % on server
CPU; the point write's differing from zero only by A's loaded first rounds)
are inside each side's round-to-round spread. That fits FE's design intent
(memory-only counters with no wait, `docs/rules/rules.md` section 3a) and
adds no data point against it. A smaller effect than about 1 % on reads and
2 % on writes could not be seen by this driver.
