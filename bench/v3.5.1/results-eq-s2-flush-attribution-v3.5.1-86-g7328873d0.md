# EQ-S2: a writing commit's flush is breadth, not count and not a wait

**One line.** At `7328873d0` (`v3.5.1-86-g7328873d0`), scenario 5's strict
`payment` commit issues **one sync per commit** (0.99), on **one thread**,
with no other sync overlapping it, and that one sync is **`fdatasync` on
every live WAL segment: 5 files, of which 4 hold no unsynced byte**
(`src/wal/file_log_device.cpp`, `Sync`'s loop over `segments_`). The excess
of the engine's `commit.wal_flush` (EO: 363.6 us a payment) over a
single-file sync (about 120 us on this device, where PostgreSQL's sampled
`WalSync` was 108.2 us) is the four clean-file `fdatasync` calls, about
55 us each. **The cause is the engine's sync breadth, and it is not DY's
segment roll**: the payment window contains no roll at all. No code cut is
opened here (EQ-Q3 (a), "a cut only on its gate"); the gate is met and the
decision is the operator's.

Measured by `ck-tester` on `eq-commit-that-wrote-nothing`.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-28, 18:29 to 18:33 UTC (the `strace -T` run, then the `strace -c -w` run, then the device microbenchmark) |
| Branch, commit | `worktree-eq-commit-that-wrote-nothing`, `7328873d0` = `v3.5.1-86-g7328873d0`; tree clean at the start (`git status` empty) |
| Binary | `kds_new`, the Release `kds_server` built from this worktree at `7328873d0` (`cmake -DCMAKE_BUILD_TYPE=Release`, target `kds_server`), copied to `~/eq-close-run/bin/` before the run; `sha256` `1e9dc8d680620a7d1fbd434ea4f44f94b8fa0db415e2a91cb2ab9e68bd953205`; source binary mtime 2026-11-28 18:09:04 UTC, after the commit's 18:07:48 UTC, so the binary is at HEAD |
| Harness | `tools/eqbench` at `7328873d0` (`eqbench` sha256 `ef254aa0fc88aac8…`), scenario 5, `terminals=1`, `alone=2000`, `seconds=20`, seed 1 |
| KDS configuration | `cores = 1`, `durability = strict`, `buffer_pool_frames = 65536`, fresh server and data file; server on CPUs 0 to 7, harness on 8 to 23 |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`); data file and WAL under `$HOME`, never tmpfs. Host: Intel Core Ultra 7 270K Plus, 24 CPUs, other projects' containers present on it (`bench/README.md` rule 5) |
| Build type | Release |
| Instrument | `strace -f --seccomp-bpf -e trace=fdatasync,fsync,pwrite64`: `-T -ttt -y` for per-call durations and paths, `-c -w` for counts. `perf` and `bpftrace` are not installed. strace is intrusive: see "What the instrument adds" |
| Quiet | The matrix of the close had just ended (`pgrep cc1plus` empty, the close's gate recorded 0.5 to 1.3 % busy before each cell); no gate was re-run before S2, load average about 1.5 |
| Verification | Scenario 5's four TPC-C consistency conditions passed in both runs; the `-T` run's return code was 0 |
| Suite | Not executed by this stage; no code changed |
| Comparator | `bench/v3.5.1/results-eo-close-v3.5.1-63-g9543cf720.md` (`commit.wal_flush` 363.6 us a payment, PostgreSQL `WalSync` 108.2 us) |

## What was measured, and how to reproduce it

The server runs under strace with its own data file; scenario 5 runs one
terminal; a 10 ms poller of the harness's status file stamps each phase's
start, so every syscall is assigned to a phase by its `-ttt` time. A **sync**
is the run of consecutive `fdatasync` calls on one thread that ends when a
descriptor repeats or another syscall of that thread intervenes; it is the
unit the engine calls one `Sync`. `alone=2000` puts 2,000 transactions of
each kind in its own phase, so the payment window is 2,000 commits with
nothing else running. The drivers are archived in
`bench/v3.5.1/archive/eq-close-v3.5.1-86-g7328873d0/s2/` (`s2.py <t|c> <dir>`
starts the server under strace and runs the harness; `s2an.py` and
`s2an2.py` read the trace). Segments are 64 MiB files
(`wal-0-<n>.log`, 67 MB on disk).

## The count: one sync a commit, on one thread

| window (strict, NEW) | commits | syncs | syncs a commit | `fdatasync` calls a commit | `fsync` calls (segment creation) | syncs by thread: reactor / writer |
|---|---|---|---|---|---|---|
| `payment`, alone | 2,000 | 1,987 | **0.99** | 4.97 | 0 | 1,987 / 0 |
| `new-order`, alone | 2,000 | 1,990 | 0.99 | 4.97 | 0 | 1,990 / 0 |
| mix, 20 s | 26,221 transactions | 23,966 | 0.91 | 2.54 | 16 | 23,949 / 17 |

The payment commit is not syncing twice, and the writer thread (`118935`)
issued no sync during the payment window: **there is no second sync and no
sync queued behind another one**. The mix's 0.91 is the share of its
transactions that wrote (order status and stock level end with no sync, EQ-S1).
Delivery is left out of the table's reading: at `alone=2000` the scenario
runs out of undelivered orders after about 520 deliveries, and the remaining
ones write nothing (524 flushes in 2,000).

## The breadth: every live segment, five of them, four clean

| window (strict, NEW) | live segments a sync (min / mean / max) | WAL bytes a commit | WAL `pwrite64` a commit | WAL bytes a sync |
|---|---|---|---|---|
| `payment`, alone | 5 / 5.00 / 5 | 2,348 | 0.99 | 2,363 |
| `new-order`, alone | 3 / 5.00 / 5 | 36,188 | 1.01 | 36,370 |
| mix, 20 s | 1 / 2.77 / 3 | 16,409 | 0.92 | 17,953 |

A payment's 2.3 KB is one `pwrite64` to the newest segment, and then the
sync visits `wal-0-0` to `wal-0-4`. **Only the newest one has bytes to
flush.** The five live segments are the log written since the last recycle
(the load wrote several hundred MiB), and the count is a state of the log,
not of the commit: after the checkpoint cadence recycles it, the mix's syncs
visit 1 to 3 segments (mean 2.77, 2-second buckets from 2.43 to 3.00),
and the batch mean falls from 392 to 282 us.

## The duration: what each sync costs (strace's clock, so inflated)

| window | unit | n | p0 | p25 | p50 | p95 | p99 | mean |
|---|---|---|---|---|---|---|---|---|
| `payment` | whole sync | 1,987 | 357 us | 370 us | 376 us | 456 us | 757 us | 392.4 us |
| `payment` | one `fdatasync` call | 9,935 | 53 us | 62 us | 63 us | 141 us | 194 us | 78.5 us |
| `new-order` | whole sync | 1,990 | 214 us | 372 us | 389 us | 915 us | 2,612 us | 520.4 us |
| mix | whole sync | 23,966 | 63 us | 241 us | 248 us | 390 us | 584 us | 282.3 us |
| mix | one `fdatasync` call | 66,474 | 49 us | 62 us | 70 us | 162 us | 236 us | 101.8 us |

Inside a payment's sync the newest segment's `fdatasync` is 127.5 us and
the four older ones 264.9 us together, about 66 us each: **two thirds of the
sync is spent flushing files with nothing to flush**. The `strace -c -w`
run agrees on the count: 74,233 `fdatasync`, 28,846 `pwrite64`, 201 `fsync`
for the whole run (load included).

## The attribution against EO's figures

The strace clock includes its own stops, so the attribution of the cost is
made on a device microbenchmark with the engine's exact pattern: five
pre-written 8 MiB files on the same xfs, one `pwrite` of 2,360 bytes to the
newest, then `fdatasync` on one file or on all five (`micro/mb.py`, CPUs 0
to 7, 2,000 iterations a row, run twice).

| cost a commit (untraced) | us, mean (pass 1 / pass 2) | p50 | p99 |
|---|---|---|---|
| `pwrite` 2.36 KB, `fdatasync` of the newest file only | 120.3 / 123.1 | 111.6 / 112.9 | 287.8 / 273.3 |
| the same, `fdatasync` of five files (one dirty, four clean) | 358.6 / 348.4 | 332.1 / 328.7 | 777.8 / 695.8 |
| `fdatasync` of one clean file | 58.1 / 54.8 | 55.9 / 53.8 | - |
| the engine, scenario 5 `payment`, strict, NEW (the close's `commit.wal_flush`, median of the 3 rounds' means) | **358.5** | - | - |
| EO's `payment` `commit.wal_flush` on `strict`, the previous number for this shape | 363.6 | - | - |
| PostgreSQL 18, scenario 5 `payment`, sampled `WalSync` (EO) | 108.2 | - | - |

**The five-file figure reproduces the engine's** (348 to 359 us against 358.5
and EO's 363.6), and the one-file figure sits beside PostgreSQL's 108.2 us.
Where the 358.5 us goes: about 120 us is the floor of flushing one dirty
file on this device, and about 4 x 55 = 220 us is four `fdatasync` calls on
segments that were already synced. The engine's own number and EO's differ
by 5 us, inside any round's spread.

### What the instrument adds

Under strace the same payment's `commit.wal_flush` reads 463.4 us (the `-c`
run's JSON) against 358.5 us untraced: about 100 us over 5 traced calls, 12
to 20 us a call (the microbenchmark traced: 417.8 / 547.2 against 358.6 /
348.4 for five files). **Counts, bytes and thread identity are not affected
by it; the durations of the trace are inflated**, which is why the
attribution above rests on the untraced microbenchmark and the close's
untraced `commit.wal_flush`. A single run each of strace modes is one
sample: the microbenchmark's two passes (the spread above) are the only noise
figure this stage has, and it is a Python process, not the engine, so the
engine's sync is not re-timed untraced beyond the close's figure.

## Is it DY's segment roll? No.

DY (`instructions/v3.2.0/workorder-dy-segment-roll-off-the-latch.md`) is the
roll: the sync of the segment it leaves, taken under the stream latch.

| evidence | reading |
|---|---|
| the payment window holds 0 `fsync` (a segment's creation) and 0 pwrites to a `.tmp` segment | no roll happened in the 2,000 commits whose sync cost 358 us |
| the mix holds 16 `fsync` of 142 to 2,339 us in 26,221 transactions | at most about 0.5 ms x 16 / 26,221 = under 1 us a transaction |
| the breadth is the loop at `file_log_device.cpp` `Sync`, over every descriptor of `segments_`, whose comment forbids narrowing it to the newest (a write to an earlier segment may still be unsynced when a core rolls between a watermark's capture and the sync) | the cost is paid at every sync, roll or not |

## What this teaches about the engine

1. **EQ-Q3's answer is breadth.** A strict writing commit pays one dirty
   `fdatasync` (about 120 us, PostgreSQL's order) plus one clean `fdatasync`
   per other live segment (about 55 us each). With 5 live segments that is
   358 us, with 3 it would be about 230 us by the same arithmetic (the mix's
   mean of 2.77 segments measured 282 us traced, about 240 us corrected for
   strace by the microbenchmark's ratio). **The number of live segments is a
   property of how long ago the log was last recycled, so a writing commit's
   flush cost depends on the checkpoint cadence's state**, which no
   statistic names today.
2. **The expectation the order carried is partly contradicted.** EQ's §0
   called it "unverified whether that is the sync's breadth or its count".
   Count is 0.99 and waiting is zero; breadth is the whole excess.
3. **The gate is met, no cut is opened.** A cut that syncs only segments
   holding bytes written since their last sync would save up to about 220
   us of a 358 us strict commit at 5 live segments (a model from the
   microbenchmark, **unverified in the engine**: the engine would need a
   per-segment synced watermark, and `Sync`'s comment names the hazard it
   must keep, a write to an earlier segment pending until its own descriptor
   is synced). Whether to open it is the operator's.
4. **The other transactions.** With no-write ends, 14 syncs (order status)
   and 32 (stock level) were issued across 2,000 transactions each, from the
   writer thread: the durability wait EQ-S1 adds asks for a sync only when
   its view is not already durable, about one transaction in 60 to 140.

## What was cut or not done

| item | reason |
|---|---|
| a segment-count sweep (forcing 1, 3, 5 live segments) | budget; the live count varied by itself (5 in the alone phases, 1 to 3 in the mix) and the microbenchmark fixes the linear model |
| the engine re-timed untraced at one live segment | no knob in the engine sets the live count; the model is from the microbenchmark |
| rows of 200, 1K and 10K (`bench/README.md` rule 9) | scenario 5's scale is fixed by its load; a commit's flush is a fixed cost of the log's state and its bytes, not of rows, and the three phases here (2.3 KB, 12 KB, 36 KB a commit) show the segment count, not the byte count, setting the duration |
| `perf`, `bpftrace` | not installed; strace with `--seccomp-bpf` used, its inflation stated above |
| a wait decomposition beyond the sync | the sync is the whole of `commit.wal_flush`; lock and read waits were 0 in these cells (the close's breakdown) |

Raw files: `bench/v3.5.1/archive/eq-close-v3.5.1-86-g7328873d0/s2/` (the
per-call trace gzipped, the `-c` table, the phase stamps, the harness
JSONs, the analysis outputs) and `.../micro/`.
