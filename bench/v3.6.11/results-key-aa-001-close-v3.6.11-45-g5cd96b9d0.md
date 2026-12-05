# KEY-AA-001 close - the opening commit against the closing one on C02's mixed arm, and a key `UPDATE` against its `DELETE` and `INSERT`

[measured] Measured 2026-12-04 17:46:54 to 18:43:45 UTC (2026-12-05 02:46:54
to 03:43:45 (KST)) on `wf-key-aa-001`; the two servers are release builds of
`863b0c2a5` (`v3.6.10-24-g863b0c2a5`, the milestone's opening commit, **A**)
and `5cd96b9d0` (`v3.6.11-45-g5cd96b9d0`, the work branch's head before the
close's documents, **B**; the close changes no build input of `kds_server`).
Work order `instructions/v3.6.0/workorder-key-aa-001-key-rebound-and-updated.md`
§3 (H4, H5, H6) and §6 S6. **Method `DEV-GATED` as TXN-AA-002-S1 cut it** for
the C02 reps (KEY-AA-001-Q8, CLA's proposal adopted under auto gate);
**`DEV-ASIS` for H6's blocks**, which ran behind the reps with no probe of
their own. No figure here is compared with a figure of another method.

**Continued by** `results-key-aa-001-close-set3-v3.6.11-45-g5cd96b9d0.md`
(2026-12-05): the opening commit with arm P's `PURGE` session beside these
eight reps, and what this file's p99 verdict rests on; and by
`results-key-aa-001-close-set4-v3.6.11-45-g5cd96b9d0.md` (2026-12-05), eight
more arm M reps at `ash_interval_ms = 100`, on which H4 is re-judged.
Nothing below is changed by either.

**In one line**: with the engine's retire and no `PURGE`, Delivery keeps up -
completed / queued 0.986 to 0.995 against 0.899 to 0.921, its p50 0.52 to
0.79 s against 2.64 to 3.42 s, `oc_new_order`'s delete-marked rows 1 to 10 at
the window's end against 300 to 311 thousand - with no type's p50 above the
higher A rep of its configuration and a throughput 3.2 % over A's at the
default configuration and 1.1 % under it at `ash_interval_ms = 100` (two reps
an arm each); **and the short types' p99 rose. NewOrder's is above both A
reps of its configuration in 3 of 4 B reps (25.00 ms against 22.49 and 22.99;
23.38 and 25.18 ms against 22.58 and 23.25), Payment's in 3 of 4 (27.62 ms
against 26.12 and 26.87; 30.70 and 30.86 ms against 26.73 and 28.54),
StockLevel's in 3 of 4 (13.71 ms against 13.38 and 13.69; 13.91 and 14.51 ms
against 12.69 and 13.73) and OrderStatus's in both default-configuration reps
(16.98 and 17.15 ms against 15.49 and 16.92). H4 is refuted on p99, and the
cause is not found**: in the 100 ms reps, the only ones with ASH, the longer
waits are in `commit.wal_flush`; at the default configuration a commit's
commit wait is at A's (-0.4 %) and NewOrder's p99 rose in B3 all the same.
Lock waits fell in both, and no one core carries the long commit waits. H5
holds, read at the window's two ends. H6 is read, not decided: a key `UPDATE`
in one round trip moves 13 % more rows a second than its `DELETE` and
`INSERT` in one transaction of four round trips, at a p50 32 µs lower and on
13 µs of server CPU against 24 µs, and its p99 is about 90 µs higher.

## Stamp

| | |
|---|---|
| Method | C02 reps: `DEV-GATED` as TXN-AA-002-S1 cut it (xfs on `/dev/mapper/fedora-root`, `nvme0n1`): 90 s idle and one lone-syncer probe before each set of four reps, 81,089 syncs / 6 s at 17:48:31 UTC and 78,631 at 18:17:18 UTC against the gate's 73,332 (90 % of the rested 81,480); the harness restores the base and idles 90 s before every rep; **no probe a rep**. H6: `DEV-ASIS` |
| Version | A `v3.6.10-24-g863b0c2a5`; B `v3.6.11-45-g5cd96b9d0`. `kSuperBlockVersion` 44 in both |
| Binary | each from a clean clone at its commit, `cmake -DCMAKE_BUILD_TYPE=Release`, target `kds_server` (`rig/relbuild.sh`), copied to `~/bench-runs/key-aa-001-s6/run/` and started from the copy: A sha256 `960b07519cf14978...`, B `49d6ec24e70bec7c...`; pinned by the harness with `taskset -c 0-7` (the host is P/E hybrid) |
| Driver | the perf archive's `oltpc` (Rust, KWP named statements) and `harness/run.py`, unmodified: this run's copy of the archive branch `txn-aa-002-s0-counters` at `c3eac14`, driver sha256 `5b9962225c460480...`, on CPUs 8-11, the collector on CPU 12 |
| Cell | `DBC-C02-ICR-KDS-0013`, arm M of TXN-AA-002-S1: 1 warehouse, 16 terminals, 4 delivery workers, `--templates mixed` (NewOrder and Payment as `CALL`s, Delivery as client statements), `cores = 8`, `durability = group`, `disk_queue = ring`, `buffer_pool_frames = 131072`; 45 s ramp-up + 210 s window, `--idle 90`, `--attempts 1`; no `PURGE` session in either arm. Each binary loaded its own base (600,115 rows); every relation's kind is the config's (`oc_history` `HEAP`, the rest `BTREE`) |
| Order | A1 B1 A2 B2, then B3 A3 B4 A4. The second set was added when the first left B2 under A's spread: each configuration's four reps are in the order A B B A |
| Configurations | two: `ash_interval_ms` at its default 1,000 (A1 B1 B3 A3) and at 100 with `sys.ash` read at the window's end (A2 B2 B4 A4), the last run of each arm in each set (`bench/README.md`). **The two are read apart**: A's 100 ms reps are not inside its default reps' spread (84,249 and 86,890 NOPM against 85,695 and 86,850), so no rep of one is averaged into the other, and a spread is two reps. |
| H6 | `rig/h6_key_update.py` on B: one server (`cores = 1`, `group`, `ash_interval_ms = 100`, `taskset -c 0-3`), one closed-loop session on CPU 4 through `tools/kwp.py`'s `query`, a `BTREE` relation of 20,000 rows keyed 1,000 apart, 5 s blocks alternating U and D with U first in every pair, 6 blocks an arm, two runs: the first straight behind B2, the second 90 s behind A4 |
| Lock | `mlock measure`, granted at once both times (no wait printed): 1,609 s and 1,683 s. A 43 s smoke of the cell on B and 3 s of H6 smokes before it are not used below |
| Host | 1-min load at the reps' starts 0.23 to 1.05 on 24 CPUs; no compiler or `ctest` at either set's start; the harness's guard read every rep clean (foreign CPU 0.048 to 0.054 cores); every rep passed the four consistency conditions (`reps/*.checks.json`) |
| Waits | `sys.wait_stats`' window delta in every rep; `sys.ash` at 10 Hz in A2, B2, B4 and A4 ("Waits (last run)") |
| PostgreSQL | not run. The floor for this cell is the perf archive's `DBC-C02-ICR-PGS-0004`, another harness series; no figure of it is set beside these |
| Archive | `archive/key-aa-001-close-v3.6.11-45-g5cd96b9d0/`: the rig, the progress and probe logs, each rep's `driver.json`, `host_load.json` and `checks.json`, `ab.summary.json` (every figure below), `h6.json`, `h6b.json`, `times.txt`. Each rep's `collect.json` (8 MB) and the raw ASH reads stay outside the tree under `~/bench-runs/dpa/runs/` (`ab.runs`) and `~/bench-runs/key-aa-001-s6/run/` |

### Cut to fit the budget (80 minutes for the close, building included)

- **No probe a rep.** The gate is one probe a set, as TXN-AA-002-S1 cut it;
  a rep after the first starts on a drive rested 90 s and not probed. The
  device's write time a rep is in the first table as what was met.
- **A 210 s window, not the case's 600 s.** Whether B holds 0.98 over 600 s
  is not read; `oc_new_order`'s leaves still grow through the window (below).
- **Four reps an arm, two a configuration.** A spread here is two reps.
- **`oc_new_order`'s delete-marked rows are read at the window's two ends**,
  not through it.
- **H4's first clause has no cell of its own**: a relation that deletes
  nothing was not measured apart from the mix.
- **H6 ran under `DEV-ASIS`**, in 5 s blocks, and its second run met a
  stalling device (below).
- The driver gives no p0 and no p25 for C02; its percentiles are as it
  writes them. H6's table has both.

## The verdicts

| | hypothesis | verdict | on what |
|---|---|---|---|
| H4 | the retire costs a mixed workload nothing it can read | **refuted on p99** | against the two A reps of the same configuration: NewOrder's p99 above both in B3, B2 and B4 (by 2.01, 1.93 and 0.13 ms over the higher), Payment's in B3, B2 and B4 (by 0.75, 2.32 and 2.16 ms), StockLevel's in B3, B2 and B4 (by 0.02, 0.18 and 0.78 ms), OrderStatus's in B1 and B3 (by 0.06 and 0.23 ms); throughput above both A reps in B1 and B3, under both in B2 (by 1.1 %), between them in B4; no type's p50 above the higher A rep of its configuration (B2's NewOrder p50, 2.73 ms, lies between A4's 2.71 and A2's 2.75). The clause on a relation that deletes nothing: not measured |
| H5 | with the retire on and no `PURGE`, the delete-marked rows stay bounded and Delivery keeps up as arm P did | **holds** over 210 s, the rows read at the window's two ends | completed / queued 0.986, 0.993, 0.995, 0.991 (bar 0.98); delete-marked 81, 46, 70 and 67 rows at the window's start and 3, 7, 1 and 10 at its end (`deletes` less `purged`, not sampled between) |
| H6 | a key `UPDATE` costs no more than its `DELETE` and its `INSERT` in one transaction | **not decided** (`DEV-ASIS`); read: more throughput, a lower p50, less server CPU, a higher p99 | below |

By `bench/README.md`'s reading ("a gain that carries a regression is a
regression"), **the close's A/B is a measured regression in the short types'
p99**: NewOrder's and Payment's by 4.5 and 0.1 % on the means at the default
configuration and 5.9 and 11.4 % at `ash_interval_ms = 100`, OrderStatus's by
5.3 % at the default configuration (2.5 % under A's at 100 ms), StockLevel's
by 7.6 % at 100 ms (2.5 % under A's at the default) - beside a Delivery p99
that fell by three quarters. It was not fixed in this run: its cause is not
found, and a fix with its suite and its own A/B does not fit what is left of
the budget.

## The reps

| rep (run order) | A1 | B1 | A2 | B2 | B3 | A3 | B4 | A4 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| server | A `863b0c2a5` | B `5cd96b9d0` | A `863b0c2a5` | B `5cd96b9d0` | B `5cd96b9d0` | A `863b0c2a5` | B `5cd96b9d0` | A `863b0c2a5` |
| `ash_interval_ms` | 1,000 ms | 1,000 ms | 100 ms | 100 ms | 1,000 ms | 1,000 ms | 100 ms | 100 ms |
| NOPM | 86,850 NOPM | 90,800 NOPM | 84,249 NOPM | 83,327 NOPM | 87,324 NOPM | 85,695 NOPM | 85,849 NOPM | 86,890 NOPM |
| commits, all types | 3,205.3 tps | 3,362.8 tps | 3,109.5 tps | 3,087.7 tps | 3,235.9 tps | 3,165.1 tps | 3,179.9 tps | 3,208.2 tps |
| Delivery completed / queued | 24,621 / 27,378 deliveries = 0.899 | 28,200 / 28,611 deliveries = 0.986 | 24,018 / 26,636 deliveries = 0.902 | 26,215 / 26,399 deliveries = 0.993 | 27,452 / 27,577 deliveries = 0.995 | 24,911 / 27,056 deliveries = 0.921 | 26,832 / 27,084 deliveries = 0.991 | 24,915 / 27,447 deliveries = 0.908 |
| Delivery queue at the window's end | 2,753 queued | 407 queued | 2,614 queued | 180 queued | 121 queued | 2,141 queued | 249 queued | 2,528 queued |
| failed / serialization aborts | 0 failed / 22 aborts | 0 failed / 25 aborts | 0 failed / 11 aborts | 0 failed / 24 aborts | 0 failed / 25 aborts | 0 failed / 18 aborts | 0 failed / 10 aborts | 0 failed / 18 aborts |
| device, a write | 3.099 ms | 3.241 ms | 3.231 ms | 3.449 ms | 3.267 ms | 3.328 ms | 3.296 ms | 2.992 ms |
| device, written | 21.74 GiB | 22.42 GiB | 21.22 GiB | 21.17 GiB | 22.02 GiB | 21.46 GiB | 21.80 GiB | 21.64 GiB |
| server CPU a commit | 819.7 µs | 747.3 µs | 842.6 µs | 776.8 µs | 756.0 µs | 815.9 µs | 799.8 µs | 845.9 µs |
| server CPU, cores busy | 2.63 cores | 2.51 cores | 2.62 cores | 2.40 cores | 2.45 cores | 2.58 cores | 2.54 cores | 2.71 cores |
| guard: foreign CPU | 0.054 cores | 0.048 cores | 0.049 cores | 0.048 cores | 0.054 cores | 0.050 cores | 0.048 cores | 0.050 cores |
| 1-min load at the rep's start | 0.23 tasks | 0.74 tasks | 0.93 tasks | 0.94 tasks | 0.26 tasks | 1.05 tasks | 0.94 tasks | 0.88 tasks |

"commits, all types" is the five types' commits over the window. "device, a
write" is `nvme0n1`'s write time over its writes across the rep
(`/proc/diskstats`, the collector's), queueing included: it is what the rep
met and partly what it made, and the two are not separated here. In three of
the four adjacent pairs B's is the higher (A1 B1, A2 B2, B4 A4).

## Latency by type

| type, percentile | A1 | B1 | A2 | B2 | B3 | A3 | B4 | A4 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| NewOrder commits | 303,975 commits | 317,799 commits | 294,870 commits | 291,644 commits | 305,634 commits | 299,933 commits | 300,472 commits | 304,114 commits |
| NewOrder p50 | 2.68 ms | 2.47 ms | 2.75 ms | 2.73 ms | 2.60 ms | 2.72 ms | 2.67 ms | 2.71 ms |
| NewOrder p90 | 10.93 ms | 10.42 ms | 11.07 ms | 11.36 ms | 11.16 ms | 11.09 ms | 10.87 ms | 10.58 ms |
| NewOrder p95 | 13.12 ms | 12.92 ms | 13.23 ms | 13.55 ms | 13.03 ms | 13.14 ms | 13.11 ms | 12.88 ms |
| NewOrder p99 | 22.49 ms | 22.50 ms | 23.25 ms | 25.18 ms | 25.00 ms | 22.99 ms | 23.38 ms | 22.58 ms |
| NewOrder p99.9 | 175.76 ms | 345.23 ms | 314.37 ms | 350.85 ms | 320.14 ms | 313.83 ms | 253.78 ms | 222.72 ms |
| NewOrder max | 683.16 ms | 629.84 ms | 604.32 ms | 723.08 ms | 699.25 ms | 706.11 ms | 666.75 ms | 850.04 ms |
| Payment commits | 290,350 commits | 303,651 commits | 281,523 commits | 278,582 commits | 291,931 commits | 286,357 commits | 286,915 commits | 290,470 commits |
| Payment p50 | 3.49 ms | 3.28 ms | 3.61 ms | 3.50 ms | 3.37 ms | 3.49 ms | 3.55 ms | 3.62 ms |
| Payment p90 | 13.26 ms | 12.87 ms | 13.49 ms | 13.58 ms | 13.04 ms | 13.23 ms | 13.09 ms | 12.98 ms |
| Payment p95 | 16.35 ms | 16.02 ms | 16.67 ms | 16.68 ms | 15.96 ms | 16.27 ms | 16.36 ms | 16.17 ms |
| Payment p99 | 26.87 ms | 25.41 ms | 28.54 ms | 30.86 ms | 27.62 ms | 26.12 ms | 30.70 ms | 26.73 ms |
| Payment p99.9 | 365.45 ms | 347.47 ms | 360.61 ms | 360.92 ms | 360.34 ms | 361.98 ms | 361.83 ms | 359.49 ms |
| Payment max | 683.26 ms | 629.82 ms | 604.36 ms | 723.08 ms | 697.78 ms | 706.10 ms | 670.49 ms | 832.23 ms |
| OrderStatus commits | 27,059 commits | 28,216 commits | 26,226 commits | 25,933 commits | 27,174 commits | 26,656 commits | 26,718 commits | 27,037 commits |
| OrderStatus p50 | 0.50 ms | 0.47 ms | 0.51 ms | 0.50 ms | 0.49 ms | 0.50 ms | 0.49 ms | 0.50 ms |
| OrderStatus p90 | 2.54 ms | 2.33 ms | 2.54 ms | 2.56 ms | 2.46 ms | 2.50 ms | 2.49 ms | 2.53 ms |
| OrderStatus p95 | 4.87 ms | 4.47 ms | 4.76 ms | 5.43 ms | 5.39 ms | 4.82 ms | 4.90 ms | 4.74 ms |
| OrderStatus p99 | 15.49 ms | 16.98 ms | 17.32 ms | 16.39 ms | 17.15 ms | 16.92 ms | 16.94 ms | 16.87 ms |
| OrderStatus p99.9 | 64.55 ms | 114.90 ms | 81.50 ms | 92.31 ms | 67.35 ms | 100.00 ms | 70.61 ms | 75.76 ms |
| OrderStatus max | 679.53 ms | 508.11 ms | 501.02 ms | 533.94 ms | 399.53 ms | 614.31 ms | 662.61 ms | 541.02 ms |
| StockLevel commits | 27,112 commits | 28,328 commits | 26,358 commits | 26,047 commits | 27,356 commits | 26,810 commits | 26,836 commits | 27,192 commits |
| StockLevel p50 | 1.44 ms | 1.29 ms | 1.51 ms | 1.44 ms | 1.34 ms | 1.43 ms | 1.47 ms | 1.52 ms |
| StockLevel p90 | 2.86 ms | 2.58 ms | 2.93 ms | 2.89 ms | 2.74 ms | 2.85 ms | 2.85 ms | 2.88 ms |
| StockLevel p95 | 3.90 ms | 3.49 ms | 4.00 ms | 4.08 ms | 3.98 ms | 3.94 ms | 3.89 ms | 3.79 ms |
| StockLevel p99 | 13.38 ms | 12.68 ms | 13.73 ms | 13.91 ms | 13.71 ms | 13.69 ms | 14.51 ms | 12.69 ms |
| StockLevel p99.9 | 65.84 ms | 67.99 ms | 55.20 ms | 75.41 ms | 67.21 ms | 79.08 ms | 66.09 ms | 77.46 ms |
| StockLevel max | 680.76 ms | 508.03 ms | 381.74 ms | 538.18 ms | 420.51 ms | 675.69 ms | 344.39 ms | 489.68 ms |
| Delivery commits | 24,621 commits | 28,200 commits | 24,018 commits | 26,215 commits | 27,452 commits | 24,911 commits | 26,832 commits | 24,915 commits |
| Delivery p50 | 2.64 s | 0.62 s | 2.96 s | 0.52 s | 0.57 s | 2.99 s | 0.79 s | 3.42 s |
| Delivery p90 | 17.53 s | 2.68 s | 14.04 s | 2.76 s | 3.03 s | 9.01 s | 3.14 s | 14.13 s |
| Delivery p95 | 20.27 s | 3.22 s | 16.98 s | 4.32 s | 3.93 s | 11.07 s | 4.07 s | 16.81 s |
| Delivery p99 | 25.62 s | 4.83 s | 19.40 s | 5.04 s | 5.50 s | 15.45 s | 5.16 s | 21.39 s |
| Delivery p99.9 | 26.12 s | 5.18 s | 20.98 s | 5.22 s | 5.80 s | 17.24 s | 5.60 s | 22.31 s |
| Delivery max | 26.22 s | 5.25 s | 21.18 s | 5.26 s | 5.91 s | 17.46 s | 5.72 s | 22.47 s |

## B against A's spread

"worse" and "better" name B's reps outside A's lowest-to-highest: under it for
throughput and the Delivery ratio, over it for a latency. The last four rows
of each table are diagnostics, not bars. A spread of two reps is two points.

The default configuration (A1 B1 B3 A3):

| figure | A, lowest to highest | B, lowest to highest | B's mean against A's | B's reps outside A's spread |
| --- | --- | --- | --- | --- |
| NOPM | 85,695 NOPM to 86,850 NOPM | 87,324 NOPM to 90,800 NOPM | +3.2 % | worse: none; better: B1, B3 |
| commits, all types | 3,165.1 tps to 3,205.3 tps | 3,235.9 tps to 3,362.8 tps | +3.6 % | worse: none; better: B1, B3 |
| NewOrder p50 | 2.68 ms to 2.72 ms | 2.47 ms to 2.60 ms | -6.0 % | worse: none; better: B1, B3 |
| NewOrder p99 | 22.49 ms to 22.99 ms | 22.50 ms to 25.00 ms | +4.5 % | worse: B3; better: none |
| Payment p50 | 3.49 ms to 3.49 ms | 3.28 ms to 3.37 ms | -4.8 % | worse: none; better: B1, B3 |
| Payment p99 | 26.12 ms to 26.87 ms | 25.41 ms to 27.62 ms | +0.1 % | worse: B3; better: B1 |
| OrderStatus p50 | 0.50 ms to 0.50 ms | 0.47 ms to 0.49 ms | -5.1 % | worse: none; better: B1, B3 |
| OrderStatus p99 | 15.49 ms to 16.92 ms | 16.98 ms to 17.15 ms | +5.3 % | worse: B1, B3; better: none |
| StockLevel p50 | 1.43 ms to 1.44 ms | 1.29 ms to 1.34 ms | -8.6 % | worse: none; better: B1, B3 |
| StockLevel p99 | 13.38 ms to 13.69 ms | 12.68 ms to 13.71 ms | -2.5 % | worse: B3; better: B1 |
| Delivery p50 | 2.64 s to 2.99 s | 0.57 s to 0.62 s | -78.9 % | worse: none; better: B1, B3 |
| Delivery p99 | 15.45 s to 25.62 s | 4.83 s to 5.50 s | -74.8 % | worse: none; better: B1, B3 |
| Delivery completed / queued | 0.899 to 0.921 | 0.986 to 0.995 | +8.8 % | worse: none; better: B1, B3 |
| commit wait a commit | 2,596 µs to 2,669 µs | 2,557 µs to 2,685 µs | -0.4 % | - |
| lock wait a commit | 1,984 µs to 1,991 µs | 1,780 µs to 1,804 µs | -9.8 % | - |
| server CPU a commit | 815.9 µs to 819.7 µs | 747.3 µs to 756.0 µs | -8.1 % | - |
| device, a write | 3.099 ms to 3.328 ms | 3.241 ms to 3.267 ms | +1.3 % | - |

`ash_interval_ms = 100` (A2 B2 B4 A4):

| figure | A, lowest to highest | B, lowest to highest | B's mean against A's | B's reps outside A's spread |
| --- | --- | --- | --- | --- |
| NOPM | 84,249 NOPM to 86,890 NOPM | 83,327 NOPM to 85,849 NOPM | -1.1 % | worse: B2; better: none |
| commits, all types | 3,109.5 tps to 3,208.2 tps | 3,087.7 tps to 3,179.9 tps | -0.8 % | worse: B2; better: none |
| NewOrder p50 | 2.71 ms to 2.75 ms | 2.67 ms to 2.73 ms | -1.0 % | worse: none; better: B4 |
| NewOrder p99 | 22.58 ms to 23.25 ms | 23.38 ms to 25.18 ms | +5.9 % | worse: B2, B4; better: none |
| Payment p50 | 3.61 ms to 3.62 ms | 3.50 ms to 3.55 ms | -2.6 % | worse: none; better: B2, B4 |
| Payment p99 | 26.73 ms to 28.54 ms | 30.70 ms to 30.86 ms | +11.4 % | worse: B2, B4; better: none |
| OrderStatus p50 | 0.50 ms to 0.51 ms | 0.49 ms to 0.50 ms | -1.3 % | worse: none; better: B4 |
| OrderStatus p99 | 16.87 ms to 17.32 ms | 16.39 ms to 16.94 ms | -2.5 % | worse: none; better: B2 |
| StockLevel p50 | 1.51 ms to 1.52 ms | 1.44 ms to 1.47 ms | -4.3 % | worse: none; better: B2, B4 |
| StockLevel p99 | 12.69 ms to 13.73 ms | 13.91 ms to 14.51 ms | +7.6 % | worse: B2, B4; better: none |
| Delivery p50 | 2.96 s to 3.42 s | 0.52 s to 0.79 s | -79.6 % | worse: none; better: B2, B4 |
| Delivery p99 | 19.40 s to 21.39 s | 5.04 s to 5.16 s | -75.0 % | worse: none; better: B2, B4 |
| Delivery completed / queued | 0.902 to 0.908 | 0.991 to 0.993 | +9.6 % | worse: none; better: B2, B4 |
| commit wait a commit | 2,509 µs to 2,675 µs | 2,639 µs to 2,834 µs | +5.6 % | - |
| lock wait a commit | 2,051 µs to 2,060 µs | 1,847 µs to 1,916 µs | -8.4 % | - |
| server CPU a commit | 842.6 µs to 845.9 µs | 776.8 µs to 799.8 µs | -6.6 % | - |
| device, a write | 2.992 ms to 3.231 ms | 3.296 ms to 3.449 ms | +8.4 % | - |
## `oc_new_order`, and why Delivery keeps up

| figure | A1 | B1 | A2 | B2 | B3 | A3 | B4 | A4 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| deletes in the window | 243,747 rows | 279,182 rows | 239,603 rows | 260,106 rows | 271,691 rows | 246,197 rows | 265,555 rows | 246,295 rows |
| retired in the window (`purged`) | 0 rows | 279,260 rows | 0 rows | 260,145 rows | 271,760 rows | 0 rows | 265,612 rows | 0 rows |
| `est_delete_marked` at start / end | NULL / NULL | NULL / NULL | NULL / NULL | NULL / NULL | NULL / NULL | NULL / NULL | NULL / NULL | NULL / NULL |
| delete-marked at start / end (deletes less purged since mount) | 67,213 / 310,960 rows | 81 / 3 rows | 60,844 / 300,447 rows | 46 / 7 rows | 70 / 1 rows | 60,957 / 307,154 rows | 67 / 10 rows | 63,395 / 309,690 rows |
| leaves at start / end | 922 / 4,365 leaves | 474 / 2,369 leaves | 863 / 4,203 leaves | 459 / 2,198 leaves | 459 / 2,280 leaves | 832 / 4,231 leaves | 506 / 2,295 leaves | 874 / 4,316 leaves |
| lock waits, time | 53,723 waits, 382.4 s | 57,286 waits, 329.9 s | 51,906 waits, 376.7 s | 51,118 waits, 308.0 s | 55,070 waits, 320.1 s | 54,172 waits, 382.0 s | 55,491 waits, 337.4 s | 55,301 waits, 397.7 s |
| oldest-order read, client mean, first / last 30 s | 0.232 / 0.688 ms | 0.143 / 0.455 ms | 0.227 / 0.721 ms | 0.153 / 0.408 ms | 0.152 / 0.428 ms | 0.264 / 0.701 ms | 0.161 / 0.438 ms | 0.255 / 0.727 ms |
| Delivery completions a second, per 30 s | 127.5, 144.7, 124.1, 128.0, 105.0, 97.4, 94.0 /s | 156.7, 140.2, 133.0, 133.6, 130.2, 137.0, 109.3 /s | 121.8, 134.0, 114.5, 125.8, 115.3, 97.3, 92.0 /s | 123.3, 136.3, 139.3, 120.1, 124.0, 113.9, 117.0 /s | 149.9, 129.1, 113.9, 140.6, 126.0, 132.5, 123.0 /s | 129.5, 139.8, 128.0, 113.8, 112.7, 112.5, 94.0 /s | 139.5, 134.6, 131.9, 122.2, 130.4, 120.8, 115.0 /s | 138.9, 132.4, 135.0, 107.9, 114.4, 109.5, 92.4 /s |
| retire notes taken / dropped / pending at the end (`sys.meta`) | no such section | 340,924 / 0 / 131 notes | no such section | 318,589 / 0 / 170 notes | 331,059 / 0 / 87 notes | no such section | 331,356 / 0 / 189 notes | no such section |

- **B's delete-marked rows read 46 to 81 at the window's start and 1 to 10
  at its end**, with nothing dropped from the retire's queue; A ends each
  window with 300 to 311 thousand. The figure is `deletes` less `purged`
  since mount at the two ends: it is not sampled between them, a
  rolled-back `DELETE` would count in it (so it is an upper bound), and
  `est_delete_marked` read NULL in every rep.
- **B's relation has about half the leaves**, 2,198 to 2,369 at the end
  against 4,203 to 4,365: an `INSERT` that finds its leaf full compacts the
  resolved tombstones out in place of a split
  (`docs/spec/heap-and-tuple.md` §4.1e).
- **The oldest-order read is shorter and still grows**: 0.41 to 0.46 ms in
  the window's last 30 s against 0.69 to 0.73 ms, and in both arms about
  three times its first 30 s. TXN-AA-002-S2 derived that retiring rows does
  not bound this walk and that removing emptied leaves does
  (`txn-aa-002-s2-decision.md` §0.2): the leaves still grow 4.5 to 5 times
  across the window here, so KEY-AA-001-Q7 stands, and what these reps add
  is that over 210 s the shorter walk is enough for Delivery to keep up.
- Lock waits on the relation fell with it: 308 to 337 s summed over the
  window against 377 to 398 s. The counter is the relation's - every
  type's waits on its rows, NewOrder's among them; Delivery's part of it is
  not read.

## Waits (last run)

Every rep, exact, from `sys.wait_stats` (end less start, the eight cores
summed, over the rep's commits):

| wait a commit, by class (`sys.wait_stats`, end less start, cores summed) | A1 | B1 | A2 | B2 | B3 | A3 | B4 | A4 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Commit (`commit.wal_flush`) | 2,595.7 µs | 2,556.9 µs | 2,675.1 µs | 2,833.8 µs | 2,684.9 µs | 2,668.8 µs | 2,639.3 µs | 2,508.6 µs |
| Application (`app.lock_wait`) | 1,984.3 µs | 1,780.5 µs | 2,051.0 µs | 1,847.3 µs | 1,803.7 µs | 1,991.2 µs | 1,916.5 µs | 2,060.0 µs |
| CPU (`cpu.on_cpu`) | 980.6 µs | 886.4 µs | 1,017.5 µs | 946.9 µs | 915.1 µs | 989.3 µs | 964.2 µs | 1,013.0 µs |
| Scheduler | 151.9 µs | 111.9 µs | 146.2 µs | 121.7 µs | 117.7 µs | 147.0 µs | 121.6 µs | 149.2 µs |
| System I/O | 49.9 µs | 46.9 µs | 50.4 µs | 59.3 µs | 52.3 µs | 52.6 µs | 52.4 µs | 50.4 µs |
| User I/O | 2.1 µs | 1.7 µs | 3.3 µs | 2.0 µs | 1.9 µs | 1.8 µs | 2.2 µs | 0.9 µs |
| Idle (`idle.background`, not a session's) | 2,491.7 µs | 2,377.2 µs | 2,575.6 µs | 2,592.0 µs | 2,470.7 µs | 2,531.3 µs | 2,517.0 µs | 2,489.4 µs |

The last run of each arm in each set, `sys.ash` at `ash_interval_ms = 100`,
read once the driver had ended and before the server stopped. The window is
the driver's 210 s: a sample carries the instance's monotonic clock, set
against the driver's window by the host's offset between that clock and
unix time (read at the analysis; the last sample read is 3.92 to 3.94 s
after the window's end in all four reps). The sampler shows no ON_CPU: CPU
time reads as RUNNABLE under `cpu.on_cpu`, and `idle.client` is never sampled
(`docs/spec/sys-views.md` §6.7), so a share is of the window's non-idle
samples, the background's included.

| `sys.ash`, the window's samples | A2 | B2 | B4 | A4 |
| --- | --- | --- | --- | --- |
| samples in the driver's 210 s / read / late | 39,372 / 47,310 / 17 samples | 38,083 / 46,007 / 0 samples | 38,365 / 46,282 / 37 samples | 39,485 / 47,553 / 48 samples |
| last sample read, after the window's end | 3.92 s | 3.93 s | 3.92 s | 3.94 s |
| Commit share | 52.4 % | 55.3 % | 53.2 % | 50.9 % |
| Application share | 35.8 % | 33.2 % | 35.3 % | 36.8 % |
| CPU share | 10.9 % | 10.5 % | 10.5 % | 11.5 % |
| System I/O share | 0.8 % | 1.0 % | 0.9 % | 0.9 % |
| User I/O share | 0.0 % | 0.0 % | 0.0 % | 0.0 % |
| per core, Commit share, lowest to highest | 49.9 to 54.9 % | 52.4 to 57.5 % | 51.1 to 54.4 % | 49.4 to 51.9 % |
| per core, lock-wait share, lowest to highest | 34.0 to 37.3 % | 31.2 to 35.1 % | 34.1 to 36.8 % | 35.9 to 38.1 % |
| session / background samples | 38,707 / 665 samples | 37,374 / 709 samples | 37,693 / 672 samples | 38,808 / 677 samples |
| `ash_busy` / `ash_dropped` | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples |

**What bounds the cell, in both arms**: the log's sync and row locks. A
commit waits 2.5 to 2.8 ms for `commit.wal_flush` and 1.8 to 2.1 ms for a
lock, against 0.9 to 1.0 ms on CPU; 51 to 55 % of the window's samples are a
commit wait and 33 to 37 % a lock wait. Read a configuration at a time (the
spread tables' last rows): lock wait a commit falls in both, by 9.8 % at the
default configuration and 8.4 % at 100 ms; **commit wait a commit is at A's
at the default configuration (-0.4 %) and 5.6 % over it at 100 ms**, beside a
device write time 1.3 and 8.4 % over A's. Server CPU a commit falls 8.1 and
6.6 % and is a diagnostic, not a bar.

## The p99

Read from the four ASH reps' samples by how long each sampled wait had
already lasted (`wait_elapsed_us`). **ASH was read in the 100 ms
configuration only**: nothing in this section reads the default
configuration's reps.

| share of the window's session samples | A2 | B2 | B4 | A4 |
| --- | --- | --- | --- | --- |
| in `commit.wal_flush` for 10 ms or more | 18.24 % | 19.96 % | 18.70 % | 17.59 % |
| in `commit.wal_flush` for 20 ms or more | 13.99 % | 15.35 % | 14.81 % | 13.58 % |
| in `app.lock_wait` for 10 ms or more | 1.75 % | 1.07 % | 0.94 % | 1.60 % |
| in `app.lock_wait` for 20 ms or more | 0.28 % | 0.14 % | 0.14 % | 0.28 % |
| samples in `commit.wal_flush` for 10 ms or more, per core 0 to 7 | 880, 899, 831, 881, 927, 917, 908, 819 samples | 890, 987, 981, 961, 856, 943, 867, 976 samples | 898, 818, 804, 923, 835, 903, 918, 951 samples | 821, 819, 779, 838, 862, 962, 848, 897 samples |

- **In the 100 ms reps the longer waits in B are commit waits.** Both B
  reps are above both A reps in samples 10 ms or more into a commit wait
  (19.96 and 18.70 % against 18.24 and 17.59 %: B2 over its neighbour A2 by
  1.72 points, B4 over its neighbour A4 by 1.11, B4 over A2 by 0.46), and
  long lock waits are fewer in B. **This does not reach the default
  configuration**: there a commit's commit wait is at A's (-0.4 %) and
  NewOrder's p99 rose in B3 by 2.01 ms all the same.
- **No one core carries them.** The retire's driver runs on core 0's tick;
  core 0's long commit samples are not above the other cores' in B2 (890
  among 856 to 987) or B4 (898 among 804 to 951). That a step of the driver
  stalls core 0's sessions is not supported.
- **Not verified**: whether the retire's own log - one `SLOT_RETIRE` record
  a tombstone, 1,240 to 1,330 a second here, and the compacted leaves' page
  images - lengthens a group's flush; whether Delivery's 10 % more commits
  a second do; or whether the drive's higher write time in three of four
  pairs is the cause and not an effect. The check: `sys.commit_wait_spans`'
  window delta an arm (the collector does not read it), the log bytes a
  commit, and reps gated one by one.

## H6: a key `UPDATE` against its `DELETE` and `INSERT`

U is `UPDATE h6 SET id = <new> WHERE id = <old>` in autocommit, one round
trip. D is `BEGIN; DELETE ...; INSERT ...; COMMIT`, four round trips, moving
the same row to the same kind of key. A transaction's latency is the client's
wall clock; both arms pay one commit's sync.

**The rig's limits, as run**: U ran first in every pair of blocks and the
order was not rotated, so what a block leaves behind falls on one arm. D's
four round trips against U's one are inside its throughput, its latency and
its server CPU: the three compare the two statement forms as a client meets
them, not the engine's cost of the move alone. No statement's row count was
checked (the 20,000 rows at the end and `sys.relation_stats` say the arms
stayed in step). The rig keys `sys.wait_stats` without its core, which is
exact at `cores = 1` only.

First run, straight behind rep B2 (blocks 1 and 2 on a device still settling:
their commit wait a transaction is 465, 268 and 153 µs against 124 to 129 µs
after):

| block | arm | txns | tps | p0 | p25 | p50 | p90 | p99 | p99.9 | max | mean | server CPU a txn | commit wait a txn | ASH samples: commit / CPU / other |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | U (key `UPDATE`) | 9,363 txns | 1,872 tps | 120.8 µs | 134.5 µs | 151.8 µs | 404.6 µs | 11,122.2 µs | 13,118.5 µs | 1,031,499.7 µs | 532.9 µs | 30.9 µs | 464.7 µs | 44 / 7 / 4 samples |
| 1 | D (`DELETE` + `INSERT`) | 14,231 txns | 2,846 tps | 153.2 µs | 166.8 µs | 169.3 µs | 341.1 µs | 3,715.9 µs | 13,609.1 µs | 26,827.7 µs | 350.7 µs | 35.2 µs | 268.1 µs | 42 / 5 / 1 samples |
| 2 | U (key `UPDATE`) | 26,280 txns | 5,256 tps | 114.4 µs | 130.5 µs | 134.2 µs | 261.7 µs | 1,120.3 µs | 3,773.2 µs | 14,836.6 µs | 189.4 µs | 15.6 µs | 152.7 µs | 40 / 9 / 1 samples |
| 2 | D (`DELETE` + `INSERT`) | 27,638 txns | 5,528 tps | 146.1 µs | 161.5 µs | 162.6 µs | 187.8 µs | 273.3 µs | 2,432.9 µs | 60,816.4 µs | 180.5 µs | 24.3 µs | 127.7 µs | 39 / 10 / 1 samples |
| 3 | U (key `UPDATE`) | 31,226 txns | 6,245 tps | 113.6 µs | 130.1 µs | 131.6 µs | 236.4 µs | 378.5 µs | 2,209.0 µs | 5,192.6 µs | 159.4 µs | 13.6 µs | 127.8 µs | 41 / 9 / 1 samples |
| 3 | D (`DELETE` + `INSERT`) | 27,828 txns | 5,565 tps | 147.7 µs | 161.6 µs | 162.8 µs | 193.8 µs | 304.8 µs | 2,205.6 µs | 5,223.5 µs | 179.2 µs | 24.2 µs | 124.0 µs | 33 / 7 / 1 samples |
| 4 | U (key `UPDATE`) | 31,873 txns | 6,374 tps | 116.1 µs | 129.8 µs | 130.8 µs | 185.3 µs | 359.6 µs | 2,463.4 µs | 26,479.0 µs | 156.2 µs | 13.2 µs | 127.7 µs | 36 / 11 / 1 samples |
| 4 | D (`DELETE` + `INSERT`) | 28,156 txns | 5,631 tps | 148.9 µs | 161.5 µs | 162.6 µs | 188.8 µs | 252.7 µs | 2,409.4 µs | 5,205.2 µs | 177.1 µs | 24.2 µs | 123.8 µs | 36 / 9 / 1 samples |
| 5 | U (key `UPDATE`) | 31,092 txns | 6,218 tps | 117.1 µs | 129.9 µs | 131.2 µs | 233.9 µs | 384.1 µs | 2,423.1 µs | 5,199.7 µs | 160.1 µs | 13.7 µs | 128.7 µs | 40 / 8 / 0 samples |
| 5 | D (`DELETE` + `INSERT`) | 27,709 txns | 5,542 tps | 147.4 µs | 161.6 µs | 162.8 µs | 199.3 µs | 260.6 µs | 2,266.8 µs | 22,937.9 µs | 180.0 µs | 24.4 µs | 124.1 µs | 41 / 3 / 1 samples |
| 6 | U (key `UPDATE`) | 31,225 txns | 6,245 tps | 114.6 µs | 129.8 µs | 131.2 µs | 230.1 µs | 388.5 µs | 2,486.3 µs | 5,217.8 µs | 159.4 µs | 13.7 µs | 128.9 µs | 41 / 8 / 1 samples |
| 6 | D (`DELETE` + `INSERT`) | 27,987 txns | 5,597 tps | 149.6 µs | 161.6 µs | 162.7 µs | 189.9 µs | 275.9 µs | 2,350.6 µs | 5,212.4 µs | 178.2 µs | 24.1 µs | 123.7 µs | 25 / 18 / 1 samples |

Second run, 90 s behind rep A4. The device stalled in it: a transaction of
0.35 to 1.9 s in U3, U4, D2, D3 and D6, and a commit wait a transaction of
217 to 568 µs in U2 to U4, D1 to D3 and D6:

| block | arm | txns | tps | p0 | p25 | p50 | p90 | p99 | p99.9 | max | mean | server CPU a txn | commit wait a txn | ASH samples: commit / CPU / other |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | U (key `UPDATE`) | 32,702 txns | 6,540 tps | 116.7 µs | 130.1 µs | 131.1 µs | 173.8 µs | 344.4 µs | 1,894.8 µs | 4,521.7 µs | 152.2 µs | 13.0 µs | 123.5 µs | 38 / 12 / 1 samples |
| 1 | D (`DELETE` + `INSERT`) | 16,730 txns | 3,344 tps | 148.9 µs | 163.0 µs | 167.2 µs | 208.4 µs | 1,601.1 µs | 11,399.1 µs | 14,284.3 µs | 298.4 µs | 31.5 µs | 224.6 µs | 42 / 5 / 1 samples |
| 2 | U (key `UPDATE`) | 12,805 txns | 2,561 tps | 120.6 µs | 135.1 µs | 153.4 µs | 394.4 µs | 10,981.8 µs | 13,067.4 µs | 13,474.0 µs | 389.1 µs | 29.1 µs | 321.7 µs | 39 / 11 / 1 samples |
| 2 | D (`DELETE` + `INSERT`) | 10,646 txns | 2,129 tps | 158.7 µs | 167.4 µs | 171.9 µs | 380.6 µs | 11,085.1 µs | 17,071.5 µs | 353,587.2 µs | 468.8 µs | 39.8 µs | 371.2 µs | 43 / 6 / 1 samples |
| 3 | U (key `UPDATE`) | 20,340 txns | 3,905 tps | 117.6 µs | 130.2 µs | 131.7 µs | 263.6 µs | 1,197.4 µs | 3,714.3 µs | 422,075.1 µs | 255.2 µs | 14.8 µs | 217.3 µs | 39 / 11 / 6 samples |
| 3 | D (`DELETE` + `INSERT`) | 8,753 txns | 1,612 tps | 149.1 µs | 161.9 µs | 162.8 µs | 187.0 µs | 233.7 µs | 1,233.8 µs | 956,975.9 µs | 620.0 µs | 30.8 µs | 568.0 µs | 50 / 1 / 25 samples |
| 4 | U (key `UPDATE`) | 19,625 txns | 3,925 tps | 115.4 µs | 130.1 µs | 131.0 µs | 201.0 µs | 370.5 µs | 2,661.1 µs | 1,902,679.4 µs | 254.1 µs | 14.7 µs | 224.8 µs | 42 / 7 / 20 samples |
| 4 | D (`DELETE` + `INSERT`) | 28,113 txns | 5,623 tps | 148.8 µs | 162.2 µs | 163.1 µs | 189.0 µs | 252.9 µs | 2,389.5 µs | 5,348.4 µs | 177.4 µs | 24.2 µs | 123.7 µs | 29 / 15 / 1 samples |
| 5 | U (key `UPDATE`) | 31,573 txns | 6,313 tps | 116.0 µs | 130.0 µs | 131.0 µs | 226.9 µs | 378.6 µs | 2,447.3 µs | 5,215.4 µs | 157.7 µs | 13.4 µs | 127.8 µs | 38 / 10 / 1 samples |
| 5 | D (`DELETE` + `INSERT`) | 27,893 txns | 5,579 tps | 149.3 µs | 161.6 µs | 162.9 µs | 188.9 µs | 337.8 µs | 2,589.8 µs | 5,242.8 µs | 178.8 µs | 24.3 µs | 123.8 µs | 35 / 7 / 1 samples |
| 6 | U (key `UPDATE`) | 31,032 txns | 6,206 tps | 115.9 µs | 130.1 µs | 131.4 µs | 237.2 µs | 381.6 µs | 2,204.3 µs | 18,000.3 µs | 160.4 µs | 13.8 µs | 128.3 µs | 32 / 17 / 1 samples |
| 6 | D (`DELETE` + `INSERT`) | 18,467 txns | 3,181 tps | 148.6 µs | 162.0 µs | 162.9 µs | 187.4 µs | 244.4 µs | 2,610.0 µs | 1,205,550.9 µs | 313.9 µs | 26.0 µs | 262.0 µs | 43 / 9 / 21 samples |

`sys.commit_wait_spans`, the second run's delta a block:

| block | arm | commits | syncs_waited_1 | syncs_waited_2 | syncs_waited_3 | syncs_waited_4 | syncs_waited_5_or_more | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | U | 32,702 commits | 32,701 commits | 1 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.7 µs a commit | 0.0 µs a commit | 122.3 µs a commit | 0.5 µs a commit |
| 1 | D | 16,730 commits | 16,727 commits | 3 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 1.1 µs a commit | 3.6 µs a commit | 215.9 µs a commit | 4.1 µs a commit |
| 2 | U | 12,805 commits | 12,803 commits | 2 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 1.7 µs a commit | 6.6 µs a commit | 298.7 µs a commit | 14.6 µs a commit |
| 2 | D | 10,646 commits | 10,640 commits | 6 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 1.5 µs a commit | 6.3 µs a commit | 355.9 µs a commit | 7.6 µs a commit |
| 3 | U | 20,340 commits | 20,339 commits | 1 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.8 µs a commit | 12.8 µs a commit | 202.9 µs a commit | 0.8 µs a commit |
| 3 | D | 8,753 commits | 8,749 commits | 4 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.7 µs a commit | 191.0 µs a commit | 375.8 µs a commit | 0.5 µs a commit |
| 4 | U | 19,625 commits | 19,623 commits | 2 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.8 µs a commit | 41.3 µs a commit | 182.2 µs a commit | 0.5 µs a commit |
| 4 | D | 28,113 commits | 28,112 commits | 1 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.7 µs a commit | 0.0 µs a commit | 122.5 µs a commit | 0.4 µs a commit |
| 5 | U | 31,573 commits | 31,572 commits | 1 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.8 µs a commit | 0.0 µs a commit | 126.4 µs a commit | 0.5 µs a commit |
| 5 | D | 27,893 commits | 27,891 commits | 2 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.7 µs a commit | 0.0 µs a commit | 122.6 µs a commit | 0.4 µs a commit |
| 6 | U | 31,032 commits | 31,031 commits | 1 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.8 µs a commit | 0.1 µs a commit | 126.8 µs a commit | 0.6 µs a commit |
| 6 | D | 18,467 commits | 18,466 commits | 1 commits | 0 commits | 0 commits | 0 commits | 0.1 µs a commit | 0.7 µs a commit | 24.6 µs a commit | 236.2 µs a commit | 0.4 µs a commit |

- **Read on the blocks whose commit wait is 124 to 129 µs a transaction**
  (first run 3 to 6 of both arms; second run U1, U5, U6, D4, D5): U moves
  6,206 to 6,540 rows a second against D's 5,542 to 5,631 (+13 % on the
  means), at a p50 of 131 µs against 163 µs and a server CPU of 13.0 to
  13.8 µs a transaction against 24.1 to 24.4 µs. **U's p99 is the higher**:
  344 to 389 µs against 253 to 338 µs (about 90 µs on the means), and its
  p90 174 to 237 µs against 189 to 199 µs.
- **Not a second sync; the tail's cause is not read.** Nearly every commit
  of both arms waited for exactly one device sync (`syncs_waited_2` is 1 to
  6 commits a block), so the hypothesis that U's commits land behind a sync
  already running is refuted. `w4_sync`'s mean is 126.4 and 126.8 µs a
  commit in U5 and U6 against 122.5 and 122.6 µs in D4 and D5: 4 µs against
  a p99 gap of about 90 µs, and U1 has D's mean (122.3 µs) under a p99 of
  344.4 µs, so the mean sync does not carry the tail. D's figures hold
  three more round trips than U's, which makes U's higher p99 weigh the
  more.
- **`sys.relation_stats` counts a move as one `updates`**, and neither a
  `deletes` nor an `inserts` (first run: `updates` 161,559 is U's
  transactions with its 500 warm-up moves, `deletes` 154,049 is D's);
  `purged` 315,568 of the 315,608 tombstones both arms left, 50 notes
  pending, `key_rebinds` 0 - every new key met a retired slot or none.
- H6 decides nothing under `DEV-ASIS` (`bench/README.md`). What a decision
  needs: the blocks behind a gate of their own, the arms' order rotated, a
  block long enough for a p99 that is not 300 transactions, and the
  server's own time a statement beside the client's.

## Against this engine's earlier figures for the cell

TXN-AA-002-S1 ran the same arm M on the archive's `v3.6.10` binary under the
same cut of the method, one rep
(`instructions/v3.6.0/txn-aa-002-s1-switches.md` §1.1):

| figure | TXN-AA-002-S1 M (`v3.6.10`) | TXN-AA-002-S1 P (`PURGE` every 10 s) | A here (`863b0c2a5`) | B here (`5cd96b9d0`) |
|---|---|---|---|---|
| NOPM | 88,940 NOPM | 88,970 NOPM | 84,249 to 86,890 NOPM | 83,327 to 90,800 NOPM |
| completed / queued | 0.868 | 0.980 | 0.899 to 0.921 | 0.986 to 0.995 |
| Delivery p50 | 5.45 s | 1.17 s | 2.64 to 3.42 s | 0.52 to 0.79 s |
| NewOrder p50 / p99 | 2.67 / 22.40 ms | 2.61 / 22.74 ms | 2.68 to 2.75 / 22.49 to 23.25 ms | 2.47 to 2.73 / 22.50 to 25.18 ms |
| Payment p50 / p99 | 3.59 / 27.20 ms | 3.40 / 26.03 ms | 3.49 to 3.62 / 26.12 to 28.54 ms | 3.28 to 3.55 / 25.41 to 30.86 ms |
| `oc_new_order` delete-marked at the end | 305,929 rows | 8,703 rows | 300,447 to 310,960 rows | 1 to 10 rows |

A is 24 commits past `v3.6.10` and reads 2 to 5 % under S1's one M rep in
NOPM; S1 had no second rep to say whether that is inside its spread. **B does
without a statement what S1's arm P did with a `PURGE` every 10 s**, and
further: 0.986 to 0.995 against 0.980.

## Not verified

- The cause of the p99 rise (above); at the default configuration not even
  where the time went, no ASH having been read there.
- H4 for a relation that deletes nothing; H5 and the p99 over 600 s.
- `oc_new_order`'s delete-marked rows between the window's two ends.
- H6 behind a gate, with the arms' order rotated.
- Whether B's higher device write time is B's doing.
- Every figure is this host's: one NVMe, 8 P cores for the server.
