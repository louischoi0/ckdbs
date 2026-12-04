# IO-AA-001's close: the overhead A/B, the opening commit against the closing build inputs, and B-thread at rest re-priced

[measured] **The default build costs what it cost at the opening.**
Server CPU an operation reads **345 to 352 µs at the close and 345 to
350 µs at the opening** (GE's cell, 4 cores, five cells an arm). The rate
reads **8,863 to 9,122 tps against 8,911 to 9,110**. The ranges overlap
on both measures, so no move is read. **The B-thread rest reading S4
carried here is excluded at S4's size**: cell i at `cores = 1`, 20 paired
rounds (six of three arms, then fourteen of O and T after the review), puts
the paired T - O difference in core 0's CPU at a mean of -14.0 ms over 10 s,
95 % interval -46.7 to +18.7 ms: -10.7 % to +4.3 % of O's median (435.3
ms). S4's +15 to +27 % is outside it. The first six rounds alone read a
mean of +34.8 ms (interval -8 % to +25 %), which is why the fourteen were
run. Every arm reads at two levels. **R at rest stays open**: its six
rounds read R - O at +43.6 ms on the mean, interval -33.1 to +120.3 ms
(-8 % to +28 %); R is not the default.

## Stamp

| row | value |
|---|---|
| **Method** | Part A (the overhead A/B): **`DEV-TMPFS`**, as at WAL-AB-002's close. The log is on `/dev/shm`, made new for each cell and removed after it. The data file is on disk under the run's directory (`~/bench-runs/io-aa-001/s5/close*`, XFS on `nvme0n1`). It reads server CPU an operation with no device in the log's path. Part B (the rest cell): **no device in the path**. Cell i is resident (`reads_in_window` 0, `read_bytes` 0), so the method does not matter for its figures. These figures are not compared with S4's `DEV-GATED` park times. Both choices are CLA's proposal, adopted under auto gate (runner run 1796349889751) |
| Opening | `4377c407e` (`wf-io-aa-001`'s cut). S4's Release `kds_server_O`, sha256 `3d9df297f081a527...` |
| Closing | the build inputs of `765451c59` (S3). S4 and S5 change no build input except one comment in `include/kds/sched/disk_queue.hpp` (S5, the `done` wording), which changes no generated code. The binary is S4's Release `kds_server_S`, sha256 `af175325a38d33a8...`. Default boot keys: `disk_queue = thread` (B-thread) |
| Described as | `v3.6.5-48-g8b97db594`, the work branch's head when the cells ran |
| eqbench | WAL-AB-001-S4's copy (sha256 `cda601dd...`), the same in both arms |
| Part A cell | GE's `cell.sh`, unmodified: scenario 5, `group`, 32 terminals, 8 warehouses, a 30 s window, 4 cores (server on CPUs 0-3, harness on 16-23), `ash_interval_ms = 100`. Order O C O C C O (`close/`), then C O O C (`close2/`) |
| Part B cell | DE's rig (`tools/de_premise.py`, S4's version), cell i: `cores = 1`, server on CPU 1, clients on 4-7, 4 hot sessions at 1,000 reads/s in all, 10 s windows. Arms O, T (closing binary, `thread`) and R (closing binary, `ring`), six rounds with the arm order turned each round (`O T R`, `R T O`, `T O R`, `R O T`, `O R T`, `T R O`), round 5 under ASH (`rest/`). Then, after the review, O and T alone, rounds 10 to 23 in `O T` / `T O` alternation, round 23 under ASH (`rest2/`) |
| Lock | `mlock measure`, four times: taken at once three times, and once after 58 s behind another session (`rest2/`; 6 s counted against the budget) (`lock-and-times.txt`). Part B ran 02:05:28 to 02:10:47 and 02:31:12 to 02:40:47 UTC, Part A 02:11:38 to 02:16:32 and 02:18:07 to 02:21:25 UTC |
| Cut | 1, 2 and 8 cores in Part A; `strict` and `relaxed`; B-ring in Part A (it is not the default, and S4 priced it); DX's pool-pressure cell (S4's cut stands) |
| Archive | `bench/v3.6.5/archive/io-aa-001-close/` (`close/`, `close2/`, `rest/`, `rest2/` with `paired.txt`, `launchers/`, `binaries-sha256.txt`) |

## Part A - the overhead A/B (eqbench, the mix)

| cell | arm | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an op | failed | checks |
|---|---|---|---|---|---|---|---|---|---|---|---|
| o1 | opening | 9,031 tps | 0.08 ms | 1.33 ms | 2.75 ms | 9.28 ms | 12.89 ms | 36.47 ms | 347 µs | 0 | 5 of 5 |
| c1 | closing | 8,863 tps | 0.09 ms | 1.43 ms | 3.04 ms | 8.67 ms | 12.10 ms | 33.32 ms | 352 µs | 0 | 5 of 5 |
| o2 | opening | 8,911 tps | 0.07 ms | 1.36 ms | 2.79 ms | 9.10 ms | 12.66 ms | 38.81 ms | 350 µs | 0 | 5 of 5 |
| c2 | closing | 9,122 tps | 0.08 ms | 1.37 ms | 2.86 ms | 8.62 ms | 12.17 ms | 70.51 ms | 345 µs | 0 | 5 of 5 |
| c3 | closing | 9,085 tps | 0.08 ms | 1.26 ms | 2.63 ms | 9.82 ms | 13.84 ms | 39.41 ms | 348 µs | 0 | 5 of 5 |
| o3 | opening | 9,055 tps | 0.09 ms | 1.38 ms | 2.90 ms | 8.57 ms | 12.07 ms | 31.98 ms | 346 µs | 0 | 5 of 5 |
| c4 | closing | 8,964 tps | 0.08 ms | 1.41 ms | 2.94 ms | 8.59 ms | 11.88 ms | 67.93 ms | 350 µs | 0 | 5 of 5 |
| o4 | opening | 9,110 tps | 0.07 ms | 1.30 ms | 2.68 ms | 9.17 ms | 12.89 ms | 38.71 ms | 345 µs | 0 | 5 of 5 |
| o5 | opening | 8,998 tps | 0.09 ms | 1.42 ms | 3.07 ms | 8.18 ms | 11.65 ms | 34.07 ms | 350 µs | 0 | 5 of 5 |
| c5 | closing | 9,009 tps | 0.08 ms | 1.37 ms | 2.86 ms | 8.63 ms | 12.01 ms | 44.16 ms | 347 µs | 0 | 5 of 5 |

- **Server CPU an operation**: opening [345, 350], closing [345, 352].
  The ranges overlap; they span 1.4 % and 2.0 %.
- **Rate**: opening [8,911, 9,110], closing [8,863, 9,122]. The ranges
  overlap, and each spans 2.2 % to 2.9 %.
- **Against WAL-AB-002's close** (same method, cell and eqbench, at
  `4dae55e9e`/`7c5b194c4`): 346 to 353 µs and 8,726 to 9,117 tps. The
  opening here, `4377c407e`, is that milestone's merge.
- What the milestone changed on this path: the dispatcher holds the
  disk queue through the seam (`sched::DiskQueue`'s virtual calls), and
  each reactor iteration tests an unset submit hook at phase 5. This cell
  is resident, so no miss reaches the seam.

### The data file's syncs: a device reading, not an arm's

The first six cells read the data file's sync at 461 to 470 µs in every
opening cell and 1,198 to 1,407 µs in every closing cell. Nothing in the
milestone's diff (`git diff 4377c407e 765451c59 -- src include`) touches
the data file's writes or its sync thread (its one device change is
`FilePageDevice::WarmTarget`, a read-side accessor). The four cells in
turned order (`close2/`) read the opening at 1,238 and 1,259 µs and the
closing at 1,310 and 2,484 µs: the opening binary reads the slow syncs
too, so they are not the closing binary's alone. What `close2/` does not
explain is `close/`'s alignment - three fast opening cells and three slow
closing cells in the order O C O C C O, one arrangement in the 20 of
three-of-six, not a drift over time. It is read as the device's, on the
diff and `close2/`; unverified. These syncs run on the data file's own thread, off
the commit path, which is why the rate and server CPU did not move with
them.

| cell | data-file syncs | a data-file sync, mean | the data file in a sync |
|---|---|---|---|
| o1 | 1,566 | 469 µs | 2.7 % |
| c1 | 1,295 | 1,228 µs | 5.9 % |
| o2 | 1,526 | 461 µs | 2.6 % |
| c2 | 1,114 | 1,407 µs | 5.8 % |
| c3 | 1,319 | 1,198 µs | 5.9 % |
| o3 | 1,320 | 470 µs | 2.3 % |
| c4 | 1,231 | 1,310 µs | 6.0 % |
| o4 | 1,258 | 1,259 µs | 5.9 % |
| o5 | 1,310 | 1,238 µs | 6.0 % |
| c5 | 1,006 | 2,484 µs | 9.3 % |

The data file's device is the host's NVMe, run under no gate. Its
write-cache state after back-to-back writes is a known variable
(CLAUDE.md, "The ukjin host's NVMe slows ..."). This method reads nothing
across the data file's syncs.

### Waits (every cell under `ash_interval_ms = 100`; the last run of each arm is o3/c3 in `close/` and c5/o5 in `close2/`)

| cell | `commit.wal_flush` an op | `sched.run_queue` an op | `app.lock_wait` an op | `w3_sync_wait` a commit | log sync, mean |
|---|---|---|---|---|---|
| o1 | 82 µs | 937 µs | 728 µs | 23 µs | 1 µs |
| c1 | 85 µs | 957 µs | 730 µs | 22 µs | 1 µs |
| o2 | 82 µs | 954 µs | 735 µs | 23 µs | 1 µs |
| c2 | 82 µs | 930 µs | 705 µs | 22 µs | 1 µs |
| c3 | 80 µs | 914 µs | 765 µs | 21 µs | 1 µs |
| o3 | 84 µs | 929 µs | 729 µs | 22 µs | 1 µs |

The wait is on the run queue and on locks in both arms. `close2/gesumm.md`
carries the same table for c4 to c5. The cells' `window.json` files carry
ASH by core, state, event and class.

## Part B - B-thread at rest, re-priced (S4's carried reading)

Core 0's own CPU over the 10 s window (`schedstat`, `on_cpu_ns.core0`),
and the hot sessions' service p50:

| round | order | O core 0 | T core 0 | R core 0 | O svc p50 | T svc p50 | R svc p50 | T - O |
|---|---|---|---|---|---|---|---|---|
| 0 | O T R | 427.0 ms | 541.3 ms | 517.5 ms | 136.4 µs | 328.8 µs | 294.9 µs | +114.3 ms |
| 1 | R T O | 509.5 ms | 464.3 ms | 421.0 ms | 277.0 µs | 217.4 µs | 136.9 µs | -45.2 ms |
| 2 | T O R | 371.2 ms | 434.6 ms | 390.5 ms | 127.1 µs | 207.7 µs | 138.8 µs | +63.4 ms |
| 3 | R O T | 432.3 ms | 532.7 ms | 496.9 ms | 208.6 µs | 321.9 µs | 184.5 µs | +100.4 ms |
| 4 | O R T | 375.8 ms | 382.5 ms | 431.0 ms | 128.5 µs | 136.6 µs | 198.4 µs | +6.7 ms |
| 5 (ASH) | T R O | 435.7 ms | 405.1 ms | 556.2 ms | 207.7 µs | 134.2 µs | 338.6 µs | -30.6 ms |
| median | | 429.6 ms | 449.4 ms | 463.9 ms | | | | |

- **Every arm reads at two levels.** Service p50 is near 130 µs in one
  (O in rounds 0, 2 and 4; T in rounds 4 and 5; R in rounds 1 and 2) and
  185 to 340 µs in the other. The level is not the arm's: O's round 1
  (509.5 ms, 277 µs) is above T's rounds 4 and 5. The server is pinned to
  one P-core (CPU 1, no SMT sibling, governor `performance`). What picks
  the level is unverified. A candidate is the core's idle-state exit at a
  1,000 reads/s arrival.
- **T against O**: medians differ by +4.6 % (449.4 against 429.6 ms), and
  the per-round difference is negative in 2 of 6 rounds. The paired mean
  is +34.8 ms (+8.1 %), standard deviation 67.7 ms; a t interval at 95 %
  on six pairs is -36.2 to +105.8 ms (-8 % to +25 %). R's median (463.9
  ms) is above T's, and R reads above O in 5 of 6 rounds (+10.1 % on the
  mean), although R was the arm S4 read inside O's floor. **S4's +15 to
  +27 % at rounds 2, 4 and 5 is not confirmed and not excluded**: this
  cell's two-level spread at six rounds cannot tell an effect of zero
  from one of S4's size. Both of the closing binary's arms read above O
  on the mean, so what remains open is the closing binary at rest, not
  B-thread alone.
- `errors` 0 in all 18 windows; 10,003 or 10,004 hot requests a window.

### Part B, fourteen more rounds of O and T (after the review)

The review read the six rounds above as inconclusive and the close as
unable to read R8 at rest, so fourteen more O/T pairs were run (`rest2/`,
`paired.txt` holds every pair's figures, the first six included).

| rounds | pairs | T - O, mean | sd | 95 % interval (t) | T above O | O median | T median |
|---|---|---|---|---|---|---|---|
| 0-5 | 6 | +34.8 ms | 67.7 ms | -36.2 to +105.8 ms | 4 of 6 | 429.6 ms | 449.4 ms |
| 10-23 | 14 | -34.9 ms | 61.6 ms | | 3 of 14 | 442.5 ms | 398.2 ms |
| all | 20 | -14.0 ms | 69.9 ms | **-46.7 to +18.7 ms** | 7 of 20 | 435.3 ms | 416.6 ms |

- **B-thread at rest is excluded above +4.3 % of O's median** (+18.7 ms
  over 10 s, about +1.9 µs a statement at 10,000 statements). S4's +15
  to +27 % reading is not an effect of the arm. The same two levels appear
  in rounds 10 to 23 for both arms.
- R was not re-run: it is not the default, and the budget went to the
  default. Its six rounds leave -8 % to +28 % open (H4, narrow, as S4).
- `errors` 0 in all 28 windows of `rest2/`; 10,003 or 10,004 hot requests
  a window.

## What this does not read

- 1, 2 and 8 cores in Part A, and `strict` and `relaxed`.
- B-ring at Part A's shape. S4 priced it on DE's rig (H3 refuted, H4
  narrow).
- Any device cost in Part A, by the method's definition. In Part B the
  cell reads nothing from the device.
- R at rest past six rounds.
- The cause of Part B's two levels. A cell that holds the core out of its
  idle states (`cpu_dma_latency`, root) would separate them. Unverified.
