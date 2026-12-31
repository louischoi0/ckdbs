# HA-AA-001-S4 - the failover drill: what a killed primary loses, and how long its standby takes to serve

[measured] **With `wal_seal_interval_s = 5`, `kill -9` of the primary lost the
commits of its last 2.40 s and 2.43 s under C02 and of its last 3.40 s without
it.** What a kill at the worst instant would have lost was 7.4 s under C02 and
6.1 s without. **`PROMOTE` answered in 4.61 s and 5.14 s under C02 and in
0.68 s without.** Every commit owed was there, in each cell.

**H5 is refuted as to what a promotion is made of, and holds as to its
size**: seconds, but undo was 0.12 s and 0.99 s of it. The rest is applying what
was in hand, the last restart point, and a second scan of the log.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-ha-aa-001-a-warm-standby.md`, S4: R3, R6, H5, and the two figures of §0 |
| Build | `v3.7.11-42-g2d08a172e`, `Release`, `KDS_WAL_SEGMENT_POOL=ON`; server sha256 `a94734760e4d4591...`, driver `f484ae94e3f10eb5...` |
| Method | **`DEV-GATED`**, CLA's choice under the auto gate (runner run 1798706495023), not the operator's: a cell starts after 90 s idle on a probe at or above 90 % of the rested one |
| Device probe | rested 13,038 syncs/s; admitting probes 12,967, 13,041 and 12,904 syncs/s |
| Host | Intel Core Ultra 7 270K Plus, **both servers on it**: the primary and the promoted server on CPUs 0-7, the driver on 8-11, the standby while it follows on 12-15 (E cores) and moved to 0-7 at the kill, the drill's clients on 16-23; data, log, archive and standby on one NVMe drive, xfs |
| Shape | `busy`: the perf archive's C02 (1 warehouse, 16 terminals, `only-dlw`), and beside it 2 sessions of autocommit `INSERT`s and 8 of list-append transactions. `quiet`: those 10 sessions alone. `cores = 8`, `buffer_pool_frames = 131072`, `durability = group`, `checkpoint_spread_percent = 90`, `disk_queue = ring`, `wal_seal_interval_s = 5` |
| Window | 32 to 33 s a cell up to the kill; 2026-12-31 18:11 to 18:25 (KST), under `mlock measure`; load average 0.32 to 0.88 at each start, no build running |
| Raw | `archive/ha-aa-001-s4/`: `run.json`, `run.log`; `first-run.json` (§5). The driver is `tools/ha_drill.py` |

**What was cut.** One cell without C02 and two with it: too few for a spread,
and each loss is one draw of the kill's instant, which is why §2 gives every
segment's age. C02's own throughput is not reported, since the driver writes its
summary at an end it did not reach. No PostgreSQL or Oracle side was run, and this engine has
no earlier figure of a failover: no delta is taken. The perf archive's reports
were searched for a standby, a failover or a promotion, and hold none.

## 1. The failover

| | quiet | busy | busy, sampled |
|---|---|---|---|
| **loss, seconds**: the kill, less when the first missing commit was answered | 3.40 s | 2.40 s | 2.43 s |
| lost of the drill's own answered commits | 1,991 of 22,859 commits | 287 of 9,627 commits | 70 of 9,721 commits |
| lost of C02 (New-Order, Payment), against the killed primary mounted again | 0 commits | 842 and 759 commits | 359 and 368 commits |
| **`PROMOTE`, asked to answered** | 0.68 s | 4.61 s | 5.14 s |
| ... until the follower took the ask | 0.00 s | 1.66 s | 0.36 s |
| ... its last restart point | 0.00 s | 0.76 s | 1.68 s |
| ... the mount | 0.67 s | 2.19 s | 3.10 s |
| the first write answered, from the asking | 0.68 s | 4.61 s | 5.15 s |
| the killed primary's own crash mount, for scale | 0.35 s | 1.93 s | 2.03 s |

The promotion was asked for as soon as the primary was dead. **An operator's
time to notice, decide and stop the old primary is in none of these figures.**

| the promotion's mount, by its own recovery line | quiet | busy | busy, sampled |
|---|---|---|---|
| analysis | 62 ms | 453 ms | 560 ms |
| redo (0 records applied: each page had them) | 76 ms | 832 ms | 966 ms |
| undo | 357 ms | 124 ms | 994 ms |
| the rest of the mount: checkpoint, audit, peers, listeners | 179 ms | 777 ms | 584 ms |
| records scanned | 81,154 records | 1,853,431 records | 2,170,852 records |
| losers, compensations | 1 loser, 0 records | 5 losers, 2 records | 5 losers, 79 records |

## 2. What a kill at any instant would have lost

For each segment, the age of its oldest commit when the archive held it whole:
the loss had the kill come just before.

| | quiet | busy | busy, sampled |
|---|---|---|---|
| segments | 5 segments | 7 segments | 7 segments |
| p0 | 5.22 s | 3.54 s | 3.73 s |
| p25 | 5.58 s | 4.03 s | 4.31 s |
| p50 | 5.67 s | 4.41 s | 4.65 s |
| max | 6.10 s | 7.36 s | 5.91 s |

It is the sum of three waits, each checked against `docs/spec/backup.md` B11a:

| | quiet | busy | busy, sampled |
|---|---|---|---|
| the seal, past its due instant, max (below 0: the segment filled first) | 0.078 s | 0.004 s | -0.071 s |
| the archiver's look, max; it sleeps up to 1 s | 0.72 s | 0.66 s | 0.72 s |
| the copy of 64 MiB, p50 and max | 0.38 and 0.44 s | 0.57 and 1.70 s | 0.56 and 1.34 s |

**R6 held in every cell.** Under C02 a segment filled in 3 to 5 s, so the
interval sealed only some of them, and the loss was set by the fill, the look and
the copy.

## 3. How far behind the standby runs

| | quiet | busy | busy, sampled |
|---|---|---|---|
| lag, sampled every 50 ms: p50 | 3.40 s | 4.45 s | 4.35 s |
| p99 | 6.36 s | 7.74 s | 7.31 s |
| max | 6.57 s | 8.00 s | 7.57 s |
| of it, a segment in the archive until applied: p50 | 0.56 s | 1.44 s | 1.61 s |
| max | 0.58 s | 2.98 s | 2.09 s |

The standby kept up: a segment was applied in 1.1 to 3.0 s and one arrived each
3 to 5 s, on E cores, reading and writing the drive the primary syncs to. Q7's one
thread was enough here.

## 4. What was checked

- **R3, R6**: every commit answered before the append point was last seen inside
  the archive is on the promoted instance (20,847, 9,327 and 9,606 commits), and
  none is there that was sent after a missing one was answered: a prefix.
- **History** (`tests/bs/history.hpp`): 18,916, 8,661 and 8,430 transactions
  over 8 sessions, 0 anomalies.
- **C02**: the driver's four consistency checks hold on each promoted instance.
- **The killed primary**, mounted again, has every commit it answered, and each
  promoted list is a prefix of its list. What is missing is the archive's to have
  lacked, and not the promotion's to have dropped.
- **Controls**: with one ledger row, or one list element, taken out of the same
  answers, the same checks refuse them, in every cell.

## Waits (last run)

The primary of the last cell, `sys.ash` at 10 Hz past the first 5 s: 6,325
samples over 8 cores. The standby was not sampled.

| | share |
|---|---|
| `commit.wal_flush` (Commit) | 91.5 % |
| runnable (CPU) | 3.7 % |
| `app.lock_wait` (Application) | 3.6 % |
| `sysio.wal_write` (System I/O) | 1.2 % |

A `commit.wal_flush` wait was 5.35 ms in the mean (`sys.wait_stats` since the
mount). The sampler shows no `ON_CPU`, and the writer and archiver threads are
not sampled. `sys.lock_waits` and `sys.wait_histogram` were not collected.

## 5. The runs before this one

- **`first-run.json`**: the same drill before its review, one cell of each kind,
  2026-12-31 17:57 to 18:06 (KST). Its gate was weak: it took
  5,614 syncs/s for the rested drive. It read a longer promotion, **6.79 s under
  C02**, of which 1.38 s was the undo of 3 losers in 164 records, 2.91 s
  analysis and redo over 3,849,379 records, and 2.49 s the rest. **So 5.14 s is
  not the most a promotion of this shape takes.** Its `copy_s` counts files that
  were there before it looked.
- **Trials run back to back with no rest** missed R6: a copy begun 3.9 s after
  its seal, and one copy that took 6.0 s. Rested, neither came back. Those
  readings are from the trials' output and were not kept. An archive on the log's
  own drive makes the loss the drive's.

## 6. What it says of the engine

- **The bound an operator buys is `n` plus the archiver's pass, and not `n`**:
  at 5 s, up to 6.1 s quiet and 7.4 s under load. The look's 1 s and the copy are
  what HA-AB would take away.
- **A promotion reads its log twice.** The mount scanned 1.9 and 2.2 million
  records and applied none: 1.3 and 1.5 s of the 4.6 and 5.1 s. It grows with the
  log since the restart point, up to two of the primary's checkpoint runs, and not
  with what is undone.
- **The follower hears an ask between segments**: up to a segment's apply, 1.66 s
  here, passes first.
- Unexplained: undo took 357 ms in the quiet cell for one loser and no
  compensation. What the phase holds besides was not read.
