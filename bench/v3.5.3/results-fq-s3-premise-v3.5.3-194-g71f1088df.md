# FQ-S3's premise: what a templated transaction's call pays per body statement, in the server, and what a kept statement parse removes

| | |
|---|---|
| Measured | 2026-12-01 16:22 to 16:32 (KST) |
| Version | arm A `v3.5.3-194-g71f1088df` (`wf-fq`), arm B the same commit plus FQ-S3's uncommitted change (the kept statement parse) **as it stood before its review**: the commit that carries this file adds the review's three fixes (where a counter is counted, a flag for a refusal's byte, three ids cleared per body statement), and B was not rebuilt or re-measured with them |
| Binaries | `kds_server_spike` (A) and `kds_server_spike_b` (B), `build-release`, each the arm's tree **plus the spike's counters** (`archive/fq-s3-premise-v3.5.3-194-g71f1088df/spike/`, never committed to the engine, EU-R4's rule); sha256 in the archive's `bin.sha256`. Copied to `/home/ukjin/bench-runs/fq-s3/bin/` and run from there |
| Driver | `tools/fq_s3_premise.py --rounds 5 --n 3000`, one fresh server a round, a KWP client on the same host |
| Config | `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536`, port 15731 (chosen), data file on xfs (`/home/ukjin/bench-runs/fq-s3/`), server pinned to CPUs 0-7 |
| Host load | `/proc/loadavg` 9.27 before the first run of A, 3.02 after B's; **the host was shared with other sessions' builds throughout**. No quiet gate was held |
| Method | EU-S0's: counters around the dispatcher's own calls. Not interleaved: A's five rounds, then B's |
| Waits (last run) | **No section.** The cell is one client on one core read through in-thread CPU counters; the server's one wait is `idle.client`, which the sampler never samples (`sys-views.md` §6.7). ASH was not collected |
| Archive | `bench/v3.5.3/archive/fq-s3-premise-v3.5.3-194-g71f1088df/`: `arm_a.json`, `arm_b.json` (every round's sums), `arm_a_first_run.json` (A's first five rounds, run before B existed), the spike |

Units: µs of CPU a call unless a column says %. "Call CPU" is the thread's
CPU time across `CommandDispatcher::HandleCall` (the `BEGIN`, the body, the
`COMMIT`), read by `CLOCK_THREAD_CPUTIME_ID`; "process CPU" is every server
thread's on-CPU time over the cell divided by its calls
(`/proc/<pid>/task/*/schedstat`), so it adds the frame, the reply and the
log's threads. Each template's body is one statement of its kind over a
20,000-row btree; `trade4` is two keyed updates, an insert and a point read.

## 1. The premise (arm A): the shares of a call's CPU

Median of five rounds; a share is of the call CPU.

| kind | process CPU | call CPU | the call's own parse % | bind into text % | statement parse % | `exec::Compile` % | `CompileWhere` % | `CompileAssignments` % |
|---|---|---|---|---|---|---|---|---|
| point read | 10.13 | 5.40 | 4.2 | 1.3 | 23.6 | 15.2 | - | - |
| index read | 13.83 | 8.61 | 2.6 | 0.9 | 15.3 | 12.6 | - | - |
| a join on a key | 13.53 | 8.38 | 2.7 | 1.0 | 29.0 | 21.9 | - | - |
| keyed update | 9.23 | 5.38 | 3.5 | 1.0 | 21.4 | - | 2.9 | 4.8 |
| index update | 14.15 | 9.96 | 2.0 | 0.6 | 12.6 | - | 1.8 | 2.6 |
| keyed delete | 7.51 | 3.89 | 4.6 | 1.2 | 19.8 | - | 4.1 | - |
| `INSERT ... VALUES` | 7.31 | 3.64 | 5.6 | 1.5 | 17.1 | not separable | - | - |
| `trade4` | 27.02 | 20.48 | 1.8 | 1.3 | 24.5 | 4.4 | 2.0 | 2.9 |

A's first run (five other rounds, `arm_a_first_run.json`) reads within 3 %
of these in every call-CPU cell and within 1.5 points in every share.

**Against FQ-Q4's 5 % line** (the compile of a kind, of its server CPU):

- **The statement parse is over the line in every kind** (12.6 % to 29.0 %).
  This is the row FQ-S2 cut and FQ-S3 builds (§2).
- **The compile is over the line for the three reads** (12.6 %, 15.2 %,
  21.9 %) **and for the keyed update** (7.7 %, `CompileWhere` and
  `CompileAssignments` together).
- **Under the line: the index update (4.4 %) and the keyed delete (4.1 %).**
  The timers' own cost (EU-S0 §7: about 0.06 µs a timed call) is inside
  these figures, so they are upper bounds.
- **The `INSERT` has no separable compile** and is not judged.
- The bind of arguments into text is 0.6 % to 1.5 %: not a lever.

The denominator is the call, which holds a `BEGIN` and a `COMMIT` a
statement of an explicit transaction does not pay again; of the statement
alone each share is larger. No figure here is of a scenario's mix.

## 2. The kept statement parse (arm B against arm A)

Call CPU, minimum / median / maximum of five rounds.

| kind | A | B | B/A (medians) | process CPU A | B | B/A |
|---|---|---|---|---|---|---|
| point read | 5.28 / 5.40 / 5.51 | 3.05 / 4.43 / 4.56 | 0.820 | 10.13 | 8.95 | 0.883 |
| index read | 8.47 / 8.61 / 8.83 | 5.69 / 7.72 / 7.88 | 0.897 | 13.83 | 12.57 | 0.909 |
| a join on a key | 8.34 / 8.38 / 8.56 | 4.05 / 6.25 / 6.39 | 0.746 | 13.53 | 10.92 | 0.807 |
| keyed update | 5.30 / 5.38 / 5.41 | 3.91 / 4.24 / 4.27 | 0.789 | 9.23 | 7.90 | 0.856 |
| index update | 9.66 / 9.96 / 10.08 | 7.90 / 8.50 / 8.66 | 0.853 | 14.15 | 12.32 | 0.871 |
| keyed delete | 3.78 / 3.89 / 3.96 | 3.06 / 3.29 / 3.34 | 0.847 | 7.51 | 6.78 | 0.902 |
| `INSERT ... VALUES` | 3.55 / 3.64 / 3.68 | 3.10 / 3.31 / 3.35 | 0.908 | 7.31 | 6.81 | 0.932 |
| `trade4` | 20.12 / 20.48 / 20.68 | 15.85 / 15.97 / 16.11 | 0.780 | 27.02 | 21.91 | 0.811 |

The parts, µs a call (medians): the statement parse goes from 0.62 to 2.45
(A) to 0.00 (B) and the bind from 0.05 to 0.08 (A) to 0.17 to 0.33 (B: the
text, each argument read as a literal, the kept parse's bind); `trade4`'s
four statements pay 5.00 of parse in A and 1.03 of bind in B. The rest of
the difference is the parse against the AST's copy with its holes filled
(`BoundStatement::Materialize`), which has no counter here.

**Delta against this engine's own previous number for the shape**: arm A is
it - the same statements, the same driver, the base commit. There is no
earlier in-server figure for a template's call (FQ-S0's were in-process and
of an autocommit statement).

**Reading.** A call's CPU falls 9 % to 25 % by kind, 22 % for the
four-statement body, and the server process's by 7 % to 19 %. B's minima
in the three reads (3.05, 5.69, 4.05) are one round well below the other
four: this host is P/E hybrid and a round's thread can sit on a faster
core, so the medians are the figures and the minima are not claimed.
**After the kept parse the compile's share of what is left** is 16.7 %
(point read), 12.8 % (index read), 27.2 % (join), 9.2 % (keyed update),
4.8 % (index update), 4.7 % (keyed delete): the same verdict against the
line as §1, with the reads' compile now the largest counted part of a call.

## 3. What was not measured

- **No interleaving and no quiet host**: A's rounds ran before B's, under
  another session's load. The differences in §2 are 3 to 8 times A's own
  run-to-run spread (3 %); a difference inside 3 % would not be readable
  here.
- **The spike's own cost**: B runs fewer timed calls than A (no parse), so
  B is favoured by about one timer a statement, 0.06 µs (EU-S0 §7), 1 % to
  2 % of a call.
- **Above one core, a durable rung, a scenario's mix, a body's waits**: not
  run. The close's measurement (`workorder-fq-templated-transaction.md` §7)
  is where a call is set against named statements in an explicit
  transaction.
- **`Materialize` alone, the name resolution, the plan lookup**: no counter.
