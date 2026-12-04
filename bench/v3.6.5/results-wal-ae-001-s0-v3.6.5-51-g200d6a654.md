# WAL-AE-001-S0 - an update as one record: what E1 and E2 would have appended beside today's two records, and whether E2a's writeback order holds

[measured] `v3.6.5-51-g200d6a654` plus S0's spike, never landed. Work
order `instructions/v3.6.0/workorder-wal-ae-001-update-as-one-record.md`
§6 S0; the census is `instructions/v3.6.0/wal-ae-001-s0-census.md`.
Measured 2026-12-04 01:13 to 01:22 UTC on `wf-wal-ae-001`, runner run
1796345114311 (auto gate).

## Stamp

| | |
|---|---|
| Commit | `200d6a654` (`v3.6.5-51-g200d6a654`) plus `archive/wal-ae-001-s0/spike.patch` (sha256 `99f5516adc590910...`) and the host's build patch `archive/wal-ae-001-s0/host-build.patch` (the Android API level, Bionic's missing `RWF_NOWAIT` and `pthread_setaffinity_np`; taken uncommitted from `wf-gd`, never landed, no engine behaviour) |
| Binary | `build-release` (`CMAKE_BUILD_TYPE=Release`, clang 21.1.8), copied to `~/bench-runs/wal-ae-001/kds_server-ae-s0`, sha256 `562e3ffe200facfb...`; every server started from the copy |
| Client | `eqbench` built for this run from `tools/eqbench` at `200d6a654` (`cargo build --release`), sha256 `51827e5c44b2f0c6...` - not FY-S0's or GA-S0's copy |
| Host | 4 CPUs, PRoot on Android (Linux 6.17.0); the data file and the log on `/dev/block/dm-63`, f2fs (`df -T`); not the ukjin host's NVMe that CLAUDE.md's device notes describe |
| **Method** | **`DEV-ASIS`**, CLA's choice under auto gate: the question is the log's bytes and the order of two pages' writes, which no device setting moves; the waits in §3 do depend on the device and are read on this host alone |
| Driver | `tools/wal_ae_001_s0.py` (new for this stage), `tools/wal_ae_001_s0_report.py`; port 27450 |
| Lock | the run held `mlock measure` and did not wait for it; no compile ran beside it. **Rule 4's builders count is not recorded**: the host has no `pgrep`, and the lock stands for it |
| Load | `/proc/loadavg` 0.12, 0.07, 0.02 before each cell |
| Durability | `group` only (WAL-AE-001-Q1's mark: `strict` is S3's) |
| ASH | every run is its cell's only run, so each is its last run, at `ash_interval_ms = 100`; §4 |

**The spike changes no record**: the engine logs what it logs today. At
each update's row record it counts both of today's records as `AppendRow`
appends them, E1 and E2 as one record each (packed where shorter, GA's
rule), and at every write of a data page whether E2a's order held. The
census §6 states what each counter is, the review that corrected it before
the run, and what the spike costs; **no throughput or wait of this binary
is set beside another figure**.

## 1. The cells, and what was cut

| cell | what | pool |
|---|---|---|
| `S5_1` | eqbench scenario 5, 8 terminals, 20 s mix after a 5 s warmup, one core (GA-S0's settings) | 65,536 frames |
| `S5_4` | the same at four cores | 65,536 frames |
| `S5_4q` | the same at four cores, a quarter of the pool | 16,384 frames |
| `W64` | one table `(id, k, n, s varchar(64))`, 20,000 inserts then 20,000 single-counter updates by 4 clients (GA-S0's) | 65,536 frames |

**Cut under the stage's 25 minutes**: `S5_1q`, `W16`, `W256`, `SP`, and
`strict` everywhere. **The stage overran its 25 minutes by about 7**: from
the first build at 00:50 UTC to the run's end at 01:22 is 32 minutes, of
which the release build took about 13 (two host-toolchain failures first),
the spike's rebuild after its review 3, the client's build 9 (overlapped)
and the run 9 min 26 s, scenario 5's load phase longer than planned.

## 2. Bytes - H1 and E2's half of H2

Scenario 5: the mix's window. `W64`: each phase's window. "A pair" is one
update's undo append and row record; E0 is today's two records, E1 one
record with the shared fields once, E2 E1 without the before-image, each
packed where shorter, in an 8-byte-aligned field order (the unaligned order,
beside it, differs by at most 0.2 B a pair in scenario 5 and 6.7 B in `W64`).

| cell | commits | the whole log | log a commit | update pairs | unpaired | E0's share of the log | E0 a pair | E1 a pair | E2 a pair | before-image a pair | **E1 saves of the log** | **E2 saves of the log** |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `S5_1` | 1,627 commits | 17,239,040 B | 10,596 B | 17,842 pairs | 0 pairs | 18.6 % | 179.9 B | 129.1 B | 96.7 B | 89.8 B | **5.3 %** | **8.6 %** |
| `S5_4` | 3,914 commits | 32,331,848 B | 8,261 B | 43,239 pairs | 0 pairs | 24.2 % | 180.9 B | 130.2 B | 98.3 B | 89.8 B | **6.8 %** | **11.0 %** |
| `S5_4q` | 3,684 commits | 30,878,544 B | 8,382 B | 41,316 pairs | 0 pairs | 24.2 % | 181.2 B | 130.5 B | 98.5 B | 90.0 B | **6.8 %** | **11.1 %** |
| `W64` update | 20,000 commits | 5,262,016 B | 263 B | 20,000 pairs | 0 pairs | 60.3 % | 158.8 B | 104.0 B | 80.0 B | 88.0 B | **20.8 %** | **29.9 %** |
| `W64` insert | 20,000 commits | 6,096,680 B | 305 B | 0 pairs | 0 pairs | 0.0 % | - | - | - | - | 0.0 % | 0.0 % |

- **E1 takes 50.7 to 50.8 B out of every scenario 5 update and 54.8 B out
  of `W64`'s**: the second 32-byte header and about 19 to 23 B of shared
  fields, packed. The order's estimate was "about 32 + 16 B".
- **E2 takes 82.6 to 83.2 B a pair in scenario 5 in all, the before-image's
  packed bytes being 31.9 to 32.4 B of it** (E1 a pair less E2 a pair). The
  image is 89.8 B a pair raw; most of it was zero bytes the packer already
  left out.
- **Every update pair was paired** (0 unpaired): the undo append the
  spike carries to the row record was the row's every time.
- Whole log a commit is not compared with GA-S0's (another host, another
  client build, the spike's cost in every statement).

## 3. E2a's order - the other half of H2

Whole run (the server's start to its stop). A *write* is a copy whose clean
ran; an update is *held* when its undo page had been written at or past its
undo record before the data page was, else *broken*. A broken update whose
undo page went out in the same `WriteBack` call is one E2a would only
reorder; the rest would have waited. The wait is the time from the data
page's write to its undo page's; the mean and the histogram take every
resolved wait, same-call ones included. A percentage is of the updates
written (held and broken; the never-written ones left out).

| cell | update pairs | page writes | data-page writes owing an update | ... with an undo page behind | updates held | **updates broken across calls** | broken in the same call | never written by the end | waits open at the end | mean wait | max wait | log2 histogram of the waits (bucket b: 2^b to 2^(b+1) µs) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `S5_1` | 29,148 pairs | 10,374 writes | 2,800 writes | 2,188 writes | 15,764 updates | **12,017 updates (41.6 %)** | 1,132 updates | 235 updates | 0 waits | 36,451 µs | 4,977,397 µs | 2^1-2^9 µs: 1,132 waits; 2^11-2^16 µs: 12,016 waits; 2^22 µs: 1 wait |
| `S5_4` | 54,635 pairs | 14,886 writes | 3,558 writes | 3,452 writes | 315 updates | **53,922 updates (98.7 %)** | 398 updates | 0 updates | 0 waits | 58,182 µs | 233,923 µs | 2^5-2^11 µs: 398 waits; 2^12-2^17 µs: 53,922 waits |
| `S5_4q` | 52,763 pairs | 13,868 writes | 3,135 writes | 3,048 writes | 267 updates | **44,761 updates (99.1 %)** | 128 updates | 7,607 updates | 0 waits | 55,464 µs | 4,849,119 µs | 2^4-2^11 µs: 209 waits; 2^12-2^17 µs: 44,679 waits; 2^22 µs: 1 wait |
| `W64` | 20,000 pairs | 1,011 writes | 438 writes | 22 writes | 16,940 updates | **33 updates (0.2 %)** | 64 updates | 2,963 updates | 3 waits | 319,609 µs | 4,983,139 µs | 2^2-2^6 µs: 64 waits; 2^12-2^14 µs: 24 waits; 2^22 µs: 6 waits |

- **At four cores almost no update has its undo page out before its data
  page**: 98.7 % (`S5_4`) and 99.1 % (`S5_4q`) of the updates written were
  broken across calls, each data page's write then waiting a mean 55 to
  58 ms for its undo page under E2a's rule - a wait the writeback does not
  have today. At one core 41.6 %, a mean 36 ms. A quarter pool changed
  nothing (99.1 % against 98.7 %).
- `W64` is the exception, and only because its run wrote 1,011 pages in
  all: one table, one core, a checkpoint rarely between an update and its
  data page's write.
- `updates never written` are updates whose data page the run never wrote
  (the server stopped first); at a quarter pool 7,607 of 52,763.

## 4. Waits (ASH and `sys.wait_stats`, the window)

| cell | top waits by time (count, total) | ASH samples (state, event: count) |
|---|---|---|
| `S5_1` | `sched.run_queue` 47,489 waits, 47,068,753 µs; `app.lock_wait` 775 waits, 26,388,287 µs; `commit.wal_flush` 1,496 waits, 3,434,810 µs; `sysio.checkpoint` 63 waits, 175,837 µs | on CPU 1,196 samples; `app.lock_wait` 263 samples; `commit.wal_flush` 46 samples; `sysio.checkpoint` 3 samples |
| `S5_4` | `idle.background` 117 waits, 77,621,692 µs; `app.lock_wait` 1,878 waits, 30,818,256 µs; `sched.run_queue` 113,881 waits, 19,575,525 µs; `commit.wal_flush` 3,603 waits, 5,144,934 µs | on CPU 1,047 samples; `app.lock_wait` 308 samples; `commit.wal_flush` 61 samples; `sysio.checkpoint` 3 samples; `sysio.wal_write` 1 sample |
| `S5_4q` | `idle.background` 155 waits, 78,327,304 µs; `app.lock_wait` 1,802 waits, 30,903,662 µs; `sched.run_queue` 107,037 waits, 20,029,699 µs; `commit.wal_flush` 3,372 waits, 5,225,519 µs | on CPU 997 samples; `app.lock_wait` 296 samples; `commit.wal_flush` 48 samples; `sysio.wal_write` 2 samples; `sysio.checkpoint` 2 samples |
| `W64` update | `commit.wal_flush` 20,000 waits, 11,979,948 µs; `sched.run_queue` 20,023 waits, 7,948,931 µs; `sysio.checkpoint` 23 waits, 33,674 µs | on CPU 213 samples; `commit.wal_flush` 191 samples |

eqbench's checks passed in every scenario 5 run (5 of 5 checks each); the
mix ran 81.6 ops/s (`S5_1`), 196.8 ops/s (`S5_4`) and 185.8 ops/s
(`S5_4q`) on this host with the spike's cost in it - stated, not compared.

## 5. What it says about the engine

- **H1 stands.** One record for the update's pair takes about 51 B out of
  every update - the header and the shared fields, not the image - and
  that is 5.3 % of scenario 5's whole log at one core and 6.8 % at four,
  20.8 % of a counter update's. Q2's bar for E1, a twentieth, is met in
  every scenario 5 cell, narrowly at one core.
- **H2 is refuted.** E2 would take 8.6 to 11.1 % of scenario 5's log, but
  the order it needs does not occur: at four cores 98.7 to 99.1 % of
  updates reach the disk on a data page written before their undo page,
  each such write then waiting about 55 to 58 ms under E2a's rule. The
  likely reason (`[assumed]`, not read): the undo tail page is rewritten by
  every update on its core, so it stays dirty and is written late, while
  the data pages it describes go out in other writeback calls. **E2b's
  fallback would keep E2's saving only for the held updates** - 0.6 % of
  them at four cores - so E2b is E1 in practice; and the writer cannot know
  at the update whether its undo page will be written first, so even that
  0.6 % is an upper bound.
- So the saving available is E1's, about a twentieth of the log; the
  before-image's tenth is out of reach under any order this writeback
  keeps.
