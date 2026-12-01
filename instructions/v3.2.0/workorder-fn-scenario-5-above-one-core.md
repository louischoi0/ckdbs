# Work order FN - scenario 5 above one core: the stop mid-mix found, the harness freed of its eight-warehouse limit, and the plateau read beside PostgreSQL on the same CPUs

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md`
§11), on the operator's word *"how should we approach improving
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

| item | question | proposal |
|---|---|---|
| FN-Q0 | Open FN, and before any remedy for the plateau | **(a)** yes |
| FN-Q1 | ES's scenario 5 arm (terminals 1 to 8 at `cores = 8`) overlaps S2 and S3 | **(a)** FN takes scenario 5 above one core; ES keeps scenarios 0 and 1 and its S1 to S3, and its header is amended at FN's opening, not before. (b) ES is withdrawn and its scenario 0 and 1 arms added here. (c) both stand and scenario 5 is measured twice |
| FN-Q2 | A stop of the instance is logged at `Info` only (`src/server/expeditor.cpp:2251`, `src/server/tcp_server.cpp:1180`, as read by the bug file at `4ca8ec4ea`), so a `warn` server leaves no line saying why it stopped | **(a)** every path that returns `Serve()` logs one line at `warn` naming its reason (signal and number, a client's `STOP` and its session, a scheduler stop): one line a process life, no statement path touched; a build input, so the suite runs. (b) no engine change: S0 and every later cell run at `log_level = info`, and each results file says so |
| FN-Q3 | S0's bar, at an incidence of 1 in 15 | **(a)** S0 loops the A8 cell inside its budget with the sender of any signal recorded. Reproduced: the cause is named, and a defect in the engine is fixed here only if it is the stop path itself, else it gets its own order. Not reproduced: the bug file is updated with the count, stays open, and S2 to S4 run with FN-Q2's line in place so a recurrence names itself. FN does not wait on a reproduction |
| FN-Q4 | S2's and S3's cells | **(a)** scenario 5's mix, `group` against PostgreSQL 18.7 at its defaults (`synchronous_commit = on`): warehouses 8 and 32, terminals 8 and 32, four cells an engine a core count, two rounds with the engine order rotated. `relaxed` is not paired (PostgreSQL's `synchronous_commit = off` is not the same contract) and is S4's |
| FN-Q5 | The bar for "the engine's ceiling" | **(a)** none set in advance. S5 reports, per cell, KDS's rate over PostgreSQL's with both spreads and each engine's dominant wait, and a ratio inside the larger spread carries no claim |
| FN-Q7 | The bar at which the harness counts as saturated (FN-R7) | **(a)** provisional **85 %** of its pinned CPUs over the window, marked provisional (Guideline 2) until S1's same-binary control shows where the rate stops following the harness: S1 reports throughput against harness share for the close driver's cells at 1 and 4 clients a CPU, and the bar is restated from that figure at S5 |
| FN-Q8 | The round trip's settings (FN-R8) | **(a)** added round trips **0, 200 and 600 us** (`netem delay` 0, 100 and 300 us on `lo`), provisional: 200 us stands for a client in the same zone, 600 us for one across zones, and both are restated if S3a's ping-pong shows the host's own round trip or the qdisc's granularity moves them. `tc` needs root: if the bench host refuses it, S3a is struck, the file says so, and FS-R7 falls back to its (b) |
| FN-Q9 | The close driver's placement after S1 (`tools/db_close.py`) | **(a)** FN-S1 adds it as an opt-in arm and measures the same-binary floor with and without it; making it the default for every later close is a `bench/README.md` rule written only on the operator's word after S1's figure. (b) the default changes at S1 |
| FN-Q6 | What follows FN | written at S5 from what dominates, as proposals for new orders; the candidates in §4 are not adopted by this order |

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
