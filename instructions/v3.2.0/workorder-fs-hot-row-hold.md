# Work order FS - the hot row's hold: where a writing transaction spends the time between taking a hot row and releasing it, and which lever would shorten it

Status: **WRITTEN 2026-12-01, not opened** (`raft-marks-2026-12-01.md`
§1), on the operator's word *"Create an exploratory milestone on the
basis of this analysis"* (given in Korean, rendered here), the analysis
being CLA's answers of the same session to four questions: why the row
lock wait grows at 32 terminals, whether snapshots do not already make
it lock-free, what follows if a lock holder never parks, and why one
transaction makes network round trips. Written by CLA in a claude.ai
session on `worktree-fs-hot-row-hold`, a branch of the session's clone
and no worktree, from `d85f7e71e` (`v3.5.3-123-gd85f7e71e`), documents
only. Nothing was built, run or measured.

**Exploratory.** FS measures and names; it builds no remedy (FS-R1).

Tags: `[operator]`, `[source-read]` (path:line at `d85f7e71e` unless
another commit is named), `[measured]` (quoted, with its file),
`[design]`, as in DT's order.

Related:
`bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md` (the
baseline);
`bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md` (the
sync split, which names the hot rows);
`bench/private/results-eo-close-three-engines-v3.5.1-63-g9543cf720.md`
(the last commit costs beside PostgreSQL and Oracle);
FN (`workorder-fn-scenario-5-above-one-core.md`, written, not opened),
whose harness fixes and PostgreSQL floor FS reuses (FS-Q1);
FQ (`workorder-fq-templated-transaction.md`, written, not opened), the
lever FS-S4 prices;
`docs/conceptnotes/` CN-7 (delta verbs), the lever FS-S4 names.

## 0. What FS is

`[measured]` The sync split, on the engine of `46d7334b4`, scenario 5 at
4 and 16 cores, 8 warehouses:

- At 32 terminals and `relaxed` the row lock wait is **23 to 26 % of a
  transaction's latency, 0.5 to 0.6 waits a transaction, about 4 ms
  each** (cells rB4, rB16). At 8 terminals, one a warehouse, the same
  engine states record **0 lock waits** (3, 9 and 7 in 120k to 190k
  operations).
- The file names the rows: the 8 `w_ytd` rows and the 80 district rows
  that 32 terminals share. The 32-terminal ceiling does not move with
  cores (rB4 3,933 tps, rB16 3,796).
- **rB4 records 19 waits that ended at the lock family's 1 s fault net**
  (`lock tuple U fault_net`, 36.6 s in all): "a hot row held by a
  transaction that is itself parked". What the holder was parked on is
  not recorded.
- At `group` the commit wait is the longer wait in front of the lock, and
  the file reads the lock held through the sync as lengthening each hold.

`[source-read]` What a transaction holds and for how long:

- **Snapshots remove read-write conflicts, not write-write ones.** A
  conflict is first-updater-wins and is followed by a wait, not a
  refusal (`docs/spec/txn.md` §5, `:946-970`); the claim an `UPDATE`
  takes is held until the transaction decides (`txn.md:1257-1259`).
- **The harness sends every statement as its own request.** `txn()`
  (`tools/eqbench/src/scenarios/s5_orderentry.rs:434-438`) calls
  `begin()`, runs the body statement by statement, and calls `commit()`;
  on KDS each of `begin` and `commit` is its own `C_TXN_*` request
  (`tools/eqbench/src/kwp.rs:468-474`), on PostgreSQL its own
  `batch_execute` (`tools/eqbench/src/pg.rs:209-214`). Each statement
  waits for its reply because the next is built from it (the order id
  from `d_next`, `:510-511`; a line's price from `i_get`, `:517-521`).
- **The hot row is taken early and held across the round trips that
  follow.** Payment's first statement is `UPDATE s5_warehouses SET w_ytd
  = w_ytd + ?` (`:559`), then six statements and `COMMIT`: **7 requests
  with the warehouse row held**. New order's second statement bumps the
  district row (`:509`), then four statements, four a line for 5 to 15
  lines (`:49`, `:492`, `:516-542`) and `COMMIT`: **25 to 65 requests
  with the district row held**.
- A session between two statements of an open transaction is tallied as
  `idle.client` (`include/kds/stats/wait_event.hpp:163`,
  `src/sched/wait_state.cpp:386`), but nothing joins that time, or any
  other wait, to a lock the session holds.

`[design]` So the hold of a hot row has four possible parts - on-core
execution, waiting on the client between statements, parked inside the
engine (a lock, a page read, the commit sync, the run queue, another
core), and the window between the decide and the release - and **no
figure says which part is the hold**. The levers differ by part:
templated transactions (FQ) remove the client's part; a hot-row-last
statement order shortens it for payment only; a holder's lock wait made
a refusal changes the parked part; a release before the sync returns
changes the commit part and is `[quiet-wrong]`; a commutative delta
write (CN-7) removes the lock itself. Choosing one before the anatomy is
measured is choosing a remedy for an unnamed cost.

**FS is the anatomy, the 19 parked holders, and a price for each lever
that can be priced without building it.** Its output is a table and the
proposals for the orders that follow (FS-Q6).

## 1. Rules

- **FS-R1. No remedy.** FS changes no lock rule, no release point, no
  wait policy and no statement path. The engine changes it may carry are
  the hold accounting of FS-S1 and the fault net's line of FS-S3, each
  off the per-statement path or priced at the close.
- **FS-R2. Accounting before conclusion.** Every attribution of hold
  time is a `[measured]` figure from S1's accounting or PostgreSQL's
  sampled wait, never an estimate from latency differences.
- **FS-R3. The two engines are driven alike.** Any harness arm (S4) is
  applied to KDS and PostgreSQL with the same statements in the same
  order, and an arm passes the scenario's five checks on both.
- **FS-R4. PostgreSQL's behaviour is read from its source.** What it
  holds across its commit flush is cited from the release in use
  (18.7) with file and line, as FN's §4 requires; nothing is read
  from memory.
- **FS-R5. An early release is not prototyped.** Releasing a row before
  its commit's sync returns lets another transaction read or overwrite a
  value not yet durable; FS may state what such a release would save
  from the anatomy, and nothing more.
- **FS-R6. The harness defaults do not move.** Every arm is opt-in by
  name; `warehouses = 2` and the statement order stay the defaults.
- Measurement discipline as `bench/README.md` and `CLAUDE.md`: release
  build, results named by `git describe --tags`, the same-binary control
  for any A/B, both engines on the same CPUs.

## 2. Items for the operator (FS-Q), CLA's proposals

| item | question | CLA's proposal |
|---|---|---|
| FS-Q0 | Open FS, and in what order against FN | **(a)** FS opens after FN-S1 lands (it needs FN's 32-warehouse harness and `relaxed` by name), and may run beside FN-S2 to S5. (b) FS opens now on 8 warehouses only. (c) FS is folded into FN as stages after FN-S5 |
| FS-Q1 | FS-S2's PostgreSQL cells | **(a)** reuse FN-S2's PostgreSQL runs where FN ran the same cell, and run only the cells FN lacks; (b) FS runs its own |
| FS-Q2 | Where the hold accounting lives | **(a)** per session, a running sum of each wait event's time while the session holds at least one tuple `U` or `X`, read at the transaction's decide into `sys.wait_stats` as a second column (`held_us`) beside the event's own total; no per-lock structure. (b) a per-lock histogram in the lock table. **(a) carries no new structure beyond one counter an event a session** |
| FS-Q3 | Whether S1's accounting stays after FS | **(a)** it stays if the close's A/B shows it inside the same-binary floor, and is removed otherwise; (b) it is built behind a compile flag from the start |
| FS-Q4 | The fault net's line (S3) | **(a)** a waiter that reaches the net logs the holder's transaction id, its core and its current wait event at `warn`; the line is the only change |
| FS-Q5 | The cells | **(a)** scenario 5's mix at `cores = 4`: warehouses 8 and 32 x terminals 8 and 32 x `group` and `relaxed` on KDS (8 cells), `synchronous_commit = on` on PostgreSQL (4 cells), two rounds an engine, the engine order rotated; rB4's cell repeated for S3 |
| FS-Q6 | What follows FS | written at S5 from what dominates the hold, as proposals for new orders; none of §4's levers is adopted by this order |

## 3. Stages

- **FS-S0 the premise.** `[source-read]` at the opening commit, each with
  path and line: every point at which a session holding a tuple `U` or
  `X` can stop running (a lock wait, a page read, the commit sync, the
  run queue, a cross-core step, between statements), and the point at
  which its locks are released relative to its decide and its sync.
  PostgreSQL 18.7's release of a transaction's locks relative to its
  commit record's flush, read from its source (FS-R4). G0: the list is
  complete for the statements scenario 5's mix runs, or the gaps are
  named.
- **FS-S1 the accounting** (FS-Q2). As adopted; its cells: a held time
  that equals the sum of its parts on a scripted two-session conflict,
  and a session holding nothing that accrues nothing. Shown: the suite
  passes; `sys.wait_stats` carries the column.
- **FS-S2 the anatomy** (FS-Q1, FS-Q5). Per cell: tps, per-kind
  percentiles, and for KDS the hold time of a transaction that took a
  hot row, split by wait event (`held_us`); for PostgreSQL the share of
  sampled `idle in transaction`, `Lock:transactionid` and the commit
  flush among the backends holding a warehouse or district row (EO's
  profile pass). G: a table, a row a cell, the hold's parts in µs and
  as shares.
- **FS-S3 the parked holders** (FS-Q4). The line, then rB4's cell (4
  cores, 32 terminals, 8 warehouses, `relaxed`) in a loop inside the
  stage's budget. G: the count of net endings and, for each, the
  holder's state; the cause named, or "not reproduced in N". A defect
  found here is filed under `docs/inflight/bugs/`, not fixed in FS.
- **FS-S4 the levers priced without building them.**
  - **Hot row last** (FS-R3): a harness arm `--s5-hot-last` that moves
    payment's `w_ytd` and `d_ytd` updates to just before `COMMIT`,
    results unchanged (the order of commutative additions within one
    transaction). New order's district bump cannot move (its result is
    the order id). Run on both engines at the 32-terminal cells.
  - **Templated transactions (FQ)**: from S2, the throughput the
    32-terminal cells would bound at if the hold's `idle.client` part
    were zero - a `[design]` bound with its basis, not a measurement.
  - **A holder's lock wait as a refusal**: from S2, the share of hold
    time parked on another lock, and the abort count that share
    implies at 8 hot rows - a bound, not a policy.
  - **Release before the sync** (FS-R5) and **delta writes (CN-7)**:
    the hold time each would remove, read from S2's parts.
- **FS-S5 the reading and the close.** One table: a row a cell, KDS and
  PostgreSQL tps, the hold's dominant part on each engine, and each
  lever's price beside it. FS-Q6 written. The close's A/B prices S1's
  accounting and S3's line against the base (FS-Q3). `known-gaps.md`
  brought to what was found.

## 4. What FS does not do

- It does not build FQ, a wait policy, an early release or a delta
  verb; each is a later order's, written from S5.
- It does not change the harness's defaults or any timed statement of
  scenarios 0 to 4.
- It does not replace FN: the server stop (FN-S0), the harness's
  32-warehouse limit (FN-S1) and the unnamed bound at 16 cores (FN-S4)
  stay FN's.
- It does not claim a PostgreSQL behaviour it did not read (FS-R4).

## 5. Stage log (CLA, appended as stages land)

### Written 2026-12-01

On `worktree-fs-hot-row-hold` from `d85f7e71e`, on the operator's word
(§0). No stage is opened and no code is written. Every `[source-read]`
line of §0 was read at `d85f7e71e` in the session that wrote this
order; every `[measured]` line is quoted from the named file.
