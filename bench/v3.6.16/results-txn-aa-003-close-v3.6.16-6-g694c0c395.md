# TXN-AA-003 close - the horizon source's skip of the window latch, on C02

[measured] The close measurement of milestone TXN-AA-003. Work order:
`instructions/v3.6.0/workorder-txn-aa-003-reclaim-skips-the-window-latch.md`
(§2 H1, H1a, H2; §3 R4, R5; §5 S2). Raw output, rig and readings:
`archive/txn-aa-003-close-v3.6.16-6-g694c0c395/` (rig in `rig/`, per-rep
files in `raw/`, the readings `raw/read-*.json` from `rig/close_read.py`).
Driver: db-perf-archive `harness/run.py`, scenario C02 (unpublished).

**Finding.** At G = 64 (`reclaim_skip_ids = 64`) the horizon source
skipped **96.6 %** of its passes (H1 holds: refuted below 75 %), and the
window latch's wait fell from **119.0 to 12.2 µs a transaction (-89.7 %)**
and its waits from **1.425 to 0.318 a transaction (-77.7 %)** against the
same binary at G = 0 (H2 holds). NOPM moved +0.4 % (77,807 -> 78,149),
inside the run-to-run spread below: the window's wait was not what bounded
C02's throughput in this run, whose ASH is commit flush (54 %) and row
locks (23 to 30 %). **H1a is refuted**: 87.1 % of the passes that ran at
G = 64 ended with the floor pinned more than 64 ids below the candidate
(44.2 % and 41.7 % at G = 0); the skip share held anyway, so H1 is not
refuted by structure and Q5 (b) is not needed for H1.

**The overhead A/B reads a regression, cause unread.** The closing commit at
its default (G = 0, today's behaviour) against the opening commit read lower
in **both** pairs, one rep an arm each: NOPM **-6.4 %** (pair 1, A first)
and **-4.7 %** (pair 2, the closing arm first); server CPU a transaction
**+4.9 %** and **+4.1 %**; NewOrder p99 +21.8 % and +2.4 %, Payment p99
+3.2 % and +1.6 %. The window's waits a transaction are equal between the
two arms (1.461 / 1.425, 1.376 / 1.377), as the code says they must be. The
S1 diff (`git diff 88c62d407 0dc3059d0 -- src include`, 7 files, +107 -13)
adds no work per transaction: the G = 0 path is one relaxed load, the same
`Reclaim`, and up to two relaxed tally increments per horizon pass (about
1,350 passes a second instance-wide). A 4 % CPU a transaction from that is
not explained by the source; code layout in the release binary is a
candidate, **unverified** (method: a third binary of `88c62d407` with the
S1 tallies alone, or `perf stat` IPC per arm). By `bench/README.md` the
regression stands as measured: **the close stopped on it** and nothing
was merged to `dev`.

## Stamp

| | |
|---|---|
| Executed | 2026-12-05, 13:42:42 to 14:45:01 UTC (22:42 to 23:45 KST) |
| Method | **`DEV-GATED`** (Q3 (a), CLA's proposal adopted under auto gate, runner run 1796478002484) |
| Version | `v3.6.16-6-g694c0c395` (`git describe --tags`), branch `wf-txn-aa-003`; HEAD fast-forwarded from `0dc3059d0` to `origin/dev` `694c0c395` before the run; no build input differs between the two (`git diff --stat 0dc3059d0 694c0c395 -- src include tests sim CMakeLists.txt` is empty) |
| Arm A | opening commit `88c62d407` (`v3.6.13-23-g88c62d407`). Binary `~/bench-runs/txn-aa-003/bin/kds_server-A`, sha256 `70a78f9908aa...e49f5`, **byte-identical** to BTREE-AB-001's arm B binary (`93b80f164`); the merge changed no build input. Config `KDS-0018` |
| Arm B | closing commit `0dc3059d0` (`v3.6.13-25-g0dc3059d0`), `reclaim_skip_ids = 64`. Binary `~/bench-runs/txn-aa-003/bin/kds_server-B`, sha256 `c943c2c5611a...a959f`. Config `KDS-0020` |
| Arm C | the same binary as B at `reclaim_skip_ids = 0` (the default): the overhead arm. Config `KDS-0019` |
| Build | `rig/build.sh`: `git archive` of each commit, `cmake -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF`, target `kds_server`, under `mlock build`, 13:41 to 13:42 UTC (`build.out`) |
| Configs | `KDS-0015`'s settings (`buffer_pool_frames 131072`, `durability group`, `cores 8`, `reactor_cpus 0-7`, `checkpoint_interval_ms 5000`, `inline_cell_width 64`, `disk_queue ring`), each with its own port (15628 to 15630) and data dir; db-perf-archive local commit `6a5d3f4`, not pushed. Copies in `raw/*/KDS-*.json` |
| Settings read-back | No `sys.settings` view exists (as BTREE-AB-001's close found). B's `sys.meta` shows `contention_horizon_reclaims_skipped` 313,884 in its window and C's 0, so G was live in B and 0 in C |
| Harness | db-perf-archive `6a5d3f4`, smoke runs (`--rampup 240 --measure 240 --reps 1 --idle 0 --attempts 1`), seed 1, not published |
| Shape | C02, 1 warehouse, 16 terminals, 4 delivery workers; **240 s ramp-up + 240 s window** a rep (the scenario's 120 s + 600 s cut to the 80-minute close, as WAL-AD-002-S1's); 600,115 rows loaded per config |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`, 220 W; server on P-cores 0-7, driver E-cores 8-11, collector E-core 12. Data on `/dev/mapper/fedora-root` (xfs on `nvme0n1`), not tmpfs (`df -T`) |
| Gate | 90 s idle, then `~/bench-runs/gf/bin/s1_probe.sh`, admitted at >= 73,332 syncs / 6 s: 76,190 (A1), 77,511 (B, discarded attempt), 75,505 (B), 79,911 (C1), 51,985 refused (64 % of rested, 14:25:46) then 75,156 (C2, try 2), 77,931 (A2) (`probe.log`) |
| Order | pair 1: A, B, C; pair 2: C, A. **B's first attempt (13:54 to 14:03 UTC, NOPM 85,581) was discarded by the harness's guard**: foreign CPU 0.27 cores against a limit of 0.25, chiefly an Oracle job process `ora_j000_free` (92 core-s); B was re-run at once. Pair 2 was added when pair 1's overhead arm read low, to break the order (A had run first) |
| Lock | `mlock measure`, three holds, **each acquired with no wait**: 13:42:42 to 14:03:11, 14:03:30 to 14:23:40, 14:24:10 to 14:45:01 UTC |
| ASH | `rig/ash_sidecar.py` read `sys.ash` 0.01 to 0.02 s after each rep's `marks/measure_end`; the window is the samples within 240 s of the newest |
| Budget | 80 minutes for the close; stage opened 13:40 UTC, measurements ended 14:45 UTC, the reading 14:55 UTC: spent. No time was held by a lock wait |
| Cut | the G = 16 arm (§4 Q3's mark); the scenario's 600 s window; a third rep an arm. One rep an arm a pair: no arm's spread is readable from one pair |
| Tests | Not executed at S2. The S1 full suite (Debug, `ctest -LE bs-nightly -j4`) read 0 failed of 6,011 at `0dc3059d0`, whose build inputs equal this tree's |

## 1. Throughput, CPU and the window

Every engine figure is the window's delta (`collect.json`'s
`engine_start`/`engine_end` `sys.meta`; contention tallies are summed over
the cores when read).

| rep (position in the session) | NOPM | transactions | server CPU a transaction | window waits a tx | window wait a tx | horizon passes run / skipped / pinned | device writes, util |
|---|---|---|---|---|---|---|---|
| A, pair 1 (1st) | 83,146 | 736,228 tx | 842.6 µs | 1.461 | 137.7 µs | not counted (opening commit) | 26.22 GB, 82.8 % |
| B G = 64, pair 1 (2nd) | 78,149 | 693,080 tx | 863.8 µs | 0.318 | 12.2 µs | 11,189 / 313,884 / 9,749 | 24.86 GB, 88.3 % |
| C G = 0, pair 1 (3rd) | 77,807 | 690,632 tx | 884.1 µs | 1.425 | 119.0 µs | 323,440 / 0 / 143,095 | 25.05 GB, 83.7 % |
| C G = 0, pair 2 (4th) | 73,118 | 649,965 tx | 876.6 µs | 1.377 | 105.6 µs | 306,970 / 0 / 128,033 | 23.92 GB, 86.0 % |
| A, pair 2 (5th) | 76,730 | 681,999 tx | 841.9 µs | 1.376 | 104.9 µs | not counted | 24.72 GB, 86.7 % |

- **H1** (skipped share at G = 64): 313,884 / (11,189 + 313,884) =
  **0.966**. Holds (>= 0.75; the order's 0.9 also met). S0's estimate of
  0.996 (§7a.4) was high: the floor sat pinned in most passes that ran.
- **H1a** (pinned share of the passes run, G = 64): 9,749 / 11,189 =
  **0.871**; refuted (>= 0.1). At G = 0, 0.442 and 0.417.
- **H2** (window waits a transaction, G = 64 against G = 0, same binary,
  adjacent reps): -77.7 % in count, -89.7 % in time. Holds (>= half).
  Against A (pair 1): -78.2 % and -91.1 %.
- Failed 0 in every rep; aborts serialization only (7 to 23), deadlock 0;
  the four consistency checks (TPC-C 3.3.2, 1-4) passed in every rep.
- Server CPU is reported, not a bar (`bench/README.md`, "What a change is
  judged by").

## 2. Percentiles by transaction type (ms)

The driver records no p0 and no p25 (`driver.json` carries p50 to max), a
gap of the harness, not a cut.

| type | A p1 p50 / p99 | B64 p1 p50 / p99 | C0 p1 p50 / p99 | C0 p2 p50 / p99 | A p2 p50 / p99 |
|---|---|---|---|---|---|
| new_order | 2.73 / 26.25 ms | 2.84 / 31.45 ms | 2.92 / 31.97 ms | 2.99 / 33.51 ms | 2.86 / 32.74 ms |
| payment | 3.37 / 32.16 ms | 2.94 / 32.96 ms | 3.55 / 33.20 ms | 3.53 / 33.92 ms | 3.35 / 33.39 ms |
| order_status | 0.65 / 22.06 ms | 0.78 / 22.64 ms | 0.68 / 22.82 ms | 0.71 / 23.11 ms | 0.68 / 22.48 ms |
| stock_level | 1.46 / 16.82 ms | 1.48 / 21.32 ms | 1.58 / 17.25 ms | 1.57 / 20.08 ms | 1.46 / 18.38 ms |
| delivery (queue included) | 3,759.6 / 18,518.1 ms | 1,630.8 / 10,490.7 ms | 2,181.9 / 10,404.8 ms | 1,180.1 / 4,445.5 ms | 1,294.0 / 4,517.2 ms |

p90, p95, p99.9 and max: `raw/read-*.json`.

## 3. Waits (ASH, the window's samples)

| rep | samples | commit.wal_flush | app.lock_wait | cpu (session) | cpu (background) |
|---|---|---|---|---|---|
| A p1 | 4,873 | 2,612 | 1,435 | 441 | 358 |
| B64 p1 | 4,779 | 2,849 | 1,101 | 443 | 357 |
| C0 p1 | 4,831 | 2,622 | 1,345 | 473 | 361 |
| C0 p2 | 4,783 | 2,543 | 1,336 | 509 | 364 |
| A p2 | 4,823 | 2,620 | 1,296 | 510 | 364 |

The window latch's wait is not an ASH event of its own (it is short and
counted in `sys.meta`); B's fall in it does not show as a class here.

## 4. Reading

1. **The skip does what the order designed**: the latch's waits fell by
   three quarters at G = 64 with throughput unchanged within one pair. On
   C02 the window was not the bound (commit flush and row locks are);
   H2's gain is latency the window no longer adds, about 107 µs of wait a
   transaction, not throughput.
2. **The floor is pinned in most passes** (H1a refuted). A pass that runs
   usually cannot move the floor to the candidate: a commit a live
   snapshot cannot see holds it. Q5 (b) would skip those passes too; with
   96.6 % skipped already its remaining gain is at most the 3.4 % of passes
   left.
3. **The overhead A/B is the close's stop.** NOPM fell across the session
   with the device (83,146 at the first rep to 73,118 at the fourth), so
   pair 1's -6.4 % carries order. Pair 2 ran the closing arm first and it
   still read 4.7 % below, and the CPU a transaction is +4 to +5 % in both
   pairs, a figure the device does not drive. Two pairs of one rep each
   cannot separate a 4 % effect from this spread with confidence; the
   source gives it no mechanism. It stays a measured regression, unexplained.

## 5. What is not read

- The cause of the closing commit's CPU a transaction (+4.1 to +4.9 %):
  unverified; method in the Finding.
- The G = 16 arm; the scenario's own 600 s window; a third rep.
- Whether H2's -89.7 % holds where the window is the bound (a C02 cell at
  more cores, or with TXN-AA-001-S1's spin, R4): not run.
