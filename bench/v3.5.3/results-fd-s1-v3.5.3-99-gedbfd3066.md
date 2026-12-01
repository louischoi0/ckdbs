# FD-S1 - the replay range at eight cores, the whole-page kinds' volume, a sync's live-run walk, the id window and the in-flight table under skew

Measured 2026-11-30 on `wf-fd` at `edbfd3066` (`v3.5.3-99-gedbfd3066`),
work order `instructions/v3.2.0/workorder-fd-log-volume-and-replay-range.md`.
Driver `tools/fd_s1.py` (on `tools/dh_s0.py`, `tools/db_s0_premise.py`,
`tools/db_close.py`), port 27531, data and WAL under
`$HOME/bench-runs/fd/` (xfs, a block device), the binary a copy
(`kds_server-fd-s1`).

**The binary.** `build-release` (`CMAKE_BUILD_TYPE=Release`) of the tree at
`edbfd3066` plus one measurement-only patch, never committed: under
`KDS_FD_PACK_ALL=1`, `storage::LogFullPageImage` sends its page through the
packing `WalManager::LogPageImage`. With the variable unset - every cell but
V's `pack` arm - the binary is the commit's.

**What was cut, against `bench/README.md`**: rule 4 (the host's load per
cell) is not met - `/proc/loadavg` was read once before the run (1.26) and
the driver records no per-cell load and runs no process scan; a run is not
discarded for a foreign process. No percentile table: FD-S1 takes volumes,
counts and a mount time, not latencies, and no A/B is made (the close's
overhead measurement is the milestone's). One host, one day. Time spent:
release build about 4 min, cells about 11 min (the first R pass, whose
`recovery_*` fields read a core other than core 0 in three rounds of five,
was discarded and re-run with the driver reading core 0; V and S are the
first pass's, which they did not depend on).

## R - the replay range at eight cores (KG-034, FD-Q1)

update-lit over 100,000 rows, 8 cores x 8 clients, `group`, the default
`checkpoint_interval_ms` (5 s), 50 s of load, `kill -9`, a mount on the same
files timed from exec to the first accepted connection. Five rounds.

| round | statements | mount s | records replayed | analysis ms | redo ms | committed replayed / statements | replay as seconds of load | WAL dir at kill MB (segments) | after mount MB | checkpoint runs |
|---|---|---|---|---|---|---|---|---|---|---|
| 0 | 1,085,653 | 0.81 | 3,731,900 | 414 | 241 | 0.856 | 42.8 | 335.5 (5) | 67.1 | 10 |
| 1 | 1,459,179 | 1.43 | 4,762,260 | 530 | 295 | 0.813 | 40.6 | 469.8 (7) | 134.2 | 10 |
| 2 | 1,239,123 | 0.98 | 4,690,699 | 518 | 281 | 0.943 | 47.1 | 402.7 (6) | 134.2 | 10 |
| 3 | 1,331,055 | 0.91 | 4,872,321 | 413 | 290 | 0.912 | 45.6 | 402.7 (6) | 67.1 | 9 |
| 4 | 1,355,397 | 0.98 | 4,868,021 | 514 | 296 | 0.894 | 44.7 | 469.8 (7) | 67.1 | 9 |

p0 / p25 / p50 / max of the mount: 0.81 / 0.91 / 0.98 / 1.43 s; of the
replay as seconds of load: 40.6 / 42.8 / 44.7 / 47.1 s. Every round counted
100,000 rows after the mount; `bad` (a statement answered other than
`UPDATED 1`) was 0 or 1 a round.

**Reading.** "Seconds of load" is an estimate (basis: the commits the mount
replayed over the statements the clients counted, times the 50 s window;
confidence: medium - the window includes the clients' ramp, and a statement
counted by a client may not have committed). At 5 s an interval, `cores + 1`
is 45 s: four rounds sit at or under it and round 2 is 0.4 of an interval
over it, inside the estimate's resolution. A 50 s run is about one rotation
(8 x 5 s): every core ran once or twice, so the fold left the mount's
completion checkpoint once, as KG-034 states. Against DH's one round
(`bench/v3.4.15/results-dh-close-v3.4.15-5-g22818e44.md`: 1,456,727 records,
0.72 s, 268.4 MB) the log here is written faster (about 25,000 statements a
second) and the mount replays 2.6 to 3.3 times as many records in about
1.4 times the time; the analysis pass (0.41 to 0.53 s) is the larger part.
**FD-Q1 (a)'s condition - the range passing `cores + 1` intervals in the
run - is not shown**: no retry of a lost turn is proposed.

## V - the whole-page kinds' volume (KG-032, KG-033, FD-Q2)

One core, the same 100,000-row table. `CREATE INDEX t_v ON t (v)`, then 15 s
of a 4-client named-key ascending insert into a fresh table (the append
splits'). Two rounds an arm; the index build's figures were identical in
both rounds.

| cell | arm | log bytes | verbatim images (bytes) | packed images (bytes) | `BTREE_SPLIT` records (bytes) | split share of the log |
|---|---|---|---|---|---|---|
| index build | off | 15,894,216 | 1 (8,224) | 3 (920) | 417 (10,307,680) | 64.9 % |
| index build | pack | 15,886,176 | 0 | 4 (1,104) | 417 (10,307,680) | 64.9 % |
| insert, round 0 | off | 92,729,688 | 0 | 26 (33,424) | 1,058 (26,101,920) | 28.1 % |
| insert, round 1 | off | 92,672,768 | 0 | 27 (39,376) | 1,060 (26,151,200) | 28.2 % |
| insert, round 0 | pack | 42,373,712 | 0 | 26 (33,920) | 496 (12,229,640) | 28.9 % |
| insert, round 1 | pack | 93,703,440 | 0 | 26 (33,064) | 1,073 (26,471,520) | 28.3 % |

(The insert's count varies with the host, 79,294 to 175,797 rows in 15 s;
the share does not.)

**Reading.** The verbatim image is not the volume. The online index build
imaged one page (its root), 8,224 bytes of a 15.9 MB build; packing it saves
8,040 bytes a build. The insert load logged no verbatim image. **The
whole-page volume is `BTREE_SPLIT`'s**: 65 % of the index build's log and
28 % of an ascending insert's, at about 24,700 bytes a split (three whole
pages). What packing the split's pages would save is not measured here;
estimate: a third to a half of the split's bytes (basis: an append split
leaves one full leaf, one nearly empty leaf and a parent; confidence: low).
FD-R2 keeps a split's format from moving without its own item, so FD-S2
builds nothing for it and the order records the proposal.

## A sync's live-run walk (KG-037)

From core 0's sync totals at each R round's kill: 285,640 to 376,387 device
syncs, each looking at 3.5 to 4.1 live segments on the mean
(`wal_sync_segments` / `wal_sync_calls`) and syncing 1.0
(`wal_sync_synced` / `wal_sync_calls`). The copy of the live run under the
device's table lock, timed alone by a micro-benchmark
(`$HOME/bench-runs/fd/syncwalk.cpp`, `-O2`, pinned to one CPU, uncontended,
2,000,000 iterations a size): 7.8 ns at 1 live segment, 12.0 ns at 5, 12.9
ns at 8, 19.6 ns at 16, 84.5 ns at 64. Against ET's 232.4 us `strict`
payment at 5 live segments, the walk is 0.005 % of a sync. Within what the
operator accepted at ET's close; no change is proposed.

## The id window under load and skew (KG-138)

Each core's `SHOW META` at each R round's kill. A busy core installed 38 to
97 windows in 50 s (4,096 ids each), the windows its spent ones asked for
being `txn_windows - txn_window_burns`. The load placer left one core idle
in every round (two sessions shared another, which committed about twice as
many statements): **the idle core burned its window every tick it pinned
the floor**, 39 to 56 burns and 155,648 to 225,280 ids in 50 s, about 4,500
ids a second; busy cores burned 1 to 39 windows. The 48-bit id space holds
about 2,000 years at that rate (estimate; basis: 2^48 / 4,500 per second;
confidence: high for the arithmetic, the rate is this load's).

## The in-flight table under skew (KG-139)

At 8 x 8 load every core's peak was 1 (one transaction at a time a session).
**Skew cell S**: four cores, so one batch core (core 0, `max(1, cores / 4)`),
1,100 sessions each `SET PRIORITY analytic`, `BEGIN`, one `UPDATE` held open.
Core 0's table reached its cap, `inflight_high_water_max` 1,024 on core 0,
while cores 1 to 3 held 0. 1,024 sessions wrote; the other 76 waited on
`res.txn_slot` on core 0 (152 waits, 152.1 s in all, the longest 1.000 s, the
lock family's fault net) and were refused (the driver's reply parse raised
on the refusal frame, so its text was not kept). **So one core can reach the
cap while others have room**: placement by priority confines `analytic`
sessions to the batch cores, and a 1,025th open writer there waits for a
slot and is refused at 1 s, as DJ built. No change is proposed: the skew
needs 1,024 writers open at once on the batch cores.
