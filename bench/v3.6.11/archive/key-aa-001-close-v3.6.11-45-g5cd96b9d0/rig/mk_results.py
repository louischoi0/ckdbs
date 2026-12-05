#!/usr/bin/env python3
"""KEY-AA-001-S6: writes the results file from log/tables.md's sections and the prose below."""
import re
D = "/home/ukjin/bench-runs/key-aa-001-s6"
OUT = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-key-aa-001/bench/v3.6.11/results-key-aa-001-close-v3.6.11-45-g5cd96b9d0.md"
t = open(f"{D}/log/tables.md").read()
sec = {}
for m in re.finditer(r"### (\S+)[^\n]*\n\n(.*?)(?=\n### |\Z)", t, re.S):
    sec[m.group(1)] = m.group(2).strip()
h6 = sec["h6"].split("\n\nrelation_stats")[0]
h6b_lat, h6b_spans = sec["h6b"].split("\n\nrelation_stats")[0].split("\n\n")
t5_stats, t5_ash = sec["T5"].split("\n\n")
doc = f"""# KEY-AA-001 close - the opening commit against the closing one on C02's mixed arm, and a key `UPDATE` against its `DELETE` and `INSERT`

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

{sec["T1"]}

"commits, all types" is the five types' commits over the window. "device, a
write" is `nvme0n1`'s write time over its writes across the rep
(`/proc/diskstats`, the collector's), queueing included: it is what the rep
met and partly what it made, and the two are not separated here. In three of
the four adjacent pairs B's is the higher (A1 B1, A2 B2, B4 A4).

## Latency by type

{sec["T2"]}

## B against A's spread

"worse" and "better" name B's reps outside A's lowest-to-highest: under it for
throughput and the Delivery ratio, over it for a latency. The last four rows
of each table are diagnostics, not bars. A spread of two reps is two points.

The default configuration (A1 B1 B3 A3):

{sec["T3a"]}

`ash_interval_ms = 100` (A2 B2 B4 A4):

{sec["T3b"]}
## `oc_new_order`, and why Delivery keeps up

{sec["T4"]}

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

{t5_stats}

The last run of each arm in each set, `sys.ash` at `ash_interval_ms = 100`,
read once the driver had ended and before the server stopped. The window is
the driver's 210 s: a sample carries the instance's monotonic clock, set
against the driver's window by the host's offset between that clock and
unix time (read at the analysis; the last sample read is 3.92 to 3.94 s
after the window's end in all four reps). The sampler shows no ON_CPU: CPU
time reads as RUNNABLE under `cpu.on_cpu`, and `idle.client` is never sampled
(`docs/spec/sys-views.md` §6.7), so a share is of the window's non-idle
samples, the background's included.

{t5_ash}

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

{sec["T6"]}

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

{h6}

Second run, 90 s behind rep A4. The device stalled in it: a transaction of
0.35 to 1.9 s in U3, U4, D2, D3 and D6, and a commit wait a transaction of
217 to 568 µs in U2 to U4, D1 to D3 and D6:

{h6b_lat}

`sys.commit_wait_spans`, the second run's delta a block:

{h6b_spans}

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
"""
open(OUT, "w").write(doc)
print(len(doc.splitlines()), "lines")
