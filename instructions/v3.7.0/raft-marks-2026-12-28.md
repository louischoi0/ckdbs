# Raft marks - 2026-12-28

The operator's words of 2026-12-28 (KST), recorded in English. Sections are
appended as words arrive.

## 1. PLAN-AE-001 and PLAN-AE-002 written: a skewed column measured, then column statistics behind the workload

| | |
|---|---|
| **Words** | In a claude.ai session, given in Korean and rendered here. The operator asked whether the optimizer is weak beside Oracle and others, then about CY's S2 and S3. CLA answered from the tree at `6de94af6c`, by reading only, and recommended an order: (1) measure a skewed column first, the index against the walk as well as the join order; (2) if an effect is found, open S2 and carry its estimates to `ADVISE PLAN`'s access path; (3) leave S3 until a real statement with correlated conditions appears. Then: *"Write the milestones in the recommended order. But state that for column statistics gathering, being asynchronous and not affecting the engine's performance is the priority, over accuracy or being real-time."* |
| **Mark** | `[operator]` The orders are written in that sequence. **The gathering of column statistics is asynchronous and does not affect the engine's performance, and this ranks above accuracy and above freshness** (PLAN-AE-002 §0.1). Nothing else is marked: no item of either order, no opening, no push |
| **CLA's reading** | `[design]` (i) the measurement is an exploratory order and the build its follow-up, so `PLAN-AE-001` and `PLAN-AE-002` (`docs/rules/rule-document-ids.md` §2.3); (ii) step 3 is not an order: PLAN-AE-002 §6 states what would reopen CY-S3; (iii) the operator's Korean word for "measuring" the statistics is read as gathering them in the engine, not as PLAN-AE-001's benchmark; (iv) "asynchronous" is read as how a gather runs, not as the engine starting one by itself (PLAN-AE-002-Q5); (v) "not affecting" is put as a bar in PLAN-AE-002-Q1; (vi) W13 (2026-11-18, *"for now"*) stands until PLAN-AE-002 is opened. Each is the operator's to change |
| **Does not settle** | PLAN-AE-001-Q0 to Q4; PLAN-AE-002-Q0 to Q9, of which Q1, Q2 and Q3 would change CY-Q14, CY-Q4 and a gather's reply; whether the engine ever gathers on its own (`docs/pending/statistics-staleness-and-regather.md`); a push to `dev` |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review; the perf archive not read |
| **Recorded at** | this file; the two orders; `instructions/milestones.md`; `index.md`; FF's status header; `docs/inflight/known-gaps.md` KG-277 |

## 2. Who updates a statistic: a setting, the engine by default; and what "asynchronous" means

| | |
|---|---|
| **Context** | CLA had read "asynchronous" as how a gather runs, proposed that only an explicit statement start one (PLAN-AE-002-Q5 (a)), and asked whether that was meant |
| **Words** | Given in Korean and rendered here: *"Updating the statistics must be selectable in the config between two ways, the engine doing it by itself or the user doing it explicitly, and the engine doing it by itself is the default. What I mean by asynchronous is that it is independent of query execution, or that execution must not wait for the statistics update."* |
| **Mark** | `[operator]` **PLAN-AE-002-Q5 (b)**: a setting with two values, the engine's own update the default. **"Asynchronous"**: a query's execution is independent of a statistic's update and never waits for it (PLAN-AE-002 §0.1, R1). This replaces §1's reading (iv), and rules on questions 1 and 2 of `docs/pending/statistics-staleness-and-regather.md` |
| **CLA's reading** | `[design]` (i) the setting covers column statistics and a relation's published object, not the steward's row priors (Q10); (ii) an automatic update moves no captured plan, so the plan contract of CX stands; (iii) a locked object is exempt (R15); (iv) `auto` becomes the shipped default when it is built and PLAN-AE-002's H1 holds, and nothing changes in the engine by this mark; (v) CY-R3 stands in the tree until then |
| **Does not settle** | PLAN-AE-002-Q0 to Q4 and Q6 to Q14, among them when `auto` finds a statistic stale (Q12), which columns it gathers (Q13) and whether it replaces a user's own object (Q14); the opening of either order |
| **Not done** | nothing built; the suite not executed; nothing measured; no `critics-developer` review |
| **Recorded at** | this file; PLAN-AE-002; `docs/pending/statistics-staleness-and-regather.md` and its row in `docs/pending/README.md`; `index.md`; `instructions/milestones.md` |
