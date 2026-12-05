# Work order TXN-AB-001 - a `CALL` claims its parameter-keyed rows at its head, all or nothing; and its body's one claim-first re-run counted per statement

Status: **WRITTEN 2026-12-05, not opened.** Written by CLA in a Claude
Code session on worktree `c02-milestone-orders` from `5a2715905`
(`origin/dev`, `v3.6.11-75-g5a2715905`), documents only, on the operator's
words of 2026-12-05, given in Korean and rendered here: *"Look at the C02
report on dev now and create milestones appropriately."* **Nothing was
built, run or measured.** Inside this file `S0`, `R1`, `Q1` are
`TXN-AB-001-S0`, `-R1`, `-Q1`.

**A new milestone at `001`** (`docs/rules/rule-document-ids.md` §2.3):
TXN-AA-001 measures what a contended row waits for and builds a spin and a
wake; a claim moved ahead of its statement is a new piece of work. Its
neighbours: **FS** (`workorder-fs-hot-row-hold.md`, written, not opened)
names a holder's lock wait as a refusal and prices nothing; TXN-AA-001's C4
is paper; **GB** (open) owns the kept compiled body (the record's HOT-2).
Nothing owns a head claim.

**Source**: `c02-engine-levers-2026-12-05.md` §4.2, levers HOT-1 (verdict
confirmed, 0.3 to 0.7 ms of the 5.25 ms cycle) and HOT-6 (confirmed, 0 ms
of cycle, +0.04 to +0.07 % of score, and a prerequisite of HOT-1); §0 names
HOT-1 one of the two levers a penalty-free +40 % cannot do without; §7
item 3: without it every package saturates `oc_warehouse` before +40 %.

Tags: as WAL-AD-002's; `[source-read]` at `5a2715905`, where every line
cited reads as at `90716c791`.

## 0. What TXN-AB-001 is

`[measured]`, record §4.2: `oc_warehouse` parks 4.56 times and waits
2.515 ms a Payment; parks of 1 ms or more carry 64.8 to 68.7 % of that wait
in all four runs, against 240 to 380 µs of own work - two thirds of the
wait is behind a holder that is itself parked. `oc_pay`'s statement 1 takes
`U` on the warehouse row; statement 2 asks the district row and, refused,
parks with the `U` held until `FinishCommitBody` (`src/txn/manager.cpp:363`;
the call's transaction lives across dispatches,
`src/server/command_dispatcher.cpp:4686-4691`, `:4868-4872`).

`[design]` **C1, the head claim.** At a `CALL`'s head, after its `BEGIN`
(`:4772-4776`), the executor asks the relation `IX` and then the tuple unit
of every body statement whose `WHERE` is `key = $parameter`, **all or
nothing**: one refused, the granted ones are released and the call parks on
the refused unit holding nothing. Each statement still makes its own claim
and conflict check. A refused relation ask falls back to today's path.

`[design]` **C2, the re-run per statement (HOT-6).** A `READ COMMITTED`
statement that lost to a writer committed after its view is re-run once,
claiming first, only while `claim_first_spent() != parking_statement_`
(`src/server/command_dispatcher.cpp:19632`); for a `CALL` that number is
the whole call's (`:1151-1155`) and its only reset is in the autocommit arm
(`:19061`). So a statement 2 that loses after statement 1 used the re-run
is refused and the call rolled back: `[measured]` 40 / 64 / 63
serialization aborts a rep, each `last_error` naming `oc_pay` statement 2.
C2 clears the allowance where the body loop advances to the next statement
(`:4879`), never at each dispatch.

**The ordered variant - the district held while the warehouse is waited
for - deadlocks against a client transaction writing warehouse then
district. Only all-or-nothing may be built** (record §4.2, HOT-1).

## 1. The decisions this order cannot make

- **`docs/spec/txn.md` §5** does not say a unit may be asked before its
  statement outside EN's one re-run; **`docs/spec/template.md:207-208`**
  has a body statement wait "exactly as a statement of a client's explicit
  transaction is". C1 changes both (Q1).
- **HOT-6 is a conflict between the spec and the code**: `txn.md` §5 and
  `template.md:207-208` are wider than the code (record §4.2). Which side
  is restated is the operator's (Q2).
- Variant B, the server rolling a call back and running it again, changes
  `template.md:232-233`, "the server retries no call": not proposed.

## 2. The hypotheses `[design]`

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | Every serialization abort at C02 is a body statement refused after an earlier statement of its call spent the re-run | a spike counting, per abort, which statement spent the allowance | an abort whose call had not spent it (then C2 removes only part) |
| H2 | With C2 on, serialization aborts at C02 fall to 0 and no statement re-runs without bound | `sys` abort counters; a cell that loses the race at every statement of a body | an abort of the same class, or a statement re-run twice inside one dispatch |
| H3 | With C1 on, a Payment's `oc_warehouse` wait falls by a third or more and parks of 1 ms or more lose most of their share | `sys.lock_waits`, `lock_waits` ring, A/B | wait a Payment inside A's spread |
| H4 | C1 adds no deadlock, no fault-net abort and no wrong answer | `lock_deadlocks`, `lock_fault_nets`, the full suite, the simulator corpus, the archive's consistency checks | any of them rises or fails |

## 3. Rules

- **R1. C1 is not built until Q1 is the operator's own mark**, and is not
  adoptable on a standing go-ahead or under auto gate: a claim moved ahead
  of its statement is a contract change in `txn.md` §5.
- **R2. Both switches default to today's behaviour.**
- **R3. A head claim never replaces a statement's own claim or conflict
  check** `[quiet-wrong]`: a statement that skips either because its unit
  was head-claimed reads or writes against a view it never checked.
- **R4. C2 precedes C1** (HOT-6 is C1's prerequisite: a unit granted at a
  hand-off can still meet a view capped below the last holder's commit).
- **R5. The proof precedes the build** for C1: deadlock freedom of
  all-or-nothing with the `IX` first, the fallback on a refused relation
  ask, a starved call's end at the 1 s fault net
  (`docs/spec/template.md:213-216`) as a lock-timeout-class abort.
- **R6. Measurements' method is the operator's** (`CLAUDE.md`), asked at
  the stage that measures.
- **R7. Landing** is `rule-dev-branch.md`'s; overhead at the close.

## 4. Items for the operator (TXN-AB-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 and S1 (C2 only); (b) through the close | (a) until Q1 is marked; (b) after | open |
| Q1 `[quiet-wrong]` | May a `CALL` ask its parameter-keyed units at its head | (a) yes, all or nothing, each statement's claim and check kept; (b) no | (a) | open; **the operator's own mark only** (R1) |
| Q2 | HOT-6: which side is restated | (a) the code to the spec: the re-run counted per body statement; (b) the spec to the code: one re-run a call | (a): the spec's wider reading is the one a body statement waiting "exactly as" a client statement implies | open |
| Q3 | Which statements a head claim covers | (a) `WHERE key = $parameter` on a tuple key or a unique key whole; (b) the tuple key alone | (b) first: one unit kind, no index-key lock | open |
| Q4 | The close's measurement | C02 A/B, the method the operator's | asked at S4 | open |

## 5. Stages

Five stages: a large milestone. No group tags are fixed: nothing lands on
`main` from this order, and `dev` carries no tag (`rule-dev-branch.md`
rule 6).

| stage | what | gate |
|---|---|---|
| **S0** | The census: every body path that dispatches a statement, every reset of `claim_first_spent`, H1 by a spike if a run is allowed | documents only; review |
| **S1** | C2 behind a setting, per Q2; H2's cell; the spec restated per Q2 | review; full suite |
| **S2** | C1 on paper: the proof (R5), the statements covered (Q3), `txn.md` §5 and `template.md` §4 drafted for Q1 | documents only; review; **stops for Q1** |
| **S3** | C1 behind a setting, on Q1 (a) only | review; full suite; simulator corpus |
| **S4** | The close: H3 and H4 by Q4, overhead A/B, KG entries | the close's suite |

## 6. What TXN-AB-001 does not do

- It does not reorder a template's statements, release a `U` before the
  commit, or make the server retry a call (record §4.2, rejected).
- It does not keep a compiled body (GB's) or change the wake (TXN-AA-001's
  C2).
- It does not raise `kMaxTemplateParameters` (IMP-001; record §4.2, the
  largest single cause found, out of the record's frame and the operator's
  to rule on).

## 7. What must be met first

- The operator opens the order (Q0). S3 waits for Q1's mark.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-05, not opened

- Written from `c02-engine-levers-2026-12-05.md` §4.2, §7, §10.1 on
  `c02-milestone-orders` from `5a2715905`, documents only; the cited lines
  re-read at `5a2715905`.
