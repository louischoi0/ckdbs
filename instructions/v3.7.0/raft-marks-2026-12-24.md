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
