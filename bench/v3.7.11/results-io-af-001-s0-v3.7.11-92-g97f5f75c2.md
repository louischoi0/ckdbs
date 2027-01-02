# IO-AF-001-S0 - what the pages a step has already named cost while they are read one by one

**H1 and H2 hold, for every shape and size read.** With the operating system's
cache kept from answering and a pool a quarter of the relation, 53 to 95 % of a
statement's time is its page reads - synchronous ones, but for a key set's first eight, which
park - and the sessions of its core that never
miss wait behind them: at 64 scattered rows by an index, p50 2,628 µs against 174 µs
with the cache warm, and the neighbours' p99 3,235 µs against 376 µs. Order Q1 (a)'s
bar (30 % in each of 3 pairs) is passed by every shape. S1 rules on it.

No engine code was changed: a premise, not an A/B of builds.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md`, S0: H1, H2; the census is `io-af-001-s0-census.md` |
| Worktree | `wf-io-af-001` at `97f5f75c2` (`v3.7.11-92-g97f5f75c2`); the tools uncommitted at the time, committed with this file |
| Server | `Release`, built at that commit; sha256 `436f2c71c9415558...` |
| Method | **`DEV-ASIS`** with the device's read latency stamped (order Q4). CLA's proposal, adopted under auto gate (runner run 1798751116328), not the operator's |
| Device | the host's NVMe, xfs, kernel 7.3.11-300.fc45. A probe of random 8 KiB `O_DIRECT` reads: p50 46.9 µs before round 1, 49.0, 46.2 and 46.2 µs after rounds 1, 2 and 3; p99 66.8 to 102.8 µs |
| Host | the ukjin workstation; the server on CPU 1 (`cores = 1`), clients on CPUs 4 to 6; load average 1 to 2 |
| Durability | `relaxed`: the write's figures carry no sync |
| Shape | two relations of 114,688 rows each, 7 a page, 16,384 row pages (128 MiB) each, a btree and a heap; pool 4,096 frames (32 MiB), 57,344 in the cell `pool`; `disk_queue` at its default (four threads) |
| Window | 505 s, three rounds, 2027-01-01 06:11 to 06:19 (KST), under `mlock measure`; no wait for the lock |
| Budget | about 15 of 25 minutes: the build 1.5, the smoke run 1.2, the run 8.4, the device's depth 1.5, the churn 2 |
| Raw | `archive/io-af-001-s0/`: `slices.jsonl`, `run.json`, `run.log`, `read.txt` (every table; `read.py` prints it), `rule.md` (how the run is read, written after the smoke run and before this one), `depth.cpp`, `depth.txt`, `leaf-order.txt`. The rig is `tools/io_af_s0_premise.py` |

## 1. The cells

- **`pool`**: the pool holds everything. **`warm`**: the pool holds a quarter of a
  relation and the operating system's cache the whole file. **`cold`**: `warm`'s pool,
  the cache emptied of the file before each statement, outside the time taken.
- **`ask`**: `cold`, the client asking the kernel for the statement's row pages (`WILLNEED`)
  and then sending it, the asks inside the time taken. **It stands in for a window with no
  bound on what is in flight, and is a hint at the room, not a forecast.**
- `s<N>`: N rows of one index value, scattered; `c<N>`: N rows whose tuple keys follow one
  another; `b:` a btree, `h:` a heap; `in<N>` a key set; `join64` 64 inner probes by key;
  `up64` an `UPDATE` by an index.
- `closed`: statements back to back, the statement's own figures. `open`: statements paced,
  never-miss point reads beside them, timed from the due instant.

A statement of 64 scattered rows reads about 51 pages: the pool holds the rest.

## 2. The statement (`closed`; `up64` is `open`)

Median of three rounds. The last two columns are the lowest and the highest round.

| shape | pool p50 | warm p50 | cold p50 | ask p50 | cold p99 | cold / warm, p50 | read share, cold |
|---|---|---|---|---|---|---|---|
| `b:s8` | 22 µs | 35 µs | 368 µs | 97 µs | 632 µs | 10.37 to 10.84 times | 89 % |
| `b:s64` | 63 µs | 174 µs | 2,628 µs | 403 µs | 3,268 µs | 14.63 to 15.67 times | 92 % |
| `b:s512` | 502 µs | 1,399 µs | 20,011 µs | 3,073 µs | 28,614 µs * | 14.11 to 14.49 times | 94 % |
| `h:s8` | 20 µs | 33 µs | 358 µs | 102 µs | 581 µs | 10.62 to 11.05 times | 89 % |
| `h:s64` | 54 µs | 154 µs | 2,616 µs | 399 µs | 3,243 µs | 15.96 to 17.17 times | 92 % |
| `h:s512` | 426 µs | 1,312 µs | 20,063 µs | 2,754 µs | 25,724 µs * | 14.82 to 15.39 times | 95 % |
| `b:c8` | 20 µs | 23 µs | 130 µs | 66 µs | 324 µs | 5.45 to 5.99 times | 80 to 83 % |
| `b:c64` | 50 µs | 64 µs | 351 µs | 172 µs | 868 µs | 5.36 to 5.52 times | 72 % |
| `b:c512` | 311 µs | 502 µs | 983 µs | 755 µs | 1,651 µs | 1.90 to 1.98 times | 54 to 56 % |
| `h:c8` | 19 µs | 22 µs | 127 µs | 66 µs | 235 µs | 5.70 to 5.89 times | 81 to 82 % |
| `h:c64` | 43 µs | 58 µs | 320 µs | 148 µs | 762 µs | 5.38 to 5.64 times | 73 % |
| `h:c512` | 247 µs | 456 µs | 847 µs | 687 µs | 1,469 µs | 1.79 to 1.86 times | 53 to 54 % |
| `b:in8` | 23 µs | 35 µs | 555 µs | 109 µs | 1,034 µs | 14.16 to 16.12 times | 78 to 81 % |
| `b:in64` | 77 µs | 186 µs | 3,108 µs | 320 µs | 4,111 µs | 16.75 to 16.97 times | 86 to 87 % |
| `b:join64` | 234 µs | 397 µs | 2,720 µs | 442 µs | 3,637 µs | 6.69 to 7.26 times | 91 % |
| `b:up64` | 741 µs | 871 µs | 4,107 µs | 1,126 µs | 8,550 µs | 4.52 to 5.43 times | 76 to 86 % |

`*`: under 100 statements in a slice (74 to 77), so the p99 is the slowest or near it. `b:up64`'s `ask` is two rounds: the third is void (§8).

Statements a second of their own time (the cache's emptying left out), cold over warm: 0.06 to 0.10 for scattered rows and key sets, 0.16 to 0.20 for the
join and 8 or 64 clustered rows, 0.49 to 0.57 for 512 clustered rows. By round: `read.txt`.

## 3. The sessions that never miss (`open`)

p99 by round. Each `cold` round is above every `pool` round, in all eight shapes.

| shape | pool | warm | cold | ask |
|---|---|---|---|---|
| `b:s8` | 379, 372, 274 µs | 314, 400, 489 µs | 769, 1,092, 1,097 µs | 421, 546, 631 µs |
| `b:s64` | 282, 308, 454 µs | 358, 380, 376 µs | 3,124, 14,321, 3,235 µs | 622, 766, 720 µs |
| `b:s512` | 474, 301, 423 µs | 776, 772, 728 µs | 13,440, 12,596, 13,699 µs | 1,132, 1,046, 1,168 µs |
| `b:c64` | 383, 405, 459 µs | 363, 300, 347 µs | 727, 893, 640 µs | 808, 525, 487 µs |
| `h:s64` | 445, 382, 457 µs | 490, 379, 367 µs | 3,156, 3,176, 3,347 µs | 720, 836, 370 µs |
| `b:in64` | 374, 331, 382 µs | 379, 344, 467 µs | 2,129, 2,190, 2,282 µs | 647, 678, 658 µs |
| `b:join64` | 310, 388, 410 µs | 350, 464, 472 µs | 3,642, 3,158, 3,262 µs | 929, 487, 775 µs |
| `b:up64` | 576, 655, 486 µs | 1,743, 1,037, 1,119 µs | 4,551, 42,542, 4,099 µs | 1,372, void, 1,598 µs |

Their p50 does not move with the cell in most shapes: a paced statement holds the core for a part of the time only.

**A figure here is a wait from the due instant with the session's own backlog in it, not the length of one hold.**
At `b:s512` the step gives its core back about every 2 ms, and each session sends one read at a time, 500
due a second: what is owed is served one a turn, so 13 ms is several turns.

## 4. Waits (round 3, read with ASH at 10 Hz)

`b:s64`, `open`, a slice of 167 statements: `io.page_read` 0 ms in `pool`, 13 ms in `warm`, 493 ms in
`cold`, 55 ms in `ask`; `sched.run_queue` 7, 12, 119 and 23 ms. The other shapes are in `read.txt`; `up64` cold
is 532 ms of reads and 341 ms of run queue. **ASH shows no `io.page_read` sample**: a read that holds
its core also holds what would be sampled there, so `sys.wait_stats` is the figure.

## 5. The device, with no engine (`depth.cpp`)

Cold buffered reads of 8 KiB, p50 of a batch:

| readers | 8 pages | 64 pages | 512 pages |
|---|---|---|---|
| one after another | 394 µs | 3,015 µs | 23,716 µs |
| 2 threads | 196 µs | 1,496 µs | 11,732 µs |
| 4 threads (B-thread's) | 115 µs | 775 µs | 5,928 µs |
| 8 threads | 85 µs | 422 µs | 3,850 µs |
| 16 threads | 84 µs | 285 µs | 1,857 µs |
| 32 threads (a ring's slots) | 86 µs | 268 µs | 1,583 µs |
| `WILLNEED` for each, then read | 163 µs | 555 µs | 2,771 µs |

An ask costs 0.95 to 1.25 µs. Four threads read 82,626 pages a second at 64, where the order's §1.2 quotes about
31,000: another day's device state and another program, and not compared further.

## 6. Leaf chains against file order

`leaf-order.txt`, read in the census §7: of the steps of order lines' chain, 0.2 % go further than this
host's read-ahead (128 pages) after a load, and 23.5 % after 75 s of the archive's mix.

## 7. What the engine learns

1. **An index step's price on a cold device is one read for each row's page the pool does not hold.** 64 rows are 51 reads of 46 µs;
   the engine's own part of the statement is about 0.2 ms.
2. **Clustered rows are partly served by the kernel**: a read falls from 46 µs to between 26 and 30 µs at 64 rows and to
   7 to 9 µs at 512. The statement is still 1.8 to 5.6 times the warm cell.
3. **A key set's parks buy the statement nothing**: eight pages are handed on, one at a time,
   and the statement waits for each; `b:in64` costs 3.1 ms, `b:s64` 2.6. What the parks give is the core, to others: its
   never-miss p99 is 2.2 ms against 3.2.
4. **The room is real and four threads take part of it**: `ask` is 5.6 to 9.9 times faster than `cold` for 64 or
   more scattered rows read (3.5 and 3.7 for the `UPDATE`'s two rounds), with nothing bounding what is in flight.

## 8. What this does not show

- **`cold` is the worst case**: no page of a statement's is in the operating system's cache.
- `cores = 1` and the default backend only. Nothing hands on yet, so a second backend had nothing to show.
- **The never-miss sessions run in the `closed` slices too**, so a statement's figure there has their load in it,
  the same in every cell. Their own p99 there is not tabled: under `b:s64`, `cold`, it is 11 to 27 ms, a backlog.
- `b:in8` holds no synchronous read to speak of: its reads are the eight parks' (6.1 to 6.6 reads, 6.1 to 6.4 parks).
- One device on one evening; nothing is read across days (`DEV-ASIS`).
- One slice is void (round 2, `ask`, `b:up64`: `buffer pool full`) and is left out; 276 slices ran, with no
  wrong reply. 74 hot reads went unsent in 12 slices, all `cold`: 70 in `closed` ones and 4 beside `b:up64`, round 2.
- The write was read paced only, and `relaxed`.
- The warm cell overstates what a window reaches: the first pages are not there in time (order §2).
- Against this engine's previous number for the shape: none exists. No comparison with PostgreSQL was made.
- Suite: not executed; no build input changed. Overhead: not measured; the close's.
