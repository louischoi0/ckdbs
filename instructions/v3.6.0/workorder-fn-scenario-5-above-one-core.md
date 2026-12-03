# Work order FN - scenario 5 above one core: the stop mid-mix found, the harness freed of its eight-warehouse limit, and the plateau read beside PostgreSQL on the same CPUs

Status: **CLOSED NARROW 2026-12-01** - in workflow mode under the auto gate
(runner runs 1796091858489 and 1796098938893), on worktree `wf-fn` cut from
`dev` at `05a3e8c84` (`v3.5.3-151-g05a3e8c84`); every FN-Q item is marked with
CLA's proposal, adopted under auto gate (§2, §2a). FN-S0 to FN-S4, FN-S1a,
FN-S3a, FN-S4a and FN-S5 landed; what makes the close narrow is named in §5's
last entry. Written 2026-11-29
(`instructions/v3.5.0/raft-marks-2026-11-29.md` §11), on the operator's word *"how should we approach improving
performance"*, answered by CLA's five-step proposal, and then *"write the
milestone"* (both given in Korean, rendered here). Written by CLA in a
claude.ai session on `fn-scenario-5-above-one-core`, a branch of the
session's clone and no worktree, from `ae887d44`, documents only. Nothing
was built or run.

**Amended 2026-12-01** (`raft-marks-2026-12-01.md` §5), on the
operator's word *"Add it, reflect it in the work order; this has to be
on remote dev"* (given in Korean, rendered here), after CLA's answer in
a claude.ai session to whether clients on E-cores and the server on
P-cores would model a real deployment: **the measurement conditions**
(§0 item 4, FN-R7, FN-R8, FN-Q7 to FN-Q9, FN-S1's close-driver arm and
FN-S3a, the round trip). Amended from `d1b719ee0`
(`v3.5.3-154-gd1b719ee0`), documents only; nothing built, run or
measured.

Tags: `[operator]`, `[source-read]`, `[measured]` (quoted), `[design]`,
as in DT's order.

Related:
`bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md` (the
baseline);
`bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md` (the
sync split);
`docs/inflight/bugs/server-drops-every-connection-mid-mix.md` (A8b);
ES (`instructions/v3.5.0/workorder-es-many-clients-at-eight-cores.md`, written, not opened),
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

4. **The measurement conditions do not model a deployment, and they set
   the floor of every close.** `[measured]` The two most recent closes
   pin the driver and the server to the same CPUs 0-7
   (`bench/v3.5.3/results-fd-close-v3.5.3-103-g8620282c9.md`,
   `bench/v3.5.3/results-ed-close-v3.5.3-136-ga10563f14.md`): FD's
   update-lit at one core ran 4,305 / 7,724 / 13,046 statements a second
   in three rounds of one binary with p50 near 270 us, so the clients set
   the rate, and both files state a floor of about +/-10 % on a one-core
   write. The core-scaling files already separate the two (server on
   CPUs 0 to N-1, harness on E-cores 16-23) and record the governor as
   `powersave` (`bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md:33`).
   `[design]` Separating the CPUs removes the sharing, which a deployment
   does not have either; it does not make the cell a deployment:
   - **No network round trip.** Driver and server talk over loopback, a
     round trip of microseconds (not measured on this host; S3a measures
     it). A client on another host adds tens to hundreds of
     microseconds a round trip, and every round trip a transaction makes
     after taking a row lies inside that row's hold. Loopback therefore
     **understates the hold** that FS studies and the throughput that
     hot rows bound, and it understates the price of any lever that
     removes round trips (FQ).
   - **The harness on E-cores can be the bound.** At 32 terminals the
     harness's eight E-cores may saturate before the server does; a
     cell whose harness is saturated measures the harness. No run
     records the harness's CPU today.
   - **The governor.** `powersave` lets each CPU's frequency follow its
     load, so a lightly loaded server core and a busy one run at
     different clocks; a deployment's database host is commonly run at
     `performance`. Which one the bench host runs is recorded per run,
     not assumed.
   - **Beyond eight server cores the host has no like-for-like CPUs**:
     the 16-core cell's eight E-core reactors are a mixed-core server
     no deployment of this engine targets (FN-R1 keeps it a diagnostic).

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
- **FN-R7 Placement, clock and the harness's load are recorded, and a
  saturated harness voids its cell.** In every FN cell, and in the close
  driver's arm of FN-S1: the server on P-cores only (CPUs 0 to N-1, N at
  most 8), the driver or harness on E-cores only (CPUs 8 to 23, or 16 to
  23 where FN-R1 says so), never a CPU shared. Each run records the
  governor and the CPU frequency of the server's CPUs at the window's
  start and end (`/sys/devices/system/cpu/cpu*/cpufreq/`), and the
  harness process's CPU over the window as a share of its pinned CPUs
  (`/proc/<pid>/stat` deltas). A run whose harness share is at or above
  FN-Q7's bar is reported and excluded from every comparison, and the
  file says so.
- **FN-R8 The round trip is an arm, never a default.** An added round
  trip is applied with `tc qdisc ... netem delay` on the loopback device
  for the cell's duration and removed after it (a qdisc on `lo` delays
  every packet of the host's loopback, so the host runs nothing else
  over it during the cell). It is applied to KDS and PostgreSQL alike in
  the same cell. One-way `netem delay d` on `lo` adds 2d to a
  request-reply; every file names the **added round trip**, and S3a
  measures the round trip actually seen (a ping-pong of one byte over
  the cell's port) at each setting before the cell. Cells with an added
  round trip are compared only with cells at the same setting.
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
| FN-Q7 | The bar at which the harness counts as saturated (FN-R7) | **(a)** provisional **85 %** of its pinned CPUs over the window, marked provisional (Guideline 2) until S1's same-binary control shows where the rate stops following the harness: S1 reports throughput against harness share for the close driver's cells at 1 and 4 clients a CPU, and the bar is restated from that figure at S5 | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489), at the merge of the amendment (§5) |
| FN-Q8 | The round trip's settings (FN-R8) | **(a)** added round trips **0, 200 and 600 us** (`netem delay` 0, 100 and 300 us on `lo`), provisional: 200 us stands for a client in the same zone, 600 us for one across zones, and both are restated if S3a's ping-pong shows the host's own round trip or the qdisc's granularity moves them. `tc` needs root: if the bench host refuses it, S3a is struck, the file says so, and FS-R7 falls back to its (b) | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489), at the merge of the amendment (§5) |
| FN-Q9 | The close driver's placement after S1 (`tools/db_close.py`) | **(a)** FN-S1 adds it as an opt-in arm and measures the same-binary floor with and without it; making it the default for every later close is a `bench/README.md` rule written only on the operator's word after S1's figure. (b) the default changes at S1 | (a), CLA's proposal, adopted under auto gate (runner run 1796091858489), at the merge of the amendment (§5) |
| FN-Q6 | What follows FN | written at S5 from what dominates, as proposals for new orders; the candidates in §4 are not adopted by this order | as proposed, CLA's proposal, adopted under auto gate (runner run 1796091858489) |

### 2a. Marks made by the second run

Each is CLA's proposal, adopted under auto gate (runner run 1796098938893), but the one
row that is the operator's own word.

| matter | what the order or a rule said | adopted |
|---|---|---|
| FN-R8, where the delay is set | `tc qdisc ... netem delay` on the loopback device, which needs root | the loopback of a private network namespace (`archive/fn/ns.sh`), set over rtnetlink: no root, no `tc`, the host's loopback never delayed |
| FN-R8, when the delay applies | for the cell's duration | from the first timed phase; the load runs without it |
| FN-Q8's strike | S3a struck if the bench host refuses `tc` | not taken: S3a ran |
| FN-Q7's bar | restated at S5 from S1's figure | for eqbench, the harness's CPUs used over min(terminals, pinned CPUs) at 85 %, still provisional; a share of the pinned CPUs is void for the close driver, whose threads are one interpreter |
| FN-Q9 | the close driver's default placement | unchanged: (a) stands, and no `bench/README.md` rule is written |
| FN-S1a, FN-S4a | - | stage ids minted in the order's lettering |
| the joint review of FN-S3's and FN-S4's files | a review a step | stands; no second pass |
| FN-S4a | FN-S4's split was left unanswered for want of `perf` | **the operator's word**, 2026-12-01: `perf` installed and free to use |
| the close | - | closed narrow, on what §5's last entry names |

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
  **The close driver's arm and the round-trip tool** (FN-R7, FN-R8,
  FN-Q9): `tools/db_close.py` gains `--server-cpus` and `--client-cpus`
  (each a `taskset` list; absent, the driver behaves as today), the
  governor and frequency readings and the client process's CPU share
  written into each line of its JSONL; and one script,
  `tools/rtt_arm.sh <added-us>|off`, that sets or clears the `lo` qdisc
  and prints the ping-pong round trip it then measures. Shown, by a
  **same-binary A against A** run of the close driver's default cells at
  `cores = 1` and 4, three rounds each way: the spread of throughput and
  of p50 with the CPUs shared (today's `taskset -c 0-7`) against the
  spread with the server on P-cores and the driver on E-cores, and the
  client share in each. This is the floor every later close inherits;
  it is reported, and no bar is set on it in advance.
- **FN-S2 the floor at `cores = 4`** (FN-Q4, FN-R1): 4 cells x 2 engines
  x 2 rounds. Per run: throughput, the all-kinds and per-kind
  percentiles, server CPU an operation, KDS's `sys.wait_stats` by class
  and its `wal_syncs` and `wal_sync_synced` deltas (the sync split's
  core-0 sampler), PostgreSQL's wait sample (EO's profile pass). If the
  32-warehouse load does not fit the budget, the second round of the
  8-warehouse cells is what is cut, and the file says so.
- **FN-S3 the floor at `cores = 8`**: the same cells and readings.
- **FN-S3a the round trip** (FN-R8, FN-Q8). At `cores = 4`, 32
  terminals, warehouses 8 and 32, `group` against PostgreSQL at
  `synchronous_commit = on`, each added round trip of FN-Q8, one round an
  engine a setting, the engine order rotated. Per run, S2's readings and
  the measured round trip. Reading asked: how KDS's and PostgreSQL's
  throughput and row lock wait move as the round trip grows, and
  whether the ratio between them at 0 us holds at 200 and 600 us. If the
  stage does not fit its 20 minutes, the 32-warehouse cells at 600 us
  are cut first and the file names the cut. FS-S3 reads its hold
  anatomy at these settings (FS-R7).
- **FN-S4 the unnamed bound**: rA16's cell (16 cores, 8 terminals,
  `relaxed`) and the same server idle, each under `strace -c -f`, and
  per-thread CPU with the threads named if the build names them. One
  reading asked: what the 44 % of kernel time is. A diagnostic; no
  comparison and no bar.
- **FN-S5 the reading and the close**: one table, a row a cell (S3a's
  rows with their round trip) - KDS tps, PostgreSQL tps, the ratio and its floor, each engine's dominant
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
- It does not make the round trip, the CPU split or a governor setting a
  default of any driver, and it does not change the governor of the
  bench host; a run records what the host runs (FN-R7, FN-Q9).
- It does not model a client on another host beyond a delay: loss,
  jitter, bandwidth and a real NIC's interrupt cost are not emulated,
  and a claim about them is not made from S3a.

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

### Amended 2026-12-01

From `d1b719ee0` (`v3.5.3-154-gd1b719ee0`), on the operator's word
(`raft-marks-2026-12-01.md` §5), documents only: §0 item 4 (the
measurement conditions: the CPUs the closes share, loopback's missing
round trip, a harness that can saturate, the governor), FN-R7 and FN-R8,
FN-Q7 to FN-Q9, FN-S1's close-driver arm, `tools/rtt_arm.sh` and the
same-binary floor, FN-S3a the round trip, and §4's two lines. Every
`[measured]` line is quoted from the named file; the loopback round
trip and the bench host's `tc` permission are not checked in this
session and are S1's and S3a's to read.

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
  at 16 cores), about 1,850 calls a second a reactor, though the idle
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
| Eight cores slower than four at 32 warehouses (-26 % of means at 32 terminals, -42 % in the one round at 8), with a KDS operation's CPU up from 345-500 to 454-733 µs | 8-core cells | FN-S3 beside FN-S2 | none; the first bound's order reads it, since the sync rate is what moved |
| The kernel time of rA16: a statement's `read`, `sendto`, 1.33 `epoll_wait` and 0.45 `futex`; not divided by CPU | the 16-core diagnostic | FN-S4 | none |
| An idle reactor's wake every millisecond, about 0.5 % user and 0.6 % system of a CPU a reactor | every core count | FN-S4 | none (KG-479) |

**FN-Q5's question, answered as far as the cells go**: about 2.7k to 5.1k tps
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

### The amendment of 2026-12-01 reached this run at its S5: what of it is met, and why FN is not closed (2026-12-01)

**How it was missed.** `wf-fn` was cut from the local `dev` at `05a3e8c84`,
which did not hold `c95c63916` (the amendment, on `origin/dev`). FN-S0 to
FN-S4 ran under the order as written on 2026-11-29; the amendment was read
at 04:03 UTC, when FN-S5's merge of `origin/dev` conflicted on this file.
The merge takes the amended text whole and re-applies the run's status,
marks and stage log to it. It brought no build input (`git diff` of the
merge base against `origin/dev` over `src`, `include`, `tests`,
`CMakeLists.txt`, `scripts`, `sim`, `contrib` and `tools` is empty).

**FN-Q7 to FN-Q9** are marked (a), CLA's proposals, under the auto gate, at
this merge.

**FN-R7 against the cells already run** (FN-S2, FN-S3):

| what FN-R7 asks | met? | by what |
|---|---|---|
| the server on P-cores only, the harness on E-cores only, no CPU shared | met | KDS and PostgreSQL on CPUs 0 to N-1 (N = 4, 8), eqbench and every helper on CPUs 16 to 23 (`archive/fn/cell.sh`) |
| the harness's CPU over the window as a share of its pinned CPUs | met by eqbench's own accounting, not by `/proc/<pid>/stat` deltas | each JSON's `client_cpu_us_per_op` x the mix's rate over 8 CPUs: 4.2 to 6.5 % in KDS's cells, 10.1 to 21.0 % in PostgreSQL's. **No cell is at or near FN-Q7's provisional 85 %, so none is excluded** |
| the governor, and the frequency of the server's CPUs at each window's start and end | **not met** | the governor was read once, after the cells (04:03 UTC): `powersave` on CPUs 0 and 16. No frequency was recorded a window; the driver does not read it |

**Not run, and why.**

- **FN-S1's close-driver arm** (`tools/db_close.py --server-cpus` /
  `--client-cpus`, `tools/rtt_arm.sh`, the same-binary A against A floor at
  `cores = 1` and 4): not built and not run. The run's budget ended at S5;
  nothing of it is started, so nothing is half done.
- **FN-S3a, the round trip**: not run. `tc` needs root and the runner
  refuses a privileged command under the auto gate. Whether the bench host
  itself allows `tc` is unverified, so FN-Q8's fallback ("if the bench host
  refuses it, S3a is struck") is **not** taken: the stage is left for a
  run that may ask for root.
- **FN-S5's close**: its table has no S3a rows, and FN-Q7's bar is not
  restated, because S1's control did not run. The reading above stands as
  part 1.

**What the next run does, in order** (CLA's proposal): (1) `cell.sh` reads
the governor and the server CPUs' frequency at each window's start and end
and the harness's share from `/proc` - a driver change, so its own stage
before any further cell (FN-R2); (2) FN-S1's close-driver arm and its
same-binary floor; (3) FN-S3a where `tc` is allowed, else struck by the
operator's word; (4) FN-S5's close: S3a's rows, FN-Q7's bar restated, the
close's suite and the overhead statement.

**The gates as they stand.** Suite: 5,651 of 5,651 at `a25bdd434`
(`ctest -LE bs-nightly -j4`), the one commit of FN that changed a build
input; nothing since, this merge included, changed a file the suite builds
or reads. Reviews: FN-S0, FN-S1 and FN-S2 each had its pass; FN-S3's and
FN-S4's results files and this reading had one pass together (below).
Overhead: not measured - FN's one engine change is on the stop path and no
statement path moved; the close states it or measures it. Offers to `dev`
(rule 2b): FN-S0 to FN-S4 were each skipped on the conflict this merge
resolves.

**The review of FN-S3's and FN-S4's files and of this reading**
(`critics-developer`, one pass, at `7d317d4c9`): the eight-row table, its
claim cells and FN-S3's ratios verified; seven findings, all applied. (1)
An idle reactor costs about 0.5 % user and 0.6 % system of a CPU, not "1 %
and 1 %" (17.9 % over 16 reactors), and the idle reactors' share of rA16 is
under 4 % of its CPU and about 5 % of its kernel time; (2) the 2.49 CPUs is
the sync split's figure and is cited as such; (3) 1,850 `epoll_wait` calls a
second a reactor, not "about 2,000", and "polls twice a wake" was a pairing
the histogram does not show; (4) three sentences of FN-S4's file stated a
cause its counts do not show (what a failed `futex` call is, that the
kernel time "is" the socket pair and the poll, and one `read` a statement
as a measurement); (5) FN-S3's "buys KDS nothing" left out the cell that
falls 42 % and read 8-terminal moves inside the 18 % floor; (6) KDS's cells
read 2.7k to 5.1k tps, not "3.5k to 5k"; (7) a sync at eight cores covers
about as many commits as at four, not "as few".

### FN resumed, 2026-12-01 (runner run 1796098938893)

A new session on `wf-fn` at `14a944cfe`, level with `origin/dev` but for
`0865d3481`, the merge commit that carries it; no further amendment was on
`origin/dev`. What the first run left for the operator, and how each is
settled under the auto gate (§2a):

- **Root for `tc`**: still refused, and the bench host has no `tc` binary.
  The round trip is set without either (FN-S1a below), so FN-S3a runs and
  FN-Q8's strike is not taken.
- **The joint review of FN-S3's and FN-S4's files** stands: it read both
  files whole and its seven findings are applied; no second pass is run.
- **`perf`**: installed by the operator during this run (*"I have installed
  perf on this system. Use it freely, and if needed use it to complete the
  remaining work"*, given in Korean, rendered here). FN-S4's unanswered
  split is taken up as FN-S4a.
- **FN-Q6's first proposal** stays a proposal; this order writes no order.

The stage ids FN-S1a (FN-S1's close-driver arm, which the amendment added
to a stage already landed) and FN-S4a are minted here, in the order's own
lettering.

### FN-S1a, 2026-12-01: the close driver's placement arm, the round-trip tool, the cells' window readings - and the floor: a read cell measures the driver, a write cell's rate follows its sync

**The drivers** (FN-R2: landed at `a110d5e0c`, before any cell they
measure). `tools/db_close.py` takes `--server-cpus` and `--client-cpus`
(absent, it pins nothing, as before) and writes `placement` into every
line - the governor, the server CPUs' `scaling_cur_freq` at the window's
start and end, the client process's CPU in CPUs and as a share - and
`--ash-last` (the last round at `ash_interval_ms = 100`, `sys.ash` over the
window; `bench/README.md`'s last-run rule). `tools/rtt_arm.sh` (with
`tools/rtt_netem.py`) sets `netem delay` on `lo` over rtnetlink and
measures a one-byte ping-pong. `bench/v3.5.3/archive/fn/window.py` runs
beside every cell's client: FN-R7's readings into `window.json`, the
waits of the last-run rule under `FN_ASH=1`, the round trip armed at the
first timed phase under `FN_RTT_US`.

**How the round trip is set with no root** (`[measured]`, a probe before
the build). `tc` is not installed and a privileged command is refused, but
the kernel lets a user own a network namespace: inside `podman unshare
unshare -n` (`archive/fn/ns.sh`) the cell has a loopback of its own, the
qdisc is set on it by a netlink message, and a rootless PostgreSQL
container started there with `--network host` joins it. The host's
loopback is not delayed, so FN-R8's "the host runs nothing else over it"
has nothing to guard. Read by the ping-pong: 4.3 µs with no qdisc, 217 µs
at an added 200 and 613 µs at an added 600. **Side effect on the host**:
the first use loaded the kernel's `sch_netem` module, which stays loaded.

**The review of the drivers** (`critics-developer`, the uncommitted diff):
six bugs it fixed - PostgreSQL samples taken after the window's end were
counted; a failed ping-pong left its echo process holding the cell's port;
a failed clear before the load was not checked; a killed cell left the
delay armed (an `EXIT` trap now clears it); the port check ran before a
left-over container was removed; a bad CPU list left a server running -
and four findings applied after it: the window opens 0.5 s after the mix
is noted, since eqbench notes the phase before its first operation; a cell
whose round trip was not armed is marked failed; a slow `psql` is cut
instead of costing the cell its `window.json`; the unverified one (eqbench
starts no child process, so `/proc/<pid>/stat` holds all of its CPU) was
read in its source. Rejected: none. Aspects that do not apply: no engine
source, no on-disk format, no statement path; the mix's timed path is
eqbench's and is not touched.

**Shown** (`[measured]`,
`bench/v3.5.3/results-fn-s1a-close-driver-placement-v3.5.3-174-ga110d5e0c.md`,
04:37 to 04:49 UTC, 12 minutes; one binary as A and as B, three rounds
each way interleaved, `shared` = driver and server on CPUs 0-7 against
`split` = server on P-cores 0-7 and driver on E-cores 8-23):

| cell, `cores = 1` | shared: statements/s min / median / max | spread | split | spread | driver's CPUs used |
|---|---|---|---|---|---|
| `select-pk` | 95,209 / 106,725 / 108,104 | 12 % | 88,601 / 89,574 / 91,935 | 4 % | 1.46, 1.69 |
| `update-lit` | 9,642 / 13,045 / 13,207 | 29 % | 3,784 / 13,497 / 13,883 | 96 % | 0.22, 0.28 |
| `insert` | 11,309 / 12,951 / 13,086 | 14 % | 6,977 / 13,668 / 13,824 | 58 % | 0.23, 0.28 |

- **A read cell measures the driver in either placement**: its rate is
  89k with the driver on sixteen E-cores, 116k on four and 92k on one, the
  server's CPU a statement unmoved (5.7 to 6.5 µs).
- **A write cell's rate follows its commit's sync, not its clients**: 5 of
  24 shared runs and 6 of 24 split runs fall below 0.85 of their cell's
  median with p50 unmoved (222 to 301 µs), `commit.wal_flush` at 203 to
  3,305 µs a statement against 134 to 152, and the driver at 0.02 to 0.33
  CPUs. **§0 item 4's reading of FD's rounds, "the clients set the rate",
  is not supported by these runs.** What stalls a sync is not separated.
- B over A inside a round, one binary: within 2.6 % on the read cell in
  both arms; -91.5 % (shared) and -63.6 % (split) at worst on a write cell.
- Waits (round 3, ASH at 10 Hz): a write cell's samples are 50 to 96 %
  `commit.wal_flush`, the rest CPU; a read cell's are CPU.

**FN-Q7, restated from this figure**: a share of the pinned CPUs cannot
be the bar for the close driver - its four threads are one interpreter
and use 1.0 to 1.7 CPUs, which is 10.5 % of sixteen CPUs in a cell that is
driver-bound. For eqbench, whose terminals are threads with no shared
interpreter, the bar is restated on what a terminal can use: **the
harness's CPUs used over min(terminals, pinned CPUs), at 85 %, still
provisional** - S1a's control is of the other driver and does not place
it. FN-S2's and FN-S3's cells read 4.2 to 21.0 % of eight CPUs and stand.

**FN-Q9**: the split placement is not made a default; the figure above is
what the operator's word would rest on.

**The review of the results file** (`critics-developer`): the counts and
tables hold and `summ-aa.py`'s formulas are right; five figures fixed (the
driver's CPU range, the slow runs' wait range, read rates given for one
core count only, arm means given as run figures, the statements-a-sync and
frequency maxima) and four wordings applied (the control's runs named
where item 3 counts them, the slow runs' higher server CPU a statement
named as unexplained, round 3's host load named under the 12 % spread, and
"because E-cores are slower" withdrawn as a cause not isolated).

**Cut** (FN-R6): three of the driver's seven cells, a 6 s window, no
pressure cell, no recovery; the control one round. **Not met**: rule 4's
process list a cell (the close driver records the load average only).
**The suite**: not run; no file it builds or reads changed (`tools/` and
`bench/`). **Offer to `dev`** (rule 2b): made at the stage's commit, below.

### FN-S3a, 2026-12-01: the round trip - 200 µs halves both engines, the ratio does not hold, and the row lock wait grows with the round trip

`[measured]` `bench/v3.5.3/results-fn-s3a-round-trip-cores4-v3.5.3-174-ga110d5e0c.md`,
the engine `a25bdd434`'s and the drivers `a110d5e0c`'s, 04:55 to 05:11 UTC,
15 minutes; raw cells in `bench/v3.5.3/archive/fn/s3a/`. `cores = 4`, 32
terminals, one round, the engine order rotated a setting. FN-S1a's offer to
`dev` (rule 2b) was refused by the runner's gate, as was the backup push of
`wf-fn`; both are recorded with `msync` and the close's merge carries the
stage.

| warehouses | added round trip | measured (p50) | KDS tps | PostgreSQL tps | KDS / PG | KDS `app.lock_wait` an operation | KDS `commit.wal_flush` an operation | PG backends idle in a transaction, waiting for the client |
|---|---|---|---|---|---|---|---|---|
| 8 | 0 µs | 5.0, 6.9 µs | 4,229 | 5,812 | 0.73 | 524 µs | 4,695 µs | 1.1 |
| 8 | 200 µs | 217.6, 215.7 µs | 2,141 | 2,868 | 0.75 | 1,652 µs | 6,673 µs | 16.2 |
| 8 | 600 µs | 615.8, 641.8 µs | 1,197 | 1,131 | 1.06 | 4,641 µs | 4,072 µs | 19.4 |
| 32 | 0 µs | 6.9, 6.1 µs | 3,081 | 4,900 | 0.63 | 0 µs | 7,387 µs | 1.4 |
| 32 | 200 µs | 216.5, 217.3 µs | 2,618 | 3,426 | 0.76 | 0 µs | 5,443 µs | 18.5 |

- **The reading asked.** Both engines fall steeply with the round trip (at
  8 warehouses to 0.51 and 0.49 of their 0 µs rates at 200 µs, to 0.28 and
  0.19 at 600 µs), and **the ratio at 0 µs does not hold**: 0.73, 0.75,
  1.06. The move is outside the cell's 16 % floor; that KDS is ahead at
  600 µs is not claimed. The mix's shortest transaction is four round
  trips, each paid in full.
- **The row lock wait grows with the round trip in both engines**: KDS's
  3.2 times loopback's at 200 µs and 8.9 times at 600 µs, where it is level
  with the commit's wait; PostgreSQL's 1.8, 2.4 and 5.5 ms an operation.
  This is FS's premise at its settings (FS-R7).
- **The 32-warehouse KDS cell at 0 µs is low** (3,081 tps against FN-S2's
  5,068 and 4,958, its commit wait 7,387 µs an operation against 3,133 to
  3,281), in one round begun at a load average of 9.0, so the 32-warehouse
  ratios and "0.85 of its 0 µs cell" are reported and not read.
- Waits (every cell its own last run, ASH at 10 Hz): `commit.wal_flush` is
  65 %, 68 % and 36 % of KDS's sampled session time at 8 warehouses and 72 %
  and 77 % at 32; a KDS session waiting for its client is in no sample.
- FN-R7: governor `powersave`; the harness used 0.24 to 0.85 of its 8 CPUs
  (3.0 to 10.6 %), far from any bar. Every cell passed its five checks; no
  server stopped on its own.

**Departures, each CLA's under the auto gate (§2a)**: the delay is set on
a private namespace's loopback, not the host's (no root, no `tc`); it is
armed at the first timed phase, so the load runs without it; KDS runs
`ash_interval_ms = 100` in every cell, so the series is its own. **Cut**
(FN-R6): the two 32-warehouse cells at 600 µs (the order's first cut); one
round.

**The review** (`critics-developer`, the results file): every table figure
and `summ-rtt.py`'s formulas hold, and the four-round-trip reading
reproduces (4.0 to 4.4). Seven findings, all applied: "neither engine
waits for a row lock at 32 warehouses" was false by 1 and 3 waits; two
sentences ranked the lock wait above the commit wait from a difference
inside the floor; a sentence gave PostgreSQL's lead a location and a
deployment a consequence the cells do not show; a device-sync median that
did not reproduce is replaced by the commit wait's exact figure; the
PostgreSQL sample counts 33 backends, one more than the terminals, and the
header says so; "the row lock wait grows in both engines" now carries
PostgreSQL's per-operation figure. Rejected: none. **The suite**: not run;
no file it builds or reads changed.

### FN-S4a, 2026-12-01: the kernel time by system call, read by `perf` - the reply's send first, then the engine waiting on itself

`[measured]` `bench/v3.5.3/results-fn-s4a-kernel-time-by-symbol-v3.5.3-177-g78fe5c7a2.md`,
the engine `a25bdd434`'s, 05:15 to 05:17 UTC; `archive/fn/s4a/`. Taken up
on the operator's word that `perf` is installed (the resume note above);
the driver's `perf` and `idleperf` modes landed at `78fe5c7a2`, before the
two cells (FN-R2). FN-S3a's offer to `dev` was not made: the runner's gate
refuses the push (FN-S1a's entry).

- **rA16's cell, 101,804 samples in 25 s of its mix**: per-thread CPU reads
  1.84 CPUs user and 1.59 system (46 %). Of the E-cores' cycles 40.6 % are
  inside a system call: `sendto` 16.8 % (41 % of the system-call time),
  `futex` 8.0 %, `epoll_wait` 6.2 %, `sched_yield` 6.1 %, reading the request
  1.6 %; on the P-cores `sendto` 12.6 %, `futex` 9.2 %, `epoll_wait` 6.9 %,
  `sched_yield` 2.2 %, `pwrite64` 2.1 %. **FN-S4's unanswered split is
  answered**: the send is the first cost, and `futex` with `sched_yield` -
  the engine waiting on itself, at `relaxed`, with 4 row lock waits in the
  mix - is about a third of the system-call time.
- **Seven of the eight busy reactors ran on E-cores** (CPUs 8 to 12, 14,
  15, and 2): in this run rA16's cell is mostly a cell on E-cores. One run;
  that the sessions land there as a rule is not shown.
- **The idle server**: 2,050 samples in 10 s over 16 reactors, about 21 %
  of one CPU; `epoll_wait` 45.2 % (E) and 39.3 % (P) of it, and in user code
  the scheduler's loop, its timers and `WalManager::DrainOnce`, which runs
  on the idle wakes. Whether the WAL drain's timer is the only millisecond
  timer is not shown (KG-479).
- **Not read**: which latch the `futex` and `sched_yield` calls belong to.
  The reports carry no call chains.

**The review** (`critics-developer`, the driver's diff and the results
file): no ordering bug in the driver; two defects applied after the cells,
neither changing what they measured - a mix that never begins no longer
gets a sample of something else, and a 400-line cap that cut the P-core
section of one report at 0.61 % is removed (every figure used is above
it). Six figures or wordings fixed in the file: the idle sample count
(2,050, about 21 % of a CPU), "about a third" for `futex` with
`sched_yield`, "no row lock wait" (there were 4), the send at ten times
the read on the E-cores only, the E-cores' samples being every server
thread's and not the reactors' alone, and a sentence that named the WAL
drain's timer as the cause of the idle wake. Rejected: none. Aspects that
do not apply: no engine source, no statement path, no on-disk format.
**The suite**: not run; no file it builds or reads changed.

### FN-S5, the close, 2026-12-01: closed narrow

**The table, completed with FN-S3a's rows** (`cores = 4`, 32 terminals,
one round; KDS's waits µs an operation, PostgreSQL's client backends a
sample of 33; the eight loopback rows are in "FN-S5, part 1" above):

| warehouses | added round trip | KDS tps | PostgreSQL tps | KDS / PG | floor | claim | KDS's largest waits | PostgreSQL's largest waits |
|---|---|---|---|---|---|---|---|---|
| 8 | 0 µs | 4,229 | 5,812 | 0.73 | 16 % | behind | `commit.wal_flush` 4,695, `sched.run_queue` 741, `app.lock_wait` 524 | `LWLock:WALWrite` 15.9, `Lock:transactionid` 10.7 |
| 8 | 200 µs | 2,141 | 2,868 | 0.75 | 16 % | behind | `commit.wal_flush` 6,673, `app.lock_wait` 1,652 | idle in a transaction, `ClientRead` 16.2; `Lock:transactionid` 6.8; `LWLock:WALWrite` 5.4 |
| 8 | 600 µs | 1,197 | 1,131 | 1.06 | 16 % | none | `app.lock_wait` 4,641, `commit.wal_flush` 4,072 | idle in a transaction, `ClientRead` 19.4; `Lock:transactionid` 6.2; `LWLock:WALWrite` 3.8 |
| 32 | 0 µs | 3,081 | 4,900 | 0.63 | 36 % | none (the KDS cell is low: FN-S3a) | `commit.wal_flush` 7,387, `sched.run_queue` 1,015 | `LWLock:WALWrite` 28.0 |
| 32 | 200 µs | 2,618 | 3,426 | 0.76 | 36 % | none | `commit.wal_flush` 5,443 | idle in a transaction, `ClientRead` 18.5; `LWLock:WALWrite` 9.8 |

**What binds a KDS cell, as the close reads it.**

| bound | where | source | owner |
|---|---|---|---|
| The wait for the commit's sync | every loopback cell at 4 and 8 cores; every round-trip cell but 8 warehouses at 600 µs, where the row lock wait is level with it; and the close driver's write cells at one and four cores, where one run in four to five stalls with its sync count down and its p50 unmoved | FN-S2, FN-S3, FN-S3a, FN-S1a | none open (FN-Q6, 1) |
| The client's round trips | every cell under an added round trip: 200 µs halves both engines; the shortest transaction is four round trips | FN-S3a | FQ (written: fewer round trips a transaction) |
| The row lock wait, which grows with the round trip (3.2 times loopback's at 200 µs, 8.9 times at 600 µs) | 8 warehouses at 32 terminals | FN-S2, FN-S3a | FS |
| Eight cores slower than four | 32 warehouses, 8 cores | FN-S3 | none; read with the first bound |
| The reply's send, then `futex` with `sched_yield` (a third of the system-call time), on a server whose busy reactors sat on E-cores | the 16-core diagnostic | FN-S4a | none (KG-482) |
| An idle reactor's millisecond wake, on which the WAL drain runs | every core count | FN-S4, FN-S4a | none (KG-479) |

**FN-Q7's bar** is restated in FN-S1a's entry and §2a; no cell of FN
reaches it (eqbench used 0.24 to 0.85 CPUs of its 8, 3.0 to 10.6 %, in FN-S3a, and 4.2 to
21.0 % by its own accounting in FN-S2 and FN-S3).

**FN-Q6, as the close leaves it. Each is CLA's proposal; none is adopted
here and this order writes no order.**

1. **The commit's wait, measured before anything is built** - as in part
   1, widened by one reading: it binds at one core too (FN-S1a: the close
   driver's write cells). Its first stage has `perf` now: the WAL writer's
   timeline a sync, the commits waiting when a sync begins, a histogram of
   the sync's own duration (which FN-S1a's stalls ask for), and
   PostgreSQL's WAL flushes a second in the same cells. Trade-off: a stage
   that builds nothing.
2. **FS takes the row lock's hold**, with FN-S3a's cells as its settings
   (FS-R7, FS-Q7 (a)): the round trip is set by `tools/rtt_arm.sh` inside
   `archive/fn/ns.sh`, with no root. The `[quiet-wrong]` candidate of §4
   stays unproposed.
3. **FQ's premise is measured**: at an added 200 µs the mix runs at half
   its loopback rate in both engines and its shortest transaction pays
   four round trips. Nothing is asked of FQ's order but to read the cells.
4. **The idle reactor's millisecond wake** (KG-479), as in part 1.
5. **Thread names** (KG-480): `perf` is installed; a `pthread_setname_np`
   a thread is what is left.
6. **The engine waiting on itself at 16 cores** (KG-482): a third of the
   system-call time of rA16's cell is `futex` and `sched_yield`, at
   `relaxed`, where no commit waits for a sync - so it is not the first
   proposal's wait. The latch behind it is named by call chain (a
   frame-pointer build or `perf record --call-graph lbr`) before anything
   is weighed. Basis: one run, on a server whose busy reactors sat on
   E-cores. Trade-off: a diagnostic of a shape FN-R1 keeps out of every
   comparison.
7. **A close's write cell** (FN-Q9, KG-481): one run in four to five of
   the close driver's write cells stalls in either placement, so a
   two-round A/B of a write cell's rate is not a reading. A rule for it -
   more rounds, the sync count beside the rate, p50 and server CPU a
   statement as the figures compared - is `bench/README.md`'s to carry on
   the operator's word.

**The gates.**

- **Reviews**: FN-S0, FN-S1, FN-S2 a pass each; FN-S3, FN-S4 and part 1's
  reading one joint pass (a departure, named there); FN-S1a two passes
  (the drivers, the results file); FN-S3a, FN-S4a and this close a pass
  each. Every finding applied or rejected by name in its entry.
- **The suite**: 5,651 of 5,651 (`ctest -LE bs-nightly -j4`) on the tree
  `a25bdd434` commits, the one commit of FN that changed a build input.
  **It was not run again at the close**: `git diff a25bdd434` over `src`,
  `include`, `tests`, `CMakeLists.txt`, `scripts`, `sim` and `contrib` is
  empty at the closing commit, so the closing tree builds the binaries
  that run tested. What changed since is `tools/` (the close driver, the
  round-trip tool, eqbench's harness), `bench/`, `docs/` and
  `instructions/`, which no cell of the suite builds or reads.
- **Overhead**: not measured. FN's one engine change is the stop path's
  `warn` line (FN-S0); no statement path, no record and no page moved, and
  the review read that. The close states it and does not measure it.
- **`dev`**: FN-S0 to FN-S4 and part 1 reached `origin/dev` at `0865d3481`
  in the first run. In the second run the runner's gate refused every push
  (`dev` and the backup of `wf-fn`), so FN-S1a, FN-S3a, FN-S4a and this
  close are to be merged into the local `dev` with the close's commit and recorded with `msync`; the
  push is retried later. `main` is not touched.

**What makes the close narrow.**

1. **A8b's stop is not found**: not reproduced in 35 server lives; the bug
   file stays open, and the `warn` line would name a recurrence.
2. **FN-R7's frequency readings are missing for FN-S2's and FN-S3's 24
   runs** (the governor was read once, after them). FN-S1a, FN-S3a and
   FN-S4a carry them.
3. **The floors are thin**: FN-S2's and FN-S3's 8-terminal cells and all of
   FN-S3a have one round; PostgreSQL's wait sample exists for its profiled
   or sampled runs only; FN-S3a's two 32-warehouse cells at 600 µs were
   cut, and its 32-warehouse KDS cell at 0 µs is low and unread.
4. **FN-S1a is a cut of the close driver** (three cells of seven, 6 s
   windows), and rule 4's process list a cell is not met there.
5. **FN-S3's and FN-S4's files had one joint review.**
6. **Overhead not measured; the suite not re-run at the close** (above).
