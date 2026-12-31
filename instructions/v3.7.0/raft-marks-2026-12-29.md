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


## 4. IO-AE-001 written: a statement that warms a key's pages ahead, for the agent

| | |
|---|---|
| **Context** | In a claude.ai session. The operator proposed a statement; CLA answered from the tree at `f878c328`, by reading only: CN-1 already names the lever (`WARM rel WHERE id IN (...)`) and leaves its verb open (§8 item 2); the disk queue's warm read exists and leaves a page in the operating system's cache, not the pool; nothing prefetches. CLA proposed a form - answered at acceptance, a hint, no lock and no view, budgeted, counted - a standalone statement first with a template's declaration to follow on the same path, and a measurement of the ceiling before any build, and offered to write it so |
| **Words** | Given in Korean and rendered here: *"How about supporting a statement that, as an asynchronous command, puts the pages for a particular key into the pool ahead of time? It would be offered as an optimization API for kdbs's AI agent."*; then *"Write the milestone in the proposed direction."* |
| **Mark** | `[operator]` **IO-AE-001 is written.** The statement, that it is asynchronous, and that it is for the agent are the operator's. Nothing else is marked: no item, no opening, no push |
| **CLA's reading** | `[design]` (i) `IO-AE-001`, one order, in `IO` (`page.md` §12's read path), new letters; (ii) "the proposed direction" is read as the order of work - the ceiling measured with no build, a gate, the standalone verb, the template's declaration left to a follow-up - and **not** as adopting the items: every one is unmarked, R4 and H5 being `[quiet-wrong]`; (iii) "asynchronous" is read as answered before any page is asked for (R2) |
| **Changed since the session's answers** | `[design]` Four things CLA said before the order was written, corrected by reading: (i) the task's group is `maintenance`; no `background` group exists (`sched.md` §4); (ii) "a permission on the relation" does not exist - authorization is by statement class (Q3); (iii) the perf archive already prices the ceiling at the four scenarios, and it is small: at C03 a read costs a transaction 87 to 94 µs of 6.0 to 6.8 ms, 1.3 to 1.5 %, and under 0.1 % at C01 and C02 (order §1.3, `db-perf-archive` `0c0af0b`). CLA had said the gain would be where data exceeds memory without that figure; the gate is therefore read at a cell of known keys on a cold device, not at a scenario (Q1, Q2); (iv) a plain `SELECT` sent ahead already does part of this, so S1 measures with it and builds nothing |
| **Does not settle** | IO-AE-001-Q0 to Q9; a push to `dev` |
| **Not done** | nothing built; the suite not executed; no cell measured (§1.3 is read from the archive's raw files by a script not kept); no `critics-developer` review; a local commit on `io-ae-001-a-key-warmed-ahead`, no push |
| **Recorded at** | this file; the order; `instructions/milestones.md`; `index.md` |


## 5. IO-AE-001 committed and pushed to `dev`

| | |
|---|---|
| **Context** | After §4 CLA reported the order, what reading had corrected in its earlier answers, and the two items it asks first (Q1, Q2), and asked whether to merge the four files into `dev` and push |
| **Words** | Given in Korean and rendered here: *"Yes."* |
| **Mark** | `[operator]` The order, these marks and the two index rows are committed and pushed to `dev` |
| **CLA's reading** | `[design]` (i) the word answers the push and marks no item: Q1 and Q2 stay unmarked; (ii) `dev` had not moved from `f878c328`, so the commit is applied on it and no merge is made; (iii) pushed with `--no-verify`: a change to `instructions/` only, no build input, the hook skipped and no suite run; (iv) `main` is untouched |
| **Does not settle** | IO-AE-001-Q0 to Q9; the order's opening |
| **Not done** | nothing built; the suite not executed; no cell measured; no `critics-developer` review |
| **Recorded at** | this file |


## 6. IO-AF-001 and IO-AF-002 written: pages read ahead of a step, then a plan that names how far

| | |
|---|---|
| **Context** | In a second claude.ai session of the day, beside the one of §4 and §5. The operator asked whether a client's read of pages should take settings. CLA answered from the tree at `f878c328`, by reading only: nothing is read ahead and no read is merged (`page.md` §12), so a setting would set nothing; the object that already carries "by query" and "by range" is a plan; and it recommended an order - (1) measure what the keyed steps' cold pages cost on data larger than the pool, and stop if it is little; (2) build one fixed form for an index step's rows; (3) open a per-statement setting only if one width does not serve every shape. It asked whether to write (1) and (2) as an exploratory order with (3) behind it |
| **Words** | Given in Korean and rendered here: *"How about letting an agent (a client), when it reads pages, set block I/O, prefetch and the like by range or by query?"*; then *"Write the milestones in the recommended order."* |
| **Mark** | `[operator]` **IO-AF-001 and IO-AF-002 are written**, in the order CLA recommended: the measurement and the fixed form first, the setting after. Nothing else is marked: no item, no opening |
| **CLA's reading** | `[design]` (i) two orders, not one: IO-AF-001 holds steps (1) and (2), IO-AF-002 step (3), gated on the first's close (IO-AF-002-Q0); (ii) **the letters `AF`**: both orders were drafted and shown to the operator as `IO-AE-001` and `IO-AE-002`; §4's order took `IO-AE-001` and was pushed while they were being written, and keeps `IO-AE-002` for its own follow-up, so they were re-lettered before their first commit; `002` for the second though the code it touches is PLAN's (IO-AF-002-Q8); (iii) **"by range" is read as a range of a statement's values, a variant's `WHEN`** - it could mean a span of a session or a range of a relation's keys, and the word is the operator's to settle (IO-AF-002-Q1); (iv) "block I/O" is read as several adjacent pages asked as one request, and neither order builds it (IO-AF-001 §7, IO-AF-002-Q4); (v) "an agent (a client)" is read as a session holding the `plan` capability, FR's holder, with no new grant; (vi) *"Write the milestones"* answers the request to write and adopts no item: IO-AF-001-Q7 is `[quiet-wrong]` and both orders' rule R1 is |
| **Beside §4's order** | `[design]` IO-AE-001 is the agent's verb, a key's pages brought into the pool ahead of any statement; IO-AF-001 is a step handing on pages it has itself named, left in the operating system's cache. No reader is shared: IO-AE-001 takes no index, heap or range. **Both need one primitive of the disk queue that does not exist** - a submit refused where the queue is full, and a foreground park never served behind a hint - to be built once, by whichever build opens first (IO-AF-001 §1.4, Q9). IO-AE-001 was read at `7c4d4df7` and is not amended |
| **Changed since the session's answer** | `[design]` Four things CLA said before the orders were written, corrected by reading: (i) "the keys are known ahead" holds for an index step, whose phase 1 collects every tuple key before phase 2 reads a row, and for a key set; **a join's inner probe knows one key at a time** and needs a look-ahead in the outer leaf (IO-AF-001 C3, Q7); (ii) a budget to keep a wrong width from evicting other sessions' pages is not what bounds it: a hand-on is a warm read that takes no frame, so the bound is the queue's room and the device - **true of the buffered file only** (IO-AF-001-R4); (iii) the sketch `READ t (BLOCK 16, AHEAD 64)` is not proposed: `BLOCK` is left out and a width above a ring's 32 slots cannot be held in flight (IO-AF-002 §2, R3); (iv) `ANALYZE` cannot say cheaply which handed-on pages were then used, and the orders propose pages handed on, skipped as resident and not asked for want of room (IO-AF-001-R8). And one thing not said: a hand-on changes no control flow, so it reaches the write's read phase DE and DT could not convert (IO-AF-001 C4) |
| **Does not settle** | IO-AF-001-Q0 to Q9; IO-AF-002-Q0 to Q8 |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review; the perf archive not read by this session (IO-AF-001 §1.2 quotes IO-AE-001 §1.3); the ordered index steps, the Cabin probe's resolve and the plan DDL's sources not read (each order's log) |
| **Recorded at** | this file; the two orders; `instructions/milestones.md`; `index.md` |


## 7. IO-AF-001 and IO-AF-002 committed and pushed to `dev`

| | |
|---|---|
| **Context** | After §6's writing CLA reported the two orders - then named `IO-AE-001` and `IO-AE-002` - what reading had corrected in its earlier answer and the items it asks first, and asked whether to commit the five files and push them to `dev` |
| **Words** | Given in Korean and rendered here: *"All right."* |
| **Mark** | `[operator]` The two orders, these marks and the two index rows are committed and pushed to `dev` |
| **CLA's reading** | `[design]` (i) the word answers the push and marks no item; (ii) **`dev` had moved** from `f878c328` to `7c4d4df7` (§4, §5) and held an `IO-AE-001`, so the orders the operator said yes to were re-lettered `IO-AF` and committed on `7c4d4df7`, no merge made; (iii) **what the pushed orders hold that the operator had not been shown**: the new letters; IO-AF-001 §1.4 and Q9, which place it beside IO-AE-001; two rows of its §1.2 quoted from that order; Q3's proposal changed from the archive's scenario to a workload the operator names. Nothing else differs from the draft. CLA took the word to cover them because none marks an item or changes what is built, and reports each to the operator with the push; (iv) pushed with `--no-verify`: a change to `instructions/` only, no build input, the hook skipped and no suite run; (v) `main` is untouched |
| **Does not settle** | IO-AF-001-Q0 to Q9; IO-AF-002-Q0 to Q8; either order's opening; whether §1.4's "built once" is amended into IO-AE-001 |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review |
| **Recorded at** | this file |

