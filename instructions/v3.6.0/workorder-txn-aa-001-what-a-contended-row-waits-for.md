# Work order TXN-AA-001 - what a contended row waits for at one warehouse: the latches a reactor sleeps on, the wake that re-runs every waiter, a queue relation's delete-marked rows, and the hold itself

Status: **CLOSED NARROW 2026-12-06** (S5, workflow mode, runner run
1796544808740): `latch_spin_us` (S1) and `lock_wake` (S2) built and
switched off at today's behaviour; S3 withdrawn to TXN-AA-002; S4 on paper;
H1 to H4 and the overhead A/B not executed (R2), asked of the measurement
host in §8a; KG-528 to KG-531 written; no default moved (Q5 the
operator's); the narrow close CLA's proposal, adopted under auto gate. **OPENED 2026-12-04; S0 landed with the commit
that wrote this file.** Written and opened by CLA in a Claude Code session on worktree
`review-tpcc-contention` from `5c7056b69` (`origin/dev`,
`v3.6.10-6-g5c7056b69`), on the operator's words of 2026-12-04, given in
Korean and rendered here (`raft-marks-2026-12-04.md` §16, §17): *"Review
overall whether there is room to optimize this project for the TPC-C
high-contention scenario. The performance reports are in the perf
archive."*; then, to CLA's review, *"For now, push it to the repo in report
form, commit it and reflect it on dev."*, *"Under the same conditions PG now
came out at about 95,000."*, *"Go ahead with the exploration in the order
you propose"* (with the skill `go-ahead-achieving-milestone`: CLA's proposal
is the mark where a decision is needed) and *"Reflect each stage on dev and
push, resolve a conflict if one arises, and keep the work going."*

**Opened under that standing go-ahead, not on a per-item mark**: Q0 and
every item of §5 that carries "adopted" is CLA's proposal adopted on the
operator's standing go-ahead of 2026-12-04 (go-ahead-achieving-milestone),
never the operator's own mark.

**The category `TXN` is new**; this commit adds its row to
`docs/rules/rule-document-ids.md` §4. No order precedes this one. **FS**
(`workorder-fs-hot-row-hold.md`, written 2026-12-01, not opened) is the
neighbour: it measures the hold at scenario 5 and builds no remedy; this
order reads C02, and S4 is where the two meet.

**TXN-AA-002** (`workorder-txn-aa-002-why-delivery-falls-behind.md`, written
2026-12-04, not opened) takes over S3, H5 and Q3, and restates the census's
reading of Delivery: the larger share of a Delivery's time is a worker's
wait for an order another worker took, not the walk. Whether S3 is
withdrawn here is TXN-AA-002-Q6. **Q6 is (a): S3, H5 and Q3 are withdrawn
here in favour of TXN-AA-002**, CLA's proposal, adopted under auto gate
(runner run 1796386455686) at TXN-AA-002's close. Q3 is answered there as
(a), nothing new in the engine (`txn-aa-002-s2-decision.md`); H5 is
TXN-AA-002's H3, refuted in `txn-aa-002-s1-switches.md` §2 (the read
after a `PURGE` 1.04 times the read before it; TXN-AA-002's own H5 is
another hypothesis); the leaf chain a `PURGE` leaves is KG-520.

**Exploratory, and switch first.** Each change lands behind a setting whose
default is today's behaviour (R1): the cell that judges it is C02 at
`cores = 8`, which the host this order is worked on cannot run (R2).

Inside this file `S0`, `R1`, `Q1` are `TXN-AA-001-S0`, `-R1`, `-Q1`.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `5c7056b69`; `[measured]` quoted, with its file;
`[derived]` arithmetic over quoted figures; `[design]` CLA's, unbuilt;
`[assumed]` unverified; `[quiet-wrong]` where a wrong choice turns a correct
answer into a wrong one with no error.

Related: `txn-aa-001-s0-census.md` (the review, this order's S0);
`docs/spec/txn.md` §4.1, §5; `docs/rules/rules.md` §3;
`docs/spec/heap-and-tuple.md` §3.1b, §4.1c, §7.1; `docs/spec/page.md` §3;
`docs/spec/sys-views.md` §6.3; `include/kds/base/latch.hpp`;
`instructions/v3.0.0/ar0-architecture-revision.md` (AR0-M2);
`instructions/v3.6.0/workorder-fs-hot-row-hold.md`;
`instructions/v3.4.0/workorder-cw-optimistic-page-read.md`;
`instructions/v3.5.0/workorder-do-frame-table-long-holds.md`;
`docs/inflight/known-gaps.md` KG-120, KG-133; `bench/README.md` ("What a
change is judged by").

## 0. What TXN-AA-001 is

`[measured]` At the perf archive's C02 - one warehouse, 16 terminals,
`cores = 8`, `group` - a v3.6.10 transaction waits 2.31 ms for a row lock
and 2.03 ms for its commit's sync (`DBC-C02-ICR-KDS-0013`, rep 1), and KDS
finishes 89,496 new orders a minute. `[operator]` PostgreSQL under the same
conditions finishes about 95,000.

`[measured]` `[source-read]` The census (`txn-aa-001-s0-census.md`) finds
four places where the engine makes a contended row cost more than its hold:

1. **Two instance-wide `std::mutex` latches** - the frame table's and the
   visibility window's - cost a transaction 0.43 ms of waiting, 17.7 % of
   every reactor's wall time, and a lost race for the window's is a sleep of
   89 us on a section of tens of nanoseconds (census §4).
2. **A release wakes every waiter**, and each runs its statement again from
   its first byte to be refused: 2.52 lock waits a transaction (census §3).
3. **A queue relation's deleted rows stay in its walk until a `PURGE`**:
   Delivery's "oldest new order" and its `DELETE` grow with the run, and at
   `KDS-0013` Delivery's p50 is 38.8 s (census §5).
4. **The hold is the whole call**, the driver's Payment taking the hot row
   first (census §6).

This order takes them in that order - the smallest and most readable change
first - and builds what can be built behind a switch.

## 1. The tree as read `[source-read]`, at `5c7056b69`

The census carries each statement with its lines; what the stages stand on:

- **The latch** (`include/kds/base/latch.hpp:71-92`): `try_lock`, else a
  clock read and `std::mutex::lock`, the wait charged to the latch's kind
  (`Contention::LatchWait`). An uncontended acquisition is one atomic
  operation; a null latch (`cores = 1`) is two branches (G2). The kinds are
  `include/kds/base/contention.hpp:40-65`. **Why a mutex**: the WAL's
  sections are long (`latch.hpp:26-33`); the reason names no other kind.
- **AR0-M2 left the primitive open** for sections of nanoseconds
  (`instructions/v3.0.0/ar0-architecture-revision.md` §AR0-M2: *"either
  re-introduces a spin primitive or uses `base/latch.hpp`. Not decided
  here."*). The page latch spins with a pause hint, then yields
  (`include/kds/storage/page_latch.hpp:51-55`).
- **The lock's wake** (`src/txn/lock_table.cpp:407-427`): every waiter's
  slot is flipped, one kick a core. A registration is appended
  (`:599-606`), removed by `DropWake` by its slot (`:486-500`), and the
  dispatcher drops it as soon as the park ends, before the statement runs
  again (`src/server/command_dispatcher.cpp:1101-1106`); the re-run asks
  under a new transaction id and, refused, registers a new slot at the back.
- **The queue relation** (`docs/spec/heap-and-tuple.md:371`, `:222`,
  §4.1c): a delete-marked row is retired only by `PURGE`; its key is bound
  until then.
- **The release at `group`** (`src/txn/manager.cpp:346`): at the commit
  record's append, before the sync.

## 2. The candidates `[design]`

- **C1 - a bounded spin before the park**, for the latch kinds whose
  sections do no device I/O: `frame_table`, `window`, `lock_partition`. A
  contended acquisition tries again with a pause hint for a bounded time and
  falls to today's `std::mutex::lock` after it. The WAL's kinds, the free
  map's flush and every other kind keep today's path. The bound is a
  setting; `0` is today's behaviour and the default.
- **C2 - a release wakes the first waiter and those compatible with it.**
  A woken waiter keeps its registration while its statement runs again; if
  the re-run is refused on the same unit, the new registration takes the old
  one's place; if the re-run ends any other way, dropping the registration
  passes the wake to the next waiter the unit could admit. An ask still
  never queues, a wake is still not a grant, and the fault net still bounds
  a statement. A setting chooses it; today's wake is the default.
- **C3 - the queue relation** (withdrawn with S3 to TXN-AA-002, its
  Q6 (a)). On paper first: what a walk over a relation
  whose low end is all delete-marked costs, what `PURGE` on a schedule
  leaves, and what the engine could do without freeing a key. Nothing that
  frees a key unasked is built here (R4).
- **C4 - the hold.** FS's census taken at C02, and the template's statement
  order as the driver's change. Paper here; FS is not opened by this order.

## 3. The hypotheses `[design]`, and what would refute each

| | hypothesis | read by | refuted if |
|---|---|---|---|
| H1 | The window's 89 us a wait is a reactor's sleep and wake, not the section: with C1 on, `contention_window_wait_us` a wait falls below 5 us and the frame table's does not rise | `sys.meta` deltas at C02, C1 off against on | the window's wait stays above 20 us (then the hold is long: `Reclaim`), or the parked share stays above a tenth |
| H2 | C1 raises C02's throughput and lowers no type's p50 or p99 | the archive's harness, interleaved A/B | throughput inside A's spread (then C1 is CPU spent without return, refused by `raft-marks-2026-12-04.md` §14 Q-a) |
| H3 | The waits above one a contended ask are waiters woken to lose: with C2 on, lock waits a transaction fall from 2.52 toward the asks that conflict, and `app.lock_wait` a transaction falls | `sys.lock_waits`, `sys.wait_stats` at C02 | waits a transaction do not fall by a fifth |
| H4 | C2 costs no fault-net refusal and no deadlock it did not have | `lock_fault_nets`, `lock_deadlocks`, the suite | either counter rises at C02, or a suite cell stalls a net's length |
| H5 | The "oldest new order" walk passes every delivered order since the load | a pages-visited reading of the statement before and after a `PURGE` of the delivered range | the statement's cost does not fall after the `PURGE`. **Withdrawn to TXN-AA-002** (its Q6 (a)): read there as its H3, refuted |

## 4. Rules

- **R1. Every change lands behind a setting whose default is today's
  behaviour.** A default moves only on a C02 reading under R3, and the
  operator's word.
- **R2. This host measures nothing.** It has 4 cores; C02's cell is
  `cores = 8` with 16 terminals beside it, and the operator moved
  measurements off this host on 2026-12-03 (`raft-marks-2026-12-03.md`
  §8). Every stage here is gated by the
  full suite on a Debug build in the toolchain container; every hypothesis
  is read by the archive's harness on the measurement host, and until it is,
  the stage's record says **"C02 A/B not executed"**.
- **R3. The bar is `bench/README.md`'s**: throughput, each transaction
  type's p50 and p99, the waits by class beside them; server CPU is a
  diagnostic. A change that raises CPU and none of the three is refused.
- **R4. No hard invariant moves.** S3 builds nothing that frees a key,
  rebinds an id or moves a row; an option that needs K1's exception widened
  is written as an item for the operator's own word and is not adopted
  under the standing go-ahead (the skill's §5).
- **R5. The uncontended path does not change**: one atomic operation for
  an armed latch, two branches for a null one (G2), no clock read. C1 lives
  on the path a failed `try_lock` takes.
- **R6. `docs/rules/rules.md` §3 moves with the code**: the latch's row and
  `latch.hpp`'s header state the spin, its kinds and its bound in the commit
  that builds it; `txn.md` §5 states the wake a setting can choose.
- **R7. A wake that is lost is a defect, not a cost.** C2's every path out
  of a park - grant, refusal on the same unit, refusal on another, the net,
  a victim, a cancel, a closed session - either holds the unit or passes
  the wake, and a suite cell pins each.
- **R8. A confirmed stage is offered to `dev` and pushed; a conflict is
  resolved, not skipped** `[operator]` (the words above), for this order:
  `docs/rules/rule-dev-branch.md` rule 2b's "a conflict skips the offer" is
  replaced by a merge of `origin/dev` on the work branch, resolved there,
  the suite run again where the merge brought a build input. `main` is not
  pushed. No tag is taken (`rule-dev-branch.md` rule 6).
- **R9. Statistics do not wait** (`rules.md` §3a): a counter this order
  adds is a relaxed atomic on a path already contended.

## 5. Items for the operator (TXN-AA-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only; (b) through S5 | (b) | **(b), adopted on the operator's standing go-ahead of 2026-12-04 (go-ahead-achieving-milestone)** |
| Q1 | C1's kinds and its bound | (a) `window`, `frame_table`, `lock_partition`, a time bound set by the setting, default `0`; (b) every kind but the WAL's and the free map's flush; (c) a fixed bound, no setting | (a): the three the census measured, each a section that touches no device; a kind is added with its own reading | **(a), adopted as Q0** |
| Q2 | C2's shape | (a) first waiter and its compatible followers, place kept on a re-refusal, wake passed on any other exit, barging still admitted; (b) a strict queue: an ask behind a waiter is refused; (c) a grant handed to the waiter | (a): (b) and (c) change "an ask never queues" and AO-R4's re-check; (a) changes only whom a release wakes | **(a), adopted as Q0** |
| Q3 `[quiet-wrong]` | What the engine does for a queue relation's deleted rows | (a) nothing new: `PURGE` on the operator's schedule, the walk's cost documented; (b) a walk that passes a wholly delete-marked leaf without visiting its slots; (c) deleted rows retired unasked once no reader can see them | S3 reads the premise first; (c) widens K1's exception and is **not adoptable under the go-ahead** (R4) | **withdrawn to TXN-AA-002** (its Q6 (a)), answered there as (a) |
| Q4 | FS's cell | (a) scenario 5 as written; (b) C02, by the archive's harness | (b), as a proposal to FS's order; FS is not opened here | **(b), CLA's proposal, adopted under auto gate (runner run 1796544601730)** at S4 (`txn-aa-001-s4-the-hold.md` §1); FS stays unopened |
| Q5 | Whether a default moves | after a C02 reading under R3 | the operator's, on the reading | **the operator's own; not adopted** |

## 6. Stages

Six stages: a large milestone. **No group tags are fixed**: nothing here
lands on `main`, and `dev` carries no tag (`rule-dev-branch.md` rule 6).

| stage | what | gate |
|---|---|---|
| **S0** | The census: the archive's C02 cases read against the tree (`txn-aa-001-s0-census.md`) | documents only |
| **S1** | C1: the bounded spin for `window`, `frame_table`, `lock_partition`, a setting defaulting to off, parked acquisitions counted a kind; `rules.md` §3 and `latch.hpp` restated | review, full suite |
| **S2** | C2: the first-waiter wake behind a setting, R7's cells, `txn.md` §5 restated | review, full suite |
| **S3** | **Withdrawn** to TXN-AA-002 (its Q6 (a)). Was: C3 on paper: the walk's cost read in the source, the options priced, Q3 proposed | documents only, unless Q3 (b) is adopted and built |
| **S4** | C4 on paper: FS's cell proposed as C02; the template's statement order as the driver's change | documents only |
| **S5** | The close: what is built and switched off, what the measurement host is asked to read (H1 to H4; H5 withdrawn to TXN-AA-002), the known gaps written, the specs restated | the close's suite; **the C02 A/B is the measurement host's** |

Each stage lands stating "overhead not measured; measured at the
milestone's close", and the close states what R2 leaves unmeasured.

## 7. What TXN-AA-001 does not do

- It does not move a default, a hard invariant or the superblock version.
- It does not free a deleted key, compact a relation or move a row.
- It does not open FS, CW or DO, or touch the commit path (GC, GE, GF, the
  WAL orders), whose remainder the census lists as owned.
- It does not change the driver: the archive's harness and templates are
  the archive's.
- It measures nothing on this host (R2).

## 8. What must be met first, and what waits for it

- Nothing precedes S0 and S1. S2 does not depend on S1.
- **Waits for this order**: a C02 A/B of each switch on the measurement
  host (Q5); FS's opening at C02 (Q4).

## 8a. What the measurement host is asked to read (written at S5)

Nothing below has run. Each reading is C02 (one warehouse, 16 terminals,
`cores = 8`, `group`) by the archive's harness, interleaved A/B in one
build, under the method the operator names (CLAUDE.md, "A measurement
names its method"), judged by R3 with the waits by class beside it.

| reading | arms | what is read | answers |
|---|---|---|---|
| M1 | `latch_spin_us` `0` against a bound (CLA's proposal: 20 us, then 100 us if the parked share stays above a tenth) | `SHOW META` deltas: `contention_window_wait_us` / `_waits`, `contention_<kind>_parks` / `_waits` for the three kinds; throughput, each type's p50 and p99 | H1, H2 |
| M2 | `lock_wake` `every` against `first` | `sys.lock_waits` and `sys.wait_stats` (`app.lock_wait`) a transaction; `sys.relation_stats`' `lock_fault_nets` and `lock_deadlocks`; throughput, p50, p99 | H3, H4 |
| M3 | S4's driver arms (`txn-aa-001-s4-the-hold.md`): Payment's hot row last; NewOrder's stock before the district - each against the default order, never two orders side by side | the hold on the warehouse and district rows (FS's census at C02), throughput, p50, p99 | C4, FS's Q at C02 (Q4) |
| M4 | the overhead A/B: `602febcc4` (opening) against this order's closing commit on `dev`, every setting at its default | throughput, p50, p99, server CPU beside | that the default path did not move (R5) |

M1 and M2 run with the default statement order; M3 with both switches at
their defaults. Where M1 or M2 meets its bar, Q5 is the operator's.

## 9. Stage log (CLA, appended as stages land)

### Written and opened 2026-12-04; S0 landed

On worktree `review-tpcc-contention` from `5c7056b69`, documents only:
this order, the census, `raft-marks-2026-12-04.md` §16 and §17, the
category `TXN`, the index and register rows. Nothing built, run or
measured; no suite applies. Review: the census's figures were re-read
against the archive's files and its line references against the tree at
`5c7056b69` before the commit; no `critics-developer` review was run on a
documents-only step. Overhead not measured; measured at the milestone's
close.

### S1 landed 2026-12-06 (workflow mode, runner run 1796540836776)

[implemented] On worktree `wf-txn-aa-001` from `602febcc4`: C1, the bounded
spin before the park, under Q1 (a).

- `base/latch.hpp`: a contended acquisition of a `frame_table`, `window` or
  `lock_partition` latch retries its try with a pause hint (4 a try) until
  its bound, then parks on the mutex as before; every other kind is refused
  a bound (`Latch::SpinAdmitted`). The uncontended path is one `try_lock`
  and no clock read, as before (R5). A spinner counts in `waiters_` and,
  once in, in `handed_`, so the dirty-table walk's hand-over reads it as a
  parked waiter.
- The setting `latch_spin_us` (default `0`, at most 1,000; R1), set in
  `Expeditor::Open` on the store's structure latch, the window latch and
  the 64 partition latches; the free map's and the wait-for graph's
  latches take none. `Open` clamps a `Config` built in code.
- `contention_<kind>_parks` in `SHOW META`, for the three kinds only: the
  waits that parked (R9: a relaxed per-core counter on the contended path).
  H1's "parked share" is `_parks / _waits`.
- Restated (R6): `docs/rules/rules.md` §3 (a bullet for the primitive under
  the table, which has no row for it), `latch.hpp`'s header,
  `docs/spec/client-manual.md`, `manual/server/server.md`. One pause helper
  for both latches (`base/cpu_pause.hpp`).
- Cells: the admitted kinds; a wait the spin outlasts counted with no park
  and the hand-over moved; a wait past the bound parked; the setting
  reaching the three latches and no other at `cores = 2`; the key's
  default, bound and refusal; the `_parks` fields in `SHOW META`.

Review (`critics-developer`): no correctness defect. Applied: the clamp in
`Open` (a code-built `Config` past 4,294 us wrapped the `* 1000`); the
citation `page.md` §8 for the hand-over; the test holder timing its hold
from the contender's arrival (`has_waiters`), so a descheduled contender
cannot miss the hold; an RAII scratch directory; `_parks` printed for the
three kinds only; one `CpuPause`; the comments no longer call every
frame-table hold "nanoseconds" (the dirty walk holds up to about 0.3 ms a
chunk, and a fetch behind it spins the whole bound). Rejected: storing the
setting as nanoseconds in `Config` (the key's unit, as `reclaim_skip_ids`
keeps its own; the clamp is two lines); a debug assert in `SetSpinNs` for
a kind not admitted (the admission cell pins the zero). Not applying: no
on-disk format, record or recovery path touched; concurrency aspect read
by the review (hand-over, ordering, livelock); R6's "the latch's row" is a
bullet because `rules.md` §3 has no row for the primitive - CLA's
proposal, adopted under auto gate (runner run 1796540836776).

Suite: full suite (Debug, `ctest -LE bs-nightly -j4` under `mlock build`)
0 failed of 6,024, 297 s, on the final tree; 3 cells disabled and 2
skipped in their own source, none this change's. C02 A/B not executed
(R2); overhead not measured; measured at the milestone's close.

### S2 landed 2026-12-06 (workflow mode, runner run 1796542095110)

[implemented] On worktree `wf-txn-aa-001` from `5560da58d`: C2, the
first-waiter wake, under Q2 (a), behind `lock_wake` (`every`, the default,
today's wake; `first`; R1).

- `txn/lock_table`: `LockWakePolicy`. Under `kFirst` a release flips, in
  registration order, each waiter the unit could admit - compatible with
  every holder but its own transaction and with every waiter already woken
  whose re-run has not asked yet (`WakeAdmissible`). A woken waiter's
  re-run hands its registration back to `TryAcquire`; refused on the same
  unit it is re-armed in place under the latch that saw the refusing
  holder (`RegisterWake`'s `carried`); every other exit drops it, and a
  drop selects again (R7). A grant of a woken waiter's transaction and a
  woken drain's re-arm end its claim as well. A record whose slot only the
  table holds is erased at the next selection; `WakeHold` gives a parked
  frame's registration back when the frame is destroyed (a closed
  session). Kicks after the latch (`DeferredKicks`).
- The dispatcher carries a flipped slot across the one synchronous re-run
  (`CarryWake`, `PrimedWake`, `NoteCarriedWake`, `SettleCarriedWake`) at
  `AwaitWriteBlock`'s and `AwaitRelationLock`'s parks, on `BorrowChain`'s,
  `BorrowRelationForDdl`'s and `WaitForRowWriter`'s asks.
- **CLA's proposal, adopted under auto gate (runner run 1796542095110)**:
  Q2 (a)'s "the first waiter and those compatible with it" is built as
  "each waiter the unit could admit, in order": a waiter the first one
  conflicts with does not hold back a later one the unit admits, so no
  waiter waits behind one it does not conflict with - a wait the
  wait-for graph could not see (H4). An ask still never queues.
- Restated (R6): `txn.md` §5 (the lock table block), `lock_table.hpp`,
  `manual/server/server.md`.
- Cells (R7): `tests/lock_wake_first_test.cpp` - the default; one of
  three `U` waiters woken; compatible waiters woken past an `X`; grant,
  same-unit refusal, other-unit refusal, an unwoken drop under a holder,
  an abandoned record, `WakeHold` armed and disarmed, `every` unchanged
  twice; the drain's two. `row_wait_wake_rig_test.cpp`: three autocommit
  writers on a held row across two cores under `first`, all proceed, no
  registration left, the value 4. `config_file_test.cpp`: the key.

Review (`critics-developer`): one defect, fixed - [error] under `first` an
online `CREATE INDEX` drain registered in `S` was not admitted while a
writer outside its snapshot held `IX`, and could wait out the net; it now
registers `IS` (only an `X` refuses it) and its re-arm no longer
re-selects. Applied: `TryAcquire` passes the handed-in wake without a
copy. Rejected: one `AskCarrying` helper for the five asks and folding
the re-select into `RegisterWake` (each site differs in its gate and
latch scope; the gain is lines, not a contract); a `CarryOrDrop` helper
(two sites). Residual, unverified, for the close's known gaps: a
page-miss rewrite of an outcome that already carries a wait drops it
without `DropWake` (before this change; under `first` a flipped one is
a claim until the next selection on its unit); `WakeHold`'s destructor
off its reactor kicks by `CurrentCore()`, costing an idle block, never
liveness; `WakeAdmissible` is O(n^2) in waiters under the latch.

Suite: [experiment] with `first` forced as the default (a temporary edit,
reverted), 6 failed of 6,038, each a cell pinning `every` (every waiter
woken, or the default); no cell stalled a net's length - run before the
drain fix. [verified] Final tree (default `every`), full suite (Debug,
`ctest -LE bs-nightly -j4` under `mlock build`) 0 failed of 6,039, 297 s;
3 cells disabled and 2 skipped in their own source, none this change's.
C02 A/B not executed (R2); overhead not measured; measured at the
milestone's close.

### S3 withdrawn; S4 landed 2026-12-06 (workflow mode, runner run 1796544601730)

[discarded] S3 lands nothing: withdrawn to TXN-AA-002 (its Q6 (a), the
status header), no stage line of its own.

[hypothesis] On worktree `wf-txn-aa-001` from `21f6cfdc5`, documents only:
`txn-aa-001-s4-the-hold.md`, C4 on paper.

- Q4 (b): FS's cell is C02, by the archive's harness - **CLA's proposal,
  adopted under auto gate (runner run 1796544601730)**; FS is not opened
  and its order is not edited.
- The driver's change, written for the archive's owner (§7: the driver is
  the archive's): Payment's hot row last - customer, history, the
  customer's read, then `d_ytd`, then `w_ytd` - in every form and engine
  alike, the history row's names passed in as a parameter (no statement
  writes them; a carrying `SELECT` without `FOR UPDATE` is refused by
  GB-R1). The one condition: both orders never run side by side (a
  deadlock cycle). A second arm: NewOrder's stock `UPDATE`s before the
  district bump (10 of 23 statements off the district's hold at 10 lines).
- The arms are read against the default order at C02 by the measurement
  host; S2's C02 A/B is read with the default order.

Review: the S4 file's citations re-read against the archive at `3f6307c`
and the tree at `21f6cfdc5` (two line ranges corrected); no
`critics-developer` review on a documents-only step, as S0. No build input
changed; no suite applies. C02 A/B not executed (R2); overhead not
measured; measured at the milestone's close.

### S5 landed 2026-12-06, the close (workflow mode, runner run 1796544808740)

[verified] On worktree `wf-txn-aa-001` from `3c0f2d8a8`, documents only.

- **Built and switched off**: `latch_spin_us` (S1, default `0`) and
  `lock_wake` (S2, default `every`). `rules.md` §3, `txn.md` §5,
  `manual/server/server.md` and `client-manual.md` already state both
  (re-read at `3c0f2d8a8`); no CLAUDE.md row moves (nothing is enforcing
  by default). No default moved; Q5 stays the operator's.
- **Asked of the measurement host**: §8a - M1 and M2 (H1 to H4; H5
  withdrawn to TXN-AA-002), M3 (S4's driver arms against the default
  order), M4 (the overhead A/B, `602febcc4` against the closing commit).
- **Known gaps**: KG-528 (both switches unread at C02), KG-529 (a page
  wait's re-run drops a lock wait's registration without `DropWake`),
  KG-530 (`WakeHold`'s kick off its reactor), KG-531 (`WakeAdmissible`'s
  quadratic selection), each verified at `3c0f2d8a8` by reading. The
  register's rows for KG-525 to KG-527, entered without them by earlier
  orders, are added beside them.
- **The close is narrow**: no hypothesis is read and the overhead is not
  measured (R2) - CLA's proposal, adopted under auto gate (runner run
  1796544808740).

Review (`critics-developer`): two factual errors in KG-529, fixed - the
outcome rewrite at `command_dispatcher.cpp:1627-1632` drops no wait (the
`write_block` and the relation `lock_wait_` are installed after it); the
slot is let go where the page wait's re-run replaces the outcome
(`:852`, `:906`, `:938`), for either wait; and under `every` a release
flips and never erases, so an orphaned record lasts until its own
transaction's grant on the unit. KG-531's line range corrected. Applied
besides: the register rows for KG-525 to KG-527; KG-531's count including
the holders; the view named for `lock_fault_nets`; a repeated run id cut.
None rejected.

Suite: full suite (Debug, `ctest -LE bs-nightly -j4` under `mlock build`)
0 failed of 6,039, 295.8 s, on `3c0f2d8a8`'s build inputs (this stage
changes none); 3 cells disabled and 2 skipped in their own source, none
this order's. **C02 A/B not executed (R2); the overhead not measured**:
the milestone closes unmeasured, as §8a records.
