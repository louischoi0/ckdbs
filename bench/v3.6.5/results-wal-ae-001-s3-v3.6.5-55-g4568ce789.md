# WAL-AE-001-S3 - an update logged as one record: the interleaved A/B of E1 against the opening commit

[measured] Arm `A` is the opening commit `200d6a654` (`v3.6.5-51-g200d6a654`).
Arm `B` is S2's landing commit `4568ce789` (`v3.6.5-55-g4568ce789`), which is
E1 built: one `UPDATE_ROW` record (42, packed 43) for an update's undo
append and row record. The work order is
`instructions/v3.6.0/workorder-wal-ae-001-update-as-one-record.md` §6 S3,
H5, H6 and R7. Measured 2026-12-04 between 04:59 and 05:41 UTC on
`wf-wal-ae-001`, in runner run 1796359466576 (auto gate). The driver is
`tools/ga_s3.py` and the tables come from `tools/ga_s3_report.py`, both
unchanged. The runs and the full reports are in
`archive/wal-ae-001-s3/`: `runs-s5.jsonl.gz` and `report-s5.md`, then
`runs-w64.jsonl.gz` and `report-w64.md`.

## Stamp

| | |
|---|---|
| Commits | A `200d6a654`, B `4568ce789`. No spike and no environment switch on either arm |
| Binaries | Both come from the worktree's `build-release` (`CMAKE_BUILD_TYPE=Release`, clang 21.1.8), `kds_server` target only. **A** was built with the 16 engine files S2 changed checked out at `200d6a654`; **B** after restoring them to `4568ce789`. Each binary was copied to `~/bench-runs/wal-ae-001/s3/kds_server-{A,B}`, sha256 `64254d27b4f0490f...` and `2ca16df87dd8b3a7...`. The host's uncommitted build patch (S0's `archive/wal-ae-001-s0/host-build.patch`) is in both builds |
| Client | `eqbench` is the copy S0 ran (sha256 `51827e5c44b2f0c6...`). The driver's own four threads run the `W64` cell |
| Host | 4 CPUs, PRoot on Android (Linux 6.17.0). Data and WAL are under `~/bench-runs/wal-ae-001/s3/` on f2fs. This is S0's host, not the ukjin NVMe. Port 27460, no CPU pinning |
| **Method** | **`DEV-ASIS`**: CLA's proposal, adopted under auto gate (runner run 1796359466576). It matches S0's method so the bytes compare. Nothing here is compared with a `DEV-FIXED` or `DEV-GATED` figure |
| Lock | Three `mlock measure` holds. Each was taken in the second it was requested, so **no time was spent waiting** for the lock. The two builds ran under `mlock build` and did not wait either. The 1-min load read 0.12 at every run's start; PRoot's `/proc/loadavg` is static, so the lock is the quiet-host guarantee |
| Durability | `group` only (see §1) |
| ASH | Every run collects samples at `ash_interval_ms = 100`; each unit's last pass is reported (§4) |

## 1. The cells, and what was cut

| cell | what | passes |
|---|---|---|
| `S5_4` | eqbench scenario 5: 8 terminals, a 20 s mix after a 5 s warmup, four cores, 65,536 frames (GA-S0's settings) | 4. Two runs of two passes each; their pass numbers are pooled as 0 to 3 |
| `W64` | One table `(id, k, n, s varchar(64))`, 20,000 inserts and then 20,000 single-counter updates by 4 clients, one core (GA-S0's cell) | 4 |

Each pass runs both arms back to back. The order alternates by pass:
`A B`, then `B A`. The A/A spread is arm A's range over its own passes;
no A/A pair (arm A against itself, back to back) was run, so it stands in
for the order's "interleaved with A/A".

**Cut to fit the stage's 25 minutes:** `S5_1`, `strict` in every cell, and
`W16`, `W256`, `SP`. **The stage still overran.** From 04:45 to 05:41 UTC
the builds took about 13 minutes and the runs took 18, 18 and 4 minutes.
That is about 53 minutes against 25. `S5_4` was cut to two passes first.
Its paired throughput ratio was below 1 in both, so it was re-run for two
more passes to see whether that was a regression. `W64` was then added
because it isolates an update's own cost from scenario 5's lock
contention.

## 2. H6 - the log, then the commit wait, the CPU and the throughput

Median over the passes, with the range in brackets. In `S5_4` a row is a
commit.

| unit | arm | throughput | client p50 | client p99 | server CPU a row | **log a row** | commit.wal_flush mean |
|---|---|---|---|---|---|---|---|
| S5_4 | A | 188 [187, 191] rows/s | 34,600 [33,418, 35,165] µs | 146,723 [137,350, 150,539] µs | 7,589.9 [7,326.1, 7,711.4] µs | 8,249 [8,152, 8,416] B | 1,440 [1,367, 1,525] µs |
| S5_4 | B | 183 [180, 184] rows/s | 35,743 [34,508, 36,678] µs | 145,915 [137,283, 152,053] µs | 7,799.9 [7,727.6, 7,826.9] µs | **7,893 [7,878, 7,913] B** | 1,504 [1,494, 1,508] µs |
| W64 update | A | 1,642 [1,545, 1,679] rows/s | 2,184 [2,148, 2,227] µs | 7,312 [6,801, 8,178] µs | 342.2 [339.5, 344.5] µs | 263 [263, 263] B | 567 [558, 620] µs |
| W64 update | B | 1,727 [1,688, 1,731] rows/s | 2,100 [2,092, 2,154] µs | 6,861 [6,327, 6,929] µs | 334.2 [331.5, 339.0] µs | **209 [208, 209] B** | 545 [542, 556] µs |
| W64 insert | A | 1,489 [1,429, 1,561] rows/s | 2,476 µs | 6,924 µs | 330.8 [321.0, 335.5] µs | 305 B | 494 µs |
| W64 insert | B | 1,473 [1,462, 1,506] rows/s | 2,504 µs | 6,999 µs | 332.5 [330.0, 337.5] µs | 305 B | 500 µs |

`B` / `A` for each pass, paired:

| unit | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |
|---|---|---|---|---|---|
| S5_4 | 0.986, 0.956, 0.985, 0.957 (median 0.971) | 0.950, 1.000, 1.013, 1.038 (1.006) | 1.009, 1.067, 1.009, 1.041 (1.025) | 0.951, 0.963, 0.940, 0.966 (**0.957**) | 0.988, 1.099, 1.033, 1.052 (1.042) |
| W64 update | 1.118, 1.038, 1.028, 1.045 (**1.041**) | 0.774, 0.954, 1.010, 0.931 (0.942) | 0.988, 0.962, 0.978, 0.985 (**0.982**) | 0.793, 0.791, 0.792, 0.792 (**0.792**) | 0.883, 0.969, 0.971, 0.969 (0.969) |
| W64 insert | 0.950, 0.969, 0.995, 1.054 (0.982) | (1.026) | (1.014) | (1.001) | (1.022) |

The client latency quantiles per transaction (p0, p25, p50, p95, p99, max)
are medians over the passes:

| unit | arm | p0 | p25 | p50 | p95 | p99 | max |
|---|---|---|---|---|---|---|---|
| S5_4 | A | 2,331 µs | 13,514 µs | 34,600 µs | 101,371 µs | 146,723 µs | 240,313 µs |
| S5_4 | B | 2,328 µs | 13,900 µs | 35,743 µs | 103,686 µs | 145,915 µs | 272,977 µs |
| W64 update | A | 852 µs | 1,857 µs | 2,184 µs | 3,909 µs | 7,312 µs | 15,556 µs |
| W64 update | B | 834 µs | 1,793 µs | 2,100 µs | 3,638 µs | 6,861 µs | 17,414 µs |

The whole log per row, split by class, with the passes pooled:

| unit | arm | the whole log | row records and undo appends | splits | page images | everything else |
|---|---|---|---|---|---|---|
| S5_4 | A | 8,265 B | 3,165 B | 1,073 B | 3,626 B | 402 B |
| S5_4 | B | 7,894 B | 2,605 B | 1,072 B | 3,815 B | 402 B |
| W64 update | A | 263 B | 159 B | 0 B | 39 B | 65 B |
| W64 update | B | 209 B | 104 B | 0 B | 39 B | 65 B |

**What it says:**

- **The log shrinks, outside the A/A spread.** In scenario 5 at four cores
  the whole log per commit falls **4.3 %** (paired 0.940 to 0.966). Arm A's
  own spread across its passes is 3.2 % (8,152 to 8,416 B), and B's whole
  range lies below A's minimum. The update pair's records fall 560 B per
  commit, which is about 51 B for each of the roughly 11 updates in a
  commit. That matches S0's spike reading of 50.7 to 50.8 B per update.
  Page images rise 189 B per commit (5.2 %). **Saving 4.3 % of the whole
  log in this run against S0's predicted 6.8 %**: the row records' 560 B
  is S0's prediction met; the gap is the page images. Arm B logs fewer
  commits in the same window, so each checkpoint period's images are
  spread over fewer commits, but that accounts for only part of the rise:
  the images run 1.03 a commit in A and 1.08 in B, and 193 and 198 a
  second over the server's window, so B logs 2.5 % more images a second
  as well. Equal rates would have raised the image bytes about 108 B a
  commit, not 189 B. In `W64`, the
  update-only cell, the whole log per update falls **20.8 %** (263 to
  209 B, paired 0.791 to 0.793), exactly S0's 20.8 %. Inserts are
  unchanged (1.001).
- **In the `W64` update phase, where an update's own cost is isolated, every
  other figure improves:** throughput +4.1 % (paired, all four passes above
  1), server CPU per update -1.8 % (all four below 1; B's highest reading
  of 339.0 µs is below A's lowest of 339.5 µs), commit wait -3.1 %, and
  client p99 -5.8 %. One record per update costs less than two.
- **In scenario 5 at four cores, throughput is 2.9 % lower in B** (paired
  0.956 to 0.986, below 1 in all four passes), and server CPU per commit
  is 2.5 % higher (1.009 to 1.067). Each shift is smaller than the width
  of arm A's own pass range (throughput 186.6 to 191.2, 2.5 %; eqbench's
  own figure 192.5 to 199.1, 3.4 %; CPU per commit 7,326 to 7,711 µs,
  5.3 %), but **every B pass lies outside that range**, by the same test
  §2 applies to the log: B's throughput, 180.4 to 184.0 (eqbench 189.2 to
  190.7), is below A's lowest, and B's CPU per commit, 7,728 to 7,827 µs,
  is above A's highest. The commit wait, +4.2 %, lies inside A's range
  (1,367 to 1,525 µs; B 1,494 to 1,508 µs). The server's CPU time per
  window is the same in both arms (29.1 to 29.6 s, about 1.4 of the 4
  cores by `/proc`'s utime and stime), so CPU per commit moves with
  throughput. The pairs show an order effect: a pass where A runs first
  reads 0.985 to 0.986, and a pass where B runs first reads 0.956 to
  0.957. H6's rule names the commit wait, the server's CPU a commit and
  the writeback stalls, not throughput; R7 judges throughput but sets no
  bar. **The CPU a commit is one of H6's others, and it reads above arm
  A's range in all four passes.** B's row-lock wait share in ASH is higher
  in three of the four passes (median 21.8 % against 20.5 %; §4), and
  `W64` shows that an update's own cost fell, which points at contention
  between transactions rather than the record; no cell here separates the
  two. §5 reads it as a measured regression.
- **The pool's writeback stalls:** E1 adds no writeback rule (E2a stays on
  paper, Q4 (b)). ASH shows no `pool`-class wait in either arm, and
  `sysio.checkpoint` takes 2 to 5 samples out of about 1,420 in each.

## 3. H5 - the before-image readers

H5 asks whether recovery's undo phase, a version walk and a backup's
restore read the same before-image under E1 as they do today. **It
stands for what S2's suite covers.** That suite ran 5933/5933 at
`4568ce789` (`ctest -LE bs-nightly`, Debug). It includes these cells:

- the `PackedRowCrash` crash rig, which cuts at every record of an update
  and of a rollback and replays redo and the undo phase over `UPDATE_ROW`;
- the `SimLoop` crash and backup seeds, which run updates through a
  restore;
- `wal_packed_row_test`'s `UPDATE_ROW` arm, which checks the decoder
  rebuilds today's `UNDO_WRITE` and `HEAP_OVERWRITE` payloads byte for
  byte;
- the version-walk suites over updated rows.

**Not run here:** cells specific to E1 for a torn undo page or torn data page
healed and then applied, a version walk, and a backup. S2 names them as
not built, and they are handed on in `known-gaps.md`.

## 4. Waits (ASH, 10 Hz, each unit's last pass)

- S5_4 A, pass 4 of 4: 1,423 samples. CPU 75 %, Application 20 %, Commit
  4 %. The events are `cpu.on_cpu` 1,073, `app.lock_wait` 288,
  `commit.wal_flush` 60, and `sysio.checkpoint` 2.
- S5_4 B, pass 4 of 4: 1,410 samples. CPU 73 %, Application 24 %, Commit
  3 %. The events are `cpu.on_cpu` 1,024, `app.lock_wait` 333,
  `commit.wal_flush` 48, `sysio.checkpoint` 4, and `sysio.wal_write` 1.
  In the first run's last pass (pass 2) the shares were 20 % for A and
  22 % for B.
- W64 update A: 380 samples, CPU 51 % and Commit 49 %.
- W64 update B: 383 samples, Commit 51 % and CPU 49 %.
- Rolls and roll-blocked waits in S5_4, per pass: A had rolls 1, 0, 1, 1
  and blocked waits 2, 0, 3, 2. B had rolls 1, 1, 1, 1 and blocked waits
  3, 3, 2, 2. Neither cell rolled the log in `W64`.

## 5. Verdict

- **H6 stands in `W64` and is not shown to stand in `S5_4`.** The whole
  log per commit shrinks 4.3 % in scenario 5 and 20.8 % per update in
  `W64`, both outside the A/A spread. Neither cell reads the commit wait
  above the A/A spread, `W64` reads the CPU per update below it, and no
  writeback rule was added. In `S5_4` the CPU per commit, +2.5 %, reads
  above arm A's range in all four passes, and throughput, 2.9 % lower,
  below it; the shift is smaller than A's range is wide, and no A/A pair
  was run. **This is read as a measured regression, and it stops the
  stage** (WAL-AE-001-S3 stopped): the cause is not found. No profiler is
  on the host (`perf`, `valgrind` and `gdb` are absent), and the engine
  counts no lock or latch contention per commit beyond the log roll's
  (equal in both arms). The one candidate in E1's writer that touches
  contention between transactions is S1's reorder - index maintenance
  ahead of the undo reservation and the overwrite (proof §1 (iii)). Undoing
  it would undo a proven step, so it is not changed without a new proof.
  What would separate a real cost from noise: an A/A pair of two separate
  builds of `200d6a654`, `S5_1`, and a profile of scenario 5's update
  path on a host that has a profiler.
- **Two `S5_4` runs took about 10 minutes instead of about 2.7**: arm A in
  the first run's second pass (pooled pass 1) and arm B in the second
  run's first pass (pooled pass 2). Their mix windows are 20 s like the
  others, so the extra time fell outside the measured window (the server's
  start, eqbench's load or its warmup), and its cause is not known.
- **H5 stands** for the suite's crash, rollback and backup cells. The cells
  specific to E1 are named as not built.
- **Not executed:** `S5_1`, `strict`, `W16`, `W256` and `SP` were cut, as
  §1 states, and no A/A pair was run.
