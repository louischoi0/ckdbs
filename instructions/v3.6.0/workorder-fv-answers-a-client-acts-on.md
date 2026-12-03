# Work order FV - answers a client acts on: a read and a refusal that name a commit a crash would take back, and a key order that is not commit order

Status: **WRITTEN 2026-12-01, not opened** (`raft-marks-2026-12-01.md` §6),
on the operator's word *"Look at the current known gaps, and write
milestones that correct, improve and fix the quiet-wrong entries, sorted
entry by entry and grouped"* (given in Korean, rendered here). Order 3 of
the five written on that word (FT to FX); `instructions/v3.5.0/known-gaps-coverage.md` §5 holds
the grouping and the sequence. Written by CLA in a Claude Code session on
worktree `quiet-wrong-residue` from `fc4311c25` (`v3.5.3-178-gfc4311c25`,
`origin/dev`), documents only. **Nothing was built, run or measured.** Every
entry of §1 is taken from `docs/inflight/known-gaps.md` at `fc4311c25` and
carries that entry's own verification commit; **none was re-verified in the
session that wrote this order**. **No item of §3 is marked.**

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in FT's order. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Transactions";
`instructions/v3.5.0/workorder-eq-commit-that-wrote-nothing.md` (EQ-R2);
`instructions/v3.5.0/workorder-el-commit-outcome-and-at-most-once.md` (§2.2 item 1, E2, EL-Q7);
`workorder-ex-quiet-wrong-entries.md` (EX-Q2, EX-S5);
`instructions/v3.5.0/workorder-ei-atomic-commit-across-services.md` (EI-S0);
`instructions/v3.5.0/workorder-ej-change-feed-and-standby.md` (written, not opened);
`docs/spec/txn.md` §1; `docs/spec/client-manual.md` §3;
`docs/spec/heap-and-tuple.md` §4.1, §4.1a.

## 0. What FV is

Kind: contract and engine; a measurement before any code.

Three entries are tagged `[quiet-wrong]` "for a client that acts on it": the
engine's answer is the one its rules give, and a client that reads more into
it than the rules promise acts on something false with no error. Two are one
gap reached two ways - at `group` and `relaxed` a commit is published at its
append, before its sync, so an autocommit `SELECT` (KG-063) and a unique
key's refusal (KG-458) can each tell a client of a commit that a crash then
undoes. The third is an order a client assumes and the engine never gave:
issued tuple keys follow the issue cursor, not commit order (KG-459).

For the first two the cure is known and unpriced: the reply waits for the
durable point, as EQ-R2's two forms already do. EX-Q2 (a) and EL-Q7 (a) each
put that wait to the operator; neither is marked by the operator, and EX-Q2
(b) - the contract stated in `txn.md` §1 - stands as CLA's proposal adopted
under the auto gate.

## 1. The entries, as read in `known-gaps.md` at `fc4311c25`

Reading: `measure` - a figure to take; `mark` - the operator's decision
before anything is built; `fix` - a change to the engine, on the mark.

| KG | section of `known-gaps.md` | entry | what the entry leaves | reading | stage |
|---|---|---|---|---|---|
| KG-063 | Transactions | An autocommit `SELECT` can answer a commit a crash would lose | the wait (EX-Q2 (a)) not built and not priced; no cell drives the read across a crash (FU-S3 writes it) | measure, mark, fix | FV-S0, FV-S1 |
| KG-458 | Transactions | A unique key's refusal can answer a commit a crash would lose | E2, a refusal that waits for the holder's durability, not built (EL-Q7 (a)); at `strict` above one core the refusal already waits | measure, mark, fix | FV-S0, FV-S2 |
| KG-459 | Transactions | A relay that reads a table in tuple key order from the highest key it has seen can skip a committed row | nothing in the engine gives a reader commit order; EJ's feed is the order that would. A hashed or embedded primary key's id orders nothing | mark | FV-S3 |

## 2. Rules

- **FV-R1.** The wait is priced before it is put to the operator: FV-S0's
  figures are in a results file under `bench/`, measured in `build-release`
  by `bench/README.md`'s rules, the last run of each repeated cell
  collecting its waits.
- **FV-R2.** A reply held for durability waits only for the LSN it reveals:
  an autocommit read for its view's `snapshot_lsn`, a refusal for the
  holder's commit LSN. A reply that reveals nothing above the durable point
  waits for nothing and asks no sync of its own.
- **FV-R3.** `relaxed` is stated, not changed: its `COMMIT` waits for
  nothing by contract (`wal.md` §1), so a read or a refusal at `relaxed`
  waits for nothing either, and `txn.md` §1 says so beside whatever FV
  builds for `group` and `strict`.
- **FV-R4.** No second name for an existing quantity (`CLAUDE.md`, Working
  Rules): if the wait is made a choice, the choice is the durability level
  the session already has, not a new setting, unless the operator marks a
  setting in FV-Q1's words.
- **FV-R5.** No `[quiet-wrong]` item is adopted on a standing go-ahead:
  FV-Q1 and FV-Q2 are the operator's own marks (FT-R4's terms).
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FV-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FV-Q0 | Is FV opened, and how far? | S0 only: the price, then the stop for FV-Q1 and FV-Q2 | (b) S0 and S3 (documents); (c) whole | - |
| FV-Q1 | An autocommit `SELECT` at `group` and `strict` (KG-063). `[quiet-wrong]` | the operator's, on S0's figures. CLA's reading: (a) the reply waits for its view's `snapshot_lsn` to be durable (FV-R2), which binds only a read that follows an unsynced commit; proposed where S0 shows the read's p99 beside a writer moving by less than the cell's run-to-run spread | (b) the contract as EX-S5 stated it, now in the operator's words, and the entry moved to `txn.md` §1; (c) the wait for a session that asks it, the spelling the operator's | - |
| FV-Q2 | A unique key's refusal at `group` (KG-458): E2. `[quiet-wrong]` | the same reading as FV-Q1 on S0's figures: the refusal waits for the holder's durable point, as it does at `strict` above one core | (b) the remedy stays the client's (`READ ONLY` transaction after the refusal, `client-manual.md` §3) and the entry is moved there | - |
| FV-Q3 | Commit order for a relay (KG-459). | nothing built here: the manual's outbox recipe (a state column claimed, or published rows deleted; never a key mark) is the contract, FU-S3's cell pins the skip, and EJ's feed owns the order | (b) a commit-ordered value a reader can resume from, as an order of its own before EJ; (c) EJ opened for its feed stage | - |

## 3a. Marks

None. No item carries the operator's word.

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FV-S0** | the price. Both paths re-read at the opening commit. Measured at `group` and `strict`, one core and above: an autocommit point read alone, beside a committing writer, and the same with a spike that holds the reply on FV-R2's wait; a unique refusal beside a holder whose sync is in flight, with and without the wait; how many replies in scenario 5 reveal an LSN above the durable point | KG-063, KG-458 | a results file; FV-Q1 and FV-Q2 put to the operator with it. **The spike is not landed** |
| **FV-S1** | the autocommit read's wait, as marked | KG-063 | FU-S3's pin turned: the read across a crash answers only what the mount keeps; `txn.md` §1 states it |
| **FV-S2** | E2, as marked | KG-458 | EL-S0's cell turned: the refusal at `group` is not answered before the holder's sync; `client-manual.md` §3 states it |
| **FV-S3** | commit order, as marked | KG-459 | `manual/` and `heap-and-tuple.md` §4.1 state what a key mark does not order; the entry moved to its spec or kept with its mark |
| **FV-S4** | the close: the suite, the overhead measurement over FV's change, `known-gaps.md` | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close". A stage whose item is marked (b) lands as documents and
says so.

## 5. What FV does not do

- It builds no change feed, no standby and no commit-ordered column: EJ's.
- It builds no engine token for at-most-once (E3): EL-Q2 (a) left it
  unopened.
- It does not change when a commit is published, or what `relaxed` loses.
- It does not take write skew (FW) or the segment roll's commit stall (FX).

## 6. What must be met first, and what waits for it

**Before FV**: FU-S3 for FV-S1 (the pin the wait turns). FV-S0 needs
nothing but a release build.

**FV before**: nothing in this set. EJ, when opened, reads FV-S3's record.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-12-01

Written on worktree `quiet-wrong-residue` from `fc4311c25`, documents only.
Nothing built, run or measured; no item marked.
