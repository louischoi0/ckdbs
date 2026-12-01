# Work order FN - scenario 5 above one core: the stop mid-mix found, the harness freed of its eight-warehouse limit, and the plateau read beside PostgreSQL on the same CPUs

Status: **OPENED 2026-12-01** in workflow mode under the auto gate
(runner run 1796091858489), on worktree `wf-fn` cut from `dev` at `05a3e8c84`
(`v3.5.3-151-g05a3e8c84`); every FN-Q item is marked with CLA's proposal,
adopted under auto gate (§2). FN-S0 to FN-S2 landed (§5). Written 2026-11-29
(`raft-marks-2026-11-29.md` §11), on the operator's word *"how should we approach improving
performance"*, answered by CLA's five-step proposal, and then *"write the
milestone"* (both given in Korean, rendered here). Written by CLA in a
claude.ai session on `fn-scenario-5-above-one-core`, a branch of the
session's clone and no worktree, from `ae887d44`, documents only. Nothing
was built or run.

Tags: `[operator]`, `[source-read]`, `[measured]` (quoted), `[design]`,
as in DT's order.

Related:
`bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md` (the
baseline);
`bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md` (the
sync split);
`docs/inflight/bugs/server-drops-every-connection-mid-mix.md` (A8b);
ES (`workorder-es-many-clients-at-eight-cores.md`, written, not opened),
whose scenario 5 arm this order takes (FN-Q1);
`bench/v3.5.1/results-eo-close-v3.5.1-63-g9543cf720.md` (the last
PostgreSQL floor for scenario 5, at `cores = 1`).

## 0. What FN is

`[measured]` The two core-scaling files, both on the engine of
`4ca8ec4ea`, say this of eqbench scenario 5's mix at `group`:

- 1,966 tps at 2 cores with 4 terminals, 3,376 at 4 cores with 8, and no
  more after: 3,535 at 8 cores, 3,575 at 16 (the baseline, series A).
- **The plateau has two causes that take turns** (the sync split). At 8
  terminals and 4 cores the commit sync binds: `relaxed` reads 4,761 tps
  against `group`'s 3,027 (+57 %, outside the floor), at 1.48
  transactions a device sync. At 32 terminals it does not: `relaxed`
  reads 3,933 (4 cores) and 3,796 (16 cores) against 4,036 and 3,198,
  inside a 26 % floor, and the row lock wait is 26 % of a transaction
  where it was 7 %.
- **With neither bound present, 16 cores still buy nothing**: rA16 (8
  terminals, `relaxed`, no lock wait) reads 4,155 tps against rA4's
  4,761, and 44 % of the 16-core server's CPU is kernel time. The bound
  is unnamed.
- One run of 15 at 8 cores (A8b) ended with the server on its clean
  shutdown path 3 s into the mix. The cause is not found.

`[design]` Three things stand between those readings and a remedy, and FN
is those three and nothing else:

1. **A server that stops under load with no line at `warn`** makes every
   8-core figure from this harness provisional (the bug file's own
   words). It is first.
2. **The hot-row reading cannot be tested**: 8 warehouses is the
   harness's ceiling, not the scenario's. `[source-read]` At `41da315b`,
   `tools/eqbench/src/scenarios/s5_orderentry.rs:807-809` calls
   `scalar()` twice a warehouse in check 1, and `scalar()` (`:793-794`)
   prepares a new named statement at every call; a KWP session holds 64
   (`CLAUDE.md`, Wire protocol). The baseline's 16-warehouse run panicked
   there.
3. **No PostgreSQL figure exists for this shape on the same CPUs.** EO's
   floor ran KDS at `cores = 1`; both core-scaling files cut the floor.
   Whether about 3.5k tps at 32 terminals on 8 warehouses is the
   engine's ceiling or the workload's is not known, and a remedy for
   lock holds is priced very differently in the two cases.

**FN builds no engine remedy.** It ends with the bound of each cell named
beside PostgreSQL's figure for it, and the remedy orders are written from
that (FN-Q6). The one engine change it may carry is a log line (FN-Q2).

## 1. Rules

- **FN-R1** Every engine gets the same CPUs in a cell: KDS at `cores = N`
  on CPUs 0 to N-1, PostgreSQL's container cgroup pinned to the same CPUs
  0 to N-1, the harness on CPUs 16 to 23 (ES-R1, restated for N).
  **N is 4 and 8 only**: both sets are P-cores on the bench host, and the
  16-core cell puts eight reactors on E-cores (the baseline's stamp), so
  it is S4's diagnostic and never a comparison.
- **FN-R2** A harness change is its own stage, landed before the first
  measured cell and never inside a measurement stage (`bench/README.md`:
  "a driver change inside a measurement stage measures the driver"). The
  mix's timed path is not touched; S1 shows that by its diff.
- **FN-R3** No delta is taken against EO's `cores = 1` cells or against
  the two core-scaling files as an engine change: the harness's hash
  moves at S1, so S2 opens its own series. The core-scaling files are
  read for shape only.
- **FN-R4** Oracle's figures stay out of the tree, and no Oracle arm is
  run (`bench/README.md`, "The Oracle control").
- **FN-R5** A remedy belongs to a later order. A cause S5 names that an
  existing order owns (EN, EQ, DY, ES) is handed to it.
- **FN-R6** `bench/README.md`'s rules, the 20-minute stage budget and the
  one-hour milestone budget hold; what is cut to fit is named in each
  results file.

## 2. Items for the operator (FN-Q), CLA's proposals

| item | question | proposal | mark |
|---|---|---|---|
| FN-Q0 | Open FN, and before any remedy for the plateau | **(a)** yes | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489) |
| FN-Q1 | ES's scenario 5 arm (terminals 1 to 8 at `cores = 8`) overlaps S2 and S3 | **(a)** FN takes scenario 5 above one core; ES keeps scenarios 0 and 1 and its S1 to S3, and its header is amended at FN's opening, not before. (b) ES is withdrawn and its scenario 0 and 1 arms added here. (c) both stand and scenario 5 is measured twice | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489) |
| FN-Q2 | A stop of the instance is logged at `Info` only (`src/server/expeditor.cpp:2251`, `src/server/tcp_server.cpp:1180`, as read by the bug file at `4ca8ec4ea`), so a `warn` server leaves no line saying why it stopped | **(a)** every path that returns `Serve()` logs one line at `warn` naming its reason (signal and number, a client's `STOP` and its session, a scheduler stop): one line a process life, no statement path touched; a build input, so the suite runs. (b) no engine change: S0 and every later cell run at `log_level = info`, and each results file says so | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489) |
| FN-Q3 | S0's bar, at an incidence of 1 in 15 | **(a)** S0 loops the A8 cell inside its budget with the sender of any signal recorded. Reproduced: the cause is named, and a defect in the engine is fixed here only if it is the stop path itself, else it gets its own order. Not reproduced: the bug file is updated with the count, stays open, and S2 to S4 run with FN-Q2's line in place so a recurrence names itself. FN does not wait on a reproduction | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489) |
| FN-Q4 | S2's and S3's cells | **(a)** scenario 5's mix, `group` against PostgreSQL 18.7 at its defaults (`synchronous_commit = on`): warehouses 8 and 32, terminals 8 and 32, four cells an engine a core count, two rounds with the engine order rotated. `relaxed` is not paired (PostgreSQL's `synchronous_commit = off` is not the same contract) and is S4's | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489) |
| FN-Q5 | The bar for "the engine's ceiling" | **(a)** none set in advance. S5 reports, per cell, KDS's rate over PostgreSQL's with both spreads and each engine's dominant wait, and a ratio inside the larger spread carries no claim | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489) |
| FN-Q6 | What follows FN | written at S5 from what dominates, as proposals for new orders; the candidates in §4 are not adopted by this order | as proposed, CLA's proposal, adopted under auto gate (runner run 1796091858489) |

## 3. Stages

- **FN-S0 the stop** (FN-Q2, FN-Q3). `[source-read]` first: every path by
  which `Serve()` returns OK, and whether each leaves a line, recorded
  with path and line at the opening commit. Then FN-Q2's line if (a).
  Then the A8 cell (8 cores, 16 terminals, `group`, the baseline's
  `cell.sh`) in a loop, with the sender of a signal recorded (an audit
  rule on `kill` and `tgkill`, as the bug file proposes, or what the host
  allows; the results file names which). G0: the bug file carries the
  count and either the cause or "not reproduced in N".
- **FN-S1 the harness** (FN-R2). Check 1's two statements prepared once
  outside its loop, as check 2's already are (`s5_orderentry.rs:817-819`);
  every other `scalar()` call in a per-warehouse loop read and fixed the
  same way; `--kds-durability relaxed` accepted by name
  (`tools/eqbench/src/main.rs:92-97` panics on it; the sync split's cells
  used `default`). Shown: the diff touches no statement of the timed
  phases; an 8-warehouse run passes its five checks; a 32-warehouse run
  loads and passes them, with its load time, which sizes S2. The new
  `eqbench` hash is recorded.
- **FN-S2 the floor at `cores = 4`** (FN-Q4, FN-R1): 4 cells x 2 engines
  x 2 rounds. Per run: throughput, the all-kinds and per-kind
  percentiles, server CPU an operation, KDS's `sys.wait_stats` by class
  and its `wal_syncs` and `wal_sync_synced` deltas (the sync split's
  core-0 sampler), PostgreSQL's wait sample (EO's profile pass). If the
  32-warehouse load does not fit the budget, the second round of the
  8-warehouse cells is what is cut, and the file says so.
- **FN-S3 the floor at `cores = 8`**: the same cells and readings.
- **FN-S4 the unnamed bound**: rA16's cell (16 cores, 8 terminals,
  `relaxed`) and the same server idle, each under `strace -c -f`, and
  per-thread CPU with the threads named if the build names them. One
  reading asked: what the 44 % of kernel time is. A diagnostic; no
  comparison and no bar.
- **FN-S5 the reading and the close**: one table, a row a cell - KDS
  tps, PostgreSQL tps, the ratio and its floor, each engine's dominant
  wait - and under it what binds each KDS cell, with its source and the
  order that owns it or "none". FN-Q6 written. `known-gaps.md` and the
  bug file brought to what was found. The close's suite is owed only if
  FN-Q2 (a) changed a build input.

## 4. What FN does not do

- It does not shorten a lock's hold, widen a group commit, or touch the
  placer or the WAL stream. `[design]` The candidates S5 will weigh, each
  unadopted and each a later order's:
  - **a writing transaction's row locks released before its sync returns**
    (the sync split: "locks held through the sync are the coupling").
    **`[quiet-wrong]`**: another transaction would read or overwrite a
    value that is not yet durable, so its own acknowledgement must wait
    on that sync, and a failed sync must fail every transaction that
    read past it. No such dependency is tracked today. An exploratory
    order with its proof first, and only if S5 shows PostgreSQL ahead on
    the 32-terminal cells;
  - **more transactions a device sync at low concurrency** (1.48 a sync
    at 8 terminals): any wait before a sync is a constant, and a constant
    is set from a measurement or not at all;
  - **the kernel time of an under-loaded many-core server**: whatever S4
    names.
- It does not read PostgreSQL's lock or commit behaviour from memory: a
  claim S5 makes about what PostgreSQL holds across its flush is read
  from its release source and cited, as BA §1 did.
- It does not run scenarios 0 to 4, `strict`, or an Oracle arm.
- It does not move the harness's defaults: `warehouses = 2` stays the
  default, and 32 is an arm.

## 5. Stage log (CLA, appended as stages land)

### Written 2026-11-29

On `fn-scenario-5-above-one-core` from `ae887d44`, documents only. Not
opened; no build, no run, the suite not executed. The readings of
`s5_orderentry.rs` and `main.rs` in §0 and §3 are at `41da315b`, and
`git diff 41da315b ae887d44` touches no file under `src`, `include`,
`tools`, `tests` or `scripts`; the two `src/server` citations are the bug
file's, at `4ca8ec4ea`, and are re-read at S0.

First committed in the session's clone as EW at `bad81e82`, never pushed:
`ae887d44` had taken the letters EW to FM by then, so this order is FN.
**The order's text reached `main` at `9c6763e1` alone**, with its header
still naming the main checkout and without its register, index and raft
rows: the script that wrote them failed and the push went out regardless.
The commit after it carries the corrected header and the rows.

### FN opened, 2026-12-01

In workflow mode under the auto gate (runner run 1796091858489), on worktree `wf-fn`
at `05a3e8c84` (`v3.5.3-151-g05a3e8c84`), cut from the local `dev`, which
held FE's close and was ahead of `origin/dev`. FN-Q0 to FN-Q6 are marked in
§2 with CLA's proposals; none is the operator's own mark. ES's header is
amended as FN-Q1 (a) says. The run's reports to the milestone runner are
`msync`'s.

### FN-S0, 2026-12-01: the stop paths read, the `warn` line built, the A8 cell looped 12 times - not reproduced

**The source read** (`[source-read]`, on `wf-fn` at `05a3e8c84`).
`main.cpp:539-545` prints `stopped; N pages persisted` only where `Serve()`
returned OK, and `Serve()` (`src/server/expeditor.cpp:1780-1783`) returns OK
only once core 0's `scheduler.Run()` has returned (`:2621`), which leaves
its loop on `stopped_` alone (`src/sched/scheduler.cpp:572`). Under `src/`
four sites stop a scheduler, and three can stop core 0's:

| path | site | what it logged |
|---|---|---|
| `SIGTERM` or `SIGINT`, read from the signalfd | `expeditor.cpp:2283-2290` | `Info`, `stopping on signal N` (`:2287`) |
| a client's `STOP` over KWP, on core 0's listener | `tcp_server.cpp:1187-1198` | **nothing, at any level** |
| a client's `STOP` on the debug text port | `tcp_server.cpp:1219-1244` | `Info` (`:1235`); the port is off unless `debug_text_port` is set, and the cell's config does not set it |
| a client's `STOP` on a peer's listener, routed by `instance_stop` | `expeditor.cpp:2127-2132`, through the two `tcp_server.cpp` sites | `Info`, `stop routed from a peer` (`:2128`), and the text site's line |

The fourth, `BroadcastShutdown` (`expeditor.cpp:1706`), stops the peers
after core 0 has left its loop. So A8b's server, which wrote its `stopped;`
line, was stopped by a signal or by a KWP `STOP` statement on port 15801 -
`STOP` is `admin`-classed and the statement-class roles are off by default,
so any connection's. The bug file's candidate 2 as written ("a scheduler
stop with no signal behind it") has no caller in `kds_server`.

**Built** (FN-Q2 (a)), at `a25bdd434`: the signal's line is at `warn` and
carries the number, the sender's pid and uid from the signalfd's
`siginfo` and the sender's process name (`/proc/<pid>/comm`, printable
ASCII only; the command line is not read - its arguments are another
process's); a client's `STOP` logs at `warn` on both sites with its fd, KWP
session id and peer address, before the flush that can close the client;
`Expeditor::stop_named_` is set by each, and `RunUntilStopped` says at
`warn` that core 0's reactor was stopped by no signal and no `STOP` where
it is clear. No statement path is touched. `manual/server/server.md` §2
says what the line carries. Tests: `StopSignalTest` reads the sender of its
own `raise`, and `ExpeditorTest.AClientsStopLeavesAWarnLineNamingItsSessionAndPeer`
stops a two-core instance at `log_level = warn` by a KWP `STOP` and reads
the line.

**The review** (`critics-developer`, the uncommitted diff over `05a3e8c84`):
one correctness bug and five cleanups. Applied: (1) **a use-after-free** -
the new line read `conn.kwp` and the fd after `FlushOutbox`, which closes
and erases the client on `EPIPE`; both sites now log before the flush; (2)
the header's "one line a process life" was false where two stops race, and
says so now; (3) the signal handler and core 0's listeners share one stop
closure; (5) the sender's name is written printable-ASCII only. Rejected:
(4) a private `StopInstance()` for `tcp_server.cpp`'s two stop branches -
the duplication is older than FN and the change stays off the header; (6)
`?` for a channel connection's peer - `getpeername` on a descriptor that is
no socket already answers `?`. Aspects that do not apply: no on-disk
format, no record kind and no statement path is touched, so no recovery and
no per-statement overhead aspect; the cross-core aspect is the atomic a
peer's listener sets, which the review read.

**The suite** (the hook's range, `ctest -LE bs-nightly -j4`): 5,651 of 5,651
on the tree `a25bdd434` commits. The first run, before the review's fixes,
failed `KwpLoadServerTest.ALoadSessionOutlivesTheLifetimeCeilingThatEndsATextTransaction`
in 0.01 s and passed it alone; that is KG-473's signature (a fixed port
held by another process), and the two runs after it passed whole (5,650 of
5,650, then 5,651 with the new cell).

**The loop** (`[measured]`, `bench/v3.5.3/results-fn-s0-stop-loop-v3.5.3-152-ga25bdd434.md`):
the A8 cell 12 times in 14 minutes, Release `kds_server` of `a25bdd434`,
`log_level = warn`. **Not reproduced in 12**: every server was alive when
eqbench returned, no stop line preceded the cell's own kill, every run
passed its five checks with no failed transaction. Every cell's own kill
was named by the new line (`stopping on signal 15 from pid <the loop> uid
1000 [s0-loop.sh]`). **The sender is recorded by that line, not by an audit
rule**: `auditctl` needs root and a privileged command is refused under the
auto gate. G0 is met as "not reproduced in 12": the bug file carries the
count and stays open, and S2 to S4 run with the line in place (FN-Q3).

Overhead: not measured; a stop is one event a process life and no
statement path changed. Measured at the milestone's close only if S5 finds
a reason to.

### FN-S1, 2026-12-01: the harness freed of its warehouse ceiling, `relaxed` accepted by name, the cell driver landed

**FN-S0's offer to `dev`** (rule 2b): skipped. `git merge-tree` of
`59983bf34` over `origin/dev` at `c95c63916` conflicts - `wf-fn` was cut
from the local `dev`, which holds FE's close and was never pushed, and
`origin/dev` has moved since. Nothing was resolved or pushed; the close's
merge carries it.

**The change** (`tools/eqbench`, on `wf-fn`; FN-R2): `checks()` prepares
check 1's two statements once outside its loop
(`src/scenarios/s5_orderentry.rs`), a NULL read as 0 as `scalar()` reads it
(`first_or_zero`); `--kds-durability relaxed` is wire value 3
(`src/main.rs`; `protocol.md` §4, "3 = D3 relaxed"). No other `scalar()`
call of scenario 5 is in a loop. **The ceiling was 11 warehouses, not 8**
(`[source-read]`, the review's count): the checks run on a terminal's
connection, which holds 29 named statements (28 from `prepare()`, 1 from
the session key), so `scalar()`'s 2 a warehouse beside the 12 others fit
under 64 up to 11 warehouses; the checks now add 14 whatever the scale.
`eqbench`'s hash moves: sha256 `6c7714235929633d…` (S0 ran
`d0d1921a599a9cb9…`).

**The driver** (`bench/v3.5.3/archive/fn/`): `cell.sh` (one cell, either
engine, the sync split's `cell2.sh` and `matrix.py`'s PostgreSQL handling
in one script, with FN-S0's stop check in every KDS cell), `run.sh` (a
stage's cells, resumable, with a deadline), `summ.py`, `sampler.py` (the
sync split's, its library path from the environment), `threads.py`,
`watch.sh` (the 60 s watchdog).

**Shown** (`[measured]`, Release `kds_server` of `a25bdd434`, 4 cores on
CPUs 0 to 3, 8 terminals, a 10 s mix - a check of the harness, not a rate;
`archive/fn/s1/`):

| cell | engine | warehouses | load s | checks | failed transactions | mix tps (10 s) |
|---|---|---|---|---|---|---|
| check-w8 | KDS, `group` | 8 | 22.9 | 5/5 | 0 | 5,851 |
| check-w32 | KDS, `group` | 32 | 112.4 | 5/5 | 0 | 1,140 |
| check-w32-relaxed | KDS, `relaxed` | 32 | 81.2 | 5/5 | 0 | 5,328 |
| check-w32-pg | PostgreSQL 18.7 | 32 | 89.2 | 5/5 | 0 | 4,326 |

`relaxed` is in effect where it is named: 104 transactions a device sync
against `group`'s 2.9 and 1.05. **check-w32's 1,140 tps is a reading S2
must take, not a harness fault**: its commit flush wait is 12.1 ms mean at
396 syncs a second where check-w8's is 0.39 ms at 5,559, in the 10 s after
a 112 s load of four times the data. S2's 30 s mix says whether it lasts.

**The review** (`critics-developer`, the `tools/eqbench` diff and the
driver): the harness diff is correct - it touches no statement of the
warm-up, alone or mix phases, the NULL reading is unchanged and the wire
value is the spec's. Ten findings on the scripts; applied: the sampler is
stopped and waited for before the port is reused (1), a left-over
PostgreSQL container is removed before `pg-up` and after a failed one (2),
a failed strace start leaves nothing and a held port fails the cell (3),
the sampler and the thread snapshots run on the harness's CPUs (4), the
idle cell runs no sampler (5), `summ.py` survives a JSON with no mix (6),
`run.sh` says PostgreSQL's two rounds differ by the instruments (7), the
snapshot subshell is ended with its cell (8), `timeout --foreground` keeps
eqbench in the driver's process group (9), and the nits (10). Rejected:
none. **One defect the review did not see**: `watch.sh` opened the
driver's log before its directory existed, so the first S1 launch started
nothing and gave up after four tries (S0 lost one minute to the same);
fixed, and S1's cells ran after it.

**What sizes S2** (FN-R6): a 32-warehouse cell is about 2.5 minutes, 80 to
110 s of it the load, so 4 cells x 2 engines x 2 rounds is about 29
minutes and the order's own cut (the 8-warehouse cells' second round)
still leaves 24. **S2 and S3 are cut to**: a 30 s mix, round 1 whole, and
round 2 for the two 32-terminal cells only - about 20 minutes a stage. The
8-terminal cells get one run each, and their floor is S0's run-to-run
spread, not their own.

**The suite**: not run for S1. No file the suite builds or reads changed
(`tools/eqbench` is cargo's, the driver is shell and Python under
`bench/`); the last run is S0's, 5,651 of 5,651 at `a25bdd434`.

### FN-S2, 2026-12-01: the floor at `cores = 4` - PostgreSQL ahead in every cell, and KDS bound by the wait for its commit's sync

`[measured]` `bench/v3.5.3/results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md`,
on `wf-fn` at `0868f4032` (the engine `a25bdd434`'s), 03:19 to 03:37 UTC,
18 minutes; raw cells in `bench/v3.5.3/archive/fn/s2/`. FN-S1's offer to
`dev` was skipped on the same conflict as FN-S0's.

| warehouses | terminals | KDS tps (r1, r2) | PostgreSQL tps (r1 timed, r2 profiled) | KDS / PG, r1 | of means | larger spread |
|---|---|---|---|---|---|---|
| 8 | 8 | 3,868 | 6,554 | 0.59 | - | one round |
| 8 | 32 | 3,972, 4,656 | 6,306, 6,603 | 0.63 | 0.67 | 16 % |
| 32 | 8 | 4,649 | 6,707 | 0.69 | - | one round |
| 32 | 32 | 5,068, 4,958 | 6,581, 4,559 | 0.77 | 0.90 | 36 % |

- KDS is behind in every cell; at 8 warehouses and 32 terminals by about a
  third, outside the spread. At 32 and 32 the means carry no claim (FN-Q5).
- 32 warehouses take KDS's lock wait from 869 and 544 µs an operation to 0;
  the rate it buys (+16 % of means) is inside the spread.
- **`commit.wal_flush` is KDS's largest wait in all four cells** (0.93 to
  3.9 ms an operation), at 1.3 to 2.2 transactions a device sync. At 32
  terminals a commit waits about nine sync periods with 14 to 18 commits
  waiting and two released a sync.
- KDS uses 1.6 to 2.0 of its 4 CPUs and still reads 0.77 to 1.1 ms of
  `sched.run_queue` an operation at 32 terminals.
- S1's check-w32 reading (1,140 tps in the 10 s after the load) did not
  last: the 30 s mix at 32 warehouses and 8 terminals reads 4,649.

**Cut** (FN-R6): a 30 s mix; the 8-terminal cells have one round, and FN-S0's
18 % is the floor read for them. **Not measured**: PostgreSQL's WAL flushes
a second; per-thread CPU (the snapshot needs a 33 s mix, and the cut made
it 30 - a fault of the cut, found here). Every cell passed its five checks;
no server stopped on its own.

**The review** (`critics-developer`, the results file): the tables'
arithmetic and `compare.py`'s two formulas verified; six findings on the
prose, all applied - "ahead by about a third" was the wrong direction of a
0.67 ratio (PostgreSQL runs 1.5 times KDS's rate), "a quarter of KDS's
rate" and "still behind" claimed from figures inside a spread, "about 18
commits waiting" is 14 to 18 over the four 32-terminal runs, the run-queue
range began at 0.77 not 0.8, and "its WAL write lock" named a PostgreSQL
internal the order's §4 keeps out. `compare.py` and `mkresults.py`'s
template step were written during this stage: they read the cells' JSON
and measure nothing (FN-R2 is about the driver).

**The suite**: not run; no file it builds or reads changed. **Overhead**:
not measured; measured at the milestone's close if at all (FN builds no
engine change but S0's line).

### FN-S3, 2026-12-01: the floor at `cores = 8` - KDS at 0.36 to 0.51 of PostgreSQL's rate, and slower than at four cores

`[measured]` `bench/v3.5.3/results-fn-s3-floor-cores8-v3.5.3-154-g0868f4032.md`,
the engine `a25bdd434`'s, 03:37 to 03:56 UTC, 19 minutes, FN-S2's cells and
cuts with `cores = 8`; raw cells in `bench/v3.5.3/archive/fn/s3/`. FN-S2's
offer to `dev` was skipped on the same conflict.

| warehouses | terminals | KDS tps (r1, r2) | PostgreSQL tps (r1 timed, r2 profiled) | KDS / PG, r1 | of means | larger spread |
|---|---|---|---|---|---|---|
| 8 | 8 | 3,572 | 7,227 | 0.49 | - | one round |
| 8 | 32 | 4,032, 2,698 | 8,722, 7,506 | 0.46 | 0.41 | 40 % |
| 32 | 8 | 2,696 | 7,421 | 0.36 | - | one round |
| 32 | 32 | 3,783, 3,605 | 8,748, 5,815 | 0.43 | 0.51 | 40 % |

- Each two-round ratio is further from 1 than its spread: the claim stands.
- **Four more CPUs buy PostgreSQL 10 to 38 % (round 1) and buy KDS
  nothing**; at 32 warehouses and 32 terminals KDS falls 26 % of means
  from four cores to eight, with spreads of 2 % and 5 %.
- `commit.wal_flush` is the largest wait in every cell again, and longer:
  1.5 to 2.2 ms an operation at 8 terminals, 4.9 to 9.0 at 32, at 1,007 to
  2,344 device syncs a second (four cores: 2,225 to 3,523) and 1.5 to 2.7
  transactions a sync.
- A KDS operation costs 454 to 733 µs of CPU against 345 to 500 at four
  cores; the server uses 1.3 to 2.8 of its 8 CPUs.

Every cell passed its five checks; no server stopped on its own. **The
review**: read at FN-S5 with FN-S4's file, in one pass - the run's budget
did not hold a pass a stage, and that is a departure from the Session
Workflow's step 2, named here. **The suite**: not run; no file it builds
or reads changed.

### FN-S4, 2026-12-01: the kernel time by syscall - a statement's own calls, and an idle reactor that wakes every millisecond

`[measured]` `bench/v3.5.3/results-fn-s4-kernel-time-16-cores-v3.5.3-155-g2646468ef.md`,
the engine `a25bdd434`'s, 03:56 to 04:01 UTC; `archive/fn/s4/`. FN-S3's
offer to `dev` was skipped on the same conflict.

- **rA16 under `strace -c -f`**: a statement is one `read`, one `sendto`,
  1.33 `epoll_wait` and 0.45 `futex` (31 % of the `futex` calls return an
  error). The 8 reactors holding the 8 sessions carry the CPU, 13 to 17 %
  system and 10 to 14 % user each under the tracer; the other 8 carry 1 %.
  So the kernel time is not the idle cores' - by count it is the socket
  pair and the poll around each statement, plus the `futex` calls.
- **An idle reactor never blocks longer than 1 ms**: every idle
  `epoll_wait` asks 1 ms or 0 (85,836 and 89,852 of 175,688 calls in 6 s
  at 16 cores), about 2,000 calls a second a reactor, though the idle
  block is 10 ms by default (`scheduler.hpp:78`). With no tracer an idle
  server uses 18 % of one CPU at 16 cores, 5.8 % at 4 and 2 % at 1. Each
  core arms a `wal_drain_interval_ns` timer (`core_runtime.cpp:434`);
  that it is the 1 ms timer is unverified.
- **The build names no thread**: all 24 read `kds_server`.
- **Not answered**: how the kernel CPU divides between the socket calls,
  the poll and the `futex` calls. `perf` is not on the host and `strace`
  counts calls, not CPU. The one reading the order asks is answered by
  count only.

`idle-poll.sh` and `idle-cpu.sh` were written in this stage to follow the
idle cell's count up; they start a server and run no client. The first
count of the trace dropped every call that blocked (strace splits those
over two lines), read as "a 0 ms timeout only", and was recounted before
it was written down. **The review**: at FN-S5, with FN-S3's (as there).
**The suite**: not run; no file it builds or reads changed.

### FN-S5, part 1, 2026-12-01: the reading over S2 to S4 (the close is not made - see the next entry)

One row a cell. Throughput is the mix's, round 1 then round 2 where there
is one; PostgreSQL's round 2 is its profiled round. The floor is the
larger spread of the two engines' rounds, or FN-S0's 18 % where the cell
has one round. Waits are µs an operation, KDS's from `sys.session_waits`
and PostgreSQL's sampled at 1 ms in its profiled round.

| cores | warehouses | terminals | KDS tps | PostgreSQL tps | KDS / PG (r1; means) | floor | claim | KDS's largest waits | PostgreSQL's largest waits |
|---|---|---|---|---|---|---|---|---|---|
| 4 | 8 | 8 | 3,868 | 6,554 | 0.59 | 18 % | behind | `commit.wal_flush` 1,156 | not sampled |
| 4 | 8 | 32 | 3,972, 4,656 | 6,306, 6,603 | 0.63; 0.67 | 16 % | behind | `commit.wal_flush` 3,643 to 3,894, `sched.run_queue` 770 to 887, `app.lock_wait` 544 to 869 | `WALWrite` 2,150, `transactionid` 1,035 |
| 4 | 32 | 8 | 4,649 | 6,707 | 0.69 | 18 % | behind | `commit.wal_flush` 934 | not sampled |
| 4 | 32 | 32 | 5,068, 4,958 | 6,581, 4,559 | 0.77; 0.90 | 36 % | none (FN-Q5) | `commit.wal_flush` 3,133 to 3,281, `sched.run_queue` 1,079 to 1,093 | `WALWrite` 6,061 |
| 8 | 8 | 8 | 3,572 | 7,227 | 0.49 | 18 % | behind | `commit.wal_flush` 1,456 | not sampled |
| 8 | 8 | 32 | 4,032, 2,698 | 8,722, 7,506 | 0.46; 0.41 | 40 % | behind | `commit.wal_flush` 4,941 to 8,998, `app.lock_wait` 516 to 557 | `WALWrite` 1,997, `transactionid` 1,116 |
| 8 | 32 | 8 | 2,696 | 7,421 | 0.36 | 18 % | behind | `commit.wal_flush` 2,161 | not sampled |
| 8 | 32 | 32 | 3,783, 3,605 | 8,748, 5,815 | 0.43; 0.51 | 40 % | behind | `commit.wal_flush` 5,076 to 5,686, `sched.run_queue` 676 to 725 | `WALWrite` 4,459 |

**What binds each KDS cell.**

| bound | cells | source | owner |
|---|---|---|---|
| The wait for the commit's sync: `commit.wal_flush` is the largest wait in all eight cells, at 1.3 to 2.7 transactions a device sync; at 32 terminals a commit waits about nine sync periods at four cores and the syncs come less often at eight (1,007 to 2,344 a second against 2,225 to 3,523) | all eight | FN-S2 and FN-S3, `sys.session_waits` and core 0's `sys.meta` WAL counters | **none open**: EQ, ET and FA are closed and DY was abandoned; ES keeps scenarios 0 and 1 |
| The row lock wait, 0.5 to 0.9 ms an operation, gone at 32 warehouses; its worth in rate at four cores (+16 % of means) is inside the spread | 8 warehouses at 32 terminals, both core counts | the same | FS (`workorder-fs-*`, written 2026-12-01 on `dev`: the hot row's hold) |
| Eight cores slower than four at 32 warehouses and 32 terminals (-26 %), with a KDS operation's CPU up from 345-500 to 454-733 µs | 8-core cells | FN-S3 beside FN-S2 | none; the first bound's order reads it, since the sync rate is what moved |
| The kernel time of rA16: a statement's `read`, `sendto`, 1.33 `epoll_wait` and 0.45 `futex`; not divided by CPU | the 16-core diagnostic | FN-S4 | none |
| An idle reactor's wake every millisecond, 1 % user and 1 % system of a CPU a reactor | every core count | FN-S4 | none (KG-479) |

**FN-Q5's question, answered as far as the cells go**: about 3.5k to 5k tps
on these cells is not the workload's ceiling - PostgreSQL at its defaults
reads 6.3k to 8.7k on the same CPUs, device and client - and it is not the
hot rows' either, which 32 warehouses remove without closing the gap.
What PostgreSQL does across its flush is not claimed (§4): its WAL
flushes a second were not measured, so no transactions-a-sync figure
stands beside KDS's 1.3 to 2.7.

**FN-Q6: what follows, as proposals for new orders. None is adopted here;
each is CLA's proposal.**

1. **The commit's wait above one core, measured before anything is built.**
   Basis: the largest wait in all eight cells, and the write axes are 55 of
   the 100 points the working rules weigh (update 25, insert 20, delete
   10). First stage: the WAL writer's timeline a sync (its write, its
   `fdatasync`, the wake of its committers and the gap to the next), the
   count of commits appended and not yet durable when each sync begins,
   and PostgreSQL's WAL flushes a second in the same cells
   (`pg_stat_wal`), so that "two commits a sync with fourteen waiting" is
   either a batch the sync does not take or a wait the sync does not own.
   The remedy is priced from that. Trade-off: a stage that builds nothing.
2. **FS takes the row lock's hold** (written on `dev`); FN's cells give it
   its premise: 0.5 to 0.9 ms an operation at 8 warehouses and 32
   terminals, and the lock wait is the third wait there, not the first.
   The `[quiet-wrong]` candidate of §4 (locks released before the sync
   returns) is **not proposed**: shortening the sync wait shortens every
   hold by the same time, so it is weighed after proposal 1.
3. **The idle reactor's millisecond wake** (KG-479): find the timer by
   owner, then let an idle reactor block to the scheduler's own cap.
   Basis: 18 % of a CPU for an idle 16-core server. Trade-off: small, and
   below proposal 1 on every weight.
4. **Thread names and a profiler on the bench host** (KG-480): a
   `pthread_setname_np` a thread and `perf` installed by the operator;
   without them the next kernel-time question ends where FN-S4 did.

**The wait-before-sync constant of §4** ("more transactions a device sync
at low concurrency") is not proposed: proposal 1's first stage says
whether a wait would be covering commits that are already there.
