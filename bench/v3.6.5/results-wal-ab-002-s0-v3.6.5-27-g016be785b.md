# WAL-AB-002-S0 - the `DEV-FIXED` rig verified on the host's kernel; H1 not executed

[verified] The rig makes, levels, flushes, remounts and gives back a
memory-backed `null_blk` device on 7.3.6; **H1 (the method's own
repeatability) is not executed**, so no stage measures under `DEV-FIXED`
until it is run and holds (the order's R1). Work order:
`instructions/v3.6.0/workorder-wal-ab-002-pool-read-on-a-fixed-device.md`.

## Stamp

| row | value |
|---|---|
| Method | **`DEV-FIXED`**, levels `L0`, `L100`, `L1000`, each in cache mode `wt` (write-through) and `wc` (1 GiB volatile cache) |
| Measured tree | `v3.6.5-27-g016be785b` (the rig at `016be785b`); the run's checkout was `8548683d1` (`v3.6.5-30-g8548683d1`, committed 14:32:22 UTC), whose tree is identical to `016be785b`'s; no engine binary runs in this file |
| Kernel | `7.3.6-300.fc45.x86_64` (`archive/wal-ab-002-s0/verify/kernel.txt`) |
| Device | `/dev/kdsfixed` (`/sys/block/kdsfixed` exists: this kernel names a configfs disk after its directory), 8,192 MiB memory-backed, 4 KiB blocks, `discard=1`, XFS mounted `noatime,discard` at `/mnt/kds-devfixed` |
| Rig installed | by the operator, 2026-12-03 14:35:59 UTC; `/usr/local/sbin/kds-devfixed` sha256 `29da8034...` equal to `rig/devfixed.sh` (`verify/rig-sha256.txt`) |
| Run | `s0_verify.sh` under `mlock measure`, 2026-12-03 14:36:26 to 14:37:01 UTC (35 s); any wait for the lock before 14:36:26 is unverified (the handoff's session did not record one) |
| Host load | not recorded per cell: `s0_verify.sh` runs no engine cell (`bench/README.md` rule 4 binds a cell) |
| Waits (last run) | none: no engine ran, so no `sys.ash` exists to read |
| Raw | `bench/v3.6.5/archive/wal-ab-002-s0/verify/` (`verify.log`, `verify.jsonl`, 54 lines) |

## 1. A sync's latency and what the device sees `[measured]`

2,000 syncs a row, each a 4 KiB `pwrite` + `fdatasync` on a file on the
device (`rig/flushprobe.py`); flushes and writes a sync from
`/proc/diskstats`. Every row's attributes were read back from the device
before it ran (`verify.log`).

| mode | level | p0 | p25 | p50 | p90 | p99 | max | flushes / sync | writes / sync |
|---|---|---|---|---|---|---|---|---|---|
| `wt` | L0 | 1.8 µs | 1.9 µs | 1.9 µs | 2.0 µs | 2.2 µs | 27.9 µs | 0.0 flushes | 1.0 writes |
| `wt` | L100 | 102.7 µs | 102.9 µs | 104.1 µs | 104.4 µs | 108.6 µs | 228.8 µs | 0.0 flushes | 1.0 writes |
| `wt` | L1000 | 1,004.5 µs | 1,012.9 µs | 1,014.1 µs | 1,014.8 µs | 1,023.2 µs | 1,119.8 µs | 0.0 flushes | 1.0 writes |
| `wc` | L0 | 6.1 µs | 18.0 µs | 77.0 µs | 164.8 µs | 216.0 µs | 247.3 µs | 1.0 flushes | 2.0 writes |
| `wc` | L100 | 206.8 µs | 207.3 µs | 207.5 µs | 211.1 µs | 222.1 µs | 256.8 µs | 1.0 flushes | 2.0 writes |
| `wc` | L1000 | 2,013.7 µs | 2,035.0 µs | 2,048.7 µs | 2,193.0 µs | 2,285.8 µs | 2,387.5 µs | 1.0 flushes | 2.0 writes |

- **The delay applies to a write and to a flush.** `wt` sends no flush and
  a sync is one level; `wc` sends one flush a sync and a sync is two
  levels (a write and a flush). The `dm-delay` fallback is not needed and
  the order's §2 stands. `wc`'s 2.0 writes a sync against one `pwrite` is
  not explained here: `/proc/diskstats` accounts three levels of device time
  a sync (`dev_write_ms` 408 over 4,000 writes and `dev_flush_ms` 203 over
  2,000 flushes at `L100`; 4,096 and 2,040 at `L1000`) where the sync waits
  two, so one counted write overlaps the flush.
- **The level is held**: at `L100` and `L1000` in `wt`, p0 to p99 span
  5.9 µs and 18.7 µs, 6 % and 2 % of the level.
- `wc` at `L0` is wider (6.1 to 216.0 µs) than any `wt` row. Not explained
  here, and not the device's request time: `/proc/diskstats` accounts 4 µs
  a flush and 4 µs a write on average (`dev_flush_ms` 8 over 2,000,
  `dev_write_ms` 15 over 4,000) against a p50 of 77.0 µs. `wc` at `L1000`
  spans 272.1 µs from p0 to p99, 14 % of its two levels.

## 2. A 64 MiB body `[measured]`

One 64 MiB file written and `fsync`ed, the size of a built body:

| mode | L0 | L100 | L1000 |
|---|---|---|---|
| `wt` | 15.4 ms | 16.1 ms | 31.5 ms |
| `wc` | 23.8 ms | 24.9 ms | 38.1 ms |

`completion_nsec` is a latency, not a rate: up to the queue depth of
requests are in flight at once (64 is `null_blk`'s default `hw_queue_depth`;
the rig neither sets nor reads it back, so it is `[assumed]`), so a 64 MiB
body at `L1000` costs 16.1 ms more than at `L0` in `wt` (14.3 ms in `wc`),
not 1 ms a request (carried from the review of `016be785b`).

## 3. Data read back after a remount `[measured]`

Every row (six) wrote a file, unmounted, remounted and compared it: `same`
in all six (`verify.jsonl`, `"read": "remount"`).

## 4. The device's memory and the host's reclaim `[measured]`

4 GiB written to the device; `MemFree` and `/proc/vmstat` read before `up`, before the fill
(the read tagged `up`, taken after the probe and the remount), after the fill, and after `down` (the device removed):

| mode | level | `MemFree` taken by the fill | `MemFree` after `down` against before `up` | `pgscan_kswapd` during the fill | `pgscan_direct` during the fill |
|---|---|---|---|---|---|
| `wt` | L0 | 4,749 MiB | +1,770 MiB | 922 k pages | 41 pages |
| `wt` | L100 | 5,033 MiB | +1,436 MiB | 702 k pages | 0 pages |
| `wt` | L1000 | 5,990 MiB | +765 MiB | 444 k pages | 0 pages |
| `wc` | L0 | 7,356 MiB | +71 MiB | 105 k pages | 0 pages |
| `wc` | L100 | 7,833 MiB | -212 MiB | 0 pages | 0 pages |
| `wc` | L1000 | 7,770 MiB | -25 MiB | 0 pages | 0 pages |

- The fill takes the device's pages and the file's page cache together
  (4.6 to 7.6 GiB of `MemFree` for 4 GiB written). Where kswapd ran, the
  figure is net of what it freed during the fill (`pgsteal_kswapd`: 3,493
  MiB at `wt` `L0`, 2,521 at `L100`, 1,579 at `L1000`, 410 at `wc` `L0`).
  `down` gives it back: the after-`down` reading is within 212 MiB of the
  before-`up` reading or above it. A gain tracks the host's page cache
  that reclaim evicted (`Cached` after `down` against before `up`: -2,270,
  -1,310, -585 and -74 MiB in the four rows that gained); a shortfall of
  this size is not attributed to the device on a shared host.
- Correction: the handoff entry of `4dae55e9e` (the order's §9) reads "25
  MiB short of it once"; the raw reads are short twice, by 212 MiB (`wc`
  `L100`) and 25 MiB (`wc` `L1000`). Evidence: `verify.jsonl`, the
  `before-up` and `after-down` lines of those rows.
- The `after-remove` reading (the file deleted, the device still up)
  follows XFS's asynchronous discard by 2 s and is not the device's memory
  given back; `after-down` is (carried from the review).
- kswapd scanned 0.4 to 0.9 M pages during a `wt` fill and 0 to 0.1 M
  during a `wc` one; direct reclaim moved once, by 41 pages. The split is
  not a mode's: the rows ran `wt` first, and the scan falls in run order as
  `MemFree` before `up` rises (11,200 MiB at the first row, 15,029 to
  15,240 MiB at the `wc` rows). What this does to KG-514's reclaim is
  recorded, not explained (the order's §7).

## 5. H1 - not executed

[paused] H1 (12 A cells back to back at 4 cores, 4 a level, each on a device
made new with a probe before it; `rig/s0_h1.sh`) **was not run**. Every
cell makes and removes the device through `/usr/local/sbin/kds-devfixed`
by `sudo -n`; in the runner's session of 2026-12-03 (run 1796309004180,
auto gate on) that privileged command is refused by the session's gate
("held under auto gate, so it is refused instead of waiting for the
operator"). The cells were not run another way: a cell on a device not made
new, or on another device, is not a `DEV-FIXED` cell (R2).

S0 lands without H1 by the order's Q12. What H1 needs is the order's §9
("What the next session does first", steps 1 to 3), in a session that may
run the rig's root command; `s0_h1.sh` cannot see that arm A was built with
`KDS_WAL_SEGMENT_POOL` off (`CMakeLists.txt:318`), so the build step states
it.

**Effect**: `DEV-FIXED` is verified as a device and **not proved as a
method**. No figure under it is a measurement of the engine until H1 holds;
S3 does not open under `DEV-FIXED` before it.

## 6. What this file does not claim

- Anything about the engine: no `kds_server` ran.
- Durability across a power cut (the order's R5, §7).
- A real drive's behaviour: `DEV-FIXED` is a memory device.
