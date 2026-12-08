# WAL-AG-001-S2 - an idle instance's writes and syncs, base against build

**Finding, after the fixes (§4, the final binary).** At one core and at
eight the build writes and syncs nothing once its warm-up runs are done:
from 150 s to shutdown, zero log, data and engine-log writes and syncs,
where the base makes 16.4 syncs a minute. The first run's eight-core residue
(below) was a defect in the gate, fixed, and the fix's review found a second
(a write inside a run carried past no other core), also fixed. A trickle
takes 10 cadence runs to the base's 20 with statement latency unchanged.
The loaded cell skips nothing; its rows/s reads 0.87 build over base by
pooled medians across both arm orders, which `DEV-ASIS` does not let be read
as a finding and no mechanism explains (§4.3): **unresolved, not claimed
either way**.

**Finding of the first run (`e0d4f8a60`, §1 to §3).** At one core the build writes and syncs nothing from its second
cadence period to the end of a 5-minute idle window, where the base writes
and syncs every period. At eight cores it does not reach zero: after the
8-period warm-up it still takes one forced run about every 75 s, which cuts
syncs by 83 % from the base (8.2 to 1.4 a minute) and leaves H1's "zero"
unmet. A trickle (one INSERT a second) takes half the cadence runs (10 of 20)
with no change in statement latency. A loaded instance skips nothing
(`checkpoints_idle_skipped` 0 in 3 of 3 reps), and its rows/s delta is inside
the within-arm spread.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.6.0/workorder-wal-ag-001-an-idle-instance-writes-nothing.md` §2 H1 to H5, Q7 (a); census `instructions/v3.6.0/wal-ag-001-s0-idle-census.md` |
| Run | 2026-12-08 13:09:32 to 13:26:39 UTC (22:09 to 22:26 (KST)), no cell cut |
| Branch / commit | `wal-ag-001-idle-checkpoint-skip` at `e0d4f8a60`, `git describe --tags` = `v3.6.24-9-ge0d4f8a60`. Tree: `CLAUDE.md` modified (docs only, not a build input); nothing else |
| Arm A (base) | `/home/ukjin/bench-runs/wal-ag-001/kds_server.base`, the opening commit `61a0993ec`; sha256 `e3efee2d356e99131df82492116dd13834c14d8d0bc514ac9f05891b3271c950`; mtime 2026-12-08 12:38:12 UTC |
| Arm B (build) | `.../kds_server.build`, code of `e0d4f8a60`; sha256 `39ba603e7c70f90d30df009a26f73d8e1d9225bfa6dbbd68b74094bf11d4170c`; mtime 13:06:54 UTC |
| Binary provenance | Both are copies in `~/bench-runs/wal-ag-001/`, and every server started from them. The build binary's mtime is 2 min older than the commit's timestamp (13:08:59 UTC); no file under `include/`, `src/` or `sim/` is newer than the binary, so the binary holds the committed sources. Not verifiable further without a rebuild |
| Device | `/dev/mapper/fedora-root` (xfs, `df -T`) on the host's NVMe `nvme0n1`; data files and WAL under `~/bench-runs/wal-ag-001/s2/`, never tmpfs |
| Build type | `build-release` |
| **Method** | **`DEV-ASIS`**: the host's NVMe, the probe not read, adopted on the operator's standing go-ahead of 2026-12-08. The idle and trickle cells are syscall counts and do not depend on the device's state; the loaded cell's rows/s is read only as the arm-against-arm delta of alternating runs, never as an absolute figure |
| Server | `kds.conf.sample` with `data_file`, `cores`, ports and `log_dir` set per cell; `checkpoint_interval_ms = 15000`, `durability = group`, `checkpoint_backlog = datasync`, `checkpoint_publish = needed`; `checkpoint_skip_log_percent` left at its code default 20 (build; the base does not have it). The two arms' configs differ in no other key |
| Machine | load average 4.8 (1 min, falling from a 6.4 five-minute reading, source not identified) at launch, 0.2 at the end; `pgrep cc1plus` empty at launch; `ps` shows no CPU consumer above 0.5 % |
| Driver | `archive/wal-ag-001-s2-v3.6.24-9-ge0d4f8a60/driver/` (`s2_run.sh`, `s2_server.sh`, `s2_client.py`, `s0_count.py`, `anch.py`); not under `tools/`, which has no entry for it, so `bench/docs/` carries none. The command is `s2_run.sh <outdir>` |
| Raw | `archive/wal-ag-001-s2-v3.6.24-9-ge0d4f8a60/` (configs, `kdb.log`, `meta.txt`, `latency.csv`, `load.txt`, `wait_stats.txt`, gzipped strace traces; no data file or WAL) |

**These are relative figures.** Each comparison is base against build inside
one window; no figure here is a baseline for another run
(`bench/README.md`, "A figure is relative evidence only"). PostgreSQL was
not measured: the cells count an engine's own syscalls, and no twin exists
for them.

**Row-set size (rule 9) does not apply** to the idle and trickle cells: they
carry no row set, and the rule under test is a function of log bytes, not of
rows. The loaded cell inserts 1,024-row statements (1.1 to 1.3 GB of log between marks) and
names that one size.

**Counting.** `strace -f -tt -y` on `write, pwrite64, writev, pwritev,
fsync, fdatasync, sync_file_range, rename, unlink, ftruncate, fallocate`;
`s0_count.py <trace> <skip_s> <trim_s>` groups by file. Idle window: skip 30 s
(mount), trim 5 s (shutdown); a second read skips 150 s so the 8-core warm-up
falls outside. `anchor published` lines are counted in `kdb.log` over the same
window. Times in `kdb.log` are epoch seconds at 1 s resolution.

## 1. Idle: one instance, 5.5 minutes, no session

Four servers at once, one per arm and core count, all started within one
second; the window is 295 s.

| arm | cores | window | anchors | log writes | log bytes | log syncs | data writes (8 KiB) | data syncs | engine-log writes |
|---|---|---|---|---|---|---|---|---|---|
| base | 1 | 30 s on | 20 | 40 | 1,760 | 40 | 20 | 40 | 40 |
| build | 1 | 30 s on | **0** | **0** | **0** | **0** | **0** | **0** | **0** |
| base | 8 | 30 s on | 20 | 40 | 1,760 | 40 | 20 | 40 | 40 |
| build | 8 | 30 s on | 9 | 18 | 792 | 18 | 9 | 18 | 18 |
| base | 8 | 150 s on (175 s) | 12 | 24 | 1,056 | 24 | 12 | 24 | 24 |
| build | 8 | 150 s on (175 s) | **2** | 4 | 176 | 4 | 2 | 4 | 4 |

Per minute, from the same counts: the base writes 8.1 log writes, 8.1 log
syncs and 4.1 data writes (33 KB) and 8.1 data syncs; the build at 8 cores
from 150 s on writes 1.4 log writes, 1.4 log syncs, 0.7 data writes (5.6 KB)
and 1.4 data syncs. A run's whole cost on the base is fixed: 2 log writes
(88 bytes of records, 44 B each), 2 log `fdatasync`s, one 8 KiB data write,
2 data `fsync`s, 2 engine-log lines. The 20 and 12 base anchors are one
period (15 s) each at the rate of 4 a minute.

**1 core (H1 holds).** The build published at mount and once at +15 s (LSN
4096, then 4184 to 4272) and then not again until the shutdown run at +315 s.
Zero writes, bytes and syncs to log, data and engine log from +30 s to the
end of the window. Apart from the mount and its one run, the instance made no
syscall in the traced set.

**8 cores (H1 refuted as written).** The warm-up is as designed: the eight
cores publish once each, at +0 (all eight, the mount's) and then one core
a period from +15 s to +120 s (core 3, 0, 1, 2, 4, 5, 6, 7). From +120 s it
is not silent: core 3 published at +195 s and core 0 at +270 s, a forced run
about every 75 s (5 periods). In the 150 s window that is 2 runs, 4 log
syncs, 4 data syncs: 83 % fewer syncs than the base's 24, but not zero.
Cause `[assumed]`, from the rule's text in `checkpointer.hpp` and not from a
probe: a forced run is owed to every core whose mark is below the data floor
(the "L1" clause), so once a write is seen, each of the eight cores takes one
forced run, four periods apart in turn, and a run's own 88 bytes of records
count as "moved". Whether those forced runs end after eight of them (about
10 minutes) or continue forever is **unmeasured**: the window ended at
330 s with two forced runs seen. Checking it needs a 15-minute idle cell at
8 cores; this run was held to the 25-minute budget and did not extend.

**Wait accounting (rule 3): does not apply.** An idle instance has no
statement to decompose; the table is the whole of what it does.

## 2. Trickle: cores 8, one INSERT a second for 300 s

Two servers at once, one INSERT of one row a second to each over the debug
text port (300 INSERTs each, 0 errors). Window 30 s on, trim 5 s (265 s) for
the file counts; `SHOW META` over the whole 300 s for the runs.

| | base | build | build / base |
|---|---|---|---|
| cadence runs taken (`checkpoints_recorded`) | 20 | 10 | 0.50 |
| periods not taken (`checkpoints_idle_skipped`) | n/a (key absent) | 10 | |
| `anchor published` lines in `kdb.log`, whole run (incl. 8 at mount, 8 at shutdown) | 36 | 26 | |
| data-file pages written (8 KiB), window | 83 | 47 | 0.57 |
| data-file syncs, window | 37 | 20 | 0.54 |
| log syncs, window | 288 | 280 | 0.97 |
| log writes, window | 302 | 283 | 0.94 |
| engine-log writes, window | 36 | 18 | 0.50 |

H3's half holds: runs and pages fall by half. The log syncs barely move
because 265 of the 280 to 288 are the INSERTs' own commits, one a second; a
run adds 1 to 2 syncs and the skip removes 8 of them in the window. H3 says
runs fall "to one every time 12.8 MiB of log has gathered"; at the 460 bytes a
second the window's log writes show (122,856 bytes in 265 s) the log gathers
12.8 MiB in about 8 hours, so the rule alone would take no run; the 4-period time bound is what takes the 10 runs seen
(`checkpoint_log_since_mark` = 93,680 bytes at the end). Taken runs are 10 of
20, not 5 of 20 (one in four periods): the 8-core rotation of cores and the
per-core mark, not tested here.

### Statement latency (300 INSERTs a arm, µs, client-side round trip)

| arm | n | p0 | p25 | p50 | p90 | p99 | max |
|---|---|---|---|---|---|---|---|
| base | 300 | 421 | 940 | 1,161 | 1,734 | 28,342 | 31,853 |
| build | 300 | 358 | 851 | 1,097 | 1,586 | 28,508 | 31,981 |
| base, INSERT 31 on | 270 | 465 | 925 | 1,135 | 1,479 | 1,934 | 2,076 |
| build, INSERT 31 on | 270 | 358 | 835 | 1,078 | 1,446 | 1,740 | 2,832 |

No rise. The p99 of 28 ms in the full rows is the first 24 INSERTs: the same
20 INSERTs (numbers 2 to 6, 8 to 15, 18 to 24) take 22 to 32 ms in both arms
at the same positions, which an engine change cannot cause and which reads as
a client or socket warm-up (delayed acknowledgement on the debug port);
cause `[assumed]`, unprobed. The rows from INSERT 31 on are the steady figure.
The build reads 5 to 8 % lower at p25 to p90; one run per arm gives no noise
floor, and the p0, p25, p50 and p90 deltas of 63 µs, 89, 64 and 148 µs are
not against a noise floor (none was established in this cell), so none is
claimed.

**Wait accounting (rule 3).** The statement is a commit: its p50 of about
1.1 ms is the round trip plus the group commit's log sync, which the 280 log
syncs a window (one a second) show is one sync a statement. Waits were not
collected for this cell (ASH is read on the loaded cell's last rep, below);
the share of the sync inside the 1.1 ms is therefore not measured.

## 3. Loaded: cores 8, pinned to CPUs 0-7, 4 connections of 1,024-row INSERTs, 60 s

Arms alternated A B A B A B in one window (about 6 min), a fresh server and
data file per cell. Rows/s is the driver's `rows / elapsed`.

| rep | base rows/s | build rows/s | build / base | build `idle_skipped` | runs taken base / build | `log_since_mark` build (bytes) |
|---|---|---|---|---|---|---|
| 1 | 147,801 | 103,772 | 0.70 | 0 | 3 / 3 | 1,287,596,456 |
| 2 | 99,577 | 97,301 | 0.98 | 0 | 3 / 3 | 1,191,378,648 |
| 3 | 79,535 | 107,551 | 1.35 | 0 | 3 / 3 | 1,077,383,040 |
| mean | 108,971 | 102,875 | 0.94 | | | |

The noise is larger than any delta. The base's own three reps span 79,535 to
147,801 (1.86x), the build's 97,301 to 107,551 (1.11x); the pair ratios run
0.70, 0.98, 1.35. The sequence base 147.8k, 99.6k, 79.5k falls monotonically
through the window as the device's cache fills (`CLAUDE.md`, ukjin NVMe note);
with the order fixed ABABAB the build always runs after its base, so a
time trend is not separable from an arm effect with 3 reps. The 0.94 of the
means is **not a finding**: no delta is claimed in either direction.

**H5 holds.** The build skipped no period in any rep (`checkpoints_idle_skipped`
0, 3 of 3), and took as many runs as the base (3 each, per rep, in the
65-second life of the cell). The log since the last mark is 1.1 to 1.3 GB,
about 90 times the 12.8 MiB threshold, so the loaded cell does not
approach the limit; it is the case where the rule has nothing to do, and
that is what is shown.

### Waits, last rep (rep 3), `sys.wait_stats` summed over 8 cores

| event | base n | base total s | base max ms | build n | build total s | build max ms |
|---|---|---|---|---|---|---|
| `commit.wal_flush` | 9,328 | 444.6 | 1,474 | 12,608 | 430.4 | 3,141 |
| `idle.background` | 2,106 | 19.7 | 41 | 2,596 | 17.8 | 168 |
| `cpu.on_cpu` | | 16.7 | | | 21.6 | |
| `sysio.wal_write` | 32 | 6.3 | 1,318 | 72 | 9.8 | 2,918 |
| `sysio.checkpoint` | 2,168 | 3.1 | 234 | 2,880 | 5.2 | 614 |
| `sched.run_queue` | 11,618 | 2.5 | 21 | 15,626 | 5.3 | 27 |

The commit's log sync is the wait: 90 % of base's and 88 % of build's
recorded wait time. `sysio.checkpoint` is 0.6 % and 1.1 % of it, and the
rep-3 build row is higher in count and in its maximum (614 ms against
234 ms); one rep per arm, a count that tracks the build's 35 % higher
throughput in that rep, and the rule skipping nothing, so the row reads as
the work done and not as a cost of the change. No lock, horizon or
eviction wait was recorded in either arm.

## Verdicts

| | verdict | basis |
|---|---|---|
| H1 idle writes zero from the first quiet period | **holds at 1 and 8 cores on the final binary (§4.1)**; first run: held at 1, not at 8 | final: zero in every counted class from 150 s to shutdown at both core counts, 600 s (`s2b`, the floor's fix alone) and 330 s (`s2c`, both fixes). First run's 8-core residue: a gate defect, §4 |
| H2 the checkpoint is the idle instance's writes | **held** | base idle: log, data and engine log each carry only the per-run set above; the build with no run writes nothing |
| H3 trickle: fewer runs and pages, no latency rise | **holds, at half not one in four** | runs 20 to 10, pages 83 to 47, no latency rise (p50 1,161 and 1,097 µs, inside noise); final binary the same (§4.2) |
| H4 crash reading `[quiet-wrong]` | **not measured here** | Q10's simulation harness cells, not this file |
| H5 loaded: the rule skips nothing | **holds** | `idle_skipped` 0 in 3 of 3 reps, and in the final binary's rep-3 cells of both orders; rows/s: §4.3, unresolved |

## What the run teaches

- The saving is real where the instance is idle and one core holds all of
  it: 8.1 log syncs, 8.1 data syncs and 4.1 data writes a minute go to zero.
  Eight cores keep a residual that is not yet explained by a measurement.
- **The residual is the next thing to read**, not the rule's threshold: the
  idle 8-core run still takes a forced run every 75 s after warm-up. The open
  question is whether it ends (each core owed one forced run) or repeats
  forever (a run's records re-open the debt). A 15-minute 8-core idle cell
  decides it; the first reading would make H1 true after about 10 minutes.
- Under a trickle the threshold never fires; the time bound carries the
  saving, which is half the runs, not three-quarters. The saved syncs are
  small beside the INSERTs' own commits (8 of 288).
- A loaded instance pays nothing for the rule visible in this run, but the
  loaded cell's noise (1.86x within an arm) is too large to put a bound on a
  small cost; the claim is "skips nothing", not "costs nothing".

## Not measured, cut or open

- 8-core idle beyond 330 s (above).
- Several idle instances beside one loaded one (Q7 (b)): not run; the
  work order proposes it only if (a) leaves the gain in doubt.
- The overhead A/B of the milestone (Q7's other half) with a latency-sensitive
  loaded cell and more than 3 reps: not run.
- The suite and the crash cells (H4, Q10): not run here.

## 4. The final binary: the gate's two defects fixed, read again

**Stamp of §4.** Run 2026-12-08 13:34:59 to 14:09:22 UTC (22:34 to 23:09
(KST)). Same host, device, server config, driver and method (`DEV-ASIS`)
as §1 to §3. Arm A as above. Arm B: `kds_server.build2` (the floor's fix
alone; sha256 `0878adddfad9fd8f237ebf2577c198b5c61d74a380a944b4ace0506e9708808f`)
for `s2b`, `kds_server.build3` (both fixes; sha256
`1c1db518d0558a1629b5b64cea6893292395a1691082bbaed66f1c570c59502b`, mtime
13:43:01 UTC) for `s2c`, built in `build-release` from the uncommitted tree
on `e0d4f8a60` that became the S2 commit; the tests changed after the copy,
`src/` and `include/` did not. Raw: `archive/.../s2b/`, `archive/.../s2c/`,
drivers `s2b_idle.sh`, `s2c_quiet.sh`, `s2c_load.sh`, `s2c_rev.sh`.

**The defect behind §1's eight-core residue.** `CheckpointGate::TryEnter`
raised the data floor before the gate's `running_` and spacing checks.
Cores tick in phase, so the next core in turn asked while another core's
run was mid-way - its begin record appended, its mark not yet set - read
that run's own records as a moved log, raised the floor above every other
core's mark, and was refused; every run re-armed the force. Fixed: the
floor is read only on a real entry. **Its review found the second**: a
write that lands between a run's entry and its mark is absorbed into the
mark and raised no floor, so the other cores' contributions - and `D` -
stayed below it while the instance stayed idle. Fixed: the run reads the
log's append point at its entry, after its begin call, at its end record
and at its mark, and a gap no own record explains raises the floor at the
mark (`wal.md` §11).

### 4.1 Idle

| cell | window | base anchors | build anchors | build writes and syncs from 150 s |
|---|---|---|---|---|
| `s2b`, 600 s, cores 1 | 445 s counted | 42 (one each 15 s) | 3 (2 at start, 1 at shutdown) | **0** |
| `s2b`, 600 s, cores 8 | 445 s | 56 | 24 (8 at mount, 8 warm-up, 8 at shutdown) | **0** |
| `s2c`, 330 s, cores 1 | 175 s | 24 | 3 | **0** |
| `s2c`, 330 s, cores 8 | 175 s | 38 | 24 | **0** |

The base, both cells: 8.1 log `fdatasync`s and 8.1 data `fsync`s a minute
in every window. The eight-core build's anchors are the 8 warm-up runs at
mount, then the cadence warm-up - one each 15 s for 8 periods, each core
in turn, since a core with no mark always runs - ending before 150 s; then
no forced run at all (§1's build took one every 75 s from there), then nothing until the 8 shutdown runs; the counted window from
150 s holds no write or sync of any class in either build cell.

### 4.2 Trickle (cores 8, one INSERT a second, 300 s, `s2c`)

| | base | build |
|---|---|---|
| anchors (incl. 8 warm-up and 8 shutdown) | 36 | 26 |
| data writes / syncs | 98 / 86 | 68 / 64 |
| log syncs | 347 | 335 |
| INSERT latency p0 / p25 / p50 / p99 / max (µs) | 493 / 950 / 1,276 / 32,614 / 1,258,693 | 409 / 1,019 / 1,305 / 37,441 / 1,248,006 |

Runs 20 to 10 between warm-up and shutdown, as in §2. Latency: p50 +29 µs
and p99 +4.8 ms over 300 statements each, where one statement moves the
p99 by its own gap (the third-largest); read as no change.

### 4.3 Loaded (cores 8, pinned 0-7, 4 connections of 1,024-row INSERTs, 60 s)

Two sets: ABABAB (base first), then BABABA (build first), one window,
fresh server and data file per cell.

| set | pair | base rows/s | build rows/s | build / base |
|---|---|---|---|---|
| ABABAB | 1 | 165,619 | 89,852 | 0.54 |
| ABABAB | 2 | 99,655 | 96,575 | 0.97 |
| ABABAB | 3 | 110,441 | 87,869 | 0.80 |
| BABABA | 1 | 110,972 | 102,010 | 0.92 |
| BABABA | 2 | 91,171 | 95,326 | 1.05 |
| BABABA | 3 | 107,570 | 94,704 | 0.88 |
| median of 6 | | 109,006 | 95,015 | 0.87 |

`idle_skipped` 0 and 3 runs taken in each arm's rep 3, both sets; the
log since the mark 0.79 and 1.18 GB, 60 to 90 times the threshold. Waits,
rep 3 (`sys.wait_stats`, core 0's rows as captured): `commit.wal_flush`
total 217.4 / 220.0 s (ABABAB base / build) and 216.3 / 218.7 s (BABABA),
the same make-up in all four; `sysio.checkpoint` 1.3, 0.8, 3.0, 1.3 s.

**Reading.** The base's own spread is 91,171 to 165,619 (1.82x), the
first cell of the window the highest as in §3; the build's is 87,869 to
102,010 (1.16x). The build wins 1 of 6 pairs. Under `DEV-ASIS` nothing is
read across cells, and the change offers no mechanism: under load the gate
answers "not idle" each period (the log is far over the threshold), takes
the same runs, and adds three reads of the append point a run. The §1 run
of the gate without either fix read 0.94 (build won 1 of 3). **Not a
finding in either direction; whether the build costs a loaded instance
anything is unverified.** The method that would settle it is `DEV-GATED`
or `DEV-FIXED` with more reps; it was not run, the close's measurement
budget being spent (about 50 minutes of cells across §1 to §4).
