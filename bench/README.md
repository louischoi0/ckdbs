# `bench/` — reopened 2026-09-03 for v3.0.0

Results files, by the version of record they were measured at, and the
rules a run is invalid without. **The oldest directory kept is
`bench/v3.4.10/`**: `v3.0.0` through `v3.4.9` were deleted on 2026-11-28
and are held at `e571ae574` (the table at the end). **The v3 series, from
`bench/v3.0.0/` on, is fresh and carries no delta against any v2.x number**
(AR0 D15): every v2.x number
measured the engine AR0 replaces, and a per-core-WAL number set beside a
single-stream one reads as a regression or a win that neither ran.

## Where a result goes

`bench/<version>/<benchmark>-<git describe --tags>.md` under the version of
record, with a scenario run's raw driver output (JSON summaries and logs,
never data files) beside it under
`bench/<version>/archive/<scenario>-<describe>/`.

## The five rules a run is invalid without

Four carry over from `bench/docs/README.md` at `1769487` — each has already
invalidated a run on this box, and none is implied by "measure in release".
The fifth is new to v3.

1. **Release, rebuilt at the measured commit.** `CMakeLists.txt` defaults to
   Debug, which has reported the wrong *sign*; a stale `build-release`
   silently prices an older engine than `HEAD`.
2. **A block device, never tmpfs**, for the *data* file. Check with `df -T`
   at run time and **name the device in the results file**: the answer has
   differed between hosts this suite runs on. (On this box, 2026-09-03: `/`
   and `/tmp` are both `/dev/root`, ext4.)
3. **Measure a copy of the binary.** `cp` it into the run's own directory,
   on disk (`$HOME/bench-runs/<work>/`, never `/tmp` or a session
   scratchpad, which are tmpfs here; `CLAUDE.md`, Working Rules), hash the copy, start every server from the copy. The build tree is shared
   with every other session in this repository, and a `cmake --build`
   landing mid-matrix swaps the engine under a run that starts a fresh
   server per configuration — with nothing in the driver output to show it.
4. **Record the host's load, per cell.** `/proc/loadavg` and
   `pgrep -a -f "cc1plus|cmake --build|ctest"` before each cell, both
   written into the file. Three session scratchpads were live here on
   2026-09-02 and a competing build moved a colocated p99 by 12×.
5. **The port is chosen, never defaulted.** 15432 on this box is held by an
   unrelated `kds_server` under `/home/cdkbs/autotrade`; a cell that binds
   the default either fails or, worse, talks to that instance. On
   2026-11-28 another project's containers held 127.0.0.1:15433 (a
   `kds_server`, the port `tools/pg_setup.sh` defaults to), 1522 and 1523
   (Oracle Free) as well (`podman ps`).

The drivers themselves are unmodified `tools/` scripts — a driver change
inside a measurement stage measures the driver. `bench/docs/` stays closed
until there is a v3 driver whose behaviour is not already documented in the
tool's own `--help`.

## Every cell carries its unit — since 2026-09-09

The operator's working rule of 2026-09-09: **in a results document's matrix,
the unit belongs in the cell** — `437 µs`, `15,414 tps`, `3 ns` — and not
only in the column heading.

The reason is what a table is for. A results file is read years after the
run, in fragments, and quoted one row at a time into a work order or a
spec; a cell lifted out of a table whose heading carried the unit is a bare
number, and a bare number in a durability discussion has been read as
milliseconds when it was microseconds. A heading is not carried by the
sentence that quotes the row.

Where a column is genuinely unitless — a count, a ratio, an error tally —
the cell says so the same way: `0 errors`, `1.3 %`, `4 cells`.

**It applies to every results file written after this rule was recorded,
and earlier files stay as they are** — the last one before it is
`results-ao-s7-c3-v2.7.0-304-g5e94dc8.md` (at `9a0525d`), whose run matrix carries its
units in the headings. The boundary is this rule's own commit and not a
date, because a date is ambiguous on the day it is written and this rule
was written on a day that already had a results file in it. Rewriting them would restate numbers nobody re-measured,
which is the one thing this directory's rules exist to prevent; a reader who
meets an older table reads its heading, as that table's own commit intended.

## A ratio against another engine names both clients - since 2026-11-28 (EF)

**Since EO this section governs the Python drivers' files, the
verification paths and an A/B between two KDS binaries**; a number set
beside another engine's comes from the harness (the next section), whose
README names each engine's client difference.

A latency timed in a Python client is the server's plus the client's, and
the two engines' clients do different work: KWP's rows arrive typed and
must be rendered by the client, PostgreSQL's arrive as text. Twice
scenario files put KDS behind PostgreSQL on statements where the engine
was ahead, and twice a measurement on equal clients showed it
(`v3.2.0/results-pg-parity-v3.2.0-171-ge81ac7cd.md`: 29.0 µs against
5.0 µs of client CPU a statement on its host;
`v3.5.1/results-ef-s0-premise-v3.5.1-6-g72580aa04.md`: 16.6 µs a statement
of added client work on one side and 0.8 µs on the other).

- **A results file that sets KDS beside another engine says, per phase,
  what each side's client did**: counted rows (`kwp.Connection.query`,
  `ServerConnection.count`; `pg_wire`'s `query`), decoded values
  (`kwp.Connection.fetch`, `ServerConnection.rows`; `pg_wire`'s `fetch`
  and a decode) or rendered a reply (`ServerConnection.rendered`). The
  scenario drivers of scenarios 2 to 4 write it into their JSON
  (`meta.timed_client`).
- **A KDS driver times the mode its twin times**, phase by phase, and a
  driver that changes its timed path opens a new series: no delta is taken
  across the change but on an overlap cell run through both.
- **`ServerConnection.send_command` is not a timed path for a number set
  beside another engine's.** It builds four frames and decodes the row
  description on every statement; it stays the path of verification, of
  the byte comparisons and of an A/B between two KDS binaries, where both
  arms pay it alike.
- **Server CPU is the figure no client choice touches**
  (`tools/parity_bench.py`): where a claim is about the engine, it is
  quoted beside the wall clock.

## What a relation is stored as — the kind its access asks for, since 2026-11-28 (EO)

The operator's words of 2026-11-28 (`instructions/v3.5.0/raft-marks-2026-11-28.md`
§18): *"in benchmarking lift the heap suspension, give every scenario the
btree or heap tree type that suits it (no benchmark of KDS's internal
difference by table type)"*. This replaces AS-Q6's BTREE-only rule of
2026-09-08 (`instructions/v3.0.0/raft-marks-2026-09-08-as-q6.md`).

- **Every relation a scenario creates is the kind its statements ask for**,
  and the scenario's driver states each relation's kind and the reason in
  one table (`tools/eqbench/README.md`, "Relation kinds"). The rule CLA
  applies (EO-Q3, `[design]`): `BTREE` where the statements reach rows by
  the tuple key - a point, a range, an order by it - since a btree answers
  a point in one descent of its own tree, where a heap descends its
  Keystone index and then fetches the rowid's page, and a heap's walk is
  bounded by no tuple key range and read in no key order; `HEAP` where
  they reach rows chiefly through a secondary index, or only append and
  walk, since a heap's index entry carries the rowid and a probe fetches
  the page with no second descent (`docs/spec/heap-and-tuple.md` §3.1b).
- **No cell compares the two kinds on KDS.** A kind is a property of the
  scenario, fixed in its driver; a run that varied it would measure a
  question the operator declined.
- **A delta is taken only against a run of the same driver with the same
  kinds.** A scenario file measured before its kinds were assigned is
  another workload, and no delta crosses that change.

## Three engines on one client — since 2026-11-28 (EO)

The operator's words of 2026-11-28 (§18): *"measure with a version that
removes the cost of the kdbs measurement driver - the three, pg, oracle and
kdbs, under client conditions as equal as possible; consider Rust too"*.

- **One Rust binary drives every engine** (`tools/eqbench/`): the same
  scenario code, the same parameter sequence from the same seed, a
  prepared statement with bound values on every engine (KWP's named
  statement, PostgreSQL's extended protocol, OCI's statement), and every
  returned value decoded to a Rust value on every engine. What differs is
  only each engine's wire protocol and its own client library, and the
  harness's README names each difference.
- **Each cell carries the harness's own CPU per operation**
  (`getrusage(RUSAGE_THREAD)`) beside the server's, **counted over every
  process and thread of the server**: KDS's one process from
  `/proc/<pid>/task/*/schedstat` (all its threads, in nanoseconds), PostgreSQL's and Oracle's container
  from its cgroup's `cpu.stat` (every backend and background process - a
  walwriter, a checkpointer, a log writer). So a reader sees how far apart
  the three clients are and what each whole server spent.
- The Python scenario drivers stay for verification and for an A/B between
  two KDS binaries; **a number set beside another engine's is the
  harness's** from EO on.

## The Oracle control — internal analysis only, never marketing

The operator's words of 2026-11-28 (§18): *"add Oracle with the basic
licence as a benchmark control too, and state that the comparison produces
results only for internal analysis and will not be used for marketing
later"*; and, asked where its results live, *"commit the drivers only"*.

- **Oracle Database Free at its defaults** (Free's own limits: 2 CPU
  threads, 2 GB of memory, 12 GB of user data), in the `gvenzl/oracle-free`
  container image, untuned - a control tuned by hand is not a control, as
  for PostgreSQL. Oracle is a control beside PostgreSQL, a floor and no
  reference: the baseline stays this engine's own last run.
- **Every Oracle comparison is for internal analysis only and is not used
  for marketing, now or later.** No figure measured on Oracle is quoted in
  a post, a talk, a deck, the manual or any outside-facing text.
- **Oracle figures are committed and pushed** (operator, 2026-11-28:
  "commit and push including result of oracle do not ignore", confirmed
  with the repository's public visibility and the licence constraint
  below stated to the operator). Every results file or raw output that
  carries an Oracle figure is written under `bench/private/`, which is
  tracked; the directory's name is kept so every citation to it resolves.
  A results file outside `bench/private/` sets KDS beside PostgreSQL and
  names the `bench/private/` file that carries Oracle.
- `Constraint`: Oracle's commercial licences forbid disclosing benchmark
  results without Oracle's written consent; whether the Free Use Terms
  and Conditions that cover Oracle Database Free carry that clause was not
  verified (its text answered HTTP 403 on 2026-11-28). `Effect`: the
  committed Oracle figures are published in a public repository with that
  question open; the operator accepted it on 2026-11-28.

## The last run of a repeated cell collects its waits - since 2026-12-01

The operator's words of 2026-12-01 (`instructions/v3.6.0/raft-marks-2026-12-01.md`
§4): *"When a scenario cell is run repeatedly, have the last run collect the
wait statistics using ASH, and have the benchmark results file keep this
information too. When an analysis or a summary is asked for, mention this
too"* (given in Korean, rendered here).

- **Which run.** A cell run more than once - rounds, repeats, a loop - collects
  its waits on its **last** run only, so the runs before it are not read under
  a sampler. A cell run once is its own last run.
- **What KDS collects.** The last run's server sets `ash_interval_ms = 100`
  (10 Hz, the PostgreSQL sampler's rate; the default is 1000) in its config,
  and over the timed window: `sys.ash` grouped by core, `state`, `event` and
  `class`, with its sample count and `late` count; the deltas of
  `sys.wait_stats` and `sys.wait_histogram` by core and event, which carry the
  exact figures `sys.ash` cannot (`docs/spec/sys-views.md` §6.7: the sampler
  never shows ON_CPU, CPU reads as RUNNABLE, and `idle.client` is never
  sampled); `sys.lock_waits`; and `sys.meta`'s `ash_busy` and dropped counts.
  A changed `ash_interval_ms` makes the last run a configuration of its own:
  its throughput is reported beside the others and is not averaged into the
  cell unless the file shows it inside the cell's spread.
- **What PostgreSQL collects.** `pg_stat_activity` (client backends, grouped
  by state and wait event) at 10 Hz over the same window, as
  `bench/v3.5.1/results-pg-core-scaling-v3.5.1-124-g23e092f1b.md` ran it.
- **What the results file carries.** A section, `Waits (last run)`, per cell:
  the run it was, the window, the rate and sample count, the shares by class
  and the top events, by core where KDS has more than one, and what the
  sampler cannot show. The raw reads go under the cell's archive. A file
  that has no such section says why in its stamp.
- **What an analysis carries.** An analysis or a summary of a results file,
  by CLA or a subagent, states the cell's waits beside its throughput, and
  says so where a file has none.

## A measurement names its method - since 2026-12-03 (WAL-AB-002)

The device's state is an independent variable (operator, 2026-12-03;
`CLAUDE.md`). A results file's Stamp carries a row **Method** with one of
these names and, for `DEV-FIXED`, its level. **A figure is compared only
with figures of the same method and level.** Which method a measuring
stage runs under is the operator's, asked when the stage opens. Source:
`instructions/v3.6.0/workorder-wal-ab-002-pool-read-on-a-fixed-device.md`
§2, moved here at that order's close (its Q7).

| name | the device | its state | reads | cannot read |
|---|---|---|---|---|
| **`DEV-FIXED`** | a memory-backed `null_blk` device with XFS, made new for every cell, its completion delay set (`bench/v3.6.5/archive/wal-ab-002-s0/rig/`) | set: `L0` (none), `L100` (100 µs), `L1000` (1 ms) | the engine's own cost at a known device cost | a real drive's cache, queue and flush; durability across a power cut |
| **`DEV-GATED`** | the host's NVMe | admitted: a cell starts only on a probe at or above 90 % of the rested reading, after 90 s idle | the engine on a real drive that began rested | a drive that fills its cache inside a cell |
| **`DEV-ASIS`** | the host's NVMe, run whatever the probe reads | met, and reported | nothing across cells | - |
| **`DEV-TMPFS`** | the log on tmpfs | absent | a floor with no device; CPU an operation | a sync's cost, a body's write |

`DEV-FIXED`'s H1 (a level's A cells and probes within 5 %) holds on this
host at `L100` and `L1000`, `wt`, 4 cores
(`bench/v3.6.5/results-wal-ab-003-s0-v3.6.5-36-g7c5b194c4.md`); at `L0`
it fails by the letter on the probe's resolution, and no figure is taken
there until the operator marks WAL-AB-003's Q3. Whether H1 is read per
level is WAL-AB-003's Q4.

## What a change is judged by - since 2026-12-04

The operator's words of 2026-12-04 (`instructions/v3.6.0/raft-marks-2026-12-04.md`
§13): *"Until now a feature has been judged as a compound of CPU, wait time,
throughput and the like. From now on CPU use is not to be weighed much, and
more weight goes on raising real throughput. In the end I/O and row-lock
waits decide a database's performance, so spending more CPU to raise
throughput is welcome."*

- **The bar is throughput, p50 and p99, read together** (p99 marked
  2026-12-04, §14 Q-c: *"p99 often decides the whole performance"*; p50
  added the same day, §15). A verdict -
  better, worse, regressed, a hypothesis held or refuted on performance -
  is read from TPS or QPS and from each transaction type's p50 and p99 at a cell
  that reaches its limit (`ck-tester` rule 4b), under the method the
  operator named for the stage, compared only with figures of the same
  method and level (the next section's rule). `[design]`, CLA's: a change
  **gains** when its throughput rises above A's spread or its p50 or p99 falls
  below it, and **regresses** when its throughput falls below A's spread
  or any type's p50 or p99 rises above it; a gain that carries a regression is a
  regression.
- **A performance change that gains nothing is refused** (§14 Q-a:
  *"rejected, naturally"*). A change made for performance that spends
  more server CPU and leaves throughput, p50 and p99 inside A's spread is
  rejected, not landed on its CPU figure. `[design]`, CLA's reading of the
  scope, the operator's to confirm (§14 Q-d): a change made for
  correctness or durability is held to "no regression" on the same bar,
  not to a gain.
- **Server CPU an operation is a diagnostic, not a cost.** It is still
  collected and reported beside the throughput (the "Three engines on one
  client" section's counting is unchanged), and it still locates a fixed
  cost. It is never a bar: an arm that spends more server CPU and moves more
  transactions is the better arm, and a rise in server CPU alone is not a
  regression.
- **The waits say why.** Every evaluation states the cell's wait a
  transaction by class beside its throughput - I/O and commit (the log's
  sync), row lock, CPU and run queue - since those are what bound the
  engine's throughput.
- **Where CPU does bound throughput, the throughput bar prices it.** A cell
  whose cores are saturated (CPU and run-queue wait the largest class, as at
  `cores = 1` or under `DEV-TMPFS`) reads a CPU cost as lost throughput; no
  separate CPU bar is set there either. `[design]`, CLA's reading.
- **The device's state is not the engine's throughput.** A throughput
  figure moves with the drive (`DBC-C02-ICR-KDS-0011` against
  `DBC-C02-ICR-KDS-0013` in the perf archive: commit wait fell with the
  device's w_await, 11.1 to 2.09 ms, across v3.6.4 to v3.6.10), so a
  throughput bar is read only under a named method; a `DEV-ASIS` figure
  decides nothing.
- **Nothing is back-filled.** A close already judged with a server-CPU bar
  stands as recorded (`WAL-AB-004`'s narrow close among them). The open
  orders' server-CPU bars were re-marked to this rule on 2026-12-04 (§14
  Q-b): `WAL-AB-001` H3, `WAL-AB-002` H1 and H5, `GB` GB-R5 and its
  GB-S5 line; each order carries the re-mark where the bar stands. A
  reading those orders already took stands as taken.
- **Where a cost is CPU alone, measure where CPU binds.** A change whose
  only effect is fewer CPU-microseconds (a kept compile, a cut frame)
  shows in throughput only at a cell whose cores are saturated; its stage
  measures there, and a cell that does not saturate cannot hold its
  hypothesis. `[design]`, CLA's.
- **What this does not change:** correctness, durability and the suite;
  the latency distribution tables (`ck-tester` rule 6), whose p50 and p99 now also
  enters the bar; the read/update/insert/
  delete weighting (`CLAUDE.md`); the harness's own CPU, still recorded so a
  client's cost is not read as the server's.

## What was deleted, and where it is held

Each deletion was on the operator's word. The last commit holding the files
is the one to read them at:

    git ls-tree -r --name-only <commit> bench    # what was there
    git show <commit>:bench/<path>               # any one file

| deleted | what left | held at |
|---|---|---|
| 2026-09-02, ahead of the big-bang change; reopened 2026-09-03 by AL-R8 (`instructions/v3.0.0/workorder-al-m0-single-wal.md`) | everything: the five C++ microbenchmarks, the probe drivers, `bench/docs/`, the three scenario documents, every v2.x results file | `1769487` |
| 2026-09-30, the scenario rebaseline | every results file and archive under `bench/v3.0.0/` from AL-S8 (`f6ed10c`) through AY-S11's overhead run (`0552d55`), the `f6ed10c` HEAP files and their 2026-09-08 `-btree-` re-measurement among them; each scenario driver was re-run at `9a0525d` | `9a0525d`; AY-S11's overhead file, corrected on `main` afterwards, at `a59da9c` |
| 2026-10-12 | the rebaseline's own results: every `results-scenario*` file and `archive/scenario*` directory under `bench/v3.0.0/` (KDS at `9a0525d`, PostgreSQL 18 at `f2f1ee7`), `results-rebaseline-summary-v2.7.0-531-g9a0525d.md` and `results-kds-vs-pg18-summary-v2.7.0-545-gf2f1ee7.md` | `36449d28` |
| 2026-11-28, the operator's *"delete every benchmark result before version 3.4.9"*, 3.4.9 included on the operator's answer (`raft-marks-2026-11-28.md` §18) | every directory `bench/v3.0.0/` through `bench/v3.4.9/` (`v3.0.0`, `v3.1.0`, `v3.2.0`, `v3.3.0`, `v3.4.0`, `v3.4.3`, `v3.4.6`, `v3.4.7`, `v3.4.8`, `v3.4.9`): 19,581 files, results and archives | `e571ae574` |

**A citation to a `bench/` path that is not in the working tree** resolves
by this table:

- a path under `bench/v3.0.0/` through `bench/v3.4.9/`: `e571ae574` first;
  a file not there is one of the older deletions below;
- a path that names no `v3.` directory: `1769487`;
- a `bench/v3.0.0/` path: `9a0525d`;
- AY-S11's overhead file: `a59da9c`;
- the rebaseline's own files (the `results-scenario*` files and
  `archive/scenario*` directories measured at `9a0525d` or `f2f1ee7`, and
  the two summaries): `36449d28`. The `f6ed10c` scenario files and archives
  match the same globs and are held at `9a0525d`.

**The rebaseline's files stay the comparator** for a later delta of the
same Python driver and shape, with its relations' kinds unchanged, until
the scenario is re-run; no harness number takes a delta against them. A delta against any
deleted file names the commit that holds it and the commit it measured, and
says how far apart the two runs are in commits and milestones. The
`f6ed10c` HEAP files are compared against nothing.

The first three entries as they were last written in full, with the 2026-09-08
re-measurement's account:
[`bench/README.md` at `1ad75954`](https://github.com/louischoi0/ckdbs/blob/1ad759540c612efb2d96bc8c6dcc695f4001f6c8/bench/README.md),
or `git show 1ad75954:bench/README.md`.
