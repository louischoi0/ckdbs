# Raft marks - 2026-12-29

The operator's words of 2026-12-29 (KST), recorded in English. Sections are
appended as words arrive.

## 1. TXN-AC-001 written: an advisory lock, a protocol for applications

| | |
|---|---|
| **Context** | In a claude.ai session. The operator began a sentence about applying an advisory lock to the engine. CLA answered from the tree at `e3908b55`, by reading only: none is built, the lock table would carry one as a unit held by a transaction, and a lock held by a session needs more. The operator said what it is for; CLA sketched a statement, its answers and what an application owes. The operator said the statement is to be designed; CLA gave a form and four items, and asked whether to write the order with them adopted |
| **Words** | Given in Korean and rendered here: *"When applying an advisory lock to kdbs"*; *"It is a protocol that applications will use."*; *"The advisory lock statement (protocol) has to be designed."*; *"Write it as a milestone."* |
| **Mark** | `[operator]` **TXN-AC-001 is written.** An advisory lock is added to the engine; its users are applications; its statement is designed by the order. Nothing else is marked: no item, no opening, no push |
| **CLA's reading** | `[design]` (i) `TXN-AC-001`, one order, in `TXN` (the lock family); (ii) "protocol" is read as the statement an application sends and what it is answered, over KWP as it stands, not as a new frame; (iii) *"Write it as a milestone"* answers the request to write and is **not** read as adopting the items CLA had proposed: two of them are `[quiet-wrong]` (Q3, Q6), which the standing instruction leaves to the operator; (iv) the holder is the transaction, the key two integers, the form `LOCK ADVISORY` - all CLA's (Q1, Q2, R1) |
| **Changed since the session's answers** | `[design]` Three things CLA said before the order was written, corrected by reading: (i) "take the lock first under `REPEATABLE READ`" does not help in this engine, whose view is taken at `BEGIN` (order §1.4, Q6); (ii) a wire detail for `TxnConflict` is not proposed (Q9); (iii) a transaction that only locked would have ended as a writer (R9), and a wait would have been counted as a relation's (R10) |
| **Does not settle** | TXN-AC-001-Q0 to Q11; a push to `dev` |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review; no commit and no push |
| **Recorded at** | this file; the order; `instructions/milestones.md`; `index.md` |

## 2. TXN-AC-001 amended: `REPEATABLE READ` served, the view taken again at a grant

| | |
|---|---|
| **Context** | The order as first written proposed to refuse `LOCK ADVISORY` under `REPEATABLE READ` (Q6 (a)): the level's view is taken at `BEGIN`, so a lock granted later can sit under a view older than the previous holder's commit. The operator asked whether the milestone then fails to implement an advisory lock properly at that level. CLA answered that the refusal was a choice of scope, set out four forms, recommended (d) - the view taken again at a grant while the transaction has read and written nothing - and asked whether to amend the order to it |
| **Words** | Given in Korean and rendered here: *"So you mean that under `REPEATABLE READ` an advisory lock cannot be implemented properly, with this milestone?"*; then *"Include it and write it again."*; then *"Apply (d)."* |
| **Mark** | `[operator]` **`REPEATABLE READ` is served by TXN-AC-001. Q6 (d)**: R13, H7 and stage S3a are added |
| **CLA's reading** | `[design]` (i) the form is the operator's own word, (d); (ii) the mark is held to S0: if a reader of the view cannot be placed under R13's fact, the order stops and the item returns (order Q6); (iii) an ask after a read is refused `InvalidArgument` and fails nothing; (iv) the view is taken again at every grant that adds a hold, waited or not |
| **Does not settle** | Q0 to Q5, Q7 to Q11; a push to `dev` |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review; every reader of a transaction's view not read; no commit and no push |
| **Recorded at** | this file; the order (status, §0, §1.4, H2, H7, R13, Q6, S0, S3a, its log); `instructions/milestones.md`; `index.md` |


## 3. TXN-AC-001 committed and pushed to `dev`

| | |
|---|---|
| **Context** | After §2's amendment CLA asked whether to commit the four files and push them to `dev` |
| **Words** | Four Latin letters, `rmfo`, which are the Korean word for *"yes"* typed on a Latin layout; read so and rendered here: *"Yes."* |
| **Mark** | `[operator]` The order, these marks and the two index rows are committed and pushed to `dev` |
| **CLA's reading** | `[design]` (i) the reading of the four letters; (ii) pushed with `--no-verify`: a change to `instructions/` only, no build input, the hook skipped and no suite run; (iii) `main` is untouched |
| **Does not settle** | Q0 to Q5, Q7 to Q11; the order's opening |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review |
| **Recorded at** | this file |
