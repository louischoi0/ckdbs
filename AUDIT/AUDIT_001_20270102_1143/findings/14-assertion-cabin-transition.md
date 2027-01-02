# 14 - assertion, cabin, transition, extension

All claims are `[source-read]` on worktree `audit-whole-engine` at `08b0c1efe`
(`v3.7.12`). Nothing was built, run or measured; every cost below is a count
read from the code, never a timing.

## Coverage

Read in full: all 34 files of `slices/14-assertion-cabin-transition.txt`.
Specs read in full: `assertion.md`, `cabin.md`, `transition.md`,
`extension.md`, `cabin-controller.md` (PO7c, PO11 and PO12's last sentences cut
by the reader's line limit). Read outside the slice to follow callers:
`src/stats/cabin_store.cpp` 250-600, `src/server/mount_recovery.cpp` 180-330,
`src/txn/manager.cpp` 395-470, `src/wal/checkpointer.cpp` 318-360,
`include/kds/exec/leaf_cursor.hpp`, and the assertion, Cabin, transition,
extension and commit/abort sites of `src/server/command_dispatcher.cpp`. Not
read: the rest of the dispatcher, `src/stats/cabin_optimizer.cpp` and
`optimizer_signals.cpp`, and the template catalog beyond its table uses.

## Findings

### 14-1. Every writing commit and abort takes the instance-wide assertion latch, with no assertion declared

Lens: scaling
Severity: medium
Confidence: high (the path); the cost is unmeasured
Where: `src/exec/assertion_check.cpp:1058-1074` (`CommitTxn`), `:1076-1079` (`HasPending`), `:1091-1093` (`AbortTxn`); callers `src/server/command_dispatcher.cpp:21493`, `:21515`, `:21638`, `:22651`, `:22740`, `:22778`; `src/txn/manager.cpp:453`, `:466`
Scenario: at `cores > 1` the latch is armed. Two cores commit single-row
`INSERT`s into unrelated tables with no assertion on the instance; both take
the one exclusive latch once per commit, writing one shared cache line. The
row path avoids exactly this (`NothingDeclared()`, `assertion_check.hpp:506-516`);
the three decide calls do not ask it. `CommitTxn` runs as `after_logged`,
between the commit record and `FinishCommitBody`, so the wait is spent while
this commit's marker caps every snapshot minted on the instance. Once one
assertion exists anywhere, a checkpoint's `VisitSnapshots` (`:279-305`) holds
the same latch across its copy, sort and WAL appends, and commits of unrelated
relations wait for it.
Checked: `assertion.md` §6.1 says commit and abort take the latch, but not that
they do so with nothing declared; no `known-gaps.md` or `docs/pending/` entry
found. KG-382 names only asserted admissions as waiting. `HasPending` at
`:22651` is reached for a refused statement in an explicit transaction only.
Proposal: a flag on `txn::Transaction` set by the first `ReserveOne`, read by the
three calls. Trade-off: `kBootstrapXid` writers have no `Transaction` and keep
the latched path. `declared_ == 0` is not a safe test by itself: a `DROP
ASSERTION` can zero it while `pending_` still holds entries, which would then
leak in the map.

### 14-2. A Cabin blocked by an extension cannot be dropped in several shapes, and its relation then takes no write

Lens: risk
Severity: medium
Confidence: high
Where: `src/exec/cabin_ddl.cpp:252-263`; `src/exec/cabin_expr.cpp:631-636`, `:230-260`, `:409-431`; `src/exec/extension_catalog.cpp:113-117`; `src/server/command_dispatcher.cpp:11354-11359`
Scenario: (a) `CREATE CABIN ON t (bucket.thousand(v) = 1)`, a predicate Cabin;
the instance is mounted by a build without `bucket`. The load marks it
`blocked_by`, and every `INSERT`, `UPDATE` and `DELETE` of `t` is refused
"restore the module or DROP CABIN". `DROP CABIN` with the same text compiles to
`Unsupported`, `UnresolvedExtensionKeyText` answers `nullopt` for any shape but
an expression, and the drop is refused. (b) The module is linked with its
recorded `interface_version` but lost the function, or changed its purity,
arity or argument type. `ReadTerm` blocks the Cabin for each of these, while
`CompileCall` answers `InvalidArgument`, which `DropCabin` returns at once; so
an expression Cabin is undroppable too.
Checked: contradicts `extension.md` §4b, which lists (b)'s cases and states that
`DROP CABIN` "finds the Cabin by its stored text and succeeds".
`tests/extension_test.cpp:568` covers an expression Cabin with the module
absent only. Ways out today: the right module, or `DROP TABLE`.
Proposal: on any compile failure of a statement holding a qualified call, look up
by text, and build that text for predicates too. Trade-off: a predicate's
literal is canonicalised against the function's result type, unknown without
the module. Simpler: admit `DROP CABIN <id>`, which the write refusal already
prints; that is new syntax, the operator's to decide.

### 14-3. Each group keeps every entry ever written in memory, read in production only by an abort's name check, which scans it under the instance latch

Lens: risk, perf, dead
Severity: medium
Confidence: high
Where: `src/exec/bound_cabin.cpp:437`, `:448-449`, `:468`, `:489`, `:506`; `:510` (`VerifyAgainstEntries`); `src/exec/assertion_check.cpp:1158-1171`
Scenario: an assertion grouped by a low-cardinality column (one branch, one
status) has taken n checked writes. `GroupHeader::entries` holds n pairs of 8
bytes, never trimmed; `DELETE` adds a pair. A transaction that wrote k rows to
the group rolls back: each `Unapply` runs `std::find` and `std::erase` over the
vector, so the rollback visits on the order of k x n pairs, each step inside
the directory latch that 14-1's commits also take. A mount reads the whole
chain again to rebuild the list.
Checked: `assertion.md` §7 calls the linkage "O(all writes, forever)" as the
reason snapshots omit it, not as a memory or abort cost.
`VerifyAgainstEntries` has test callers only (recorded, H115, G38). Admission
reads the header alone.
Proposal: drop the live list; `AbortTxn` already holds the entry's page, so check
the name there (`group_id`, not orphaned) before `Unapply`, and let the
verifier walk the chain. Trade-off: recovery's de-duplication
(`DedupeEntryLinkage`) and relink (`assertion_replay.cpp:153-155`) exist for
the list and go with it, which touches `[quiet-wrong]` recovery code and the
four test files.

### 14-4. Another transaction's rollback in progress turns a wait into a false ASSERTION_VIOLATION

Lens: risk
Severity: medium
Confidence: high
Where: `src/exec/assertion_check.cpp:555-588` (`ReserverOnLocked`), `:1088-1101`, `:444-462`; `src/server/command_dispatcher.cpp:20617-20623`
Scenario: two cores, `CHECK COUNT(*) <= 100 GROUP BY g`. T1 inserted 100 rows in
g=1 and rolls back: `AbortTxn` moves the list from `pending_` to `aborting_`
and gives entries back one at a time, with a page fetch and a log append each.
T2 inserts into g=1 before the first is given back. The header still counts
100, so T2 is refused; `ReserverOnLocked` scans `pending_` and `holds_` only
and answers 0, so T2 does not wait and the client gets a violation no
committed state justifies.
Checked: `assertion.md` §6.2 promises a wait here and lists four exceptions; this
is not one of them. It is a false refusal, never a false admission. No
recorded entry found.
Proposal: net `aborting_` too. T1 is still in flight until its `Abort` ends, so
the existing wait applies. Trade-off: one more map in the refusal path.

### 14-5. Recovery keeps every reservation since the base, winners included, and folds a rollback in quadratic time

Lens: perf, risk
Severity: medium
Confidence: high
Where: `src/exec/assertion_recover.cpp:172`, `:337-346`, `:347-356`, `:396-397`
Scenario: after the last checkpoint a transaction reserved k rows and rolled
back before the crash. Each of its k `ASSERT_ROLLBACK` records runs
`std::erase_if` over its remaining `owed` vector, about k^2/2 visits; k =
100,000 is 5x10^9 before the instance opens. Separately, every reservation of a
committed transaction is stored with a copy of its key until the scan ends and
is then skipped.
Checked: `undecided_txns` is a parameter, known before the scan, and holds every
transaction that is not a winner (`mount_recovery.cpp:63`), so the winners'
entries serve nothing (`:397` skips them). It includes a transaction whose
rollback completed (`TxnOutcome::kAborted`), so that filter does not remove
the quadratic case; the key does. No recorded entry found.
Proposal: do not store an `Owed` for a transaction outside `undecided_txns`, and
key the rest by (assertion, page, index) so that a rollback erases one entry.
Trade-off: none found in reading; the compensation order becomes key order
instead of log order, and each entry's give-back is independent of the others.

### 14-6. An UPDATE that touches no column of an assertion still decodes the whole row, copies it and keys it twice

Lens: perf
Severity: medium
Confidence: high (the work); the cost is unmeasured
Where: `src/server/command_dispatcher.cpp:20462-20464`, `:20609`; `src/exec/assertion_check.cpp:871-934`
Scenario: `UPDATE ledger SET memo = 'x' WHERE id = 1` with an assertion on
`SUM(amount) GROUP BY account`. Per row: `AnyOn` and the lives lookup take the
directory latch, `asserted` forces a full decode and the `previous` copy,
`KeyFor` runs on both images, and only then does the "aggregate is invariant"
test skip the row.
Checked: `assertion.md` §4.2 row 2 asks for nothing to be reserved, which holds;
the cost is what precedes it. An assertion's columns are fixed for its life.
Proposal: per statement, ask whether the SET columns intersect any assertion's
`GROUP BY` or `SUM` column, and treat the relation as not asserted for the row
when they do not. Trade-off: the answer must be taken after the relation's `IX`
grant, as `AnyOn` is today (the comment at `:20453-20461`), or a build adopting
in between leaves a row unchecked.

### 14-7. All asserted writes on the instance serialise on one latch held across key encoding, map scans and the WAL append

Lens: scaling
Severity: medium
Confidence: high (the hold); the cost is unmeasured
Where: `src/exec/assertion_check.cpp:674-706`, `:769-802`, `:415-421`, `:502`, `:565-583`, `:279-305`, `:1100`
Scenario: two relations with one assertion each, written from different cores.
`AdmitInsert` coerces and encodes the group key inside the latch;
`AdmitLocked` scans the holds of every assertion; `ReserveOne` appends to the
WAL inside it; a refusal scans every pending reservation of every transaction;
an abort copies its whole list, key strings included. A checkpoint copies and
sorts every group of every assertion in one hold, and groups are never
removed. None of this work is shared between the two assertions.
Checked: `assertion.md` §6.1 and §6.2 state one directory latch as the design, and
its hold across apply and append is a correctness rule (§7), so this is the
design's price and not a defect. KG-382 records the pending-list part only.
Proposal: first compute keys before the latch and index `holds_` by group, which
changes no protocol; then consider one directory latch per assertion.
Trade-off: a per-assertion latch needs an order for a relation with several
assertions, and for the snapshot run.

### 14-8. DROP EXTENSION does not look at templates, so it strands a template that calls the extension

Lens: risk
Severity: low
Confidence: medium
Where: `src/exec/extension_catalog.cpp:197-202`; `docs/spec/extension.md` §5
Scenario: a template's statement is `UPDATE t SET ... WHERE bucket.thousand(v) =
1`. `DROP EXTENSION bucket` succeeds, since `sys.templates` is not among the
sources, and each later `CALL` is refused "extension 'bucket' is not created".
A plan, view, assertion or transition naming it would have held the drop.
Checked: the spec's list omits templates too, so code and spec agree; the gap is
in both. Not a wrong answer: a template's statements are compiled at every call
(KG-483). That a template admits a qualified call was inferred from its
statements being ordinary ones, not read or run.
Proposal: add `kSysTemplatesTable` to `kSources` and to §5. Trade-off: one more
catalog scan per `DROP EXTENSION`.

## Recorded and still open

- `docs/pending/v3-4-and-architecture-audit.md` H42: `BoundCabin::RestoreGroup` and `AdoptGroupId` call the linear `FindById` (`bound_cabin.cpp:201`, `:232`, `:245`), so a mount is quadratic in an assertion's groups. Groups are never removed, so the count is every key ever seen.
- Same file, H54: the controller's seeded build decodes every column and spill to read one.
- Same file, H98, H104, H115: `CabinStore::Commit`'s un-announced arm, `CabinStore::Unobserve`, `BoundCabin::VerifyAgainstEntries` have no production use.
- KG-054: the controller's seeded build walks the whole relation on core 0 with no yield; `ApplyHeal` (`cabin_optimizer_exec.cpp:386`) has no yield either. Off by default.
- KG-091: `DELETE` on an asserted relation opens no no-refuse window.
- KG-379: an abort's unwind refused part-way stops the instance's log.
- KG-382: a checkpoint's `ASSERT_PENDING` list is unbounded and written under the directory latch.
- KG-544: an `UPDATE` refused at the encode leaves an empty group.
- KG-026, KG-052, KG-380, KG-381, KG-393: nothing read contradicts them; not re-verified one by one.
- `drop-table.md` DT1: a dropped assertion's Bound Cabin chain stays allocated.

## Checked and sound

- Two cores cannot both take a group's last slot: check and hold, then hold-to-reservation, are each one latch hold (`assertion_check.cpp:400-466`, `:769-802`).
- An undecided lowering is not room for others, during an abort included (`lowered_`, `nets_`); positive holds only are added.
- Aggregate overflow is refused in int64 before the record is logged; `MIN`, `MAX` and `AVG` are refused at create; a NULL group key is one group and a NULL summand adds 0, in the build and on writes alike.
- Group and Cabin keys go through one coercion; `-0.0` is stored as 0 and a non-finite `float64` is refused (`type_literals.cpp:641-645`).
- Reservations are dropped only after the commit record is logged, and a failed commit gives them back (`txn/manager.cpp:454-466`).
- Recovery discards a cut snapshot run, de-duplicates links from the page walk and the fold, and compensates by the analysis verdict, not the page bit.
- A Cabin set is announced before its walk and gated on unresolved transactions; a writer with a stale memo is caught by that gate or by `MemoIsCurrent` at its first intention, its id being begun before that (`command_dispatcher.cpp:22185`).
- `Rebuild` keeps appends made during a heal, and installs new storage so a reader's handle stays valid (`cabin_store.cpp:375-418`).
- The controller's `BtreeLeftmostLeaf` start is the one the executor's own walk uses (`step_vm.cpp:3311`), so a heap relation is no special case there.
- Transition checks run on `INSERT`, `UPDATE`, key-moving `UPDATE` and `DELETE`, against the pre-image read under the row's `X`.
