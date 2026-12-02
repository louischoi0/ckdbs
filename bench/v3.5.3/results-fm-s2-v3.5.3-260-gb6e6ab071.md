# FM-S2: the point statement's fixed cost - the entries sum to 0.7 to 1.4 us, 3 to 6 % of the point read each was measured on, none is resolvable here, and the statement's own ON_CPU figure puts a heap's one-row INSERT 35 % above its btree twin's

**Thesis.** On the opening commit's binary (`5bb512ce6`), driven from
`wf-fm` at `b6e6ab071` (`v3.5.3-260-gb6e6ab071`) plus this stage's change to
the driver: (1) **the statement's own `sys.statement_stats` row has a
narrower same-bytes null than the process's CPU on three of the four cells**:
a point read is 103.9 us of `cpu_us` a call against 381.0 us of the
process's CPU a statement, and the null on it is +0.5 % (the process
figure's -1.0 %; FM-S0's -7.6 %); `update1`'s is the exception, +8.9 %
against +5.0 %. `cpu_us` is the statement's ON_CPU time by the engine's
monotonic clock - wall time inside its task's polls less its booked waits
(`sys-views.md` §6.1, `wait-events.md` `cpu.on_cpu`) - not thread CPU: it
leaves out the protocol's path outside the statement and the server's idle
burn between statements (FM-S1: 81-94 ms a second, about 95-110 us of a
point statement's 1.16 ms of block wall time), and it counts any time the
OS gave the reactor's CPU to another thread inside a poll, every server
thread being pinned to that one CPU.
(2) **The S2 entries, summed by their own figures for a point read, come to
0.66 to 1.42 us; each a fraction of the read it was measured on (20-33 us at
DE, DF, CX and DC; 6.5-8 us at EB), they sum to 3.1 % to 5.7 %** (§2), read
at different commits with overlapping bases. None is resolvable here: the
per-call null on the median is +0.5 %, but the point cell's rounds range
75.6-108.5 us on A, and no older binary was built.
(3) **A heap's one-row INSERT is 128.5 us of `cpu_us` a call against its
btree twin's 95.4 us, +35 % on A and +37 % on C**, every heap round above
every btree round on both arms, while the two arms' nulls on those cells are
-2.4 % and -0.6 %. This is KG-395's direction (FM-S3's entry, +15 % of
server CPU at DN's close), larger, on a different twin and not interleaved:
DN paired the two relations in one round on one server, each with a
secondary index and a named key; here neither has a secondary index, the key
is issued, and the btree cell's eight rounds ran before the heap cell's, so
a drift between the two cells is not excluded by the A/C null. In the
process's CPU it reads +6.8 % and +10.3 %, which FM-S0's per-statement null
(-6.8 % on the same cell) could not tell apart.

| field | value |
|---|---|
| date executed | 2026-12-01 16:37:57-16:39:41 UTC |
| worktree, branch | `wf-fm` at `b6e6ab071`, the driver's `shape_cost` uncommitted at the run and committed with this file |
| binary | the opening commit's (FM-S0: `5bb512ce6` with the host's Android diff, `Release`, sha256 `2482280d...5666`) |
| arms | A, and C a byte copy of A; `cores = 1`; reactors on CPUs 2 and 3 swapped every round; arm order alternated; driver on CPUs 0-1; every block started once the server's CPU moved less than 15 ms in 100 ms (0 of 68 waits at the 5 s limit, the 4 last-run servers' included; the idle burn is 8-9 ms in 100 ms, so the wait passes at its first look and screens out only residue above about 6 ms in 100 ms) |
| work order | `instructions/v3.2.0/workorder-fm-costs-never-located.md` §4, FM-S2 |
| driver | `tools/fm_s0.py --rounds 8 --n 10000 --k 400 --k-point 2000 --cells point,insert1,hinsert1,update1` |
| device | `$HOME/bench-runs/fm/s2/` (`/dev/block/dm-60`, f2fs) |
| host | as FM-S0: aarch64 under PRoot, 4 CPUs in the affinity, no `perf`, no PMU, no valgrind |
| PostgreSQL floor | not measured: no PostgreSQL on this host |
| raw | `archive/fm-s2-v3.5.3-260-gb6e6ab071/s2.json` |

## 1. Per statement, two figures (median of 8 rounds; 2,000 point reads or 400 writes a block)

| cell | process CPU us: A / C / C - A | `cpu_us` a call: A [rounds] | `cpu_us` a call: C [rounds] | C - A | `compile_us` a call: A / C |
|---|---|---|---|---|---|
| `point` | 381.0 us / 377.3 us / -1.0 % | 103.9 us [75.6-108.5] | 104.4 us [95.1-110.8] | +0.5 % | 44.5 us / 45.0 us |
| `insert1` (btree) | 392.8 us / 370.5 us / -5.7 % | 95.4 us [90.2-107.7] | 93.1 us [84.5-109.9] | -2.4 % | NULL |
| `hinsert1` (HEAP twin) | 419.3 us / 408.8 us / -2.5 % | 128.5 us [113.7-144.8] | 127.8 us [117.9-139.2] | -0.6 % | NULL |
| `update1` | 382.7 us / 402.0 us / +5.0 % | 104.3 us [94.5-117.8] | 113.5 us [92.4-139.2] | +8.9 % | 39.6 us / 42.6 us |

Client latency, A, p0 / p25 / p50 / p95 / p99: `point` 543.0 / 696.3 / 932.5 /
1,969.1 / 5,150.4 us; `insert1` 475.3 / 635.5 / 787.6 / 2,106.6 / 5,173.6 us;
`hinsert1` 508.0 / 672.7 / 789.8 / 2,061.3 / 4,630.0 us; `update1` 486.6 /
639.7 / 762.9 / 2,054.8 / 4,721.0 us.

- `compile_us` is NULL on an `INSERT` (the view leaves it NULL where the
  engine did not count it), and 43 % of a point read's `cpu_us` (a ratio of
  two clocks: `compile_us` is a span from the call's head, not ON_CPU).
- **The heap against the btree**, round by round on A: 1.36, 1.36, 1.35, 1.26,
  1.31, 1.22, 1.47, 1.20 (the two cells run one after the other, not
  interleaved, so these pair round r of one cell with round r of the other;
  the heap's lowest round, 113.7 us, is above the btree's highest, 107.7 us,
  and on C 117.9 us against 109.9 us). The cost is the Keystone index every
  heap maintains, by the entry's account; with no counters the place is not
  named. The twin is not DN's: here `id int64 PRIMARY KEY ... HEAP` against
  `id int64 ... BTREE`, no secondary index, the key issued.
- `update1`'s null (+8.9 %) is the widest of the four; the round ranges
  overlap whole.

## 2. The entries against one point read

Each figure is the entry's own, measured at its own close against the point
read of that run: 20 to 33 us of server CPU for DE, DF, CX and DC, 6.5 to
8 us for EB (FX's close, later: 6.65 us). An absolute sum mixes those bases,
so each is also given as a share of its own read. They were taken against
different opening commits and are not shown additive; KG-293's delta is
KG-218's cost (both DF-S1's, by the CX bisect), so one of the two is counted.

| entry | what | a point read: us | of its own read |
|---|---|---|---|
| KG-094 | DE's per-statement code, a resident point `SELECT` | +0.2 to +0.4 us | of 20-24 us: 0.8 to 2.0 % |
| KG-218 / KG-293 | DF-S1's cost columns | +0.27 to +0.54 us (KG-218), or +0.4 to +0.8 us (KG-293's run) | of 21.2 us (the bisect's point read): 1.3 to 2.5 %; or the entry's 1.2 to 2.0 % of 27-33 us |
| KG-227 | DF-S2..S4, a tuple key read | +0.07 us | of 20.85 us: 0.3 % |
| KG-356 | DC, a read without the clause | +0.10 to +0.13 us | of 20.4 us: 0.5 to 0.6 % |
| KG-440 | EB, a btree's tuple key | about 0.02 us | the entry's 0.3 % of 6.5-8 us |
| **sum** | | **+0.66 to +1.16 us with KG-218's range, +0.79 to +1.42 us with KG-293's** | **3.2 to 5.7 % with KG-218's, 3.1 to 5.2 % with KG-293's** |
| KG-234 | DF-S2..S4, an index-served read | +0.18 us (an index read, not this one) | of 24.05 us: 0.7 % |
| KG-112 | BJ, a literal point `UPDATE` | +0.25 to +0.70 us (a write) | the entry's 0.5 to 1.3 % |
| KG-187, KG-403, KG-434 | a latched lookup a writer; O(hints) a heap insert with low named keys; the other key forms' tests | no figure in the entry (KG-434: 13 of 14 phases inside its control) | |

On this host a point read is 103.9 us of `cpu_us`; if the shares carried
across hosts and clocks (not shown), the sum would be about 3.2 to 5.9 us
here, inside the point cell's round range but outside its median null. Telling an entry's
delta here would need the two binaries the entry names, built for this host
(641 s each, the Android diff re-fitted to each), and rounds enough to narrow
a 75-110 us range: not run.

## 3. Waits (last run)

A third server with `ash_interval_ms = 100`, `sys.wait_stats` read before and
after the window (core 0):

| cell | window | `sys.ash` (the server's life, preload included) | `cpu.on_cpu` us | `sched.run_queue`: count / us |
|---|---|---|---|---|
| `point` | 2.172 s | RUNNABLE / cpu.on_cpu 9 | 238,728 us | 2,002 / 27,859 us |
| `insert1` | 0.403 s | RUNNABLE / cpu.on_cpu 2 | 45,258 us | 402 / 10,751 us |
| `hinsert1` | 0.413 s | RUNNABLE / cpu.on_cpu 2 | 57,720 us | 402 / 15,015 us |
| `update1` | 0.647 s | RUNNABLE / cpu.on_cpu 3 | 57,076 us | 402 / 15,201 us |

One run-queue wait a statement plus a couple, 14 to 38 us each on average;
no lock, I/O, commit or latch wait. Not collected: `sys.wait_histogram`,
`sys.lock_waits`, `sys.meta`'s `ash_busy`, the `late` column.

## 4. What was cut

- No older commit built (§2's last paragraph).
- KG-403's cell (a declared-Keystone heap with low named keys and many
  free-slot hints) and KG-187's (a pinned floor's lookup a writer): each
  needs a rig of its own; not built.
- Time: 1 min 44 s of the run, about 3 min of probes and a smoke run, no
  build - inside the stage's 25 minutes.
