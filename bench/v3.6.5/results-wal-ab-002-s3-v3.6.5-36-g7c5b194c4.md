# WAL-AB-002-S3: the body pool with the preparer's read, on the host's NVMe under `DEV-GATED`, on a grid cut to the stage budget

[measured] With the device gated, at four cores B' writes **16.5 KiB a
transaction to the device (an estimate), against A's 18.7 and 19.4**. Its server CPU an
operation is **346 µs, inside A's 345 to 350**. Its rate is **6,088 tps,
3.3 % under A's 6,295 to 6,319**. **H7 is not decided at this cell
length**. Inside the 28 s window the pool built 8 bodies and took 8 at
four cores, and built 2 and took 13 at two. But the four-core pool first
counted a body pooled 7 s into the window, so the window mixes in the
pool's fill phase, which H7's "after the first checkpoints" sets aside. Log syncs of 262 ms and over number 1 in B' against 5
in each A cell at four cores, and 0 against 5 at two cores. That is a
reading of one cell each, and it is not a claim (R6). **H3, H6 and H8 were
not executed**: their analysis and their cells were cut for the budget.

## Stamp

| row | value |
|---|---|
| **Method** | **`DEV-GATED`**: the host's NVMe (`nvme0n1`). Before every cell: 90 s idle, then the lone-syncer probe (`s1_probe.sh`, 6 s). A cell starts at ≥ 73,332 syncs, which is 90 % of the rested 81,480 (`CLAUDE.md`, 2026-12-03); below that it waits 60 s and probes once more. **No figure here may be set beside a `DEV-ASIS` figure (WAL-AB-001's S4 and S5) or any `DEV-FIXED` one** (R6) |
| Q2 | (b) `DEV-GATED` alone. This is CLA's proposal, adopted under auto gate (runner run 1796339225596). `DEV-FIXED` (a) cannot run: `sudo -n /usr/local/sbin/kds-devfixed status` is refused in this session ("privileged command: held under auto gate", 23:07 UTC), and H1 is unrun |
| Commit | `7c5b194c4` on `wf-wal-ab-002`, `git describe --tags`: `v3.6.5-36-g7c5b194c4` |
| Arms | **A**: `KDS_WAL_SEGMENT_POOL=OFF`. **B'**: `=ON`. Both are built from this commit (Release, frame pointers, no tests or sim) in two trees on disk, in 45 s. sha256 is in `binaries-sha256.txt`. **B** (`c93ee5bab`'s pool, oldest-first, unread) was **not run** (cut) |
| eqbench | WAL-AB-001-S4's copy (sha256 `cda601dd...`). GE's `bin-s6` is gone from disk. `tools/eqbench/src` differs from its source commit `a20f3c1cc` by one doc-comment line and no code |
| Cell | GE's `cell.sh`, unmodified: scenario 5, `group`, 32 terminals, 8 warehouses, a 30 s window, the server on CPUs `0..cores-1`, the harness on 16-23, `ash_interval_ms = 100`. Beside every cell: `devsample.py` and `s5side.py` (warm = 0) |
| Host | 24 CPUs; the measurement lock was taken at once (asked and held at 23:09:36 UTC, no wait). The pass ran 23:09:36 to 23:23:18 UTC (822 s) |
| Archive | `bench/v3.6.5/archive/wal-ab-002-s3-v3.6.5-36-g7c5b194c4/` (cells, `progress`, `probe.txt`, `watchdog`, `gesumm.md`, `s3summ.md`, launchers) |

## 1. S2's owed smoke: the option on, in a Release server

`smoke.py` (S2's, unchanged) runs B' at 2 cores and at 4. Both results are
`ok: true` (`smoke-c2.json`, `smoke-c4.json`):

- `wal_pool_taken` 3 and `wal_pool_read` 3 at each core count, so
  0 < read ≤ taken;
- 32 of 32 sessions printed the pool block (R7);
- every acknowledged row was present after a `SIGKILL` and restart;
- no pool file remained after the open (P1).

This is the first run of the `#ifdef` and of the read against a real
server. It is correctness, not a measurement.

## 2. The cells

| cell | probe before (syncs / 6 s) | gated |
|---|---|---|
| c4-a1 A | 79,778 | yes |
| c4-bp B' | 78,552 | yes |
| c4-a2 A | 78,529 | yes |
| c2-bp B' | 54,230, then 77,494 after 60 s more | yes (second probe) |
| c2-a A | 79,985 | yes |

**Cut for the budget**: 1 and 8 cores; arm B; rounds 2 and 3; every
`DEV-FIXED` level. Two cores has one A cell, so it has **no A/A interval**,
and nothing at two cores is a claim.

### Latency and rate (eqbench, the mix)

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an op | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|
| c4-a1 | 6,295 tps | 0.09 ms | 1.53 ms | 3.24 ms | 13.84 ms | 21.13 ms | 698.24 ms | 345 µs | 0 | 5 of 5 |
| c4-bp | 6,088 tps | 0.09 ms | 1.54 ms | 3.34 ms | 14.74 ms | 22.45 ms | 411.49 ms | 346 µs | 0 | 5 of 5 |
| c4-a2 | 6,319 tps | 0.10 ms | 1.54 ms | 3.28 ms | 12.86 ms | 22.11 ms | 433.93 ms | 350 µs | 0 | 5 of 5 |
| c2-bp | 5,730 tps | 0.11 ms | 2.59 ms | 4.43 ms | 12.94 ms | 21.81 ms | 125.17 ms | 263 µs | 0 | 5 of 5 |
| c2-a | 4,977 tps | 0.09 ms | 2.38 ms | 4.11 ms | 14.97 ms | 27.17 ms | 449.16 ms | 266 µs | 0 | 5 of 5 |

### Waits (the cell's sampled spans and wait events, `gesumm.md`)

| cell | `w3_sync_wait` a commit | `w4_sync` a commit | `commit.wal_flush` an op | `sched.run_queue` an op | `app.lock_wait` an op | log syncs ≥ 262 ms | rolls in the window |
|---|---|---|---|---|---|---|---|
| c4-a1 | 1,303 µs | 836 µs | 2,037 µs | 812 µs | 565 µs | 5 | 16 |
| c4-bp | 1,421 µs | 695 µs | 2,216 µs | 802 µs | 576 µs | 1 | 16 |
| c4-a2 | 1,584 µs | 651 µs | 1,929 µs | 840 µs | 586 µs | 5 | 16 |
| c2-bp | 873 µs | 852 µs | 1,892 µs | 1,253 µs | 581 µs | 0 | 15 |
| c2-a | 1,441 µs | 1,132 µs | 2,608 µs | 1,296 µs | 665 µs | 5 | 12 |

### Bytes and the pool (`s3summ.md`, regenerated from the archive by `launchers/s3_summ.py`)

The device's bytes are all of `nvme0n1`'s writes, the data file's
included. A transaction count is estimated as eqbench's mix rate times
the 27.0 sampled seconds. The rate is eqbench's mean over its 30 s mix,
not a count over those seconds, so the absolute KiB moves by up to 3.7 %
with the span chosen (18.66 reads 17.99 over the 28 s window). The
estimate's bias is the same in every arm.

| cell | device MiB written in the window | device KiB a transaction (estimate) | pool in the window: taken / read / built |
|---|---|---|---|
| c4-a1 | 3,097 | 18.66 | 0 / 0 / 16 |
| c4-bp | 2,647 | **16.49** | 8 / 8 / 8 |
| c4-a2 | 3,239 | 19.44 | 0 / 0 / 16 |
| c2-bp | 1,941 | 12.85 | 13 / 13 / 2 |
| c2-a | 2,450 | 18.67 | 0 / 0 / 13 |

At c4-bp the pool held nothing when the window opened (taken 0, pooled
0), and its first body was pooled 7.0 s into the window. At c2-bp the
pool held one 3.3 s before the window. c4-a2's 16 builds read 17 when
counted from the sample 0.95 s before the window opens.

## 3. The hypotheses, at `DEV-GATED`

| id | reading | verdict |
|---|---|---|
| H3 | not read: the per-second `flush_write` against the roll's body was not analysed | **not executed** (cut) |
| H4 | 4 cores: B' 16.49 KiB a transaction against A's [18.66, 19.44], 11.6 % under the interval's low end. The device's bytes include the data file's, and c4-bp ran 431 data-file syncs against A's 639 and 651, a confound not separated. "By the built bodies' share": B' built 8 fewer bodies in the window than A, which is 512 MiB, against 450 MiB and 592 MiB fewer bytes measured. With one B' cell, the B' arm's own spread is unknown. 2 cores: 12.85 against one A cell's 18.67, which is no interval | **holds at 4 cores, one B' cell, outside A's interval** |
| H5 | 4 cores: 346 µs inside [345, 350]. 2 cores: 263 against one cell's 266 | **holds at 4 cores** |
| H6 | the roll seconds' `w3`+`w4` were not split out | **not executed** (cut) |
| H7 | in the window, built against taken: 8 against 8 at 4 cores, and 2 against 13 (13 %) at 2 cores. But the window does not lie after the fill. At 4 cores the first body was pooled at +7.0 s. At 2 cores, counted from when the pool held bodies, 1 was built against 13 taken, about 7 %, which would hold. One cell each | **not decided at this cell length**: it needs a window that opens after the pool has filled |
| H8 | no one-core cell ran | **not executed** (cut) |

**The rate.** B' at 4 cores reads 6,088 tps, 3.3 % under A's interval of
6,295 to 6,319. The interval comes from two A cells, and its width is
0.4 %. Q6 (a) has no rate bar, so the rate is reported and decides
nothing. **It is a reading of the option arm, not of the default build**:
A, the default, is unchanged by this stage. **The 262 ms class** reads 1 and 0 in B'
against 5 in each of three A cells. With one B' cell a core count, the
order reports it with no bar (§3).

## 4. What this file cannot say

- Anything from a 30 s cell after the pool has filled (H7).
- Nothing about a device whose delay is set. `DEV-FIXED` waits for a
  session that may run the rig, and for H1.
- Nothing across methods. S5's 2,181 to 4,129 tps at 4 cores were
  `DEV-ASIS`. The near-doubling to 6,300 is a change of method, not of
  engine.
- Whether a gated drive fills its write cache inside a cell. That is
  unverified (`CLAUDE.md`). c2-bp's first probe, 54,230, came after the two
  smoke runs and three cells, and 90 s of rest, and its second, 60 s later, read 77,494.
