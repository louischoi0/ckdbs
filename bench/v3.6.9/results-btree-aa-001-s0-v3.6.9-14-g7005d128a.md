# BTREE-AA-001-S0 - scenario 5's splits by shape and role, and what B1 would have logged

[measured] Measured 2026-12-04 04:48:41-04:49:59 UTC on `wf-btree-aa-001`
at `7005d128a` (`v3.6.9-14-g7005d128a`, the order's opening commit), work
order
`instructions/v3.6.0/workorder-btree-aa-001-split-logged-as-what-it-changed.md`
§6 S0. **Method `DEV-ASIS`** (CLA's proposal, adopted under auto gate; the method is the operator's to revisit, R9; runner run
1796358793697): the question is a split record's bytes, which no device
setting moves. The waits below depend on the device and are read on this
host alone. No figure here is compared with a figure of another method.

**In one line**: **H1 is refuted.** In scenario 5 at one core and four,
append splits carry 1.8 to 2.6 % of the split bytes and leaf divisions
87.9 to 89.5 %. B1 would cut an append split's record to 0.040 to 0.057 of
B0's (H2 holds), but that saves only 0.36 to 0.55 % of the whole log,
against Q2's 5 % bar. The ascending-insert cell `AI` would save 11.74 %,
but `AI` is not scenario 5.

## Stamp

| | |
|---|---|
| Method | `DEV-ASIS` (log and data file on xfs, `/dev/mapper/fedora-root`, the host's NVMe) |
| Version | `v3.6.9-14-g7005d128a`, plus S0's spike `archive/btree-aa-001-s0-v3.6.9-14-g7005d128a/spike.patch` (sha256 `164d4ca436e6e8f2...`), never landed |
| Binary | `build-release` (`CMAKE_BUILD_TYPE=Release`, built with the host's default g++; clang 21 with libstdc++ 16 refuses `src/exec/index_purge_driver.cpp:26` on this host), copied to `~/bench-runs/btree-aa-001/bin/kds_server-baa-s0`, sha256 `806650d049dfa527...`. Not pinned to CPUs: pinning moves time, not bytes |
| Client | `eqbench` copied from WAL-AD-001-S0's copy (`cda601dd8c6d539d...`, IO-AA-001-S5's build); `tools/eqbench` has not changed since |
| Driver | `tools/btree_aa_001_s0.py` over FY-S0's `load_cell` and server helpers (`tools/fy_s0.py`); tables from `tools/btree_aa_001_s0_report.py` |
| Cells | `S5_1`, `S5_4`: eqbench scenario 5, seed 5, `terminals=8`, `alone=50`, `warmup=5`, a 20 s mix, at 1 and 4 cores. `AI`, `RI`: FY-S0's 4-client named-key ascending and random insert, 15 s, 1 core. All cells: `durability = group`, `buffer_pool_frames = 65536`, `checkpoint_interval_ms` 5,000 (the default), `ash_interval_ms = 100`, a fresh volume for each run |
| Design | One run a cell. The spike counts bytes and changes no record, so there is no arm to interleave. Each run is its cell's last and collects its waits through ASH |
| Runs | **Two passes.** The first (04:38:54-04:40:16, `runs-before-review.jsonl.gz`) ran the spike as first written. The review found that its `index` class also held a heap's page growth, and that its "imaged twice" count could not tell a pure duplicate from a heal base. The spike was corrected (§ "What the spike counts") and the cells re-run. **Every figure below is the second pass's.** Between the passes the scenario 5 shares moved by 0.4 points at most |
| Lock | `mlock measure`, no wait. Four release builds under `mlock build` (about 2 min together), a 15 s `AI` smoke (`smoke.jsonl.gz`), two 80 s passes: about 10 min of the stage's 25 |
| Cut | `strict`, under the stage's 25 minutes: the split bytes do not depend on durability, and Q1 (a) names `group` |
| Host | 1-min load average 1.56 and 1.80 at the scenario 5 runs' starts, on 24 CPUs |
| Archive | `archive/btree-aa-001-s0-v3.6.9-14-g7005d128a/`: `runs.jsonl.gz` (each run's window deltas, end state, relation views, ASH, waits), `runs-before-review.jsonl.gz`, `smoke.jsonl.gz`, `spike.patch` |

## What the spike counts `[design]`

These are hooks only; no record changes. While `BtreeInsert` runs,
`btree.cpp` builds a thread-local context for the split: its shape (append,
division, compaction), the new and old leaf, and each ancestor's act. An
ancestor either absorbed the separator, or was a full root that took the
right-split and only its grown-over mark, or was created by a right-split
or a divide, or divided, or is the new root. The context is parked under
the split's first changed page, which is the record's envelope page.
`LogBtreeSplit` takes it back when the record is appended.

A record with no parked context is classed by its envelope page's type: a
heap's page growth (`kHeapData`: `heap_store.cpp:323-325` logs a new heap
page and the page linking to it as one split record) or a secondary index's
split (`index_tree.cpp`).

For each record the spike counts:

- its bytes, header included, by shape;
- each page's packed bytes by role, with the same packer the record uses;
- for an append split, B1's size:
  - created pages as their packed images;
  - the old leaf as a 16-byte link part (new and prior `next_page_id`, Q3 (a));
  - an absorbing ancestor as a 32-byte separator part (key, child, slot, flags, the separator below, Q3 (a));
  - a marked root as a 16-byte part;
  - the anchor as its image;
  - each size above including its part's 8-byte header (an image part is its packed bytes plus the header), an 8-byte fixed part, and R6 applied (a B1 that is not shorter counts as B0);
- each held page whose write-fetch image (`WalManager::LogPageImage`) has an
  LSN above the newest `CHECKPOINT_BEGIN`. Of those, the **pure** ones are
  the pages whose `page_lsn` in the split's image still equals that fetch
  image's LSN: no record was stamped on the page between the two images.

The counters are process-wide and appear in `SHOW META` as `baa_*`, and by
owning relation as `baao_<oid>_*`. Every figure is the mix window's delta,
except the by-relation table, which covers the whole process (load
included).

## 1. Split bytes by shape, against the whole log

| cell | commits | whole log B | B / commit | split recs | split B | split B / commit | append recs / B (% of split B) | division | compaction | index | heap growth |
|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | 43,464 | 240,119,272 | 5,525 | 7,699 | 53,256,176 | 1,225 | 180 / 1,366,384 (**2.6 %**) | 6,405 / 46,816,296 (**87.9 %**) | 463 / 1,373,128 (2.6 %) | 144 / 1,808,672 (3.4 %) | 507 / 1,891,696 (3.6 %) |
| S5_4 | 93,327 | 533,781,768 | 5,719 | 16,083 | 114,784,664 | 1,230 | 386 / 2,052,272 (**1.8 %**) | 13,681 / 102,721,392 (**89.5 %**) | 1,022 / 3,073,560 (2.7 %) | 330 / 4,340,104 (3.8 %) | 664 / 2,597,336 (2.3 %) |
| AI | 195,021 | 53,186,000 | 273 | 1,186 | 6,626,568 | 34 | 1,176 / 6,570,320 (99.2 %) | 10 / 56,248 (0.8 %) | - | - | - |
| RI | 194,281 | 55,326,560 | 285 | 1,647 | 13,829,240 | 71 | 9 / 73,544 (0.5 %) | 1,638 / 13,755,696 (99.5 %) | - | - | - |

The split bytes per commit (1,225 and 1,230 B) and the whole log per commit
(5,525 and 5,719 B) match GA's close: the first inside its 1,204 to
1,231 B, the second within 2 % of its 5,626 to 5,976 B
(`bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md`, which the order
quotes). The spike therefore attributes the volume the order was written
against. `AI` and `RI` committed 1.9 and 1.7 times the first pass's rows
in the same 15 s at the same bytes per row (270 and 280 B in the first
pass). The device's state differs between the passes under `DEV-ASIS`.

## 2. B1 against B0, append splits (H2), and the saving on the whole log (Q2)

| cell | appends | B0 B | B1 B (R6) | B1 / B0 | B1 not shorter | appends with no image but the new leaf | saving / whole log | saving B / commit |
|---|---|---|---|---|---|---|---|---|
| S5_1 | 180 | 1,366,384 | 54,160 | 0.040 | 0 | 180 | **0.55 %** | 30 |
| S5_4 | 386 | 2,052,272 | 116,368 | 0.057 | 0 | 385 | **0.36 %** | 21 |
| AI | 1,176 | 6,570,320 | 326,776 | 0.050 | 0 | 1,174 | 11.74 % | 32 |
| RI | 9 | 73,544 | 2,520 | 0.034 | 0 | 9 | 0.13 % | 0 |

## 3. Page roles: pages × mean packed bytes, by shape

| cell | shape | new leaf | old leaf | parent (absorbed) | new internal | divided internal | new root | anchor | unparked page | internal divides | root growths |
|---|---|---|---|---|---|---|---|---|---|---|---|
| S5_1 | append | 180 × 201 | 180 × 3,021 | 180 × 4,294 | - | - | - | - | - | 0 | 0 |
| S5_1 | division | 6,405 × 1,594 | 6,405 × 1,606 | 6,405 × 4,025 | 11 × 3,028 | 11 × 3,028 | - | - | - | 11 | 0 |
| S5_1 | compaction | - | 463 × 2,914 | - | - | - | - | - | - | 0 | 0 |
| S5_1 | index | - | - | - | - | - | - | - | 432 × 4,162 | - | - |
| S5_1 | heap growth | - | - | - | - | - | - | - | 1,014 × 1,835 | - | - |
| S5_4 | append | 386 × 202 | 386 × 3,053 | 386 × 1,987 | 1 × 148 | - | - | - | - | 0 | 0 |
| S5_4 | division | 13,681 × 1,600 | 13,681 × 1,619 | 13,680 × 4,202 | 30 × 3,017 | 30 × 3,017 | 1 × 157 | 1 × 156 | - | 30 | 1 |
| S5_4 | compaction | - | 1,022 × 2,956 | - | - | - | - | - | - | 0 | 0 |

(`AI`, `RI`, and the four-core `index` and `heap growth` rows are in
`runs.jsonl.gz`. `AI`'s appends pack to: new leaf 176 B, old leaf
3,435 B, parent 1,898 B.)

**Scenario 5's divisions cut at the median.** The new leaf and the old
leaf pack to the same mean (1,594 against 1,606 B; 1,600 against 1,619 B).
`btree.cpp:932-945` cuts at the median whenever the leaf has a right
sibling, so these are divisions of mid-chain leaves. The parent is the
largest page of a division (4,025 and 4,202 B packed).

## 4. Held pages that also paid a write-fetch image in the same checkpoint interval

| cell | shape | held pages imaged twice | their fetch images, B | of the whole log | pure (nothing stamped between) | pure B | pure of the whole log |
|---|---|---|---|---|---|---|---|
| S5_1 | division | 5,808 | 21,780,864 | 9.07 % | 72 | 253,488 | **0.11 %** |
| S5_1 | all others | 746 | 2,498,912 | 1.04 % | 12 | 35,480 | 0.01 % |
| S5_4 | division | 9,878 | 38,883,920 | 7.28 % | 123 | 503,992 | **0.09 %** |
| S5_4 | all others | 1,007 | 2,938,448 | 0.55 % | 20 | 60,920 | 0.01 % |
| AI | append | 679 | 995,336 | 1.87 % | 3 | 5,376 | 0.01 % |
| RI | division | 1,702 | 6,924,920 | 12.52 % | 6 | 25,152 | 0.05 % |

A held page imaged twice in one interval is not a removable image. Almost
every such page (98 to 99 % in scenario 5) carries records stamped between
its write-fetch image and the split. Until the split's own image exists,
the fetch image is the base those records heal from. Only the pure ones,
0.11 to 0.12 % of scenario 5's whole log, are a duplicate the split's
image makes redundant. The first pass, which could not separate the two,
read 8.5 to 10.1 % "imaged twice"; that figure is not a saving. The
reference is the newest `CHECKPOINT_BEGIN` of the instance's one checkpoint
run at a time (`wal.md` §11). A run that begins after a page's fetch image
but before its copy hides that image from the count, so the count is a
lower bound.

## 5. By relation (the whole process, load included)

| cell | relation | shape | records | bytes | B1 bytes for its appends |
|---|---|---|---|---|---|
| S5_1 | `s5_order_lines` | division | 5,845 | 43,424,296 | |
| S5_1 | `s5_order_lines` | append | 3,337 | 20,907,176 | 1,015,696 |
| S5_1 | `s5_orders` | division | 414 | 2,722,312 | |
| S5_1 | `s5_new_orders` | division | 221 | 1,087,928 | |
| S5_1 | secondary indexes | index | 349 | 3,490,696 | |
| S5_1 | `s5_history` (the one heap) | heap growth | 729 | 2,701,888 | |
| S5_1 | `s5_customers`, `s5_items`, `s5_stock`, `s5_orders`, `s5_new_orders` | append | 1,101 | 5,540,944 | 347,024 |
| S5_1 | `s5_orders`, `s5_order_lines`, `s5_new_orders` | compaction | 463 | 1,373,128 | |
| S5_4 | `s5_order_lines` | division | 12,444 | 94,651,704 | |
| S5_4 | `s5_order_lines` | append | 3,517 | 21,413,248 | 1,070,576 |
| S5_4 | `s5_orders` | division | 876 | 5,906,600 | |
| S5_4 | `s5_new_orders` | division | 463 | 2,756,152 | |
| S5_4 | secondary indexes | index | 535 | 6,022,312 | |
| S5_4 | `s5_history` | heap growth | 893 | 3,432,160 | |

Every row is in `runs.jsonl.gz` (`end`, `baao_<oid>_*`; the oid's name
from `rel.tables`). An unparked record's owner reads 0, and `s5_history`
is scenario 5's only heap (`s5_orderentry.rs:19`). **The appends are the
load's**: over the whole process `s5_order_lines` took 3,337 appends, but
the mix window held 180 appends across all relations, while
`s5_order_lines` divided 5,845 and 12,444 times over the process (the
window's divisions across all relations, 6,405 and 13,681, are all but 75
and 102 of the process's).

## 6. Throughput and waits

eqbench's five consistency checks passed in both scenario 5 runs, with
`eq_rc = 0` and no errors. Top waits in each window (`sys.wait_stats`,
ASH-backed; each run is its cell's last; the top four, two for `AI` and
`RI`, with `idle.background` - 53 / 89,970.7 ms at `S5_4` - left out):

- `S5_1`: `app.lock_wait` 22,716 / 38,603.1 ms; `sched.run_queue` 1,256,352 / 20,657.1 ms; `commit.wal_flush` 40,021 / 7,158.8 ms; `sysio.checkpoint` 319 / 51.2 ms; ASH samples 1,236.
- `S5_4`: `commit.wal_flush` 88,932 / 76,720.2 ms; `app.lock_wait` 29,890 / 14,133.1 ms; `sched.run_queue` 2,687,472 / 2,129.5 ms; `sysio.wal_write` 237 / 1,278.4 ms; ASH samples 1,157.
- `AI`: `commit.wal_flush` 195,021 / 27,296.4 ms; `sched.run_queue` 195,054 / 2,272.6 ms; ASH samples 593.
- `RI`: `commit.wal_flush` 194,281 / 27,341.2 ms; `sched.run_queue` 194,332 / 2,301.3 ms; ASH samples 599.

The spike re-packs every image of a split under its holds and takes a
mutex at every write-fetch image. The waits and throughput are therefore
the spike build's, and none of them judges a candidate here.

## 7. Insight

Scenario 5's split volume is divisions of mid-chain leaves cut at the
median, not appends. Each division images a parent of about 4 KB packed and
two half-full leaves. A median cut leaves both halves half full, so the
next insert near the same key divides again sooner than an append would.
B1 is real per record (0.04 to 0.06 of B0), but it reaches only the load's
ascending inserts. In this workload a format event would buy 0.4 to 0.6 %
of the whole log. Removing the write-fetch image of a page the same split
images again buys about 0.1 %, because nearly every such page has records
between the two images that heal from the first.
