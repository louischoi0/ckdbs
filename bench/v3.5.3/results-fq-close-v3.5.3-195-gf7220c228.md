# FQ's close: a statement outside any template, base against head; and a template's call against the same statements in an explicit transaction

| | |
|---|---|
| Measured | 2026-12-01 16:54 to 16:55 (KST), by the host's clock at the first and last load reading |
| Version | head `v3.5.3-195-gf7220c228` (`wf-fq`, FQ-S3's commit); base `e960a182b` (`wf-fq`'s merge of `dev` that FQ-S1 was built from: FQ's whole engine change is `e960a182b..f7220c228`; FQ-S0 before it added a bench file only) |
| Binaries | `kds_server_a` (base, built from a `git archive` of `e960a182b` under `/home/ukjin/bench-runs/fq-close/src-a/`) and `kds_server_b` (head, the worktree's `build-release`), both Release, no counters; sha256 in the archive's `bin.sha256`; copied to `/home/ukjin/bench-runs/fq-close/bin/` and run from there |
| Drivers | §1 `tools/fo_close.py --rounds 8 --n 3000` (FO's close driver, its two binaries FQ's); §2 `tools/fq_close.py --rounds 5 --n 3000`, at `--cores 1` and `--cores 4` |
| Config | `durability = relaxed`, `buffer_pool_frames = 65536`, ports 15751, 15741, 15742 (chosen), data files on xfs under `/home/ukjin/bench-runs/fq-close/`, server pinned to CPUs 0-7, one client on the same host |
| Host load | `/proc/loadavg` 1-minute: 3.24 before, 3.17 between §1 and §2, 3.07 after. **The host was shared** (other sessions idle or building); no quiet gate was held |
| Time | inside the milestone's hour, the two builds included; not timed apart |
| Cut to fit | one client only (no concurrent callers at `cores = 4`); one rung (`relaxed`: no commit waits a sync, so no latency here holds a sync); one body (two keyed updates, an insert, a point read); **the single-write pipelined arm of §7 was not run** - the reference client sends a named statement and reads its answer, so "named" is six round trips, not one write of six frames |
| Archive | `bench/v3.5.3/archive/fq-close-v3.5.3-195-gf7220c228/`: `r7.log` (every round of §1), `t_c1.json`, `t_c4.json` (every transaction's latency, each round's CPU, the last round's `sys.ash` and `sys.wait_stats` as read), `waits_last_round_decoded.json`, the load readings |

Units: µs. "Server CPU" is every server thread's on-CPU time over a cell
divided by its statements (§1) or transactions (§2)
(`/proc/<pid>/task/*/schedstat`). Latency is the client's, per transaction,
over loopback, a Python client's own time included.

## 1. FQ-R7: a statement outside any template (no template registered)

Interleaved A/B, a fresh server per arm and round, autocommit text
statements over a 20,000-row btree. Server CPU per statement.

| cell | A: min / median / max of 8 rounds | B: min / median / max | B/A (medians) | median of the 8 paired B/A |
|---|---|---|---|---|
| point read | 7.11 / 7.39 / 7.54 | 7.06 / 7.37 / 7.45 | 0.997 | 0.999 |
| keyed update | 7.48 / 7.50 / 7.55 | 7.34 / 7.49 / 7.55 | 0.998 | 0.997 |
| single-row insert | 5.90 / 5.95 / 6.07 | 5.91 / 6.03 / 6.08 | 1.013 | 0.999 |

**Reading.** The read and the update are inside 0.3 %. The insert's medians
differ by 1.3 %, with A's own rounds spanning 2.9 % (5.90 to 6.07), B's
range the same but for 0.01, and the paired ratio's median at 0.999 (five
rounds of eight between 0.992 and 1.000, three between 1.022 and 1.029).
**No difference is readable at this floor**: a cost under about 3 % on the
insert would not show here, and none over it does. FQ's code on a
statement outside a call is one null test of the session's call pointer at
the statement's exit and one more term in `HandleSelect`'s `keepable`.

The driver's two extra cells (a `PLAN` clause restating the plan, B only:
read 10.16, update 8.37) are FO's and say nothing of FQ.

**Delta against the engine's previous number for the shape**: arm A is it.
FO's close read the same three cells' A arm, on its own base, at 7.26, 7.50
and 5.94 (`results-fo-close-v3.5.3-27-g0d1a6cb1b.md`, its table), on
another day's host; no ratio is taken across the two files.

## 2. A template's call against the same statements in an explicit transaction (head only)

One transaction: two keyed updates, an insert, a point read. `call`:
`CALL fq_trade4(a, b, c)`, one statement. `named`: `BEGIN`, four named
statements parsed once and bound by value, `COMMIT`. `text`: the same as
text. Rounds interleave the arms; 15,000 transactions an arm.

### cores = 1

| arm | round trips | p0 | p25 | p50 | p75 | p90 | p99 | p100 | server CPU per transaction: min / median / max of 5 rounds |
|---|---|---|---|---|---|---|---|---|---|
| call | 1 | 29 | 32 | 32 | 33 | 34 | 45 | 146 | 14.98 / 19.31 / 19.67 |
| named | 6 | 77 | 83 | 84 | 85 | 88 | 109 | 1254 | 34.14 / 35.48 / 36.77 |
| text | 6 | 87 | 91 | 92 | 94 | 95 | 109 | 895 | 42.91 / 43.52 / 44.14 |

### cores = 4 (one client: one core runs it)

| arm | round trips | p0 | p25 | p50 | p75 | p90 | p99 | p100 | server CPU per transaction: min / median / max of 5 rounds |
|---|---|---|---|---|---|---|---|---|---|
| call | 1 | 32 | 34 | 35 | 36 | 37 | 49 | 309 | 21.14 / 21.91 / 21.99 |
| named | 6 | 80 | 85 | 86 | 87 | 89 | 102 | 1448 | 37.52 / 39.25 / 40.76 |
| text | 6 | 90 | 94 | 95 | 97 | 99 | 111 | 1692 | 45.66 / 47.60 / 47.83 |

**The fifth round is the sampler's** (`ash_interval_ms = 100`, "Waits"
below) **and reads above the other four in five of six cells**: at one core
19.67, 36.77 and 44.14 against the four's maxima of 19.39, 36.21 and 43.92;
at four cores 21.93 (inside), 40.76 and 47.83 against 21.99, 39.59 and
47.65. It is in the tables' ranges and medians above. **Over the four
rounds without it the medians are** 19.13, 35.39, 43.46 at one core and
21.80, 39.02, 46.67 at four, and the ratios below are theirs. The latency
percentiles are over all five rounds: the archive keeps each arm's samples
pooled, so the sampler's round cannot be taken out of them.

**Reading.** At one core a call's server CPU is 0.54 of the named
transaction's and 0.44 of the text one's (19.13 against 35.39 and 43.46),
and its p50 0.38 of the named one's (32 against 84), p99 0.41 (45 against
109); at four cores 0.56 of the named one's CPU, 0.47 of the text one's,
and 0.41 of the p50. **What the call
removes is five of six round trips** - each a frame read, a dispatch and a
reply written - and against text, the parses: the named arm already keeps
its parses (EA) and its point read's chain (EU), which a call's point read
does not (KG-490), so the call's remaining CPU holds four compiles the
named arm pays three of. `call`'s minimum of 14.98 at one core is one round
on a faster core (the host is P/E hybrid); the median is the figure.
**The latencies are a loopback Python client's**: the 52 µs between `call`
and `named` at p50 is five round trips of that client, and over a network
each round trip adds its own time to `named` and `text` only.

**Delta against the engine's previous number for the shape**: none exists;
no earlier file runs a template's call. FQ-S3's premise
(`results-fq-s3-premise-v3.5.3-194-g71f1088df.md`) read the same body's
call at 27.02 (before the kept parse) and 21.91 (after) on spiked binaries
and another table set; this file's 19.31 is a plain binary's and is not set
beside them as a ratio.

## Waits (last run)

The fifth round of each core count, its server at `ash_interval_ms = 100`,
read once at the round's end (the whole run of that server: the load, the
warm calls and the three arms; **not a delta over one arm's window**, so
the arms are not told apart).

| | cores = 1 | cores = 4 |
|---|---|---|
| `sys.ash` samples, `late` | 5, 0 | 4, 0 |
| by core, state, event, class | core 0, `RUNNABLE`, `cpu.on_cpu`, CPU: 5 | core 1, `RUNNABLE`, `cpu.on_cpu`, CPU: 4 |
| `sys.wait_stats`, every event with a nonzero total | `cpu.on_cpu` 200,295 µs; `sched.run_queue` 41,645 waits, 3,822 µs, max 1,138 µs | `cpu.on_cpu` 222,416 µs; `sched.run_queue` 41,649 waits, 6,213 µs, max 1,386 µs (core 1: 41,646 waits) |
| lock, I/O and commit events | all zero | all zero |

One client at `relaxed` waits for nothing but its own turn: no lock wait,
no page read, no commit wait. The sampler shows CPU as `RUNNABLE` and never
samples `idle.client` (`sys-views.md` §6.7), which is where a single
client's server spends the time between frames. The round's CPU per
transaction is reported beside the others in §2. `sys.lock_waits` and
`sys.meta`'s `ash_busy` were not read.

## What was not measured

- Concurrent callers, a durable rung, a body that waits on a row, a body
  of reads through an index or a join, a network between client and server.
- The single-write pipelined named arm (above).
- The compile's share of a call after FQ-S3 on a plain binary (the premise
  file reads it on a spiked one).
