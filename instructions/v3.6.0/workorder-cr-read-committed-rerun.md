# Work order CR - a `READ COMMITTED` write that lost to a decided newer version is run again, not refused

Status: **CLOSED NARROW 2026-11-30** (CR-S3, below): the residue EN left is
built - the claim-first re-run waits for the ceiling, in autocommit and in an
explicit transaction, with `DELETE` and `ON CONFLICT DO UPDATE` cells - and
the sim cell, the deadlock cell, CQ-S0 M1's re-measure and a bench price
for the wait are not (`known-gaps.md` KG-472). Re-scoped at CR-S0 to what EN
left (§4a, CR-Q0). Opened 2026-11-30 on worktree `wf-cr` from `f82cbb11d`
(`v3.5.3-72-gf82cbb11d`) in workflow mode under auto gate (runner run
1796061739218). Written 2026-11-12 on
`worktree-cr-read-committed-rerun` from `ce5347e6` (`v3.4.8-2-gce5347e6`)
on the operator's word of 2026-11-12 (`instructions/v3.4.0/raft-marks-2026-11-12.md` §1):
option (c) of the pending question A1 is chosen, and *"write the work
order only"*. §1 and §2 are the order as written and read the tree at
`ce5347e6`; **EN (closed 2026-11-28) built most of §2 since**, and §4a and
§7's CR-S0 entry read the tree at `f82cbb11d` and supersede them where
they differ.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with the results file; `[design]` CLA's,
unbuilt and unmeasured.

Related: `docs/spec/txn.md` §5 (the rule CR changes);
`manual/client/client.md` §4, §5;
`instructions/v3.4.0/workorder-cq-column-reservation.md` §3 (A1), §8;
`bench/v3.4.7/results-cq-s0-premise-v3.4.7-13-g92449e65.md`;
`bench/v3.4.7/results-cp-s0-premise-v3.4.7-1-gcc54a296.md` (M4);
`instructions/v3.0.0/workorder-ba-parallelism.md` (BA-S14, the structural
re-run CR's is modelled on).
The pending entry this order replaces,
`docs/pending/read-committed-rerun-on-decided-newer.md`, is deleted by the
commit that adds this file, as `docs/pending/README.md` rules;
`git show ce5347e6:docs/pending/read-committed-rerun-on-decided-newer.md`
retrieves it.

## 0. What CR is

`[operator]` Under `READ COMMITTED`, a write statement that is refused
because the row's newest version was written by a transaction that is
**decided** and that the statement's view cannot see is, where it has
written nothing, **run again under a fresh view** instead of answered
`TXN_CONFLICT` - in autocommit, and inside an explicit `READ COMMITTED`
transaction (A1's option (c)).

`[design]` In autocommit it changes no result a client could not already
get by retrying: it moves the retry into the engine and saves the round
trip. Inside an explicit transaction it does what a client cannot - a
client cannot retry one statement of a failed transaction - and keeps the
statements before it. It is a contract change in `txn.md` §5, which today says "KDS
aborts retryably rather than re-reading ... a deliberate simplification -
there is no re-read loop" (`docs/spec/txn.md:772-776`).

`REPEATABLE READ` is outside CR: there the refusal is first-updater-wins
and is the level's contract.

## 1. The tree as read

### 1.1 What is measured `[measured]`

| measurement | shape | refused |
|---|---|---|
| CP-S0 M4, `v3.4.7-1-gcc54a296`, `cores = 4`, `relaxed` | 8 sessions, autocommit, an absolute `SET` on one row | `2,519` of `32,000` statements (`7.9 %`), all `TXN_CONFLICT` |
| CQ-S0 M1, `v3.4.7-13-g92449e65`, `cores = 4`, `group` | 8 sessions, an explicit transaction debiting one row | `1.4-12.8 %` of attempts across the hot arms, every one decided-newer, each failing its transaction; `1.4 %` with the debit first, `2.5 %` with it last, `3.3 %` with it sent with `COMMIT`, at eight following statements |
| CQ-S0 M2, the same commit, `strict` | the same | `0-0.4 %` |

No deadlock and no fault-net refusal stands behind any of them. **Not
measured**: which part of these refusals is §1.2's window and which its
marker case; what a re-run costs in latency under sustained contention on
one row.

### 1.2 What the tree does `[source-read]` at `ce5347e6`

- **The verdict.** A writer whose view cannot see the row's current
  writer is refused `TxnConflict`, whether that writer is in flight or
  committed after the view (`src/txn/manager.cpp:188-207`). Under `READ
  COMMITTED` every statement mints a fresh view
  (`src/txn/manager.cpp:168-186`), so the refusal's window is from that
  mint to the statement's write.
- **An in-flight writer is waited for; a decided one is refused.** The
  dispatcher's `CheckWriteConflictBlocking` records the holder a refused
  statement waits for (`src/server/command_dispatcher.cpp:11660-11709`),
  and `NoteBlockingWriter` records only a holder in flight, or one
  decided and not yet released
  (`include/kds/server/command_dispatcher.hpp:819-864`). A statement
  refused with no holder recorded is answered; inside an explicit
  transaction `EndWrite` fails the transaction (`session.Poison()`,
  `src/server/command_dispatcher.cpp:11761-11782`), **inside
  `DispatchAndStage`, before either entry point's re-run loop sees the
  outcome**, and in autocommit the attempt's transaction is aborted.
  The verdict has two callers, `UPDATE`'s row path (`:10194`) and
  `DELETE`'s (`:12829`); an `INSERT`'s and a unique index's checks read
  latest state and are not this verdict.
- **Not recording a holder does not mean the writer is decided.**
  `NoteBlockingWriter` also records nothing where the path cannot park
  (every synchronous `Dispatch`), where a lock wait is already recorded,
  where there is no lock table and the waiter has a trail, and for a
  `REPEATABLE READ` waiter whose re-run is futile
  (`src/server/command_dispatcher.cpp:11166-11197`).
- **The row's `U` is asked before the conflict is decided**, on the
  per-row path (`src/server/command_dispatcher.cpp:10176-10194`). `[design]`
  So a statement refused decided-newer inside an explicit transaction
  already holds that row's `U` - `DELETE` its `X` (`:12825-12828`), a
  declared key window its window before it walks (`:10056-10071`) - and
  `EndWrite` releases nothing of an explicit transaction's on a failed
  statement. **On the same row, with a lock table, a re-run there can
  lose again only to the marker case below**, not to a third writer. Two
  limits: a dispatcher with no lock table borrows nothing, and a
  predicate that is not a key can qualify, under the fresh view, a row
  whose unit the first attempt never asked. In autocommit the refused
  attempt's transaction ends (`AbortOwnedScope`) and the unit is
  released.
- **The marker case.** A view's ceiling is the published maximum capped
  by every open commit's marker, and a marker can cap commits that are
  already acknowledged, the committing session's own next statement
  included (`include/kds/txn/instance_visibility.hpp:62-105`). `[design]`
  So a fresh view minted at once can still be below the commit the
  statement lost to, while a third commit is open; a re-run that does not
  wait for the ceiling to pass that commit is refused again on the same
  ground.
- **Two re-runs exist.** A statement that waited on a holder having
  written nothing is run again whole at its decide - one that wrote rows
  parks mid-walk and resumes under its first view and trail mark
  (`:10700-10716`), and if its holder committed that resume is refused
  decided-newer by construction, a source of this refusal CR does not
  rescue (CR-R1) - and a statement refused by a stale descent that
  wrote nothing is run again after a yield, inside a deadline of
  `lock_wait_fault_net_ms` taken at the first refusal
  (`StructuralRerunDue`, `src/server/command_dispatcher.cpp:934-954`, the
  loops at `:822` and `:1229`). It refuses to re-run once a row has left
  the result sink, and rewinds the sink otherwise. Whether a statement
  wrote anything is `statement_trail_mark_`
  (`include/kds/server/command_dispatcher.hpp:2729-2741`); a statement
  that wrote rows is not re-runnable, there being no savepoints.

## 2. The mechanism `[design]`

One note, one test in `EndWrite`, the existing loops. Steps 3 and 4 are
written as CR-Q3 (a) and CR-Q4 (b) would have them; the marks decide.

1. **The note.** Where the conflict verdict is raised, the statement asks
   the instance directly whether the row's writer is in flight; where it
   is not and has a commit LSN, the statement notes "decided newer" with
   that LSN, as a stale descent notes a structural refusal. A writer
   with no commit LSN is not noted, and under `REPEATABLE READ` nothing
   is. The note is never inferred from a holder not having been recorded
   (§1.2).
2. **The test is `EndWrite`'s**, as BA-S14's is, because that is where an
   explicit transaction is failed: a refusal whose note is set, at
   `READ COMMITTED`, with the trail at the statement's mark, on a path
   that re-runs, **withholds the poison**; any other refusal clears the
   note. The test reads the note and never the status code, which the
   write paths hand `EndWrite` as an `InvalidArgument` built from the
   reply. A trail at its mark implies no assertion reservation, both
   write sites asking the registry after the conflict check - for CR-S0
   to confirm.
3. **The admission**, beside `StructuralRerunDue` in both entry points:
   the withheld refusal, no row left the sink (`Streamed()`), the
   deadline not passed. The sink is rewound. **Whatever ends the re-runs
   owes the poison back**, as `out->poison_withheld` does today.
4. **The fresh view.** In autocommit the re-run is a fresh statement
   under a fresh transaction, as the wait's re-run is. Inside an explicit
   transaction the statement is run again from `StartStatement`, and
   what the refused attempt borrowed stays the transaction's. Before the
   mint the re-run waits until the snapshot ceiling covers the noted
   commit LSN, or gives up at the deadline. **This wait is taken holding
   units** - the row's `U`, the relation's `IX`, a foreign key's `S` -
   where the wait it is modelled on, a session's own acknowledged commit
   (`src/server/command_dispatcher.cpp:761-775`), is premised on holding
   nothing and has no deadline; it is outside the wait-for graph, and it
   is sound only because a marker lifts without asking any lock. On the
   synchronous path the same wait is a yield loop (`:1204-1216`).
5. **Giving up.** Past the deadline the refusal is answered as today:
   `TXN_CONFLICT`, `retryable = 1`, and inside an explicit transaction
   the transaction failed. A client's retry loop stays owed.

## 3. Rules

- **CR-R1. A statement that wrote anything is never run again**
  `[quiet-wrong]`: a row, an index entry, a spill, an assertion
  reservation, a row sent. A multi-row statement refused at its second
  row is answered as today.
- **CR-R2. `REPEATABLE READ` is untouched**, and a test pins that its
  refusal is still answered.
- **CR-R3. The re-run is bounded** by the deadline (CR-Q3) and answers
  the same refusal past it. No statement spins.
- **CR-R4. A re-run inside an explicit transaction leaves the
  transaction as it would be had the statement been sent once, after the
  writer it lost to was visible** - except that the units the refused
  attempt borrowed stay held, a `U` on a row the re-run no longer
  qualifies among them, each counting against `max_locks_per_txn`.
- **CR-R4a. The poison is withheld in `EndWrite` and owed back** by
  whatever ends the re-runs `[quiet-wrong]`: a withheld poison nobody
  returns leaves a failed statement's transaction committable.
- **CR-R4b. The ceiling wait is bounded by the deadline and asks no
  lock**; it is the one wait CR adds that the deadlock detector does not
  see, and a test holds a marker open across it.
- **CR-R5. Off the refusal's path the cost is nil**: a statement never
  refused executes no new instruction but the admission's test at an
  outcome that is already a refusal. Measured at the close.
- **CR-R6. No new keyword or format.** Whether a setting is added is
  CR-Q3's and CR-Q6's.
- **CR-R7. The spec moves with the code**: `txn.md` §5's paragraph and
  verdict table (`:772-776`) and its "none of them is a re-read loop"
  (`:836`), `manual/client/client.md` §4's "retry the whole transaction"
  for this refusal and §5's retry figures' wording, in the stage that
  lands the behaviour, not before.
- The standing rules: each stage reviewed, the full suite per stage, the
  overhead measured once at the close in `build-release`, a stage's
  measurement inside 20 minutes under a 60 s watchdog, nothing pushed or
  merged without the operator's word.

## 4. Items for the operator (CR-Q), CLA's proposals

None is assumed; each waits for a mark.

| | item | options | CLA proposes |
|---|---|---|---|
| CR-Q1 | Does CR-S0 gate the build? | (a) S0 is a premise check with a bar: if the re-run cannot get past the marker case inside the deadline for most refusals, or a client-side emulation shows the statement's p99 under sustained contention worse than refusing, CR stops and returns to the operator. (b) (c) is built whatever S0 shows; S0 only sizes it | (a) |
| CR-Q2 | One stage or two | (a) autocommit first (CR-S1), the explicit transaction second (CR-S2), each landing whole. (b) one stage | (a) |
| CR-Q3 | The bound | (a) the deadline alone, `lock_wait_fault_net_ms` from the first refusal, shared with the structural re-run and the waits. (b) a round count as well | (a): no second name for a quantity a setting expresses |
| CR-Q4 | The marker case | (a) decided after CR-S0 measures its share: wait for the ceiling if it is material, a yield and re-run if it is not. (b) wait for the ceiling whatever its share. (c) yield and re-run only | (a) |
| CR-Q5 | Which statements | (a) every write whose refusal is this verdict and that wrote nothing - `UPDATE`, `DELETE`, `ON CONFLICT DO UPDATE`'s update arm, as CR-S0's census lists them, each with a test. (b) single-row `UPDATE` by tuple key only | (a) |
| CR-Q6 | An off-switch | (a) none. (b) a boot key | (a) |
| CR-Q7 | What is reported | (a) one tally beside `structural_reruns` in the contention counters, and the wait under an existing wait event. (b) nothing new | (a) |
| CR-Q8 | S0's instrument | (a) S0 may carry a diagnostic counter on the work branch, never landed, that classes each decided-newer refusal as window or marker. (b) no engine code at S0; the share is inferred from the durability rungs | (a) |

## 4a. Marks (2026-11-30)

Every mark below is **CLA's proposal, adopted under auto gate (runner run
1796061739218)**, and none is the operator's word; each is reversible by
it. CR-Q0 is new: the order was written before EN, and EN's re-run is
the tree CR now opens on (CR-S0, §7).

| | item | adopted | basis |
|---|---|---|---|
| CR-Q0 | CR against EN's claim-first re-run (`txn.md` §5, `instructions/v3.5.0/workorder-en-two-core-cells.md` §2.2) | **(a) CR builds the residue EN leaves**, read at CR-S0: the marker case, the tally, the tests CR-Q5 owes, the manual. (b) CR as written, EN's re-run replaced. (c) CR closed on paper as done by EN | EN built §2's note (`blocked_claim_first_`), its admission (the claim-first arm of `AwaitWriteBlock`), its explicit-transaction arm (the poison withheld, the re-run at the first loss), its bound (the fault net) and CR-R2; (b) would redo measured work, (c) would leave a refusal standing that a wait removes |
| CR-Q1 | S0 a gate | (a), as proposed; **read at S0 from EN's close for autocommit**: a re-run at the first loss convoyed a hot row (`bench/v3.5.1/results-en-close-v3.5.1-99-g02acbe1f2.md`, EN's remedy), so CR does not move `kClaimFirstAfterLosses`; nothing in the residue crosses the bar | §7, CR-S0 |
| CR-Q2 | stages | (a), as proposed: CR-S1 the marker wait with the autocommit cells, CR-S2 the explicit-transaction cells, the census's statements and the manual | one code path serves both arms; the stages split the cells |
| CR-Q3 | bound | (a), the statement's fault net, as EN's re-run already takes | no second name for a setting's quantity |
| CR-Q4 | marker case | **(b) wait for the ceiling whatever its share** - departing from the order's proposed (a) | a re-run minted below the lost commit's LSN is refused again wherever it selects the row again: the verdict is a function of the head's writer and the view alone (`CheckWriteConflict`, `src/txn/manager.cpp:197-216`), and the claim keeps the head's writer from moving - held from the first attempt in an explicit transaction, taken before the mint in autocommit, where a writer between the abort and the pre-claim commits above the lost commit and is as invisible. The one exception is a re-run that no longer selects the row (head and snapshot version both failing the `WHERE`, or a re-evaluated `NOW()` or subquery), which the wait delays by at most one marker's lift without changing its answer. So the alternative to the wait is a refusal, not a cheaper retry; the share decides how often the wait is taken, not whether it pays. (a)'s measurement is therefore not run |
| CR-Q5 | statements | (a), as proposed; S0's census: `UPDATE`, `DELETE`, `ON CONFLICT DO UPDATE`'s arm and `SELECT ... FOR UPDATE` all reach the one arm through `WriteWalk::Claim` | §7 |
| CR-Q6 | off-switch | (a) none, as proposed | |
| CR-Q7 | reporting | (a), as proposed: `claim_first_reruns` becomes a contention tally beside `structural_reruns` (the dispatcher's own counter folded into it, one name), the wait under `commit_ceiling_wait` with `ceiling_waits` | |
| CR-Q8 | S0 instrument | moot: CR-Q4 (b) needs no share | |

## 5. Stages

As CR-Q2 (a) proposes; under (b) CR-S1 and CR-S2 are one stage.

| stage | what | ends in |
|---|---|---|
| **CR-S0** | The contract read and the census: every site that raises the verdict, every write path's order of borrow and check, what a refused attempt holds and has written at each, the mid-walk park's resume, the synchronous path, a dispatcher with no lock table, what `NOW()` and a scalar subquery do on a second run. The premise measured in M4's and CQ-S0 M1's shapes: the refusals classed window or marker (CR-Q8), and the rounds and latency of an immediate client retry as the re-run's upper bound. No behaviour change | a results file under `bench/v3.4.8/`, the census in §7, CR-Q1's bar read |
| **CR-S1** | The note, the admission, the marker wait as CR-Q4 is marked, in **autocommit**. Tests: the re-run commits; `REPEATABLE READ` still refused; a statement that wrote is still refused; the deadline; a row sent; a sim cell | `txn.md` §5 and the manual for autocommit; M4 re-measured |
| **CR-S2** | The same inside an explicit `READ COMMITTED` transaction: the transaction not failed, the statement run again from `StartStatement`. Tests as S1's, and the transaction's earlier writes intact, `COMMIT` after a re-run durable, a deadlock through a re-run refused by the detector | `txn.md` §5 and the manual whole; CQ-S0 M1 re-measured, debit first and last |
| **CR-S3** | The close: the overhead A/B over the whole change, the known gaps, the report | the operator's word on landing |

## 6. What CR does not do

- No change to what a view sees, nor to the verdict function, which
  stays a pure function of the row's writer and the view.
- No column reservation: CQ closed narrow and stays closed.
- No change to the wait for an in-flight writer, the deadlock detector or
  the fault net.
- No client-visible guarantee that a conflict is never returned.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-11-12

On `worktree-cr-read-committed-rerun` from `ce5347e6`, on the operator's
word. No stage is opened and no code is written.

**The review** (`critics-developer`, 2026-11-12). It confirmed §1.1's
figures and §1.2's line ranges and readings. Applied:

- **§2's test moved into `EndWrite`.** The draft put the admission beside
  `StructuralRerunDue`, which runs after `EndWrite` has already failed
  an explicit transaction; the poison is now withheld there and owed
  back (CR-R4a).
- The note asks in-flight directly and carries the commit LSN: "no
  holder recorded" was read as "decided", which four other cases also
  produce (§1.2).
- "A re-run can lose again only to the marker" narrowed to the same row
  with a lock table; the mid-walk park's resume named as a source CR
  does not rescue.
- The ceiling wait stated as a wait taken holding units, outside the
  wait-for graph (CR-R4b).
- Proposals written as decided - the deadline, the two stages, no
  setting, the ceiling wait - marked as the item's proposal, here and in
  the index row; §0's and CR-R4's wording for an explicit transaction;
  CR-R7's list; the cuts in §6; a dated pointer in CQ's order, which
  cited the deleted entry.

**Rejected**: nothing.

### CR-S0 - the census, on `wf-cr` at `f82cbb11d` (2026-11-30)

`[source-read]` at `f82cbb11d` (`v3.5.3-72-gf82cbb11d`) unless tagged.
No behaviour change; no measurement run (CR-Q4 (b), CR-Q8 moot).

**What EN built of §2.** EN-S2 and EN-S4 (`instructions/v3.5.0/workorder-en-two-core-cells.md`
§2.2, §7; `txn.md` §5's verdict paragraph) are §2's steps 1 to 3 and 5:

- *The note* is `CheckWriteConflictBlocking`'s claim-first arm
  (`src/server/command_dispatcher.cpp:16922-16939`): a refused verdict with
  the row's claim granted (`blocker` 0), a lock table, a parking path with
  a clock, the trail at the statement's mark, the statement's one re-run
  not spent (`Session::claim_first_spent`), `READ COMMITTED`, and the writer
  not in flight (`IsInFlight`, asked directly). It records the writer as
  the blocker and the unit as `blocked_claim_first_`.
- *The test in `EndWrite`*: a recorded blocker withholds the poison
  (`:17067`), as for any wait; a statement that wrote is never noted, so
  CR-R1 holds by the trail-mark condition.
- *The admission* is `AwaitWriteBlock`'s claim-first branch (`:490-521`):
  bounded by the statement's fault net (CR-Q3 (a)), re-running through
  `DispatchAndStage`; `BeginWrite` takes the unit before it mints the view
  (`:16326-16345`).
- *Giving up*: past the net the refusal is answered `TXN_CONFLICT`
  retryable, an explicit transaction failed (`RefuseParkedWrite`).
- **Where EN differs from §2**: in autocommit a session's first
  `kClaimFirstAfterLosses` (4) such losses in a row are still refused
  (`:16930`), because a re-run at the first loss turned a hot row into a
  lock-table convoy (EN's close, `bench/v3.5.1/results-en-close-v3.5.1-99-g02acbe1f2.md`);
  inside an explicit transaction the re-run is at the first loss. And it
  is one re-run that claimed first, not a loop: a second committed-after-view
  refusal of the statement is the answer.

**The residue CR builds (CR-Q0 (a)).**

1. **The marker case is not handled.** The claim-first re-run calls
   `DispatchAndStage` at once (`:519`); its mint (`MintReadView`, the
   ceiling as it stands, `src/txn/manager.cpp:95`) takes no ceiling wait,
   in `BeginWrite`'s pre-claim arm or at `EnsureStatementBoundary`. The one
   ceiling wait at a statement's head covers the session's *own*
   acknowledged commit (`:1122-1135`, BA-R1c), not the commit the
   statement lost to. So while a third commit's marker caps the ceiling
   below the lost commit, the re-run's view cannot see it, the walk is
   refused on the same row again, its one re-run spent (`:16926`; and
   `NoteBlockingWriter` records no decided writer with no wake, `:16408`),
   and the refusal is answered - in an explicit transaction, failing it
   (`:17067`). `txn.md` §5's "so the view sees the newest committed
   version" is therefore false under an open marker today. The
   foreign-key check's re-run already waits on the ceiling in the same
   situation: it sets `ceiling_lsn` on its wake (`:6738-6752`, the one
   setter), and `AwaitWriteBlock` waits on it (`:532-588`) - a branch the
   claim-first branch `continue`s past. `[design]` Fix: the note carries
   the lost commit's LSN (`visibility().LookupCommit`), and the claim-first
   branch waits under `kCommitCeilingWait` until the ceiling covers it, or
   the net, before re-running. Inside an explicit transaction the wait
   holds the refused attempt's units; in autocommit it holds nothing, the
   attempt's scope already aborted (`EndWrite`, `AbortOwnedScope`). Either
   way it is outside the wait-for graph (CR-R4b) and waits on no lock.
2. **CR-Q5's statements, each tested.** `UPDATE` (`UpdateParsed`,
   `:14791`), `DELETE` (`DeleteInner`, `:19025`), `ON CONFLICT DO UPDATE`'s
   update arm (through `UpdateParsed`, `:9196`) and `SELECT ... FOR UPDATE`
   (`RunLockingRead`, `:15554`) all reach the arm through `WriteWalk::Claim`
   (`:14053`), its one caller. `tests/claim_first_rerun_rig_test.cpp`
   covers `UPDATE` and the locking read; **`DELETE` and `ON CONFLICT DO
   UPDATE` have no cell**. The locking read's own re-check (`:15663`)
   reads after the claim, is a `Corruption` refusal, and is not the verdict.
3. **CR-Q7's tally**: the count is a dispatcher member (`claim_first_reruns_`)
   read by tests only; no wire surface carries it.
4. **CR-R7's documents**: `txn.md` §5 already states EN's re-run; the
   marker wait is added there, and item 1's sentence made true.
   `manual/client/client.md` §4 states EN's autocommit re-run (`:117-121`)
   but not the explicit transaction's at the first loss, and still says
   "always" retry the whole transaction (`:123`), which is now owed only
   past the net, below the autocommit threshold, or once the statement's
   one re-run is spent.

**The paths that cannot re-run**, as §1.2 lists them and unchanged since:
the synchronous `Dispatch` (`:1694`, no `may_park_`), a dispatcher with no
lock table (no claim to take first), `REPEATABLE READ` (CR-R2; pinned by
`RepeatableReadKeepsItsRefusal`), a statement that wrote (CR-R1; the trail
mark), the mid-walk park's resume (refused under its first view, as §1.2
says). **`NOW()` and a scalar subquery on a second run**: the re-run is a
fresh `DispatchAndStage`, so it evaluates both again under its new view -
the same as a client's retry, and what a statement sent once after the
writer was visible would answer (CR-R4).

**CR-Q1's bar**, read: the autocommit half was measured by EN and failed
(a convoy), so CR keeps EN's threshold; the residue adds a wait only where
the alternative is a near-sure refusal (§4a, CR-Q4). `[design]`, not
measured: the wait is bounded by the longest commit in flight when the
lost commit published - one `strict` sync, possibly queued behind
another (`include/kds/txn/instance_visibility.hpp`'s BA-R1c note) - which
the argument takes to fit inside the 1 s net. CR proceeds on that
argument; CR-S1's marker cell is its check.

**Suite**: S0 changes documents only; the full suite (`ctest -LE
bs-nightly`, Debug, `-j4`) ran at its base `f82cbb11d`: **5592 of 5592
passed**, 3 min 15 s.

**The review** (`critics-developer`, 2026-11-30). It confirmed the central
claim against every place a ceiling wait could sit (`BeginWrite`'s mint,
`EnsureStatementBoundary`, the statement head's BA-R1c wait, the second
refusal's `NoteBlockingWriter`) and the census of the four statements.
Applied by the reviewer in this file: CR-Q4 (b)'s basis narrowed to "refused
again wherever it selects the row again", the row that stops qualifying
named; the wait holds units only inside an explicit transaction (autocommit
has aborted its attempt); three citations corrected and the two ceiling
mechanisms named as one; CR-Q1's reading tagged `[design]` with its bound;
the manual item narrowed to what `client.md` §4 lacks. **Rejected**: a
`known-gaps.md` entry for `txn.md` §5's "the view sees the newest committed
version", false under an open marker - CR-S1, the next commit on this
branch, makes it true and states the wait in §5, so an entry would be
added and struck in two consecutive commits.

### CR-S1 - the ceiling wait before the claim-first re-run, on `wf-cr` from `64c9c37b1` (2026-11-30)

**Built.** `CheckWriteConflictBlocking`'s claim-first arm records the lost
writer's commit LSN (`ClaimFirstNote`, from `visibility().LookupCommit`);
the outcome carries it as `WriteBlock::ceiling_lsn`; `AwaitWriteBlock`'s
claim-first branch waits under `commit_ceiling_wait` (counted in by
`CeilingWait` before its first read) until the ceiling covers it or the
statement's net passes, then re-runs or answers. The dispatcher's
`claim_first_reruns_` became `Tally::kClaimFirstReruns`
(`contention_claim_first_reruns`, one name). `txn.md` §5,
`client-manual.md` and `manual/client/client.md` §4 state the wait.

**Hypothesis and falsifier** (`[measured]`, `build/tests/kds_tests
--gtest_filter='ClaimFirst*'`): with the wait disabled (`false &&` on its
condition) `AMarkerOverTheLostCommitIsWaitedOutNotRefused` fails, refused
`TXN_CONFLICT ... row id=1 was written by transaction 4098`; with it, it
passes in 235 ms and `AMarkerThatOutlivesTheNetIsTheRefusal` is refused at
the 1 s net. The cells hold a marker (`InstanceVisibility::PendingCommit`)
on core 1's slot across the winner's commit; their fixture shortens the
rig's idle block to 10 ms, since the test thread that lifts the marker is
the one turning core 0.

**Cut**: the sim cell (the marker case is forced deterministically by the
rig cells; a sim schedule reaching it was not built) and M4's re-measure,
taken into CR-S3's close measurement.

**Suite**: full (`ctest -LE bs-nightly`, Debug, `-j4`) on this stage's
build inputs: **5594 of 5594 passed** (5597 listed, 3 disabled), 3 min 15 s.

**The review** (`critics-developer`): no correctness defect - the wait
cannot spin (each `continue` follows "covered" or "deadline"), a
claim-first block's `ceiling_lsn` is read by no other branch, a reclaimed
window entry is a covered commit, and an explicit transaction's units held
across the wait close no cycle (a marker waits on no lock). Applied here:
`client-manual.md` says the wait is counted *among* `ceiling_waits`.
Moved to CR-S2, as build inputs after this suite: the same correction in
`contention.hpp`'s comment; the net's refusal naming the ceiling where the
wait ended uncovered; the deadline cell asserting `ceiling_waits` moved.
**Rejected**: merging the two ceiling waits in `AwaitWriteBlock` - the
reviewer's own reading: a helper costs what it saves and would pull the
re-run into the lock wait's edge and `sys.lock_waits` bookkeeping.

### CR-S2 - inside an explicit transaction, and the census's statements, on `wf-cr` from `27ac51e48` (2026-11-30)

**Built.** No new mechanism: CR-S1's wait serves both arms. Cells
(`tests/claim_first_rerun_rig_test.cpp`): an explicit `READ COMMITTED`
transaction with an earlier write, its statement held by a marker and
waited out - not failed, its earlier write intact, `COMMIT` answered
(CR-R4); the same past the net - answered and the transaction failed
(CR-R3, CR-R4a); a `DELETE` whose predicate only the winner's version
meets, and `INSERT ... ON CONFLICT DO UPDATE`'s update arm, each run
again on the newest version (CR-Q5). At the net a wait that ended with the
ceiling uncovered now leaves the claim-first branch for the ceiling arm's
refusal, which names a slow or stuck sync (CR-S1's review item).
`manual/client/client.md` §4 states the explicit transaction's re-run and
what is still answered; §5's CQ-S0 figures are marked as predating it.

**Cut**: "a deadlock through a re-run refused by the detector" - the
ceiling wait asks no lock and draws no edge, so a deadlock through it is
the detector's existing path for the walk's own claim, which CR does not
change (`[design]`, no cell); CQ-S0 M1's re-measure, not run (the close
measures the hot-row cells only).

**Suite**: full, Debug, `-j4`, on this stage's build inputs: **5598 of
5598 passed**, 3 min 8 s (run twice more before the review's fixes, both
green).

**The review** (`critics-developer`): no correctness defect; the new
refusal branch replaces only the attempt's own `TxnConflict`. Applied: the
manual's "the statement's earlier writes stand" (false by CR-R1) and
"a second loss" (a refused pre-claim gives the re-run back) corrected by
the reviewer; the duplicated refusal text cut by leaving for the shared
ceiling arm; the explicit cells assert the tallies and the refusal text;
the "durable" comment and a no-op line cut. **Rejected**: the reviewer's
`DELETE` shape (the winner moving `v` out of the predicate) - under F4 a
row whose newest version fails the `WHERE` at `READ COMMITTED` is skipped,
not refused, so it would never reach the re-run; the cell uses a predicate
only the newest version meets instead. Deleting the pre-existing duplicate
cell `AnExplicitReadCommittedLoserIsRunAgainInItsTransaction` - EN's, out
of this stage's change.

### CR-S3 - the close, on `wf-cr` at `258b7c606` (2026-11-30)

**The overhead A/B** (`ck-tester`, `build-release`,
`bench/v3.5.3/results-cr-close-v3.5.3-75-g258b7c606.md`): NEW `258b7c606`
(`v3.5.3-75-g258b7c606`) against OLD `f82cbb11d` (`v3.5.3-72-gf82cbb11d`),
interleaved, server pinned to CPUs 0-7, 10 rounds a cell, 180 runs all
verified. **Nothing is slower outside the spread.** The uncontended point
`UPDATE` (three sizes): server CPU per statement 0.994 to 1.019 of OLD
against a 2-6 % spread - CR-R5 met at that resolution. Hot row at 2, 4 and
8 cores `relaxed`, 4 cores `group`, 4 and 8 cores `strict`: -5.0 % to
+12.1 % on the rate against 21-79 % spreads, so a small cost on a hot row
would not show. **CR's wait fired in none of the 90 NEW runs**
(`contention_ceiling_waits` 0), so its cost is unmeasured, not nil; the
rig cells are its only evidence (KG-472). `tools/en_close.py` gained the
two `strict` cells. About 18 minutes, builds included; cut: the select,
insert and four-core update cells, the scenario drivers, PostgreSQL.

**Narrow, and why**: the sim cell and the deadlock cell (CR-S1, CR-S2
records), CQ-S0 M1's re-measure, and a measured price for the wait.

**Marks**: every decision CR took was CLA's proposal adopted under auto
gate (runner run 1796061739218), §4a; none is the operator's word.

**The close review** (`critics-developer`): seven errors fixed by the
reviewer - KG-472's row added to `instructions/v3.5.0/known-gaps-coverage.md` §4; the four cuts
named alike in the order, KG-472 and the index row; KG-472's "90 runs"
split (60 on a hot row); `CLAUDE.md`'s sentence bounded by the fault net
and per statement; the results file's spread floor (21 %, not 18 %), its
run count (90) and its `strict` cut line. Applied after: `txn.md` §5 scoped
the four-in-a-row threshold to autocommit and stated the explicit arm's
first-loss re-run, which EN's code already did (the spec had said
"its session's first 4" for both); the status line's double "Opened".
Rejected: none. Documents and `tools/en_close.py` only; no build input since
CR-S2's suite (5598/5598 at `258b7c606`'s inputs).
