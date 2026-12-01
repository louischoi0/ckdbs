# Work order FU - the quiet-wrong premises no cell holds: a cell that fails without each rule, and a cell that pins each admitted wrong answer before anything decides it

Status: **WRITTEN 2026-12-01, not opened** (`raft-marks-2026-12-01.md` §6),
on the operator's word *"Look at the current known gaps, and write
milestones that correct, improve and fix the quiet-wrong entries, sorted
entry by entry and grouped"* (given in Korean, rendered here). Order 2 of
the five written on that word (FT to FX); `known-gaps-coverage.md` §5 holds
the grouping and the sequence. Written by CLA in a Claude Code session on
worktree `quiet-wrong-residue` from `fc4311c25` (`v3.5.3-178-gfc4311c25`,
`origin/dev`), documents only. **Nothing was built, run or measured.** Every
entry of §1 is taken from `docs/inflight/known-gaps.md` at `fc4311c25` and
carries that entry's own verification commit; **none was re-verified in the
session that wrote this order**. **No item of §3 is marked.**

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in FT's order. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "The online index build (CI)", "The
heap as data pages (DN)", "Column slots and `ADD`/`DROP COLUMN` (BW)",
"Assertion admission", "Transactions";
`workorder-ex-quiet-wrong-entries.md` §7 (EX-S3, EX-S5);
`workorder-fl-cells-the-suite-lacks.md` (written, not opened);
`docs/spec/index.md` §10.3; `docs/spec/heap-and-tuple.md` §4.1c.

## 0. What FU is

Kind: tests only. **No engine change and no contract decision**, so FU needs
no `[quiet-wrong]` mark of its own and can run before, or beside, FT.

Two rules marked `[quiet-wrong]` are held by review alone: CI-R7's mutant
survives 455 index cells (KG-359), and no cell holds a leased autocommit
view across a heap release (KG-404). Five more entries describe a wrong
answer the engine admits by decision, and four of the five are "read, not
run" or "reasoned, not cell-tested": no cell in the tree shows the row. FV
and FW change or ratify those answers; a decision taken over an answer
nobody has run is the risk FU removes. Each such cell pins **what is**, is
named for it, and is the cell that goes red when FV or FW builds the cure.

## 1. The entries, as read in `known-gaps.md` at `fc4311c25`

Reading: `prove` - a cell that fails without the rule; `pin` - a cell that
states the answer the engine gives today, the entry's wrong answer
included.

| KG | section of `known-gaps.md` | entry | what no cell holds | reading | stage |
|---|---|---|---|---|---|
| KG-359 | The online index build (CI) | CI-R7 has no test that fails without it | a row whose head writer was in flight at the backfill's copy and rolled back below the floor before the walk; the mutant (`src/exec/index_ddl.cpp:333` at `ce82d7090`) survives | prove | FU-S1 |
| KG-404 | The heap as data pages (DN) | `PURGE`'s `[quiet-wrong]` horizon premise is load-bearing on every heap `DELETE` | a leased autocommit view (`RegisterReader`, through `AutocommitSnapshot`) parked mid-walk keeping a tombstone from the release | prove | FU-S2 |
| KG-158 | Column slots and `ADD`/`DROP COLUMN` (BW) | A positional `INSERT` written before a column change is caught by its count only in part | the three admissions: a key-omitted old row after a `DROP`; an old full row after a `DROP` and an `ADD`; the equal-width old row on a hidden-Keystone heap (read, not run) | pin | FU-S3 |
| KG-378 | Assertion admission | A departure that raises a SUM is never admitted | `CHECK SUM(x) <= 100 GROUP BY grp`, `(1, 1, -50)`, `(2, 1, 140)`, then the `DELETE` of row 1 (read, not run) | pin | FU-S3 |
| KG-063 | Transactions | An autocommit `SELECT` can answer a commit a crash would lose | the read driven across a crash, on `tests/no_write_commit_test.cpp`'s fixture | pin | FU-S3 |
| KG-459 | Transactions | A relay that reads a table in tuple key order from the highest key it has seen can skip a committed row | key 10 committing after key 11 beside a reader resuming above 11 (reasoned by EI-S0, not cell-tested) | pin | FU-S3 |
| KG-347 | Locking reads (DC) | `FOR UPDATE` takes `U`, which is PostgreSQL's `FOR NO KEY UPDATE` | nothing: `LockingReadTest.AForeignKeyChildPassesTheClaimAndTheHoldersDeleteIsThenRefused` pins it. S0 confirms the cell still does and FU writes none | - | FU-S0 |

KG-458 (a unique key's refusal answering a commit not yet durable) is
already measured by EL-S0's cells (`tests/el_token_recipe_rig_test.cpp`)
and KG-460 (write skew) is pinned by `tests/write_skew_census_test.cpp`; FU
names them and writes nothing for them.

## 2. Rules

- **FU-R1.** A `prove` cell is shown to kill its mutant: the rule's line
  removed, the cell red, the line restored, the cell green, in a
  single-mutant run. EX-S3's runner restored a file with its old
  modification time and left three mutants' objects in the tree; FU's run
  rebuilds after each restore and records `git status` clean.
- **FU-R2.** A `pin` cell is named as pinning what is, its comment names its
  `KG-<n>` and the answer the entry calls wrong, and it asserts that answer.
  It is not disabled and not marked expected-to-fail: it is the cell FV or
  FW turns.
- **FU-R3.** FU changes no file under `src/` or `include/` but a testing
  seam, and a seam costs a production statement nothing (`rules.md` §3a).
  A cell that cannot stand without a new seam in a production path stops
  for FU-Q1.
- **FU-R4.** Where a cell's run differs from its entry's text, the entry is
  rewritten in the same stage and the difference is the stage's first line.
  A cell that shows the answer is **not** given leaves `known-gaps.md` with
  one entry struck, the cell kept.
- **FU-R5.** A cell whose interleaving is put in place on one thread says
  so; "two cores drove it" is claimed only of a cell on `TwoCoreRig` or
  EC's harness.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, and the measurement budget.

## 3. Items for the operator (FU-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FU-Q0 | Is FU opened, and with what scope? | the seven rows of §1, S0 first | (b) the two `prove` rows only | - |
| FU-Q1 | A seam a cell needs in a production path (FU-R3). | none is added by FU: the cell is described in its entry, as EX-S3 did for CI-R7, and the seam is put to the operator | (b) a seam compiled only under the test build | - |
| FU-Q2 | FL (`workorder-fl-cells-the-suite-lacks.md`) is the suite's missing cells, written and not opened. Do FU's cells wait for it? | no: FU takes the cells whose premise is `[quiet-wrong]`, and FL's §1 does not name these seven entries (KG-359 and KG-404 are EX's there) | (b) folded into FL | - |

## 3a. Marks

None. No item carries the operator's word.

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FU-S0** | the census: each entry's path re-read at the opening commit, and for each the fixture and seam its cell stands on, or why none can | all of §1 | a table: the cell's fixture, or "no seam" with what one would cost |
| **FU-S1** | CI-R7's cell: `testing_race::ActOnFetchStore` on the append's first fetch of the index tree's root, between `IndexStagedRow`'s copy and `trusted`; the writer begun before the `CREATE INDEX` so the floor passes its id while the build runs | KG-359 | the mutant killed (FU-R1); KG-359 struck or rewritten |
| **FU-S2** | a leased autocommit view parked mid-walk across `HeapSlotRelease::Collect`, and a mutant of `RegisterReader` that leaves the view unregistered | KG-404 | the mutant killed; KG-404 struck or rewritten |
| **FU-S3** | the pins: KG-158's three admissions (the heap's run, not read), KG-378's example, KG-063's read across a crash, KG-459's skipped key | KG-158, KG-378, KG-063, KG-459 | each cell green on the answer the entry describes, or the entry corrected (FU-R4) |
| **FU-S4** | the close: the suite, `known-gaps.md`, `known-gaps-coverage.md` | - | the operator's word on landing |

**The overhead measurement**: FU changes no production code, so its close
states "no production change; overhead not applicable" with the `git diff
--stat` that shows it. If FU-Q1 (b) is marked and a seam lands in a
production file, the close measures it.

## 5. What FU does not do

- It decides no contract and builds no cure: the wait (FV), the admissions
  (FW) and the remedies (FX) are their own orders.
- It writes no cell for KG-051 or KG-072: their cells are in the tree, one
  disabled and red, and FT owns them.
- It does not run the suite's other surviving mutants: that is FL's.

## 6. What must be met first, and what waits for it

**Before FU**: nothing. It is independent of FT.

**FU before**: FV-S1 (KG-063's pin is the cell the wait turns), FW-S1 and
FW-S3 (KG-378's and KG-158's pins).

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `quiet-wrong-residue` from `fc4311c25`, documents only.
Nothing built, run or measured; no item marked.
