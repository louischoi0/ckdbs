# FN-S1a: the close driver with its server on P-cores and its clients on E-cores, one binary against itself

Measured on `wf-fn` at `a110d5e0c` (`v3.5.3-174-ga110d5e0c`), 2026-12-01
04:37 to 04:49 UTC (12 minutes), for
`instructions/v3.6.0/workorder-fn-scenario-5-above-one-core.md`, FN-S1's
close-driver arm (FN-R7, FN-Q7, FN-Q9). The engine is `a25bdd434`'s:
`a110d5e0c` adds the driver change and no engine source. **No delta is
taken**: A and B are one binary, and what is read is the spread a later
close inherits. The one earlier figure of this shape is FD's close
(`bench/v3.5.3/results-fd-close-v3.5.3-103-g8620282c9.md`, another engine
commit, a 20 s window): update-lit at one core read 4,305 / 7,724 / 13,046
statements a second in three rounds of one binary with p50 near 270 µs.
This file meets the same signature and names what makes it.

## The run

| | |
|---|---|
| KDS | Release `kds_server` built at `a25bdd434`, a copy under `~/bench-runs/fn/bin` (sha256 `aebaa33cfb339ac6…`), given as `--binA` and as `--binB`; `durability = group`, `buffer_pool_frames = 65536`, `log_level = warn`; a fresh data file a run on `/dev/mapper/fedora-root`, xfs |
| Driver | `tools/db_close.py` at `a110d5e0c`, 4 client threads of one CPython process over loopback TCP, port 15811 |
| Arms | `shared`: driver and server under `taskset -c 0-7`, the placement FD's and ED's closes ran. `split`: `--server-cpus 0-7 --client-cpus 8-23`, the server on the eight P-cores and the driver on the sixteen E-cores, no CPU shared (FN-R7). The server keeps the same eight CPUs in both arms, so the arms differ by where the driver runs and by nothing else |
| Cells | `select-pk:10000`, `update-lit:1000`, `insert:0` at `cores = 1` and 4 |
| Rounds | three each way, one round an invocation, interleaved (shared, split; split, shared; shared, split); each round runs A then B a cell, so a cell has 6 runs an arm. Round 3 ran with `--ash-last` (`ash_interval_ms = 100`) |
| FN-Q7's control | after the rounds, the `split` server with the driver on 4 E-cores (CPUs 8-11, one client a CPU) and on 1 (CPU 8, four clients a CPU): one round, the read and the update cell |
| Cut to fit the 20-minute stage budget (FN-R6) | three of the driver's seven default cells; a 6 s window after a 2 s warm-up, not 20 s after 3; no pressure cell, no recovery; the control one round and two cells |
| Host | the shared workstation, 8 P-cores (CPUs 0-7, 5.4 GHz) and 16 E-cores (CPUs 8-23, 4.7 GHz), governor `powersave` on every server CPU at every reading; load average 0.74 to 5.51 over the run, the driver's own a part of it; no build or test process at the launch, and none was looked for a cell (the driver records `/proc/loadavg` only - rule 4's process list is not met a cell) |
| Not measured | the other four default cells, the pressure cell and recovery; the cause of a stalled sync (below); `sys.wait_histogram` (the close driver does not read it) |

22 statements of 88 runs came back with another tag than their statement's
(`bad`), all in `update-lit` at `cores = 4`, at most 4 a run.

## What it shows

1. **The read cell measures the driver in every arm, and a share of the
   driver's CPUs does not show it.** `select-pk` reads 106.7k to 106.8k statements a
   second with the CPUs shared, 89.0k to 89.6k with the driver on sixteen
   E-cores, 115.5k to 116.1k with it on four and 91.5k to 92.5k with it on
   one (the medians at one and four cores), while the server's CPU a
   statement stays between 5.7 and 6.5 µs at one core. The rate moved 30 %
   with the driver's CPUs alone. The driver used 1.46 to 1.74 CPUs (an arm's
   mean; 1.04 and 1.11 in round 3's shared one-core runs) for its
   four threads wherever it had more than one CPU - one interpreter, its
   system calls overlapping - which is 10.5 to 10.6 % of sixteen CPUs, 43 % of four
   and 81 to 83 % of one. So for this driver FN-Q7's 85 % of the pinned CPUs
   is never reached by a cell that is driver-bound at every setting.
2. **Separating the CPUs steadies the read cell and does not steady the
   write cells.** Spread of the read cell's six runs: 12 % and 2 % shared, 4 %
   and 2 % split (the 12 % is round 3's two shared one-core runs, where the
   driver got 1.04 and 1.11 CPUs at a load average of 4.6 to 4.9); B over A inside a round is within 2.6 % either way. The
   write cells: 5 of 24 shared runs and 6 of 24 split runs fall below 0.85 of
   their cell's median, down to 1,194 statements a second against a median of
   11,975; B over A reaches -91.5 % shared and -63.6 % split, on one binary.
3. **A slow write run is a run whose commit waited longer for its sync, not
   one whose clients were slow.** Over the rounds and the control together, p50 stays between 222 and 301 µs in every
   write run; the mean moves, and in most slow runs p99 with it (444 to
   1,290 µs in a normal run of the rounds, 5,188 to 16,839 µs in a slow one; the
   control's two runs between, at 2,245 and 6,171 µs, are slower than their
   round's and above the 0.85 line or below it), while a few
   slow runs keep their p99 and carry their time in a handful of long stalls
   (a mean of 3,347 µs beside a p99 of 745 µs in the slowest). `commit.wal_flush` is 134 to 152 µs a
   statement in the normal one-core runs (175 µs in one 13 % below its
   median, above the 0.85 line) and 203 to 863 µs in the slow ones
   (3,305 µs in the slowest, at four cores); the device syncs of a window
   fall with the rate (41 thousand in 6 s, 12 thousand in the slowest
   one-core run) at 1.74 to 2.00 statements a sync throughout. The driver
   used 0.02 to 0.33 CPUs in these cells. **The order's §0 item 4 reads FD's
   three rounds as "the clients set the rate"; these runs do not support
   that reading**: the rate follows the sync, and what stalls a sync - the
   device under the host's other load, or the engine's writer - is not
   separated here. A slow run's server CPU a statement is 3 to 4 times a
   normal one's (65.6 µs against 15.5 µs at four cores); the longer wait
   does not explain that, and a fixed cost of the idle reactors spread over
   fewer statements (FN-S4) is a reading these runs do not test.
4. **Frequency.** With `powersave` the server CPUs' mean `scaling_cur_freq`
   reads 0.85 to 5.40 GHz at a window's start and 1.39 to 5.40 GHz at its end.
   An instant's mean over eight CPUs, of which a one-core server uses one or
   two, does not explain the slow runs: they occur at 1.2 and at 5.3 GHz.

**The floor a later close inherits** (reported; no bar is set, FN-Q9): a
read cell's rate is the driver's and is repeatable to about 3 % inside a
round in either placement, while its server CPU a statement is repeatable
to 2 %; a write cell's rate is not a figure a two-round A/B can carry in
either placement - one run in four to five stalls - and its p50 and its
server CPU a statement outside a stalled run are what repeat (p50 within
1 % at one core, shared). The split placement removes the sharing and
makes the read cell 16 to 17 % slower with the driver, which is the bound,
on E-cores; that the E-cores' clock is the reason is not isolated. It is
not adopted as a default here.

## Tables

### spread: one binary, every run of a cell in an arm

| cell | arm | runs | statements/s min / median / max | spread | p50 min / max | p50 spread | server CPU a statement min / max | client CPUs used | client share | server CPUs GHz, start / end (mean of means; lowest run) |
|---|---|---|---|---|---|---|---|---|---|---|
| insert-0-c1 | shared | 6 | 11,309 / 12,951 / 13,086 /s | 14 % | 267 / 270 µs | 1 % | 7.8 / 8.4 µs | 0.23 CPUs | 2.9 % | 3.47 / 4.26 GHz; 1.29 / 3.39 GHz |
| insert-0-c1 | split | 6 | 6,977 / 13,668 / 13,824 /s | 58 % | 253 / 260 µs | 3 % | 6.8 / 18.2 µs | 0.28 CPUs | 1.8 % | 2.78 / 2.26 GHz; 2.64 / 1.67 GHz |
| select-pk-10000-c1 | shared | 6 | 95,209 / 106,725 / 108,104 /s | 12 % | 34 / 42 µs | 23 % | 5.7 / 6.1 µs | 1.46 CPUs | 18.3 % | 3.91 / 4.25 GHz; 2.36 / 2.72 GHz |
| select-pk-10000-c1 | split | 6 | 88,601 / 89,574 / 91,935 /s | 4 % | 38 / 40 µs | 4 % | 6.3 / 6.4 µs | 1.69 CPUs | 10.6 % | 2.70 / 2.74 GHz; 1.66 / 2.24 GHz |
| select-pk-10000-c1 | q7-1-a-cpu | 2 | 114,995 / 115,519 / 116,043 /s | 1 % | 32 / 32 µs | 1 % | 5.9 / 6.0 µs | 1.74 CPUs | 43.5 % | 2.40 / 2.67 GHz; 2.18 / 1.99 GHz |
| select-pk-10000-c1 | q7-4-a-cpu | 2 | 91,513 / 91,547 / 91,581 /s | 0 % | 43 / 43 µs | 0 % | 6.5 / 6.5 µs | 0.81 CPUs | 81.4 % | 4.03 / 3.69 GHz; 3.96 / 3.02 GHz |
| update-lit-1000-c1 | shared | 6 | 9,642 / 13,045 / 13,207 /s | 29 % | 269 / 271 µs | 1 % | 8.4 / 9.5 µs | 0.22 CPUs | 2.7 % | 3.46 / 4.65 GHz; 0.85 / 3.99 GHz |
| update-lit-1000-c1 | split | 6 | 3,784 / 13,497 / 13,883 /s | 96 % | 260 / 301 µs | 15 % | 7.6 / 27.7 µs | 0.28 CPUs | 1.7 % | 2.49 / 2.07 GHz; 2.03 / 1.62 GHz |
| update-lit-1000-c1 | q7-1-a-cpu | 2 | 13,956 / 13,962 / 13,968 /s | 0 % | 260 / 260 µs | 0 % | 7.4 / 7.5 µs | 0.19 CPUs | 4.7 % | 1.68 / 2.62 GHz; 1.22 / 2.47 GHz |
| update-lit-1000-c1 | q7-4-a-cpu | 2 | 4,512 / 7,943 / 11,373 /s | 86 % | 238 / 261 µs | 9 % | 7.9 / 15.1 µs | 0.11 CPUs | 11.3 % | 4.28 / 3.55 GHz; 4.08 / 2.93 GHz |
| insert-0-c4 | shared | 6 | 13,709 / 14,098 / 15,507 /s | 12 % | 225 / 255 µs | 13 % | 12.7 / 18.0 µs | 0.20 CPUs | 2.5 % | 4.30 / 4.52 GHz; 1.41 / 2.08 GHz |
| insert-0-c4 | split | 6 | 5,629 / 15,472 / 15,578 /s | 75 % | 224 / 274 µs | 21 % | 15.1 / 44.7 µs | 0.31 CPUs | 1.9 % | 3.19 / 2.40 GHz; 1.40 / 1.39 GHz |
| select-pk-10000-c4 | shared | 6 | 105,299 / 106,807 / 107,138 /s | 2 % | 34 / 35 µs | 2 % | 7.4 / 7.7 µs | 1.64 CPUs | 20.5 % | 5.39 / 5.39 GHz; 5.37 / 5.37 GHz |
| select-pk-10000-c4 | split | 6 | 88,507 / 88,977 / 90,503 /s | 2 % | 40 / 41 µs | 2 % | 7.3 / 7.4 µs | 1.69 CPUs | 10.5 % | 3.83 / 3.61 GHz; 3.10 / 3.10 GHz |
| select-pk-10000-c4 | q7-1-a-cpu | 2 | 116,012 / 116,098 / 116,183 /s | 0 % | 32 / 32 µs | 1 % | 7.4 / 7.6 µs | 1.72 CPUs | 43.0 % | 3.97 / 3.48 GHz; 3.85 / 3.10 GHz |
| select-pk-10000-c4 | q7-4-a-cpu | 2 | 92,510 / 92,536 / 92,562 /s | 0 % | 43 / 43 µs | 0 % | 7.3 / 7.4 µs | 0.83 CPUs | 83.2 % | 4.58 / 3.29 GHz; 4.19 / 2.56 GHz |
| update-lit-1000-c4 | shared | 6 | 1,194 / 11,975 / 15,050 /s | 140 % | 224 / 289 µs | 27 % | 15.5 / 65.6 µs | 0.18 CPUs | 2.2 % | 4.13 / 4.05 GHz; 1.19 / 2.19 GHz |
| update-lit-1000-c4 | split | 6 | 15,684 / 15,790 / 15,983 /s | 2 % | 223 / 228 µs | 2 % | 14.6 / 19.1 µs | 0.31 CPUs | 1.9 % | 3.75 / 2.98 GHz; 3.27 / 2.07 GHz |
| update-lit-1000-c4 | q7-1-a-cpu | 2 | 15,436 / 15,506 / 15,577 /s | 1 % | 222 / 224 µs | 1 % | 12.9 / 13.4 µs | 0.22 CPUs | 5.4 % | 4.42 / 4.17 GHz; 4.17 / 4.11 GHz |
| update-lit-1000-c4 | q7-4-a-cpu | 2 | 2,496 / 5,202 / 7,907 /s | 104 % | 260 / 301 µs | 14 % | 23.0 / 46.0 µs | 0.08 CPUs | 8.2 % | 3.48 / 3.64 GHz; 2.15 / 3.46 GHz |

### A against A: B over A inside a round, the same binary

| cell | arm | throughput B/A - 1, rounds 1, 2, 3 | largest | server CPU a statement B/A - 1 | largest | p50 B/A - 1 | largest |
|---|---|---|---|---|---|---|---|
| insert-0-c1 | shared | -1.0 %, +9.8 %, +0.1 % | 9.8 % | +2.7 %, -4.1 %, +1.4 % | 4.1 % | +0.4 %, -0.6 %, +0.5 % | 0.6 % |
| insert-0-c1 | split | -1.3 %, -0.6 %, -18.2 % | 18.2 % | -0.4 %, -1.1 %, +57.5 % | 57.5 % | +0.8 %, +0.3 %, -2.9 % | 2.9 % |
| select-pk-10000-c1 | shared | +1.8 %, +0.2 %, -0.6 % | 1.8 % | +0.0 %, -0.4 %, -1.8 % | 1.8 % | -1.8 %, -0.1 %, +1.2 % | 1.8 % |
| select-pk-10000-c1 | split | +0.7 %, +2.6 %, +0.5 % | 2.6 % | -0.4 %, -0.5 %, -1.1 % | 1.1 % | -0.8 %, -3.2 %, -0.4 % | 3.2 % |
| update-lit-1000-c1 | shared | -0.9 %, +35.7 %, +21.9 % | 35.7 % | +0.9 %, -8.2 %, -7.1 % | 8.2 % | -0.2 %, +0.2 %, +0.0 % | 0.2 % |
| update-lit-1000-c1 | split | -1.9 %, +3.0 %, -23.7 % | 23.7 % | +2.0 %, -1.3 %, +11.5 % | 11.5 % | +0.2 %, -0.0 %, +9.8 % | 9.8 % |
| insert-0-c4 | shared | +10.9 %, +7.3 %, -2.5 % | 10.9 % | -14.2 %, -6.2 %, -3.5 % | 14.2 % | -0.7 %, -0.6 %, +1.6 % | 1.6 % |
| insert-0-c4 | split | -63.6 %, +0.3 %, +32.5 % | 63.6 % | +194.3 %, -21.5 %, +13.5 % | 194.3 % | +21.6 %, -1.8 %, +1.0 % | 21.6 % |
| select-pk-10000-c4 | shared | +0.0 %, -1.0 %, -1.2 % | 1.2 % | -0.6 %, -0.3 %, +1.4 % | 1.4 % | -0.0 %, +1.2 %, +0.7 % | 1.2 % |
| select-pk-10000-c4 | split | -0.7 %, -2.2 %, -0.4 % | 2.2 % | +0.4 %, -1.6 %, +0.4 % | 1.6 % | +1.0 %, +2.5 %, +0.8 % | 2.5 % |
| update-lit-1000-c4 | shared | -91.5 %, -54.0 %, -1.5 % | 91.5 % | +310.3 %, +125.4 %, +7.4 % | 310.3 % | -1.3 %, +23.8 %, +5.4 % | 23.8 % |
| update-lit-1000-c4 | split | -0.9 %, -1.6 %, -1.4 % | 1.6 % | +18.0 %, -0.5 %, -6.2 % | 18.0 % | +1.7 %, +0.7 %, -0.1 % | 1.7 % |

### percentiles: the median over an arm's runs of each percentile

| cell | arm | p0 | p25 | p50 | p90 | p99 | mean |
|---|---|---|---|---|---|---|---|
| insert-0-c1 | shared | 128 µs | 255 µs | 269 µs | 368 µs | 659 µs | 308 µs |
| insert-0-c1 | split | 141 µs | 253 µs | 259 µs | 309 µs | 535 µs | 292 µs |
| select-pk-10000-c1 | shared | 13 µs | 27 µs | 34 µs | 56 µs | 85 µs | 37 µs |
| select-pk-10000-c1 | split | 15 µs | 32 µs | 40 µs | 68 µs | 111 µs | 44 µs |
| select-pk-10000-c1 | q7-1-a-cpu | 15 µs | 25 µs | 32 µs | 53 µs | 81 µs | 34 µs |
| select-pk-10000-c1 | q7-4-a-cpu | 18 µs | 43 µs | 43 µs | 44 µs | 54 µs | 44 µs |
| update-lit-1000-c1 | shared | 131 µs | 258 µs | 270 µs | 365 µs | 618 µs | 306 µs |
| update-lit-1000-c1 | split | 144 µs | 256 µs | 261 µs | 312 µs | 846 µs | 296 µs |
| update-lit-1000-c1 | q7-1-a-cpu | 166 µs | 256 µs | 260 µs | 308 µs | 462 µs | 286 µs |
| update-lit-1000-c1 | q7-4-a-cpu | 147 µs | 237 µs | 249 µs | 373 µs | 6916 µs | 619 µs |
| insert-0-c4 | shared | 132 µs | 218 µs | 226 µs | 299 µs | 536 µs | 283 µs |
| insert-0-c4 | split | 138 µs | 220 µs | 226 µs | 276 µs | 467 µs | 258 µs |
| select-pk-10000-c4 | shared | 15 µs | 27 µs | 34 µs | 56 µs | 85 µs | 37 µs |
| select-pk-10000-c4 | split | 16 µs | 32 µs | 40 µs | 68 µs | 108 µs | 45 µs |
| select-pk-10000-c4 | q7-1-a-cpu | 16 µs | 26 µs | 32 µs | 49 µs | 72 µs | 34 µs |
| select-pk-10000-c4 | q7-4-a-cpu | 17 µs | 43 µs | 43 µs | 44 µs | 55 µs | 43 µs |
| update-lit-1000-c4 | shared | 59 µs | 218 µs | 230 µs | 311 µs | 643 µs | 344 µs |
| update-lit-1000-c4 | split | 137 µs | 218 µs | 224 µs | 275 µs | 469 µs | 253 µs |
| update-lit-1000-c4 | q7-1-a-cpu | 132 µs | 218 µs | 223 µs | 275 µs | 479 µs | 258 µs |
| update-lit-1000-c4 | q7-4-a-cpu | 132 µs | 238 µs | 280 µs | 2544 µs | 11505 µs | 1054 µs |

### FN-Q7's control: the rate against the driver's CPU

| cell | driver's CPUs | clients a CPU | statements/s (A, B) | client CPUs used | client share | p50 |
|---|---|---|---|---|---|---|
| insert-0-c1 | 16 | 0.25 | 13,824, 13,638 /s | 0.26 CPUs | 2 % | 258 µs |
| select-pk-10000-c1 | 16 | 0.25 | 89,530, 90,171 /s | 1.69 CPUs | 11 % | 39 µs |
| select-pk-10000-c1 | 4 | 1 | 114,995, 116,043 /s | 1.74 CPUs | 43 % | 32 µs |
| select-pk-10000-c1 | 1 | 4 | 91,513, 91,581 /s | 0.81 CPUs | 81 % | 43 µs |
| update-lit-1000-c1 | 16 | 0.25 | 13,883, 13,619 /s | 0.29 CPUs | 2 % | 260 µs |
| update-lit-1000-c1 | 4 | 1 | 13,968, 13,956 /s | 0.19 CPUs | 5 % | 260 µs |
| update-lit-1000-c1 | 1 | 4 | 4,512, 11,373 /s | 0.11 CPUs | 11 % | 249 µs |
| insert-0-c4 | 16 | 0.25 | 15,470, 5,629 /s | 0.32 CPUs | 2 % | 249 µs |
| select-pk-10000-c4 | 16 | 0.25 | 89,735, 89,117 /s | 1.68 CPUs | 11 % | 40 µs |
| select-pk-10000-c4 | 4 | 1 | 116,012, 116,183 /s | 1.72 CPUs | 43 % | 32 µs |
| select-pk-10000-c4 | 1 | 4 | 92,562, 92,510 /s | 0.83 CPUs | 83 % | 43 µs |
| update-lit-1000-c4 | 16 | 0.25 | 15,849, 15,713 /s | 0.31 CPUs | 2 % | 226 µs |
| update-lit-1000-c4 | 4 | 1 | 15,436, 15,577 /s | 0.22 CPUs | 5 % | 223 µs |
| update-lit-1000-c4 | 1 | 4 | 2,496, 7,907 /s | 0.08 CPUs | 8 % | 280 µs |

### Waits (last run): round 3, `ash_interval_ms = 100`

| cell | arm | binary | statements/s | window | waits a statement, `sys.wait_stats` (top 4) | `sys.ash` samples (instants a core) | by state and event | late | `ash_busy` / `ash_dropped` |
|---|---|---|---|---|---|---|---|---|---|
| insert-0-c1 | shared | A | 12,945 /s | 6.0 s | `commit.wal_flush` 139.6 µs, `sched.run_queue` 9.3 µs, `cpu.on_cpu` 3.2 µs, `sysio.checkpoint` 0.0 µs | 240 (core 0: 60) | RUNNABLE `cpu.on_cpu` 50 %, WAITING `commit.wal_flush` 50 % | 0 | 0 / 0 |
| insert-0-c1 | shared | B | 12,962 /s | 6.0 s | `commit.wal_flush` 140.1 µs, `sched.run_queue` 9.4 µs, `cpu.on_cpu` 3.2 µs, `sysio.checkpoint` 0.0 µs | 232 (core 0: 59) | WAITING `commit.wal_flush` 51 %, RUNNABLE `cpu.on_cpu` 49 %, WAITING `sysio.checkpoint` 0 % | 0 | 0 / 0 |
| insert-0-c1 | split | A | 8,530 /s | 6.0 s | `commit.wal_flush` 317.3 µs, `sched.run_queue` 5.3 µs, `cpu.on_cpu` 3.7 µs, `sysio.wal_write` 0.3 µs | 238 (core 0: 60) | WAITING `commit.wal_flush` 71 %, RUNNABLE `cpu.on_cpu` 29 % | 0 | 0 / 0 |
| insert-0-c1 | split | B | 6,977 /s | 6.0 s | `commit.wal_flush` 492.1 µs, `cpu.on_cpu` 5.0 µs, `sched.run_queue` 1.5 µs, `sysio.wal_write` 0.5 µs | 224 (core 0: 60) | WAITING `commit.wal_flush` 92 %, RUNNABLE `cpu.on_cpu` 8 %, WAITING `sysio.wal_write` 0 % | 0 | 0 / 0 |
| select-pk-10000-c1 | shared | A | 95,791 /s | 6.0 s | `sched.run_queue` 3.4 µs, `cpu.on_cpu` 2.9 µs, `sysio.wal_write` 0.0 µs, `sysio.checkpoint` 0.0 µs | 68 (core 0: 31) | RUNNABLE `cpu.on_cpu` 99 %, WAITING `sysio.wal_write` 1 % | 0 | 0 / 0 |
| select-pk-10000-c1 | shared | B | 95,209 /s | 6.0 s | `sched.run_queue` 4.0 µs, `cpu.on_cpu` 2.9 µs, `sysio.checkpoint` 0.0 µs, `sysio.wal_write` 0.0 µs | 79 (core 0: 34) | RUNNABLE `cpu.on_cpu` 100 % | 0 | 0 / 0 |
| select-pk-10000-c1 | split | A | 88,601 /s | 6.0 s | `cpu.on_cpu` 2.9 µs, `sched.run_queue` 0.2 µs, `sysio.checkpoint` 0.0 µs, `sysio.wal_write` 0.0 µs | 41 (core 0: 36) | RUNNABLE `cpu.on_cpu` 98 %, WAITING `sysio.checkpoint` 2 % | 0 | 0 / 0 |
| select-pk-10000-c1 | split | B | 89,034 /s | 6.0 s | `cpu.on_cpu` 2.8 µs, `sched.run_queue` 0.1 µs, `sysio.wal_write` 0.0 µs, `sysio.checkpoint` 0.0 µs | 39 (core 0: 39) | RUNNABLE `cpu.on_cpu` 97 %, WAITING `sysio.wal_write` 3 % | 0 | 0 / 0 |
| update-lit-1000-c1 | shared | A | 10,672 /s | 6.0 s | `commit.wal_flush` 202.8 µs, `sched.run_queue` 9.9 µs, `cpu.on_cpu` 4.0 µs, `sysio.checkpoint` 0.1 µs | 234 (core 0: 60) | WAITING `commit.wal_flush` 55 %, RUNNABLE `cpu.on_cpu` 44 %, WAITING `sysio.checkpoint` 0 % | 0 | 0 / 0 |
| update-lit-1000-c1 | shared | B | 13,004 /s | 6.0 s | `commit.wal_flush` 137.1 µs, `sched.run_queue` 9.7 µs, `cpu.on_cpu` 3.9 µs, `sysio.checkpoint` 0.0 µs | 236 (core 0: 60) | WAITING `commit.wal_flush` 50 %, RUNNABLE `cpu.on_cpu` 50 % | 0 | 0 / 0 |
| update-lit-1000-c1 | split | A | 4,961 /s | 6.0 s | `commit.wal_flush` 705.0 µs, `cpu.on_cpu` 7.9 µs, `sched.run_queue` 2.7 µs, `sysio.wal_write` 0.1 µs | 229 (core 0: 60) | WAITING `commit.wal_flush` 95 %, RUNNABLE `cpu.on_cpu` 5 %, WAITING `sysio.wal_write` 0 % | 0 | 0 / 0 |
| update-lit-1000-c1 | split | B | 3,784 /s | 6.0 s | `commit.wal_flush` 863.2 µs, `cpu.on_cpu` 9.7 µs, `sched.run_queue` 8.4 µs, `sysio.wal_write` 0.2 µs | 227 (core 0: 59) | WAITING `commit.wal_flush` 89 %, RUNNABLE `cpu.on_cpu` 11 % | 0 | 0 / 0 |
| insert-0-c4 | shared | A | 14,054 /s | 6.0 s | `commit.wal_flush` 248.0 µs, `cpu.on_cpu` 5.9 µs, `sched.run_queue` 0.3 µs, `sysio.wal_write` 0.1 µs | 236 (core 0: 1, core 1: 60, core 2: 60, core 3: 59) | WAITING `commit.wal_flush` 94 %, RUNNABLE `cpu.on_cpu` 6 % | 0 | 0 / 0 |
| insert-0-c4 | shared | B | 13,709 /s | 6.0 s | `commit.wal_flush` 258.0 µs, `cpu.on_cpu` 5.4 µs, `sched.run_queue` 0.3 µs, `sysio.wal_write` 0.1 µs | 235 (core 0: 59, core 1: 56, core 2: 60, core 3: 1) | WAITING `commit.wal_flush` 96 %, RUNNABLE `cpu.on_cpu` 4 % | 0 | 0 / 0 |
| insert-0-c4 | split | A | 11,761 /s | 7.5 s | `commit.wal_flush` 289.3 µs, `cpu.on_cpu` 4.3 µs, `sched.run_queue` 0.1 µs, `sysio.wal_write` 0.1 µs | 286 (core 0: 74, core 1: 74, core 2: 63, core 3: 1) | WAITING `commit.wal_flush` 89 %, RUNNABLE `cpu.on_cpu` 11 % | 0 | 0 / 0 |
| insert-0-c4 | split | B | 15,578 /s | 6.0 s | `commit.wal_flush` 218.1 µs, `cpu.on_cpu` 5.3 µs, `sysio.wal_write` 0.1 µs, `sched.run_queue` 0.1 µs | 241 (core 0: 60, core 1: 59, core 2: 59, core 3: 59) | WAITING `commit.wal_flush` 88 %, RUNNABLE `cpu.on_cpu` 12 % | 0 | 0 / 0 |
| select-pk-10000-c4 | shared | A | 106,570 /s | 6.0 s | `idle.background` 6.3 µs, `cpu.on_cpu` 3.5 µs, `sched.run_queue` 0.1 µs, `sysio.wal_write` 0.0 µs | 197 (core 0: 49, core 1: 48, core 2: 53, core 3: 44) | RUNNABLE `cpu.on_cpu` 100 % | 0 | 0 / 0 |
| select-pk-10000-c4 | shared | B | 105,299 /s | 6.0 s | `idle.background` 10.9 µs, `cpu.on_cpu` 3.6 µs, `sched.run_queue` 0.1 µs, `sysio.checkpoint` 0.0 µs | 180 (core 0: 46, core 1: 46, core 2: 44, core 3: 41) | RUNNABLE `cpu.on_cpu` 100 % | 0 | 0 / 0 |
| select-pk-10000-c4 | split | A | 88,837 /s | 6.0 s | `cpu.on_cpu` 3.3 µs, `sysio.wal_write` 0.1 µs, `sched.run_queue` 0.1 µs, `sysio.checkpoint` 0.0 µs | 197 (core 0: 51, core 1: 50, core 2: 49, core 3: 44) | RUNNABLE `cpu.on_cpu` 100 % | 0 | 0 / 0 |
| select-pk-10000-c4 | split | B | 88,508 /s | 6.0 s | `idle.background` 4.1 µs, `cpu.on_cpu` 3.4 µs, `sched.run_queue` 0.1 µs, `sysio.checkpoint` 0.0 µs | 211 (core 0: 53, core 1: 54, core 2: 48, core 3: 52) | RUNNABLE `cpu.on_cpu` 100 % | 0 | 0 / 0 |
| update-lit-1000-c4 | shared | A | 15,050 /s | 6.0 s | `commit.wal_flush` 228.0 µs, `cpu.on_cpu` 4.9 µs, `sched.run_queue` 0.1 µs, `sysio.wal_write` 0.1 µs | 235 (core 0: 59, core 1: 1, core 2: 60, core 3: 59) | WAITING `commit.wal_flush` 89 %, RUNNABLE `cpu.on_cpu` 11 % | 0 | 0 / 0 |
| update-lit-1000-c4 | shared | B | 14,818 /s | 6.0 s | `commit.wal_flush` 234.0 µs, `cpu.on_cpu` 5.6 µs, `sched.run_queue` 0.2 µs, `sysio.wal_write` 0.0 µs | 233 (core 0: 57, core 1: 1, core 2: 59, core 3: 60) | WAITING `commit.wal_flush` 92 %, RUNNABLE `cpu.on_cpu` 8 % | 0 | 0 / 0 |
| update-lit-1000-c4 | split | A | 15,899 /s | 6.0 s | `commit.wal_flush` 213.5 µs, `cpu.on_cpu` 4.9 µs, `sched.run_queue` 0.1 µs, `sysio.wal_write` 0.1 µs | 234 (core 0: 59, core 1: 57, core 2: 1, core 3: 59) | WAITING `commit.wal_flush` 89 %, RUNNABLE `cpu.on_cpu` 11 % | 0 | 0 / 0 |
| update-lit-1000-c4 | split | B | 15,684 /s | 6.0 s | `commit.wal_flush` 216.8 µs, `cpu.on_cpu` 4.6 µs, `sched.run_queue` 0.2 µs, `sysio.wal_write` 0.1 µs | 233 (core 0: 59, core 1: 60, core 2: 1, core 3: 1) | WAITING `commit.wal_flush` 91 %, RUNNABLE `cpu.on_cpu` 9 % | 0 | 0 / 0 |

### host

load average (1 min) a cell: 0.74 to 5.51; governors read: ['powersave']; bad statements: 22; runs: 88

The `Waits (last run)` rows are round 3's, a configuration of its own
(`ash_interval_ms = 100`); their rates are inside their cells' spread, so
they are counted among the six runs above. `sys.ash` never shows ON_CPU
(CPU reads as RUNNABLE `cpu.on_cpu`) and never samples `idle.client`, so a
read cell's 39 to 211 samples in 6 s are its sessions caught between a
request's arrival and its reply; `sys.wait_stats` carries the exact
figures. A four-core run's sessions sit on the cores the placer gave them,
so one core may show a single sample. `wal_syncs` is core 0's field of
`sys.meta`, read from the driver's control session: a run whose session
sat on another core reads 0 and is left out of the statements-a-sync
range.

Raw lines: `bench/v3.5.3/archive/fn/s1a/` (`<arm>-r<round>.jsonl`, the
driver's progress logs, `summary.md` from `summ-aa.py`).
