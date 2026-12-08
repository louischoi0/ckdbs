# Raft marks - 2026-12-08

The operator's words of 2026-12-08 (KST), recorded in English. Sections
are appended as words arrive; an order's own stage log may carry earlier
marks of the same day.

## 1. WAL-AF-003 written and pushed to `dev`: a run's backlog sync asked for by pages written

| | |
|---|---|
| **Words** | In a claude.ai session, between 09:36 and 10:13 (KST), 00:36 to 01:13 UTC, over CLA's reading of the perf archive's C02 cases for `v3.6.22` and `v3.6.23` (`louischoi0/df-perf-archive` at `85c744b`), all given in Korean and rendered here. (i) 09:36: *"With `checkpoint_spread_percent = 90` it is about +3 % over 50. Is the cause not somewhere else? The total fsync count did fall ... I would like 130K+ by NOPM"*, and *"That the total pages written fell is a good sign. I think there is room to refine the pacing and tune past 130K"*. (ii) 09:44: *"Changing the time-based pacing to one based on the outstanding writes has to be studied"*. (iii) 10:07 and 10:08, as questions: a step's pages cut from 64 to 32, then raised to 96 or 128. (iv) 10:11, to CLA's alternative: *"Keeping the step at 64 and asking for the sync only every 2 steps looks fine"*. (v) 10:13, to CLA's question whether to write this as WAL-AF-003 and push it to `dev`: *"Yes"* |
| **Mark** | `[operator]` **A work order is written for the backlog request made every two steps, the step kept at 64, and pushed to `dev`.** The words open nothing and mark no item. **130,000 NOPM and over at C02 is what the operator wants of this work** |
| **CLA's reading and what CLA did** | `[design]` Word (ii) names a wider study - a run paced by what it has outstanding and not by the clock - and word (iv) its first form, which is what the order builds: the request counted in pages written since the run's last request (`checkpoint_backlog_pages`, 128 being "every 2 steps"), default 64 as today (Q1 and Q2, CLA's proposals, unmarked). The feedback forms are named in the order's §7 as not built. Written as `workorder-wal-af-003-backlog-sync-by-pages.md`, `NNN` 003 because it continues WAL-AF-001's milestone (the data file's sync beside the log). S0 is the interleaved run of `v3.6.22` against `v3.6.23` that the archive's report of 2026-12-08 proposes, since the 18.8 % between them was read on two days. Pushed to `dev` with the hook skipped, documents only: nothing built, the suite not executed, nothing measured, no `critics-developer` review. The order's figures tagged `[computed]` were derived in the session from the archive's raw files by scripts that were not kept; S0 re-derives them. In the same session CLA first named the pool's reclaim as a writer of 450,000 to 790,000 pages a window; the operator's question on the cache hit rate showed that figure to be frames reclaimed, and the dirty pages reclaim wrote are 113 to 8,303 a window (the order's §1.3 item 5) |
| **Does not settle** | whether WAL-AF-003 opens (Q0); its unit, default, base, method, arms and close (Q1 to Q8); whether `v3.6.23`'s drop at C02 is the binary's or the device's; whether WAL-AF-002 is looked at again; the wider study of a run paced by its outstanding writes or by the log's sync length; a push to `main`, a tag or a version |
| **Recorded at** | this file; `workorder-wal-af-003-backlog-sync-by-pages.md`; `index.md`; `milestones.md` |

## 2. A working rule: the perf archive is read before anything is measured again

| | |
|---|---|
| **Words** | In the same claude.ai session as §1, 11:41 (KST), 02:41 UTC, given in Korean and rendered here: *"I am adding a development rule. Edit `CLAUDE.md` with the following and push to `dev`"*, then the rule: *"The db-perf-archive repo is a repo for raising ckdbs's development productivity, and its default is not to measure the same item again. When a version A/B test, a feature spike test, a breakdown of time taken, a breakdown by weights or the like has to be done, first consult db-perf-archive's reports or raw files and keep re-measurement of the same case to a minimum"* |
| **Mark** | `[operator]` **A working rule is added to `CLAUDE.md`: the perf archive's reports and raw files are read first, and a case it already holds is re-measured as little as the question needs** |
| **CLA's reading and what CLA did** | `[design]` Written as one bullet under Working Rules, after the bullet on the archive's scenario weights, and pushed to `dev` with the hook skipped, documents only. Two sentences in it are CLA's and not the operator's: that a figure taken from the archive names its case and the archive's commit, and that it is compared only inside its method - both restate rules already in the file ("Every claim carries its worktree and commit", "A measurement names its method"). The rule changes no gate: a stage's suite, a milestone's close measurement and the time budget stand as written, and where a work order names a measurement the archive already holds, whether the archive's case stands in for it is the operator's to say |
| **Does not settle** | whether an archive case may stand in for a milestone's close A/B (`CLAUDE.md`, Session Workflow step 3); how old or how different in build a case may be and still count as "the same case"; whether `bench/README.md` carries the rule too |
| **Recorded at** | this file; `CLAUDE.md`, Working Rules; `index.md` |

## 3. WAL-AF-003's default: `checkpoint_backlog_pages` = 128

| | |
|---|---|
| **Words** | In a claude.ai session, 13:22 (KST), 04:22 UTC, over CLA's report of WAL-AF-003 and its answer that the every-two-steps request is built as a setting whose default stayed 64, given in Korean and rendered here: *"Read it as a host problem, turn the default on and push to `dev`"* |
| **Mark** | `[operator]` **WAL-AF-003-Q2 is marked (b): the default of `checkpoint_backlog_pages` is 128. S2's reading at 128 is taken as the host's, not the setting's. Pushed to `dev`** |
| **CLA's reading and what CLA did** | `[design]` "On" is read as 128, the operator's "every 2 steps" (§1 word (iv)); 256 stays rejected by H3. Built on `wal-af-003-default-128` from `5b040f182` (`origin/dev`): the server default, the sample config, the manual, `client-manual.md`, `wal.md` §11 item 2 and the config cell; `wal::CheckpointerConfig`'s bare default stays 64. No measurement was made; a `critics-developer` review found no finding. The suite's reading is in the commit message |
| **Does not settle** | a re-measure of 128 at a 600 s window and three reps; 192; a push to `main`, a tag or a version |
| **Recorded at** | this file; `workorder-wal-af-003-backlog-sync-by-pages.md` (Q2, the last Stage log entry); `milestones.md`; `docs/inflight/known-gaps.md` KG-533 |

## 4. PLAN-AA-001 written: a tuple key order over an index probe that pins its whole key

| | |
|---|---|
| **Words** | In a claude.ai session, 17:11 (KST), 08:11 UTC, given in Korean and rendered here: *"Write a milestone for the proposal below"*, followed by CLA's own proposal of 17:09 quoted back whole - the condition (the driving step an index probe, the equalities covering the index's whole key, one order key that is the tuple key, a `LIMIT`), the action (`emit_order` set `kIndexKeyBackward`, or `kIndexKeyForward` ascending, and the sort dropped), the expected effect (about 120 rows a call to about one, the cost no longer growing with a customer's orders) and three points to decide before a build (a stale entry skipped before the `LIMIT` counts, a truncated string key, the `LIMIT` counted after the residual). The proposal came out of CLA's reading of the perf archive's C02 cases (`louischoi0/df-perf-archive` at `59ae64e`) and of `src/exec/step_compiler.cpp` at `9f1ddb36`, asked for by the operator at 17:09: *"How should this be solved? And is KDBS faster all the same because PostgreSQL's plan is poor?"* |
| **Mark** | `[operator]` **A work order is written for the proposal.** The words open nothing and mark no item |
| **CLA's reading and what CLA did** | `[design]` Written as `workorder-plan-aa-001-tuple-key-order-over-an-index-probe.md`, a new id at `001` in a new category, `PLAN`, added to `docs/rules/rule-document-ids.md` §4 with this order (rule 2.1); it follows CV, whose survey set the class aside. The order's Q1 to Q7 are CLA's proposals, unmarked. Two things in it go past the quoted proposal and are CLA's: the ascending direction is left to S0's reading of IX8a under a `LIMIT` (Q2), and a heap relation is included behind its own cells (Q3). Documents only; nothing built, run or measured; no review |
| **Does not settle** | whether PLAN-AA-001 opens (Q0); its form, directions, heaps, string keys, measurement and bar (Q1 to Q7); the category `PLAN` and its scope; a push to `dev` or `main`, a tag or a version |
| **Recorded at** | this file; `workorder-plan-aa-001-tuple-key-order-over-an-index-probe.md`; `index.md`; `milestones.md`; `docs/rules/rule-document-ids.md` §4 |
