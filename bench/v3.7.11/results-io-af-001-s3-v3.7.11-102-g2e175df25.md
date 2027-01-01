# IO-AF-001-S3 - a key set's values and a write's rows asked for ahead

**With a window of 32 pages a list of 64 cold keys is read 7.2 to 7.9 times faster at p50 and an `UPDATE` of 64 cold rows by an
index runs 2.8 to 3.1 times faster**; with 8 pages 3.7 to 5.0 and 2.5 to 3.1 (the landed build, a btree). The sessions of the core that never
miss wait 3.6 to 5.1 times less at p99 beside the list and 3.1 to 3.5 beside the `UPDATE`, at 32 pages, counted from the send. A list of 8 keys is 3.6 to 5.0 times faster
and shows its neighbours no gain: its reads were parked before the window too. **H3 stands for the 64-row shapes at 32 pages**; at 8 the `UPDATE`'s p99 is not shown to move. H4
stands with every page in the pool. Where the operating system's cache answers, an index step of 64 rows reads 2.6 to 3.4 % less throughput than the opening in each round, 0.7 to 3.5 %
with the window off.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md`, S3: C2, C4; H2's shapes read again, H3, H4; Q6 for a write |
| Worktree | `wf-io-af-001`. **The sweep** at `9fca42eaf` (`v3.7.11-99-g9fca42eaf`), a write's two forms of Q6 behind an environment word. **The landed build** at `2e175df25` (`v3.7.11-102-g2e175df25`), before the merge of `origin/dev` `006810a8a` into the branch |
| Servers | `Release`; sha256 `c99235a9961216e5...` (sweep), `46c2268297dc20aa...` (landed), `436f2c71c9415558...` (the opening's, `97f5f75c2`) |
| Method | **`DEV-ASIS`**, the device's read latency stamped (order Q4; adopted under auto gate, not the operator's) |
| Device | the host's NVMe, xfs. Random 8 KiB `O_DIRECT` reads, p50 before and after each round: 90.9, 92.1, 90.8, 90.5 µs (sweep); 98.7, 90.9, 92.4, 92.6 (landed); 84.7 to 90.7 (the `UPDATE` again) |
| Host | the ukjin workstation; the server on CPU 1 (`cores = 1`), clients on CPUs 3 to 7; load average 0.7 to 0.9 (sweep), 2.6 falling to 1.3 (landed, a build having just ended), 0.4 to 1.8 (the `UPDATE` again) |
| Shape | S0's volume: a btree of 114,688 rows, 7 a page; pool 4,096 frames (32 MiB), 57,344 in the cell `pool`; `durability = relaxed` |
| Window | sweep 83 s, ended 2027-01-01 07:35 (KST); landed 119 s, ended 17:30 (KST); the `UPDATE` again 88 s and 178 s, ended 17:36 and 17:53 (KST); three rounds, three, six and twelve, the arms' order shuffled; under `mlock measure`, no long wait |
| Replies | 246 slices, 0 errors, 0 wrong. The client compares the count of rows and not their values; the values are `tests/read_ahead_test.cpp`'s |
| Budget | about 11 of 25 minutes for the Release builds and the measuring; the Debug builds and the suite added about 16: the stage is a little over |
| Raw | `archive/io-af-001-s3/`: `slices.jsonl`, `run.json`, `run.log` (sweep), `landed/`, `write-held/` and `write-held-2/` the same, `read.py`, `read.txt`. The rig is `tools/io_af_s2_window.py`, parts `keys-gives`, `keys`, `keys-held`, `write-held` |

The sweep ran ten hours before the landed build and under the part name `keys`, which now has the landed build's three arms alone.
**Binaries built between the two held a review's mutants; none was measured.** The landed one was built after they were taken out.

## 1. The cells

`in<N>` is `SELECT` by a list of N scattered tuple keys; `up64` an `UPDATE` of 64 scattered rows found by an index; the rest is
`results-io-af-001-s2-v3.7.11-96-gc922fdb6b.md` §1's. `closed` is the statement alone, `hot` the statement paced with two
sessions beside it that never miss. `w<N>` is a window of N pages; a trailing `g` a write that gives its core back once at the window's first
asks (the sweep's binary alone). A figure is the median of three rounds; in brackets off / arm, the lowest and highest round.

## 2. The landed build, cold

The statement, µs:

| shape | p50: off | w8 | w32 | p99: off | w8 | w32 |
|---|---|---|---|---|---|---|
| `in8`, closed | 839 | 204 (3.59 to 5.04) | 207 (4.05 to 4.44) | 1,833 | 534 | 458 |
| `in64`, closed | 4,647 | 1,176 (3.70 to 5.04) | 637 (7.21 to 7.93) | 7,302 | 2,265 (3.20 to 3.78) | 1,277 (3.34 to 6.34) |
| `in8`, hot | 1,235 | 486 (2.39 to 3.41) | 474 (2.45 to 3.89) | 2,064 | 1,326 (1.56 to 2.19) | 1,699 (0.29 to 16.76) |
| `in64`, hot | 5,485 | 1,915 (2.76 to 2.86) | 1,106 (4.96 to 5.19) | 7,436 | 3,237 (2.25 to 3.08) | 2,505 (2.68 to 3.76) |
| `up64`, hot | 4,370 | 1,520 (2.48 to 3.14) | 1,457 (2.82 to 3.07) | 14,936 | 13,082 (0.66 to 2.78) | 4,850 (1.14 to 7.50) |

48 statements a slice at 64 rows paced, so a p99 there is the slowest one.

The sessions beside it, p99 in µs, from the due instant and from the send:

| shape | off | w8 | w32 | from the send: off | w8 | w32 |
|---|---|---|---|---|---|---|
| `in8` | 574 | 724 (0.61 to 6.44) | 663 (0.66 to 15.91) | 573 | 724 (0.61 to 1.94) | 663 (0.66 to 3.90) |
| `in64` | 3,590 | 650 (5.00 to 6.21) | 937 (3.58 to 5.06) | 3,590 | 629 (5.18 to 6.21) | 937 (3.58 to 5.09) |
| `up64` | 8,608 | 4,298 (**0.77** to 6.30) | 1,383 (2.91 to 19.58) | 4,345 | 1,627 (2.49 to 3.12) | 1,288 (3.08 to 3.50) |

- **`in8` gains its neighbours nothing**, and in two rounds of three their p99 is 1.1 to 1.6 times worse. Its eight reads were already parked, the core
  free meanwhile. Their p50 beside it has a low state (47 to 71 µs) in four of off's six rounds over both runs, two of `w32`'s and none of `w8`'s; the other paced cells read 91 to 345.
  Whether the window moves it was not settled.
- **`in64` is better at 8 pages than at 32 for the neighbours** (650 against 937 µs) and worse for the statement: with 32 pages it parks 2.1 times
  a statement in place of 6.6, and holds its core for longer runs of rows.
- `up64` at 8 pages had one round whose neighbours' p99 was worse than off's from the due instant (11,245 against 8,608 µs) and better from the send (1,627
against 4,345): one hold of 22.5 ms on the core and the backlog behind it.

What a statement did:

| shape | pages asked: w8 | w32 | parks: off | w8 | w32 | time on the core, µs, last round: off | w8 | w32 |
|---|---|---|---|---|---|---|---|---|
| `in8`, closed | 12.2 | 12.0 | 6.9 | 1.7 | 1.6 | 150 | 57 | 52 |
| `in64`, closed | 101 | 121 | 8.0 | 7.6 | 3.5 | 375 | 476 | 340 |
| `up64`, hot | 50 | 50 | 0 | 0 | 0 | - | - | - |

A 64-key list asks for up to twice its pages, since each run after a park asks its window again. That is 27 % more time on the core at 8 pages and 9 % less
at 32 (`cpu.on_cpu`, elapsed time and not the process's CPU). `up64`'s parks are medians; round 2 had 6 or 7 in every arm.

## 3. Against S0's premise (H2)

**H2 stands as S0 read it for both, and the window closes it**: off, a statement of either spends most of its time in page reads, and with 32 pages it does not. Beside S2's index step
of 64 scattered rows (3.5 to 3.7 times at 8 pages, 4.2 to 5.0 at 32, paced; another run, so indicative) the list gains 2.8 to 2.9 and 5.0 to 5.2, the `UPDATE` 2.5 to 3.1 and 2.8 to
3.1. The `UPDATE` gains less because over half of what is left is its own work: 828 of 1,457 µs, the resident figure of the same run.

## 4. Q6 for a write: the core given back at the first asks, or not (sweep)

`up64`, the neighbours' p99 by round, µs:

| round | off | w8 | w8g | w32 | w32g |
|---|---|---|---|---|---|
| lowest to highest ratio, off / arm | - | 2.56 to 5.29 | 0.58 to 1.75 | 3.60 to 8.02 | 0.53 to 6.59 |
| median | 10,457 | 2,148 | 8,097 | 1,403 | 3,896 |

Giving the core back made the neighbours' p99 worse in the median by 3.8 and 2.8 times and in all six pairs; from the send it is mixed (0.79 to 1.31 times at 8 pages, 0.89 to 9.49
at 32). The statement's own p99 is worse in all six too (medians 13,856 against 7,454 µs, and 5,833 against 5,183); its p50 is equal or better at 8 pages and 4 to 11 % worse at 32.
**It was not built for a write.** Why it is worse was not read; `w32g` asked for 76 pages a statement against 50. The sweep's off, `w8` and `w32` read as the landed build's do (`read.txt`).

## 5. H4: nothing cold, against the opening's binary

Three rounds, closed: `s64` (the index step), `in8`, `in64`; `up64` paced. A figure counts as worse where all three rounds are worse than the opening's worst.

| cell | figures | off | w32 |
|---|---|---|---|
| `pool` | 14 | 1: `up64` p50, 823 against 793 µs | 1: the same, 828 |
| `warm` | 14 | 0 | 0 |

- **The one was read again with more statements**, 173 a slice in six rounds and then twelve. `up64`, medians of the 18, µs:

  | | opening | off | w32 |
  |---|---|---|---|
  | p50 | 759 | 748 | 766 |
  | p99 | 1,166 | 1,147 | 1,420 |
  | neighbours' p99 | 626 | 621 | 648 |
  | statements that held the core 50 ms or more, ms | 74, 150 | 63, 731 | 96, 106, 117, 125, 334 |

  The p50 does not repeat. The p99 at 32 pages was the worst arm in the first six rounds (1,744 against 1,100) and better than the opening in the next twelve (1,244 against 1,502), so no
  loss is shown.
- **Where the operating system's cache answers, `s64` is slower in each pair.** No warm figure is worse by the criterion, but inside a round 32 pages read 2.6 to 3.4 % less throughput and
  1.7 to 2.7 % more p50 than the opening in all three, the size of S2's loss. Off is 0.7 to 3.5 % lower too, so how much is the window's is not settled. `in8` and `in64`
  show no direction. S2's losing shapes, the heap's two and `c8`, were not read here. Q5 weighs both.
- No page was asked for in any resident or warm slice.

**Stalls, not explained**: the table's last row. One statement holds its core and its neighbours' p99 goes with it. The engine books it as time on the core, which a blocking call it does not time would be as well;
the slices write 136 to 256 MiB. Every arm has them, the opening's binary included, so they are not the window's own; five against two in 18 is not shown to be a difference, and not
excluded. Cold slices of both runs hold some of 22 to 36 ms, off's among them. The close's overhead run counts them.

## 6. Waits (the last round, with ASH at 10 Hz; landed build)

| shape | wait | off | w8 | w32 |
|---|---|---|---|---|
| `in64`, hot, 48 statements | `io.page_read` | 235 ms | 67 ms | 34 ms |
| | `sched.run_queue` | 24 ms | 15 ms | 14 ms |
| `up64`, hot, 48 statements | `io.page_read` | 207 ms | 73 ms | 35 ms |
| | `sched.run_queue` | 175 ms | 27 ms | 19 ms |

ASH's samples are `cpu.on_cpu` in the paced cells (6 to 16 a slice; `in8` off has five of `io.page_read` beside them) and mostly `io.page_read` in the closed ones, where the statement parks. `read.txt` has every cell's.

## 7. What the engine learns

1. **A key set gains as an index step does although it parks**: what it paid for was one page a park and then a page at a time past the eighth.
2. **A write's locate gains the same reads, and its neighbours with it**: its reads do not park, so every cold page held the core.
3. **The width that is best for the statement is not the one best for its neighbours at a key set**: 32 against 8 pages.

## 8. What this does not show

- `cores = 1`, one device. `cold` empties the file's cache before each statement: the worst case. `W` at 8 and 32 alone; 4 and 16 were not read for these shapes.
- A heap's rows are not named by a key set or a write, so nothing here is a heap's. `SELECT ... FOR UPDATE` and `DELETE` take the same loop and were not measured.
- H6 was not read for these shapes. The opening's binary was not read cold; off stands in for it. No comparison with PostgreSQL was made.
- The suite ran at `063dee57d`, the branch with `origin/dev` merged (6,864 passed, 2 skipped, 2 disabled, 0 failed); the figures come from before the merge. Overhead is the milestone's close.
