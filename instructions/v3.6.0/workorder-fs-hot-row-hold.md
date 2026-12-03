# Work order FS - the hot row's hold and the parallel ceiling: where a writing transaction spends the time between taking a hot row and releasing it, what the waits behind the 1 s fault net say, and which lever would shorten the hold

Status: **WRITTEN 2026-12-01, not opened; amended 2026-12-01, twice**
(`raft-marks-2026-12-01.md` §1, §3, §5), on the operator's words *"Create an
exploratory milestone on the basis of this analysis"* and then *"Do that.
To analyse what decides the current parallel performance ceiling, I think
the work of collecting and analysing wait statistics for the 19 waits
that ended at the 1 s fault net is needed too"* (both given in Korean,
rendered here). The analysis is CLA's answers of the same session: why
the row lock wait grows at 32 terminals, whether snapshots do not
already make it lock-free, what follows if a lock holder never parks,
why one transaction makes network round trips, and how KDS's scheduling
differs from PostgreSQL's. Written by CLA in a claude.ai session on
`worktree-fs-hot-row-hold`, a branch of the session's clone and no
worktree, first from `d85f7e71e` (`v3.5.3-123-gd85f7e71e`), amended from
`33c060d23` (`v3.5.3-153-g33c060d23`), documents only. Nothing was
built, run or measured. **The second amendment** (§5), on the operator's
word *"Add it, reflect it in the work order; this has to be on remote
dev"* (given in Korean, rendered here), from `d1b719ee0`, adds the
measurement conditions FN now carries: the server and the harness on
separate cores with the harness's load recorded (FN-R7), and the hold
read at an added network round trip as well as on loopback (FS-R7,
FS-Q7).

**Exploratory.** FS measures and names; it builds no remedy (FS-R1).

Tags: `[operator]`, `[source-read]` (path:line at `33c060d23` unless
another commit is named), `[measured]` (quoted, with its file),
`[design]`, as in DT's order.

Related:
`bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md` (the KDS
baseline);
`bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md` (the
sync split, which names the hot rows and the 19 fault-net waits);
`bench/v3.5.1/results-pg-core-scaling-v3.5.1-124-g23e092f1b.md`
(PostgreSQL 18.7 on the same shape; on `main` since `0829691a6`, after
this order's first writing);
FN (`workorder-fn-scenario-5-above-one-core.md`, written, not opened),
whose harness fixes FS-S3 onward reuse (FS-Q0);
FQ (`workorder-fq-templated-transaction.md`, written, not opened), a
lever FS-S5 prices;
`docs/conceptnotes/` CN-7 (delta verbs), a lever FS-S5 names.

## 0. What FS is

`[measured]` The KDS ceiling. The sync split, on the engine of
`46d7334b4`, scenario 5 at 4 and 16 cores, 8 warehouses:

- At 32 terminals and `relaxed` the row lock wait is **23 to 26 % of a
  transaction's latency, 0.5 to 0.6 waits a transaction, about 4 ms
  each** (cells rB4, rB16). At 8 terminals, one a warehouse, the same
  engine states record **0 lock waits** (3, 9 and 7 in 120k to 190k
  operations). The file names the rows: the 8 `w_ytd` rows and the 80
  district rows 32 terminals share.
- The 32-terminal ceiling does not move with cores: about 3.5k tps at 2
  to 16 cores (baseline), rB4 3,933 and rB16 3,796 at `relaxed`.
- **rB4 records 19 waits that ended at the lock family's 1 s fault net**
  (`lock tuple U fault_net`, 36.6 s in all): "a hot row held by a
  transaction that is itself parked". What the holder was parked on is
  not recorded.

`[measured]` **The ceiling is not the mix's.** PostgreSQL 18.7 at its
defaults on 8 P-cores, the same harness, seed and 8 warehouses (the
PostgreSQL floor file): 3,512 tps at 4 terminals, 4,776 at 8, 6,052 at
16 and **7,814 at 32, still rising (16 to 32 adds 29 %)**, 2.14 to 2.47
times the KDS 32-terminal cells at 2 to 16 cores. Its session-time
shares at 32 terminals: commit flush 45 to 46 %, **row lock 25 to 26 %**,
idle in transaction 14 to 16 %, CPU 2 %; of active time, flush 59 to
60 % and row lock 33 to 34 %. **The same hot rows and the same client
round trips let PostgreSQL commit twice as many transactions**, so the
KDS ceiling is a property of how long KDS holds those rows, not of how
many transactions meet them.

`[source-read]` What a transaction holds, and for how long:

- **Snapshots remove read-write conflicts, not write-write ones.** A
  conflict is first-updater-wins and is followed by a wait, not a
  refusal (`docs/spec/txn.md` §5, `:946-970`); the claim an `UPDATE`
  takes is held until the transaction decides (`txn.md:1257-1259`).
- **The harness sends every statement as its own request, on both
  engines.** `txn()` (`tools/eqbench/src/scenarios/s5_orderentry.rs:434-438`)
  calls `begin()`, the body statement by statement, then `commit()`; on
  KDS each of `begin` and `commit` is its own `C_TXN_*` request
  (`tools/eqbench/src/kwp.rs:468-474`), on PostgreSQL its own
  `batch_execute` (`tools/eqbench/src/pg.rs:209-214`).
- **The hot row is taken early.** Payment's first statement updates
  `w_ytd` (`s5_orderentry.rs:559`), then six statements and `COMMIT`:
  7 requests with the warehouse row held. New order's second statement
  bumps the district row (`:509`), then four statements, four a line for
  5 to 15 lines (`:49`, `:492`, `:516-542`) and `COMMIT`: 25 to 65
  requests with the district row held.
- **A KDS transaction is one core's, whole, and its core is cooperative**
  (`CLAUDE.md` "Cross-core execution", `docs/spec/sched.md` §3): a
  session's core is re-decided only at a transaction's head; nothing
  running yields but a walk's slice, a keyed write's descents and a page
  read that would wait - an `INSERT`, a write by one key and a tuple key
  descent run to their end. A runnable task waiting for its core is
  `sched.run_queue` (`include/kds/stats/wait_event.hpp:147`,
  `docs/spec/wait-events.md:190`). A lock's release reaches a waiter on
  another core by write-then-kick (`sched.md` §5, §7).
- **What the existing views can and cannot say.** `sys.wait_stats`,
  `sys.wait_histogram` and `sys.session_waits` are cumulative per event,
  core and session (`docs/spec/sys-views.md:132-134`); `sys.ash` samples
  between polls, so it never shows ON_CPU and shows a queued task as
  RUNNABLE (`wait-events.md:37`); `idle.client`, a session between two
  statements, is outside DB time and never sampled (`wait-events.md:297`).
  Nothing joins any of them to a lock the session holds, and the fault
  net's line names the waiter, not the holder's state.

`[design]` So the hold of a hot row on KDS has these possible parts:
on-core execution; the client between statements; **the run queue of
the holder's core, behind the other sessions placed there**; parked
inside the engine (another lock, a page read, the commit sync, a
cross-core step); and the window between the decide and the release.
PostgreSQL has every part but the third in the same shape and replaces
it with the operating system's preemptive scheduling over every CPU.
With 32 terminals on 4 cores, about 8 sessions share a core, and a
holder's next statement waits behind them; nothing gives a holder
precedence; and FD-S1 saw the placer leave a core idle while another
ran two sessions. **No figure says which part is the hold**, and the 19
fault-net waits are the one place where a hold is known to have run
past 1 s. The levers differ by part: templated transactions (FQ) remove
the client's part; a hot-row-last statement order shortens it for
payment; **running a lock holder first on its core's run queue**
shortens the queue's part; a holder's lock wait made a refusal changes
the parked part; a release before the sync returns changes the commit
part and is `[quiet-wrong]`; a commutative delta write (CN-7) removes
the lock itself.

**FS is the ceiling's wait statistics with the 19 fault-net waits read
first, the hold's anatomy, and a price for each lever that can be priced
without building it.** Its output is a table and the proposals for the
orders that follow (FS-Q6).

## 1. Rules

- **FS-R1. No remedy.** FS changes no lock rule, no release point, no
  wait policy, no run-queue order and no statement path. The engine
  changes it may carry are the fault net's line (FS-S1) and the hold
  accounting (FS-S2), each off the per-statement path or priced at the
  close.
- **FS-R2. Accounting before conclusion.** Every attribution of hold
  time is a `[measured]` figure from the views, S2's accounting or
  PostgreSQL's sampled waits, never an estimate from latency
  differences.
- **FS-R3. The two engines are driven alike.** Any harness arm is
  applied to KDS and PostgreSQL with the same statements in the same
  order, and an arm passes the scenario's five checks on both.
- **FS-R4. PostgreSQL's behaviour is read from its source.** What it
  holds across its commit flush, and how a lock waiter is woken, is
  cited from 18.7's source with file and line; nothing is read from
  memory.
- **FS-R5. An early release is not prototyped.** Releasing a row before
  its commit's sync returns lets another transaction read or overwrite a
  value not yet durable; FS may state what such a release would save,
  and nothing more.
- **FS-R6. The harness defaults do not move.** Every arm is opt-in by
  name; `warehouses = 2` and the statement order stay the defaults.
- **FS-R7. The hold is read at a round trip, not only on loopback.**
  Every round trip a transaction makes after taking a hot row lies
  inside the hold, and loopback's is microseconds where a client on
  another host adds tens to hundreds (FN §0 item 4). S3's 32-terminal
  cells are run at FN-S3a's added round trips as well as at 0 us, on
  both engines, with FN-R8's tool, and S5 prices each lever at each
  setting. A lever's price read on loopback alone is not reported as
  its price. FN-R7's placement, clock and harness-load records hold in
  every FS cell, and a run with a saturated harness is excluded.
- Measurement discipline as `bench/README.md` and `CLAUDE.md`: release
  build, results named by `git describe --tags`, the same-binary control
  for any A/B, the PostgreSQL floor on the same CPUs, each stage's
  measurement inside its 20 minutes, and **the last run of every
  repeated cell collects the ASH wait statistics** (`bench/README.md`,
  "The last run of a repeated cell collects its waits").

## 2. Items for the operator (FS-Q), CLA's proposals

| item | question | CLA's proposal |
|---|---|---|
| FS-Q0 | Open FS, and in what order against FN | **(a)** S0 and S1 open now: they need 8 warehouses only, which the harness runs today. S3 onward open after FN-S1 lands (32 warehouses, `relaxed` by name). (b) FS opens whole after FN-S1. (c) FS is folded into FN after FN-S5 |
| FS-Q1 | S3's PostgreSQL cells | **(a)** the PostgreSQL floor file's cells are the 8-warehouse floor; FS runs only the cells it lacks (32 warehouses) and its sampler as that file ran it; (b) FS runs its own throughout |
| FS-Q2 | Where the hold accounting lives (S2) | **(a)** per session, a running sum of each wait event's time while the session holds at least one tuple `U` or `X`, run-queue time included, read at the transaction's decide into `sys.wait_stats` as a second column (`held_us`) beside the event's own total; one counter an event a session, no per-lock structure. (b) a per-lock histogram in the lock table |
| FS-Q3 | Whether S2's accounting stays after FS | **(a)** it stays if the close's A/B shows it inside the same-binary floor, and is removed otherwise; (b) it is built behind a compile flag from the start |
| FS-Q4 | The fault net's line (S1) | **(a)** a waiter that reaches the net logs at `warn`, once: the unit, the holder's transaction id and core, the holder session's current wait event and its time in it, the holder's transaction age, the depth of the holder core's run queue and the task its core is running; the line is the only change, and it is written where the net already ends the wait |
| FS-Q5 | S1's and S3's cells | **(a)** S1: scenario 5's mix at 8 warehouses, 32 terminals, `relaxed` at 4 and 16 cores (rB4, rB16) and 8 terminals at 4 cores (rA4) as the no-contention control, `group` at 4 cores 32 terminals (gB4); S3: warehouses 8 and 32 x terminals 8 and 32 x `group` and `relaxed` at `cores = 4` on KDS, `synchronous_commit = on` on PostgreSQL, two rounds an engine, the engine order rotated |
| FS-Q7 | The round trips S3 and S5 read (FS-R7) | **(a)** FN-Q8's settings (0, 200 and 600 us added), with FN-S1's `tools/rtt_arm.sh`; S3 reuses FN-S3a's cells where they are the same cell and runs only those it lacks (8 and 32 terminals at 8 warehouses). (b) if the bench host refuses `tc`: the harness sleeps the setting before each statement's send, applied to both engines alike (FS-R3), and every file says the delay is client-side and not on the wire |
| FS-Q6 | What follows FS | written at S6 from what dominates the hold, as proposals for new orders; none of §4's levers is adopted by this order |

## 3. Stages

- **FS-S0 the premise.** `[source-read]` at the opening commit, each with
  path and line: every point at which a session holding a tuple `U` or
  `X` can stop running (a lock wait, a page read, the commit sync, the
  run queue, a cross-core step, between statements), which statements
  of scenario 5's mix run to their end without yielding, how the placer
  chooses a core at a transaction's head, where the fault net ends a
  wait, and where locks are released relative to the decide and the
  sync. PostgreSQL 18.7's release of a transaction's locks relative to
  its commit record's flush, and its wake of a lock waiter, read from
  its source (FS-R4). G0: the list is complete for the statements the
  mix runs, or the gaps are named.
- **FS-S1 the ceiling's wait statistics, the 19 fault-net waits first**
  (FS-Q4, FS-Q5). The net's line, then the S1 cells, each with: per
  core, the deltas over the mix window of `sys.wait_stats` and
  `sys.wait_histogram` (every event, `app.lock_wait`, `sched.run_queue`,
  `commit.wal_flush`, `io.page_read`, `xcore.*`), `sys.lock_waits`,
  `sys.ash` grouped by core, state and event, `sys.meta`'s per-core
  transaction ends, and the sessions placed on each core at intervals
  (`sys.session_state`); every fault-net line of the run. **rB4 is run
  in a loop inside the stage's budget until 19 net endings are recorded
  or the budget ends.** G1, for each net ending: the holder's state and
  what its core was doing, classed (the holder parked on another lock -
  a chain; the holder runnable behind its core's queue; the holder
  behind a non-yielding statement on its core; the holder parked on the
  commit sync; the holder idle on its client; other), with the count of
  each class. G2, for the cells: how the waits split by core and event
  at 32 terminals against 8, and whether lock wait, run-queue wait and
  imbalance across cores rise together. A defect found here is filed
  under `docs/inflight/bugs/`, not fixed in FS.
- **FS-S2 the accounting** (FS-Q2). As adopted; its cells: a held time
  that equals the sum of its parts on a scripted two-session conflict,
  a holder queued behind another task on its core accruing
  `sched.run_queue` held time, and a session holding nothing that
  accrues nothing. Shown: the suite passes; `sys.wait_stats` carries the
  column.
- **FS-S3 the anatomy** (FS-Q1, FS-Q5). Per cell: tps, per-kind
  percentiles, and for KDS the hold time of a transaction that took a
  hot row, split by wait event (`held_us`); for PostgreSQL the share of
  sampled `idle in transaction`, `Lock:transactionid` and the commit
  flush among the backends holding a warehouse or district row. Each
  32-terminal cell is read at every added round trip of FS-Q7, and the
  hold's `idle.client` part is reported beside the measured round trip
  times the round trips the transaction makes after its first hot row.
  G: a table, a row a cell and round trip, the hold's parts in µs and as
  shares, each engine beside the other.
- **FS-S4 (reserved for S1's findings).** If S1 names a class no lever
  of S5 covers, a stage is written here before S5 opens; else it is
  struck.
- **FS-S5 the levers priced without building them.**
  - **Hot row last** (FS-R3): a harness arm `--s5-hot-last` that moves
    payment's `w_ytd` and `d_ytd` updates to just before `COMMIT`,
    results unchanged (the order of commutative additions within one
    transaction). New order's district bump cannot move (its result is
    the order id). Run on both engines at the 32-terminal cells.
  - **A lock holder first on its core's run queue**: from S2 and S3, the
    hold time spent as `sched.run_queue` and the throughput the
    32-terminal cells would bound at without it - a `[design]` bound
    with its basis, not a measurement.
  - **Templated transactions (FQ)**: the same bound with the hold's
    `idle.client` part at zero, read at each added round trip; FQ's
    price on loopback is its lower bound, not its price.
  - **A holder's lock wait as a refusal**: the share of hold time parked
    on another lock, and the abort count that share implies at 8 hot
    rows.
  - **Release before the sync** (FS-R5) and **delta writes (CN-7)**: the
    hold time each would remove, read from S3's parts.
- **FS-S6 the reading and the close.** One table: a row a cell and
  round trip, KDS and PostgreSQL tps, the hold's dominant part on each engine, S1's classes
  of the fault-net waits, and each lever's price beside it. FS-Q6
  written. The close's A/B prices S1's line and S2's accounting against
  the base (FS-Q3). `known-gaps.md` brought to what was found.

## 4. What FS does not do

- It does not build FQ, a run-queue order, a wait policy, an early
  release or a delta verb; each is a later order's, written from S6.
- It does not change the placer or move a transaction between cores.
- It does not change the harness's defaults or any timed statement of
  scenarios 0 to 4.
- It does not replace FN: the server stop (FN-S0), the harness's
  32-warehouse limit (FN-S1) and the unnamed bound at 16 cores (FN-S4)
  stay FN's.
- It does not claim a PostgreSQL behaviour it did not read (FS-R4).

## 5. Stage log (CLA, appended as stages land)

### Written 2026-12-01

On `worktree-fs-hot-row-hold` from `d85f7e71e`, on the operator's word
(§0). No stage is opened and no code is written.

### Amended 2026-12-01

From `33c060d23`, on the operator's second word (`raft-marks-2026-12-01.md`
§3): §0 carries the PostgreSQL floor file, which reached `main` after the
first writing and shows the ceiling is not the mix's, and the scheduling
part of the hold (the run queue, a transaction pinned to its core, the
statements that do not yield); S1 is the ceiling's wait statistics with
the 19 fault-net waits read first, and the net's line carries the
holder's state; the accounting is S2, the anatomy S3, S4 is reserved for
S1's findings, the levers are S5 with a lock holder first on its run
queue added, the close is S6. Every `[source-read]` line of §0 was read
at `33c060d23` in this session; every `[measured]` line is quoted from
the named file.

### Amended 2026-12-01, second

From `d1b719ee0` (`v3.5.3-154-gd1b719ee0`), on the operator's word
(`raft-marks-2026-12-01.md` §5), documents only, alongside FN's
amendment of the same commit: the status header, FS-R7 (the hold read
at an added round trip; FN-R7's placement and harness load in every
cell), FS-Q7, S3's cells and table by round trip, S5's FQ bound by
round trip, and S6's table. Nothing built, run or measured.
