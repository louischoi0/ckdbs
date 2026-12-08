# PLAN-AA-001-S0 - the census: IX8a under a `LIMIT`, the order of the checks, and CV's downstream survey again

Stage S0 of `workorder-plan-aa-001-tuple-key-order-over-an-index-probe.md`,
on worktree `plan-aa-001-tuple-key-order` from `540b5a9d3`
(`origin/dev`). Documents only; **no engine code lands in S0**. Tags as the
order's: `[source-read]` read at `540b5a9d3`, `[measured]` with its file,
`[design]` CLA's.

The order's §1.1 citations (read at `9f1ddb36`) stand at `540b5a9d3`
line for line: no engine file moved between the two commits
(`git diff --stat 9f1ddb36 540b5a9d3 -- src include` is empty).

## 1. IX8a's step under a `LIMIT`, ascending (H2) `[source-read]`

- **It collects every matching entry.** `RunIndexStep`'s phase 1
  (`src/exec/step_vm.cpp:1687-1750`) visits every entry between the probe's
  bounds into `index_scratch_`, the covering filter and the seen set
  applied, with no stop but the high bound.
- **It resolves only the rows the `LIMIT` lets out.** Phase 2
  (`:1823-1826`) breaks on `stopped_` before each descent, and the sink
  sets it when the `LIMIT` is met (`:624`); `index_rows_resolved` counts
  descents made, not entries collected (`:1843`).
- **So the ascending form reads one row and pays for the collection.** The
  smoke run of S3's driver on the base build reads it: `asc1000`
  `rows_examined` 1.0 and `pages` 2.0 a call, `cpu_us` 49.4 a call against
  4.9 at `asc10` - growing with the key's entries, not with the rows out
  (`[measured]`, 50 calls, one round, A against A, not a result; the
  driver is `tools/plan_aa_001_s3.py`). The descending form resolves every
  match: `desc1000` 1,000 `rows_examined` a call.

**Reading for Q2**: the ascending form collects every match. Q2's proposal
says "(a) if S0 finds the ascending form resolving or collecting every
match" - it is (a).

## 2. The order of the checks and the count (H4, R5) `[source-read]`

In `AcceptTupleAt` (`src/exec/step_vm.cpp`), a row the ordered walk
reaches passes, in this order: the visibility and the residual (the
step's conjuncts, the partial decode), the rest of the decode (`:3429`),
**the key check** `OrderedKeyMatches` for an `IsIndexOrder` step
(`:3439-3445`), then `rows_matched` (`:3451`), the sub-chains, the tree
conjuncts and the next step or the sink, where the `LIMIT` and `OFFSET`
count. The seen set is `ResolveBatch`'s (`:2192-2210`): a tuple key is
added only once its row was let out (`ResolveOrdered` returns
`ordered_matched_`), so a stale entry that fails the key check does not
claim the key from the entry its visible version is filed under (CV-R2).
**R5 holds as built**: the `LIMIT` counts rows after the key check, the
seen set and the residual. **H4 holds**: a stale entry costs a descent and
lets nothing out.

## 3. CV's downstream survey, again (R2) `[source-read]`

Every reader of `EmitsTupleKeyOrder`, `IsIndexOrder`, `step.emit_order`,
`chain.sort_keys` and `written_sorted`, at `540b5a9d3`:

| reader | line | verdict |
|---|---|---|
| section 5a's ascending clear | `step_compiler.cpp:4420` | fires for the class (`EmitsTupleKeyOrder(kIndexProbe)`); clears what the `IsIndexOrder` arm below clears anyway - harmless, as the order says |
| section 5a's descending reverse walk | `:4421-4429` | not reached: the driver is `kIndexProbe`, not a walk; the `IsIndexOrder` arm clears the sort |
| section 5a's embedded key test | `:4415` | asked only where `emit_order == kAny`; the class sets it, so not asked - and the class's key is the tuple key, not an embedded key's columns |
| section 5a's `IsIndexOrder` clear | `:4437` | the arm the class rests on |
| section 7's read mask | `:4478` | adds the index's key columns, so the key check decodes them - unchanged |
| `RunIndexStep` dispatch | `step_vm.cpp:1558-1563` | the class's walks, as CV's |
| `RunOrderedDecline` | `:2258` | `indexes = off` or an index gone: the walk collects (key, tuple key) and sorts it - under a pinned key, tuple key order (R6) |
| `AcceptTupleAt` key check | `:3441` | §2 |
| `KeepsEveryVisibleRow` | `:3537` | false for an index order, so no fold shortcut takes the step - unchanged |
| reverse tuple key walk | `:659` | the `kTupleKeyBackward` value only; the class never sets it |
| `ANALYZE` | `plan_printer.cpp:186-188` | prints `order=index_asc` / `order=index_desc` (R9) |
| `FormOf` (FO-S2) | `include/kds/exec/admin_plans.hpp:199-206` | **a step the class annotates reads `ORDERED`, so a statement pinned `INDEX (PROBE)` would stop meeting its pin** and run unpinned. CV's class has the same reading; the new class is made to yield to a pinned form other than `ORDERED` (R4), and CV's is left as it is |
| `AddedSortCannotRefuse`, `written_sorted` (CC-Q10) | `join_order.cpp:325`, `:342-344` | reads `chain.sorted()`; an elided chain is not sorted, as CV's - unchanged |
| the join planner's price of an elided chain | `join_order.cpp:325` | as CV's: the rows the `LIMIT` lets out (Q7 (a)), KG-342 standing |
| Waystone | `step_chain.hpp:176-177`, `:892` | an index probe is not a trail-replayable kind; nothing changes |
| access statistics | the ordered walks' `index_walks`, `index_entries_scanned`, `index_rows_resolved` | as CV's walks count them; the archive's `IndexProbe` row for the shape reads the walk's figures after the build |

## 4. H3 and H6 read in the source `[source-read]`

- **H3** (a string column in the equality set). `OrderPreservingKey`
  (`step_compiler.cpp:1674-1676`) is asked only of order columns; in the
  class the order key is the tuple key, so a string key column pinned by
  equality is not asked. The key check encodes the row's value truncated
  as the entry is (`EncodeIndexKeyColumn`), so a row whose value shares the
  stored prefix passes the key check and the residual's equality drops it;
  the rows left are in tuple key order among the prefix's entries. To be
  pinned by a cell (S2).
- **H6** (a heap). `DriverOrderOf`'s heap arm (`:1640-1644`) makes a heap's
  tuple key alone an order column, so CV's `OrderedIndexChoiceOf` asks for
  an index whose key after the prefix is the tuple key's column - none is
  for the class - and declines. The class is therefore asked **after** CV's
  choice declines, never before it, so a heap's Keystone walk (EB-S1) is not
  taken twice. A heap's entry carries its rowid and `ResolveBatch` resolves
  by it (`:2232-2233`).

## 5. The base figures of Q5 (a)

**Not taken in S0, by revision.** The order put the base figures on the
build's parent commit in S0. Under the operator's rule of 2026-12-08 ("a
figure is relative evidence only", `CLAUDE.md` on `main` at `f4420dafd`),
a base read alone is an absolute figure with no arm beside it; the base is
read in S3 instead, interleaved with the build in one window (Q5 as
revised, `raft-marks-2026-12-08.md` §5).

## 6. The marks this census reads for

| item | reading | adopted |
|---|---|---|
| Q1 | (a): the entry-order walk; no consumer of (b) found | (a) |
| Q2 | §1: the ascending form collects every match | (a) both directions |
| Q3 | §4 H6: a heap holds the class; asked after CV's choice | (a), behind its own cells |
| Q4 | §4 H3: the key check and the residual hold it; a cell pins it | (a), on the cell |

Each adopted on the operator's standing go-ahead of 2026-12-08
(go-ahead-achieving-milestone), not as the operator's own mark.
