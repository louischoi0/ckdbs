# Work order FT - the wrong answers EX found and left: a join over a name dropped after its statement's head, and what the undo walk's comparison still passes

Status: **WRITTEN 2026-12-01, not opened** (`raft-marks-2026-12-01.md` §6),
on the operator's word *"Look at the current known gaps, and write
milestones that correct, improve and fix the quiet-wrong entries, sorted
entry by entry and grouped"* (given in Korean, rendered here). Order 1 of
the five written on that word (FT to FX); `instructions/v3.5.0/known-gaps-coverage.md` §5 holds
the grouping and the sequence. Written by CLA in a Claude Code session on
worktree `quiet-wrong-residue` from `fc4311c25` (`v3.5.3-178-gfc4311c25`,
`origin/dev`), documents only. **Nothing was built, run or measured.** Every
entry of §1 is taken from `docs/inflight/known-gaps.md` at `fc4311c25` and
carries that entry's own verification commit; **none was re-verified in the
session that wrote this order**. **No item of §3 is marked**: each carries
CLA's proposal, and FT-S0 waits for the operator's word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Foreign keys", "Locks", "Page
reclamation";
`docs/inflight/bugs/a-join-over-a-name-dropped-after-its-head-reads-two-catalogs.md`;
`workorder-ex-quiet-wrong-entries.md` §7 (EX-S1, EX-S2, the close);
`docs/spec/ddl-transactional.md` §4, §5a; `docs/spec/txn.md` §3.3, §3.7;
`docs/spec/foreign-keys.md` §4.

## 0. What FT is

Kind: correctness; engine work.

EX (closed narrow 2026-11-30) ran two of its entries red: each answered a
row, or admitted a write, that no serial order gives. One was refused in the
form its rig reached and kept for what the refusal still passes (KG-051);
the other was filed and not fixed (KG-072). They are the two `[quiet-wrong]`
entries of the file that a statement reaches today, so FT is first of the
five.

## 1. The entries, as read in `known-gaps.md` at `fc4311c25`

Reading: `fix` - a change to the engine; `prove` - a cell or a rig that
reaches the window.

| KG | section of `known-gaps.md` | entry | what is left `[quiet-wrong]` | reading | stage |
|---|---|---|---|---|---|
| KG-072 | Locks | A DDL that opens and closes inside one statement leaves that statement's cache window open | a join of the dropped name with a relation written after the drop answers `10,200`, old `t` beside new `u`; its cell is in the tree disabled and red. **Not driven**: an `UPDATE`, a `DELETE`, a `SELECT ... FOR UPDATE`, a statement in an explicit transaction whose earlier statements bound the new relation, a view or a plan resolved in the window, the rolled-back form | fix | FT-S1, FT-S2 |
| KG-051 | Foreign keys | A moved row's undo head is read after the leaf visit, under a view that holds back no floor | a record of another relation's row with the same Keystone id passes `ResolveThroughUndo`'s comparison; the refusal names corruption on a sound volume where a busy answer and a re-check would be correct; two cores have not driven it | fix | FT-S3, FT-S4 |

**Named, not taken as an entry of its own**: KG-086 (a backfill reading a
recycled undo record) is not a wrong answer, as its entry and EX-S1 say, and
carries no `[quiet-wrong]` tag; FT-S4's identity check, if built, is read
against it and its entry rewritten or kept.

## 2. Rules

- **FT-R1.** Each entry ends closed by a change with a cell that is red
  before it, or kept with every form of §1's "not driven" list run and its
  answer recorded. "Read, not run" closes nothing.
- **FT-R2.** A cure that turns the wrong answer into a refusal is preferred
  to one that makes the window smaller (EX-R3), and a new refusal on a read
  is counted before it is built: how often it fires on a workload that
  drops nothing (FT-S0).
- **FT-R3.** No persisted format moves without its own item (FT-Q3), and a
  stage that moves the superblock says so in its record; the close then
  raises `y` (`CLAUDE.md`, Version Management).
- **FT-R4.** No `[quiet-wrong]` item is adopted on a standing go-ahead: each
  is the operator's own mark. EX-R2 said the same and was not met by its
  run; a run that sets this rule aside says so in §3a in those words.
- **FT-R5.** `InRunReclaimTest.ABindPastAGateDefectIsRefusedByTheRootCheck`
  keeps reaching BF-R10's root check. A cure that needs that cell to bind
  another way changes the cell in the same stage and shows, by a mutant,
  that the root check is still what refuses.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FT-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FT-Q0 | Is FT opened, and with what scope? | both entries, S0 first | (b) KG-072 only | - |
| FT-Q1 | The join over a dropped name (KG-072): which of the bug file's three cures. `[quiet-wrong]` | cure 2 where FT-R5 can be met: `ViewFor` takes the fast path only while `Catalog::MemoIsCurrent()` holds, so the name resolves under a view and no read is newly refused. If S0 shows FT-R5 cannot be met, cure 1 (a read's borrow asks what a write's first intention asks; `TxnConflict`, retryable), with S0's count of the refusals it adds | (c) cure 3: the view minted at the head, which moves every autocommit read's snapshot earlier; (d) `ddl-transactional.md` §5a read as admitting the answer, stated there, nothing built | - |
| FT-Q2 | The reverse check's refusal where the head's writer has ended (KG-051): `Corruption` on a sound volume | the check answers busy and re-checks at the writer's decide, which it has already reached; `Corruption` stays for a record that is another row's with no ended writer to explain it | (b) left: the refusal is safe and its text is corrected only | - |
| FT-Q3 | Another relation's record with the same Keystone id (KG-051, and KG-086's residue). `[quiet-wrong]` | S0 first shows whether a statement can reach it at all. If it can: on a heap, the walk compares the record's `target_page_id` and `target_slot` with the row's rowid (no format moves); on a btree, the walk is done under the leaf's hold or the checker's id is held below the mover's, whichever S0 prices lower | (b) a relation oid in the undo record: a persisted format move and a superblock bump; (c) left, with the cell that shows it unreachable | - |

## 3a. Marks

None. No item carries the operator's word.

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FT-S0** | the census: both paths re-read at the opening commit; the forms of KG-072 not driven are driven on `CatalogNameRigTest`'s rig and each answer recorded; a tally of schema-word moves between a statement's head and its bind, read on the suite and on scenario 5 at one core (cure 1's price, FT-R2); whether FT-R5's cell can reach the root check another way; whether any statement reaches KG-051's cross-relation form | KG-072, KG-051 | a table of each form's answer; FT-Q1 and FT-Q3 read against it |
| **FT-S1** | KG-072's cure, as marked | KG-072 | `CatalogNameRigTest.DISABLED_AJoinOverADroppedNameAndARelationWrittenAfterTheDropAnswersNoMixedRow` enabled and green; the one-relation read's cell moved to the answer the cure gives; `ddl-transactional.md` §4 and §5a state it; the bug file deleted |
| **FT-S2** | the forms S0 found wrong or refused with a wrong reason (the rolled-back form's `ERR no sys.tables row for this oid`) | KG-072 | each with a cell red before the change |
| **FT-S3** | the reverse check answers busy and re-checks (FT-Q2), and the interleaving driven by two cores | KG-051 | EX-S1's rig answers the retry's answer and no `Corruption`; a two-core cell on the tree's `TwoCoreRig`, or the stage's record saying why none can stand |
| **FT-S4** | the record's identity past its tuple key (FT-Q3), only if S0 reaches the form | KG-051 (KG-086 read) | a cell red before; `txn.md` §3.7 states what the walk compares |
| **FT-S5** | the close: the suite, the overhead measurement over FT's change, `known-gaps.md`, the owning specs | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FT does not do

- It does not take KG-135 (a stale fetch of a claimed id): EX-S2 drove it by
  nothing, it carries no `[quiet-wrong]` tag in the file, and no seam reaches
  it.
- It does not write the cells for premises that no test holds (FU), price a
  durability wait (FV), or take any contract the operator has yet to mark
  (FW).
- It does not owe EX's unmeasured overhead: `acbb5b13b` to `8b95d4d11` is
  EX's range and is measured apart, first, where FT-S5 has a release build
  (EX's close asks for it).

## 6. What must be met first, and what waits for it

**Before FT**: nothing. S0 re-reads its own entries.

**FT before**: FW-S3 (a positional row after a column change resolves its
relation through the same `ViewFor`), and any order that adds a read path
over the catalog cache.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `quiet-wrong-residue` from `fc4311c25`, documents only.
Nothing built, run or measured; no item marked.
