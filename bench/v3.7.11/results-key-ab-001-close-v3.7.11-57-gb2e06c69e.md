# KEY-AB-001's close - a bounded key in 52 bits, opening commit against closing commit

[measured] **At `b2e06c69e` no figure of H1 or H2 lies on the losing side of the opening
commit's spread, on the fourth run of the rule; the three before it each had one
cell that did, each on an earlier commit, and each was followed by a change to
the code.** An `int64` key's point read is +0.36 % in throughput, a bounded key's
+2.00 %. **H5 is refuted as written by 0.3 % and equal at an equal row width.**
C01 and C02 read no loss, **at `11895e699`, two code commits before the close**; they
were not run on the closing commit.

**What a green fourth run does not say.** An `int64` key's cells moved by up to
2.2 points between two builds whose difference is not on its path (§2), so a margin
under about 2 % is not told from the build itself. The gains below are read as "no
loss", not as what the milestone brings.

## Stamp

| | |
|---|---|
| Worktree | `wf-key-ab-001`, code to `b2e06c69e` |
| Work order | `instructions/v3.7.0/workorder-key-ab-001-a-bounded-key-in-52-bits.md`, S5: H1, H2, H5, C01 and C02 |
| Opening, `A` and `A2` | `fa8c027ae` (`v3.7.11-49-gfa8c027ae`), server sha256 `0c6d675f665116c3...`; `A2` is the same file, the noise floor |
| Closing, `B` | run 1 `50df13917`, `77b6747b589640f4...`; run 2 and C01/C02 `11895e699`, `a2be4ee9829ad70e...`; run 3 `2f434b801`, `9891288965f9c5bf...`; **run 4 `b2e06c69e` (`v3.7.11-57-gb2e06c69e`), `31f45a70a8dd53bc...`** |
| Build | `Release`, one compiler and one host for every arm |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over NVMe. CLA's proposal, adopted under auto gate (runner run 1798718660876), not the operator's: what the milestone adds to a statement is CPU. No sync cost is read here |
| Host | the ukjin workstation; `keys` `cores = 1`, server on CPU 0, 16 sessions on CPUs 8 to 23; C01/C02 `cores = 4`, the client on CPUs 4 to 7 |
| Shape of `keys` | 200,000 rows a table, 2 s a cell, `buffer_pool_frames = 131072`, `checkpoint_interval_ms = 600000` so that no cadence run falls in a cell; a load is one server process; the arms rotate by round |
| Window | 2026-12-31 21:08 to 23:32 (KST) with builds, reviews and suites between, `counts.txt` at 23:36 (KST); every run under `mlock measure`; run 4 did not wait. Whether the earlier runs waited was not kept |
| Load average | 1.1 before run 1's first load, 2.7 to 4.1 before the other runs'; 1.1 to 4.7 over all loads; no build running (`host` in each row) |
| Rules | `archive/key-ab-001-s5/rule.md`, each part written before the run it speaks of |
| Raw | `archive/key-ab-001-s5/`: `keys-first.json`, `keys2.json`, `keys3.json`, `keys4.json`, `lines.json`, `oltpc.json`, `counts.txt`, `run*.log` (runs 1 and 2 without H5's report lines and the loader's progress). The driver is `tools/key_ab_001_close.py` (`--report`; run 1's file predates the report's format) |
| Perf archive | `db-perf-archive` at `0c0af0b` holds no case of either commit |

**Budget: over.** About 125 minutes against the close's 80, from three gate re-runs.
**Cut or not collected**: C01/C02 on the closing commit; `sys.lock_waits`,
`sys.wait_histogram`, the sampler's `late` and dropped counts; p0 and p25 of C01/C02;
ASH in run 1; how busy the cores were in C01/C02, so whether those cells reached their
limit is not shown; the profile of run 1 and the instruction counts of run 2 and of the trial
after it, whose figures are in `rule.md` only. C01/C02 have 10 s windows after 2 s of ramp-up, not the archive's.

## 1. H1 and H2: the four runs

A cell is `B`'s median against the median of the `A` and `A2` loads: throughput / p50 / p99.
**Bold** lies outside A's spread on the losing side, which refutes. H1 is `int`;
H2 is `bnd`, `BITS 31` and `BITS 15` over `(int32, int16)`, against the same table
unbounded on `A`. In run 1 `bnd` on `B` is read against `emb` on `A`.

| cell | run 1, `50df13917` (24 + 12 loads) | run 2, `11895e699` (16 + 8 loads) | run 3, `2f434b801` (12 + 6 loads) | run 4, `b2e06c69e` (12 + 6 loads) |
|---|---|---|---|---|
| int read | -0.45 / +0.53 / +0.46 % | +0.17 / -0.18 / +0.00 % | -0.27 / +0.35 / +0.42 % | +0.36 / -0.35 / -0.29 % |
| int text | -0.57 / +0.39 / +0.35 % | +1.34 / -1.35 / -1.34 % | -0.78 / +1.02 / +0.85 % | +0.97 / -1.02 / -1.07 % |
| int range | **-1.19 / +1.12 / +1.13 %** | +2.37 / -2.22 / -2.43 % | +3.56 / -3.68 / -3.62 % | +3.57 / -4.03 / -3.81 % |
| int update | +0.48 / +0.45 / -1.03 % | +2.49 / -2.58 / -2.74 % | -0.17 / -0.06 / +0.50 % | +2.06 / -2.08 / -2.44 % |
| int insert | -0.78 / -0.25 / -0.61 % | +1.20 / -1.01 / -1.95 % | +0.69 / -0.94 / +0.29 % | +1.45 / -1.45 / +0.58 % |
| bnd read | -0.23 / +0.22 / +0.31 % | +1.49 / -1.47 / -1.43 % | -0.57 / **+0.44** / +0.56 % | +2.00 / -1.77 / -2.02 % |
| bnd text | -0.33 / +0.35 / +0.17 % | +1.44 / -1.55 / -1.36 % | -0.53 / +0.55 / +0.56 % | +1.78 / -1.85 / -1.82 % |
| bnd range | -0.32 / +0.47 / +0.37 % | **-0.73 / +0.79 / +0.75 %** | +3.47 / -3.73 / -3.46 % | +3.61 / -3.78 / -3.46 % |
| bnd update | +0.43 / +0.11 / -0.95 % | +2.69 / -2.52 / -2.65 % | +1.05 / -1.10 / -1.01 % | +4.11 / -3.95 / -4.96 % |
| bnd insert | +0.49 / -0.49 / +0.12 % | +1.69 / -1.83 / -2.98 % | +1.29 / -1.41 / -1.55 % | +2.36 / -2.51 / -1.04 % |

- **H1**: refuted at `50df13917`, holds at the next three.
- **H2**: holds in run 1 (whose layout gave `B` one table more, `rule.md`), refuted at
  `11895e699` and at `2f434b801`, **holds at `b2e06c69e`**.
- **Stated costs**, inside the spread at p under 0.01. Run 1: the `int` read (throughput, p50), text (all
  three), update (p50) and insert (throughput), and the `bnd` range (all three). Run 3: the
  `int` and the `bnd` text read (all three). Runs 2 and 4: none.
- **An unbounded embedded key**, `emb` against `emb`, is reported beside and judged by neither.
  It lay outside A's spread in run 1 (read -0.83 %, text -0.94 % in throughput,
  the range's p99 +0.51 %, the update's p50 +1.37 %) and run 3 (text -1.09 %; its read, -0.82 %, a stated cost), and in no figure of
  runs 2 and 4, where run 4 reads +1.44 % to +3.62 %.
- `busy_cpu` is 1.00 in every timed cell of runs 2 to 4: each reached its limit. Run 1
  recorded only the threads' own time, 0.76 to 0.93, under the 0.95 its rule asked for, so its
  refutation stands on p50 and p99 (`rule.md`).
- No statement failed in any run.

### Run 4 in full: medians over the loads

`A` is `A` and `A2` together. Server CPU is a diagnostic, no bar.

| cell | arm | tps | A's spread | p0 | p25 | p50 | p95 | p99 | server CPU |
|---|---|---|---|---|---|---|---|---|---|
| int read | A | 213,735 tps | 210,867 to 215,080 tps | 13.5 µs | 56.0 µs | 56.8 µs | 118.0 µs | 120.4 µs | 3.55 µs |
| int read | B | 214,501 tps | - | 13.2 µs | 55.8 µs | 56.6 µs | 117.6 µs | 120.0 µs | 3.53 µs |
| int text | A | 153,093 tps | 152,280 to 153,771 tps | 16.2 µs | 87.6 µs | 88.5 µs | 179.9 µs | 182.6 µs | 5.38 µs |
| int text | B | 154,580 tps | - | 17.9 µs | 86.5 µs | 87.6 µs | 178.1 µs | 180.7 µs | 5.32 µs |
| int range | A | 64,799 tps | 64,587 to 65,136 tps | 53.2 µs | 210.8 µs | 222.2 µs | 433.0 µs | 461.4 µs | 14.23 µs |
| int range | B | 67,115 tps | - | 58.6 µs | 202.7 µs | 213.3 µs | 416.9 µs | 443.8 µs | 13.70 µs |
| int update | A | 171,450 tps | 169,864 to 172,151 tps | 17.9 µs | 88.2 µs | 89.0 µs | 92.2 µs | 100.5 µs | 4.73 µs |
| int update | B | 174,988 tps | - | 23.2 µs | 86.2 µs | 87.1 µs | 90.3 µs | 98.1 µs | 4.61 µs |
| int insert | A | 181,010 tps | 180,399 to 181,628 tps | 15.2 µs | 78.3 µs | 79.3 µs | 102.2 µs | 119.7 µs | 4.42 µs |
| int insert | B | 183,643 tps | - | 15.2 µs | 77.1 µs | 78.2 µs | 100.6 µs | 120.4 µs | 4.35 µs |
| bnd read | A | 179,151 tps | 177,084 to 180,407 tps | 15.4 µs | 67.2 µs | 68.0 µs | 140.7 µs | 143.6 µs | 4.41 µs |
| bnd read | B | 182,736 tps | - | 14.9 µs | 65.9 µs | 66.8 µs | 138.2 µs | 140.7 µs | 4.32 µs |
| bnd text | A | 136,094 tps | 135,253 to 136,850 tps | 19.2 µs | 99.1 µs | 99.8 µs | 203.0 µs | 205.5 µs | 6.17 µs |
| bnd text | B | 138,515 tps | - | 17.6 µs | 97.2 µs | 98.0 µs | 199.3 µs | 201.8 µs | 6.06 µs |
| bnd range | A | 61,310 tps | 60,510 to 61,524 tps | 53.5 µs | 222.1 µs | 235.4 µs | 455.3 µs | 485.9 µs | 15.09 µs |
| bnd range | B | 63,521 tps | - | 33.8 µs | 214.0 µs | 226.4 µs | 439.6 µs | 469.1 µs | 14.55 µs |
| bnd update | A | 159,024 tps | 157,180 to 160,286 tps | 19.6 µs | 94.1 µs | 95.0 µs | 98.6 µs | 109.9 µs | 5.18 µs |
| bnd update | B | 165,552 tps | - | 18.1 µs | 90.5 µs | 91.3 µs | 94.6 µs | 104.5 µs | 4.93 µs |
| bnd insert | A | 176,400 tps | 175,497 to 177,522 tps | 16.0 µs | 80.8 µs | 81.8 µs | 104.8 µs | 124.7 µs | 4.57 µs |
| bnd insert | B | 180,559 tps | - | 14.8 µs | 78.9 µs | 79.7 µs | 102.5 µs | 123.3 µs | 4.44 µs |

The insert's p99 has a wide spread on `A` alone (108 to 127 µs) and tells little.

## 2. What the three red runs were, and what was changed

| run | the red cell | what a profile or a count showed | the change |
|---|---|---|---|
| 1 | int range | fewer instructions and branches in `B`, more cycles; 15 % of a range in both engines in `KeystoneIdOfPayload`, stalled on its own stack | read inline (`11895e699`) |
| 2 | bnd range | 381,522 instructions a range against 381,466 | a filter's integer and the Keystone word loaded whole, not a byte at a time (`2f434b801`) |
| 3 | bnd read, p50 | a read by an embedded key copied each pinned value into a heap vector at each execution; `A` did too | the values read where they lie (`b2e06c69e`) |

A trial between runs 2 and 3, a range's two ends not copied, gave 381,117 instructions
a range and was discarded.

**Each change also speeds what `A` did as slowly, so the pass is the closing
commit's and not a bounded key's own price.** The instructions a statement on
the closing server, user mode, one 2 s sample an arm (`counts.txt`):

| statement | `A` | `B` |
|---|---|---|
| int read | 32,425 | 32,362 |
| int text | 62,445 | 62,399 |
| bnd read | 45,712 | 45,116 |
| bnd text | 77,381 | 76,736 |

**Two builds differ by up to about 2 % with no work between them.** The change between runs 3
and 4 is not on an `int64` key's path, and its five cells moved by 0.0 to 2.2 points in
throughput: the text read from -0.78 % to +0.97 %, the update from -0.17 % to +2.06 %. The closing server executes
`A`'s count for the text read within 0.1 %; run 3's server was not counted. Estimate: the cause is
code placement (confidence: medium). An `A2` arm, the same file twice, cannot show this: it reads
the noise between loads of one binary only. A rule that refutes at "outside A's spread" can fire on it.
Estimate: it did in runs 1 and 2, whose cells ran no more instructions than `A` or 0.01 % more (confidence: medium).

## 3. H5: the pages of one order's lines

`ANALYZE` over 6,000 orders, 60,106 lines, counted at `50df13917`; no later change touches
where a row lies.

| key | row | leaves | pages an order, mean | min to max |
|---|---|---|---|---|
| `(w BITS, d BITS, o BITS, n BITS)`, closing | the four columns | 882 leaves | 2.1465 pages | 1 to 4 pages |
| packed `int64`, the four columns beside it | equal width | 882 leaves | 2.1465 pages | 1 to 4 pages |
| packed `int64`, as the perf archive has it | 4 bytes narrower | 844 leaves | 2.1400 pages | 1 to 4 pages |
| packed `int64` alone | narrowest | 733 leaves | 2.1208 pages | 1 to 4 pages |
| the four columns at the opening commit, hashed | the four columns | 1,284 leaves | 11.0177 pages | 6 to 16 pages |

**Refuted as written**: the archive's packed row reads 0.3 % fewer pages, being 4 bytes
narrower, and a row of the key alone 1.2 % fewer. At an equal width the two are the same count. The equal-width table was
added after the first count was seen. Against the hashed form it replaces, a
bounded key reads 5.1 times fewer pages.

## 4. C01 and C02, at `11895e699`

10 loads of `A` and `A2`, 5 of `B`; templates `mixed`, 16 terminals; Delivery left out.
**No loss by the rule** (throughput p under 0.05, a latency p under 0.01, each p one-sided for a loss).
Both gains are inside §2's 2 % and are no gain shown.

| | C01, `A` | C01, `B` | C02, `A` | C02, `B` |
|---|---|---|---|---|
| tps | 13,132 / 13,106 tps (`A` / `A2`) | 13,368 tps, +1.89 %, p 0.78 | 13,351 / 13,247 tps | 13,517 tps, +1.67 %, p 0.995 |
| New-Order p50 / p99 | 1.457 / 8.590 ms | 1.432 / 8.261 ms | 1.047 / 4.209 ms | 1.036 / 4.117 ms |
| Payment p50 / p99 | 0.632 / 2.500 ms | 0.642 / 2.451 ms | 0.979 / 4.708 ms | 0.966 / 4.650 ms |
| Order-Status p50 / p99 | 0.795 / 3.321 ms | 0.793 / 3.372 ms | 0.411 / 1.304 ms | 0.404 / 1.299 ms |
| Stock-Level p50 / p99 | 0.708 / 2.257 ms | 0.713 / 2.258 ms | 0.428 / 1.094 ms | 0.420 / 1.064 ms |
| server CPU a transaction | 218.5 µs | 214.7 µs | 227.1 µs | 224.9 µs |

The latencies are `A`'s arm. The archive's schema packs its keys into one `int64` by hand, so it asks only
whether the milestone costs such a client, not what a bounded key gives. Each format has one
loaded volume, so a difference between two loads would read as one between the engines.
**Not executed on `2f434b801` or `b2e06c69e`**, the budget being spent. Both cut work
from a filter and an embedded key's read; that they cost C01 or C02 nothing is unverified.

## Waits (last run)

The sampled round, at 10 Hz, one more than the rounds above and in no median.

`keys`, run 4, one core, about 15 s a table (1,459 to 1,470 samples an arm):

| | int, `A` | int, `B` | bnd, `A` | bnd, `B` |
|---|---|---|---|---|
| runnable (CPU) | 77.9 % | 77.7 % | 77.5 % | 78.4 % |
| `commit.wal_flush` (Commit) | 22.1 % | 22.3 % | 22.5 % | 21.6 % |
| commit wait a write, `sys.wait_stats` | 24.2 µs | 23.8 µs | 25.3 µs | 24.6 µs |
| run-queue wait a statement, `sys.wait_stats` | 37.3 µs | 36.8 µs | 41.0 µs | 40.1 µs |

The count of commit waits is the count of updates and inserts, so the three reads have none. The run
queue holds the time: 16 sessions on one core. In this round `B` read -0.17 % (int read) to
+3.99 % (bnd update) against `A` in throughput.

C01 and C02, last round, 4 cores, 1,890 to 2,169 samples an arm:

| | C01, `A` | C01, `B` | C02, `A` | C02, `B` |
|---|---|---|---|---|
| runnable (CPU) | 55.9 % | 56.7 % | 23.8 % | 23.8 % |
| `commit.wal_flush` (Commit) | 34.2 % | 32.6 % | 21.1 % | 20.0 % |
| `app.lock_wait` (Application) | 5.9 % | 6.7 % | 54.6 % | 55.7 % |
| `io.page_read` (User I/O) | 4.0 % | 3.9 % | 0.5 % | 0.5 % |
| commit wait a transaction | 277.0 µs | 273.9 µs | 187.6 µs | 185.7 µs |
| lock wait a transaction | 77.9 µs | 86.0 µs | 712.8 µs | 700.5 µs |
| page-read wait a transaction | 114.8 µs | 92.9 µs | 8.4 µs | 7.8 µs |
| run-queue wait a transaction | 228.9 µs | 253.7 µs | 101.8 µs | 100.8 µs |
| throughput of this round | 13,061 tps | 13,002 tps | 13,329 tps | 13,537 tps |

One round an arm: `A2`, `A`'s own binary, read 69.9 µs of lock wait and 260.9 µs of run queue at C01, so
those differences are not the milestone's to claim.
The sampler shows no `ON_CPU`, CPU reading as runnable. By core: `ash_by_core` in the raw files.

## 5. What it says of the engine

- **On the closing server a bounded key costs no more than an unbounded one of the same columns**: `bnd`
  against `emb`, both on `B` in run 4, reads -0.04 % to +0.70 % in throughput and -0.76 % to -0.20 %
  in p50. One binary, so §2's floor is not in it; no rule was written for it.
- **An order's lines lie in as many pages as under a packed `int64` of an equal row** (§3). The time
  of the two was not compared.
- **A read by an embedded key still executes 39 % more instructions than one by the `int64`
  Keystone** (45,116 against 32,362) and moves 15 % fewer statements (182,736
  against 214,501 tps). Where it goes was not broken down.
- **Loading an integer whole instead of a byte at a time goes with 1.2 points of an `int64` key's
  100-row range and 4.2 of a bounded key's** (runs 2 to 3, §2's floor included). Recommendation: search
  for the same loop in the other decoders. Basis: that step. Trade-off: each find is a cell to re-measure.
- **Recommendation: a control arm of the opening source, built with its functions placed
  otherwise**, beside `A2`. Basis: §2. Trade-off: one more build and a third more loads.
