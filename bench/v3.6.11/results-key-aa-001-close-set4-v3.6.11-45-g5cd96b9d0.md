# KEY-AA-001 close, set 4 - arm M re-run, the opening commit against the closing one, six reps an arm at `ash_interval_ms = 100`: H4 re-judged

[measured] Measured 2026-12-05 01:21:20 to 02:18:37 UTC (10:21:20 to
11:18:37 (KST)) on `wf-key-aa-001` at `1c91cc1c3` and, from 01:25 UTC,
`82c70f703` (the merge of `origin/dev` at `55623850c`; neither changes the
servers measured). The servers are the close's two release builds, the same
files as sets 1 and 2: `863b0c2a5` (`v3.6.10-24-g863b0c2a5`, the milestone's
opening commit, **A**) and `5cd96b9d0` (`v3.6.11-45-g5cd96b9d0`, the closing
binary, **B**). Work order
`instructions/v3.6.0/workorder-key-aa-001-key-rebound-and-updated.md` §3 (H4),
§6 S6; `docs/inflight/known-gaps.md` KG-524. Run under the operator's word of
2026-12-05 (KST), option (B): "a DEV-GATED re-run of arm M, A and B
alternating, 4 more reps each, ASH in every rep; H4 is then re-judged on all
arm M reps of that configuration", the close's budget lifted for it. **Method
`DEV-GATED` as TXN-AA-002-S1 cut it** (KEY-AA-001-Q8, as sets 1 to 3 ran it).
No figure here is compared with a figure of another method.

This file continues `results-key-aa-001-close-v3.6.11-45-g5cd96b9d0.md` and
`results-key-aa-001-close-set3-v3.6.11-45-g5cd96b9d0.md` and changes nothing
in them: it reads their four arm M reps at `ash_interval_ms = 100` (A2, B2,
B4, A4) beside eight new ones.

**In one line**: over six reps an arm, **B's median (the midpoint of its
third and fourth reps) is on no bar's worse side of A's
lowest-to-highest** - inside it for throughput (NOPM -0.1 % on the means)
and each type's p99, below it for every p50 but OrderStatus's - and **every
type's p50 is lower** (NewOrder -1.9 %,
Payment -2.5 %, StockLevel -4.4 %, Delivery -78 %). **The short types' p99
means are higher**: NewOrder +4.0 %, Payment +4.2 %, OrderStatus +1.4 %,
StockLevel +0.5 %. None separates from A at six reps (exact one-sided
Mann-Whitney, B worse: p = 0.120, 0.155, 0.531, 0.242). **By the close's
first reading, rep by rep against A's highest, three B reps still cross**:
B7's NewOrder p99 (26.75 ms against 26.00) and B2's and B4's Payment p99
(30.86 and 30.70 ms against 29.81), the last two from the close's first
sets. **H4 is refuted on the per-rep reading, as the close read it; on
B's median against A's spread (KEY-AA-001-Q17, CLA's proposal adopted under
auto gate, run 1796433602210, chosen after these figures were read) no
regression is detected, at a power of about 1 in 6 against a cost of half a
rep-to-rep standard deviation** - NewOrder's +4.0 % is about 0.7 of A's. Not
a pass: the crossings and the +4 % p99 means stay open in KG-524. Beside them, B writes 1.1 % more bytes
a commit to the device in 1.5 % fewer writes, and its device write time is
6.3 % higher; commit wait a commit is 3.3 % higher, lock wait 8.1 % lower.

## Stamp

| | |
|---|---|
| Method | `DEV-GATED` as TXN-AA-002-S1 cut it (xfs on `/dev/mapper/fedora-root`, `nvme0n1`): 90 s idle and one lone-syncer probe before each set, 80,885 syncs / 6 s at 01:22:56 UTC (set 4) and 78,032 at 02:12:40 UTC (set 4b) against the gate's 73,332 (90 % of the rested 81,480); the harness restores the base and idles 90 s before every rep; **no probe a rep** |
| Version | A `v3.6.10-24-g863b0c2a5`; B `v3.6.11-45-g5cd96b9d0`. `kSuperBlockVersion` 44 in both |
| Binary | the close's copies `~/bench-runs/key-aa-001-s6/run/kds_server.base` (sha256 `960b07519cf14978...`) and `kds_server.head` (`49d6ec24e70bec7c...`), as in the close's Stamp; nothing was built for this set; pinned by the harness with `taskset -c 0-7` |
| Driver | the close's: the perf archive's `oltpc` and `harness/run.py`, unmodified, this run's copy at `c3eac14`, on CPUs 8-11, the collector on CPU 12 |
| Cell | `DBC-C02-ICR-KDS-0013` arm M as the close ran it (1 warehouse, 16 terminals, 4 delivery workers, `--templates mixed`, `cores = 8`, `durability = group`, `disk_queue = ring`, `buffer_pool_frames = 131072`; 45 s ramp-up + 210 s window, `--idle 90`, `--attempts 1`; no `PURGE` session), `ash_interval_ms = 100` with `sys.ash`, `sys.meta` and `sys.commit_wait_spans` read at the window's end **in every rep** |
| Order | set 4: A5 B5 B6 A6 A7 B7 B8 A8 (ABBA blocks, so each arm holds the earlier and the later slot of a pair equally often); set 4b: A5r. Read with the close's A2 B2 (set 1) and B4 A4 (set 2): **six reps an arm** |
| Discarded | **A5**, by the harness's guard (foreign CPU 0.47 cores against its 0.25 limit, 90 core·s of it `bash`): a wait loop of CLA's own spun on `/dev/zero` (`read -t 15 < /dev/zero`, which never meets a newline) for its window. Its figures (74,771 NOPM) are used nowhere. **A5r** replaced it after A8, behind a gate of its own; it holds the later slot, so A's six reps hold one more late slot than B's |
| Lock | `mlock measure`: set 4 asked and granted at 01:21:20 UTC, no wait, 2,959 s; set 4b asked at 02:10:39 UTC and granted at 02:11:03 UTC, 24 s behind this session's own build of the merged tree, 478 s with the wait |
| Host | 1-min load at the reps' starts, as the progress log read it, 4.0 to 4.7 in set 4 against 0.2 to 1.1 in sets 1 to 3; the harness's own reading at its window start 0.64 to 1.64; the guard read every used rep clean, foreign CPU 0.068 to 0.126 cores in set 4 against 0.048 to 0.050 in sets 1 and 2 (other sessions' `python`, 4 to 14 core·s a rep, and `claude`); every rep passed the four consistency conditions (`reps/*.checks.json`) |
| Waits | `sys.wait_stats`' window delta and `sys.ash` at 10 Hz in all twelve reps ("Waits (last run)"); A7's `sys.meta` read failed (connection reset as its server stopped), so its `ash_busy` is not read; `sys.commit_wait_spans` whole at each new rep's end (since mount, not a window delta) |
| Budget | lifted for this set by the operator's (B). The sets' own time: 3,413 s under the lock and 24 s waiting for it |
| PostgreSQL | not run; the floor for this cell is the perf archive's `DBC-C02-ICR-PGS-0004`, another harness series; no figure of it is set beside these |
| Archive | `archive/key-aa-001-close-set4-v3.6.11-45-g5cd96b9d0/`: the rig (`ab_cell4.sh`, `ab_cell4b.sh`, launchers, watchdogs, `timed.sh`, `analyze_set4.py` - the close's `analyze_ab.py` pointed at `ab4all.runs` - and `judge_set4.py`), the progress, probe, lock and watchdog logs, each new rep's `driver.json`, `host_load.json`, `checks.json` and commit spans (A5's too, for its discard), `ab4.summary.json` (every figure below, all twelve reps), `judge4.out`, `times.txt`. Each rep's `collect.json` and the raw ASH reads stay outside the tree under `~/bench-runs/dpa/runs/` (`ab4all.runs`) and `~/bench-runs/key-aa-001-s6/run/` |

### Cut, and what the method does not hold

- **No probe a rep**, as the close cut it: the device write time a rep is in
  the first table as what was met (2.99 to 3.93 ms).
- **A 210 s window, not the case's 600 s**, as the close ran it.
- The driver gives no p0 and no p25 for C02; its percentiles are as it
  writes them.
- **Set 4 ran under a higher host load** (1-min load 4.0 to 4.7 at the
  reps' starts against 0.2 to 1.1 in sets 1 to 3; foreign CPU 0.068 to
  0.126 cores against 0.048 to 0.050), and four of each arm's six reps ran
  in it, so the load falls on both arms alike; what it adds to a p99 is not
  separated. The guard read every used rep clean.
- **The default configuration (`ash_interval_ms` 1,000) is not re-run**; its
  four reps keep the close's reading (B3's NewOrder, Payment and StockLevel
  p99 and B1's and B3's OrderStatus p99 above A1 and A3). The operator's (B)
  names the one configuration with ASH.

## The verdict

| | hypothesis | verdict | on what |
|---|---|---|---|
| H4 | the retire costs a mixed workload nothing it can read | **refuted on the per-rep reading** (the close's); **no regression detected on B's median** (Q17's reading, low power: below) | six reps an arm at `ash_interval_ms = 100`: no bar's B median on the worse side of A's spread; three B reps cross A's highest in one figure each (B7 NewOrder p99, B2 and B4 Payment p99); no p99 separates at p < 0.1 (lowest 0.120). The clause on a relation that deletes nothing: not measured |
| H5 | with the retire on and no `PURGE`, Delivery keeps up | **holds** in all six B reps | completed / queued 0.988 to 1.000 against A's 0.893 to 0.930; delete-marked rows 0 to 19 at the window's end against 287 to 310 thousand |

**Q17, the reading, and why it was taken.** `bench/README.md` ("What a
change is judged by", CLA's `[design]`) says a change regresses when "any
type's p50 or p99 rises above" A's spread; whether "its p99" is each B rep or
B's figure is not written, and the close read it rep by rep at two reps an
arm. Rep by rep, the bar compares B's highest rep with A's: with the arms
exchangeable (no effect at all) and six reps each, B's highest is the higher
in half of all draws for each figure, and across the thirteen bars (NOPM,
commits a second, five types' p50 and p99, the Delivery ratio), correlated
as they are, the per-rep reading refutes a change that does nothing more
often than not. The
symmetric count says the same here: an A rep lies outside B's spread on the
worse side in throughput (A7) and in OrderStatus's p99 (A7). So the
per-rep reading's false alarm stays at one half a figure however many reps
are added (n = 2 as at the close, or 6): more reps do not let it tell a cost
from the drive's spread, which is what the operator's re-run asks. B's
median against A's spread moves the other way: with the arms exchangeable
it reads worse for a figure in about 29 % of draws at two reps an arm, 5 %
at six, 0.3 % at twelve, and a B shifted worse by half a rep-to-rep standard
deviation is caught in about 17 % of draws at six (100,000 seeded draws of
normal reps: `rig/calibrate_readings.py`, its table in
`calibrate_readings.out`; per-rep 50.0 % and median 5.1 % with no effect at
six reps, 70.8 % and 16.7 % at half a standard deviation). It grows more lenient as reps are added, and "holds"
on it means "not detected", not "no cost". **Trade-off,
stated**: the reading was chosen after these figures were read, and it is
the more lenient; both readings are printed below, and the +4 % p99 means
are recorded as open, not as cleared.

## The reps

| rep (run order) | A2 | B2 | B4 | A4 | B5 | B6 | A6 | A7 | B7 | B8 | A8 | A5r |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| server | A `863b0c2a5` | B `5cd96b9d0` | B `5cd96b9d0` | A `863b0c2a5` | B `5cd96b9d0` | B `5cd96b9d0` | A `863b0c2a5` | A `863b0c2a5` | B `5cd96b9d0` | B `5cd96b9d0` | A `863b0c2a5` | A `863b0c2a5` |
| set | 1 | 1 | 2 | 2 | 4 | 4 | 4 | 4 | 4 | 4 | 4 | 4b |
| NOPM | 84,249 NOPM | 83,327 NOPM | 85,849 NOPM | 86,890 NOPM | 83,936 NOPM | 83,998 NOPM | 84,274 NOPM | 82,632 NOPM | 85,328 NOPM | 85,679 NOPM | 83,975 NOPM | 86,721 NOPM |
| commits, all types | 3,109.5 tps | 3,087.7 tps | 3,179.9 tps | 3,208.2 tps | 3,109.6 tps | 3,114.9 tps | 3,113.1 tps | 3,053.8 tps | 3,161.0 tps | 3,176.1 tps | 3,097.9 tps | 3,202.7 tps |
| Delivery completed / queued | 0.902 | 0.993 | 0.991 | 0.908 | 0.989 | 1.000 | 0.913 | 0.930 | 0.988 | 1.000 | 0.893 | 0.903 |
| failed / serialization aborts | 0 / 11 | 0 / 24 | 0 / 10 | 0 / 18 | 0 / 13 | 0 / 15 | 0 / 11 | 0 / 9 | 0 / 19 | 0 / 15 | 0 / 18 | 0 / 12 |
| device, a write | 3.231 ms | 3.449 ms | 3.296 ms | 2.992 ms | 3.322 ms | 3.927 ms | 3.677 ms | 3.913 ms | 3.493 ms | 3.839 ms | 3.163 ms | 3.094 ms |
| device, written | 21.22 GiB | 21.17 GiB | 21.80 GiB | 21.64 GiB | 21.79 GiB | 21.40 GiB | 21.25 GiB | 20.85 GiB | 21.60 GiB | 21.52 GiB | 21.04 GiB | 21.52 GiB |
| device, KiB a commit | 34.07 KiB | 34.23 KiB | 34.23 KiB | 33.68 KiB | 34.99 KiB | 34.30 KiB | 34.08 KiB | 34.09 KiB | 34.12 KiB | 33.83 KiB | 33.91 KiB | 33.55 KiB |
| server CPU a commit | 842.6 µs | 776.8 µs | 799.8 µs | 845.9 µs | 795.9 µs | 767.0 µs | 842.2 µs | 837.7 µs | 782.8 µs | 781.4 µs | 835.7 µs | 819.8 µs |
| guard: foreign CPU | 0.049 cores | 0.048 cores | 0.048 cores | 0.050 cores | 0.068 cores | 0.123 cores | 0.115 cores | 0.126 cores | 0.115 cores | 0.072 cores | 0.098 cores | 0.068 cores |

"device, a write" is `nvme0n1`'s write time over its writes across the rep
(`/proc/diskstats`, the collector's), queueing included: what the rep met
and partly what it made. "set" names the gate a rep ran behind.

## Latency by type

| type, percentile | A2 | B2 | B4 | A4 | B5 | B6 | A6 | A7 | B7 | B8 | A8 | A5r |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| NewOrder commits | 294,870 | 291,644 | 300,472 | 304,114 | 293,776 | 293,992 | 294,958 | 289,212 | 298,647 | 299,878 | 293,911 | 303,524 |
| NewOrder p50 | 2.75 ms | 2.73 ms | 2.67 ms | 2.71 ms | 2.75 ms | 2.64 ms | 2.78 ms | 2.73 ms | 2.65 ms | 2.61 ms | 2.70 ms | 2.69 ms |
| NewOrder p90 | 11.07 ms | 11.36 ms | 10.87 ms | 10.58 ms | 11.25 ms | 11.42 ms | 11.05 ms | 11.42 ms | 11.19 ms | 11.26 ms | 11.26 ms | 10.92 ms |
| NewOrder p95 | 13.23 ms | 13.55 ms | 13.11 ms | 12.88 ms | 13.20 ms | 13.52 ms | 13.12 ms | 13.55 ms | 13.41 ms | 13.17 ms | 13.56 ms | 13.13 ms |
| NewOrder p99 | 23.25 ms | 25.18 ms | 23.38 ms | 22.58 ms | 22.84 ms | 24.66 ms | 22.95 ms | 26.00 ms | 26.75 ms | 25.20 ms | 24.63 ms | 22.84 ms |
| NewOrder p99.9 | 314.37 ms | 350.85 ms | 253.78 ms | 222.72 ms | 357.07 ms | 343.99 ms | 342.49 ms | 349.99 ms | 332.31 ms | 342.68 ms | 321.56 ms | 344.44 ms |
| NewOrder max | 604.32 ms | 723.08 ms | 666.75 ms | 850.04 ms | 693.33 ms | 658.28 ms | 603.16 ms | 1142.80 ms | 672.48 ms | 675.10 ms | 763.59 ms | 962.41 ms |
| Payment commits | 281,523 | 278,582 | 286,915 | 290,470 | 280,594 | 281,061 | 281,820 | 276,172 | 285,226 | 286,574 | 280,474 | 290,147 |
| Payment p50 | 3.61 ms | 3.50 ms | 3.55 ms | 3.62 ms | 3.58 ms | 3.47 ms | 3.61 ms | 3.57 ms | 3.45 ms | 3.43 ms | 3.57 ms | 3.52 ms |
| Payment p90 | 13.49 ms | 13.58 ms | 13.09 ms | 12.98 ms | 13.50 ms | 13.56 ms | 13.16 ms | 13.40 ms | 13.28 ms | 13.09 ms | 13.52 ms | 13.10 ms |
| Payment p95 | 16.67 ms | 16.68 ms | 16.36 ms | 16.17 ms | 16.54 ms | 16.50 ms | 16.44 ms | 16.67 ms | 16.39 ms | 16.07 ms | 16.60 ms | 16.25 ms |
| Payment p99 | 28.54 ms | 30.86 ms | 30.70 ms | 26.73 ms | 26.57 ms | 29.39 ms | 27.63 ms | 29.81 ms | 28.21 ms | 28.37 ms | 28.26 ms | 26.09 ms |
| Payment p99.9 | 360.61 ms | 360.92 ms | 361.83 ms | 359.49 ms | 364.61 ms | 363.59 ms | 361.63 ms | 360.47 ms | 360.66 ms | 361.14 ms | 359.79 ms | 357.46 ms |
| Payment max | 604.36 ms | 723.08 ms | 670.49 ms | 832.23 ms | 696.62 ms | 663.59 ms | 602.42 ms | 1142.77 ms | 672.47 ms | 680.21 ms | 763.60 ms | 621.33 ms |
| OrderStatus commits | 26,226 | 25,933 | 26,718 | 27,037 | 26,140 | 26,169 | 26,232 | 25,718 | 26,584 | 26,659 | 26,207 | 27,031 |
| OrderStatus p50 | 0.51 ms | 0.50 ms | 0.49 ms | 0.50 ms | 0.50 ms | 0.48 ms | 0.51 ms | 0.50 ms | 0.49 ms | 0.48 ms | 0.49 ms | 0.48 ms |
| OrderStatus p90 | 2.54 ms | 2.56 ms | 2.49 ms | 2.53 ms | 2.54 ms | 2.55 ms | 2.61 ms | 2.67 ms | 2.49 ms | 2.49 ms | 2.53 ms | 2.51 ms |
| OrderStatus p95 | 4.76 ms | 5.43 ms | 4.90 ms | 4.74 ms | 5.06 ms | 7.03 ms | 5.11 ms | 6.34 ms | 5.18 ms | 5.86 ms | 5.84 ms | 4.63 ms |
| OrderStatus p99 | 17.32 ms | 16.39 ms | 16.94 ms | 16.87 ms | 15.68 ms | 20.28 ms | 17.46 ms | 22.07 ms | 21.09 ms | 21.56 ms | 20.24 ms | 16.39 ms |
| OrderStatus p99.9 | 81.50 ms | 92.31 ms | 70.61 ms | 75.76 ms | 75.84 ms | 120.39 ms | 88.19 ms | 91.82 ms | 86.29 ms | 98.39 ms | 96.62 ms | 66.85 ms |
| OrderStatus max | 501.02 ms | 533.94 ms | 662.61 ms | 541.02 ms | 498.41 ms | 436.11 ms | 511.86 ms | 531.84 ms | 667.85 ms | 578.86 ms | 472.48 ms | 415.13 ms |
| StockLevel commits | 26,358 | 26,047 | 26,836 | 27,192 | 26,276 | 26,294 | 26,381 | 25,866 | 26,738 | 26,791 | 26,266 | 27,113 |
| StockLevel p50 | 1.51 ms | 1.44 ms | 1.47 ms | 1.52 ms | 1.48 ms | 1.42 ms | 1.53 ms | 1.50 ms | 1.43 ms | 1.42 ms | 1.49 ms | 1.49 ms |
| StockLevel p90 | 2.93 ms | 2.89 ms | 2.85 ms | 2.88 ms | 2.89 ms | 2.75 ms | 2.93 ms | 2.92 ms | 2.77 ms | 2.73 ms | 2.80 ms | 2.88 ms |
| StockLevel p95 | 4.00 ms | 4.08 ms | 3.89 ms | 3.79 ms | 4.02 ms | 3.86 ms | 3.94 ms | 3.99 ms | 3.81 ms | 3.77 ms | 3.82 ms | 3.98 ms |
| StockLevel p99 | 13.73 ms | 13.91 ms | 14.51 ms | 12.69 ms | 12.81 ms | 13.87 ms | 13.70 ms | 13.84 ms | 13.79 ms | 13.72 ms | 13.65 ms | 14.57 ms |
| StockLevel p99.9 | 55.20 ms | 75.41 ms | 66.09 ms | 77.46 ms | 56.69 ms | 65.68 ms | 77.40 ms | 77.34 ms | 79.21 ms | 66.81 ms | 62.92 ms | 65.05 ms |
| StockLevel max | 381.74 ms | 538.18 ms | 344.39 ms | 489.68 ms | 450.44 ms | 383.20 ms | 357.57 ms | 418.55 ms | 672.48 ms | 360.35 ms | 641.70 ms | 502.58 ms |
| Delivery commits | 24,018 | 26,215 | 26,832 | 24,915 | 26,230 | 26,611 | 24,351 | 24,326 | 26,620 | 27,075 | 23,701 | 24,762 |
| Delivery p50 | 2.96 s | 0.52 s | 0.79 s | 3.42 s | 0.56 s | 0.34 s | 2.46 s | 2.11 s | 0.62 s | 0.43 s | 1.53 s | 2.55 s |
| Delivery p90 | 14.04 s | 2.76 s | 3.14 s | 14.13 s | 2.25 s | 1.94 s | 11.59 s | 6.93 s | 2.61 s | 2.60 s | 14.00 s | 13.34 s |
| Delivery p95 | 16.98 s | 4.32 s | 4.07 s | 16.81 s | 2.61 s | 2.34 s | 14.75 s | 8.88 s | 2.89 s | 3.15 s | 17.54 s | 19.15 s |
| Delivery p99 | 19.40 s | 5.04 s | 5.16 s | 21.39 s | 3.21 s | 2.95 s | 18.95 s | 11.63 s | 3.20 s | 4.30 s | 21.55 s | 20.34 s |
| Delivery p99.9 | 20.98 s | 5.22 s | 5.60 s | 22.31 s | 3.51 s | 3.17 s | 19.69 s | 11.94 s | 3.73 s | 4.67 s | 23.16 s | 20.73 s |
| Delivery max | 21.18 s | 5.26 s | 5.72 s | 22.47 s | 3.54 s | 3.26 s | 19.76 s | 12.02 s | 3.82 s | 4.72 s | 23.57 s | 20.79 s |

## Both readings of H4

The spread rule, rep by rep (the close's reading): "worse" and "better" name
B's reps outside A's lowest-to-highest - under it for throughput and the
Delivery ratio, over it for a latency. The last six rows are diagnostics,
not bars.

| figure | A, lowest to highest | B, lowest to highest | B's mean against A's | B's reps outside A's spread |
|---|---|---|---|---|
| NOPM | 82,632 NOPM to 86,890 NOPM | 83,327 NOPM to 85,849 NOPM | -0.1 % | worse: none; better: none |
| commits a second, all types | 3,053.8 tps to 3,208.2 tps | 3,087.7 tps to 3,179.9 tps | +0.2 % | worse: none; better: none |
| new_order p50 | 2.69 ms to 2.78 ms | 2.61 ms to 2.75 ms | -1.9 % | worse: none; better: B4, B6, B7, B8 |
| new_order p99 | 22.58 ms to 26.00 ms | 22.84 ms to 26.75 ms | +4.0 % | worse: B7; better: none |
| payment p50 | 3.52 ms to 3.62 ms | 3.43 ms to 3.58 ms | -2.5 % | worse: none; better: B2, B6, B7, B8 |
| payment p99 | 26.09 ms to 29.81 ms | 26.57 ms to 30.86 ms | +4.2 % | worse: B2, B4; better: none |
| order_status p50 | 0.48 ms to 0.51 ms | 0.48 ms to 0.50 ms | -1.7 % | worse: none; better: B6, B8 |
| order_status p99 | 16.39 ms to 22.07 ms | 15.68 ms to 21.56 ms | +1.4 % | worse: none; better: B5 |
| stock_level p50 | 1.49 ms to 1.53 ms | 1.42 ms to 1.48 ms | -4.4 % | worse: none; better: B2, B4, B5, B6, B7, B8 |
| stock_level p99 | 12.69 ms to 14.57 ms | 12.81 ms to 14.51 ms | +0.5 % | worse: none; better: none |
| delivery p50 | 1.53 s to 3.42 s | 0.34 s to 0.79 s | -78.3 % | worse: none; better: B2, B4, B5, B6, B7, B8 |
| delivery p99 | 11.63 s to 21.55 s | 2.95 s to 5.16 s | -78.9 % | worse: none; better: B2, B4, B5, B6, B7, B8 |
| Delivery completed / queued | 0.893 to 0.930 | 0.988 to 1.000 | +9.4 % | worse: none; better: B2, B4, B5, B6, B7, B8 |
| commit wait a commit (us) | 2,508.6 µs to 2,903.8 µs | 2,639.3 µs to 2,870.1 µs | +3.3 % | - |
| lock wait a commit (us) | 1,943.0 µs to 2,060.0 µs | 1,749.4 µs to 1,916.5 µs | -8.1 % | - |
| server CPU a commit (us) | 819.8 µs to 845.9 µs | 767.0 µs to 799.8 µs | -6.4 % | - |
| device, ms a write | 2.992 ms to 3.913 ms | 3.296 ms to 3.927 ms | +6.3 % | - |
| ASH: commit.wal_flush >= 10 ms, % of session samples | 17.59 % to 20.81 % | 18.70 % to 20.45 % | +4.6 % | - |
| ASH: commit.wal_flush >= 20 ms, % of session samples | 13.58 % to 15.84 % | 14.54 % to 15.85 % | +4.6 % | - |

B's median rep against A's spread (Q17's reading), with two calibrations:
the A reps that lie outside B's spread on B's worse side (what the per-rep
reading would count against A if the arms were swapped), and an exact
one-sided Mann-Whitney test of B worse than A over the six and six reps
(U counts the pairs in which B's rep is the worse, ties a half; p is the
share of the 924 splits of the twelve reps into two sixes with a U as large).

"not on A's worse side" is `judge4.out`'s "inside A's spread" column: the
script tests one side only (a latency median at or under A's highest,
throughput and the Delivery ratio at or over A's lowest).

| figure | A, lowest to highest | B's median rep | not on A's worse side | A's reps outside B's spread on B's worse side | Mann-Whitney U (B worse), one-sided p |
|---|---|---|---|---|---|
| NOPM | 82,632 NOPM to 86,890 NOPM | 84,663 NOPM | yes | A7 | U = 20 of 36, p = 0.409 |
| commits a second, all types | 3,053.8 tps to 3,208.2 tps | 3,137.9 tps | yes | A7 | U = 16 of 36, p = 0.650 |
| new_order p50 | 2.69 ms to 2.78 ms | 2.66 ms | yes | A2, A6 | U = 7 of 36, p = 0.968 |
| new_order p99 | 22.58 ms to 26.00 ms | 24.92 ms | yes | none | U = 26 of 36, p = 0.120 |
| payment p50 | 3.52 ms to 3.62 ms | 3.48 ms | yes | A2, A4, A6 | U = 4 of 36, p = 0.991 |
| payment p99 | 26.09 ms to 29.81 ms | 28.88 ms | yes | none | U = 25 of 36, p = 0.155 |
| order_status p50 | 0.48 ms to 0.51 ms | 0.49 ms | yes | A2, A6, A7 | U = 7.5 of 36, p = 0.958 |
| order_status p99 | 16.39 ms to 22.07 ms | 18.61 ms | yes | A7 | U = 18 of 36, p = 0.531 |
| stock_level p50 | 1.49 ms to 1.53 ms | 1.44 ms | yes | A2, A4, A6, A7, A8, A5r | U = 0 of 36, p = 1.000 |
| stock_level p99 | 12.69 ms to 14.57 ms | 13.83 ms | yes | A5r | U = 23 of 36, p = 0.242 |
| delivery p50 | 1.53 s to 3.42 s | 0.54 s | yes | A2, A4, A6, A7, A8, A5r | U = 0 of 36, p = 1.000 |
| delivery p99 | 11.63 s to 21.55 s | 3.76 s | yes | A2, A4, A6, A7, A8, A5r | U = 0 of 36, p = 1.000 |
| Delivery completed / queued | 0.893 to 0.930 | 0.992 | yes | A2, A4, A6, A7, A8, A5r | U = 0 of 36, p = 1.000 |

## Waits (last run)

Every rep, exact, from `sys.wait_stats` (end less start, the eight cores
summed, over the rep's commits):

| wait a commit, by class (`sys.wait_stats`, end less start, cores summed) | A2 | B2 | B4 | A4 | B5 | B6 | A6 | A7 | B7 | B8 | A8 | A5r |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Commit (`commit.wal_flush`) | 2,675.1 µs | 2,833.8 µs | 2,639.3 µs | 2,508.6 µs | 2,751.1 µs | 2,870.1 µs | 2,712.3 µs | 2,903.8 µs | 2,781.2 µs | 2,831.2 µs | 2,783.8 µs | 2,588.0 µs |
| Application (`app.lock_wait`) | 2,051.0 µs | 1,847.3 µs | 1,916.5 µs | 2,060.0 µs | 1,879.6 µs | 1,765.5 µs | 1,999.0 µs | 1,951.2 µs | 1,827.2 µs | 1,749.4 µs | 1,943.0 µs | 1,952.1 µs |
| CPU (`cpu.on_cpu`) | 1,017.5 µs | 946.9 µs | 964.2 µs | 1,013.0 µs | 966.6 µs | 911.5 µs | 1,004.6 µs | 984.7 µs | 924.9 µs | 902.6 µs | 981.0 µs | 977.0 µs |
| Scheduler | 146.2 µs | 121.7 µs | 121.6 µs | 149.2 µs | 123.2 µs | 114.7 µs | 146.0 µs | 147.7 µs | 121.1 µs | 112.0 µs | 138.9 µs | 143.4 µs |
| System I/O | 50.4 µs | 59.3 µs | 52.4 µs | 50.4 µs | 50.7 µs | 52.8 µs | 52.8 µs | 61.1 µs | 51.7 µs | 54.3 µs | 52.3 µs | 47.5 µs |
| User I/O | 3.3 µs | 2.0 µs | 2.2 µs | 0.9 µs | 1.4 µs | 1.0 µs | 2.2 µs | 1.7 µs | 2.1 µs | 2.4 µs | 2.0 µs | 1.3 µs |
| Idle (`idle.background`, not a session's) | 2,575.6 µs | 2,592.0 µs | 2,517.0 µs | 2,489.4 µs | 2,583.7 µs | 2,561.6 µs | 2,567.9 µs | 2,614.6 µs | 2,531.6 µs | 2,525.7 µs | 2,583.1 µs | 2,510.1 µs |

| `sys.ash`, the window's samples | A2 | B2 | B4 | A4 | B5 | B6 | A6 | A7 | B7 | B8 | A8 | A5r |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| samples in the driver's 210 s / read / late | 39,372 / 47,310 / 17 samples | 38,083 / 46,007 / 0 samples | 38,365 / 46,282 / 37 samples | 39,485 / 47,553 / 48 samples | 38,108 / 45,924 / 61 samples | 38,021 / 45,808 / 20 samples | 39,224 / 47,178 / 6 samples | 39,328 / 47,277 / 17 samples | 38,332 / 46,197 / 33 samples | 38,133 / 46,069 / 68 samples | 38,870 / 46,825 / 45 samples | 38,797 / 46,662 / 41 samples |
| last sample read, after the window's end | 3.92 s | 3.93 s | 3.92 s | 3.94 s | 3.93 s | 3.92 s | 3.93 s | 4.53 s | 4.02 s | 3.91 s | 4.03 s | 3.92 s |
| Commit share | 52.4 % | 55.3 % | 53.2 % | 50.9 % | 54.7 % | 58.7 % | 53.7 % | 54.9 % | 56.4 % | 57.5 % | 54.3 % | 52.3 % |
| Application share | 35.8 % | 33.2 % | 35.3 % | 36.8 % | 33.9 % | 30.6 % | 34.1 % | 33.3 % | 32.6 % | 31.6 % | 33.6 % | 35.6 % |
| CPU share | 10.9 % | 10.5 % | 10.5 % | 11.5 % | 10.6 % | 9.7 % | 11.3 % | 10.8 % | 10.1 % | 10.0 % | 11.2 % | 11.2 % |
| System I/O share | 0.8 % | 1.0 % | 0.9 % | 0.9 % | 0.8 % | 0.9 % | 0.9 % | 1.0 % | 0.9 % | 0.9 % | 0.9 % | 0.8 % |
| in `commit.wal_flush` for 10 ms or more | 18.24 % | 19.96 % | 18.70 % | 17.59 % | 18.70 % | 20.08 % | 19.50 % | 20.81 % | 20.32 % | 20.45 % | 19.12 % | 17.70 % |
| in `commit.wal_flush` for 20 ms or more | 13.99 % | 15.35 % | 14.81 % | 13.58 % | 14.54 % | 15.06 % | 15.24 % | 15.84 % | 15.81 % | 15.85 % | 15.18 % | 13.60 % |
| in `app.lock_wait` for 10 ms or more | 1.75 % | 1.07 % | 0.94 % | 1.60 % | 1.09 % | 0.74 % | 1.29 % | 1.38 % | 0.87 % | 0.79 % | 1.41 % | 1.36 % |
| core 0's samples 10 ms or more into a commit wait, and the other cores' range | 880 (819 to 927) samples | 890 (856 to 987) samples | 898 (804 to 951) samples | 821 (779 to 962) samples | 829 (846 to 923) samples | 911 (881 to 1014) samples | 993 (895 to 984) samples | 983 (955 to 1046) samples | 898 (884 to 1020) samples | 838 (860 to 1057) samples | 941 (870 to 963) samples | 805 (789 to 918) samples |
| `ash_busy` / `ash_dropped` | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples | not read | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples | 0 / 0 samples |

`sys.ash` at `ash_interval_ms = 100` in all twelve reps, read once the
driver had ended and before the server stopped; the window is the driver's
210 s, set against the instance's monotonic clock by the host's offset as the
close's analysis read it (no reboot since). The sampler shows no ON_CPU (CPU
reads as RUNNABLE under `cpu.on_cpu`) and never samples `idle.client`
(`docs/spec/sys-views.md` §6.7), so a share is of the window's non-idle
samples.

**What bounds the cell, in both arms, unchanged from the close**: the log's
sync and row locks. A commit waits 2.5 to 2.9 ms for `commit.wal_flush` and
1.7 to 2.1 ms for a lock, against 0.9 to 1.0 ms on CPU; 51 to 59 % of the
window's samples are a commit wait and 31 to 37 % a lock wait. On the six
reps an arm: commit wait a commit +3.3 % on the means (A 2,509 to 2,904 µs,
B 2,639 to 2,870 µs), lock wait -8.1 %, server CPU a commit -6.4 % (a
diagnostic, not a bar).

## The p99

- **The long commit waits are where B's p99 differs, and they are inside
  A's spread.** Samples 10 ms or more into a commit wait: A 17.59 to 20.81 %,
  B 18.70 to 20.45 % (+4.6 % on the means); 20 ms or more: A 13.58 to
  15.84 %, B 14.54 to 15.85 %. With six reps, A7 alone reads the highest of
  the twelve at 10 ms (at 20 ms B8's 15.85 % is 0.01 above it), which the close's two A reps could not show.
- **B writes slightly more to the device a commit.** 33.55 to 34.09 KiB a
  commit in A, 33.83 to 34.99 KiB in B (+1.1 % on the means), in 1.5 % fewer
  writes a commit, so 2.6 % more bytes a write; the device write time a
  write is 2.99 to 3.91 ms in A and 3.30 to 3.93 ms in B (+6.3 %). The close
  found the log 0.75 % more bytes a commit in B (set 3's file); what the rest
  of the difference is - the retire's compacted leaves written back, or
  Delivery's 9.3 % more commits - is not read.
- **No one core carries them.** Core 0, which runs the retire's driver on its
  tick, is not above the other cores' range of long commit samples in any B
  rep (and below it in B5 and B8); it is above it in one A rep (A6).
- **Set 4 alone, with no rep of the close's first sets**: NewOrder's p99 A
  22.84 to 26.00 ms, B 22.84 to 26.75 ms; Payment's A 26.09 to 29.81 ms,
  B 26.57 to 29.39 ms - in this set no B rep is above A's spread in Payment's
  p99, and B2's and B4's 30.86 and 30.70 ms, which set 3's file could not
  explain, are the two highest of the twelve.

## Against this engine's earlier figures for the cell

The close's four reps of this configuration are inside this file's twelve;
set 3's arm P reps (another workload) are not read here. TXN-AA-002-S1's one
arm M rep on `v3.6.10` read 88,940 NOPM and NewOrder p50 / p99 2.67 /
22.40 ms at the default configuration and is not set beside a 100 ms rep
(`bench/README.md`: a changed `ash_interval_ms` is a configuration of its
own).

## Not verified

- Whether B's +4 % p99 means are a cost of the retire or the drive's: at six
  reps they do not separate (p = 0.120 and 0.155), and the method does not
  hold the device. `DEV-FIXED` would hold it; its rig needs root, which the
  runner's gate refuses (the third session's Stage log entry).
- What B's 1.1 % more bytes a commit are.
- H4 for a relation that deletes nothing; H5 and the p99 over 600 s; the
  default configuration with more than two reps an arm.
- Every figure is this host's: one NVMe, 8 P cores for the server.
