# Core scaling at 2, 4, 8 and 16 cores: the order-entry mix plateaus at about 3.5k tps from 4 cores on, bound by commit waits and not by CPU

**One line.** At `4ca8ec4ea` (`v3.5.1-120-g4ca8ec4ea`), eqbench scenario 5's
mix (45 % new order, 43 % payment, `group` durability) reads **1,966 tps at
2 cores with 4 terminals and 3,376 tps at 4 cores with 8 terminals (1.72x
for 2x the cores)**, and then stops: **8 cores with 16 terminals reads
3,535 tps (mean of 2) and 16 cores with 32 terminals reads 3,575 tps (mean
of 2)**, +5 % and +1 % over the cell before, both inside the noise floor of
this run (12 % between two identical 16-core runs, 21 % across four). With
the terminal count held at 32 the cores are not what moves the number:
**2 cores 3,170 tps, 4 cores 3,650, 8 cores 3,561, 16 cores 3,514 (mean of
4)**, every difference inside a floor of 18 % to 27 %. Scaling efficiency
against the 2-core cell is 86 % at 4 cores, 45 % at 8 and 23 % at 16 in the
matched series, and no cell was CPU-bound: the busiest server used 4.2
cores of 16. **The mean transaction is 57 to 67 % commit wait at every
cell, and that wait grows with the terminal count (1.4 ms at 4 terminals,
5.4 ms at 32) and not with the core count.**

Measured by `ck-tester` in the main checkout on `main`, no worktree. No
engine code changed; **the test suite was not executed here.** One run of
15 failed (A8b, below) and was re-run; nothing else was cut but what the
section "What was cut" lists.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-29, 05:49 to 06:08 UTC (14 measured cells plus 1 failed, 19 minutes of runs; the build, 35 s, was before) |
| Branch, commit | `main`, `4ca8ec4ea` = `v3.5.1-120-g4ca8ec4ea` (`git describe --tags`); tree clean at the start (this file and its archive are the only additions) |
| Binary | Release `kds_server` built in `~/bench-runs/core-scaling/build` (`-DCMAKE_BUILD_TYPE=Release`, 35 s on 12 jobs) at HEAD; copied to `~/bench-runs/core-scaling/bin/kds_server`, `sha256` `bd48468120aaada35be93b5726311235976c7902540b01557b6478b562cbf413`; source mtime 2026-11-29 05:47:40 UTC, after the commit's 2026-11-29 04:32 UTC, so the binary is at HEAD. Every cell started its server from the copy |
| Harness | `eqbench`, the copy used by EQ's and ET's closes (`sha256` `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50`); `git diff 7328873d0 HEAD -- tools/eqbench/src` is empty, so its source is unchanged since EQ's close. Scenario 5, seed 1, `--set terminals=<t> warehouses=8 seconds=40 alone=50 warmup=10`; driver script `cell.sh` in the archive; how to read the harness: `tools/eqbench/README.md` |
| KDS configuration | `cores` = 2, 4, 8 or 16 as the row says, `durability = group`, **`buffer_pool_frames = 262144`** (fixed across cells), every other key default; a fresh server and data file a run (`kds.conf` per run in the archive) |
| CPU placement | Host: Intel Core Ultra 7 270K Plus, 24 CPUs, **CPUs 0 to 7 are P-cores (5.4 to 5.5 GHz), 8 to 23 are E-cores (4.7 GHz)**, governor `powersave`. The server (every thread, `taskset`) on CPUs 0 to N-1 for N cores: 2 cores on 0-1, 4 on 0-3, 8 on 0-7 (all P-cores), **16 on 0-15, so the 16-core cell puts 8 reactors on E-cores**. The harness on CPUs 16 to 23 (E-cores) in every cell, so it is the same across the series and never shares a CPU with the server |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T $HOME`); data file and WAL under `~/bench-runs/core-scaling/runs/<cell>/data/`, never tmpfs |
| Build type | Release |
| Port | 15801 (chosen; not the default) |
| Host load, per run | `host.txt` in the archive: 1-minute load 1.99 to 6.35 at each run's start (the run's own client threads are in later readings), **no build or test process in any cell**. Another project's PostgreSQL, SQL Server, Oracle and `kds_server` containers and a `kds_server` of another project were up throughout and idle. The quiet-gate wait was 0 |
| Order | Series A cells 2, 4, 8, 16 cores first, then series B 2, 4, 8, 16; a second round of A8, A16, B2, B4, B8, B16 followed, A8's failing and being re-run once more last (`status` in the archive). Not interleaved: the order is in the cell names |
| Verification | Every run that finished returned 0 and **passed all five of scenario 5's consistency checks** (14 of 14). `transactions_failed` was 0 in 10 runs and 1, 1, 3 and 3 in four (a transaction that lost 5 retries to write conflicts; column "failed" below) |
| Rule | Throughput is the mix phase's `throughput_ops` over 40 s (a transaction a count, all five kinds). Percentiles are the mix's all-kinds latency per run. spread = (max - min) / mean over the runs of a cell. A difference smaller than the spread of the cell it is read against is not a finding |
| Time | 19 minutes of runs plus 35 s of build; the 20-minute stage budget held. No quiet-gate hold |

## Design

Two series, because one terminal count cannot tell a core effect from a
load effect:

| series | terminals | what it asks |
|---|---|---|
| **A**, matched | 2 per core: 4, 8, 16, 32 | does throughput follow the cores when each core gets the same offered load |
| **B**, saturated | 32 at 2, 4, 8, 16 cores | does a fixed, heavy offered load run faster on more cores (rule 4b: find the limit) |

A16 and B16 are the same configuration (16 cores, 32 terminals), so
**A16 and B16 are repeats: four runs of one cell** give the noise floor from
inside the run. Scale is the scenario's: **8 warehouses**, 10 districts
each, 1,000 customers a district, 10,000 items, 1,000 initial orders a
district (841,081 order lines after the load); terminal `t` homes on
warehouse `1 + t mod 8`. Eight warehouses and not more because the
harness's closing check prepares two named statements a warehouse on one
session and a KWP session holds 64 (a 16-warehouse run panicked there with
"this session already holds 64 named statements"; the driver is unmodified,
as `bench/README.md` requires). **Rule 9's row-set sweep (200, 1K, 10K) was
not run**: the scenario has one scale and a core sweep was the question; the
size a wait scales with here is the warehouse count, which was not varied.

## The finding: throughput stops at 4 cores' worth, and the cores added after it find nothing to do

Series A is the clean reading: each core gets two terminals, and the
speedup stops after the first doubling.

| cores | terminals | runs, tps | mean tps | speedup vs 2 cores | efficiency vs 2 cores | spread |
|---|---|---|---|---|---|---|
| 2 | 4 | 1,966 | 1,966 tps | 1.00x | 100 % | 1 run |
| 4 | 8 | 3,376 | 3,376 tps | 1.72x | 86 % | 1 run |
| 8 | 16 | 3,540 and 3,530 (A8, A8c) | 3,535 tps | 1.80x | 45 % | 0.3 % |
| 16 | 32 | 3,795 and 3,355 (A16, A16b) | 3,575 tps | 1.82x | 23 % | 12 % |

The 2 to 4 step (+72 %) is far outside every spread measured; the 4 to 8
(+5 %) and 8 to 16 (+1 %) steps are inside the 12 % that two identical
16-core runs differ by. **The plateau is reached at 4 cores and 8 terminals
and everything after it is queueing.**

Series B holds 32 terminals and the plateau shows from the other side: the
cores are free, the load is not.

| cores | terminals | runs, tps | mean tps | vs 2 cores | spread |
|---|---|---|---|---|---|
| 2 | 32 | 3,457 and 2,883 (B2, B2b) | 3,170 tps | 1.00x | 18 % |
| 4 | 32 | 3,157 and 4,142 (B4, B4b) | 3,650 tps | 1.15x | 27 % |
| 8 | 32 | 3,625 and 3,497 (B8, B8b) | 3,561 tps | 1.12x | 4 % |
| 16 | 32 | 3,091, 3,814, 3,795 and 3,355 (B16, B16b, A16, A16b) | 3,514 tps | 1.11x | 21 % |

**No row of series B differs from another by more than the spreads of the
cells compared** (the floor of this run is 27 %: B4's two runs). Read as
point estimates the rate rises 11 to 15 % from 2 cores to any larger count
and is flat after; read against the floor, 2 cores and 16 cores are the same
number. A cell at 2 cores with 32 terminals already reads 3,170 tps, 90 %
of what 16 cores reads.

## What bounds it: not CPU, not the harness

| cell (first run) | cores | terminals | server CPU used (derived: CPU per op x tps) | share of the cores granted | server CPU per op | harness CPU per op |
|---|---|---|---|---|---|---|
| A2 | 2 | 4 | 0.59 cores | 30 % | 298 us | 125 us |
| A4 | 4 | 8 | 1.20 cores | 30 % | 354 us | 119 us |
| A8 | 8 | 16 | 2.10 cores | 26 % | 593 us | 113 us |
| A16 | 16 | 32 | 4.18 cores | 26 % | 1,101 us | 100 us |
| B2 | 2 | 32 | 0.95 cores | 48 % | 276 us | 114 us |
| B4 | 4 | 32 | 1.21 cores | 30 % | 385 us | 129 us |
| B8 | 8 | 32 | 2.46 cores | 31 % | 679 us | 112 us |
| B16 | 16 | 32 | 3.33 cores | 21 % | 1,077 us | 104 us |

**No cell approached a CPU limit** (rule 4b): the busiest used 48 % of its
cores and most 21 to 31 %. The harness at 100 to 129 us a transaction and
3,500 tps is 0.4 of its 8 CPUs, so the client does not bound it either.
The server's CPU per transaction rises 3.7x from 2 to 16 cores while
throughput is flat: the extra cores burn CPU without carrying work, and
this run does not say where (reactor idle polling or cross-core kicks are
the candidates, unverified; the check is `sys.ash` or a perf profile on a
16-core idle server).

The wait breakdown says what does bound it. Per transaction, the engine's
own wait classes (`sys.wait_stats` as read by the harness: class `Commit` is
`commit.wal_flush`, class `Application` is the lock wait) divide the mean
latency, and the remainder is execution, socket round trip and the
reactor's run queue:

| cell | cores | terminals | mean latency | commit wait | of mean | lock wait | of mean | execution | remainder (derived) | commit waits a run | mean one |
|---|---|---|---|---|---|---|---|---|---|---|---|
| A2 | 2 | 4 | 2,035 us | 1,364 us | 67 % | 0 us | 0 % | 145 us | 489 us | 74,245 | 1,445 us |
| A4 | 4 | 8 | 2,370 us | 1,552 us | 65 % | 0 us | 0 % | 233 us | 546 us | 127,677 | 1,642 us |
| A8 | 8 | 16 | 4,519 us | 2,999 us | 66 % | 82 us | 2 % | 595 us | 801 us | 133,537 | 3,181 us |
| A16 | 16 | 32 | 8,432 us | 5,064 us | 60 % | 652 us | 8 % | 1,368 us | 1,295 us | 142,298 | 5,403 us |
| B2 | 2 | 32 | 9,256 us | 5,292 us | 57 % | 682 us | 7 % | 1,476 us | 1,806 us | 134,166 | 5,455 us |
| B4 | 4 | 32 | 10,136 us | 7,100 us | 70 % | 545 us | 5 % | 1,032 us | 1,459 us | 119,387 | 7,510 us |
| B8 | 8 | 32 | 8,826 us | 5,718 us | 65 % | 574 us | 7 % | 1,093 us | 1,441 us | 136,430 | 6,079 us |
| B16 | 16 | 32 | 10,352 us | 7,107 us | 69 % | 609 us | 6 % | 1,312 us | 1,324 us | 116,109 | 7,569 us |

(The "commit wait" column is the class total over the phase's operations and
the "mean one" is `commit.wal_flush`'s total over its count; the two differ
because about 8 % of operations are reads that never wait. The remainder
subtracts the harness's `parse_optimise`, 36 to 55 us, with the rest; the
columns overlap where a lock wait sits inside an execution, so the shares
are the engine's accounting and not an exact partition. First run of each
cell; the second runs' figures are in the archive's JSON.)

Three readings follow:

1. **The commit wait is 57 to 70 % of a transaction and tracks the terminal
   count, not the core count.** At 32 terminals one commit waits 5.5 ms (2
   cores), 7.5 ms (4), 6.1 ms (8) and 7.6 ms (16); at 4, 8, 16, 32
   terminals it waits 1.4, 1.6, 3.2 and 5.4 ms. By Little's law a closed
   loop of `t` terminals at throughput `X` has mean latency `t / X`: 32 /
   3,500 = 9.1 ms, matching the 8.4 to 10.4 ms measured. **A fixed rate
   (about 3.5k transactions a second, about 285 us each) is being served,
   and every terminal past the eighth only lengthens the queue.**
2. **That fixed rate is the same at 2 and 16 cores, so the resource is one
   the cores share.** The design has exactly one candidate on this path:
   `docs/spec/wal.md` (§6, the stream and its sync gate) says the log is one
   stream for the instance, every other core appends under its latch, and
   "one device sync at a time" runs through one gate. The data fit that
   reading; **this run did not isolate it** (the syncs a second, the batch
   a sync carries and the stream latch's wait were not read), so it is a
   hypothesis. The check is a delta of `SHOW META`'s `wal_syncs` over a
   cell, which would give the group size, and the same cells at
   `durability = relaxed` to take the sync out.
3. **Row contention is a second, later effect, not the first bound.**
   Lock waits are 3 in 135,037 operations at A4 (8 terminals, plateau
   already reached) and 15,493 at A8, 59,736 at A16 (0.39 a transaction,
   1.7 ms each, 8 % of latency). Eight warehouses with a hot `w_ytd` row
   each and 80 district rows meet 32 terminals; at 8 terminals they do not.
   Whether a larger warehouse count would move the plateau is **not
   measured** (the harness's closing check refuses more than 8 warehouses,
   above).

## Latency, every run

Mix phase, all five transaction kinds, 40 s a run, closed loop. p0 is the
fastest transaction (an order-status read, 73 to 136 us at every cell: the
floor does not move with cores); the body and tail grow with the queue.

| run | cores | terminals | tps | ops | p0 | p25 | p50 | p95 | p99 | failed |
|---|---|---|---|---|---|---|---|---|---|---|
| A2 | 2 | 4 | 1,966 tps | 78,623 | 73 us | 379 us | 853 us | 11,254 us | 14,160 us | 0 |
| A4 | 4 | 8 | 3,376 tps | 135,037 | 73 us | 421 us | 991 us | 11,309 us | 14,698 us | 0 |
| A8 | 8 | 16 | 3,540 tps | 141,621 | 83 us | 688 us | 1,732 us | 13,901 us | 22,880 us | 0 |
| A8c | 8 | 16 | 3,530 tps | 141,200 | 76 us | 667 us | 1,649 us | 14,203 us | 26,428 us | 0 |
| A16 | 16 | 32 | 3,795 tps | 151,815 | 86 us | 1,817 us | 3,976 us | 18,579 us | 44,237 us | 0 |
| A16b | 16 | 32 | 3,355 tps | 134,231 | 77 us | 1,955 us | 4,227 us | 19,461 us | 53,032 us | 1 |
| B2 | 2 | 32 | 3,457 tps | 138,285 | 95 us | 2,500 us | 4,956 us | 21,935 us | 48,408 us | 0 |
| B2b | 2 | 32 | 2,883 tps | 115,432 | 136 us | 2,763 us | 5,190 us | 24,660 us | 78,079 us | 1 |
| B4 | 4 | 32 | 3,157 tps | 126,282 | 102 us | 1,832 us | 3,999 us | 20,986 us | 90,979 us | 0 |
| B4b | 4 | 32 | 4,142 tps | 165,683 | 93 us | 1,738 us | 3,781 us | 16,503 us | 58,677 us | 3 |
| B8 | 8 | 32 | 3,625 tps | 145,035 | 83 us | 1,861 us | 4,116 us | 18,404 us | 62,124 us | 0 |
| B8b | 8 | 32 | 3,497 tps | 139,920 | 86 us | 1,806 us | 3,947 us | 19,186 us | 88,965 us | 0 |
| B16 | 16 | 32 | 3,091 tps | 123,652 | 77 us | 1,862 us | 3,903 us | 22,256 us | 85,347 us | 0 |
| B16b | 16 | 32 | 3,814 tps | 152,602 | 74 us | 1,779 us | 3,918 us | 18,464 us | 44,138 us | 3 |

Two shapes in it. **p25 and p50 follow the terminal count** (A series: p50
853, 991, 1,732, 4,000 us at 4, 8, 16, 32 terminals; B series p50 3.8 to
5.2 ms at every core count): Little's law again, the body of the
distribution is the queue. **The tail does not shrink with cores**: p99 at
32 terminals is 44 to 91 ms at every core count, with the widest at 4 and 8
cores (91 and 89 ms) and the narrowest in B16b and A16 (44 ms); whether the
tail is the cadence checkpoint, a roll or conflict retries is not
separated here. Per kind, `payment`'s p50 is 393 us at A2 and 2.1 to 3.3
ms at 32 terminals; `new-order`'s is 1.3 ms at A2 and 5.3 to 7.9 ms at 32
terminals (archive JSON, `kinds`).

## Unexplained and incomplete

| item | what | status |
|---|---|---|
| **A8b failed** | The server process took its clean shutdown path about 3 s into the 40 s mix (its `stdout.log` final line `stopped; 37339 pages persisted` was written at 05:59:42 UTC, the mix began at 05:59:39, `cell.sh`'s kill came at 06:00:19 and reached no process), closing all 17 connections: 12 terminals saw `Connection reset by peer`, 4 and the profiler `KDS closed the connection`, then 14.4 M `Broken pipe` lines (661 MiB) until the mix ran out; the harness panicked, rc 101, no JSON. `kds.log` at `warn` holds only `TXN_CONFLICT` warnings and the setup's `DROP TABLE` refusals; a signal stop and a client `STOP` log at `Info` only | **Cause not found.** One failure in 15 runs, at 8 cores / 16 terminals; the re-run (A8c) completed and matches A8 within 0.3 %. Filed as `docs/inflight/bugs/server-drops-every-connection-mid-mix.md` (what made `Serve()` return; check: `log_level = info` and an audit rule on `kill`/`tgkill`) |
| `failed` transactions | 4 runs (A16b, B2b, B4b, B16b: 1, 1, 3 and 3) lost 5 retries to write conflicts and gave up; 0 of 10 other runs did. All five consistency checks still passed | Counted; at most 3 in about 150,000 transactions |
| cores 16 on E-cores | The 16-core cells run 8 reactors on E-cores (4.7 GHz against 5.4) | The only cells with E-cores under the server; A16's and B16's spread (12 %, 21 %) is not separable from it in this run |

## What was cut

- **PostgreSQL** was not run (floor optional per the task; it would have
  consumed the budget): the floor was not measured for this shape.
- **No prior kdbs number for this shape** was found under `bench/v3.5.1/`
  (the EQ and ET closes ran scenario 5 at `cores = 1`, one terminal or the
  mix, by a different harness configuration), so this file is the baseline
  the next core-scaling run is read against.
- **Rule 9's size sweep** (above), **`durability = strict`** (every cell is
  `group`; the plateau's candidate cause is the sync path, so `strict` and
  `relaxed` are the next two cells to run), **a second round of A2 and A4**
  (one run each: the 2 to 4 step rests on a single pair of runs, its spread
  is not measured) and **the wait stats were read from the harness's
  profile, not from a post-run `SHOW META`** (the server was killed after
  the harness exited).
- The 20-minute budget was held without cutting the series themselves:
  14 completed runs, one failed.

## What the run teaches

- **KDS at `group` does not scale this order-entry mix past 4 cores, and
  the limit is a wait, not a core**: a server using 21 to 48 % of its CPUs
  and a client using 0.4 of 8 reach the same 3.5k tps at 4 and at 16 cores.
  This is the first multi-core data point for scenario 5 in the tree, and
  it is not the shape the "one reactor per core, share nothing" design in
  `docs/spec/sched.md` §3 promises for a workload of independent
  transactions: **independent warehouses did not add throughput past the
  fourth core.** The cause is not shown by this run; the ranked candidate
  is the single log stream's sync path, the second the hot rows.
- **Adding cores to a loaded server costs CPU and buys nothing**: CPU per
  transaction is 276 to 298 us at 2 cores and about 1,100 us at 16, flat
  tps. An operator choosing `cores` for this shape should choose 4.
- **Extra terminals past `2 x cores`, or past 8 in total, buy latency
  only**: p50 rises 853 us to 4.0 ms between 4 and 32 terminals at the same
  tps ceiling.
- **Next measurements, in order**: (1) `wal_syncs` and `wal_sync_synced`
  deltas over a 4-core and a 16-core cell; (2) the same cells at
  `durability = relaxed`; (3) a harness fix for the 64-statement limit,
  then 32 warehouses; (4) A8b's failure. Each one splits the candidate
  causes above.

## Reproduce

```
cp build-release/kds_server ~/bench-runs/core-scaling/bin/kds_server   # Release, at HEAD
~/bench-runs/core-scaling/cell.sh <tag> <cores> <cpus 0..N-1> <terminals> 40 8
```

`cell.sh` (in the archive) writes `kds.conf` (`cores`, `durability = group`,
`buffer_pool_frames = 262144`, port 15801), starts the server pinned with
`taskset`, and runs `taskset -c 16-23 eqbench --engine kds --kds-durability
group --scenario s5 --seed 1 --set terminals=<t> --set warehouses=8 --set
seconds=40 --set alone=50 --set warmup=10`.

Raw files: `bench/v3.5.1/archive/core-scaling-v3.5.1-120-g4ca8ec4ea/<run>/`
(`out.json`, `host.txt`, `rc`, `stderr`, `kds.conf`), with `cell.sh`,
`runall.sh`, `runall2.sh` and `status` beside them.
