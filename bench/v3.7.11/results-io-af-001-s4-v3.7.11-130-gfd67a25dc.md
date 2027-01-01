# IO-AF-001-S4 - the close: one window for every shape read, and what a default of 16 pages costs

**H5 stands: no width of 4, 8, 16 and 32 pages beats 16, nor 32, by 15 % in the median and in each round's direction, on a figure that decides, in nine cold shapes.** With 16 pages
(`sweep`, before the engine's last change, a btree) 64 scattered rows by an index read 3.4 to 4.1 times faster at p50 than with the window off, a list of 64 keys 3.8 to 4.8 times, an `UPDATE` of 64
rows 2.9 to 3.3, and the sessions beside them wait 2.5 to 4.5 times less at p99. **`read_ahead_pages` is 16 by default.** With every page in the pool no cost
is shown at 32 pages over twelve rounds, on the build before the last change. **Two overhead runs were red, and the engine was changed**: the third, on the changed engine, is green on C01
and C02. `twin` finds that engine level with the one before it, cold. H6 stands at 32 pages, the one width it was read at.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md`, S4: H4, H5, H6, Q5, the overhead |
| `A`, and `A2` the same file; `o` in the rig | the opening: `origin/dev` at `006810a8a` with this milestone's engine taken out (`s2-engine.diff` reversed), so VHEAP-AA-001 is on both sides; `server-A` `dc581b5a8034cf21...` |
| `server-B` | `dc9d4637e` (`v3.7.11-123-gdc9d4637e`), S3 as landed, default 0; `bcefa2534ede8ca2...`. `sweep`, `warm`, `pool`, `pool2` |
| `server-B16` | the same with a default of 16; `23c9fda7eef2ec49...`. `oltpc-1`, `oltpc-2`, `twin` |
| `server-W` | the first form of the change, before its review; `fbd4870d5136b384...`. `stat1` alone |
| `server-W2` | **what lands**: the engine of `fd67a25dc` (`v3.7.11-130-gfd67a25dc`) on `wf-io-af-001`; `ea51c63190e98aab...`. `sweep2`, `stall`, `oltpc-3`, `twin` |
| Method | the rig's cells **`DEV-ASIS`**, the device's read latency stamped; `oltpc` **`DEV-TMPFS`**, the log on tmpfs and the data file on xfs over the NVMe. Both CLA's proposal, adopted under auto gate (runner run 1798793707112), not the operator's |
| Device | random 8 KiB `O_DIRECT` reads, p50 before and after each round: 80.8 to 85.8 µs (`sweep`), 78.6 to 89.8 (`warm`), 87.4 to 90.6 (`pool`, `pool2`), 89.1 to 90.2 (`sweep2`), 84.3 to 92.4 (`stall`), 88.9 to 91.2 (`twin`) |
| Host | the ukjin workstation. Rig: the server on CPU 1 (`cores = 1`), clients on 3 to 7. `oltpc`: the server on CPUs 0 to 3 (`cores = 4`). One-minute load at a run's start: 5.89 falling to 0.91 (`sweep`, a build having just ended), 0.52 to 1.03 (`warm`, `pool`, `pool2`), 4.73 falling to 2.19 (`sweep2`, the same), 2.19 (`stall`), 1.20 (`twin`) |
| Shape | the rig: S0's volume, 114,688 rows, 7 a page, pool 4,096 frames (57,344 in the cell `pool`), `durability = relaxed`. `oltpc`: the archive's driver, templates `mixed`, 10 s windows after 2 s of ramp-up |
| Window | 2027-01-01 (KST), ended: `sweep` 18:02, `warm` 18:07, `pool` 18:09, `pool2` 18:18, `oltpc-1` 18:46, `oltpc-2` 19:15, `stat1` 19:19, `sweep2` 19:31, `stall` 19:35, `oltpc-3` 19:55, `twin` 20:11. All under `mlock measure` |
| Replies | the rig: 1,144 slices, 0 errors, 0 wrong (counts of rows, as S3). **1,969 requests unsent**, all in `sweep2`'s off arm, 1,959 of them in its first round; 0 elsewhere. `oltpc`: 0 failed |
| Budget | **over**: about 110 minutes under the lock, an estimate, against the 80 of a close, the two red runs and the void ones the cause |
| Raw | `archive/io-af-001-s4/`: `rule.md`, each run's slices or JSON, `read.py` and `read.txt` (`sweep`, `warm`, `pool`, `pool2`), `read2.py` and `read2.txt` (`sweep2`, `stall`, the waits), `read3.py` and `read3.txt` (`twin`), `stat.py`, `oltpc.py`, `oltpc4.py`. The rig is `tools/io_af_s2_window.py` |

**Each rule was written before the run it governs; those after the first were written knowing the runs before them.** Three runs are void and nothing is read from them. In `void-sweep2` and
`void-stall` the rig's `off` wrote no key, so on a build whose default is 16 it was a window of 16; it now writes `read_ahead_pages = 0`. `void-twin` ran one arm of its two. An `oltpc-3` begun on `server-W` was
stopped in its first loads and is not kept.

## 1. H5: four widths, cold (`sweep`, `server-B`, four rounds)

Shapes are S2's and S3's: `s` scattered, `c` clustered along the tuple key, `in` a list of tuple keys, `up` an `UPDATE` by an index; `b` a btree, `h` a heap. The statement is
paced, two sessions beside it never miss. Medians in µs; in brackets off / arm, the lowest and highest round.

The statement's p50:

| shape | off | 4 | 8 | 16 | 32 |
|---|---|---|---|---|---|
| `b:s8` | 678 | 485 (1.28 to 1.46) | 447 (1.50 to 1.87) | 435 (1.41 to 1.57) | 408 (1.47 to 1.91) |
| `b:s64` | 3,394 | 1,460 (2.08 to 2.42) | 1,077 (3.12 to 3.72) | 850 (3.43 to 4.10) | 922 (3.18 to 4.24) |
| `b:s512` | 23,874 | 6,848 (3.41 to 3.53) | 4,319 (5.14 to 5.77) | 3,604 (6.45 to 6.71) | 3,675 (6.29 to 6.78) |
| `b:c64` | 1,128 | 917 (0.95 to 1.49) | 831 (0.97 to 1.67) | 846 (1.00 to 1.57) | 788 (1.02 to 1.64) |
| `b:c512` | 1,823 | 2,515 (0.70 to 0.84) | 2,011 (0.83 to 0.98) | 1,843 (0.94 to 1.04) | 2,039 (**0.85 to 0.98**) |
| `h:s64` | 5,761 | 2,214 (2.52 to 2.72) | 1,663 (3.34 to 3.63) | 1,250 (4.52 to 4.66) | 1,215 (4.65 to 5.12) |
| `b:in8` | 1,030 | 602 (1.35 to 2.26) | 440 (1.99 to 2.90) | 424 (2.14 to 3.07) | 384 (1.94 to 4.00) |
| `b:in64` | 4,319 | 2,391 (1.68 to 1.95) | 1,807 (2.28 to 2.50) | 1,020 (3.83 to 4.81) | 875 (4.26 to 5.20) |
| `b:up64` | 4,274 | 1,603 (2.52 to 2.90) | 1,356 (2.67 to 3.37) | 1,348 (2.93 to 3.32) | 1,360 (2.85 to 3.35) |

The neighbours' p99, from the due instant:

| shape | off | 4 | 8 | 16 | 32 |
|---|---|---|---|---|---|
| `b:s8` | 1,251 | 694 | 654 (0.20 to 2.11) | 687 (1.53 to 2.08) | 761 (1.48 to 2.31) |
| `b:s64` | 3,320 | 1,273 | 979 | 796 (3.36 to 4.49) | 910 (3.54 to 3.86) |
| `b:s512` | 14,462 | 3,722 | 2,635 | 2,204 (5.61 to 29.53) | 2,243 (5.52 to 26.06) |
| `b:c64` | 1,106 | 956 | 855 | 934 (0.88 to 1.55) | 753 (1.04 to 1.64) |
| `b:c512` | 888 | 999 | 894 | 676 (0.79 to 1.68) | 890 (0.62 to 1.19) |
| `h:s64` | 5,484 | 1,961 | 1,468 | 1,068 (4.97 to 5.32) | 1,056 (4.89 to 6.51) |
| `b:in8` | 585 | 599 | 558 | 606 (0.82 to 1.09) | 603 (0.96 to 1.14) |
| `b:in64` | 2,459 | 723 | 847 | 827 (2.52 to 3.75) | 664 (3.42 to 4.00) |
| `b:up64` | 4,325 | 1,555 | 1,441 | 1,360 (2.81 to 4.14) | 1,339 (2.95 to 4.07) |

- **H5 stands.** By `rule.md`, a width is beaten where another is 15 % better in the median and better in each round (the ratio of the two times at 1.15 or more), on the statement's p50, its p99 or the neighbours' p99. Nothing
  beats 32. Nothing that decides beats 16. 8 is beaten in four shapes (`b:in64`, `b:s512`, `b:s64`, `h:s64`) and 4 in all nine.
- **What is stated and does not decide**: the statement's p99 at 32 pages is 1.28 (`b:s64`) and 1.22 (`b:up64`) times better than at 16 in the median and in every round. A slice there holds 55
  statements, so that p99 is its slowest one; `rule.md` had set such a p99 aside before the run. Read without that clause, 16 would be beaten and 32 would not: H5 stands either way.
- **512 clustered rows are the one shape a window slows**: 4, 8 and 32 pages in every round, 16 not shown to. That is why the default is 16 and not 32.
- Where an eight-key list is read its neighbours gain nothing, as in S3.

## 2. H6: the parked sessions (`sweep`, off against 32, four rounds)

Their p99, µs, by round:

| beside | off | 32 |
|---|---|---|
| `b:s8` | 1,674, 1,459, 1,553, 1,429 | 790, 1,001, 1,195, 1,179 |
| `b:s64` | 3,606, 3,360, 3,422, 3,533 | 1,259, 868, 1,212, 1,423 |
| `b:c64` | 1,160, 1,139, 1,369, 1,294 | 1,060, 1,133, 1,578, 1,267 |
| `h:s64` | 6,211, 6,448, 5,789, 6,153 | 1,243, 1,278, 1,481, 1,093 |
| `b:in64` | 2,492, 3,000, 2,682, 2,314 | 1,087, 846, 1,112, 927 |

**H6 stands**: in no shape are they above off's highest round in every round. Read at 32 pages on `server-B`, not at 16 and not on what lands.

## 3. H4: nothing cold, against the opening (`server-B`)

Ten reads, three figures each (throughput, p50, p99), closed.

| run | rounds | worse, off | worse, 32 pages | by chance |
|---|---|---|---|---|
| `pool` | 4 | 7 of 30 | 8 of 30 | about 2 |
| **`pool2`**, the reading | 12 | 1 of 30 (`b:s64` throughput, 2.1 %) | **0 of 30** | under 1 |
| `warm`, the operating system's cache answering | 8 | 0 of 30 | 2 of 30 (`b:in64` throughput 1.3 %, `h:s64` p50 1.3 %) | about 1 |

- **H4 stands in the pool.** `pool` did not repeat; it is reported and not read.
- `b:c512` has medians up to 8.5 % over the opening at p50 (8 of 12 rounds) at 32 pages and 3.7 % with the window off. Its rounds spread too far to settle it.
- In `warm`, 32 pages against off is worse on 6 figures of 30, by 0.6 to 2.5 %. That is the ask without waiting, S2's and S3's finding in a smaller size; §5's change narrows it to
  a row with another behind it and does not remove it.
- Neither was read at 16 pages nor on `server-W2`. With nothing cold no page is asked for at either width (0 in every slice).

## 4. Q5: the default

H3 (S2, S3), H4 and H5 stand, so Q5 (a) gives a default: **16**. 16 and 32 each serve every shape; 32 loses at 512 clustered rows.

## 5. The overhead: red twice, then green

The bar is the last close's: red where `B`'s median lies outside the spread of all of `A`'s and `A2`'s loads on the losing side, in throughput or a type's p50 or p99, Delivery left
out; nine figures a scenario. A percentage is against `A`'s and `A2`'s loads together.

| run | engine | cell | tps `A` / `A2` | tps `B` | red |
|---|---|---|---|---|---|
| `oltpc-1`, four rounds | `server-B16` | C01 | 13,080 / 13,142 | 12,974 (-1.1 %) | order_status p50 +2.8 % |
| | | C02 | 13,367 / 13,300 | 13,126 (-1.5 %) | tps; payment p50 +3.8 % |
| | | C04 | 3,288 / 3,286 | 3,395 (+3.3 %) | none; payment p50 75 against 74 µs is a stated cost (a permutation below 0.01) |
| | | C03w | 8,086 / 7,581 | 7,798 (-2.0 %) | none; `A` itself spreads 6,058 to 9,295 |
| `oltpc-2`, eight rounds | `server-B16` | C01 | 13,127 / 13,073 | 13,125 (+0.1 %) | order_status p50 +2.3 % |
| | | C02 | 13,362 / 13,391 | 13,264 (-0.8 %) | tps |
| | the same, window off | C01 | | 12,884 (-1.7 %) | none |
| | | C02 | | 13,168 (-1.6 %) | tps |
| **`oltpc-3`, eight rounds** | **`server-W2`, what lands** | **C01** | 13,226 / 13,275 | 13,322 (+0.7 %) | **none of 9** |
| | | **C02** | 13,462 / 13,325 | 13,503 (+1.1 %) | **none of 9** |

- **C02's tps was red with the window off too, so by the rule it was the build's.** User cycles an operation in C02 (`stat1`, medians of four rounds): 1,061 k at the opening, 1,081 k on
  `server-B16` with the window off, above every round of the others, 1,056 k on `server-W`. User instructions (1,266 k, 1,274 k, 1,263 k) overlap.
- **C01's order_status p50 was red in `B` alone, so by the rule it was the window's**, whose branch was "the default goes back to 0". `rule.md`'s note after the run did not say so. That branch was not taken:
  the engine was changed, and the figure reads +0.25 % in `oltpc-3`, inside the spread. This is a departure from the written rule, made after the reading.
- **The change**: the store asks a miss first without waiting only inside `storage::ReadWatch`, which a loop holds around a row with another behind it. Under `server-B16` every blocking miss of the
  instance did, a New-Order's among them.
- The change is not shown to be why C02 recovered: with the window off `server-B16` asked nothing without waiting and was red. C02 has 0.3 to 0.6 % of its samples in page reads; whether the code's layout is the cause is unverified.
- C03w is C01's volume under 256 MiB of pool with the file held by the operating system's cache, `C03` in the raw files. It and C04 ran on `server-B16` alone. `server-W2` makes fewer reads without waiting and nothing else differs on
  their path; that is read, not measured.

`oltpc-3`, p50 / p99 in µs:

| | new_order `A` | `B` | payment `A` | `B` | order_status `A` | `B` | stock_level `A` | `B` |
|---|---|---|---|---|---|---|---|---|
| C01 | 1,456 / 8,441 | 1,448 / 8,101 | 637 / 2,441 | 633 / 2,253 | 789 / 3,298 | 791 / 3,272 | 714 / 2,203 | 709 / 2,059 |
| C02 | 1,045 / 4,194 | 1,041 / 4,111 | 987 / 4,715 | 975 / 4,677 | 409 / 1,272 | 403 / 1,265 | 416 / 1,122 | 418 / 1,093 |

Server CPU an operation, beside it and no bar: C01 216.4 µs at `A`, 214.7 at `A2`, 215.8 at `B`; C02 225.9, 225.9, 224.7.

## 6. The changed engine, cold, and the stalls

`sweep2`, `server-W2`, three rounds, off against 16 pages, p50 in µs (off / 16, lowest to highest):

| shape | off | 16 | |
|---|---|---|---|
| `b:s8` | 902 | 588 | 1.35 to 1.79 |
| `b:s64` | 5,325 | 1,214 | 4.29 to 58.59 |
| `b:s512` | 41,142 | 6,310 | 5.79 to 7.13 |
| `b:c64` | 1,236 | 912 | 1.36 to 3.46 |
| `b:c512` | 2,139 | 1,911 | 1.12 to 6.40 |
| `h:s64` | 5,938 | 1,346 | 4.37 to 4.50 |
| `b:in8` | 1,259 | 459 | 2.37 to 23.94 |
| `b:in64` | 6,041 | 1,530 | 3.72 to 4.54 |
| `b:up64` | 6,158 | 1,394 | 4.17 to 21.74 |

**The gain is there on what lands.** Its absolute figures are not `sweep`'s: off's first round has medians of 71 ms (`b:s64`) and 30 ms (`b:up64`), and both arms are slower than in `sweep`, off by 1.03 to 1.72 times and 16 pages by 1.03 to 1.75. So the high
ends say nothing. A 64-key list also parked 3.3 to 3.9 times a statement where `sweep` read 1.2 to 1.9, which left open whether the changed engine was the slower one. `twin` was run for that.

`twin`: `server-B16` and `server-W2` interleaved, both at 16 pages, six rounds. **No figure is worse in every round, so the changed engine is not shown to be slower**, and the gap to `sweep` was the host's:

| shape | p50, µs: `server-B16` | `server-W2` | ratio, lowest to highest | rounds slower |
|---|---|---|---|---|
| `b:s8` | 445 | 469 | 0.91 to 1.24 | 3 of 6 |
| `b:s64` | 1,096 | 1,121 | 0.80 to 1.10 | 5 of 6 |
| `b:s512` | 6,103 | 6,084 | 0.82 to 1.48 | 4 of 6 |
| `b:c64` | 908 | 946 | 0.95 to 1.18 | 4 of 6 |
| `b:c512` | 1,878 | 1,925 | 0.85 to 1.10 | 4 of 6 |
| `h:s64` | 1,300 | 1,313 | 0.91 to 1.08 | 3 of 6 |
| `b:in8` | 459 | 448 | 0.79 to 1.22 | 2 of 6 |
| `b:in64` | 1,282 | 1,266 | 0.58 to 1.63 | 4 of 6 |
| `b:up64` | 1,509 | 1,472 | 0.55 to 1.11 | 2 of 6 |

The list parked 3.07 and 3.14 times a statement. The paired ratio's median is 0.97 to 1.05 at p50, so a loss of a few per cent is not excluded.

**The stalls S3 found** (`stall`, the resident `UPDATE` of 64 rows, fourteen rounds, slices of 3.6 s), slices in which a statement took 50 ms or more:

| | slices | ms | p50, µs | p99, µs |
|---|---|---|---|---|
| opening | 6 of 14 | 121, 170, 1,027, 1,027, 1,137, 1,818 | 752 | 1,158 |
| off | 6 of 14 | 129, 150, 1,022, 1,132, 1,138, 1,229 | 756 | 1,503 |
| 16 | 6 of 14 | 124, 128, 750, 1,071, 1,113, 1,269 | 753 | 1,237 |

**They are not the window's**: equal counts, the opening's binary included, and no page asked for in any of the 42 slices. What they wait for is not known: `known-gaps.md` KG-556.

## 7. Waits (the last round, with ASH at 10 Hz)

`sweep`, ms a slice of 55 statements:

| shape | wait | off | 16 | 32 |
|---|---|---|---|---|
| `b:s64` | `io.page_read` | 185 | 32 | 30 |
| | `sched.run_queue` | 67 | 22 | 22 |
| `b:in64` | `io.page_read` | 232 | 32 | 36 |
| | `sched.run_queue` | 9 | 19 | 16 |
| `b:up64` | `io.page_read` | 222 | 34 | 34 |
| | `sched.run_queue` | 175 | 25 | 29 |
| `h:s64` | `io.page_read` | 300 | 51 | 49 |
| | `sched.run_queue` | 260 | 30 | 32 |

`cpu.on_cpu` rises with the window: 29, 41 and 48 ms at `b:s64`, 61, 70 and 76 at `b:up64`. ASH's samples in these cells are `cpu.on_cpu`, 7 to 17 a slice, and one `io.page_read`.

`oltpc-3`, µs an operation and the share of ASH's samples; the sampled round's tps is 13,364 (`B`), 13,210 and 13,379 (C02), 13,517, 13,330 and 13,192 (C01):

| | wait | `A` | `B` |
|---|---|---|---|
| C02 | `app.lock_wait` | 715 (52.7 %) | 706 (56.1 %) |
| | `commit.wal_flush` | 191 (22.3 %) | 189 (20.1 %) |
| | `cpu.on_cpu` | 181 (24.4 %) | 181 (23.4 %) |
| | `io.page_read` | 13 (0.6 %) | 9 (0.5 %) |
| C01 | `commit.wal_flush` | 261 (33.7 %) | 282 (33.9 %) |
| | `sched.run_queue` | 251 | 250 |
| | `cpu.on_cpu` | 191 (55.4 %) | 191 (58.0 %) |
| | `io.page_read` | 119 (3.7 %) | 112 (2.7 %) |

## 8. What the engine learns

1. **One width is enough**, from 8 rows to 512, a btree and a heap, a read and a write: a surface that names a width a statement has nothing to gain from these shapes. IO-AF-002's gate does not open on it.
2. **Asking first without waiting is for the loop that uses the answer, and not for the store.** Its cost is small where it was seen (§3's `warm`; C01's order_status) and C02's red run is not evidence of it.
3. **C01 and C02 are not shown to gain.** The window is for the statement that finds tens of cold rows, and how many such rows those scenarios have was not counted.

## 9. What this does not show

- A heap's key set and a heap's write still ask a cold page twice (KG-557): found by the review, not measured, not fixed here.
- One device, `cores = 1` in the cold cells, and `cold` empties the file's cache before each statement: the worst case.
- No cell drives concurrent writers and readers at a width of 16 on several cores but `oltpc`, and how many pages it asked for was not kept.
- `SELECT ... FOR UPDATE` and `DELETE` were not measured; a join's inner probe is not built. 32 is the ceiling, so a wider window is unread.
- The perf archive's own cases were not run: `oltpc` is its driver in another method. No comparison with PostgreSQL was made.
