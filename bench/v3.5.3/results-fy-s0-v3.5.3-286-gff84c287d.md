# FY-S0 - a split's pages packed: the whole log, the commit wait and the split's own bytes, page by page

Measured 2026-12-02 (04:01-04:08 and 04:18-04:20 UTC) on `wf-fy` at
`ff84c287d` (`v3.5.3-286-gff84c287d`) plus FY-S0's spike, never committed,
work order `instructions/v3.6.0/workorder-fy-packed-split.md` §5. Driver
`tools/fy_s0.py`, tables `tools/fy_s0_report.py`; port 27611; data and WAL
under `$HOME/bench-runs/fy/` (xfs, a block device); the server a copy of
`build-release` (`kds_server-fy-s0`, sha256 `b58ca432c2f450d3...`; the
re-run's `kds_server-fy-s0b`, `9507b4f7f4510328...`); scenario 5 by
`eqbench` (a copy of the one built on `wf-fn` at `2de5138f8`; its `src/`
differs from this tree's only by `kwp.rs`'s `CHECK_VIOLATION` category,
which scenario 5 never meets).

**The binary.** `build-release` of `ff84c287d` with FY's codec (kind 37,
`EncodePackedBtreeSplit`, `DecodePackedBtreeSplit`), its readers and its
writer, plus the spike (`archive/fy-s0-v3.5.3-286-gff84c287d/spike.patch`):
`KDS_FY_SPLIT_VERBATIM=1` makes every split kind 30 again - the `off` arm,
the engine as it is; `KDS_FY_ROLES=1` logs each split page's role, packed
size and pack time to stderr, set on the `pack` arm's `strict` runs only (so
those runs pack every split page twice and write a stderr line a page under
the split's holds: their rows and commit wait carry that cost, and the
`group` pairs are the clean comparison); and `SHOW META` prints every record
kind's records and bytes.

**The lock.** Both passes ran under `mlock measure`. The first waited 5 min
30 s for another session's build and suite (03:55:30 to 04:01:03 UTC); the
re-run took the lock at once. Discarded before it: two starts whose cells
talked to a stale server the first (crashed) start had left on the port, and
one without the roll tallies (about 4 min); the driver now refuses a port
already served.

**What was cut, against `bench/README.md` and the order.** One run a cell,
arm and durability, so no run-to-run spread is measured and no percentile
table is a cell's median; each run is its own last run and collected its
waits (`ash_interval_ms = 100`). No PostgreSQL arm (FY sets no figure beside
it, §6). The host's load was read once (`/proc/loadavg` 2.33 after the run).
The index build has no `strict` arm (one commit). Scenario 5 is a 20 s mix
(`terminals=8`, `alone=50`, `warmup=5`, `seed=5`), not EO's 60 s. The first
pass's binary did not carry the by-kind print (its second build did not pick
the edit up), so scenario 5's by-kind table is the re-run's, at `group`
only. Time: builds about 4 min, cells about 9 min, discarded starts about
4 min, the third pass (windowed waits, below) about 3 min, lock wait 5.5 min
(0.55 min counted: the operator's word of 2026-12-01 in the run's
instruction sets 25 min a stage and counts 10 % of a lock wait): about
21 min of S0's 25.

## The three figures a cell (FY-R9)

`rows` is the statements committed in the 15 s window (scenario 5: commits
from the mix's start to `eqbench`'s exit, its read-only checks after the mix
included); every arm wrote a different count in its fixed time, so the log is
read a row. `commit.wal_flush` from `sys.wait_stats` (NULL-core row) and its
log2 histogram (the bucket's upper bound). Rolls and roll-blocked waits are
the stream's totals read on one core (`wal_rolls`,
`contention_wal_roll_blocked_*`).

| cell | dur | arm | rows | log bytes | **log a row** | split records | split bytes | split a record | split share | flush n | mean us | p50 | p95 | p99 | rolls; roll-blocked (us) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| index build | group | off | 100,000 | 12,058,304 | 121 | 262 | 6,463,880 | 24,671 | 53.6 % | 1 | 357 | - | - | - | 0; 0 |
| index build | group | pack | 100,000 | 8,071,040 | **81** | 262 | 2,476,616 | 9,453 | 30.7 % | 1 | 596 | - | - | - | 0; 0 |
| asc. insert | group | off | 78,621 | 41,920,984 | 533 | 481 | 11,860,040 | 24,657 | 28.3 % | 78,621 | 691 | 256 | 512 | 16384 | 0; 0 |
| asc. insert | group | pack | 66,367 | 27,206,664 | **410** | 405 | 1,786,448 | 4,411 | 6.6 % | 66,367 | 857 | 256 | 4096 | 16384 | 0; 0 |
| asc. insert | strict | off | 27,300 | 15,549,344 | 570 | 267 | 6,587,080 | 24,671 | 42.4 % | 27,300 | 536 | 128 | 1024 | 16384 | 0; 0 |
| asc. insert | strict | pack | 39,073 | 14,408,096 | **369** | 384 | 1,668,864 | 4,346 | 11.6 % | 39,073 | 371 | 128 | 512 | 16384 | 0; 0 |
| random insert | group | off | 72,035 | 33,555,536 | 466 | 620 | 15,285,000 | 24,653 | 45.6 % | 72,035 | 713 | 256 | 2048 | 16384 | 0; 0 |
| random insert | group | pack | 72,727 | 23,128,048 | **318** | 634 | 4,738,904 | 7,475 | 20.5 % | 72,727 | 708 | 256 | 2048 | 16384 | 0; 0 |
| random insert | strict | off | 48,070 | 22,381,848 | 466 | 410 | 10,110,600 | 24,660 | 45.2 % | 48,070 | 299 | 128 | 512 | 16384 | 0; 0 |
| random insert | strict | pack | 47,628 | 14,821,128 | **311** | 405 | 2,636,864 | 6,511 | 17.8 % | 47,628 | 301 | 128 | 512 | 16384 | 0; 0 |
| wide random rows | group | off | 87,791 | 121,164,928 | 1,380 | 2,836 | 69,936,440 | 24,660 | 57.7 % | 87,791 | 591 | 256 | 2048 | 16384 | 1; 0 |
| wide random rows | group | pack | 95,172 | 86,714,992 | **911** | 3,078 | 31,177,600 | 10,129 | 36.0 % | 95,172 | 542 | 256 | 1024 | 16384 | 1; 0 |
| wide random rows | strict | off | 75,005 | 137,913,616 | 1,839 | 3,997 | 98,609,080 | 24,671 | 71.5 % | 75,005 | 185 | 128 | 256 | 1024 | 2; 0 |
| wide random rows | strict | pack | 86,483 | 92,279,224 | **1,067** | 4,568 | 47,058,464 | 10,302 | 51.0 % | 86,483 | 159 | 128 | 256 | 512 | 1; 0 |
| scenario 5, 1 core | group | off | 40,831 | 431,469,536 | 10,567 | 7,222 | 166,798,080 | 23,096 | 38.7 % | 37,631 | 336 | 256 | 512 | 4096 | 6; 0 |
| scenario 5, 1 core | group | pack | 35,312 | 273,469,280 | **7,744** | 6,214 | 42,641,072 | 6,862 | 15.6 % | 32,821 | 1,723 | 256 | 16384 | 16384 | 4; 0 |
| scenario 5, 1 core | strict | off | 27,386 | 293,519,328 | 10,718 | 4,837 | 111,795,480 | 23,113 | 38.1 % | 25,216 | 425 | 128 | 512 | 16384 | 4; 0 |
| scenario 5, 1 core | strict | pack | 29,072 | 228,602,304 | **7,863** | 5,153 | 35,263,880 | 6,843 | 15.4 % | 26,750 | 380 | 128 | 512 | 16384 | 4; 0 |
| scenario 5, 4 cores | group | off | 57,458 | 626,398,320 | 10,902 | 9,982 | 232,237,880 | 23,266 | 37.1 % | 54,767 | 2,011 | 256 | 16384 | 16384 | 9; 26 (89,625) |
| scenario 5, 4 cores | group | pack | 63,938 | 513,497,728 | **8,031** | 11,072 | 79,358,480 | 7,167 | 15.5 % | 60,810 | 1,737 | 256 | 16384 | 16384 | 8; 21 (26,476) |
| scenario 5, 4 cores | strict | off | 40,792 | 441,936,680 | 10,834 | 7,010 | 163,271,800 | 23,291 | 36.9 % | 37,515 | 1,857 | 256 | 16384 | 16384 | 6; 13 (33,089) |
| scenario 5, 4 cores | strict | pack | 43,844 | 351,270,320 | **8,012** | 7,568 | 53,057,648 | 7,011 | 15.1 % | 40,361 | 1,680 | 256 | 16384 | 16384 | 6; 17 (34,159) |
| scenario 5, 1 core (re-run) | group | off | 33,557 | 359,101,096 | 10,701 | 5,910 | 136,413,800 | 23,082 | 38.0 % | 31,519 | 2,593 | 256 | 16384 | 16384 | 5; 0 |
| scenario 5, 1 core (re-run) | group | pack | 37,185 | 288,077,992 | **7,747** | 6,548 | 45,005,408 | 6,873 | 15.6 % | 34,880 | 2,116 | 256 | 16384 | 16384 | 5; 0 |
| scenario 5, 4 cores (re-run) | group | off | 59,880 | 647,928,016 | 10,820 | 10,365 | 241,248,600 | 23,275 | 37.2 % | 56,971 | 1,898 | 256 | 16384 | 16384 | 9; 24 (56,471) |
| scenario 5, 4 cores (re-run) | group | pack | 53,063 | 429,055,960 | **8,086** | 9,189 | 64,863,464 | 7,059 | 15.1 % | 50,381 | 2,219 | 256 | 16384 | 16384 | 7; 19 (20,202) |

**The whole log a row, packed against verbatim** (the aim, §4a):

| cell | group | strict |
|---|---|---|
| index build | -33.1 % | - |
| ascending insert | -23.1 % | -35.3 % |
| random insert | -31.8 % | -33.3 % |
| wide random rows | -34.0 % | -42.0 % |
| scenario 5, 1 core | -26.7 %, -27.6 %, -27.1 % (three passes) | -26.6 % |
| scenario 5, 4 cores | -26.3 %, -25.3 %, -26.2 % (three passes) | -26.0 % |

**The split's own bytes** (the means): a split record 23,000-24,700 bytes
verbatim; packed 4,346-4,411 in the ascending insert, 6,511-7,475 random,
6,843-7,167 in scenario 5, 9,453 in the index build, 10,129-10,302 with wide
random rows.

**The commit wait** (FY-R9's second figure, FY-R10): no change this file can
call a gain or a loss. The same cell's two scenario 5 runs at one core and
`group` read 336 -> 1,723 us a commit in the first pass, 2,593 -> 2,116 us
in the re-run and 3,858 -> 2,888 us in the third pass: the arm-to-arm difference is inside the run-to-run spread,
which is several times the difference. p50 is the same bucket in every
pair; p95 moves both ways; p99 is the 16 ms bucket in both arms of every
pair but two (wide random rows at `strict`, 1,024 -> 512; the first pass's
one-core scenario 5 at `group`, 4,096 -> 16,384). The
roll-blocked tallies fall at four cores in both passes at `group` (26 ->
21 waits, 89,625 -> 26,476 us; 24 -> 19, 56,471 -> 20,202 us) and with them
the rolls (9 -> 8, 9 -> 7), from a log a quarter smaller; at `strict` they
do not (13 -> 17). One run a pair: no figure is a claim.

## Pages by role (the `pack` arm's `strict` runs)

`split_leaf` is the envelope's page (the leaf that split), `amended_internal`
a held page that is not it (a parent the split wrote), `new_leaf` and
`new_internal` a created page by its type, `anchor` the relation's anchor a
root growth carries. A page whose pack answers 0 is counted at 8,192. No
`new_leaf` was seen: the created leaf is classed as the envelope's own page
in this engine's page order (the envelope names `pages.front()`), so
`split_leaf` holds the new leaf and the old leaf is among the held pages.
**The role names are therefore approximate**; the sizes are exact.

| cell | role | pages | mean packed bytes | not packed | mean pack ns |
|---|---|---|---|---|---|
| ascending insert | split_leaf | 384 | 389 | 0 | 553 |
| ascending insert | amended_internal | 767 | 1,943 | 0 | 1,960 |
| ascending insert | new_internal / anchor | 1 / 1 | 152 / 147 | 0 | 305 / 360 |
| random insert | split_leaf | 405 | 2,336 | 0 | 1,649 |
| random insert | amended_internal | 809 | 2,052 | 0 | 1,438 |
| wide random rows | split_leaf | 4,568 | 1,176 | 0 | 671 |
| wide random rows | amended_internal | 9,137 | 4,525 | 0 | 2,305 |
| scenario 5, 1 core | split_leaf | 9,925 | 973 | 0 | 1,040 |
| scenario 5, 1 core | amended_internal | 18,625 | 2,840 | 0 | 2,123 |
| scenario 5, 4 cores | split_leaf | 12,339 | 1,122 | 0 | 1,133 |
| scenario 5, 4 cores | amended_internal | 23,198 | 2,859 | 0 | 1,969 |

**No page of the runs whose roles were logged failed to pack** (the `pack`
arm's `strict` runs of five cells; the index build and the `group` runs log
no roles, and there only the absence of kind 30 in the `pack` arm says that
no split had every page fail), the wide random rows included: a row of 200
random letters still leaves its 16-byte cell tail, its header and the page's
free region as zeros, and the held pages (the old leaf and the parent, by the
caveat above) average 4,525 bytes. The pack costs 0.3 to 2.3 us a page, under the split's holds
(FY-R7); a split of three pages pays about 3 to 6 us of it.

## Scenario 5's log by record kind (the re-run, `group`)

| kind | 1 core off | 1 core pack | 4 cores off | 4 cores pack |
|---|---|---|---|---|
| BTREE_SPLIT / PACKED_BTREE_SPLIT | 136,413,800 (38.0 %) | 45,005,408 (15.6 %) | 241,248,600 (37.2 %) | 64,863,464 (15.1 %) |
| UNDO_WRITE | 92,018,368 (25.6 %) | 101,600,944 (35.3 %) | 164,686,584 (25.4 %) | 145,604,960 (33.9 %) |
| HEAP_OVERWRITE | 55,856,544 (15.6 %) | 61,557,544 (21.4 %) | 100,054,480 (15.4 %) | 88,350,832 (20.6 %) |
| PACKED_PAGE_IMAGE | 27,190,160 (7.6 %) | 27,204,384 (9.4 %) | 57,045,128 (8.8 %) | 55,135,104 (12.8 %) |
| BTREE_INSERT | 26,493,120 (7.4 %) | 29,367,560 (10.2 %) | 47,277,640 (7.3 %) | 41,897,720 (9.8 %) |
| VARHEAP_APPEND | 9,716,464 (2.7 %) | 10,771,568 (3.7 %) | 17,337,968 (2.7 %) | 15,366,384 (3.6 %) |
| FULL_PAGE_IMAGE | 4,292,928 (1.2 %) | 4,761,696 (1.7 %) | 7,656,544 (1.2 %) | 6,776,576 (1.6 %) |
| INDEX_INSERT, HEAP_INSERT, TXN_*, the rest | 7,047,848 (2.0 %) | 7,783,568 (2.7 %) | 12,656,080 (2.0 %) | 11,245,808 (2.6 %) |
| total | 359,029,232 | 288,052,672 | 647,963,024 | 429,240,848 |

**Where the rest of the log is** (for GA, GA-R8): the row's own records -
`UNDO_WRITE` and `HEAP_OVERWRITE` - are 41 % of scenario 5's log verbatim and
55 to 57 % once the split is packed; the write fetch's images 9 to 14 %.

## FY-Q1, read

**Met, both terms, by wide margins**: scenario 5's whole log a row is 25 to
28 % smaller at `group` (FY-Q1 asks 5 %), the ascending insert's 23 % (asks
8 %). By FY-Q0 (b), S1 and S2 are opened. The commit wait shows no change
outside the run-to-run spread (above), which FY-R10 asks to be said: the
saving shows in the whole log, and not, in one run a pair, in the commit
wait.

FD-S1's estimate ("a third to a half of the split's bytes", confidence low)
was low: the split's bytes a record fall by 58 to 82 % (58-59 % with wide
random rows, 62 % in the index build, 82 % in the ascending insert), because
the envelope's page (the new leaf, by the caveat above) packs to a mean under
2,400 bytes and the held pages to a mean under 4,600.

## P3 on paper (FY-Q4 (a): built by no stage)

The split as an operation: the record names the leaf that split, the
dividing key, the pages created (their ids) and the row; redo divides the
leaf again. **Record size**: about 64 bytes and the row (a page id each, the
key, the counts) against 6,900 bytes packed in scenario 5 - a further 15 %
of its packed log. **What it needs**: (1) redo reproducing the division byte
for byte from the leaf as redo finds it, which holds only if the leaf is
exactly the page that split - so the leaf must not be torn, and a torn leaf
has no record to heal from: every split's leaf then owes an image of its own
(§1's last bullet), which the write fetch gives only once a checkpoint
interval and a split re-images today; (2) the division's code frozen as a
format (a change to where a leaf divides becomes a log format event); (3)
every amended parent the same, for an internal page's insert of a separator,
and a root growth's anchor; (4) a decoder that refuses a record whose leaf
does not hold the keys it names. Its obligation is the largest FY lists and
its gain is about two-fifths of what P1 already took (scenario 5, one core,
re-run: P1 took 2,954 bytes a row, the packed split is 1,210 a row); it stays a new order's, on the
operator's word.

## The third pass: scenario 5 at `group`, its waits windowed

The review found the first two passes' `sys.ash` reads unwindowed (below), so
the four scenario 5 `group` runs were taken a third time with the driver
keeping only the samples after the window's first snapshot
(`runs-s0c.jsonl.gz`, `report-s0c.md`; the same binary as the re-run, the
lock taken at once).

| cell | arm | rows | log bytes | log a row | split a record | split share | flush n | mean us | p95 | p99 | rolls; roll-blocked (us) |
|---|---|---|---|---|---|---|---|---|---|---|---|
| scenario 5, 1 core | off | 27,177 | 293,704,576 | 10,807 | 23,082 | 37.7 % | 25,414 | 3,858 | 16384 | 16384 | 4; 0 |
| scenario 5, 1 core | pack | 31,135 | 245,309,456 | **7,879** | 6,899 | 15.4 % | 29,179 | 2,888 | 16384 | 16384 | 4; 0 |
| scenario 5, 4 cores | off | 33,727 | 372,216,024 | 11,036 | 23,296 | 36.2 % | 32,073 | 4,040 | 16384 | 32768 | 5; 14 (42,048) |
| scenario 5, 4 cores | pack | 36,240 | 295,145,808 | **8,144** | 6,900 | 14.5 % | 34,591 | 3,712 | 16384 | 32768 | 5; 14 (110,846) |

**Waits over the window** (`sys.ash`, 10 Hz, every core together; off / pack):
one core `commit.wal_flush` 65 % / 63 %, `cpu.on_cpu` 26 % / 25 %,
`app.lock_wait` 8 % / 10 %, `sysio.wal_write` 0.5 % / 1.2 %; four cores
`commit.wal_flush` 87 % / 88 %, `cpu.on_cpu` 6 % / 6 %, `app.lock_wait` 4 % /
4 %, `sysio.wal_write` 2 % / 2 %. The commit wait is where scenario 5's time
goes at `group`, and the packed split does not move its share. CLA's
reading, unverified (a sync-latency probe at two write sizes would check it):
at these sizes a commit's wait is the device sync's latency more than the
bytes it carries, so a quarter less log moves it little. The roll-blocked waits, which fell in both
earlier four-core passes, are equal in count here (14 / 14) and longer in
time: no reading.

## Waits (last run)

Every run is its cell's only run at its arm and durability, so each collected
its waits (`sys.wait_stats` and `sys.wait_histogram` deltas over the window;
`sys.ash` at 10 Hz, **but every sample from the server's start to the
window's end**: the driver kept the whole ring, so scenario 5's shares below
include `eqbench`'s load, alone and warm-up phases and the index build's its
load, in a proportion the raw reads cannot separate - no timestamp was read;
the insert cells' pre-window part is one `CREATE TABLE`. No per-core
grouping, `late` count, `sys.lock_waits` or `ash_*` counts were taken, which
`bench/README.md` asks for); the raw reads are in
`archive/fy-s0-v3.5.3-286-gff84c287d/runs-s0*.jsonl.gz` and the per-run
summary in `report-s0*.md`. The sampler shows no ON_CPU (CPU reads as
`cpu.on_cpu` in the runnable state) and never samples `idle.client`.

- **The inserts at `group`** are `commit.wal_flush` (88 to 98 % of samples)
  with `cpu.on_cpu` the rest, in both arms; at `strict` they are
  `cpu.on_cpu` (the strict commit's own sync is not a sampled wait here).
- **Scenario 5, one core, `group`**: `cpu.on_cpu` 61 % / 40 % (off / pack),
  `app.lock_wait` 28 % / 17 %, `commit.wal_flush` 10 % / 42 %; in the re-run
  `commit.wal_flush` 59 % / 52 %, `cpu.on_cpu` 30 % / 37 %. Of the four runs
  the first pass's `off` run is the outlier (commit-wait mean 336 us against
  1,723 to 2,593 us in the other three).
- **Scenario 5, four cores, `group`**: `commit.wal_flush` 84 % / 80 %,
  `app.lock_wait` 6 % / 7 %, `cpu.on_cpu` 9 % / 11 %; at `strict`
  `commit.wal_flush` 51 % in both, `app.lock_wait` 33 % / 29 %,
  `commit.ceiling_wait` 9 % / 10 %.
