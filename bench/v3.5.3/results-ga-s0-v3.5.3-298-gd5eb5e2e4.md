# GA-S0 - the fixed-length row in the log: the whole log, the commit wait, the row records by part, and what each candidate would have appended

Measured 2026-12-02 (04:47-04:52 UTC) on `wf-ga` at `d5eb5e2e4`
(`v3.5.3-298-gd5eb5e2e4`) plus GA-S0's spike, never committed, work order
`instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md` §5. Driver
`tools/ga_s0.py`, tables `tools/ga_s0_report.py`; ports 27631 (KDS) and 27632
(PostgreSQL); data and WAL under `$HOME/bench-runs/ga/` (xfs on
`/dev/mapper/fedora-root`, an NVMe block device); the server a copy of
`build-release` (`kds_server-ga-s0`, sha256 `8ebb27273b822f42...`); scenario 5
by `eqbench` (the copy FY-S0 ran, sha256 `6c7714235929633d...`, built on
`wf-fn` at `2de5138f8`); PostgreSQL 18 in `docker.io/library/postgres:18` at
its defaults (`tools/eqbench/servers.sh pg-up`).

**The binary.** `build-release` of `d5eb5e2e4` plus the spike
(`archive/ga-s0-v3.5.3-298-gd5eb5e2e4/spike.patch`). **The spike changes no
record**: the engine logs what it logs today. Beside it the spike counts, for
every `HEAP_INSERT`, `HEAP_OVERWRITE`, `BTREE_INSERT`, `UNDO_WRITE` (by its
undo type), `VARHEAP_APPEND` and `INDEX_INSERT` appended, the record's bytes
and what the record would have been with its payload packed two ways - by
8-byte words (V1, GA-Q4 (a)) and by a run-length form (GA-Q4 (b)) - each
written out into a buffer so the time is an encoder's; at the insert and the
update, the image's bytes by class against the relation's layout; at the
update, V2's record (the assigned cells) plain and packed; and `SHOW META`
prints every record kind's records and bytes (FY-S0's print). So one run a
cell and durability carries the engine as it is and every candidate, on the
same rows. Every run therefore pays the spike's counting on the statement's
path, some of it under the leaf's hold (the times below: two packs a row
record or undo append, 71 to 360 ns timed; at an update a further 133 to
524 ns of classification and V2's build, and five word packs not timed): the
commit waits here carry that cost, are no A/B, and are not S3's A arm.

**The form measured for V1 is the record's payload packed whole**, not the
tuple image alone: the fixed fields (`trx_id`, `undo_ptr`, `slot`,
`tuple_len`; an undo append's links, offset and 28-byte tail header) are in
the packed bytes with the image, behind a 4-byte prefix, and a record that
does not come out shorter is counted as logged verbatim. It is a superset of
GA-Q3's "tuple image packed": nothing but a zero is left out, and the
rebuilt payload is the row kind's payload byte for byte.

**The lock.** Every pass ran under `mlock measure`; each took the lock at
once (0 s waited). The release build ran under `mlock build`, 39 s.

**What was cut, against `bench/README.md` and the order.** One run a cell and
durability, so no run-to-run spread is measured and no percentile is a
cell's median; each run is its cell's only run, so each collected its waits
(`ash_interval_ms = 100`). Scenario 5 is a 20 s mix (`terminals=8`,
`alone=50`, `warmup=5`, `seed=5`), FY-S0's settings, not EO's 60 s. The
width and spill cells are counted loads (20,000 or 10,000 statements by 4
clients), not timed windows, so both engines wrote the same rows. PostgreSQL
ran one pass at its defaults (no `strict` or `group` arm exists there), and
its scenario 5 by-rmgr table is missing (`pg_waldump` refused the range's
last page: the end bound is `pg_current_wal_insert_lsn()`, whose page was not
yet written; the by-record table of the same range was read a moment later).
That range sums to 229,485,192 B and 2,553,329 records against
`pg_stat_wal`'s 232,486,939 B and 2,585,809 over the same snapshots, where
the eight quiet width phases agree to the byte: `pg_stat_wal` is a backend's
pending counts flushed on a timer, so under load its delta is not the LSN
window (Estimate, confidence medium). Scenario 5's PostgreSQL figures below
are the LSN window's. No client CPU is reported: no latency is set beside
PostgreSQL's here, only log bytes. The PostgreSQL width cells failed in the
first pass (the driver started a container on a port the last cell's still
held) and ran in a second pass after the fix. `sys.lock_waits` and the
`ash_*` counts were not read. Time: the build 39 s, a smoke run 13 s, the
cells 231 s, the PostgreSQL re-run 39 s; about 5.4 min of the stage's 25 (the
operator's word of 2026-12-01 in the run's instruction).

**GA-R8.** FY-S0 ran the by-kind cells first
(`results-fy-s0-v3.5.3-286-gff84c287d.md`, "Scenario 5's log by record
kind"); its table folds `HEAP_INSERT`, `INDEX_INSERT` and the transaction
records into one row, so this file carries its own, every kind apart, from
its own runs of the same cells and settings. The two agree where both read:
`BTREE_SPLIT` 38.0 % there and 38.5 % here at one core, `UNDO_WRITE` 25.6 %
and 25.9 %, `HEAP_OVERWRITE` 15.6 % and 15.7 %.

## What the figures say

- **Half of scenario 5's log is the row's own records, and most of that is
  not the row.** `HEAP_INSERT`, `HEAP_OVERWRITE`, `BTREE_INSERT` and
  `UNDO_WRITE` are 48.3 to 49.5 % of the log. Of an update's redo record,
  2.3 % is bytes the statement assigned; 38 % is the envelope, 45 % zeros,
  14 % the nonzero bytes of cells it carried. The before-image's record is
  larger than the redo record it mirrors (170 B against 146 B) because its
  envelope is: 32 + 20 + 28 bytes before the image.
- **The tagged cell's padding is the small part.** Part B is 3.4 to 3.5 % of
  scenario 5's log; the zero high bytes of integers and ids (part C) are
  13.7 to 14.0 %, four times it, and the envelopes (part A) 24.7 to 25.3 %.
  The operator's observation holds where a column is declared wide: at
  `varchar(256)` holding 12 bytes, padding is 72 % of the row record and the
  update's log a row is 2.6 times `varchar(16)`'s.
- **V1 takes 19 to 20 % off the whole log** in scenario 5 at either
  durability and core count, and most of the declared width out of an
  update's log:
  with V1 an update logs 243, 240 and 266 B a row at widths 16, 64 and 256
  (307, 394 and 794 B today). The word form is smaller than the run-length
  form on every row kind of scenario 5 and never larger on any cell's.
  The pack costs 28 to 208 ns a record. No row record of any cell failed to come out shorter.
- **After V1 the carried cells are 7.1 to 7.4 % of scenario 5's log**, half
  of it in the redo record (3.6 to 3.7 %), which is all V2 can reach. V2
  packed takes a further 3.3 to 3.4 points of the whole log.
- **PostgreSQL logs 3,245 B a commit record in scenario 5 where KDS logs
  11,507 B** (one core, `group`), 3.5 times; with V1 9,232 B, 2.8 times. The
  difference by part: PostgreSQL logs no old row (86 % of its updates are one
  `HOT_UPDATE` of 81 B where KDS logs 146 + 170 B, 182 B with V1; the rest a
  178-byte `Heap/UPDATE` and index entries, and its on-access pruning is
  11.3 % of its log), its splits are 3.0 % of its log (KDS's 37.1 to 38.5 %,
  FY's part), and it logged 5 full-page images in the window (KDS's page
  images are 7.8 to 10.4 %).

## GA-R2's figures a cell

The whole log's bytes a row first, then the commit wait, then the row
records. `rows` is the commits in the window for scenario 5 (the mix's
start to `eqbench`'s exit, as FY-S0 counted) and the statements for the
other cells. `commit.wal_flush` from `sys.wait_stats` (the NULL-core row)
and its log2 histogram (a bucket's upper bound). "With V1" replaces every
row record and undo append by its packed form where that is shorter; "with
V1 and V2" also replaces an update statement's redo record by its assigned
cells, packed. Both are what the spike counted on the same rows, not a
second run; in scenario 5 the statement's own `HEAP_OVERWRITE`s' V1 bytes
are taken as their byte share of the kind's tally, which also holds a
rollback's and the catalog's (2.9 % of the kind's bytes).

| cell | dur | rows | log bytes | **log a row** | `commit.wal_flush` n | mean | p50 | p95 | p99 (log2 bound) | rolls; roll-blocked waits (time) | row records and undo appends | their share | with V1 | **log a row with V1** | with V1 and V2 | **log a row with V1 and V2** |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | 38,806 | 410,786,368 B | **10,586 B** | 35,764 | 505 us | 256 us | 512 us | 16,384 us | 6 rolls; 0 (0 us) | 203,211,032 B | 49.5 % | 121,982,352 B | **8,492 B** (-19.8 %) | 108,148,351 B | **8,136 B** (-23.1 %) |
| S5_1 | strict | 26,295 | 284,491,976 B | **10,819 B** | 24,232 | 441 us | 128 us | 512 us | 16,384 us | 4 rolls; 0 (0 us) | 138,151,144 B | 48.6 % | 82,839,928 B | **8,716 B** (-19.4 %) | 73,472,502 B | **8,360 B** (-22.7 %) |
| S5_4 | group | 52,479 | 571,363,288 B | **10,887 B** | 49,929 | 2,229 us | 256 us | 16,384 us | 16,384 us | 8 rolls; 22 (98,998 us) | 276,503,864 B | 48.4 % | 167,156,424 B | **8,804 B** (-19.1 %) | 148,042,103 B | **8,440 B** (-22.5 %) |
| S5_4 | strict | 46,675 | 508,072,896 B | **10,885 B** | 42,986 | 1,430 us | 256 us | 16,384 us | 16,384 us | 7 rolls; 15 (50,450 us) | 245,267,512 B | 48.3 % | 148,176,672 B | **8,805 B** (-19.1 %) | 131,331,066 B | **8,444 B** (-22.4 %) |
| W16 insert | group | 20,000 | 12,423,368 B | **621 B** | 20,000 | 1,321 us | 256 us | 16,384 us | 16,384 us | 0 rolls; 0 (0 us) | 4,293,984 B | 34.6 % | 2,785,440 B | **546 B** (-12.1 %) | 2,785,440 B | **546 B** (-12.1 %) |
| W16 update | group | 20,000 | 6,135,000 B | **307 B** | 20,000 | 549 us | 256 us | 4,096 us | 8,192 us | 0 rolls; 0 (0 us) | 4,320,000 B | 70.4 % | 3,039,904 B | **243 B** (-20.9 %) | 2,559,904 B | **219 B** (-28.7 %) |
| W16 insert | strict | 20,000 | 12,465,960 B | **623 B** | 20,000 | 299 us | 128 us | 256 us | 16,384 us | 0 rolls; 0 (0 us) | 4,293,792 B | 34.4 % | 2,785,248 B | **548 B** (-12.1 %) | 2,785,248 B | **548 B** (-12.1 %) |
| W16 update | strict | 20,000 | 6,296,888 B | **315 B** | 20,000 | 322 us | 128 us | 1,024 us | 16,384 us | 0 rolls; 0 (0 us) | 4,320,000 B | 68.6 % | 3,039,944 B | **251 B** (-20.3 %) | 2,559,944 B | **227 B** (-28.0 %) |
| W64 insert | group | 20,000 | 18,455,128 B | **923 B** | 20,000 | 543 us | 256 us | 512 us | 16,384 us | 0 rolls; 0 (0 us) | 5,210,480 B | 28.2 % | 2,798,896 B | **802 B** (-13.1 %) | 2,798,896 B | **802 B** (-13.1 %) |
| W64 update | group | 20,000 | 7,870,992 B | **394 B** | 20,000 | 596 us | 256 us | 512 us | 16,384 us | 0 rolls; 0 (0 us) | 6,240,000 B | 79.3 % | 3,175,088 B | **240 B** (-38.9 %) | 2,560,000 B | **210 B** (-46.8 %) |
| W64 insert | strict | 20,000 | 18,512,256 B | **926 B** | 20,000 | 312 us | 128 us | 1,024 us | 4,096 us | 0 rolls; 0 (0 us) | 5,210,496 B | 28.1 % | 2,797,368 B | **805 B** (-13.0 %) | 2,797,368 B | **805 B** (-13.0 %) |
| W64 update | strict | 20,000 | 8,279,424 B | **414 B** | 20,000 | 299 us | 128 us | 256 us | 16,384 us | 0 rolls; 0 (0 us) | 6,240,000 B | 75.4 % | 3,175,008 B | **261 B** (-37.0 %) | 2,560,000 B | **230 B** (-44.4 %) |
| W256 insert | group | 20,000 | 38,486,144 B | **1,924 B** | 20,000 | 672 us | 256 us | 512 us | 16,384 us | 0 rolls; 0 (0 us) | 8,732,736 B | 22.7 % | 2,770,792 B | **1,626 B** (-15.5 %) | 2,770,792 B | **1,626 B** (-15.5 %) |
| W256 update | group | 20,000 | 15,878,264 B | **794 B** | 20,000 | 646 us | 256 us | 4,096 us | 8,192 us | 0 rolls; 0 (0 us) | 13,920,000 B | 87.7 % | 3,357,344 B | **266 B** (-66.5 %) | 2,717,344 B | **234 B** (-70.6 %) |
| W256 insert | strict | 20,000 | 43,226,000 B | **2,161 B** | 20,000 | 321 us | 128 us | 256 us | 16,384 us | 0 rolls; 0 (0 us) | 8,667,888 B | 20.1 % | 2,758,224 B | **1,866 B** (-13.7 %) | 2,758,224 B | **1,866 B** (-13.7 %) |
| W256 update | strict | 20,000 | 16,198,448 B | **810 B** | 20,000 | 322 us | 128 us | 1,024 us | 4,096 us | 0 rolls; 0 (0 us) | 13,920,000 B | 85.9 % | 3,357,256 B | **282 B** (-65.2 %) | 2,717,256 B | **250 B** (-69.2 %) |
| SP insert | group | 10,000 | 11,595,112 B | **1,160 B** | 10,000 | 530 us | 256 us | 512 us | 16,384 us | 0 rolls; 0 (0 us) | 2,946,944 B | 25.4 % | 1,803,312 B | **1,045 B** (-9.9 %) | 1,803,312 B | **1,045 B** (-9.9 %) |
| SP update | group | 10,000 | 2,805,824 B | **281 B** | 10,000 | 579 us | 256 us | 512 us | 16,384 us | 0 rolls; 0 (0 us) | 2,160,000 B | 77.0 % | 1,357,568 B | **200 B** (-28.6 %) | 1,197,568 B | **184 B** (-34.3 %) |
| SP update_spilled | group | 10,000 | 8,128,584 B | **813 B** | 10,000 | 537 us | 256 us | 512 us | 16,384 us | 0 rolls; 0 (0 us) | 2,960,000 B | 36.4 % | 1,994,128 B | **716 B** (-11.9 %) | 1,834,128 B | **700 B** (-13.9 %) |
| SP insert | strict | 10,000 | 11,521,480 B | **1,152 B** | 10,000 | 393 us | 128 us | 256 us | 16,384 us | 0 rolls; 0 (0 us) | 2,947,232 B | 25.6 % | 1,803,440 B | **1,038 B** (-9.9 %) | 1,803,440 B | **1,038 B** (-9.9 %) |
| SP update | strict | 10,000 | 3,075,504 B | **308 B** | 10,000 | 822 us | 128 us | 16,384 us | 16,384 us | 0 rolls; 0 (0 us) | 2,160,000 B | 70.2 % | 1,357,480 B | **227 B** (-26.1 %) | 1,197,480 B | **211 B** (-31.3 %) |
| SP update_spilled | strict | 10,000 | 8,296,320 B | **830 B** | 10,000 | 244 us | 128 us | 1,024 us | 4,096 us | 0 rolls; 0 (0 us) | 2,960,000 B | 35.7 % | 1,994,200 B | **733 B** (-11.6 %) | 1,834,200 B | **717 B** (-13.6 %) |

**No commit wait is compared here**: one binary, one run a cell, the
spike's cost in every run. S3's A/B measures its own arms.

## Scenario 5's log by record kind

| kind | S5_1, group | S5_1, strict | S5_4, group | S5_4, strict |
|---|---|---|---|---|
| BTREE_SPLIT | 158,099,480 B (38.5 %; 6,852 records, 23,073 B each) | 107,696,960 B (37.9 %; 4,669 records, 23,066 B each) | 211,842,040 B (37.1 %; 9,101 records, 23,277 B each) | 189,269,760 B (37.3 %; 8,134 records, 23,269 B each) |
| UNDO_WRITE | 106,233,128 B (25.9 %; 846,964 records, 125 B each) | 72,167,912 B (25.4 %; 575,799 records, 125 B each) | 144,484,744 B (25.3 %; 1,149,774 records, 126 B each) | 128,188,944 B (25.2 %; 1,021,987 records, 125 B each) |
| HEAP_OVERWRITE | 64,313,816 B (15.7 %; 439,872 records, 146 B each) | 43,738,984 B (15.4 %; 299,171 records, 146 B each) | 87,850,416 B (15.4 %; 600,268 records, 146 B each) | 77,681,800 B (15.3 %; 531,210 records, 146 B each) |
| BTREE_INSERT | 30,704,880 B (7.5 %; 204,794 records, 150 B each) | 20,923,560 B (7.4 %; 139,560 records, 150 B each) | 41,494,200 B (7.3 %; 276,771 records, 150 B each) | 37,060,520 B (7.3 %; 247,197 records, 150 B each) |
| PACKED_PAGE_IMAGE | 27,034,040 B (6.6 %; 9,203 records, 2,938 B each) | 23,295,480 B (8.2 %; 7,347 records, 3,171 B each) | 52,721,288 B (9.2 %; 17,721 records, 2,975 B each) | 46,495,384 B (9.2 %; 15,478 records, 3,004 B each) |
| VARHEAP_APPEND | 11,263,984 B (2.7 %; 175,996 records, 64 B each) | 7,674,544 B (2.7 %; 119,911 records, 64 B each) | 15,218,608 B (2.7 %; 237,787 records, 64 B each) | 13,593,392 B (2.7 %; 212,393 records, 64 B each) |
| FULL_PAGE_IMAGE | 4,975,520 B (1.2 %; 605 records, 8,224 B each) | 3,404,736 B (1.2 %; 414 records, 8,224 B each) | 6,719,008 B (1.2 %; 817 records, 8,224 B each) | 6,003,520 B (1.2 %; 730 records, 8,224 B each) |
| INDEX_INSERT | 2,049,360 B (0.5 %; 34,216 records, 60 B each) | 1,390,352 B (0.5 %; 23,220 records, 60 B each) | 2,766,824 B (0.5 %; 46,189 records, 60 B each) | 2,463,112 B (0.5 %; 41,128 records, 60 B each) |
| HEAP_INSERT | 1,959,208 B (0.5 %; 16,326 records, 120 B each) | 1,320,688 B (0.5 %; 11,005 records, 120 B each) | 2,674,648 B (0.5 %; 22,288 records, 120 B each) | 2,373,328 B (0.5 %; 19,777 records, 120 B each) |
| TXN_BEGIN | 1,247,488 B (0.3 %; 38,984 records, 32 B each) | 845,312 B (0.3 %; 26,416 records, 32 B each) | 1,686,912 B (0.3 %; 52,716 records, 32 B each) | 1,500,320 B (0.3 %; 46,885 records, 32 B each) |
| TXN_COMMIT | 1,142,336 B (0.3 %; 35,698 records, 32 B each) | 775,424 B (0.3 %; 24,232 records, 32 B each) | 1,546,272 B (0.3 %; 48,321 records, 32 B each) | 1,375,616 B (0.3 %; 42,988 records, 32 B each) |
| every other kind | 1,733,888 B (0.4 %) | 1,196,608 B (0.4 %) | 2,427,336 B (0.4 %) | 2,153,752 B (0.4 %) |
| the whole log (`wal_append_lsn`) | 410,786,368 B | 284,491,976 B | 571,363,288 B | 508,072,896 B |

## The row records by part (§1)

A row record's bytes by class, against the relation's layout: the envelope
(the 32-byte header, the fixed fields, the alignment); `padding`, a tagged
cell's zero bytes after its last nonzero byte (part B); every other zero
byte (part C: the high bytes of integers and ids, a NULL fixed-width cell,
a vacant `SPARE` slot; a NULL tagged cell's zeros count as B); the nonzero bytes of cells the statement did not assign (part
D, zero for an insert); the nonzero bytes of the cells it did (part G). The
update's undo row is the before-image's record (part E).

| cell | dur | statement | records | on the log | A envelope | B padding | C other zero bytes | D carried, nonzero | G assigned, nonzero |
|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | insert (redo) | 221,119 | 32,663,880 B | 12,382,664 B (37.9 %) | 2,444,946 B (7.5 %) | 12,586,250 B (38.5 %) | 0 B | 5,250,020 B (16.1 %) |
| S5_1 | group | update (redo) | 427,814 | 62,433,592 B | 23,957,584 B (38.4 %) | 5,978,471 B (9.6 %) | 22,241,244 B (35.6 %) | 8,834,406 B (14.2 %) | 1,421,887 B (2.3 %) |
| S5_1 | group | update (undo, part E) | 427,814 | 72,701,128 B | 34,225,120 B (47.1 %) | 5,978,471 B (8.2 %) | 22,731,848 B (31.3 %) | 8,834,406 B (12.2 %) | 931,283 B (1.3 %) |
| S5_1 | strict | insert (redo) | 150,564 | 22,244,040 B | 8,431,584 B (37.9 %) | 1,664,266 B (7.5 %) | 8,573,305 B (38.5 %) | 0 B | 3,574,885 B (16.1 %) |
| S5_1 | strict | update (redo) | 290,364 | 42,364,376 B | 16,260,384 B (38.4 %) | 4,056,086 B (9.6 %) | 15,083,256 B (35.6 %) | 6,000,993 B (14.2 %) | 963,657 B (2.3 %) |
| S5_1 | strict | update (undo, part E) | 290,364 | 49,333,112 B | 23,229,120 B (47.1 %) | 4,056,086 B (8.2 %) | 15,421,427 B (31.3 %) | 6,000,993 B (12.2 %) | 625,486 B (1.3 %) |
| S5_4 | group | insert (redo) | 299,065 | 44,169,640 B | 16,747,640 B (37.9 %) | 3,306,958 B (7.5 %) | 17,012,640 B (38.5 %) | 0 B | 7,102,402 B (16.1 %) |
| S5_4 | group | update (redo) | 582,990 | 85,149,560 B | 32,647,440 B (38.3 %) | 8,147,471 B (9.6 %) | 30,354,321 B (35.6 %) | 12,062,088 B (14.2 %) | 1,938,240 B (2.3 %) |
| S5_4 | group | update (undo, part E) | 582,990 | 99,141,320 B | 46,639,200 B (47.0 %) | 8,147,471 B (8.2 %) | 31,022,865 B (31.3 %) | 12,062,088 B (12.2 %) | 1,269,696 B (1.3 %) |
| S5_4 | strict | insert (redo) | 266,914 | 39,424,640 B | 14,947,184 B (37.9 %) | 2,951,092 B (7.5 %) | 15,188,880 B (38.5 %) | 0 B | 6,337,484 B (16.1 %) |
| S5_4 | strict | update (redo) | 516,136 | 75,328,656 B | 28,903,616 B (38.4 %) | 7,211,312 B (9.6 %) | 26,849,819 B (35.6 %) | 10,648,161 B (14.1 %) | 1,715,748 B (2.3 %) |
| S5_4 | strict | update (undo, part E) | 516,136 | 87,715,920 B | 41,290,880 B (47.1 %) | 7,211,312 B (8.2 %) | 27,437,862 B (31.3 %) | 10,648,161 B (12.1 %) | 1,127,705 B (1.3 %) |

The same parts as shares of the whole log. "The undo appends that carry no
image" are `UNDO_WRITE{insert}`, `{delete-mark}` and `{var-heap append}`: 80
B each, all envelope. "Row records not a statement's own" are the
`HEAP_OVERWRITE`s of a rollback's compensation and of the catalog
(`sys.tables.next_id`'s bump), counted by kind and not by part. The columns
overlap and do not sum: E holds the undo halves of A to G, and F's undo half
(`UNDO_WRITE{var-heap append}`) is also in the second A column.

| cell | dur | log | A envelope of the row records and the update's undo append | A the undo appends that carry no image | B padding | C other zero bytes | D carried, nonzero | G assigned, nonzero | E the before-image's record, whole | F the spill's pair | row records not a statement's own |
|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | 410,786,368 B | 70,565,368 B (17.2 %) | 33,532,000 B (8.2 %) | 14,401,888 B (3.5 %) | 57,559,342 B (14.0 %) | 17,668,812 B (4.3 %) | 7,603,190 B (1.9 %) | 72,701,128 B (17.7 %) | 25,343,584 B (6.2 %) | 1,880,432 B (0.5 %) |
| S5_1 | strict | 284,491,976 B | 47,921,088 B (16.8 %) | 22,834,800 B (8.0 %) | 9,776,438 B (3.4 %) | 39,077,988 B (13.7 %) | 12,001,986 B (4.2 %) | 5,164,028 B (1.8 %) | 49,333,112 B (17.3 %) | 17,267,344 B (6.1 %) | 1,374,816 B (0.5 %) |
| S5_4 | group | 571,363,288 B | 96,034,280 B (16.8 %) | 45,343,440 B (7.9 %) | 19,601,900 B (3.4 %) | 78,389,826 B (13.7 %) | 24,124,176 B (4.2 %) | 10,310,338 B (1.8 %) | 99,141,088 B (17.4 %) | 34,241,968 B (6.0 %) | 2,700,136 B (0.5 %) |
| S5_4 | strict | 508,072,896 B | 85,141,680 B (16.8 %) | 40,453,680 B (8.0 %) | 17,373,716 B (3.4 %) | 69,476,561 B (13.7 %) | 21,296,322 B (4.2 %) | 9,180,937 B (1.8 %) | 87,715,920 B (17.3 %) | 30,580,352 B (6.0 %) | 2,344,616 B (0.5 %) |

## The candidates, a record kind (scenario 5 at `group`; the spill)

| cell | dur | record | records | now | V1, words | V1, run-length | V1 a record | pack time a record (words; run-length) | not smaller |
|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | HEAP_INSERT | 16,326 | 1,959,208 B (120 B each) | 1,306,072 B (-33.3 %) | 1,436,696 B (-26.7 %) | 80 B | 139 ns; 159 ns | 0 |
| S5_1 | group | HEAP_OVERWRITE | 439,872 | 64,313,816 B (146 B each) | 37,100,784 B (-42.3 %) | 43,696,832 B (-32.1 %) | 84 B | 118 ns; 109 ns | 0 |
| S5_1 | group | VARHEAP_APPEND | 175,996 | 11,263,984 B (64 B each) | 11,263,984 B (0.0 %) | 11,263,984 B (0.0 %) | 64 B | 48 ns; 52 ns | 175,996 |
| S5_1 | group | INDEX_INSERT | 34,216 | 2,049,360 B (60 B each) | 2,049,296 B (-0.0 %) | 2,049,360 B (0.0 %) | 60 B | 87 ns; 95 ns | 34,208 |
| S5_1 | group | BTREE_INSERT | 204,794 | 30,704,880 B (150 B each) | 16,065,336 B (-47.7 %) | 18,828,776 B (-38.7 %) | 78 B | 101 ns; 103 ns | 0 |
| S5_1 | group | UNDO_WRITE{overwrite} | 427,814 | 72,701,128 B (170 B each) | 41,733,984 B (-42.6 %) | 49,011,736 B (-32.6 %) | 98 B | 110 ns; 147 ns | 0 |
| S5_1 | group | UNDO_WRITE{delete-mark} | 15,284 | 1,222,720 B (80 B each) | 965,560 B (-21.0 %) | 1,087,616 B (-11.0 %) | 63 B | 78 ns; 98 ns | 0 |
| S5_1 | group | UNDO_WRITE{insert} | 227,871 | 18,229,680 B (80 B each) | 13,913,456 B (-23.7 %) | 15,775,624 B (-13.5 %) | 61 B | 36 ns; 51 ns | 0 |
| S5_1 | group | UNDO_WRITE{var-heap append} | 175,995 | 14,079,600 B (80 B each) | 10,897,160 B (-22.6 %) | 12,365,928 B (-12.2 %) | 62 B | 48 ns; 66 ns | 0 |
| S5_4 | group | HEAP_INSERT | 22,288 | 2,674,648 B (120 B each) | 1,783,024 B (-33.3 %) | 1,961,360 B (-26.7 %) | 80 B | 166 ns; 181 ns | 0 |
| S5_4 | group | HEAP_OVERWRITE | 600,264 | 87,849,488 B (146 B each) | 50,885,296 B (-42.1 %) | 59,820,152 B (-31.9 %) | 85 B | 116 ns; 103 ns | 0 |
| S5_4 | group | VARHEAP_APPEND | 237,793 | 15,218,992 B (64 B each) | 15,218,992 B (0.0 %) | 15,218,992 B (0.0 %) | 64 B | 45 ns; 49 ns | 237,793 |
| S5_4 | group | INDEX_INSERT | 46,190 | 2,766,880 B (60 B each) | 2,766,800 B (-0.0 %) | 2,766,880 B (0.0 %) | 60 B | 104 ns; 106 ns | 46,180 |
| S5_4 | group | BTREE_INSERT | 276,778 | 41,495,200 B (150 B each) | 21,778,792 B (-47.5 %) | 25,454,856 B (-38.7 %) | 79 B | 101 ns; 103 ns | 0 |
| S5_4 | group | UNDO_WRITE{overwrite} | 582,989 | 99,141,088 B (170 B each) | 57,095,648 B (-42.4 %) | 67,578,976 B (-31.8 %) | 98 B | 106 ns; 136 ns | 0 |
| S5_4 | group | UNDO_WRITE{delete-mark} | 21,054 | 1,684,320 B (80 B each) | 1,330,184 B (-21.0 %) | 1,498,648 B (-11.0 %) | 63 B | 73 ns; 96 ns | 0 |
| S5_4 | group | UNDO_WRITE{insert} | 307,947 | 24,635,760 B (80 B each) | 19,197,320 B (-22.1 %) | 21,737,320 B (-11.8 %) | 62 B | 34 ns; 51 ns | 0 |
| S5_4 | group | UNDO_WRITE{var-heap append} | 237,792 | 19,023,360 B (80 B each) | 15,086,160 B (-20.7 %) | 17,072,184 B (-10.3 %) | 63 B | 40 ns; 54 ns | 0 |
| SP insert | group | HEAP_OVERWRITE | 2,503 | 400,480 B (160 B each) | 160,104 B (-60.0 %) | 180,216 B (-55.0 %) | 64 B | 107 ns; 85 ns | 0 |
| SP insert | group | VARHEAP_APPEND | 10,000 | 2,400,000 B (240 B each) | 2,400,000 B (0.0 %) | 2,400,000 B (0.0 %) | 240 B | 160 ns; 89 ns | 10,000 |
| SP insert | group | BTREE_INSERT | 9,859 | 946,464 B (96 B each) | 552,104 B (-41.7 %) | 681,448 B (-28.0 %) | 56 B | 55 ns; 51 ns | 0 |
| SP insert | group | UNDO_WRITE{insert} | 10,000 | 800,000 B (80 B each) | 560,000 B (-30.0 %) | 639,992 B (-20.0 %) | 56 B | 28 ns; 43 ns | 0 |
| SP insert | group | UNDO_WRITE{var-heap append} | 10,000 | 800,000 B (80 B each) | 531,104 B (-33.6 %) | 560,000 B (-30.0 %) | 53 B | 36 ns; 47 ns | 0 |
| SP update_spilled | group | HEAP_OVERWRITE | 10,000 | 960,000 B (96 B each) | 640,000 B (-33.3 %) | 789,616 B (-17.7 %) | 64 B | 58 ns; 56 ns | 0 |
| SP update_spilled | group | VARHEAP_APPEND | 10,000 | 2,400,000 B (240 B each) | 2,400,000 B (0.0 %) | 2,400,000 B (0.0 %) | 240 B | 159 ns; 84 ns | 10,000 |
| SP update_spilled | group | UNDO_WRITE{overwrite} | 10,000 | 1,200,000 B (120 B each) | 799,920 B (-33.3 %) | 959,712 B (-20.0 %) | 80 B | 54 ns; 80 ns | 0 |
| SP update_spilled | group | UNDO_WRITE{var-heap append} | 10,000 | 800,000 B (80 B each) | 554,208 B (-30.7 %) | 560,000 B (-30.0 %) | 55 B | 43 ns; 51 ns | 0 |

`VARHEAP_APPEND` does not pack in any cell (its payload is the value, here
random letters and digits) and neither does `INDEX_INSERT` (8 of 34,216);
GA acts on neither. The whole table, every cell and durability, is
`archive/ga-s0-v3.5.3-298-gd5eb5e2e4/report-s0.md`.

**GA-Q4, read**: the word form is smaller than the run-length form on every
row kind and undo type of scenario 5 (-42.1 to -47.7 % against -31.8 to
-38.7 % on the three largest), so (a) stands and (b)'s condition is not met.

## V2, and part D after V1

"Carried bytes left" is an image's packed size less the packed size of the
same image with every carried byte zero: what the carried cells cost once V1
has taken their zeros. "V1" is the `HEAP_OVERWRITE` tally's mean, a
rollback's and the catalog's included in scenario 5. The time column is the
spike's timed span at the update, which classifies both images as well as
building V2: an upper bound on V2's build.

| cell | dur | updates | cells assigned an update | redo now | V1 | V2 | V2 packed | both images classified and V2 built, an update | carried bytes left in the packed redo image | in the packed before-image | part D after V1, of the log with V1 | stray bytes |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | group | 427,814 | 2.35 | 62,433,592 B (146 B each) | 84 B each | 82 B each | 52 B each | 265 ns | 12,150,744 B (28 B each) | 12,150,744 B (28 B each) | 7.4 % (redo half alone 3.7 %) | 0 B |
| S5_1 | strict | 290,364 | 2.35 | 42,364,376 B (146 B each) | 84 B each | 82 B each | 52 B each | 265 ns | 8,248,684 B (28 B each) | 8,248,684 B (28 B each) | 7.2 % (redo half alone 3.6 %) | 0 B |
| S5_4 | group | 582,990 | 2.34 | 85,149,560 B (146 B each) | 85 B each | 82 B each | 52 B each | 263 ns | 16,597,955 B (28 B each) | 16,597,955 B (28 B each) | 7.2 % (redo half alone 3.6 %) | 0 B |
| S5_4 | strict | 516,136 | 2.35 | 75,328,656 B (146 B each) | 85 B each | 82 B each | 52 B each | 269 ns | 14,650,966 B (28 B each) | 14,650,966 B (28 B each) | 7.1 % (redo half alone 3.6 %) | 0 B |
| W16 update | group | 20,000 | 1.00 | 1,920,000 B (96 B each) | 72 B each | 64 B each | 48 B each | 172 ns | 458,236 B (23 B each) | 458,236 B (23 B each) | 18.9 % (redo half alone 9.4 %) | 0 B |
| W16 update | strict | 20,000 | 1.00 | 1,920,000 B (96 B each) | 72 B each | 64 B each | 48 B each | 203 ns | 458,236 B (23 B each) | 458,236 B (23 B each) | 18.3 % (redo half alone 9.1 %) | 0 B |
| W64 update | group | 20,000 | 1.00 | 2,880,000 B (144 B each) | 79 B each | 64 B each | 48 B each | 219 ns | 458,236 B (23 B each) | 458,236 B (23 B each) | 19.1 % (redo half alone 9.5 %) | 0 B |
| W64 update | strict | 20,000 | 1.00 | 2,880,000 B (144 B each) | 79 B each | 64 B each | 48 B each | 247 ns | 458,236 B (23 B each) | 458,236 B (23 B each) | 17.6 % (redo half alone 8.8 %) | 0 B |
| W256 update | group | 20,000 | 1.00 | 6,720,000 B (336 B each) | 80 B each | 64 B each | 48 B each | 487 ns | 458,236 B (23 B each) | 458,236 B (23 B each) | 17.2 % (redo half alone 8.6 %) | 0 B |
| W256 update | strict | 20,000 | 1.00 | 6,720,000 B (336 B each) | 80 B each | 64 B each | 48 B each | 524 ns | 458,236 B (23 B each) | 458,236 B (23 B each) | 16.3 % (redo half alone 8.1 %) | 0 B |
| SP update | group | 10,000 | 1.00 | 960,000 B (96 B each) | 64 B each | 64 B each | 48 B each | 166 ns | 135,773 B (14 B each) | 135,773 B (14 B each) | 13.6 % (redo half alone 6.8 %) | 0 B |
| SP update_spilled | group | 10,000 | 1.00 | 960,000 B (96 B each) | 64 B each | 72 B each | 48 B each | 133 ns | 88,994 B (9 B each) | 88,994 B (9 B each) | 2.5 % (redo half alone 1.2 %) | 0 B |
| SP update | strict | 10,000 | 1.00 | 960,000 B (96 B each) | 64 B each | 64 B each | 48 B each | 219 ns | 135,773 B (14 B each) | 135,773 B (14 B each) | 11.9 % (redo half alone 6.0 %) | 0 B |
| SP update_spilled | strict | 10,000 | 1.00 | 960,000 B (96 B each) | 64 B each | 72 B each | 48 B each | 175 ns | 88,994 B (9 B each) | 88,994 B (9 B each) | 2.4 % (redo half alone 1.2 %) | 0 B |

**GA-Q3's condition for V2, read**: part D after V1 is 7.1 to 7.4 % of
scenario 5's log with V1, under a tenth, so V2 is not opened. In the
single-counter update loads it is 16.3 to 19.1 % (2.4 to 13.6 % in the spill
cell), of which the redo half - what V2 takes; the before-image's half is
V3's - is 8.1 to 9.5 %. **Which cell GA-Q3's "the log" names is CLA's
reading**: scenario 5's, the cell GA-Q2 judges by.

## The declared width (GA-Q5) and the spill

One table `(id int64, k int64, n int64, s varchar(N))`, a 12-byte value;
20,000 inserts then 20,000 `UPDATE w SET n = n + 1 WHERE id = ?` by 4
clients. The tuple is 40, 88 and 280 bytes at N = 16, 64 and 256. SP is
`varchar(16)` with a 200-byte value, which spills: 10,000 inserts, 10,000
counter updates, 10,000 updates of the spilled value.

The cells' figures are the W and SP rows of the table under "GA-R2's figures a
cell" above; they are not repeated here.

- **An update's log a row grows with the declared width, not the value**:
  307, 394 and 794 B at `group` for the same 12 bytes. An insert's grows
  faster (621, 923, 1,924 B) because wider rows split leaves more often and
  the split's pages are in the log (FY's part): the row record itself is 96,
  144 and 336 B.
- **A value declared at its length logs least today**; with V1 the
  update's difference is mostly gone (243, 240, 266 B) and the insert's is
  the split's.
- **The spill's pair** (part F) is 240 + 80 B for a 200-byte value: the
  value's record does not pack, its undo record packs from 80 to 53 to 55 B. V5
  (one record for the pair) would save an envelope, at most 48 B of 320.

## PostgreSQL 18 on the same cells (GA-Q6)

Scenario 5 is read a commit record (`TXN_COMMIT`; `Transaction/COMMIT`): each engine's count of commits also counts transactions that wrote nothing. The other cells are one statement a commit.

| cell | commit records | `wal_bytes` | **log a commit record** | records | full-page images | KDS at `group`: log a commit record; the same with V1 |
|---|---|---|---|---|---|---|
| S5 | 70,723 | 229,485,192 B in the LSN window (`pg_stat_wal` 232,486,939 B) | **3,245 B** | 2,553,329 (2,585,809) | 5 (10) | S5_1: 11,507 B; 9,232 B (35,698 commit records); S5_4: 11,824 B; 9,561 B (48,321 commit records) |
| W16 insert | 20,000 | 4,078,607 B | **204 B** | 60,090 | 3 | W16 insert: 621 B; 546 B (20,000 commit records) |
| W16 update | 20,000 | 3,441,892 B | **172 B** | 62,198 | 0 | W16 update: 307 B; 243 B (20,000 commit records) |
| W64 insert | 20,000 | 4,078,607 B | **204 B** | 60,090 | 3 | W64 insert: 923 B; 802 B (20,000 commit records) |
| W64 update | 20,000 | 3,439,734 B | **172 B** | 62,137 | 0 | W64 update: 394 B; 240 B (20,000 commit records) |
| W256 insert | 20,000 | 4,053,884 B | **203 B** | 60,087 | 0 | W256 insert: 1,924 B; 1,626 B (20,000 commit records) |
| W256 update | 20,000 | 3,442,514 B | **172 B** | 62,208 | 0 | W256 update: 794 B; 266 B (20,000 commit records) |
| SP insert | 10,000 | 3,941,877 B | **394 B** | 30,044 | 1 | SP insert: 1,160 B; 1,045 B (10,000 commit records) |
| SP update | 10,000 | 1,831,251 B | **183 B** | 30,889 | 0 | SP update: 281 B; 200 B (10,000 commit records) |
| SP update_spilled | 10,000 | 3,638,873 B | **364 B** | 30,013 | 0 | SP update_spilled: 813 B; 716 B (10,000 commit records) |

- **S5, by rmgr**: `pg_waldump` refused the range (rc=1 pg_waldump: error: error in WAL record at 0/13CC3FA0: invalid magic number 0000 in WAL segment 000000010000000000000013, LSN 0/13CC4000, offset 13385728)
- **S5, by record** (229,485,192 B): Heap/INSERT 64,763,553 B (28.2 %; 442,785 records, FPI 0 B); Heap/HOT_UPDATE 59,049,318 B (25.7 %; 728,894 records, FPI 0 B); Btree/INSERT_LEAF 38,442,368 B (16.8 %; 600,662 records, FPI 0 B); Heap2/PRUNE_ON_ACCESS 25,850,394 B (11.3 %; 400,092 records, FPI 0 B); Heap/UPDATE 20,360,298 B (8.9 %; 114,355 records, FPI 0 B); Heap/LOCK 8,092,548 B (3.5 %; 149,862 records, FPI 0 B); Btree/SPLIT_R 6,816,752 B (3.0 %; 2,074 records, FPI 0 B); Transaction/COMMIT 2,404,582 B (1.0 %; 70,723 records, FPI 0 B); Heap/DELETE 1,634,472 B (0.7 %; 30,268 records, FPI 0 B)
- **W16 insert, by rmgr** (4,078,607 B): Heap 1,840,000 B (45.1 %; 20,000 records, FPI 0 B); Btree 1,533,884 B (37.6 %; 20,087 records, FPI 0 B); Transaction 680,000 B (16.7 %; 20,000 records, FPI 0 B); XLOG 24,723 B (0.6 %; 3 records, FPI 24,576 B)
- **W16 insert, by record** (4,078,607 B): Heap/INSERT 1,824,544 B (44.7 %; 19,832 records, FPI 0 B); Btree/INSERT_LEAF 1,274,496 B (31.2 %; 19,914 records, FPI 0 B); Transaction/COMMIT 680,000 B (16.7 %; 20,000 records, FPI 0 B); Btree/SPLIT_R 246,288 B (6.0 %; 84 records, FPI 0 B); XLOG/FPI_FOR_HINT 24,723 B (0.6 %; 3 records, FPI 24,576 B); Heap/INSERT+INIT 15,456 B (0.4 %; 168 records, FPI 0 B); Btree/SPLIT_L 6,768 B (0.2 %; 2 records, FPI 0 B); Btree/INSERT_UPPER 6,120 B (0.2 %; 85 records, FPI 0 B); Btree/NEWROOT 212 B (0.0 %; 2 records, FPI 0 B)
- **W16 update, by rmgr** (3,441,892 B): Heap 1,545,490 B (44.9 %; 21,335 records, FPI 0 B); Heap2 1,130,928 B (32.9 %; 19,527 records, FPI 0 B); Transaction 680,000 B (19.8 %; 20,000 records, FPI 0 B); Btree 85,440 B (2.5 %; 1,335 records, FPI 0 B); CLOG 34 B (0.0 %; 1 records, FPI 0 B)
- **W16 update, by record** (3,441,892 B): Heap/HOT_UPDATE 1,325,215 B (38.5 %; 18,665 records, FPI 0 B); Heap2/PRUNE_ON_ACCESS 1,130,928 B (32.9 %; 19,527 records, FPI 0 B); Transaction/COMMIT 680,000 B (19.8 %; 20,000 records, FPI 0 B); Heap/UPDATE 146,853 B (4.3 %; 1,323 records, FPI 0 B); Btree/INSERT_LEAF 85,440 B (2.5 %; 1,335 records, FPI 0 B); Heap/LOCK 72,090 B (2.1 %; 1,335 records, FPI 0 B); Heap/UPDATE+INIT 1,332 B (0.0 %; 12 records, FPI 0 B); CLOG/ZEROPAGE 34 B (0.0 %; 1 records, FPI 0 B)
- **W64 insert, by rmgr** (4,078,607 B): Heap 1,840,000 B (45.1 %; 20,000 records, FPI 0 B); Btree 1,533,884 B (37.6 %; 20,087 records, FPI 0 B); Transaction 680,000 B (16.7 %; 20,000 records, FPI 0 B); XLOG 24,723 B (0.6 %; 3 records, FPI 24,576 B)
- **W64 insert, by record** (4,078,607 B): Heap/INSERT 1,824,360 B (44.7 %; 19,830 records, FPI 0 B); Btree/INSERT_LEAF 1,274,496 B (31.2 %; 19,914 records, FPI 0 B); Transaction/COMMIT 680,000 B (16.7 %; 20,000 records, FPI 0 B); Btree/SPLIT_R 248,904 B (6.1 %; 84 records, FPI 0 B); XLOG/FPI_FOR_HINT 24,723 B (0.6 %; 3 records, FPI 24,576 B); Heap/INSERT+INIT 15,640 B (0.4 %; 170 records, FPI 0 B); Btree/INSERT_UPPER 6,120 B (0.2 %; 85 records, FPI 0 B); Btree/SPLIT_L 4,152 B (0.1 %; 2 records, FPI 0 B); Btree/NEWROOT 212 B (0.0 %; 2 records, FPI 0 B)
- **W64 update, by rmgr** (3,439,734 B): Heap 1,547,088 B (45.0 %; 21,352 records, FPI 0 B); Heap2 1,126,084 B (32.7 %; 19,432 records, FPI 0 B); Transaction 680,000 B (19.8 %; 20,000 records, FPI 0 B); Btree 86,528 B (2.5 %; 1,352 records, FPI 0 B); CLOG 34 B (0.0 %; 1 records, FPI 0 B)
- **W64 update, by record** (3,439,734 B): Heap/HOT_UPDATE 1,324,008 B (38.5 %; 18,648 records, FPI 0 B); Heap2/PRUNE_ON_ACCESS 1,126,084 B (32.7 %; 19,432 records, FPI 0 B); Transaction/COMMIT 680,000 B (19.8 %; 20,000 records, FPI 0 B); Heap/UPDATE 148,740 B (4.3 %; 1,340 records, FPI 0 B); Btree/INSERT_LEAF 86,528 B (2.5 %; 1,352 records, FPI 0 B); Heap/LOCK 73,008 B (2.1 %; 1,352 records, FPI 0 B); Heap/UPDATE+INIT 1,332 B (0.0 %; 12 records, FPI 0 B); CLOG/ZEROPAGE 34 B (0.0 %; 1 records, FPI 0 B)
- **W256 insert, by rmgr** (4,053,884 B): Heap 1,840,000 B (45.4 %; 20,000 records, FPI 0 B); Btree 1,533,884 B (37.8 %; 20,087 records, FPI 0 B); Transaction 680,000 B (16.8 %; 20,000 records, FPI 0 B)
- **W256 insert, by record** (4,053,884 B): Heap/INSERT 1,824,452 B (45.0 %; 19,831 records, FPI 0 B); Btree/INSERT_LEAF 1,274,496 B (31.4 %; 19,914 records, FPI 0 B); Transaction/COMMIT 680,000 B (16.8 %; 20,000 records, FPI 0 B); Btree/SPLIT_R 248,904 B (6.1 %; 84 records, FPI 0 B); Heap/INSERT+INIT 15,548 B (0.4 %; 169 records, FPI 0 B); Btree/INSERT_UPPER 6,120 B (0.2 %; 85 records, FPI 0 B); Btree/SPLIT_L 4,152 B (0.1 %; 2 records, FPI 0 B); Btree/NEWROOT 212 B (0.0 %; 2 records, FPI 0 B)
- **W256 update, by rmgr** (3,442,514 B): Heap 1,546,054 B (44.9 %; 21,341 records, FPI 0 B); Heap2 1,130,602 B (32.8 %; 19,525 records, FPI 0 B); Transaction 680,000 B (19.8 %; 20,000 records, FPI 0 B); Btree 85,824 B (2.5 %; 1,341 records, FPI 0 B); CLOG 34 B (0.0 %; 1 records, FPI 0 B)
- **W256 update, by record** (3,442,514 B): Heap/HOT_UPDATE 1,324,789 B (38.5 %; 18,659 records, FPI 0 B); Heap2/PRUNE_ON_ACCESS 1,130,602 B (32.8 %; 19,525 records, FPI 0 B); Transaction/COMMIT 680,000 B (19.8 %; 20,000 records, FPI 0 B); Heap/UPDATE 147,519 B (4.3 %; 1,329 records, FPI 0 B); Btree/INSERT_LEAF 85,824 B (2.5 %; 1,341 records, FPI 0 B); Heap/LOCK 72,414 B (2.1 %; 1,341 records, FPI 0 B); Heap/UPDATE+INIT 1,332 B (0.0 %; 12 records, FPI 0 B); CLOG/ZEROPAGE 34 B (0.0 %; 1 records, FPI 0 B)
- **SP insert, by rmgr** (3,941,877 B): Heap 2,830,000 B (71.8 %; 10,000 records, FPI 0 B); Btree 763,636 B (19.4 %; 10,043 records, FPI 0 B); Transaction 340,000 B (8.6 %; 10,000 records, FPI 0 B); XLOG 8,241 B (0.2 %; 1 records, FPI 8,192 B)
- **SP insert, by record** (3,941,877 B): Heap/INSERT 2,738,025 B (69.5 %; 9,675 records, FPI 0 B); Btree/INSERT_LEAF 637,312 B (16.2 %; 9,958 records, FPI 0 B); Transaction/COMMIT 340,000 B (8.6 %; 10,000 records, FPI 0 B); Btree/SPLIT_R 122,392 B (3.1 %; 41 records, FPI 0 B); Heap/INSERT+INIT 91,975 B (2.3 %; 325 records, FPI 0 B); XLOG/FPI_FOR_HINT 8,241 B (0.2 %; 1 records, FPI 8,192 B); Btree/INSERT_UPPER 2,952 B (0.1 %; 41 records, FPI 0 B); Btree/SPLIT_L 768 B (0.0 %; 1 records, FPI 0 B); Btree/NEWROOT 212 B (0.0 %; 2 records, FPI 0 B)
- **SP update, by rmgr** (1,831,251 B): Heap 894,395 B (48.8 %; 10,647 records, FPI 0 B); Heap2 555,448 B (30.3 %; 9,595 records, FPI 0 B); Transaction 340,000 B (18.6 %; 10,000 records, FPI 0 B); Btree 41,408 B (2.3 %; 647 records, FPI 0 B)
- **SP update, by record** (1,831,251 B): Heap/HOT_UPDATE 664,063 B (36.3 %; 9,353 records, FPI 0 B); Heap2/PRUNE_ON_ACCESS 555,448 B (30.3 %; 9,595 records, FPI 0 B); Transaction/COMMIT 340,000 B (18.6 %; 10,000 records, FPI 0 B); Heap/UPDATE 188,146 B (10.3 %; 623 records, FPI 0 B); Btree/INSERT_LEAF 41,408 B (2.3 %; 647 records, FPI 0 B); Heap/LOCK 34,938 B (1.9 %; 647 records, FPI 0 B); Heap/UPDATE+INIT 7,248 B (0.4 %; 24 records, FPI 0 B)
- **SP update_spilled, by rmgr** (3,638,873 B): Heap 2,685,041 B (73.8 %; 10,059 records, FPI 0 B); Heap2 610,056 B (16.8 %; 9,895 records, FPI 0 B); Transaction 340,000 B (9.3 %; 10,000 records, FPI 0 B); Btree 3,776 B (0.1 %; 59 records, FPI 0 B)
- **SP update_spilled, by record** (3,638,873 B): Heap/HOT_UPDATE 2,664,037 B (73.2 %; 9,941 records, FPI 0 B); Heap2/PRUNE_ON_ACCESS 610,056 B (16.8 %; 9,895 records, FPI 0 B); Transaction/COMMIT 340,000 B (9.3 %; 10,000 records, FPI 0 B); Heap/UPDATE 16,610 B (0.5 %; 55 records, FPI 0 B); Btree/INSERT_LEAF 3,776 B (0.1 %; 59 records, FPI 0 B); Heap/LOCK 3,186 B (0.1 %; 59 records, FPI 0 B); Heap/UPDATE+INIT 1,208 B (0.0 %; 4 records, FPI 0 B)

- **Scenario 5, by record**: PostgreSQL's row records are `Heap/INSERT`
  146 B each, `Heap/HOT_UPDATE` 81 B each, `Heap/UPDATE` 178 B each and
  `Btree/INSERT_LEAF` 64 B each; it has no record of the old row. KDS's are
  `BTREE_INSERT` 150 B, `HEAP_OVERWRITE` 146 B and `UNDO_WRITE{overwrite}`
  170 B each: an insert's row record is about the same size on both, and a
  HOT update (86 % of PostgreSQL's) is 81 B against 316.
- **Splits**: `Btree/SPLIT_R` is 3.0 % of PostgreSQL's log (2,074 records,
  3,287 B each); `BTREE_SPLIT` is 37.1 to 38.5 % of KDS's (23,073 B each at
  one core, `group`).
- **Page images**: 5 in PostgreSQL's window (`XLOG/FPI_FOR_HINT`; no
  checkpoint fell inside 20 s); 9,808 in KDS's one-core window (7.8 % of its
  log), whose checkpoint cadence re-arms them.
- **The width cells**: PostgreSQL's update logs 172 B a row at every width
  (its varchar is variable-length); KDS's 307 to 794 B, with V1 240 to 266
  B.
- Estimate: with V1 and FY's packed split together, scenario 5's log a
  commit record would be about 6,200 B at one core, 1.9 times PostgreSQL's
  (basis: 11,507 B less V1's 19.8 % less the 26.7 % FY-S0 measured for the
  packed split on the same cell, each of the verbatim log; the two act on
  different records; confidence: medium - no run carries both).

## V3, V4 and V5 on paper (GA-Q3 (a): built by no stage)

- **V3, the before-image as the cells that changed.** What it would take:
  the carried bytes of the before-image, 3.6 to 3.7 % of scenario 5's log
  after V1 (28 B an update). What it needs: an undo record that is a delta,
  so a version walk rebuilds an old version by laying deltas over a newer
  one on every reader's path (`txn.md` §3.7), a rollback that composes
  them, and a new persisted undo-page format (`txn.md` §3.3). Not proposed:
  the gain is under V2's and the obligation is on the read path.
- **V4, the undo append not logged.** What it would take: part E whole,
  17.3 to 17.7 % of scenario 5's log today and 12.3 to 12.7 % after V1
  (the largest part left). What it needs: redo writing the undo page from
  the data page's prior tuple, in log order, with the undo allocator's
  offsets reproduced; a data page healed from an image no longer holds the
  prior tuple, so the image or the row record must carry it; analysis's
  undo head read from the row record. Not proposed here; it is the next
  order's candidate if the log is to shrink further.
- **V5, the spill's pair as one record.** Part F is 6.0 to 6.2 % of
  scenario 5's log; one envelope for two saves at most 48 B of the pair's
  144 B there, about 2 % of the log, and V1 already takes 0.7 to 0.8 points from
  the pair's undo half. Under GA-Q2's tenth by any reading; not proposed.

## GA-Q1 and GA-Q2, read

**GA-Q1 confirmed as (a)**: the fixed-length row's cost in the log is parts
A to F together. Read as (c), the padding alone, it is 3.4 to 3.5 % of
scenario 5's log; as (b), the var-heap's records alone, 6.0 to 6.2 %.

**GA-Q2 met by V1**: the whole log a row is 19.8 % smaller in scenario 5 at
`group` at one core and 19.1 % at four (10 % asked). By GA-Q0 (b), S1 and S2
are opened for V1. V2 is not (above).

## Waits (last run)

Every run is its cell's only run, so each collected its waits over its
window: `sys.ash` at 10 Hz (the samples after the window's first snapshot),
`sys.wait_stats`' deltas. The sampler shows no ON_CPU (CPU reads as
`cpu.on_cpu` in the runnable state) and never samples `idle.client`.
`sys.lock_waits`, the `late` count and `sys.meta`'s `ash_*` counts were not
read.

At one core under `strict` a commit's sync runs on the statement's own stack:
the sampler reads those cells as 100 % `cpu.on_cpu` while `sys.wait_stats`
records 2.4 to 8.2 s of `commit.wal_flush` over the same windows. The two are
not in conflict; the sampler does not see that sync, and the `sys.wait_stats`
figure is the one to read for it.

- **S5_1, group**: 1265 samples at 10 Hz - `cpu.on_cpu` 59.5 %, `app.lock_wait` 26.6 %, `commit.wal_flush` 13.4 %, `sysio.wal_write` 0.4 %, `sysio.checkpoint` 0.1 %. `sys.wait_stats` over the window: `app.lock_wait` 19,837 waits, 34,647,527 us, `sched.run_queue` 1,121,114 waits, 19,477,474 us, `commit.wal_flush` 35,764 waits, 18,043,561 us, `sysio.wal_write` 104 waits, 259,793 us.
- **S5_1, strict**: 1196 samples at 10 Hz - `cpu.on_cpu` 66.6 %, `app.lock_wait` 32.7 %, `sysio.checkpoint` 0.7 %, `sysio.wal_write` 0.1 %. `sys.wait_stats` over the window: `app.lock_wait` 14,302 waits, 40,343,288 us, `sched.run_queue` 762,642 waits, 25,006,585 us, `commit.wal_flush` 24,232 waits, 10,696,626 us, `sysio.wal_write` 82 waits, 627,950 us.
- **S5_4, group**: 1351 samples at 10 Hz - `commit.wal_flush` 86.4 %, `cpu.on_cpu` 7.0 %, `app.lock_wait` 5.3 %, `sysio.wal_write` 0.9 %, `sysio.checkpoint` 0.4 %. By core: core 0 `commit.wal_flush` 81.8 %, `cpu.on_cpu` 11.7 %, `app.lock_wait` 4.3 %; core 1 `commit.wal_flush` 87.7 %, `cpu.on_cpu` 5.8 %, `app.lock_wait` 5.6 %; core 2 `commit.wal_flush` 88.0 %, `cpu.on_cpu` 5.5 %, `app.lock_wait` 5.2 %; core 3 `commit.wal_flush` 87.7 %, `app.lock_wait` 5.9 %, `cpu.on_cpu` 5.3 %. `sys.wait_stats` over the window: `commit.wal_flush` 49,929 waits, 111,309,274 us, `idle.background` 56 waits, 96,328,831 us, `app.lock_wait` 16,599 waits, 7,725,833 us, `sysio.wal_write` 216 waits, 1,451,043 us.
- **S5_4, strict**: 1353 samples at 10 Hz - `commit.wal_flush` 45.2 %, `app.lock_wait` 36.1 %, `cpu.on_cpu` 9.1 %, `commit.ceiling_wait` 8.5 %, `sysio.wal_write` 0.8 %. By core: core 0 `commit.wal_flush` 41.1 %, `app.lock_wait` 33.4 %, `cpu.on_cpu` 14.3 %; core 1 `commit.wal_flush` 46.3 %, `app.lock_wait` 37.8 %, `commit.ceiling_wait` 7.4 %; core 2 `commit.wal_flush` 48.5 %, `app.lock_wait` 34.8 %, `commit.ceiling_wait` 9.4 %; core 3 `commit.wal_flush` 44.4 %, `app.lock_wait` 38.0 %, `cpu.on_cpu` 8.7 %. `sys.wait_stats` over the window: `idle.background` 78 waits, 91,298,164 us, `commit.wal_flush` 42,986 waits, 61,473,884 us, `app.lock_wait` 29,280 waits, 49,093,990 us, `commit.ceiling_wait` 28,282 waits, 12,771,652 us.
- **W16 insert, group**: 267 samples at 10 Hz - `commit.wal_flush` 97.4 %, `cpu.on_cpu` 2.2 %, `sysio.wal_write` 0.4 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 26,426,722 us, `sysio.wal_write` 41 waits, 49,996 us, `sched.run_queue` 20,011 waits, 24,316 us, `sysio.checkpoint` 8 waits, 13,578 us.
- **W16 update, group**: 110 samples at 10 Hz - `commit.wal_flush` 94.5 %, `cpu.on_cpu` 4.5 %, `sysio.wal_write` 0.9 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 10,981,256 us, `sysio.wal_write` 39 waits, 28,299 us, `sched.run_queue` 20,012 waits, 23,634 us, `sysio.checkpoint` 9 waits, 4,214 us.
- **W16 insert, strict**: 172 samples at 10 Hz - `cpu.on_cpu` 100.0 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 5,979,483 us, `sched.run_queue` 20,011 waits, 5,673,528 us, `sysio.checkpoint` 8 waits, 3,886 us, `sysio.wal_write` 1 waits, 396 us.
- **W16 update, strict**: 185 samples at 10 Hz - `cpu.on_cpu` 100.0 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 6,435,525 us, `sched.run_queue` 20,011 waits, 5,962,898 us, `sysio.checkpoint` 8 waits, 4,727 us, `sysio.wal_write` 1 waits, 412 us.
- **W64 insert, group**: 115 samples at 10 Hz - `commit.wal_flush` 93.9 %, `cpu.on_cpu` 6.1 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 10,855,320 us, `sched.run_queue` 20,004 waits, 22,545 us.
- **W64 update, group**: 126 samples at 10 Hz - `commit.wal_flush` 99.2 %, `sysio.wal_write` 0.8 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 11,911,057 us, `sysio.wal_write` 9 waits, 30,181 us, `sched.run_queue` 20,015 waits, 23,073 us, `sysio.checkpoint` 12 waits, 6,685 us.
- **W64 insert, strict**: 184 samples at 10 Hz - `cpu.on_cpu` 100.0 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 6,241,125 us, `sched.run_queue` 20,013 waits, 6,073,368 us, `sysio.checkpoint` 10 waits, 18,568 us, `sysio.wal_write` 1 waits, 13,059 us.
- **W64 update, strict**: 170 samples at 10 Hz - `cpu.on_cpu` 99.4 %, `sysio.checkpoint` 0.6 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 5,980,844 us, `sched.run_queue` 20,014 waits, 5,340,480 us, `sysio.checkpoint` 11 waits, 27,166 us, `sysio.wal_write` 1 waits, 424 us.
- **W256 insert, group**: 143 samples at 10 Hz - `commit.wal_flush` 93.7 %, `cpu.on_cpu` 6.3 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 13,434,701 us, `sched.run_queue` 20,004 waits, 23,102 us.
- **W256 update, group**: 140 samples at 10 Hz - `commit.wal_flush` 97.1 %, `cpu.on_cpu` 2.1 %, `sysio.wal_write` 0.7 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 12,918,604 us, `sysio.wal_write` 26 waits, 33,151 us, `sched.run_queue` 20,026 waits, 31,818 us, `sysio.checkpoint` 23 waits, 16,391 us.
- **W256 insert, strict**: 178 samples at 10 Hz - `cpu.on_cpu` 100.0 %. `sys.wait_stats` over the window: `commit.wal_flush` 20,000 waits, 6,410,256 us, `sched.run_queue` 20,024 waits, 6,366,842 us, `sysio.checkpoint` 21 waits, 42,350 us, `sysio.wal_write` 1 waits, 423 us.
- **W256 update, strict**: 197 samples at 10 Hz - `cpu.on_cpu` 99.5 %, `sysio.checkpoint` 0.5 %. `sys.wait_stats` over the window: `sched.run_queue` 20,022 waits, 6,979,032 us, `commit.wal_flush` 20,000 waits, 6,449,233 us, `sysio.checkpoint` 19 waits, 26,445 us, `sysio.wal_write` 1 waits, 392 us.
- **SP insert, group**: 60 samples at 10 Hz - `commit.wal_flush` 93.3 %, `cpu.on_cpu` 6.7 %. `sys.wait_stats` over the window: `commit.wal_flush` 10,000 waits, 5,302,589 us, `sched.run_queue` 10,004 waits, 15,599 us.
- **SP update, group**: 62 samples at 10 Hz - `commit.wal_flush` 95.2 %, `cpu.on_cpu` 4.8 %. `sys.wait_stats` over the window: `commit.wal_flush` 10,000 waits, 5,794,427 us, `sched.run_queue` 10,004 waits, 10,649 us.
- **SP update_spilled, group**: 54 samples at 10 Hz - `commit.wal_flush` 94.4 %, `cpu.on_cpu` 5.6 %. `sys.wait_stats` over the window: `commit.wal_flush` 10,000 waits, 5,367,913 us, `sched.run_queue` 10,004 waits, 10,631 us.
- **SP insert, strict**: 97 samples at 10 Hz - `cpu.on_cpu` 100.0 %. `sys.wait_stats` over the window: `commit.wal_flush` 10,000 waits, 3,926,643 us, `sched.run_queue` 10,004 waits, 3,012,604 us.
- **SP update, strict**: 237 samples at 10 Hz - `cpu.on_cpu` 100.0 %. `sys.wait_stats` over the window: `commit.wal_flush` 10,000 waits, 8,217,286 us, `sched.run_queue` 10,018 waits, 7,967,605 us, `sysio.checkpoint` 16 waits, 117,142 us, `sysio.wal_write` 2 waits, 15,198 us.
- **SP update_spilled, strict**: 72 samples at 10 Hz - `cpu.on_cpu` 100.0 %. `sys.wait_stats` over the window: `commit.wal_flush` 10,000 waits, 2,441,013 us, `sched.run_queue` 10,013 waits, 2,285,903 us, `sysio.checkpoint` 10 waits, 11,229 us, `sysio.wal_write` 1 waits, 1,859 us.

Scenario 5's time at `group` is `cpu.on_cpu` and `app.lock_wait` at one core
(59.5 % and 26.6 % of samples) and `commit.wal_flush` at four (86.4 %); the
counted loads at `group` are `commit.wal_flush` (93 to 99 %).

## Host load at each cell's start

- S5_1 spike group: loadavg 1.88 2.21 2.22, 0 build or test processes
- S5_1 spike strict: loadavg 1.66 2.13 2.19, 0 build or test processes
- S5_4 spike group: loadavg 1.73 2.10 2.18, 0 build or test processes
- S5_4 spike strict: loadavg 2.55 2.27 2.23, 0 build or test processes
- W16 spike group: loadavg 3.27 2.44 2.29, 0 build or test processes
- W16 spike strict: loadavg 2.77 2.37 2.27, 0 build or test processes
- W64 spike group: loadavg 2.50 2.32 2.25, 0 build or test processes
- W64 spike strict: loadavg 2.35 2.30 2.24, 0 build or test processes
- W256 spike group: loadavg 2.21 2.27 2.24, 0 build or test processes
- W256 spike strict: loadavg 2.03 2.23 2.22, 0 build or test processes
- SP spike group: loadavg 1.80 2.17 2.20, 0 build or test processes
- SP spike strict: loadavg 1.73 2.15 2.19, 0 build or test processes
- S5 pg18 default: loadavg 1.57 2.09 2.17, 0 build or test processes
- W16 pg18 default: loadavg 1.41 1.98 2.13, 0 build or test processes
- W64 pg18 default: loadavg 1.35 1.95 2.12, 0 build or test processes
- W256 pg18 default: loadavg 1.27 1.90 2.10, 0 build or test processes
- SP pg18 default: loadavg 1.39 1.90 2.10, 0 build or test processes
