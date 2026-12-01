# GB-S0's premise: what the three business bodies pay per statement in the server, and what a read-then-write repeats

| | |
|---|---|
| Measured | Sections 1 to 3 and 5: 2026-12-01 22:58 to 22:59 (KST). Section 4's A/A: 2026-12-01 23:10 to 23:18 (KST) and 2026-12-02 00:20 to 00:27 (KST). A quiet gate held 0 s before each (no compiler running). Time spent running: about 17 minutes over the three runs, the two builds before them not timed |
| Version | `v3.5.3-256-g4cefe2534`, branch `wf-gb`, **tree dirty**: the untracked `tools/gb_bodies.py`, `tools/gb_s0_premise.py` and this file. The measured binary is that commit **plus the spike's counters** (`archive/gb-s0-premise-v3.5.3-256-g4cefe2534/spike/`, built from `git archive HEAD` in a copy, never committed to the engine, EU-R4) |
| Binary | `kds_server_spike`, Release, built 2026-12-01 22:36 (KST), sha256 in `archive/.../bin.sha256`; the unpatched copy `kds_server_base` is hashed beside it and is section 4's second binary. Both run from `/home/ukjin/bench-runs/gb/bin-copy/` |
| Device | data file and WAL on xfs (`/dev/mapper/fedora-root`, `df -T`), never tmpfs |
| Config | `cores = 1`, `durability = relaxed`, `buffer_pool_frames = 65536`, port 15761, server on CPUs 0-7, driver on 8-23; one KWP client; tables preloaded with 20,000 rows each (`gb_accounts`, `gb_positions`, `gb_districts`, `gb_stock`); keys uniform, seeded |
| Driver | `tools/gb_s0_premise.py run ... --rounds 5 --n 3000 --spike` (5 rounds, 2 arms of the same binary each, a fresh server per arm; 300 warm transactions then 3,000 measured per cell), then `parts` and `report` |
| Host load | `/proc/loadavg` 5.50 5.59 6.43 before the first arm and 5.35 5.55 6.41 after the last (sections 1 to 3); 9.02 6.27 6.04 to 5.26 5.74 5.87 over the first 20-round A/A; 6.91 5.89 5.02 to 4.05 4.53 4.72 over the second. Other users' servers were up throughout |
| Checks | every arm: ledger rows = 2 x transfers, trade rows = 2 x trades, order rows = orders, `SUM(balance)` unchanged: all 10 arms pass |
| Waits (last run) | arm 5-B ran with `ash_interval_ms = 100`: 14 samples, all `RUNNABLE`/`cpu.on_cpu`; `sys.wait_stats` delta over the run: `sched.run_queue` 138,642 waits / 11.8 ms, `cpu.on_cpu` 943 ms. **No lock, commit, page or fsync wait occurred**: one client, `relaxed`, the log not waited on. The row-lock wait and the commit wait are 0 here by construction; the close's multi-caller cells are where they appear. Raw: `raw/arm-05-B.json`. The second A/A's last arm of each binary (`arm-20-A`) reads the same: 13 and 10 ASH samples, all `RUNNABLE`/`cpu.on_cpu`, and a `sys.wait_stats` delta of `sched.run_queue` 138,642 waits / 9.3 ms beside `cpu.on_cpu`. Run 3's spike ASH arm did not stall (`rdtsc` D 0.99 of thread-CPU D); **ASH did not see section 6's log stall** in run 2's `arm-20-A`, which did (section 6): it is a blocked call on the statement's stack, not a suspension |

Units: us of server thread time per transaction. **Denominator D** = the sum, over the
transaction's statements, of `DispatchInner`'s span (explicit: BEGIN + each statement + COMMIT;
call: the `CALL` statement, which holds its BEGIN, body and COMMIT). It excludes the KWP frame
decode and reply encode (`OnFrame`, the sink, the socket), the `DispatchAsync` wrapper and the
named statement's `BindKept` (`kwp_bind` column, outside D and shown beside it). Parts are read with
`rdtsc` (calibrated against the steady clock; one timer pair 11.8 ns, one thread-CPU read 90 ns,
both measured at the server's exit); D's span is also read by thread CPU time and agrees within 5 %
(`inner_cpu` against `inner_ticks`, raw JSON). The timers' own cost (about 10 to 20 timer pairs a
statement, 0.1 to 0.25 us) is inside the parts and inside `other`: shares are upper bounds.
`other` is what no timer covers (staging, statistics record, `DispatchInner`'s prelude, the
`SelectRun`/`WriteScope` set-up, reply build) plus timer overhead.

## 1. Where a body's server time goes

The finding: **a transaction's server time in `DispatchInner` is 13 to 21 us and is spread thinly**.
No part but a heap INSERT's placement descent and write (16.7 % and 12.7 % on the trade's two
inserts) is over 10 % of it. A statement does the same in-engine work in either form; the two D's
of a body differ by what the `today` template leaves out (the transfer's `FOR UPDATE` read, every
`RETURNING`) and by the call head it adds (section 1.2), while what the call saves (a frame group
per statement, the BEGIN/COMMIT round trips, `kwp_bind`) is outside D. Median of the 10 arms
(5 rounds x 2 arms).

| body, form | D | process CPU (all threads) | round trips | client p0 / p25 / p50 / p95 / p99 (us, n = 3,000 x 10) |
|---|---|---|---|---|
| transfer, explicit | 20.99 us | 51.8 us | 7 | 136.6 / 143.3 / 144.7 / 156.0 / 207.6 |
| transfer, call | 17.50 us | 22.2 us | 1 | 32.9 / 35.1 / 35.7 / 39.7 / 55.5 |
| trade, explicit | 20.96 us | 48.0 us | 6 | 122.0 / 128.0 / 129.1 / 144.5 / 224.9 |
| trade, call | 20.35 us | 24.8 us | 1 | 35.0 / 36.9 / 37.5 / 43.9 / 77.4 |
| order entry, explicit | 13.25 us | 35.3 us | 5 | 93.7 / 98.3 / 99.3 / 111.8 / 173.7 |
| order entry, call | 13.55 us | 18.3 us | 1 | 30.2 / 31.7 / 32.0 / 33.4 / 46.6 |

**Every figure of this section is a median over arms that ran the cells in two orders** (5 forward, 5 reversed), and a cell's cost moves with its place in the server's life (section 4.3: D by up to 18 % between the two orders on the spike binary). Read D and the process CPU to the nearest 10 %; a part's share of its own cell's D was not tabled by position.
The call form is the lossy `today` template (carried values passed in), so its rows are a CPU
comparison, not an equivalent transaction.

### 1.1 Per statement, explicit form (us a transaction; % of D in brackets)

Columns: `kwp_bind` (outside D), parse+materialize, bind (names, borrow, table access, admission),
compile (`CompileWhere` + `CompileAssignments` + `CompileSelectList`), INSERT compile-like
(`EvaluateInsertExpressions` + `NormalizeInsertRows`), descent (UPDATE/read: `LocateByTupleKey`;
INSERT: placement incl. the Keystone-index duplicate check), claim, qualify, write (UPDATE: `apply` less
qualify and claim; INSERT: `InsertOneRow` less placement and claim; FOR UPDATE: the read-back of the
claimed row), RETURNING (whole), scope, other, span.

| statement | kwp_bind | parse+mat | bind | compile | INSERT compile-like | descent | claim | qualify | write | RETURNING | scope | other | span |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| transfer 1: `SELECT ... FOR UPDATE` | 0.31 | 0.21 (1.0 %) | 0.11 | 0.29 (1.4 %) | - | 0.41 (1.9 %) | 0.09 (0.4 %) | 0.12 | 0.25 (read-back) | - | 0.06 | 1.06 | 2.59 (12.3 %) |
| transfer 2: `UPDATE ... balance - ?` (src) | 0.46 | 0.25 | 0.12 | 0.43 (2.0 %) | - | 0.37 (1.8 %) | 0.05 (0.2 %) | 0.11 | 0.69 | 1.00 (4.8 %) | 0.06 | 1.05 | 4.11 (19.6 %) |
| transfer 3: `UPDATE ... balance + ?` (dst) | 0.44 | 0.22 | 0.10 | 0.36 (1.7 %) | - | 0.44 (2.1 %) | 0.08 | 0.11 | 0.59 | 0.89 (4.3 %) | 0.05 | 0.93 | 3.76 (17.9 %) |
| transfer 4: `INSERT gb_ledger` `0 - ?` | 0.55 | 0.29 | 0.10 | - | 0.84 (4.0 %) | 1.79 (8.5 %) | 0.12 | - | 1.42 (6.8 %) | - | 0.04 | 0.82 | 5.41 (25.8 %) |
| transfer 5: `INSERT gb_ledger` | 0.52 | 0.14 | 0.09 | - | 0.21 (1.0 %) | 1.62 (7.7 %) | 0.07 | - | 1.30 | - | 0.04 | 0.65 | 4.11 (19.6 %) |
| transfer BEGIN / COMMIT | - | - | - | - | - | - | - | - | 0.24 / 0.44 (begin/commit) | - | - | 0.20 | 0.32 / 0.56 |
| trade 1+2: `UPDATE gb_positions` | 0.67 | 0.47 / 0.50 | 0.11 / 0.13 | 0.61 / 0.73 (2.9 / 3.5 %) | - | 0.48 / 0.51 | 0.07 / 0.09 | 0.11 / 0.13 | 0.70 / 0.77 | 1.39 / 1.37 (6.6 %) | 0.06 | 1.2 / 1.36 | 5.20 / 5.66 |
| trade 3+4: `INSERT gb_trades` (one slot, 2 per txn) | 1.44 | 0.31 | 0.22 | - | 0.61 (2.9 %) | 3.50 (16.7 %) | 0.20 | - | 2.67 (12.7 %) | - | 0.08 | 1.52 | 9.24 (44.1 %) |
| order 1: `UPDATE gb_districts` | 0.36 | 0.15 | 0.13 | 0.35 (2.7 %) | - | 0.58 (4.4 %) | 0.09 | 0.12 | 0.61 | 0.92 (6.9 %) | 0.06 | 1.00 | 3.98 (30.0 %) |
| order 2: `INSERT gb_orders` (btree, named key) | 0.81 | 0.19 | 0.11 | - | 0.39 (3.0 %) | 0.62 (4.7 %) | 0.10 | - | 0.92 (6.9 %) | - | 0.04 | 0.99 | 3.33 (25.2 %) |
| order 3: `UPDATE gb_stock` | 0.58 | 0.40 | 0.11 | 0.63 (4.8 %) | - | 0.59 | 0.09 | 0.12 | 0.74 | 1.19 (9.0 %) | 0.06 | 1.22 | 5.13 (38.7 %) |

(The two trade `UPDATE`s and the two trade `INSERT`s are listed as the driver lists them: the
`INSERT` slot is one text, hit twice a transaction, so its column is per transaction, two inserts.)
BEGIN/COMMIT: 0.3 and 0.5 us (2 % and 3 % of D) in every body.

### 1.2 The call form, per body statement

| body | call head (`ParseTemplateCall` + binds) | BEGIN + COMMIT | per body statement span (us) | call D |
|---|---|---|---|---|
| transfer | 1.32 (7.6 %) | 0.58 (3.3 %) | 2.84 / 2.44 / 4.62 / 3.77 | 17.50 |
| trade | 1.76 (8.6 %) | 0.57 (2.8 %) | 4.22 / 3.40 / 4.21 / 4.00 | 20.35 |
| order entry | 1.27 (9.4 %) | 0.52 (3.8 %) | 2.62 / 4.46 / 3.26 | 13.55 |

In a call body statement the compile is 0.29 to 0.66 us (2 to 3.3 % of D), the INSERT compile-like
part 0.19 to 1.40 us (1.1 to 10.3 % of D; the order's `$d * 10000000 + $next - 1` expression is the
1.40), the descent 0.37 to 0.52 for a keyed update and 1.5 to 1.65 for a heap insert.

## 2. The second descent and second claim (§3.5), on the transfer, explicit

| part | us | % of D (20.99) | % of process CPU (51.8) |
|---|---|---|---|
| `FOR UPDATE` read: descent | 0.41 | 1.9 % | 0.8 % |
| `FOR UPDATE` read: claim (relation IX + tuple U) | 0.09 | 0.4 % | 0.2 % |
| `FOR UPDATE` read: read-back of the claimed row (a second descent, `ReadRowByKey`) | 0.25 | 1.2 % | 0.5 % |
| src `UPDATE`: descent (the second descent of the key) | 0.37 | 1.8 % | 0.7 % |
| src `UPDATE`: claim (the key's `U` already held) | 0.05 | 0.2 % | 0.1 % |
| src `UPDATE`: qualify (re-judging the row) | 0.11 | 0.5 % | 0.2 % |
| src `UPDATE`: RETURNING (second materialize, resolve, typing, read-back descent) | 1.00 | 4.8 % | 1.9 % |

What §3.5 would remove is the update's descent and claim: **0.42 us, 2.0 % of D, 0.8 % of the
server process's CPU**. Against GB-R5's 1 % "of the server CPU of the statement or the body it
serves" it clears the line by D, and misses it by the process CPU; it is a body-level 2 %
upper bound (timers inside), and a fused write must still re-validate the leaf (GB-Q13) and
re-judge the row, so the net is below 0.42 us. Reading: the second claim is nearly free (0.05 us:
the held `U` is found in the transaction's ledger); the second descent is the cost.

## 3. Which kinds of §3.4 clear 1 % on these bodies

Share of D, per body; the compile of a kind is its compile parts alone.

| kind | transfer | trade | order entry | clears 1 % |
|---|---|---|---|---|
| point read `FOR UPDATE`: compile | 1.4 % | - | - | yes (one body) |
| keyed update + RETURNING: compile | 1.7 to 2.0 % (x2) | 2.9 to 3.5 % (x2) | 2.7 %, 4.8 % | yes, every body |
| `INSERT ... VALUES`: compile-like (`ins_eval` + `ins_norm`) | 4.0 %, 1.0 % | 2.9 % (x2) | 3.0 % | yes (1.0 % is on the line, timers inside) |
| keyed update + RETURNING: the RETURNING list as a whole | 4.3 to 4.8 % | 6.6 % | 6.9 %, 9.0 % | yes, the largest compile-like part |
| statement parse (call head, `ParseTemplateCall` + 2 binds) | 7.6 % | 8.6 % | 9.4 % | yes |
| kept-statement materialize | 0.7 to 1.2 % a statement | 1.5 to 2.4 % | 0.7 to 3.0 % | yes except the cheapest statements |
| INSERT placement descent (heap: Keystone-index duplicate check 70 % of it) | 7.7 to 8.5 % | 16.7 % | 4.7 % | yes; not a compile |

The compile figures are of D, which holds the BEGIN/COMMIT and `other`; of the statement alone
each is about twice as large (a statement spans 12 to 44 % of D). The index update, join and
keyed delete kinds of §3.4 appear in none of the three bodies and are **not measured here**
(GB-R12).

**Delta against FQ-S3** (`v3.5.3-194-g71f1088df`, call CPU, `wf-fq`): its keyed-update compile
was 7.7 % of a one-statement call's CPU, here a call-body update's compile is 0.29 to 0.66 us of a
2.4 to 4.2 us statement span (12 to 16 %) and 1.7 to 3.5 % of a whole body's D; the shapes differ
(FQ's call held one statement and BEGIN/COMMIT, here a call holds 3 to 4 statements), so the
figures agree in kind (a keyed update's compile is single-digit us fractions) and no ratio is taken.
FQ's INSERT was "not separable"; it is now: the compile-like part is 0.19 to 1.40 us.

## 4. The A/B floor the host reaches (M3)

An A/A is one binary as both arms, interleaved, a fresh server an arm, the arms' position
alternating by round. Three were run:

| run | binary | rounds | cell order | load before to after |
|---|---|---|---|---|
| 1 (the tabled run, sections 1 to 3) | spike | 5 | **tied to the arm** | 5.50 to 5.35 |
| 2 | spike, then unpatched | 20 each | **tied to the arm** | 9.02 to 5.26 |
| 3 | spike, then unpatched | 20 each | balanced | 6.91 to 4.05 |

**Runs 1 and 2 carried a driver defect**: arm A always ran the six cells forward (transfer
explicit first, order call last) and arm B always reversed, so the arm's letter carried the cell
order. What those runs read as a difference between two identical binaries - up to 17 % at 5
rounds, with 95 % intervals that excluded 0 - is the order's effect (4.3), not a floor. Run 3 is
the floor: both arms of a round run one order, and the order turns every two rounds
(`tools/gb_s0_premise.py`, `cmd_run`).

### 4.1 The floor, cell order balanced (run 3): process CPU a transaction, A over B

Per-pair sd of the 20 ratios, and the 95 % interval of the ratio of medians at R rounds (bootstrap
over the 20 pairs, 4,000 draws).

| cell | unpatched: sd | R = 5 | R = 10 | R = 20 | spike: sd | R = 5 | R = 10 | R = 20 |
|---|---|---|---|---|---|---|---|---|
| transfer, explicit | 1.76 % | -2.17 to +0.96 % | -1.48 to +0.42 % | -1.26 to +0.18 % | 7.38 % | -8.25 to +17.61 % | -6.02 to +11.46 % | -5.02 to +10.76 % |
| transfer, call | 1.34 % | -1.24 to +1.72 % | -1.01 to +1.18 % | -0.86 to +1.02 % | 7.05 % | -5.06 to +7.07 % | -3.51 to +4.27 % | -2.92 to +3.80 % |
| trade, explicit | 1.99 % | -1.32 to +2.04 % | -0.98 to +1.35 % | -0.82 to +0.98 % | 5.18 % | -10.73 to +4.92 % | -8.62 to +3.34 % | -8.06 to +1.90 % |
| trade, call | 2.30 % | -1.53 to +3.45 % | -0.86 to +2.07 % | -0.51 to +1.39 % | 4.38 % | -6.44 to +3.14 % | -5.26 to +1.53 % | -4.60 to +0.17 % |
| order, explicit | 2.32 % | -2.11 to +1.39 % | -1.46 to +0.87 % | -1.21 to +0.55 % | 6.98 % | -13.28 to +6.49 % | -8.80 to +4.17 % | -6.90 to +2.79 % |
| order, call | 3.25 % | -1.76 to +3.16 % | -0.98 to +2.16 % | -0.72 to +1.66 % | 3.84 % | -3.07 to +5.46 % | -2.38 to +3.88 % | -2.11 to +2.78 % |

**On the unpatched binary the floor at 20 rounds is about 1 %**: every interval holds 0, its
half-width is 0.7 % to 1.2 % (its widest bound +1.66 %, the order call), and the per-pair sd is 1.3 % to 3.3 %. At 5 rounds it is 1.5 % to
2.5 %, which is where FQ's "about 3 %" sat. **Estimate: rounds for a half-width of 1 % or less in
every cell: about 30** (basis: the widest 20-round half-width, 1.19 %, scaled by the square root of
the rounds; confidence medium - one run, one load). The spike binary's half-width was 2.4 to 7.9 % at 20 rounds in
the same run; it ran first, under the higher load, so the binary and the hour are not separated,
and its timers (10 to 20 pairs a statement) are a second candidate. An A/B of two engine builds
meets the unpatched binary's floor only where the host is as quiet as it was for that half of the
run (load 5.40 to 4.05).

### 4.2 The same A/A on the spans (run 3, spike binary): D a transaction, A over B

| cell | D by thread CPU: sd | R = 20 | D by `rdtsc`: sd | R = 20 |
|---|---|---|---|---|
| transfer, explicit | 9.75 % | -6.51 to +13.01 % | 9.97 % | -6.59 to +13.38 % |
| transfer, call | 6.59 % | -2.65 to +3.14 % | 6.75 % | -2.62 to +3.16 % |
| trade, explicit | 6.35 % | -9.52 to +2.05 % | 10.53 % | -9.95 to +3.74 % |
| trade, call | 4.07 % | -4.48 to -0.27 % | 36.28 % | -16.24 to +35.69 % |
| order, explicit | 8.41 % | -8.66 to +3.99 % | 8.63 % | -8.88 to +4.18 % |
| order, call | 3.74 % | -1.87 to +2.44 % | 3.76 % | -1.91 to +2.25 % |

D is no steadier than the process CPU of the same arms: **a whole D is steady to a half-width of 2 to 10 % at 20
rounds on the spike binary, not "about 3 %"** as this file first said. What reads 1 % in the
server is a part's share inside one arm (a 0.01 us timer against the D of the same transactions),
not a D compared between two arms. The trade call's `rdtsc` D holds section 6's log stall, which
thread CPU does not.

### 4.3 What the cell order does (run 2): forward over reversed, medians of 20 arms each

| cell (place forward / reversed) | process CPU, unpatched | process CPU, spike | D by thread CPU, spike |
|---|---|---|---|
| transfer, explicit (1st / 6th) | 0.964 | 0.877 | 0.850 |
| transfer, call (2nd / 5th) | 0.965 | 0.944 | 0.949 |
| trade, explicit (3rd / 4th) | 1.002 | 0.966 | 0.964 |
| trade, call (4th / 3rd) | 1.035 | 1.038 | 1.028 |
| order, explicit (5th / 2nd) | 1.091 | 1.130 | 1.181 |
| order, call (6th / 1st) | 1.044 | 1.063 | 1.063 |

**A cell costs more the later it runs in a server's life**: up to 9 % (unpatched) and 13 % (spike)
of process CPU and up to 18 % of D across the six places, monotone in the place but for the order call. The cause was not
measured (candidates: the relations and the Keystone indexes grown by the earlier cells' inserts,
the pool's fill, the undo and log volume behind the checkpoint); a per-place run of one cell would
separate it. What it binds: an A/B's arms must run the cells in one order (the driver now does),
and a figure quoted for a cell names its place or is a median over both orders, as section 1's are.

## 5. Round trips (M4)

Measured by counting the client's writes (`probe`, 20 transactions a body):

| body | explicit round trips (BEGIN + statements + COMMIT) | bytes a transaction | call |
|---|---|---|---|
| transfer | 7 (5 statements) | 581 | 1 write, 138 bytes |
| trade | 6 (4 statements) | 649 | 1 write, 142 bytes |
| order entry | 5 (3 statements) | 401 | 1 write, 138 bytes |

Frames: BEGIN 1, each statement BIND + EXECUTE + CLOSE + SYNC (4, one write), COMMIT 1; a call is
PARSE + BIND + EXECUTE + CLOSE + SYNC in one write. The round trips carry the explicit form's
client latency (a median of 99 to 145 us against 32 to 38 us) and its process CPU (35 to 52 us
against 18 to 25 us): about 17 to 30 us of server process CPU a transaction outside D, per
round trip about 4 us, is frame and socket work.

## 6. Engine findings

- **`RETURNING` repeats the statement's front end**: `WithReturning` materialises the kept parse
  a second time, resolves the relation and reads its table access again, types the list, and reads
  every written row back by key (a descent): 0.9 to 1.4 us, 4 to 9 % of D, the largest
  compile-like cost in an update. GB's carriage by `RETURNING ... INTO` would reuse it.
- **A `FOR UPDATE` read descends twice** (the claim's descent, then `ReadRowByKey`), and the
  following `UPDATE` descends a third time, its `RETURNING` a fourth.
- **A heap `INSERT`'s dominant cost is the Keystone-index duplicate-check descent** (`place_locate`,
  70 % of placement), not the page placement.
- The explicit and call forms do the same in-engine work per statement; the call saves the round
  trips and the per-statement frame cost, which is outside D.
- Nothing in this run waited by the engine's own account (section header): the bodies' costs are
  all CPU at one caller.
- **A log append stalls off the CPU at `relaxed`, and ASH does not see it.** In 14 of run 2's 40 spike arms and 18 of run 3's, the trade call's `rdtsc` D is more than
  1.3 times its thread-CPU D; in the largest (`raw-aa20-spike`, `arm-12-A`) the call's first
  `UPDATE` spends 358 us a transaction in `wal_append` against 4.0 us of thread CPU for the whole
  statement - 1.07 s over the cell's 3,000 calls, held by fewer than 30 of them (the arm's p99 is
  58 us against a mean of 397 us), so at least 36 ms a stall. It is what moves the cell's client
  mean: run 3's wall A/A on the trade call reads -6 to +20 % at 20 rounds where every other cell
  reads within about 5 %. Run 2's `arm-20-A` (spike), whose trade call's `rdtsc` D is 3.8 times its
  thread-CPU D, is an ASH arm: 10 samples, all `RUNNABLE`/`cpu.on_cpu`, and no wait class in its
  `sys.wait_stats` delta but `sched.run_queue`. The
  cause was not established here: the candidates are the segment roll's sync of the segment it
  leaves, under the stream latch (`wal.md` §6; FX left it on paper), and the cadence checkpoint;
  a `sys.wait_stats` delta per cell and the stream's roll count per cell would tell them apart.
  It is a tail-latency matter (above p99 here) for the close's cells, not a CPU one.

## 7. Refusals met and what was cut

- **Refused or unexpected in `tools/gb_bodies.py`: nothing.** All six forms ran as written at this
  commit (0 - ?, decimal parameters, `RETURNING` of two columns, named keys); no edit to the file.
  The `today` form's carried values are dummies (`99999.00` and the like), as the file says; the
  order's `next` is tracked by the client.
- **Cut**: per-cell ASH (the last arm of each run only, as `bench/README.md` asks); a larger `n`
  (3,000 measured transactions a cell an arm); a per-place run that would explain section 4.3; the
  spike and the unpatched binary under one load (section 4.1's two halves ran one after the other: the spike 00:20 to 00:23 (KST), the unpatched
  00:23 to 00:27 (KST)).
  The cells first cut for a session's budget - the unpatched binary's A/A, the 10- and 20-round
  floors, the A/A on the spans - were run afterwards and are section 4.
- **Not separable / not measured**: the INSERT's unique-key, assertion and FK hoists (none in the
  bodies' relations); the WAL append and undo parts are recorded (`wal_append`, `undo` in the raw
  JSON) but not tabled; `other` (22 to 40 % of a statement's span) is not decomposed; the
  Keystone-index insert is inside `index_maint` and `write`, not tabled; the claim's relation `IX`
  is inside claim, not split from the tuple `U`; the thread-CPU spans were read but not tabled.
- The first attempts (a driver counter bug, a stale server on the port) are not in the data: the
  10 arms are one clean run. Runs 1 and 2 of section 4 are kept as section 4.3's evidence and are
  not a floor. Raw: `raw/` (run 1), `raw-aa20-*.tar.gz` (run 2), `raw-aa20b-*.tar.gz` (run 3).
