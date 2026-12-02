# Work order GG - a commit delay, as an experiment: the writer waits before it reads its target, switched by an option that costs nothing off, tried at 4, 8 and 16 ms against scenario 5's distance from PostgreSQL (experimental)

Status: **WRITTEN 2026-12-02 (UTC), not opened.** Written by CLA in a
claude.ai session on `gg-commit-delay`, a branch of the session's clone,
from `34c316050` (`v3.6.4`, `origin/dev` and `origin/main`), documents
only. **Nothing was built, run or measured.** §1 is read in the tree at
`34c316050`; every figure is FN's, GC's or GE's, quoted with its file.
**No item of §5 carries a mark.**

Written on the operator's words, each given in Korean and rendered here:
*"How does PG's commit delay work?"*; then, to CLA's answer (the leader
that holds the flush lock sleeps `commit_delay` when at least
`commit_siblings` other transactions are active, then flushes to the
newest insert position, and the others find their record already
flushed), *"Write an experimental commit delay milestone. 1. Test with
4m, 8m and 16m. 2. It must be possible to turn it off and on by an option,
and off there must be no overhead. 3. It is to fit KDBS and to resolve the
TPC bench scenario's performance falling short of PG's."*

**That a commit delay is tried, the three values, the switch, "no overhead
off" and the aim are the operator's.** The reading of "4m, 8m, 16m" as
milliseconds, the candidates, hypotheses, rules, stages and every GG-Q
proposal are CLA's.

**Experimental, and it departs from a standing rule on the operator's
word.** GC-R3 (a) and (d) (`workorder-gc-commit-wait-outside-the-sync.md`
§4) read the operator's "deterministic" as "no clock decides" and "no
commit delay and no sibling count", and `docs/spec/wal.md` §6-3 says
"there is no commit delay and no sibling count". GG puts a clock on the
commit path, behind a switch that is off by default. **Off, GC-R3 and
`wal.md` §6-3 stand as written; on, they do not** (GG-R2, GG-Q8).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `34c316050`; `[measured]` quoted, with its results
file; `[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `bench/v3.5.3/results-fn-s2-floor-cores4-v3.5.3-154-g0868f4032.md`
and `bench/v3.5.3/results-fn-s3-floor-cores8-v3.5.3-154-g0868f4032.md`
(the distance from PostgreSQL);
`bench/v3.5.3/results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`
and `bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`
(the wait by span, the long syncs); GC, GE and GF (each closed narrow);
`docs/inflight/known-gaps.md` KG-498 (two syncs a commit), KG-499 (the
one-core writer), KG-507 (the device's 10 ms mode), KG-509 (the device's
state between cells), KG-511 (the flush wait-out); FA-S4 (the one-core
inline sync); FS (`workorder-fs-hot-row-hold.md`, written, not opened);
FN-R7 (the harness's placement); `docs/spec/wal.md` §1, §6, §8;
`docs/spec/txn.md` §4.2; `docs/spec/wait-events.md`, `commit.wal_flush`;
`include/kds/wal/writer.hpp`; `sim/README.md`.

## 0. What GG is

`[measured]` Scenario 5 at `group`, KDS beside PostgreSQL 18.7 at its
defaults on the same CPUs (FN-S2, FN-S3, at `0868f4032`):

- **At four cores KDS runs at 0.59 to 0.77 of PostgreSQL's rate** (round
  1's four cells); **at eight, 0.36 to 0.51**. Four more CPUs buy
  PostgreSQL 10 to 38 % and KDS nothing.
- **What binds KDS in every cell is `commit.wal_flush`**: 3.1 to 3.9 ms an
  operation at four cores and 32 terminals, while a device sync covers
  **1.3 to 2.2 transactions** at 2,225 to 3,523 syncs a second. KDS is not
  short of CPU (1.6 to 2.0 of 4 CPUs).
- PostgreSQL's WAL flushes a second were not taken, so no
  transactions-a-flush figure stands beside KDS's.

`[measured]` Inside the wait (GC-S2, GE-S2): 88 to 94 % of parked commits
wait through two device syncs; `w3_sync_wait` + `w4_sync` is 98.9 to
99.3 % of the wait; **83 to 90 % of those two spans is spent behind the
1.9 to 2.9 % of syncs that last 8.2 ms and over**, of which the 8.2 to
16.4 ms class (a mode of about 10 ms, KG-507, cause not established) is 38
to 48 %. With the log on tmpfs the two spans are 0 to 20 µs a commit and
the rate 1.39 to 1.90 times.

**What nobody has measured is whether fewer, larger syncs are fewer long
syncs.** GC, GE and GF each changed, or proposed to change, where a sync
runs or what it covers; none changed how many there are. A commit delay is
the plainest lever on the count: the writer waits before each sync, so one
sync covers what arrived meanwhile. **GG is that trial.** If the long
syncs come a fixed share of the syncs issued, a delay removes most of
them and the wait can fall although every commit waits out the delay; if
they come by the clock, a delay only adds. §3's H2 is that fork, and it
decides the experiment more than any rate does.

**The three values sit on the histogram's edges.** 4, 8 and 16 ms are, to
2 %, the wait histogram's 4.1, 8.2 and 16.4 ms bucket edges: at 8 ms the
delay is as long as the shortest long sync, at 16 ms as long as the
longest of KG-507's class.

## 1. The tree as read `[source-read]`, at `34c316050`

- **A `group` commit stages and parks; one drain's ask covers what its
  iteration staged.** `WalManager::Commit`'s `kGroup` arm counts the commit
  and returns (`src/wal/manager.cpp:655-659`); the drain, with a commit
  pending, flushes and asks the writer without waiting on an attached
  manager and on core 0 above one core (`:780-802`, the ask in
  `RequestSyncNowMaybeTried`, `:271-300`, for `flushed_lsn()` and nothing
  above it, `:295`).
- **The writer is one thread, and a pass is: wait for work, read the
  target once, sync with nothing held, publish that target, kick**
  (`src/wal/writer.cpp:99-175`; the target `:119`, the snapshot rule
  `:134-146`, the kick `:172`, `:184-196`). `RequestSync` is a
  compare-exchange on `requested_` and a `notify_one` (`:20-37`): **every
  ask already wakes the writer's condition variable.**
- **The writer can already count who is parked.** A parked committer is
  counted into `durable_waiters_[core]` (`include/kds/wal/writer.hpp:176-182`,
  64 slots, `:231-232`), which the kick reads
  (`src/wal/writer.cpp:193-195`).
- **Nothing between the wake and the target's read waits for anything.**
  A group is whatever was asked for by the time the previous sync ended.
- **One core is another path.** A one-core instance syncs a `group` batch
  inline on its reactor while the device is fast and hands it to the
  writer for a run of batches once an inline sync passes 5 ms
  (`GroupSyncIsInlineNow`, `src/wal/manager.cpp:683-704`;
  `SyncGroupInline`, `:712-727`; FA-S4).
- **The writer serves more than group commits.** `relaxed`'s loss-window
  sync is asked of it by core 0's drain (`:820-827`; the window is 10 ms
  by default, `include/kds/wal/manager.hpp:119`); a deferred `strict`
  commit, a cadence checkpoint's gate and `EnsureDurable`'s callers ask it
  too (`docs/spec/wal.md` §6-3, §8-1). GG-S0 owes the whole list.
- **A parked commit still holds its rows.** A synchronous caller that
  meets "a row or a relation a parked commit still holds" is refused
  `TxnConflict` "for up to one sync" (`docs/spec/txn.md:660-664`).
- **Settings** are keys of the server's file, listed in
  `Expeditor::Config::KnownConfigKeys` (`src/server/expeditor.cpp:71-84`)
  and parsed beside `wal_drain_interval_us` and
  `relaxed_flush_interval_us` (`:738-753`), intervals given in
  microseconds.
- **The simulator's writer is manual** (`WalWriter::Threading::kManual`,
  `Pass(/*wait=*/false)`, `src/wal/writer.cpp:95`; `sim/README.md`): a
  pass is one actor's step and no clock of the host's is read.

`[assumed]` **PostgreSQL**, from CLA's reading of `XLogFlush` and not
re-read in this session: the backend that takes `WALWriteLock` sleeps
`commit_delay` microseconds while holding it, only with `fsync` on and at
least `commit_siblings` (default 5) other transactions active, then writes
and syncs to the newest insert position; `commit_delay` is 0 by default,
so FN's PostgreSQL ran with none. GG-S0 reads it at the version measured.

## 2. The candidates `[design]`

**T - the writer waits before it reads its target.** In `Pass`, between
finding work and reading `requested_`, the writer waits `commit_delay` on
its own condition variable; then the pass goes on unchanged. The sync
covers every ask made during the wait. This is PostgreSQL's leader wait
with three differences that are KDS's: **nothing is held across it** (no
stream latch, no sync gate, no mutex but the one the wait releases - a
roll, a flush and a detach never wait the delay out); **no reactor thread
sleeps** (the writer is not a reactor; the cores go on appending and
flushing, so the ring's backpressure is untouched); **one place decides**
(no per-core window). The snapshot rule, the fail-stop, who asks and for
what, and the kick are untouched: the delay moves when the target is read,
not what is published.

**U - T, cut short by a count.** `commit_siblings` turned round for an
engine that can see its waiters: the delay ends as soon as the parked
committers, summed over `durable_waiters_`, reach `commit_delay_waiters`.
The writer re-reads the sum each time an ask wakes it - `RequestSync`'s
existing `notify_one` - so **U adds nothing to a reactor's path**. Under a
closed loop of N sessions a fixed delay is mostly spent with every session
already parked (below); U ends it there.

**Why U is in the order before any cell is run** `[design]`, arithmetic,
not a measurement. Scenario 5's terminals are a closed loop: once a sync
releases its group, each terminal runs its next transaction (345 to 500 µs
of server CPU, FN-S2) and parks again early in the next window, so it
waits nearly the whole delay. The rate is then bounded near
`terminals / (delay + sync + service)`: at 32 terminals about 5,800 an
operation a second at 4 ms, 3,400 at 8 ms and 1,800 at 16 ms, against
3,868 to 5,068 measured without a delay at four cores. **A fixed delay of
8 or 16 ms is expected to lose at 32 terminals whatever it does to the
syncs**; T at those values is run because the operator asked for them and
because H2 is read best where the syncs are fewest.

**Asks that do not wait** `[design]`. T as written would delay everything
the writer serves. Proposed (GG-Q4): only an ask made for a parked `group`
commit is delayed; an ask from `relaxed`'s loss-window tick, a deferred
`strict` commit, a checkpoint's gate, `EnsureDurable` and a stop is
**urgent** and ends a delay in progress. **`relaxed`'s tick is
`[quiet-wrong]` if it is delayed**: `wal.md` §1 states its loss window as
"≤ configured flush interval", and a delay behind the tick makes it the
interval plus the delay with nothing refusing.

**One core** `[design]` (GG-Q5). The inline sync runs on the reactor and
cannot take a delay (no reactor sleeps). Proposed: with the delay on, a
one-core instance's `group` syncs are the writer's; off, FA-S4 is as it is.

**Not a candidate: a delay on the drain's side** (each core's drain
holding its ask back). It puts a clock read and state on every reactor's
drain, which off must not pay, and makes one window a core instead of one
for the log.

## 3. The hypotheses `[design]`, and what would refute each

None is measured. A share is of `commit.wal_flush`'s summed time in the
cell; "the floor" is the run's A/A spread.

- **H1 - the delay makes the groups.** Device syncs a second fall to
  about `1 / (delay + a sync)` and transactions a sync rise in step.
  **Refuted if** transactions a sync at 4 ms and 32 terminals is under
  three times the off cell's.
- **H2 - long syncs come by the sync, not by the clock.** **Refuted if**
  the count of log syncs of 8.2 ms and over a window, at 4 ms, is not
  below half the off cell's beyond the floor. Refuted, a delay cannot
  shorten the wait on this device and GG's remaining cells are cut to
  what H7 and the close need.
- **H3 - at 4 ms the commit's wait does not grow.** **Refuted if** the
  mean wait a parked commit at 4 and 8 cores and 32 terminals is above
  the off cell's beyond the floor.
- **H4 - some arm raises the rate at 32 terminals.** **Refuted if** no
  cell of T or U at 4 or 8 cores is above its off cell beyond the floor.
- **H5 - the hold grows with the delay** (a cost, expected to stand):
  `app.lock_wait` an operation at 8 warehouses rises with the delay,
  since a parked commit keeps its rows (§1). **Refuted if** it stays
  inside the floor at all three values.
- **H6 - few sessions lose under T and not under U** (a cost of T): at 8
  terminals T's rate is below off beyond the floor at every value, and
  U's is inside it. **Refuted if** T at 4 ms is inside the floor at 8
  terminals, or U is below it.
- **H7 - off costs nothing.** **Refuted if** the binary with the switch
  off differs from the opening commit beyond the floor in rate, server
  CPU an operation or the commit's p99, at 1, 4 or 8 cores; or if GG-R1's
  source reading finds an instruction added to a reactor's path.
- **H8 - the best arm moves the ratio to PostgreSQL.** **Refuted if**
  KDS's rate over PostgreSQL's at 4 and 8 cores and 32 terminals, with
  the best arm, is inside the spread of FN's ratio re-measured in the same
  pass.

## 4. Rules

- **GG-R1. Off is the tree as it is** `[operator]`. The switch is off by
  default. Off, **no reactor thread executes an instruction GG added** -
  no load, branch, clock read or store in an append, a commit, a park, a
  drain or a resume - and the writer's pass carries at most one branch on
  a value fixed when the writer is made. Shown twice: by a reading of the
  diff, path by path, in the stage that lands it; and by H7's A/B at the
  close. A counter GG adds is written by the writer thread alone and only
  with the delay on.
- **GG-R2. One switch, one meaning.** `commit_delay_us`, a key of the
  server's file, `0` by default, off at `0`; U's `commit_delay_waiters`,
  `0` for no cut. On, `wal.md` §6-3's "no commit delay" is false and the
  spec says so in the stage that lands it; off, it stands. No second name
  for either quantity.
- **GG-R3. Nothing is held across the delay, and no reactor sleeps.** The
  delay is the writer thread's wait on its own condition variable. It is
  taken before the target is read, never between the target's read and
  the publish, and never inside the stream's sync gate.
- **GG-R4. What is published does not move.** The snapshot rule, the
  ask's ceiling at `flushed_lsn()`, the fail-stop's order and the kick
  are as they are; a diff that touches one of them is out of GG.
- **GG-R5. A bound, stated and asserted.** With the delay on, a parked
  `group` commit is covered by a sync that begins no later than one sync
  in flight plus one delay after its ask; an urgent ask is not delayed at
  all. The bound is a debug assertion and a simulator verdict. A stop
  ends a delay at once.
- **GG-R6. The delay is a step of the simulator before it is measured.**
  The manual writer's delay is two steps of `ckdbs-sim-mc` - begun,
  ended - on the simulator's clock, so a seed can put any actor between
  them and the same seed gives the same run; the cells are written before
  the change and are vacuous without it.
- **GG-R7. `relaxed`'s window and `strict` do not move.** Each cell of the
  close has a `relaxed` and a `strict` row with the delay on; `relaxed`'s
  loss window is asserted in the simulator at its setting, not the setting
  plus the delay (§2, `[quiet-wrong]`, the operator's own mark, GG-Q4).
- **GG-R8. The figure judged** is the rate, the commit's latency (p50,
  p99, max), `commit.wal_flush` by span, device syncs a second,
  transactions a sync, the count of log syncs by length class, and the
  lock wait and the run queue's wait beside them, so a wait that only
  moved is seen (GC-R4). The last run of a repeated cell collects its
  waits through ASH (`bench/README.md`).
- **GG-R9. The device is probed before every cell** (KG-509) and a cell
  begun on a slow probe is named; an arm and its off cell are interleaved,
  the order reversed in the second round.
- **GG-R10. A ratio against PostgreSQL names both configurations.**
  PostgreSQL at its defaults is the floor FN measured; an arm of
  PostgreSQL with its own `commit_delay` is a second column, never the
  first (GG-Q7).
- **GG-R11. The log's format does not move.** No record, segment header
  or superblock field changes.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md` (§3a for the counters), `docs/rules/rule-dev-branch.md`,
  `bench/README.md`, FN-R7's placement, and the measurement budget (25
  minutes a stage, 80 the milestone; what does not fit is cut in §6's
  order and the results file says what).

## 5. Items for the operator (GG-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| GG-Q0 | Is GG opened, and how far? | whole, S0 to S5, with a stop for the operator after S2 if H2 is refuted | (b) S0 to S2 only, then a stop whatever H2 reads | - |
| GG-Q1 | "4m, 8m, 16m". | 4, 8 and 16 **milliseconds** (`commit_delay_us` 4000, 8000, 16000), the wait histogram's edges (§0) | (b) another unit, the operator's word | - |
| GG-Q2 | The switch's reach. | a key of the server's file, read at start; the experiment needs no more | (b) changeable while running by an administrator's statement, which costs the writer one atomic read a pass, off included | - |
| GG-Q3 | U's count. | `commit_delay_waiters` tried at half the terminals and at the terminals less one, `[provisional]`, at each of the three delays | (b) the operator's figures; (c) U not built | - |
| GG-Q4 | Which asks wait (§2). | parked `group` commits only; `relaxed`'s tick, `strict`, a checkpoint's gate, `EnsureDurable` and a stop are urgent. **The `relaxed` half is `[quiet-wrong]` and is the operator's own mark** | (b) every ask waits and `wal.md` §1's window is restated as the interval plus the delay | - |
| GG-Q5 | One core with the delay on. | `group` syncs are the writer's (no inline sync); off, FA-S4 as it is | (b) the delay does nothing at one core | - |
| GG-Q6 | The grid. | scenario 5, `group`, 8 warehouses; cores 4 and 8 at 32 terminals first, then 8 terminals, then one core; off, 4, 8 and 16 ms; two rounds. Cut from the end to fit the budget | (b) 32 warehouses too; (c) 64 and 128 terminals, where a delay has more to group | - |
| GG-Q7 | PostgreSQL's side. | at its defaults, re-measured in the same pass; and one arm with `commit_delay` at the best KDS value, as a second column | (b) defaults only | - |
| GG-Q8 | What becomes of the switch at the close. | **kept, off by default, if H7 is not refuted** - whatever H4 reads - with its manual page saying what was measured; removed if H7 is refuted and not repaired | (b) removed unless H4 stands; (c) on by default if H4 and H8 stand, the operator's word alone | - |
| GG-Q9 | The bar an arm must clear to be recommended on. | `[provisional]`: the rate at 4 and 8 cores and 32 terminals above off beyond the floor, the commit's p99 not above off's, and no 8-terminal, one-core, `strict` or `relaxed` cell below off beyond the floor | (b) GB's line: any gain beyond the floor | - |

## 6. Stages

| stage | what | ends in |
|---|---|---|
| **GG-S0** | the census. §1 re-read at the opening commit; every caller of `RequestSync` and `EnsureDurable` with its thread and whether it is urgent (GG-Q4); what on the commit path a clock decides today; what the simulator does with a writer's pass (GG-R6); PostgreSQL 18.7's delay read in its source; what FN's and GE's archives already say of H1 and H2 (syncs a second against long syncs a window, cell by cell) | documents only; a table a hypothesis |
| **GG-S1** | the switch and T: the simulator's cells first (GG-R5, GG-R6, GG-R7), then the writer's delay, the urgent asks, `commit_delay_us`; counters on the writer's side - delays begun, delays cut and why, time delayed, commits a sync (`commit.wal_flush`'s unfilled `p3`); GG-R1's reading of the diff | the suite and the simulator green; `wal.md` §6-3 says what the switch does |
| **GG-S2** | T measured: off, 4, 8, 16 ms over GG-Q6's grid | a results file; H1, H2, H3, H5, H6 each refuted, standing or not determined; **a stop for the operator if H2 is refuted** |
| **GG-S3** | U: `commit_delay_waiters` built on the writer's wake (its cells first), then measured at the three delays (GG-Q3) | the suite and the simulator green; a results file; H4 and H6 read |
| **GG-S4** | PostgreSQL beside the best arm (GG-R10, GG-Q7), with its WAL flushes a second taken this time (`pg_stat_wal`) | a results file; H8 read |
| **GG-S5** | the close: H7's interleaved A/B, the switch off against the opening commit, at 1, 4 and 8 cores, with the last run's waits; `relaxed` and `strict` rows with the delay on (GG-R7); GG-Q8's verdict; `wal.md`, `manual/server/server.md`, `known-gaps.md` (KG-498 and KG-507 restated with what H2 found) | the operator's word on landing |

Each stage that changes a build input lands carrying "overhead not
measured; measured at the milestone's close". **Tag groups** (six stages):
S0 to S2, then S3 to S5, whose tag is the close's.

## 7. What GG does not do

- It does not turn the delay on by default (GG-Q8 (c) is the operator's
  word alone) and claims no gain a cell did not show.
- It does not delay on a reactor, per core, or under any latch, and adds
  no adaptive state: the delay is one fixed number and U one fixed count.
- It does not change the flush, the sync's coverage, the number of syncs
  in flight, the segment's body or the roll (GC, ET, GE, GF, DY).
- It does not change FA-S4's one-core policy with the switch off, or the
  hot row's hold (FS); H5 only measures what the delay adds to it.
- It does not explain the device's 10 ms mode (KG-507); H2 reads only
  whether its count follows the syncs.
- It does not tune PostgreSQL beyond GG-Q7's one arm.

## 8. What must be met first, and what waits for it

**Before GG**: nothing for S0 and S1. For S2 onward, scenario 5's harness
above one core as FN left it, FN-R7's placement, and the span views GC-S1
built.

**GG before**: nothing waits for it. FS-S3 reads a holder's commit inside
its hold and should read it with the switch off.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-02

Written on `gg-commit-delay` from `34c316050` (`v3.6.4`), documents only:
this order, its rows in `index.md` and `instructions/milestones.md`, and
`raft-marks-2026-12-02.md` §10. Nothing built, run or measured; the suite
not executed (no build input changed).
