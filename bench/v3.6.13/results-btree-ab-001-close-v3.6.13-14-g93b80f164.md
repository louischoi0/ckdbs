# BTREE-AB-001 close - Delivery's oldest-order walk with emptied leaves unlinked, on C02

[measured] The close measurement of milestone BTREE-AB-001. Work order:
`instructions/v3.6.0/workorder-btree-ab-001-emptied-leaf-out-of-the-walk.md`
(§0, §1 H2 to H4, §2 R5, §4 S5). Raw output, rig and readings:
`archive/btree-ab-001-close/` (rig in `rig/`, per-arm files in `raw/`).
Driver and invocation: db-perf-archive `harness/run.py`, scenario C02
(`bench/docs/README.md` carries the ckdbs drivers; this harness is not one of
them and is unpublished).

**Finding.** With `unlink_emptied_leaves` and `pass_emptied_leaves` on, the
closing commit holds Delivery's oldest-order walk flat over the window and
Delivery keeps up with its queue: completed / queued **0.9998** against
**0.8069** at the opening commit, `oc_new_order` ending at 695 leaves against
6,209, the walk costing 57 to 66 µs a call in every minute of the window
against 292.5 rising to 957.6 µs. H2 holds (>= 0.98). Terminal throughput
rose, NOPM **83,576 -> 87,535 (+4.7 %)**; H4's refuter (NOPM below A's
spread) is not met, but the gain is 1 % above the top of the only spread
available (KDS-0015 r2, 84,435 to 86,714), so it is **not separated from
that spread**. Every transaction type's p50 fell (-11 to -24 %, Delivery's
4,409 -> 14.2 ms). **NewOrder's p99 rose 25.5 -> 28.1 ms (+10.0 %) and
Payment's 27.1 -> 33.0 ms (+21.9 %), both above A's r2 reps' range**
(23.0 to 25.4 and 26.7 to 27.8 ms). By `bench/README.md`'s bar ("a gain
that carries a regression is a regression") that is a regression on two
p99 cells; at one rep an arm it cannot be told from noise and its cause is
unread (§5). The four consistency checks passed in both arms, no
transaction failed, no abort class is new. One rep an arm, and B carries
the code and both settings together (§Cut).

**The close's result: the operator's decision, 2026-12-05 22:09 (KST).**
The close stopped on the two p99 cells above. The operator then adopted
arm B as measured and accepted its NewOrder p99 +10.0 % and Payment p99
+21.9 % (one rep an arm) for this close, with no re-gate
(`instructions/v3.6.0/raft-marks-2026-12-05.md` §4). The readings below
are unchanged; the regression stays as measured and its cause unread. It
is the operator's decision, not CLA's proposal and not adopted under auto
gate.

## Stamp

| | |
|---|---|
| Executed | 2026-12-05, rep A 12:26:16 to 12:38:42 UTC, rep B 12:41:24 to 12:54:03 UTC (21:26 to 21:54 KST) |
| Method | **`DEV-GATED`** (CLA's proposal adopted under auto gate for Q4, runner run 1796471692236) |
| Version | `v3.6.13-14-g93b80f164` (`git describe --tags`), branch `wf-btree-ab-001`, tree clean at HEAD `93b80f164` when the run began; this file and `archive/btree-ab-001-close/` are untracked additions |
| Arm A | opening commit `b11d63b7a` (committed 2026-12-05 03:03 EST). Binary `~/bench-runs/dpa/bin/kds_server-v3.6.12`, sha256 `27983327b296...f363bc`, mtime 2026-12-04 21:53 EST, **byte-identical to** `~/bench-runs/btree-ab-001/build-A/kds_server` (built 07:06 EST on the 5th). Config `KDS-0015` as it stands (unchanged settings: `buffer_pool_frames 131072`, `durability group`, `cores 8`, `reactor_cpus 0-7`, `checkpoint_interval_ms 5000`, `inline_cell_width 64`, `disk_queue ring`) |
| Arm B | closing commit `93b80f164` (committed 07:20 EST). Binary `~/bench-runs/btree-ab-001/bin/kds_server-B`, a copy of `build-B/kds_server` (built 07:21 EST, after HEAD's commit time), sha256 `70a78f9908aa...e49f5`, verified equal to the build tree's at the run's end. Config `KDS-0017` |
| Configs | `KDS-0015` (A) and `KDS-0017` (B): KDS-0015 with the binary above, `unlink_emptied_leaves = on`, `pass_emptied_leaves = on` (boot keys, `kds.conf.sample:612`, `:602`), `checkpoint_interval_ms = 5000` explicit (B's default is 15000), port 15627, own data dir `~/bench-runs/dpa/KDS-0017`. `KDS-0017.json` is a local commit `02cd611` in db-perf-archive, not pushed (precedent: WAL-AD-002's KDS-0016). Both configs' JSON are in `raw/` |
| Settings read-back | **Not available.** `sys.settings` does not exist in this engine (the sidecar's `SELECT * FROM sys.settings` returned nothing; no such view in `src/server/sys_views.cpp`), and the harness's `settings.json` is the conf file's lines echoed, not an engine read. What the engine itself shows: B's `sys.meta` carries `retire_leaves_unlinked` 5,518 at the window's end, so `unlink_emptied_leaves` was live; A's `sys.meta` has no `retire_leaves_*` key (opening commit). `pass_emptied_leaves` has no counter outside `ANALYZE`'s `passed=`; its on-state is **unverified** beyond the conf file (`raw/KDS-0017/settings.json`, and `kds.conf` in the data dir) |
| Harness | db-perf-archive `02cd611` (`harness/run.py`, driver `oltpc` built from the tree), run ids `20261205-072616` (A) and `20261205-074124` (B), not published; `--reps 1 --idle 0 --attempts 1`, seed 1 (driver seed 2), no `--rampup`/`--measure` (the scenario's own) |
| Shape | C02, 1 warehouse, 16 terminals, 4 delivery workers, mix 45/43/4/4/4, no think or keying time; **120 s ramp-up + 600 s window** per rep. Tables per `KDS-0015`'s layout `mixed` (`oc_history` heap, the rest btree), templates `mixed`; 600,115 rows loaded |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`, 220 W; server on P-cores 0-7 (`cores = 8`), driver E-cores 8-11, collector E-core 12. Release build; data file on `/dev/mapper/fedora-root` (xfs on `nvme0n1`, a Sandisk Optimus 5100), **not tmpfs** (`df -T`). The harness's guard was clean in both reps (foreign CPU 0.072 cores and foreign writes 83.2 MiB in A, 0.060 cores and 10.3 MiB in B) |
| Gate | before each rep: 90 s idle, then `~/bench-runs/gf/bin/s1_probe.sh`, admitted at >= 73,332 syncs / 6 s (90 % of the rested 81,480). **A:** 71,845 and 70,068 refused (12:24:04, 12:25:10), **80,917 admitted** at try 3 (12:26:16). **B:** 46,449 refused at 12:40:18 (57 % of rested, 100 s after A's 64.96 GB), **79,444 admitted** at try 2 (12:41:24) |
| Order | A then B, one pair. B's base data (`KDS-0017-W1`) was loaded and restored after the probe, so B's ramp-up began 24 s after its probe against A's 7 s; the load wrote about 0.3 GB. The device's history differs between arms by the 65 GB A wrote; the two admitted probes differ by 1.8 % |
| Lock | `mlock measure`, **acquired with no wait** (requested 12:22:27, acquired 12:22:28 UTC), held to 12:54:03 UTC, 31 min 35 s |
| ASH | `rig/ash_sidecar.py` read `sys.ash` and `sys.checkpoints` after each rep's `marks/measure_end`: 14.06 s after it in A, 0.02 s in B; the window is the samples within 600 s of the newest one, so A's window is shifted 14 s past the measured window. `sys.meta` of the B server was also polled every 60 s (`raw/KDS-0017/meta-poll.txt`) |
| Tests | Not executed in this session. The stage log records the full suite green on the post-review tree, 6,006 of 6,006 (S5, 12:14 to 12:19 UTC) |

## 1. Throughput and the score inputs

Delivery keeps up in B and falls behind in A; the terminal-visible gain is
the smaller part of it.

| | A: `KDS-0015` | B: `KDS-0017` | B / A |
|---|---|---|---|
| **NOPM** | 83,575.7 | 87,534.6 | 1.047 |
| tpm | 184,145.4 | 194,414.6 | 1.056 |
| transactions in the window | 1,841,454 | 1,944,146 | 1.056 |
| failed | 0 | 0 | |
| aborts: deadlock / serialization / lock timeout / other | 0 / 42 / 0 / 0 | 0 / 57 / 0 / 0 | |
| intended rollbacks | 8,344 | 8,744 | |
| consistency checks (TPC-C 3.3.2, 1 to 4) | pass, pass, pass, pass | pass, pass, pass, pass | |
| server CPU over the window | 1,569.2 core-s, 2.62 cores, 852.1 µs a transaction | 1,231.9 core-s, 2.05 cores, 633.6 µs a transaction | 0.744 a transaction |
| run-queue wait (`runq_ns`) | 16.2 s | 16.5 s | |
| device writes (`/proc/diskstats`) / busy | 64.96 GB / 81.6 % | 68.17 GB / 86.4 % | |

Server CPU is reported, not a bar (`bench/README.md`, "What a change is
judged by"). The per-transaction CPU fell because Delivery's walk fell; the
run queue did not change, so CPU did not bind either arm.

**Spread.** One rep an arm reads no spread. For its size only, KDS-0015's
r2 reps (published, v3.6.12, a different session and device state, not
compared) read NOPM 85,757 / 86,714 / 84,435. A's rep here is 1.0 % below
that range's bottom, B's 0.95 % above its top; the range's width is 2.7 %.

## 2. Delivery: H2, the walk, and rt90

Delivery's completed over queued, by minute of the window
(`delivery_1s`, `delivery_queue_1s`, `oldest_us_1s` summed per 60 s;
`oldest_us_1s` is the summed time of the oldest-order reads by the second
they ended in, so the column is a mean a call):

| window seconds | A: Deliveries run | A: queue (max) | A: oldest-order µs a call | B: Deliveries run | B: queue (max) | B: oldest-order µs a call |
|---|---|---|---|---|---|---|
| 0-60 | 7,863 | 416 | 292.5 | 8,415 | 31 | 63.0 |
| 60-120 | 7,632 | 507 | 366.5 | 7,840 | 23 | 65.8 |
| 120-180 | 7,318 | 572 | 437.0 | 8,082 | 13 | 61.7 |
| 180-240 | 7,347 | 721 | 499.5 | 7,828 | 16 | 57.1 |
| 240-300 | 6,469 | 1,769 | 587.5 | 7,528 | 21 | 57.5 |
| 300-360 | 6,018 | 3,038 | 652.6 | 8,202 | 33 | 57.6 |
| 360-420 | 5,230 | 4,844 | 750.6 | 7,447 | 15 | 58.0 |
| 420-480 | 4,388 | 8,072 | 883.5 | 7,438 | 37 | 62.1 |
| 480-540 | 3,881 | 10,975 | 932.4 | 7,646 | 12 | 58.3 |
| 540-600 | 3,947 | 14,381 | 957.6 | 7,616 | 24 | 58.7 |

| | A | B |
|---|---|---|
| **Deliveries run / queued, whole window (H2)** | 60,093 / 74,478 = **0.8069** | 78,042 / 78,055 = **0.9998** |
| Delivery commits | 60,093 | 78,042 (+29.9 %) |
| districts skipped / lost races | 7,773 / 135,377 | 4,338 / 115,654 |
| `oc_new_order` leaves, window start -> end (`sys.relation_stats`) | 1,224 -> 6,209 | 155 -> 695 |
| `oc_new_order` deletes / purged in the window | 593,196 / 593,164 | 776,072 / 776,131 |
| `oc_new_order` lock waits / total lock-wait time in the window | 134,375 / 1,114.3 s | 115,052 / 393.4 s |
| **Delivery rt90** (limit 80 s; p90 of the time a Delivery takes from queueing) | **ok**, p90 76.8 s | **ok**, p90 46.2 ms |

A's walk cost rises 3.3 times over the window and its Delivery rate halves
(7,863 -> 3,947 a minute) with the queue at 14,381 at the end; B's walk is
flat within 57 to 66 µs and its Delivery rate stays at 7,400 to 8,400 a
minute with the queue never above 37. A's rt90 **passed** in this rep, by
3.2 s; KDS-0015's r2 reps read p90 86.4 s (fail), 87.9 s (fail) and
75.8 s (pass), so a pass at 76.8 s is the edge of that distribution, not a
sign the walk was cheap. B's Delivery time is 14.2 ms at the median
because its queue is empty.

## 3. Percentiles by transaction type

The driver records p50, p90, p95, p99, p99.9, max and mean; it records
**no p0 and no p25**, a gap of the harness, so those columns do not exist
here. Delivery's times include its queue. Every figure in ms. Commits is the
operation count.

**A: `KDS-0015`** (`raw/KDS-0015/driver.json`):

| type | commits | p50 | p90 | p95 | p99 | p99.9 | max | mean | rt90 |
|---|---|---|---|---|---|---|---|---|---|
| delivery | 60,093 | 4,408.99 | 76,809.37 | 99,401.00 | 117,599.82 | 122,402.92 | 122,915.69 | 22,694.20 | ok |
| new_order | 835,757 | 2.74 | 11.45 | 13.76 | 25.55 | 353.16 | 697.22 | 5.12 | ok |
| order_status | 74,137 | 0.67 | 3.53 | 10.81 | 21.77 | 99.10 | 646.84 | 2.16 | ok |
| payment | 797,290 | 3.42 | 13.34 | 16.44 | 27.08 | 361.96 | 694.68 | 6.26 | ok |
| stock_level | 74,177 | 1.48 | 2.87 | 4.19 | 14.53 | 65.61 | 582.63 | 2.25 | ok |

**B: `KDS-0017`** (`raw/KDS-0017/driver.json`):

| type | commits | p50 | p90 | p95 | p99 | p99.9 | max | mean | rt90 |
|---|---|---|---|---|---|---|---|---|---|
| delivery | 78,042 | 14.16 | 46.21 | 77.66 | 164.70 | 384.21 | 683.86 | 23.20 | ok |
| new_order | 875,346 | 2.38 | 11.51 | 13.40 | 28.11 | 345.77 | 683.76 | 4.80 | ok |
| order_status | 77,716 | 0.54 | 3.07 | 10.78 | 21.89 | 85.31 | 516.44 | 2.02 | ok |
| payment | 835,295 | 3.04 | 13.19 | 16.07 | 33.00 | 363.28 | 681.85 | 6.07 | ok |
| stock_level | 77,747 | 1.12 | 2.33 | 3.58 | 14.91 | 85.28 | 641.15 | 2.01 | ok |

p50 and p99, B against A (the bar's two columns):

| type | p50 A -> B | p99 A -> B | A's r2 reps' p50 / p99 range (spread only) |
|---|---|---|---|
| delivery | 4,408.99 -> 14.16 | 117,599.82 -> 164.70 | 7,641 to 14,062 / 110,530 to 117,714 |
| new_order | 2.74 -> 2.38 (-13.1 %) | 25.55 -> **28.11 (+10.0 %)** | 2.69 to 2.72 / 23.0 to 25.4 |
| payment | 3.42 -> 3.04 (-11.2 %) | 27.08 -> **33.00 (+21.9 %)** | 3.44 to 3.49 / 26.7 to 27.8 |
| order_status | 0.67 -> 0.54 (-18.7 %) | 21.77 -> 21.89 (+0.6 %) | 0.64 to 0.66 / 18.3 to 22.0 |
| stock_level | 1.48 -> 1.12 (-23.8 %) | 14.53 -> 14.91 (+2.6 %) | 1.46 to 1.49 / 13.5 to 15.8 |

B's NewOrder and Payment p99 sit above A's r2 range as well as above A's own
rep; their p95 is lower (13.40 and 16.07 against 13.76 and 16.44 ms) and
their p99.9 equal (346 / 363 against 353 / 362 ms), so what moved is the
band between p95 and p99.9.

## 4. Waits (ASH, bench/README.md)

`sys.ash` samples within 600 s of the newest sample, by state, event and
kind (`raw/*/ash_summary.json`). "a 1,000 transactions" is the class's
samples over the window's transactions; the sampling interval is fixed, so
the column is comparable between arms.

| state / event / kind | A samples | A share | A a 1,000 tx | B samples | B share | B a 1,000 tx |
|---|---|---|---|---|---|---|
| WAITING `commit.wal_flush` session | 6,152 | 51.5 % | 3.34 | 6,524 | 59.1 % | 3.36 |
| WAITING `app.lock_wait` session | 3,627 | 30.4 % | 1.97 | 2,772 | 25.1 % | 1.43 |
| RUNNABLE `cpu.on_cpu` session | 1,167 | 9.8 % | 0.63 | 792 | 7.2 % | 0.41 |
| RUNNABLE `cpu.on_cpu` background | 916 | 7.7 % | 0.50 | 889 | 8.0 % | 0.46 |
| WAITING `sysio.wal_write` background | 37 | 0.3 % | 0.02 | 49 | 0.4 % | 0.03 |
| WAITING `sysio.checkpoint` background | 26 | 0.2 % | 0.01 | 19 | 0.2 % | 0.01 |
| WAITING `io.page_read` session | 23 | 0.2 % | 0.01 | 0 | | |
| total | 11,948 | | 6.49 | 11,045 | | 5.68 |

The commit wait is the largest class in both arms and unchanged a
transaction (3.34 and 3.36 samples a 1,000); what B removed is lock wait
(-28 % a transaction) and session CPU (-36 %), the two Delivery's
walk spends on `oc_new_order`. The parked commit's wait, from
`sys.commit_wait_spans` (`rig/arm_read.py`, `raw/arm_read.jsonl`): **3,001.2
µs in A, 3,129.4 µs in B (+4.3 %)**, `device_sync` mean 345.5 -> 382.0 µs
(+10.6 %), device bytes a parked commit 37,564 -> 37,199, device busy 81.6
-> 86.4 %. A run-queue wait did not change (§1). Client and socket round
trip is not decomposed by this driver; the lock wait of the ASH class is the
row-lock wait.

The Delivery queue, not a wait class, is where A's Delivery time goes (its
p50 4.4 s against 14 ms), and it is a queue of the driver's, not an engine
wait.

## 5. The unlink in B

`sys.meta`, polled each minute during B's rep (`raw/KDS-0017/meta-poll.txt`)
and the collector's start and end snapshots:

| counter | window start | window end | in the window |
|---|---|---|---|
| `retire_leaves_unlinked` | 839 | 5,518 | 4,679 |
| `retire_leaves_freed` | 530 | 5,204 | 4,674 |
| `retire_leaves_pending` | 309 | 314 | |
| `retire_leaves_oldest_pending_ms` | 39,439 | 39,802 | 40.7 to 46.3 s at every minute's poll |
| `pages_freed` (`allocation`) | 530 | 5,204 | A: 0 and 0 |
| `retire_notes_dropped` | 0 | 0 | |

Every unlinked leaf was freed but the 309 to 339 the grace holds; the oldest
held one is 41 s old at every poll, a figure that matches eight cores
taking their checkpoint turns at 5 s each (`CLAUDE.md`, WAL row: "one cadence
run per `checkpoint_interval_ms`, the cores in turn") - a reading,
**unverified**. `retire_notes_dropped` stayed 0.

**What is read about the p99 rise.** The p99 of NewOrder and Payment rose
in the arm that also did 29.9 % more Deliveries, held the device busier
(86.4 against 81.6 %), and read a longer commit wait and sync mean. Which of
those, or the unlink's exclusive holds on a parent and a left sibling, or
the order of the two reps on a drive whose write cache A had just filled,
carries the p99 is **not read**: the driver keeps no per-second percentile,
and one rep an arm has no spread to say that the 10 % and 22 % are not noise.
It is stated as a regression on the bar's reading and as an open cell, not
as a cause.

## 6. The hypotheses

| | reading | verdict |
|---|---|---|
| H2 | Delivery completed / queued over the 600 s window: B 0.9998; A 0.8069 | **holds** (>= 0.98), one rep |
| H3 | consistency checks 1 to 4 pass in both arms, failed 0, no new abort class (serialization 42 -> 57, the class A already has); the full suite, simulator and R3's contract suite are the stage log's, not rerun here | not refuted by this run; the suite is **not executed** here |
| H4 | NOPM 83,576 -> 87,535 (+4.7 %), above A's own rep and 1 % above the r2 range's top | refuter (NOPM below A's spread) **not met**; a gain beyond the spread is **not established** at one rep |
| bar | throughput up, every type's p50 down, Delivery's p99 117.6 s -> 165 ms; NewOrder p99 +10.0 %, Payment p99 +21.9 % | **a gain that carries a regression on two p99 cells**; undecidable at one rep an arm (§5) |

H1 (the dead leaf's fetch against its slot loop) is S0's, not read here.

What the run says about the engine: at this rate the emptied leaves in
the chain account for Delivery's falling capacity on C02; with them out of
the walk the oldest-order read stays at 57 to 66 µs and the Delivery rate
holds. The sizes of the walk's two terms of the work order's §0 (`10 w +
K`) are not fitted here. The commit wait stays the largest wait and does
not follow the change, so the engine returns to the bound `commit.wal_flush`
sets. The unlink's price shows in neither CPU nor lock wait (both fell) and
possibly in the p99 band of the two heaviest writers, which this run cannot
settle.

Recommendation: three reps an arm, interleaved, and B with both settings off
to separate the code's overhead from the settings' effect. Basis: the p99
cells are the one place the bar reads a regression and one rep cannot call
it. Trade-off: about 80 minutes of host time; the near-saturated device
(81 to 86 % busy) needs the 90 s gate between cells.

## Cut

The close had 80 minutes in all and 50 left when this run began. Cut:

- **One rep an arm instead of three.** No spread inside an arm was
  measured; the r2 reps of `KDS-0015` are cited for its size only (different
  session, device state and engine build window), never as a comparison.
  H2 and H4 are single reps; the CV of the score is not readable.
- **No A/A.** The noise floor is not established from inside the run; the
  p50 gains (-11 to -24 %, Delivery's by 300 times) are far larger than any
  floor this host has shown, the p99 cells (+10 %, +22 %) and the NOPM gain
  (+4.7 %) are **not**.
- **The default-off overhead arm (B's binary with both settings off) was not
  run**, so B's figures carry the code's overhead (the unlink's checks, the
  pending list, the stamps of S4) and the settings' effect **together**; the
  default-off cost of the new code is not read by this run.
- **Arm order is confounded with the device's history.** B ran second,
  100 s after A's 65 GB of writes, admitted at 79,444 syncs (the first probe
  read 46,449); B's base load and restore ran between its probe and its
  ramp-up.
- **No PostgreSQL or Oracle twin** was measured for this shape; the floor
  is not read (rule 4).
- **The settings were not read back from the engine** (§Stamp): the engine
  has no `sys.settings`.
- **No suite run** in this session.

## Prior measurement of this shape

The baseline is this engine's own last run of the shape: `KDS-0015` revision
2 (db-perf-archive `cases/DBC-C02-ICR-KDS-0015/r2`, v3.6.12, 3 reps), whose
binary is arm A's. Its reps are the spread cited above and the comparison
here is to arm A, run in the same pair.
