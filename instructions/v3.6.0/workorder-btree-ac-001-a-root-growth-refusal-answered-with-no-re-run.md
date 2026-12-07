# Work order BTREE-AC-001 - a root-growth refusal answered with no re-run: why BA-S14's re-run did not take a concurrent load's `INSERT`, and the cure

Status: **WRITTEN 2026-12-07, not opened.** Written by CLA in a claude.ai
session in a clone's checkout on `dev` at `057d9e02a`
(`v3.6.22-4-g057d9e02`), documents only, on the operator's words of
2026-12-07, given in Korean and rendered here: *"Look at the recent root
insert btree issue"*, then *"Write a milestone and push to dev"*
(`raft-marks-2026-12-07.md` §9). **Nothing was built, run or measured.**
Inside this file `S0`, `R1`, `Q1` are `BTREE-AC-001-S0`, `-R1`, `-Q1`.

**Source**: `docs/inflight/bugs/root-growth-refusal-reaches-a-concurrent-load-insert.md`
(`057d9e02a`), and CLA's reading of the code at that commit, §1 below.
Names no order it follows: BA-S14 (BA, closed) built the re-run and FX-S1
(FX, closed narrow) the stale root's re-read; both are two-letter orders
and gain no number (`docs/rules/rule-document-ids.md` §3).

Tags: `[source-read]` at `057d9e02a`, in the checkout named above;
`[observed]` the bug file's run of `v3.6.22` (`522fd8c4a`), whose
`src/storage/btree/`, `src/server/command_dispatcher.cpp` and
`src/server/kwp_session.cpp` are byte-identical to `dev`'s by that file;
`[design]` CLA's reading, unverified.

## 0. What BTREE-AC-001 is

`[observed]` A four-connection OLTP-C load into a fresh `cores = 8`
instance had one prepared single-row `INSERT INTO oc_stock`, inside an
explicit 1,000-row transaction, refused `TXN_CONFLICT retryable=1` by
`SecureParents`' grown-over check one second in. The statement had written
nothing, which is the refusal BA-S14 re-runs inside the engine and KG-057
says "no longer reaches the client". It reached the client, and the
loader, which retries nothing, stopped.

The order finds why the re-run was not taken, by a rig that reaches the
refusal and reads the re-run's own test at it, and then builds the cure
that reading names. It is a correctness-of-contract order: nothing wrong
was answered, but a documented guarantee did not hold in the case most
likely to need it - several sessions growing one fresh tree's root.

## 1. What is read already `[source-read]`

1. **The path is the re-running one.** A KWP `C_EXECUTE` is dispatched by
   `TcpServer::SubmitStatement` through `DispatchAsync`
   (`src/server/tcp_server.cpp:846`), whose first run and every re-run sit
   under `MayParkScope(allowed = true)`
   (`src/server/command_dispatcher.cpp:1228`, `:1321`). So `EndWrite`'s
   `(may_park_ || reruns_structural_)` (`:19864`) held. The bug file's
   candidate 1 as worded - an execute reaching `EndWrite` with neither
   flag - is not this path.
2. **The refusal is marked and carried.** `SecureParents` notes the
   refusal before it returns (`src/storage/btree/btree.cpp:625-627`);
   `InsertOneRow`'s caller returns `Refused(carried)` with the code
   unchanged for a single-row statement
   (`src/server/command_dispatcher.cpp:10644-10656`), so
   `StructuralRerunDue`'s code test (`:1458`) held.
3. **The 35 us is one run's time, not the statement's.** `DispatchAndStage`
   reads its start per run and logs per run (`:1539`, `:1560`, `:1734`),
   so the bug file's inference from 35 us to "no re-run" does not follow
   from the time.
4. **The log's line count does say it.** A refused placement logs one
   `[btree]` warning (`:11896-11900`) and one `[query]` warning
   (`:1722-1736`) per run. `[observed]` `kds.log` holds one of each. So
   exactly one run was refused; had a re-run then succeeded the client
   would have read `INSERTED`. `StructuralRerunDue` returned false on its
   first asking, and the bug file's candidate 3 is out.
5. **The deadline is unlikely.** `RerunAdmitted`'s deadline is the fault
   net, 1 s by default (`include/kds/txn/lock_table.hpp:461`), and the
   run's `kds.conf` sets no `lock_wait_fault_net_ms`. Its `Streamed()`
   test reads a portal made new at each `C_BIND`
   (`src/server/kwp_session.cpp:736`). Candidate 2 is not ruled out by
   reading alone: whether `AwaitStatementWaits` ran first and spent the
   statement's one deadline is H2's question.

What is left is the thread-local note itself being false when
`StructuralRerunDue` read it (`:1458`): cleared by `EndWrite`, or by
another statement's `StageStatement`.

## 2. The hypotheses `[design]`

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | The statement's trail had moved before the placement was refused, so `EndWrite`'s `trail().size() == statement_trail_mark_` failed and it cleared the note (`:19864-19867`). The encode precedes the placement and "a spill is a trail entry" (`:11604-11606`); a foreign-key check's hold or an assertion reservation are the other writers to read | the rig's refusal with the trail's size and the mark logged at `EndWrite`; `oc_stock`'s schema read for a spilled cell at `inline_cell_width = 64` | the two equal at every refusal the rig reaches |
| H2 | The refused run's outcome carried a wait (`StatementWaitsPending`, `:756-764`), so `AwaitStatementWaits` parked the statement between `EndWrite` and `StructuralRerunDue` (`:1252`, `:1315`), and another statement of the core cleared the thread-local in `StageStatement` (`:1571`) | which of the outcome's wait fields were set on the refused run; the note's value at `EndWrite`'s exit and at `:1315` | no wait field set, or the note unchanged between the two points |
| H3 | Neither: the note was cleared inside the run by a caller that recovered from an earlier refusal after the placement's (`:10731`, `:12216`, `:13086`, `src/exec/step_vm.cpp`), or `txn_`/`clock_` was null | the same two readings, and a watch on `ClearStructuralRefusal`'s callers in the rig | H1 or H2 holding |
| H4 | The cure makes the refusal unreachable from a client in the rig, and a statement that did write before its refusal is still answered, never re-run | the rig run 20 times with the cure: zero refusals answered, `contention_structural_reruns` above zero; a cell whose statement writes a row first and is then refused | a refusal answered, or a re-run of a statement that wrote |

## 3. Rules

- **R1. The cause is read before a cure is built** (`CLAUDE.md`,
  "Re-measure a premise before building the fix"): S1 builds what S0's
  reading names, and S0 ends by naming it.
- **R2. `[quiet-wrong]`: a statement that wrote is never re-run.** BA-R11
  and `txn.md` §9 (no statement-level rollback) stand. If H1 holds, the
  cure is not "ignore the trail": an entry written before the refusal is
  either undone exactly before the re-run or kept from being written
  before the placement is secured, and which is Q2's.
- **R3. The note's lifetime is one run's.** If H2 holds, the fact travels
  on the run's own outcome, as `poison_withheld` does (BA-S15, `:1332`),
  never on a thread-local read after a suspension point.
- **R4. The rig is a suite cell**, not a bench: sessions on different
  cores, each in an explicit transaction, inserting ascending keys from
  disjoint ranges into one fresh BTREE relation, reading
  `contention_structural_reruns` and `contention_refused_btree_secure`
  from `sys.meta`. If the multi-core harness (`ckdbs-sim-mc`) reaches it
  deterministically, the cell lives there.
- **R5. No setting, no format event, no default moved.** A guarantee
  already documented is made to hold.
- **R6. Landing** is `docs/rules/rule-dev-branch.md`'s. No overhead A/B
  unless the cure adds work to a statement that is not refused (Q3).

## 4. Items for the operator (BTREE-AC-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only; (b) through the close | (b) | open |
| Q1 | If the rig does not reach the refusal in S0's budget | (a) close narrow with the readings by code alone; (b) force it by a test seam that grows the root between a descent and its secure | (b): the seam exists in kind (`after_write_scope_for_test_`), and a refusal seen once in 23 loads may not come in 25 minutes | open |
| Q2 | H1's cure, if H1 holds | (a) the trail entry's write moved after the placement is secured; (b) the entry undone before the re-run; (c) the refusal kept, documented as answered | (a) where the entry is a spill's (the order is the encode's, and BB §1.4's "borrow precedes encode" is untouched); (c) is KG-057 restated and no cure | open |
| Q3 | The close's measurement | (a) the suite and the rig only; (b) an overhead A/B as well | (a), unless S1 touches the unrefused path | open |
| Q4 | Whether the same test is audited at the other six sites BA-S14 names and at the pool's re-run (`pool_refused_`, same trail test, `:19878-19880`) | (a) in S0's census; (b) not in this order | (a): one test, one reading | open |

## 5. Stages

Three stages: a small milestone, `z` raised once at its close.

| stage | what | gate |
|---|---|---|
| **S0** | The rig (R4, Q1), the readings of H1 to H3 at a reached refusal, the census of Q4, and the cure named; the bug file amended with §1 and the reading | review; the rig's cell red as written (it documents the bug) or tagged expected-fail |
| **S1** | The cure under R2 and R3; the rig's cell green; `heap-and-tuple.md` §5's re-run sentence and KG-057 restated; the bug file deleted (`docs/inflight/bugs/` holds what is not yet fixed) | review; full suite |
| **S2** | The close: H4's 20 runs, Q3 | the close's suite |

## 6. What BTREE-AC-001 does not do

- It does not make the grown-over refusal itself rarer (a secure that
  re-reads the root, a B-link move at the root: BA-Q10 and DK-Q10 stand).
- It does not change db-perf-archive's loader, whose missing retry is
  tracked there.
- It does not touch the index trees' three unmarked sites
  (`include/kds/storage/insert_placement.hpp`), whose refusals are
  answered by design.

## 7. What must be met first

- The operator opens the order (Q0). Nothing else precedes S0.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-07, not opened

Written from the bug file and the reading of §1 at `057d9e02a`. Not built,
the suite not executed, nothing measured. Category `BTREE`, letters `AC`
(after `AA` and `AB`).
