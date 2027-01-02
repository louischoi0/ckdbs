# IO-AE-001-S4 - `WARM` against one `SELECT` and eight, its budget and its heat

[measured] **The first bar is not met.** On a rested drive, 64 keys, 4 cores, 10 device reads of lead, one `WARM` gives the writer a p50 of **0.30, 0.34 and 0.34** of one `SELECT`'s
(1,201 to 1,582 µs against 3,988 to 4,697), far past the 5 % asked. It leaves **0.49, 0.59 and 0.68** of its reads on a core, where the bar asks for at most half in each pair.
The bar asks for both. Its consequence, as marked in S2: S5 withdraws the verb. The miss is narrow: with the warms' own copies left out of the count, the pair that still fails reads 0.52 (§1).

**H6 holds on a real reactor**: by `strace`, no blocking page read on a reactor under 350 `WARM`s on either backend, the queue full or not, against 37 under five cold `UPDATE`s.

**With twice the lead both halves hold in six pairs of six** (p50 0.21 to 0.33, reads 0.14 to 0.38). That mount was not gated, by an error of the rig's, and decides nothing.

Order: `instructions/v3.7.0/workorder-io-ae-001-a-key-warmed-ahead.md`, S4; the bars are its §4a.

## Stamp

| | |
|---|---|
| Worktree | `wf-io-ae-001` at `55edb2139` (`v3.7.11-84-g55edb2139`); the rig's changes uncommitted at the time, committed with this file |
| Server | `Release`, built at that commit and copied; sha256 `b5a4df7856a4486c...`. The budget mount and the smoke run used a second build with `probe.patch` over it (`382253698352a86a...`): two words of a mapped file set the hint budget and the usage a hinted page enters at. The patch is not in the engine |
| Method | **`DEV-GATED`** (order Q8), once a mount, looser than `bench/README.md` as S1's was. **Kept by the gated and the budget mounts; not by the main mount**, which is `DEV-ASIS` (below) |
| Device | the host's NVMe, xfs. The probe's p50 before and after: main 88.8 and 49.6 µs, budget 46.4 and 46.5, gated 45.8 and 52.3 |
| Host | the ukjin workstation; server on CPUs 0 to 3, sessions on 4 to 6 and 8 to 15. Load before a mount 1.40, 1.78 and 3.16 (the run's own mount before it), no build or test beside it; each slice has its `loadavg` |
| Durability | `relaxed`; `/g` arms `group` |
| Shape | S1's file and cells at `cores = 4`: 900,000 rows, 1,008 MiB, pool 16,384 frames, a memory-limited scope, `disk_queue = thread`. The gap is 10 device reads unless named |
| Window | 2027-01-01 05:23:48 to 05:44:04 (KST) under `mlock measure`, then two runs of `reply.py` and one of `nowait.py`; no wait for the lock |
| Budget | about 24 of 25 minutes: builds 1.3, smoke and H6 about 2, mounts 20.3, `reply.py` under 0.5 |
| Rule | `archive/io-ae-001-s4/rule.md`, written before the first measured slice and amended, dated, before the gated mount |
| Raw | `archive/io-ae-001-s4/`: `*-slices.jsonl` (every percentile, p0 and p25 included, waits, ASH, `warm_*`), logs, `read.py` and its output `read.txt`, which has every pair |
| Suite | not executed; no build input changed since S3's green run |

**Three mounts.** *main*: every arm, 6 open and 4 closed rounds. *budget*: the probe build, 4 rounds. *gated*: the deciding pairs again, 4 rounds.

**[error] The main mount was not gated.** The rig takes its first probe as the rested rate, and that probe read 88.8 µs against a rested 46 to 49. Every lead there was about 0.89 ms, not 0.46, and every open interval as long again.
Its figures are read beside the gated ones and decide nothing. The rig now takes the rested rate as `--rested-us`.

**Cut.** The closed neighbours, K = 1 and the lead of 100 were not run again gated: no room in the budget. A `WARM` on `disk_queue = ring` has H6's trace and no figure. H4 and H7 are S5's.

## 1. The first bar: K = 64, one `WARM` against one `SELECT`

| mount | round | writer p50, `WARM` / `SELECT` | reads on a core a batch | reading |
|---|---|---|---|---|
| gated | 1 | 1,201 / 3,988 µs, 0.30 | 27.7 / 56.1 reads, 0.49 | both halves hold |
| gated | 2 | 1,376 / 3,997 µs, 0.34 | 33.1 / 56.0 reads, **0.59** | the reads do not |
| gated | 3 | 1,582 / 4,697 µs, 0.34 | 38.2 / 56.1 reads, **0.68** | the reads do not |
| gated | 4 | 2,168 / 5,350 µs, 0.41 | 45.5 / 57.6 reads, 0.79 | void: the `SELECT` slice left batches unsent |
| main, not gated | 1 to 6 | 0.21, 0.30, 0.28, 0.25, 0.27, 0.33 | 0.25, 0.18, 0.19, 0.16, 0.14, 0.38 | both hold in six |

- **The count is the instance's**, as the bar has it: a copy a `WARM` makes out of the operating system's cache, for a page it did not park for, is in it, as a `SELECT`'s is. The writer's own reads (every fault less the warm's, `read.py`) are 14.4, 23.5 and 29.4 a batch in rounds 1 to 3, the rest the warm's copies.
  Against the `SELECT`'s whole 56 that is 0.26, 0.42 and **0.52**: round 3 fails on that count too, round 2 does not.
- **The count is not the time**: `io.page_read`, parks in it, is 57, 163 and 302 ms a slice against one `SELECT`'s 840, 659 and 1,104. The bar is on the count.
- **How it falls short.** The keys a warm has not brought in when the writer starts, the writer reads itself. In round 3 the warms named 8,768 keys and brought in 3,680 pages; 12 % of keys are resident anyway.
- **What uses up the lead** `[hypothesis]`. *The reply*: a 64-key `WARM` is answered in 0.49 to 0.53 ms at the p50 in the gated mount, all of the 0.46 ms of lead. `reply.py` (one core) places most of that in the idle host: a `WARM` of 64 keys
  let go at the bind, which asks for nothing, takes 604 µs after 3.7 ms of idle and 857 after 29, and one of 64 cold keys 168 µs when sent every 3 ms. *The wait*: a warm copies nothing in until every page of its pass is read.
- **Neither the budget nor the queue's width is shown to bound it.** No hint was refused in the gated mount at K = 64. And the queue is not what reads most pages: at a budget of 8 (round 1) the warms had 1,305 reads taken by it and brought in 6,398 pages, more than at 64.
  **The refused `RWF_NOWAIT` read itself starts the device's read**, on this kernel and xfs (`nowait.py`, no server: 64 cold pages all refused in about 0.24 ms, and with nothing else asking, all 64 served by 0.5 ms in three trials and by 1.1 in the fourth). `[hypothesis]` So a warm's 64 are under way after its first pass whatever the queue takes.
- **At a lead of 100 reads the verb gives the writer nothing over one `SELECT`** (main mount): p50 1,152 to 1,242 against 1,151 to 1,327 µs, ratios 0.89 to 1.03 in five rounds, and 10.39 in one where the warm's slice stalled. One `SELECT` then has the time to read its keys in turn.
  It still makes 48.5 to 49.4 reads a batch on its core; the `WARM` arm's are 0.14 to 0.20 of that in five rounds and 0.56 in the stalled one.
- Against eight `SELECT`s sharing the keys (main): p50 0.58 to 0.86 in six rounds, from one connection; reads on a core 0.65 to 1.49, more in two of the six.

## 2. The neighbours: point reads on the writer's core, K = 8

| mount | arms | point p50, by round | reading |
|---|---|---|---|
| gated | W10 / A, paced | 0.97, void, void, **2.54** | worse in one of two valid pairs |
| main, not gated | W10 / A, paced | 0.69, 0.83, 0.92, 0.93, 0.92, 0.95 | no worse in six |
| main, not gated | TW / TA, back to back | void, 13.33, 1.11, 35.71 | worse in each valid pair |

- **The void rounds** (a base with batches unsent) read 1.33 and 1.00: the first is worse too.
- **At K = 1**, which the rule does not read, the paced point p50 is worse in four of five valid rounds of the main mount (2.54, 1.22, 1.23, 0.78, 1.15), with the writer's p50 at 0.79 to 1.16: for one key the writer gains nothing steady. The mount decides nothing.
- **By the rule the paced cost is there**: round 4, 637 against 251 µs. That slice holds a stall of 1.2 s, and its warms asked the device 18,402 times for 8,736 keys and dropped 1,068 after eight passes. `[hypothesis]` Pages read
  for a warm left the operating system's cache, which the scope limits, before the warm copied them in.
- **The rule then puts the default budget below 64.** That is not followed in §4, and no paced K = 8 slice ran at a lower budget. Back to back a lower one does not remove it: the point p50 is 17.1 ms at a budget of 8, 10.4 at 16, 5.7 at 64 and 7.0 at 256.
- Back to back the writer outruns its base in three rounds of four and the point readers pay in ms, as beside S1's `SELECT`s.

## 3. Throughput, back to back (main, not gated)

| K | `WARM` / nothing asked, by round | `WARM` / `SELECT` asked | writer's p50, `WARM` / nothing asked |
|---|---|---|---|
| 1 | 2.11, 3.08, 1.71, 0.88 | 1.73, 2.98, 1.47, 1.00 | 24 to 25 / 80 to 111 µs |
| 8 | 21.29, 1.17, 2.99, 0.80 | 0.66, 1.93, 0.89, 0.63 (eight `SELECT`s) | 89 to 265 / 645 to 820 µs |
| 8, commits wait for their sync (budget mount, gated) | 0.72, 2.18, 1.08, 0.26 | - | 423 to 513 / 854 to 1,085 µs |

**No throughput gain is shown**: each row has a round under 1. The writer's p50 falls in every round, to 0.14 to 0.41 of its base, and under `group` to 0.39 to 0.55. p99 decides nothing, as in S1.

## 4. The budget and the heat (budget mount, gated, medians of 4 rounds)

| budget | K = 64, paced: writer p50 | reads on a core a batch | of them the writer's own | hints refused, 4 rounds | K = 8, back to back |
|---|---|---|---|---|---|
| 8 | 1,894 µs | 49.6 reads | 11.8 reads | 1,175 hints | 981 a second |
| 16 | 1,452 µs | 47.2 reads | 13.4 reads | 932 hints | 1,392 a second |
| 32 | 1,347 µs | 38.8 reads | 16.3 reads | 683 hints | not run |
| **64, as built** | 1,329 µs | 28.8 reads | 18.1 reads | 336 hints | 1,233 a second |
| 256 | not run | - | - | - | 1,895 a second |

- One round of four at 16 and one at 32 has batches unsent and is in the medians. Without them 16 reads 1,350 µs and 32 reads 1,340 µs.
- By the rule 32 is the smallest budget that holds the p50, and 16 is once the invalid rounds are left out. The 10 more reads a batch on a core at 32 are the warms' own copies: the writer's own do not rise as the budget falls.
- The closed column's rounds spread over 1.6 to 5 times and order nothing; the rule's 5 % picks 256 there.
- **64 would stay, as built and not as the rule has it**: the rule's two readings disagree, and §2's asks for less than 64. No case for a configuration key was found; nothing above 64 ran at K = 64.
- **Heat: usage 1 would stay (Q6 (a)).** Entering at 0, 551 pages of 178,487 left the pool unused back to back, against 89 of 185,337, with a writer's p50 of 1,452 against 1,329 µs at K = 64.

## 5. H6, by `strace` (not timed)

| backend | warms | `pread64` on reactors | `preadv2` with `RWF_NOWAIT` | hints refused |
|---|---|---|---|---|
| thread | 30 of 8 keys, one at a time | 0 calls | 767 calls | 0 hints |
| thread | 320 of 128 keys, 16 sessions | 0 calls | 74,768 calls | 394 hints |
| ring | 30 of 8 keys, one at a time | 0 calls | 767 calls | 0 hints |
| ring | 320 of 128 keys, 16 sessions | 0 calls | 74,304 calls | 703 hints |
| either | none; five `UPDATE`s of 8 cold keys | 37 calls | 0 calls | - |

It is also the first run of a warm through the whole engine on B-ring. The thread rows are from the session's output, not from a kept log; `h6.py` makes them again.

## Waits (last round)

ASH at 100 ms, times from `sys.wait_stats`' instance rows over 4 s, `idle.*` and `cpu.on_cpu` left out. A selection; the rest is in `read.txt`.

| slice | page reads | parks, statements' + warms' | other waits | ASH samples: on CPU / `io.page_read` |
|---|---|---|---|---|
| gated A, K = 8 | 7,737 reads, 1,004 ms | 0 + 0 parks | `sched.run_queue` 245 ms | 44 / 0 samples |
| gated W10, K = 8 | 5,638 reads, 7,643 ms | 0 + 3,289 parks | `sched.run_queue` 2,862 ms | 45 / 66 samples |
| gated O10, K = 64 | 6,858 reads, 2,586 ms | 864 + 0 parks | `sched.run_queue` 3,464 ms | 49 / 9 samples |
| gated W10, K = 64 | 6,434 reads, 391 ms | 0 + 203 parks | `sched.run_queue` 276 ms, `sysio.checkpoint` 157 ms | 44 / 4 samples |
| budget TA/g, K = 8 | 30,443 reads, 1,789 ms | 0 + 0 parks | `commit.wal_flush` 1,048 ms | 30 / 0 samples |
| budget TW/g, K = 8 | 2,775 reads, 3,271 ms | 0 + 1,328 parks | `commit.wal_flush` 3,292 ms, `sysio.checkpoint` 2,439 ms | 38 / 28 samples |

Not collected: `sys.wait_histogram`, `sys.lock_waits`, server CPU, either view by core.

## Insight

A warm's worth is set by its lead. With 0.46 ms the warms brought in a page for 65, 52 and 42 % of the keys they named, about 88 % being the most there is to bring; with 0.89 ms for 83 to 87 % in five rounds of six and 69 % in the sixth; and with 8.9 ms a plain `SELECT`, which takes 4.9 to 6.0 ms, has read them all. What inside the warm takes the time was not separated (§1).

## What this does not say

- Nothing at C01 to C04 (order §1.3), and nothing of an application: the workload is CLA's.
- Nothing of B-ring's speed. **Whether the bar holds there, or with more reader threads, was not measured**, and §1 gives no reason to expect it from the width alone.
