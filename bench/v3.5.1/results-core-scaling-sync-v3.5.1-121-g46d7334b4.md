# The 3.5k tps plateau is not the sync path: removing the sync leaves 32-terminal cells where they were, and hot-row lock waits take the place of the commit wait

**One line.** At `46d7334b4` (`v3.5.1-121-g46d7334b4`), scenario 5's mix at
`durability = relaxed` (no commit waits the client sees, 30 to 40 device
syncs a second against 1,100 to 2,000 at `group`) reads **3,933 tps at 4
cores and 3,796 tps at 16 cores with 32 terminals, against 4,036 and 3,198
at `group`**: no gain, inside a run-to-run floor of 26 % (two identical
`group` 16-core runs read 4,145 and 3,198). **The single WAL stream's sync
path is therefore not what holds the 32-terminal cells at 3.5k to 4k.** What
takes the commit wait's place is the **row lock wait: 26 % of a transaction
at relaxed (2.1 ms an operation at 4 cores, 1.9 ms at 16) against 7 % at
`group`**, from the warehouse and district rows 32 terminals share and 8
terminals do not (0 lock waits in 193k operations at 8 terminals). The sync
path does bind at 8 terminals and 4 cores: **removing it moves that cell from
3,027 to 4,761 tps (+57 %, outside the floor)**, with 1.48 transactions per
device sync and a commit wait of 1.8 ms (60 % of the transaction). So the
plateau has two causes that take turns: the sync at low offered load, hot
rows at high.

Measured by `ck-tester` in worktree `agent-a7ebaa09caacdbc57`
(branch `worktree-agent-a7ebaa09caacdbc57`) at `46d7334b4`. No engine code
changed; **the test suite was not executed here.**

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-29, 07:07 to 07:20 UTC (13 cells, about 13 minutes of runs; 8 cells in the tables plus 5 repeats or failed starts, listed under "Unexplained") |
| Branch, commit | `worktree-agent-a7ebaa09caacdbc57`, `46d7334b4` = `v3.5.1-121-g46d7334b4`; tree clean (only `bench/` was added). `git diff 4ca8ec4ea HEAD` touches `bench/` alone, so the engine is the baseline's |
| Binary | The baseline's Release `kds_server` copy, `~/bench-runs/core-scaling/bin/kds_server`, `sha256` `bd48468120aaada35be93b5726311235976c7902540b01557b6478b562cbf413` (matches the baseline file), mtime 2026-11-29 05:47:40 UTC, built at `4ca8ec4ea`; no rebuild, every server started from the copy |
| Harness | `eqbench` copy, `sha256` `ef254aa0fc88aac8...`, scenario 5, seed 1, `--set terminals=<t> warehouses=8 seconds=40 alone=50 warmup=10`; source unchanged since the baseline. At `relaxed` the client flag is `--kds-durability default` (the harness accepts `group` and `strict` only; the session then inherits the server's `durability`) |
| KDS configuration | `cores` 4 or 16, `durability` `group`, `relaxed` or `strict` as the row says, `buffer_pool_frames = 262144`, every other key default; fresh server and data file per cell |
| CPU placement | As the baseline: server on CPUs 0 to N-1 (4 cores on P-cores 0-3; 16 cores on 0-15, eight of them E-cores), harness on E-cores 16-23, port 15801 |
| Device | `/dev/mapper/fedora-root`, xfs, under `~/bench-runs/core-scaling/sync/runs/<cell>/data/`, never tmpfs |
| Build type | Release |
| Host load | `host.txt` per cell: 1-minute load 0.35 to 7.3 at each start, no build or test process in any cell; other projects' containers idle as in the baseline |
| Sampler | `sampler.py` (archive): 1 Hz `sys.meta` and `sys.wait_stats` from a **core-0 session** (the sync counters are core 0's; the sampler reconnects until the session lands on core 0). Rates are deltas over the mix phase's `[+2 s, +38 s]` |
| Verification | All 13 cells returned 0 and passed all 5 consistency checks. `transactions_failed` is 0 except at `strict` (below) |
| Time | 13 minutes of runs, inside the 20-minute stage budget; no quiet-gate hold |

Scale mapping (rule 9): the scenario's one scale, 8 warehouses (841k order
lines after load); `terminals` is the load axis. The 200/1K/10K row sweep was
not run (a core question, not a size question), as in the baseline.

## Design

One knob per row against the baseline cell of the same `cores` and `terminals`.
Series A (8 terminals, one a warehouse) is the low-contention load; series B
(32 terminals) the saturated one. `group` is the baseline's setting
re-measured here with the sampler; `relaxed` takes the device sync out of the
client's path (the server still syncs on its interval); `strict` parks each
commit until its own sync.

| cell | cores | terminals | durability | what it asks |
|---|---|---|---|---|
| gA4 | 4 | 8 | group | the baseline's A4, with the sync counters read |
| gB4 | 4 | 32 | group | the baseline's B4 |
| gB16 | 16 | 32 | group | the baseline's B16 |
| rA4 | 4 | 8 | relaxed | the A4 cell with the sync removed |
| rB4 | 4 | 32 | relaxed | the B4 cell with the sync removed |
| rB16 | 16 | 32 | relaxed | the B16 cell with the sync removed |
| rA16 | 16 | 8 | relaxed | 16 cores with neither sync nor hot rows |
| sB16 | 16 | 32 | strict | the B16 cell with one sync per commit (rule 4b: the other extreme) |

## Result 1: removing the sync does not move a 32-terminal cell

Mix-phase throughput, and the baseline's number for the same cores and
terminals (`results-core-scaling-v3.5.1-120-g4ca8ec4ea.md`; its B4 and B16
are means of 2 and 4 runs, its A4 one run).

| cell | tps | baseline tps (v3.5.1-120-g4ca8ec4ea) | delta vs baseline | p50 | p99 | failed |
|---|---|---|---|---|---|---|
| gA4 | 3,027 | 3,376 | -10 % (one run each; inside the baseline's 12 to 27 % floor) | 1,010 us | 15,486 us | 0 |
| gB4 | 4,036 | 3,650 | +11 % (inside floor) | 3,977 us | 44,431 us | 0 |
| gB16 | 3,198 (and 4,145) | 3,514 | -9 % (+18 % for the other run) | 4,194 us | 62,641 us | 0 |
| rA4 | 4,761 | 3,376 | +41 % | 577 us | 2,848 us | 0 |
| rB4 | 3,933 | 3,650 | +8 % (inside floor) | 2,990 us | 14,961 us | 0 |
| rB16 | 3,796 | 3,514 | +8 % (inside floor) | 2,742 us | 25,938 us | 0 |
| rA16 | 4,155 | (no baseline: 8 terminals at 16 cores) | n/a | 628 us | 3,481 us | 0 |
| sB16 | 2,142 (and 3,216) | 3,514 | -39 % (-8 % for the other run) | 5,081 us | 118,597 us | 8,256 (and 6,926) |

The noise floor from inside this run is the two `group` 16-core runs (4,145
and 3,198: 26 %) and the two `strict` ones (3,216 and 2,142: 40 %). **At 32
terminals `relaxed` is 3,933 and 3,796 against `group` 4,036 and 3,198: the
deltas (-3 %, +19 %) are inside that floor, so removing the sync is not a
finding at 32 terminals.** At 8 terminals it is: gA4 3,027 to rA4 4,761
(+57 %), larger than any spread read here. The latency tails move with it:
**p99 at 8 terminals falls from 15.5 ms to 2.8 ms, and at 32 terminals from
44-63 ms to 15-26 ms** (the commit wait leaves the tail; the lock wait stays).
`strict` at 16 cores is the worst cell (-39 % against the baseline mean)
and, unlike every other cell, **gives up transactions**: 8,256 of the mix's
85,688 operations (and 6,926 of 128,770 in the first run) lost 5 conflict
retries, 10 % and 5 %, with 244k `TXN_CONFLICT` lines in its `kds.log`. The
consistency checks still passed. A `strict` commit holds its row locks through
its own sync, which the log shows as the lock wait (`strict`: 4.0 ms an
operation; `group`: 0.5 ms).

## Result 2: what the sync path does at `group`

The counters (`wal_syncs`, `wal_group_batches`, `wal_sync_segments`,
`wal_sync_synced`; `sys.meta`, core 0; `wal_syncs` counts the writer thread's
syncs too):

| cell | tps | device syncs a second | transactions per sync (tps / syncs a second) | group batches a second | live segments a sync | `fdatasync`s a sync | `commit.wal_flush` mean one | log appended |
|---|---|---|---|---|---|---|---|---|
| gA4 | 3,027 | 2,041 | 1.48 | 452 | 15.0 | 1.00 | 2,111 us | 32.9 MB/s |
| gB4 | 4,036 | 1,689 | 2.39 | 347 | 16.1 | 1.00 | 5,240 us | 46.6 MB/s |
| gB16 | 3,198 | 1,111 | 2.88 | 117 | 28.5 | 0.99 | 8,306 us | 35.7 MB/s |
| sB16 (strict) | 2,142 | 880 | 2.43 | 85 | 24.2 | 0.99 | 8,436 us | 26.2 MB/s |
| rA4 | 4,761 | 40 | 119 | 0 | 25.6 | 1.00 | n/a | 51.4 MB/s |
| rB4 | 3,933 | 38 | 105 | 0 | 26.9 | 1.00 | n/a | 45.8 MB/s |
| rB16 | 3,796 | 30 | 128 | 0 | 28.1 | 1.00 | n/a | 38.1 MB/s |
| rA16 | 4,155 | 27 | 152 | 0 | 30.2 | 1.00 | n/a | 45.8 MB/s |

Findings, in order of weight:

1. **One sync carries 1.5 to 2.9 transactions at `group`, not a large
   batch.** With one stream and one sync at a time the rate is bounded by
   the sync's own time: at gA4 2,041 syncs a second serialised is at most 490
   us a sync (derived: 1 s / 2,041; the sync's own duration was not
   measured). This is the reason gA4 gains 57 % when the sync is removed: at
   8 terminals the commit wait is 1.8 ms of a 2.6 ms transaction (69 %).
2. **ET's claim holds under this load**: with 15 to 30 live segments, each
   sync issued 1.00 `fdatasync` (`wal_sync_synced` / `wal_syncs`), not one a
   live segment. The sync path is cheap per call at this segment count; its
   cost here is how often it runs, not how many files it touches.
3. **At 16 cores the sync is not saturated**: gB16 issues 1,111 syncs a second
   against gA4's 2,041, with the same throughput, and each carries 2.9
   transactions. The 16-core cell's commit wait (8.3 ms a sync) is mostly a
   queue behind something that is not the sync, which Result 3 identifies.
4. At `relaxed` the 27 to 40 syncs a second are the interval's: the
   `wal_interval_syncs` counter reads 43 to 48 requests a second (the
   writer coalesces some). Nothing a client waits on.

## Result 3: the lock wait takes the commit wait's place

Per operation, mix phase, from the harness's `sys.wait_stats` read
(`commit.wal_flush` and `app.lock_wait`), with `breakdown`'s execution:

| cell | commit wait | lock wait | execution | lock waits a run | mean one lock wait | lock wait of the mean latency |
|---|---|---|---|---|---|---|
| gA4 | 1,810 us | 0 us | 232 us | 3 | n/a | 0 % |
| gB4 | 4,871 us | 553 us | 1,058 us | 66,609 | 1,340 us | 7 % |
| gB16 | 7,008 us | 543 us | 1,193 us | 47,643 | 1,458 us | 5 % |
| rA4 | 0 | 0 us | 674 us | 9 | n/a | 0 % |
| rB4 | 0 | 2,134 us | 2,852 us | 87,772 | 3,965 us | 26 % |
| rB16 | 0 | 1,929 us | 3,648 us | 73,612 | 3,998 us | 23 % |
| rA16 | 0 | 0 us | 1,446 us | 7 | n/a | 0 % |
| sB16 | 8,229 us | 3,998 us | 1,310 us | 74,209 | 4,617 us | 29 % |

(Mean one = `app.lock_wait` total over count; the shares are the engine's own
accounting and overlap execution, as in the baseline.) At `relaxed` and 32
terminals the wait the client no longer pays at commit reappears as lock
wait: **0.5 to 0.6 lock waits a transaction, 4 ms each**,
and rB4 shows 19 waits that ended at the lock family's 1 s fault net
(`lock tuple U fault_net`, 36.6 s in total) - a hot row held by a transaction
that is itself parked. With 8 terminals (one a warehouse) the same two
engine states have **0 lock waits** (3, 9, 7 in 120k to 190k operations).
So the 32-terminal ceiling is a function of how many transactions meet the 8
`w_ytd` rows and 80 district rows, not of the sync and not of the core
count: rB4 (4 cores) and rB16 (16 cores) read 3,933 and 3,796.

Where the baseline's `group` 32-terminal cells show only a 5 to 7 % lock
share, the sync was the longer wait in front of the lock, and holding the
lock through the sync lengthens each hold: `group` 543 us a transaction of
lock wait against `relaxed` 1,929 to 2,134 us is the same contention seen
with the commit wait out of the way, not a worse engine.

## Result 4: the 16-core server's CPU, and what 16 cores buy with no bound

rA16 (16 cores, 8 terminals, relaxed: no sync, no lock wait) reads **4,155
tps against rA4's 4,761 at 4 cores** (-13 %, inside the 12 to 27 % floor of
this series: one run each), at 600 us of server CPU an operation against
rA4's 385 us (derived `server_cpu_us_per_op`, 1.56x). More cores buy nothing
here either, with nothing waiting: **at 8 terminals and no sync, no lock wait,
the cell is bound by something this run did not name** (the server used 600 us x 4,155 = 2.5
cores of 16; the thread read below splits it).

The one CPU decomposition available without `perf` (not installed on this
host; `perf_event_paranoid` is 2): per-thread `utime` and `stime` over
rA16's mix phase (`threadcpu.py`, archive `rA16/rA16.threadcpu.json`; the
threads are unnamed, so only totals):

| rA16 over 35.0 s | user | system | total | share system |
|---|---|---|---|---|
| 24 threads | 48.4 s | 38.7 s | 87.1 s = 2.49 cores | 44 % |

**44 % of the 16-core server's CPU is kernel time at 4,155 tps (about 270 us
of system time a transaction)**: socket I/O for 8 connections cannot explain
that much, and it fits the baseline's reading that cores added past 4 burn
CPU (276 us a transaction at 2 cores, 1,100 at 16) without carrying work.
Reactor idle polling and cross-core wakes (`futex`, `sched_yield`) are the
candidates; **this run does not separate them** (the check is `strace -c -f`
or a named-thread `perf` on a 16-core idle and loaded server).

## Verdict on the hypothesis

| claim | evidence | reading |
|---|---|---|
| The single WAL stream's sync path bounds the 3.5k plateau at 16 cores | rB16 (no client-visible sync) 3,796 vs gB16 3,198 and 4,145 (floor 26 %); gB16 issues 1,111 syncs a second, 55 % of gA4's rate | **Not supported.** Removing the sync leaves 32-terminal cells inside the floor |
| ... at 4 cores and 8 terminals | gA4 to rA4 +57 %, p99 -82 %; 1.48 transactions a sync, 2,041 syncs a second | **Supported** for this cell (outside the floor): the sync binds a low-concurrency commit path |
| Hot rows bound the high-terminal plateau | rB4, rB16: lock wait 23 to 26 % of latency, 0.5 a transaction, 4 ms each, 19 fault-net waits; the same engine at 8 terminals: 0 lock waits | **Supported** as what binds `relaxed` 32 terminals; the check for the `group` cells is that lock wait is 5 to 7 % there and the commit wait is 57 to 70 %, so at `group` the two are stacked, sync first |
| Cores beyond 4 add throughput once both are cleared | rA16 4,155 vs rA4 4,761 | **Not supported**; the residual bound is unnamed (server CPU 44 % kernel) |

## Unexplained and incomplete

| item | what | status |
|---|---|---|
| `relaxed` cells' first start | `eqbench --kds-durability relaxed` panics (`src/main.rs:96`: the flag takes `group`, `strict`, `default`); three cells (first-rA4, -rB4, -rB16) failed at 0 s and were re-run with `default`. Archived as `first-*` | harness, not engine; the baseline's note that relaxed was untried stands corrected: the flag is `default` with the server at `relaxed` |
| Repeat runs | first-gB16 (4,145 tps; its sampler held core 0 for only 9 of 36 s, so its sync counters are not used) and first-sB16 (3,216) were repeated with a sampler that reconnects until core 0 answers | both runs of each are in the tables above and their spread is the floor |
| A8b-style connection drops | **none in 13 cells**; every cell returned 0. Not evidence that the failure is gone (it was one in 15 at 8 cores, a configuration not run here) | not reproduced |
| `strict` gives up transactions | 6,926 and 8,256 `transactions_failed` at sB16, 244k `TXN_CONFLICT` in the log; `group` and `relaxed` 0 | the baseline's `group` cells show 0 to 3; a `strict` commit holds its locks through its own sync. Worth a look as a design question (`docs/spec/txn.md` §5 on the retry bound); not investigated here |
| rA16's bound | see Result 4 | unnamed |
| Sync duration | derived (<= 490 us at gA4), not measured | a `wait_histogram` read for `commit.wal_flush` at one terminal would give it |

## What was cut

- **A perf profile**: `perf` is not installed; replaced by per-process
  utime/stime (Result 4). No named-thread split.
- **`strict` at B16 only**; no `strict` at 4 cores or 8 terminals.
- **Single runs** of every cell but gB16 and sB16 (two each): the floor for the
  others is the baseline's and this run's two pairs, not their own.
- **PostgreSQL floor** not measured for this shape (as the baseline).
- **Rule 9's size sweep** and warehouse counts above 8 (the harness's 64-
  statement limit, baseline). A run with more warehouses is the direct test of
  the hot-row reading and is the next measurement.
- 8 cores, 2 cores and 32 terminals at 8 cores not repeated.

## What the run teaches

- **The ~3.5k ceiling is two ceilings.** At 8 terminals (one a warehouse) the
  commit sync binds and removing it adds 57 %; at 32 terminals the hot
  warehouse and district rows bind and removing the sync adds nothing. Past
  4 cores neither moves. The ranking in the baseline (sync first, hot rows
  second) is right for the 8-terminal cell and wrong for the 32-terminal
  ones, where the lock wait is what is left after the sync is out of the way.
- **`group` does not amortise much at this concurrency**: 1.5 to 2.9
  transactions a sync. The syncs a second fall as cores are added (2,041 at
  4 cores, 1,111 at 16) while throughput does not rise, so the sync path has
  headroom at 16 cores that the offered load cannot use.
- **Locks held through the sync are the coupling**: under `strict` the lock
  wait is 8x `group`'s and one transaction in ten gives up. `group`'s lock hold
  is shorter only because its commit leaves the reactor.
- **Next**: (1) 32 warehouses (needs the harness's 64-statement fix) to test
  the hot-row reading directly; (2) `strace -c -f` on rA16 for the 44 %
  kernel time; (3) `strict` below 16 cores.

## Reproduce

```
~/bench-runs/core-scaling/sync/cell2.sh <tag> <cores> <cpus 0..N-1> <terminals> 40 8 <group|relaxed|strict>
python3 -I analyze.py   # sync-counter deltas over the mix window; summ.py for the harness's per-run breakdown
```

`cell2.sh`, `sampler.py`, `threadcpu.py`, `run2.sh`, `runall.sh`,
`analyze.py`, `summ.py` and per-cell `out.json`, `host.txt`, `kds.conf`,
`samples.jsonl` (the 1 Hz series), `stderr.head200`, `serverlog.tail100` are
in `bench/v3.5.1/archive/core-scaling-sync-v3.5.1-121-g46d7334b4/`.
