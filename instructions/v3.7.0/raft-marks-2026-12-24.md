# Raft marks - 2026-12-24

The operator's words of 2026-12-24 (KST), recorded in English. Sections are
appended as words arrive.

## 1. WAL-AI-001: census items A1 to A4 marked as CLA proposed them

| | |
|---|---|
| **Words** | In a Claude Code session, given in Korean and rendered here. Goal run G1798040935977 (run 13 of goal 1796863935153) had stopped at S0 a second time: H2 is refuted and the goal's text told the run to stop there. CLA reported that the next run needs a mark on census items A1 to A4 and a goal text that says to build. Then: *"Mark A1 to A4 as proposed, change the goal's text and run the next run."* |
| **Mark** | `[operator]` **A1 (b), A2 (a), A3 (a), A4 (a)** of `wal-ai-001-s0-census.md` §7. A1 (b): the redo start is held at or below core 0's latest begin record only while an assertion is declared, read after the run's begin record is appended. A2 (a): `W_c` in place of the order's `F_c`. A3 (a): the synchronous publish keeps today's fold. A4 (a): the `own_txn` appender is left as it is. **A run may build the amended design past S0** |
| **CLA's reading** | `[design]` (i) A2 (a) is read with the form of census §8.2 (the word stored only where a transaction ends, starting at 0), since §8.5 states A2 so and that text was what the operator had before them; (ii) the marks lift the S0 stop for the amended design only, the order as written (Q1 (a), `F_c`) stays unbuilt; (iii) merging run 13's documents-only branch into `dev` is read as part of it, so that the items marked are in the tree the next run is cut from. Each is the operator's to change |
| **Does not settle** | Q0 to Q7 of the order as the operator's own marks; whether run 12's unreviewed code (`a88028607` on the local branch `goal/1796863935153/r12`) is the starting point; the readings census §8.5 leaves open (that the durable point is a prefix of the one stream; the trace of a `BTREE_UNLINK` straddling a pending-leaf read); the crash cells S1 owes (§8.4); a tag or a version |
| **Not done** | nothing built; the suite not executed; no review. H1 is unproven until S1's crash cells run |
| **Recorded at** | this file; the census §7; the order's stage log; `index.md` |

## 2. WAL-AI-001: run 14's branch to `dev`, the upgrade-window case accepted

| | |
|---|---|
| **Words** | In a Claude Code session, given in Korean and rendered here. Goal run G1798075849017 (run 14) had built S1 and S2 and read S3 on a local branch. The operator asked for one more review and, if it found no problem, the merge into `dev`. The review (`critics-developer`, `4cf42311c..eca104f2e`, source read, no file changed) found no blocking defect and one item it left to the operator, B1. CLA stopped and asked. Then: *"Accept B1 and merge it into dev."* |
| **Mark** | `[operator]` **B1 is accepted, and `goal/1796863935153/r14` is merged into `dev`** (`85bab4049`). B1: a volume that crashed under an earlier build, in the window where that build freed an unlinked leaf before a loser's terminal record was durable, can keep a rolled-back row when this build first mounts it, where the earlier build refused the mount (`docs/inflight/bugs/mount-undo-refuses-a-stale-page-of-another-class.md`). Read from source, plausible, not reproduced. A clean stop before the upgrade avoids it |
| **CLA's reading** | `[design]` (i) "accept" is read as option (a) of the two put to the operator: the case stands and a tag that claims durability names it, in place of (b), refusing a broken chain past the first page until one clean stop under the new build; (ii) the acceptance covers `dev` and settles nothing about `main`. Each is the operator's to change |
| **Does not settle** | the order's close, a tag or a version; the merge into `main`; the review's B2 (a one-core cell for the landing's page term `P`, the term the uncaught mutant drops and the only term at one core) and B3 (the gate-5 cell checks the gate, not its order), both open; the review's nits |
| **Not done** | the suite not executed on the merge (its build inputs are `eca104f2e`'s, where the run recorded 6,284 run, 0 failed, Debug); B2's cell not written; no measurement beyond the run's |
| **Recorded at** | this file; the order's stage log; `index.md` |
