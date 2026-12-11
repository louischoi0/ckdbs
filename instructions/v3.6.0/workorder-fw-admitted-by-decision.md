# Work order FW - admitted by decision, and the decision is owed: a departure past a bound, a locking read's strength, write skew outside the named units, and a positional row after a column change

Status: **WRITTEN 2026-12-01, not opened** (`raft-marks-2026-12-01.md` §6),
on the operator's word *"Look at the current known gaps, and write
milestones that correct, improve and fix the quiet-wrong entries, sorted
entry by entry and grouped"* (given in Korean, rendered here). Order 4 of
the five written on that word (FT to FX); `instructions/v3.5.0/known-gaps-coverage.md` §5 holds
the grouping and the sequence. Written by CLA in a Claude Code session on
worktree `quiet-wrong-residue` from `fc4311c25` (`v3.5.3-178-gfc4311c25`,
`origin/dev`), documents only. **Nothing was built, run or measured.** Every
entry of §1 is taken from `docs/inflight/known-gaps.md` at `fc4311c25` and
carries that entry's own verification commit; **none was re-verified in the
session that wrote this order**. **No item of §3 is marked.**

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in FT's order. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Assertion admission", "Locking
reads (DC)", "Transactions", "Column slots and `ADD`/`DROP COLUMN` (BW)";
`workorder-ex-quiet-wrong-entries.md` (EX-Q3, EX-Q5, EX-S5);
`workorder-ek-write-skew-outside-named-units.md` (§2's K0 to K3, §7's
verdict); `docs/spec/assertion.md` §5 (AS11); `docs/spec/txn.md` §1, §5;
`docs/spec/alter.md` AL11; `docs/spec/parser-v2.md` I11a;
`manual/sql/sql.md` §5.

## 0. What FW is

Kind: contract first, engine on the mark.

Four entries are wrong answers the engine gives because its rules say to.
EX-S5 and EK stated each in its spec and kept it, on marks that are CLA's
proposals adopted under the auto gate; EX-R1's third state - "marked by the
operator as accepted, in the operator's own words" - is reached by none.
Until it is, each stays in `known-gaps.md` as an open `[quiet-wrong]` entry
whatever its spec says.

FW puts each to the operator once, with its options laid out against the
tree and priced where a price exists, and builds what is marked. Two pairs
share a mechanism, which is why they are one order:

- **A departure checked against a bound.** KG-378 is a departure that raises
  a `SUM` past its upper bound; KG-460's shape 1 is a departure that takes a
  group below a lower bound nobody can declare (EK's K1). Both are
  `ReserveDelete` reserving with no admission against a bound.
- **A locking read's strength.** KG-347 is `FOR UPDATE` as `U`, which admits
  a key share; KG-460's shapes 2 and 4 are held by `FOR UPDATE` only, at the
  price of excluding readers a share strength would admit (EK's K2, a sixth
  lock mode since `S` admits an `UPDATE`'s `U`).

## 1. The entries, as read in `known-gaps.md` at `fc4311c25`

Reading: `mark` - the operator's decision before anything is built; `fix` -
a change to the engine, on the mark.

| KG | section of `known-gaps.md` | entry | the mark that stands, and whose | reading | stage |
|---|---|---|---|---|---|
| KG-378 | Assertion admission | A departure that raises a SUM is never admitted | EX-Q3 (a), restated, no change: CLA's under the auto gate. Admitting the departure narrows AS11 | mark, fix | FW-S1 |
| KG-460 | Transactions | Write skew outside the named units is admitted at both levels, with no refusal | the standing ruling (`txn.md` §1: no `SERIALIZABLE`; write skew closed by named units) is the operator's; EK-Q0 to EK-Q5 are CLA's under the auto gate. Not built: a lower bound on an assertion's group, a share-strength locking read, a level | mark, fix | FW-S1, FW-S2 |
| KG-347 | Locking reads (DC) | `FOR UPDATE` takes `U`, which is PostgreSQL's `FOR NO KEY UPDATE` | DC-Q1 (a) as DC marked it; EX-Q3 (a), restated, CLA's under the auto gate. `FOR SHARE`, `FOR KEY SHARE` and `FOR NO KEY UPDATE` are refused by name | mark, fix | FW-S2 |
| KG-158 | Column slots and `ADD`/`DROP COLUMN` (BW) | A positional `INSERT` written before a column change is caught by its count only in part | EX-Q5, the entry kept: CLA's under the auto gate. The cures left are each a change to the SQL surface | mark, fix | FW-S3 |

## 2. Rules

- **FW-R1.** Each entry ends in one of two states: closed by a change with a
  cell that is red before it (FU-S3's pin, turned), or accepted in the
  operator's own words, quoted in §3a - and then the entry is deleted from
  `known-gaps.md`, its number retired in `instructions/v3.5.0/known-gaps-coverage.md`, the
  decision standing in its spec. A mark that is CLA's under any gate moves
  no entry out of the file.
- **FW-R2.** No `[quiet-wrong]` item is adopted on a standing go-ahead: FW-Q1
  to FW-Q5 are the operator's own marks (FT-R4's terms).
- **FW-R3.** A cure refuses what was admitted; it never admits what was
  refused. A statement refused after FW that was accepted before it is
  listed, with its refusal's code and byte, in the stage's record and in the
  manual's migration notes.
- **FW-R4.** D1 stands: FW opens no isolation level (EK-R6). K3 is not a
  candidate of this order.
- **FW-R5.** Nothing new is reserved lightly: a spelling FW admits
  (`FOR SHARE`, a lower bound in an assertion's `CHECK`) is first read
  against `parser-v2.md`, and `kFingerprintVersion` moves only per `fingerprint.hpp`'s
  bump rule.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FW-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FW-Q0 | Is FW opened, and how far? | S0 only: the options laid out and priced, then the stop | (b) S0 and the stage the operator names | - |
| FW-Q1 | A departure that raises a `SUM` past its bound (KG-378). `[quiet-wrong]` | the departure is admitted against the bound where the assertion's `SUM` column can hold a negative value (how the build knows that is S0's to read), so `COUNT` and a `SUM` that cannot fall pay nothing; AS11 narrowed in `assertion.md` §5 | (b) a `SUM` assertion over a column that can hold a negative value is refused at `CREATE ASSERTION`; (c) accepted as it is, in the operator's words | - |
| FW-Q2 | A lower bound on an assertion's group (KG-460 shape 1, EK's K1). | built with FW-Q1 (a) if that is marked: the same admission, the bound turned around, closing shape 1 for every writer | (b) not built: the complement's upper bound stays the recipe, its one-literal limit stated | - |
| FW-Q3 | `FOR UPDATE`'s strength (KG-347). `[quiet-wrong]` | accepted as it is, in the operator's words: `U` is the mode a row `UPDATE` needs, and a client that needs the parent held against a child's `INSERT` is given a spelling by FW-Q4, not a silent change of this one | (b) `FOR UPDATE` takes `X` (DC-Q1 (b)), which blocks every foreign key check on the row for the claim's length | - |
| FW-Q4 | A share-strength locking read (KG-460 shapes 2 and 4, EK's K2) and a key-share-excluding one (KG-347). | not opened unless S0 measures a workload that pays `FOR UPDATE`'s exclusion among its readers (EK-Q4 (a)'s condition); S0 lays out the sixth mode's compatibility row and every lock table it touches | (b) `FOR SHARE` built; (c) `FOR SHARE` and a strength that excludes a key share | - |
| FW-Q5 | A positional `INSERT` after a column change (KG-158). `[quiet-wrong]` | a positional row is refused on a relation any `DROP COLUMN` has changed, its code named by `status.hpp`'s test and its text naming the column list as the form to use; a relation never dropped from is untouched. S0 counts the positional `INSERT`s in the suite, the scenarios and the manual that this refuses | (b) a described shape for prepared positional text, refused when the relation's column set differs; (c) accepted as it is, in the operator's words || (c), the operator's words (2026-12-09, §3a) |

## 3a. Marks

- **FW-Q5: (c), accepted as it is; KG-158 closed** - the operator,
  2026-12-09 (the instruction of goal run G1796830201026): "rows always
  read against the current column list, DROP or not (dev's rule, BW-Q9
  kept). Run 1's refusal (212e2194a) must not land: revert it where dev
  holds it. Close KG-158 by the operator's word (FW-Q5 3a, AL11, entry
  deleted, number retired)." It replaces the same day's earlier mark, (a)
  as an interim behaviour. The refusal goal run G1796779690596 built
  (`212e2194a`, `RefusePositionalRowsAfterADrop`) is reverted by goal run
  G1796830201026: its dispatcher check, and the ten cells it turned, back
  to their text at `212e2194a^`. By FW-R1 the entry is deleted from
  `known-gaps.md`, its number retired in
  `instructions/v3.5.0/known-gaps-coverage.md`, and the decision stands in
  `docs/spec/alter.md` AL11. FU-S3's `Kg158Pins*` cells hold the admitted
  rows as the contract.

No other item carries the operator's word.

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FW-S0** | the census: each path re-read at the opening commit; FW-Q1's set of assertions that would pay the departure's admission, and its cost per `DELETE` measured against a spike; the sixth lock mode's compatibility row; FW-Q5's count of refused statements | all of §1 | one table an item; the stop for the operator's marks |
| **FW-S1** | departures against a bound, as marked | KG-378, KG-460 (shape 1) | FU-S3's pin turned to a refusal; a lower bound's cells if FW-Q2 (a); `assertion.md` §5 |
| **FW-S2** | locking read strengths, as marked | KG-347, KG-460 (shapes 2, 4) | `txn.md` §5 and `manual/sql/sql.md` §5 state what each spelling holds; cells per strength if one is built |
| **FW-S3** | the positional row, as marked | KG-158 | FU-S3's three pins turned to refusals, or the entry accepted; `alter.md` AL11 |
| **FW-S4** | the close: the suite, the overhead measurement over FW's change, `known-gaps.md`, the retired numbers | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close". A stage whose item is marked "accepted" lands as
documents and says so.

## 5. What FW does not do

- No `SERIALIZABLE`, no third level (FW-R4).
- No predicate lock outside a tuple key window: KG-460's shape 3 outside a
  unique index stays held by the recipe, and FW-S2's record says so.
- It does not take `PURGE DROPPED COLUMNS`' hold (KG-465): FX's.
- It does not take KG-384's eight unmarked AR0 decisions: none of the eight is one of AR0's three `[quiet-wrong]` marks,
  which the operator has marked (`instructions/v3.0.0/raft-marks-2026-09-29.md` §3).

## 6. What must be met first, and what waits for it

**Before FW**: FU-S3 for FW-S1 and FW-S3 (the pins); FT-S1 for FW-S3 (the
row's relation resolves through the name window FT closes). FW-S0 needs
neither.

**FW before**: nothing in this set.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `quiet-wrong-residue` from `fc4311c25`, documents only.
Nothing built, run or measured; no item marked.
