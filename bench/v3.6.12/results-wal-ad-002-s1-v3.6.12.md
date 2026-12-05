# WAL-AD-002 - the checkpoint cadence on C02: 5 s against 30 s at eight cores

[measured] The milestone's results file, written at S2 from S1's set. Work
order: `instructions/v3.6.0/workorder-wal-ad-002-checkpoint-cadence-on-c02.md`.
Raw output, rig and readings: `archive/wal-ad-002-s1/`. S0's stage file
(the smoke rep and the `kill -9` mount): `results-wal-ad-002-s0-v3.6.12.md`.

**Finding.** At eight cores on C02, moving `checkpoint_interval_ms` from
5 s to 30 s cut the device's bytes a commit to 0.645, and the commit wait
followed: 2,792.2 -> 2,321.9 µs a parked commit (-16.8 %), NOPM 83,627 ->
91,542 (+9.5 %), with no score factor added (the CV not readable). One rep an arm (the cut, §5):
the direction is read, the size's spread is not.

## Stamp

| | |
|---|---|
| Method | **`DEV-GATED`** (Q1 (a), adopted under auto gate, runner run 1796452121849) |
| Version | `v3.6.12` (the measured binary `~/bench-runs/dpa/bin/kds_server-v3.6.12`, sha256 `27983327b296...f363bc`, the same for both arms); the tree that wrote this file `v3.6.11-81-g08c5b9ecf` on `wf-wal-ad-002`, no build input differs from `v3.6.12` |
| Configs | 5 s arm `KDS-0015` (`checkpoint_interval_ms = 5000`); 30 s arm `KDS-0016` (`= 30000`, port and data dir its own, nothing else differs; db-perf-archive `configs/KDS-0016.json` at `4d809bf`, a local commit not pushed). Settings read back from `sys.settings` as 5000 and 30000 (`raw/*/settings.json`) |
| Harness | db-perf-archive `c59c530`, smoke runs `20261205-020551-smoke` (5 s) and `20261205-021546-smoke` (30 s), not published; `--idle 0 --attempts 1`, seed 1 (driver seed 2) |
| Shape | C02: 1 warehouse, 16 terminals, 4 delivery workers; each rep 240 s ramp-up + 240 s window (not the scenario's 120 s + 600 s, §5) |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`, 220 W; server on P-cores 0-7 (`cores = 8`), driver E-cores 8-11, collector E-core 12. The harness's guard was clean in both reps (foreign CPU 0.059 cores, foreign writes 6.2 MiB in the 5 s rep) |
| Gate | before each rep: 90 s idle, then the lone-syncer probe `~/bench-runs/gf/bin/s1_probe.sh`; 81,146 syncs / 6 s before 5 s, 78,438 before 30 s, need 73,332 (90 % of the rested 81,480) |
| Order | 5 s then 30 s, one pair; the 30 s rep began about 96 s after the 5 s rep ended, whose window alone wrote 26.55 GB (§5) |
| Lock | `mlock measure`, acquired with no wait: 07:04:15 to 07:24:07 UTC, 19 min 52 s |
| ASH | `rig/ash_sidecar.py` read `sys.ash` and `sys.checkpoints` at most about 0.5 s after `marks/measure_end`; the window is the samples within 240 s of the newest one (R5) |

## 1. Throughput and the score inputs

| | 5 s (`KDS-0015`) | 30 s (`KDS-0016`) | 30 s / 5 s |
|---|---|---|---|
| NOPM | 83,627 | 91,542 | 1.095 |
| tpm | 184,965 | 201,497 | 1.089 |
| transactions in the window (`series.tps_1s` summed) | 739,860 | 805,988 | 1.089 |
| the same, seconds 10 to 239 only | 712,010 | 775,712 | 1.089 |
| failed | 0 | 0 | |
| aborts: deadlock / serialization / lock timeout / other | 9 / 16 / 0 / 0 | 0 / 27 / 0 / 0 | |
| intended rollbacks | 3,428 | 3,698 | |
| consistency checks (TPC-C 3.3.2, 1-4) | pass | pass | |
| server CPU over the window (`os_*.oncpu_ns`) | 635.4 core-s, 2.65 cores, 858.8 µs a transaction | 678.8 core-s, 2.83 cores, 842.2 µs a transaction | |

Server CPU is reported, not a bar (`bench/README.md`, "What a change is
judged by").

## 2. Percentiles by transaction type

The driver records no p0 and no p25 (`driver.json` carries p50, p90, p95,
p99, p99.9, max and mean only), so neither column exists here; this is a
gap of the harness, not a cut. Every figure in ms.

**5 s arm** (`raw/KDS-0015/driver.json`):

| type | commits | p50 | p90 | p95 | p99 | p99.9 | max | mean | rt90 |
|---|---|---|---|---|---|---|---|---|---|
| delivery | 26,245 | 6,884.48 | 21,355.30 | 22,981.25 | 27,144.57 | 29,010.43 | 29,190.31 | 10,043.62 | ok |
| new_order | 334,508 | 2.75 | 11.26 | 13.36 | 23.53 | 236.76 | 791.11 | 4.93 | ok |
| order_status | 29,629 | 0.65 | 3.17 | 10.53 | 19.88 | 68.22 | 367.31 | 1.93 | ok |
| payment | 319,783 | 3.49 | 13.23 | 16.48 | 26.97 | 363.66 | 2,794.41 | 6.46 | ok |
| stock_level | 29,695 | 1.47 | 2.84 | 4.00 | 13.78 | 68.93 | 531.32 | 2.19 | ok |

**30 s arm** (`raw/KDS-0016/driver.json`):

| type | commits | p50 | p90 | p95 | p99 | p99.9 | max | mean | rt90 |
|---|---|---|---|---|---|---|---|---|---|
| delivery | 25,276 | 18,208.63 | 42,960.12 | 49,634.33 | 52,223.37 | 54,269.04 | 54,503.03 | 21,855.90 | ok |
| new_order | 366,170 | 2.66 | 10.08 | 12.61 | 17.92 | 213.40 | 4,577.64 | 4.54 | ok |
| order_status | 32,294 | 0.63 | 2.77 | 4.55 | 13.10 | 76.27 | 698.00 | 1.70 | ok |
| payment | 349,752 | 3.34 | 13.06 | 15.75 | 22.39 | 355.14 | 4,542.61 | 5.89 | ok |
| stock_level | 32,496 | 1.46 | 2.73 | 3.48 | 11.29 | 65.00 | 650.13 | 1.99 | ok |

NewOrder's and Payment's p50 to p99.9 are lower or equal at 30 s; their max
is higher (§6 item 3). Delivery's times include its queue (§6 item 1).

## 3. The device's bytes and the sync (H1, H2)

"A commit" is one parked commit as `sys.commit_wait_spans` counts it,
summed over the cores; every figure is the window's delta
(`rig/arm_read.py`, `raw/*/arm_read.jsonl`).

| figure | 5 s | 30 s | 30 s / 5 s |
|---|---|---|---|
| parked commits | 689,158 | 741,269 | 1.076 |
| driver writer commits | 680,536 | 741,198 | 1.089 |
| bytes written to the device (`/proc/diskstats`, nvme0n1) | 26.55 GB | 18.42 GB | 0.694 |
| **device bytes a parked commit** | **38,527** | **24,856** | **0.645** |
| device bytes a driver writer commit | 39,014 | 24,858 | 0.637 |
| log appended (`wal_append_lsn`) | 8.00 GB | 6.02 GB | 0.753 |
| log bytes a parked commit | 11,610 | 8,123 | 0.700 |
| `pool_fetch_image_bytes` / `pool_fetch_images` | 3.17 GB / 809,694 | 0.857 GB / 252,883 | 0.271 / 0.312 |
| `contention_checkpoint_pages_written` | 936,976 | 395,060 | 0.422 |
| `wal_rolls` | 119 | 90 | 0.756 |
| **commit wait a parked commit** (`w3_sync_wait` + `w4_sync`) | **2,792.2 µs** | **2,321.9 µs** | **0.832** |
| `device_sync` count | 583,362 | 652,199 | 1.118 |
| `device_sync` mean (call to return, the sync gate's wait included) | 322.9 µs | 282.0 µs | 0.873 |
| device busy (`io_ms` over the window) | 79.5 % | 76.9 % | |

The sync's distribution is **not read**: `collect.json` carries the spans'
count, total and max only, and neither the collector nor the sidecar read
`sys.commit_wait_span_histogram`, so `device_sync`'s p99 and the commit
wait's percentiles cannot be recovered for these reps. The commit wait is
8.6 times the mean sync at 5 s and 8.2 times at 30 s.

## 4. Waits (ASH, R5)

`sys.ash` samples within 240 s of the newest sample, by state, event and
kind (`raw/*/ash_summary.json`; the rows: `raw/*/ash_raw.txt.gz`).

| state / event / kind | 5 s | share | 30 s | share |
|---|---|---|---|---|
| WAITING `commit.wal_flush` session | 2,286 | 46.8 % | 2,205 | 48.9 % |
| WAITING `app.lock_wait` session | 1,668 | 34.1 % | 1,664 | 36.9 % |
| RUNNABLE `cpu.on_cpu` session | 550 | 11.3 % | 572 | 12.7 % |
| RUNNABLE `cpu.on_cpu` background | 361 | 7.4 % | 56 | 1.2 % |
| WAITING `sysio.wal_write` background | 13 | 0.3 % | 6 | 0.1 % |
| WAITING `sysio.checkpoint` background | 9 | 0.2 % | 6 | 0.1 % |
| WAITING `io.page_read` session | 0 | | 4 | 0.1 % |
| total | 4,887 | | 4,513 | |

Checkpoint runs since the server's start (`raw/*/checkpoints.txt`): 95 at
5 s, 16 at 30 s. The background's CPU fell by 305 samples, and the commit
wait and the lock wait remain the two largest classes in both arms: at 30 s the sessions spend a larger share of fewer samples in them.

## 5. The cut and what it costs

Q4 (a) kept the budget at 25 minutes a stage, so S1's set is one
interleaved pair (Marks, runner run 1796454140723). Cut: the three reps an
arm, the 5, 30 / 30, 5 alternation, the 15 s arm (Q2 (b)) and the
120 s + 600 s rep shape.

- **One rep an arm.** H1's "median rep" and H2's "rep range" are each a
  single rep; no spread inside an arm was measured on this day. The case
  reps of `KDS-0015` revision 2 (NOPM 84,435 to 86,714) were measured under
  another method and window and are cited for the spread's size only, not
  compared (R2).
- **Arm order is confounded with the device's history.** The 30 s rep
  always followed the 5 s rep, whose window alone wrote 26.55 GB, by about
  96 s (probe 78,438
  against 81,146). If the drive's write cache carried any of it, it worked
  against the 30 s arm.
- **The window is 240 s.** At 8 cores and 30 s a core's turn comes every
  240 s (S0), so the window holds about one rotation; a 600 s window holds
  2.5. Delivery's queue grows through the window (§6 item 1), so its times
  are not comparable with the scenario's shape.
- **The CV of the score** is not readable with one rep an arm.

## 6. Open readings, not weighed as H4

1. **Delivery's queue grows in both arms.** `delivery_queue_1s` from the
   window's first second to its last: 361 -> 3,476 at 5 s, 345 -> 7,317 at
   30 s. Delivery's time includes the queue: p50 6.88 -> 18.21 s, p90
   21.36 -> 42.96 s, while deliveries run fell 26,245 -> 25,276 and
   NewOrders rose 9.5 %. The rt90 still holds in this window; it is the
   record's package A (record §6) and not this order's.
2. **The window-start dip.** Seconds are counted from 0 here. The 5 s arm
   ran 22 and 38 tps in the window's seconds 3 and 4, against 1,543 to
   5,355 in seconds 0 to 9 around them. In the ASH rows, at
   the window start estimated as the newest sample less 240 s (within about
   0.5 s, the sidecar's lag), those two seconds hold 21 and 18 sessions in
   `app.lock_wait` and no session in `commit.wal_flush` or on CPU (the
   background on CPU in 2 and 5 samples): a lock queue
   whose holder is not sampled as waiting or running. Core 7's cadence run
   ran from 3.91 s to 4.72 s of the window (`raw/KDS-0015/checkpoints.txt`).
   The 30 s arm's `tps_1s` has no such dip and its ASH no such second
   inside the window; its newest sample, at the window's end, is 17
   sessions in `app.lock_wait` and nothing else. In both arms Delivery's
   oldest-order reads nearly stop at the window's start
   (`oldest_calls_1s`: 3 a second in seconds 1 to 4 at 5 s, 2 a second in
   seconds 1 to 3 at 30 s, then 563 and 502 in the next second). The
   collector's start snapshot is taken when
   `measure_start` appears, and its time is not recorded, so whether it is
   the cause is **unverified**. It does not move this file's figures:
   with the window's first 10 seconds removed from both arms the ratio of
   transactions is 1.089, the same as over the whole window (§1).
3. **The 30 s arm's max.** NewOrder 4,578 ms and Payment 4,543 ms, against
   791 ms and 2,794 ms. When those two calls ran is not read: the driver
   keeps no per-second maximum, and `oldest_us_1s` is the summed time of
   Delivery's oldest-order reads by the second they ended in, not an
   oldest call (`oldest_timed` in db-perf-archive
   `harness/oltpc/src/oltpc.rs` at `c59c530`); its 4,826 ms in second 4 at
   30 s is 502 reads, 9.6 ms each on average. S1's stage log read it as one
   call and dated a stall from it; that reading is withdrawn. Core 7's
   0.96 s cadence run ended 0.1 s before the window opened
   (`raw/KDS-0016/checkpoints.txt`). Among runs started inside the
   window the longest was 3.12 s at 30 s against 1.71 s at 5 s; the 5 s
   arm's 5.52 s run started in the ramp-up. Cause unverified. The p99.9 of
   both types is lower at 30 s, so H4's refuter is not met; a longer
   checkpoint run at 30 s is an expected effect of more dirty pages a run.
4. **Parked commits against driver writer commits**: 8,622 more parks at
   5 s, 71 at 30 s. `sys.commit_wait_spans` books every park, a `COMMIT`
   that wrote nothing included, and Order-Status and Stock-Level run as
   explicit transactions (59,324 of them at 5 s, 64,790 at 30 s, far more
   than either gap, so most of them do not park). The engine snapshots'
   alignment with the window is not recorded. Which parks make up the gap
   is unverified; over the driver's writer commits H1's ratio is 0.637
   (§3), so the gap does not move H1.

## 7. The hypotheses

| | reading | verdict |
|---|---|---|
| H1 | device bytes a commit 0.645 of 5 s (0.637 over driver writer commits), against the 0.75 line | **holds**, one rep an arm |
| H2 | H1 holds; NOPM +9.5 %, past the 5 % falsifier; commit wait -16.8 %, outside the 5 s arm's single-rep "range"; `device_sync` mean -12.7 % | **not refuted**, one rep an arm; the sync's p99 not read |
| H3 | S0: `kill -9` at 300.2 s of load at 30 s, 8 cores: mount 24.51 s, replay 6.98 GB, the log 6,784 MiB at the kill; checks pass | read; no bar (Q3 (a)) |
| H4 | no failed, no new abort class, rt90 ok in every type, NewOrder p99.9 236.8 -> 213.4 ms, Payment p99.9 363.7 -> 355.1 ms | refuter **not met**; CV not readable |

**Answer to the record's §9 item 1** (`instructions/v3.6.0/c02-engine-levers-2026-12-05.md`):
the commit wait follows the device's bytes, at one rep an arm. At 0.645 x
the bytes the commit wait fell 16.8 % (470 µs a commit) and the mean sync
12.7 %. Estimate: the commit wait's elasticity to the device's bytes is
about 0.47 (basis: -16.8 % at -35.5 %; confidence: low, one rep an arm and
two points). The 0.47 ms fall a commit lies about midway between the
record's two ends of the device term (0.10 and 0.85 ms): at one rep an
arm it places the term near neither end, and this file does not price it
per package.
