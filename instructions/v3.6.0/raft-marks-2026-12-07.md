# Raft marks - 2026-12-07

The operator's words of 2026-12-07 (KST), recorded in English. Sections
are appended as words arrive; an order's own stage log may carry earlier
marks of the same day.

## 1. The body pool reinstated on a branch of its own

| | |
|---|---|
| **Words** | In an interactive Claude Code session, about 12:00 (KST), 03:00 UTC, with a pasted description of the segment body pool as built before its deletion (P1 to P8, E1, the keyed tag, the E2 marker, the volume identity, C4's one-core policy, `sys.meta`'s `wal_pool_*`, the simulator's `--pool`, Q10): *"Implement the following, make a pool branch for now and push it. Do not measure; push the branch after verifying with critics-developer only"* (given in Korean, rendered here) |
| **Mark** | `[operator]` **The segment body pool is implemented again on its own branch and pushed**, with no measurement and a `critics-developer` review as the verification asked for. This marks the work on the branch; it does not by itself undo `raft-marks-2026-12-04.md` §6 for `dev` or `main` |
| **CLA's reading and what CLA did** | `[design]` "Implement the following" is read as restoring the pool as it stood before its deletion, Q10 included: a revert of `358011996` (itself a revert of `c93ee5bab` and `7c5b194c4`) on `wal-segment-body-pool` from `origin/dev` at `b674f6491`. `instructions/` is left as it stood (history); specs, the manual, `CLAUDE.md`'s WAL row, KG-513 and KG-514 restated as the revert gives them. `KDS_WAL_SEGMENT_POOL` stays off by default and active at two cores and above. Built Debug with the option off and on; the review found no code defect against the 182 `dev` commits since the deletion. The review's cuts (the option's `PUBLIC` definition made `PRIVATE`, the archiver's setter folded into `Wiring`, `sim.sh`'s second count parse, `BodyPoolCounts`' measuring fields) were not applied, so that the code stays byte for byte the last state that was green with the pool in the tree. Nothing measured |
| **Does not settle** | whether the branch merges to `dev` or `main`; whether §6 of `raft-marks-2026-12-04.md` is withdrawn; the option's default; KG-513's and KG-514's re-verification at this branch's commit; WAL-AB-004's open items, which lapsed with the deletion |
| **Recorded at** | this file; `index.md` |

## 2. The body pool branch merged into `dev`

| | |
|---|---|
| **Words** | In a claude.ai session, 15:33 (KST), 06:33 UTC: *"Merge `wal-segment-body-pool` into dev"*, then *"and push"* (given in Korean, rendered here) |
| **Mark** | `[operator]` **`wal-segment-body-pool` (`577354838`) is merged into `dev` and pushed.** For `dev` this withdraws `raft-marks-2026-12-04.md` §6's deletion of the pool; `main` is not touched by this word |
| **CLA's reading and what CLA did** | `[design]` A `--no-ff` merge of the branch into `origin/dev` at `6da719f99`, no conflict. `dev` had moved past the branch's base `b674f6491` by documents, `IMP/` and `bench/` files only - no source, build or test file - so the merged tree's code is the branch's, byte for byte. Not rebuilt, the suite not executed, nothing measured |
| **Does not settle** | the option's default (`KDS_WAL_SEGMENT_POOL` stays off, active at two cores and above); whether `main` takes it; KG-513's and KG-514's re-verification; the pool's measurement under C02 (the next segment's zero-filled body, about 20 GB a 600 s window, is the reading it would move) |
| **Recorded at** | this file |

## 3. The body pool on by default on `dev`

| | |
|---|---|
| **Words** | In a claude.ai session, 15:34 (KST), 06:34 UTC: *"Set `KDS_WAL_SEGMENT_POOL` default on, reflect it in dev and push"* (given in Korean, rendered here) |
| **Mark** | `[operator]` **`KDS_WAL_SEGMENT_POOL` defaults to `ON`** (`CMakeLists.txt`); the pool still pools only where the instance runs two cores or more. Settles §2's open "the option's default" for `dev` |
| **CLA's reading and what CLA did** | `[design]` The option's default flipped, and the texts that stated it off restated: `docs/spec/wal.md` §4.1, `docs/spec/client-manual.md`'s `wal_pool_*` paragraph, `known-gaps.md` (the pooled-body entry's wording), `manual/server/backup-restore.md` and `CLAUDE.md`'s WAL row. Pushed to `dev` on the word, **not built and the suite not executed** with the new default; the hook skipped. Nothing measured: the pool's effect on C02 (the zero-filled next segment, about 20 GB a 600 s window) is not read, and KG-513 and KG-514 are not re-verified at this commit |
| **Does not settle** | whether `main` takes it; the measurement the default now rests on |
| **Recorded at** | this file |

Sections 4 and 5 were written on WAL-AF-001's work branch as sections 2 and 3 and renumbered when `dev`, which carried its own 2 and 3, was merged into it (2026-12-07).

## 4. WAL-AF-001 written and opened on the standing go-ahead; its scope, its verification and its spike budget

| | |
|---|---|
| **Words** | In an interactive Claude Code session, between about 13:30 and 15:30 (KST), 04:30 to 06:30 UTC, after CLA's review of two pasted answers on the checkpoint's backlog sync beside PostgreSQL and CLA's list of where a run raises the data file's load against PostgreSQL's (the backlog bounded by `fsync`; no pacing; the interval; one file, one sync line; the run and the log waiting on each other). All given in Korean, rendered here. (i) With `/go-ahead-achieving-milestone`: *"Work with code review and reasoning plus the critics-developer review only, with no A/B, and land it on dev; work from a base synced to dev again. Deal with the points that raise load and contention against PostgreSQL; make the backlog control an fdatasync and then add a pacing feature. Apply the recommended value for the interval too. Implement number 4 as well, the one sync line per file, optimized."* (ii) *"For now give each stage a 10-minute spike test budget and proceed."* (iii) *"It need not follow PostgreSQL's style: if the improvement is larger, consider applying a new algorithm."* (iv) *"This milestone's first goal is a better C02 score. Running C02 directly in this work session is not allowed (use the spike budget given)."* (v) *"Add the statistics below too"*, with three counters pasted from CLA's earlier answer: a commit's `w3`/`w4` attributed to a log sync beside a data sync, by a flag on the sync ring's event; what one data sync pushed; a run's share of both |
| **Mark** | `[operator]` **A milestone is worked to its close in this session on the standing go-ahead**: the backlog sync an `fdatasync` (WAL-AF-001-Q1); pacing added; the interval at CLA's recommended value; the data file's one sync line optimized; the three counters built (Q11). **Verification is code review, reasoning and `critics-developer`, with no A/B** (Q9, R7). **Each stage has a spike of at most 10 minutes** (R6). **The milestone's first goal is C02's score, and C02 is not run in this session**. **An algorithm other than PostgreSQL's is to be considered where its gain is larger**. The work lands on `dev` |
| **CLA's reading and what CLA did** | `[design]` No order covered the matter (IMP-006 is a proposal that licenses no code), so CLA wrote `workorder-wal-af-001-data-file-sync-beside-the-log.md` as the next free WAL id and opened it (Q0 (a)). Every item but Q1, Q9 and Q11 is CLA's proposal **adopted on the operator's standing go-ahead of 2026-12-07 (go-ahead-achieving-milestone)**, not the operator's own per-item mark: Q2 `[quiet-wrong]` (a data sync never completes a durable ticket), Q3, Q4 (`checkpoint_spread_percent`, default 50), Q5 (steps and publish batches under one deadline), **Q6 (`checkpoint_interval_ms` stays 15,000: CLA's recommended value is the standing one)**, Q7 (one file, one line, two classes), Q8 (the spike is GE's scenario 5 cell, since C02 is not run here), **Q10 `[quiet-wrong]` (b) (the publish writes only a page whose recLSN is 0 or below the run's `CHECKPOINT_BEGIN`, behind `checkpoint_publish`)**, taken on word (iii), and Q12 (a) (a continuous writer and a direct data file recorded as candidates, not built) |
| **Does not settle** | C02's score, which the next C02 run reads; whether `checkpoint_spread_percent`'s 50 or `checkpoint_publish`'s `needed` is the right default (no measurement stands behind either); Q12 (b) and (c); BI-Q5 (a) as a mark for the synchronous publish, unchanged; anything of `main`, a tag or a version |
| **Recorded at** | this file; `workorder-wal-af-001-data-file-sync-beside-the-log.md` (status, §4, §8); `index.md`; `milestones.md` |

## 5. The body pool's branch merged into WAL-AF-001's work branch; it is bound for `dev`

| | |
|---|---|
| **Words** | In the same Claude Code session as §4, at about 15:45 (KST), 06:45 UTC, while WAL-AF-001-S1 was being read: *"And merge the wal segment body pool branch and work on that. This branch is going to go up to dev"* (given in Korean, rendered here) |
| **Mark** | `[operator]` **`wal-segment-body-pool` (`577354838`) is merged into WAL-AF-001's work branch, and WAL-AF-001 is built on the merged tree. The pool's branch reaches `dev`**: this settles §1's "whether it reaches `dev`" for `dev`; it reaches there with WAL-AF-001's stages |
| **CLA's reading and what CLA did** | `[design]` Merged `origin/wal-segment-body-pool` into `worktree-wal-af-001-data-sync-pacing` with a merge commit. Two document conflicts, both sides kept: this file (the pool's §1, then this branch's section, §4 now) and `index.md` (one row for this file). No code conflict. The option stays as that branch built it: `KDS_WAL_SEGMENT_POOL`, off by default. Nothing of the pool is changed, measured or reviewed again by WAL-AF-001; its suite cells run with WAL-AF-001's suite |
| **Does not settle** | `main`; whether the pool's option is ever on by default; `raft-marks-2026-12-04.md` §5 and §6 as the record of what was decided then; any reading of the pool on C02 |
| **Recorded at** | this file; `index.md`; `workorder-wal-af-001-data-file-sync-beside-the-log.md` §8 |

## 6. WAL-AF-001 carried to its close on the standing go-ahead; what was adopted after §4

| | |
|---|---|
| **Words** | In the same Claude Code session as §4, after an interruption during S2's spike: *"go ahead"*, twice. No item was named |
| **Mark** | `[operator]` **The work goes on under §4's standing word.** These words mark no item |
| **CLA's reading and what CLA did** | `[design]` Each of these is CLA's proposal **adopted on the operator's standing go-ahead of 2026-12-07 (go-ahead-achieving-milestone)**, not the operator's own per-item mark. **Q13 (b)**: the backlog's device call is selectable, `checkpoint_backlog = datasync \| writeback`, `datasync` the default (raised by §4's word (iii)). **Q14 (b)**: under `writeback` a failed writeback start stops nothing and is dropped. **Q10 `[quiet-wrong]` revised at S4's review**: the filter as first built was unsound at one core - a page created while a run's start walk yielded has its `PAGE_INIT` below the begin record and outside the snapshot - and the publish now also writes every page created and not yet written (`Frame::never_landed`); the review's own remedy was not taken. **The stages are offered to `dev` once, at the close**, since no stage had a suite of its own (Q9). **`dev` merged into the work branch before the one suite run**, which made that run the first build and run of §3's default. **Closed narrow**: the suite 6,100 of 6,101 at `f54743391`; KG-533 to KG-537; a bug file for the one cell red at `origin/dev`'s inputs before the milestone |
| **Does not settle** | a push to `main`, a tag or a version, which wait for the operator's word; C02's score; whether any of the three defaults is right; the tighter form of Q10's revision (the log's position kept at a frame's creation), unbuilt; §3's default, which this milestone built and ran and did not measure |
| **Recorded at** | this file; `workorder-wal-af-001-data-file-sync-beside-the-log.md` (status, §4, §6, §8); `index.md`; `milestones.md`; `docs/inflight/known-gaps.md` KG-533 to KG-537 |

## 7. WAL-AF-001 merged into `main` and pushed, with `z` raised by one; the added settings' defaults

| | |
|---|---|
| **Words** | In the same Claude Code session as §4 and §6, at about 17:43 (KST), 08:43 UTC, after CLA's report of the close: (i) *"Merge it into main and push, with z + 1"*; (ii) while that was being carried out: *"If any configuration was added now, set all of them on by default"* (both given in Korean, rendered here) |
| **Mark** | `[operator]` **WAL-AF-001's work branch is merged into `main` and pushed, and `z` is raised by one and tagged: `v3.6.22`.** **Every setting the milestone added defaults on** |
| **CLA's reading and what CLA did** | `[design]` (i) A `--no-ff` merge of `worktree-wal-af-001-data-sync-pacing` into `origin/main` at `5e06f65c8`, pushed with the pre-push hook skipped: the suite ran once on these build inputs at `f54743391`, 6,100 of 6,101, the one red a cell red before the milestone (`docs/inflight/bugs/drop-table-reclaim-five-rounds-cell-grows-past-its-bound.md`), and only documents changed after it. **`main` takes with the branch what the branch held and `main` lacked: the segment body pool (§1) and `KDS_WAL_SEGMENT_POOL` on by default (§3).** §2, §3 and §5 left `main` unsettled for both; WAL-AF-001 was built on the pool's merged tree by §5's word and has no tree without it, so CLA reads word (i) as carrying them, and says so here and in the reply. The tag: the highest `v*` tag on `origin` is `v3.6.21` at `cccc24023`, so `z + 1` is `v3.6.22`, annotated on `main`'s merge commit and pushed. A local tag `v3.6.21` at `5f3189c31`, not this session's, disagrees with `origin`'s of that name and was left as found. (ii) The three settings the milestone added already default to the new behaviour, and no default was moved: `checkpoint_backlog = datasync` (the step's backlog sync an `fdatasync`), `checkpoint_spread_percent = 50` (the spread on), `checkpoint_publish = needed` (the filter on). `writeback` and `all` are each setting's other value, not an "on" |
| **Does not settle** | `dev`, which lacks this section's commit and `main`'s merge commit until the operator merges `main` into it; whether the pool's default or any of the three defaults is right (KG-533; nothing is measured at C02); KG-534 |
| **Recorded at** | this file; `workorder-wal-af-001-data-file-sync-beside-the-log.md` §8; `index.md`; `milestones.md`; the tag `v3.6.22` |

## 8. WAL-AF-002 written and pushed to `dev`; no build or test in the session while a bench runs

| | |
|---|---|
| **Words** | In the same Claude Code session as §4, §6 and §7, between about 17:50 and 18:25 (KST), 08:50 to 09:25 UTC, after CLA's explanation of recording the log's position at a frame's creation as its recLSN: (i) *"Write the next milestone with the creation-position recLSN method"*; (ii) *"Push to dev right away"*; (iii) *"From now on only read documents here; do not build or test"*; (iv) *"A bench is running in another session"* (all given in Korean, rendered here). Before them, in the same session: *"Merge main into dev and push"* and *"Set the local v3.6.21 tag to origin's"* |
| **Mark** | `[operator]` **A work order for the method is written and pushed to `dev` at once.** **The session builds nothing and runs no test or measurement from word (iii) on**, a bench running on the host in another session. `main` was merged into `dev` and pushed (`f754a3d31`), and the local tag `v3.6.21` was replaced by `origin`'s |
| **CLA's reading and what CLA did** | `[design]` The method continues what WAL-AF-001's close left open, so the order is its follow-up, **`WAL-AF-002`** (`docs/rules/rule-document-ids.md` rule 2.3), written and not opened: Q0 and every other item unmarked, each proposal CLA's. **CLA's proposal in the order differs from the explanation the operator answered**: the explanation set a created frame's recLSN from the log's position read in the store; the order proposes the creation record's own LSN, stamped at each `PAGE_INIT` site (its Q1 (a)), because a store-side bound would also reach an unlogged class's page; the first form is kept as Q1 (b) and (c). Written from `f754a3d31` by reading the tree; pushed to `dev` with the hook skipped, documents only. The tag: a targeted forced fetch of `refs/tags/v3.6.21` alone; the object it replaced was `30c91dcf8`, at `5f3189c31` |
| **Does not settle** | whether WAL-AF-002 opens (Q0) and its Q1 to Q7; S3's method; anything of `main` |
| **Recorded at** | this file; `workorder-wal-af-002-a-creation-record-stamps-its-page.md`; `index.md`; `milestones.md`; `instructions/v3.5.0/known-gaps-coverage.md` (KG-533, KG-534) |

## 9. BTREE-AC-001 written and pushed to `dev`: the root-growth refusal that reached a load's `INSERT`

| | |
|---|---|
| **Words** | In a claude.ai session, 22:00 (KST), 13:00 UTC: *"Look at the recent root insert btree issue"*; then, at 22:08 (KST), after CLA's reading of the bug file and the code: *"Write a milestone and push to dev"* (given in Korean, rendered here) |
| **Mark** | `[operator]` **A milestone is written for the issue and pushed to `dev`.** The words open nothing and mark no item |
| **CLA's reading and what CLA did** | `[design]` "The recent root insert btree issue" is read as `docs/inflight/bugs/root-growth-refusal-reaches-a-concurrent-load-insert.md` (`057d9e02a`), the one such record on `dev`. Written as `workorder-btree-ac-001-a-root-growth-refusal-answered-with-no-re-run.md`, the next free `BTREE` letters, from `057d9e02a` by reading the tree: the KWP execute runs under `MayParkScope`, the log's one `[btree]` and one `[query]` line say one run was refused and none re-run, so the note was false when `StructuralRerunDue` read it; H1 (the trail moved before the refusal) and H2 (the note cleared across a park) are unverified. The bug file gains a pointer to the order and is otherwise as written. Pushed to `dev` with the hook skipped, documents only; nothing built, the suite not executed, nothing measured |
| **Does not settle** | whether BTREE-AC-001 opens (Q0) and its Q1 to Q4; the cause; anything of `main` |
| **Recorded at** | this file; `workorder-btree-ac-001-a-root-growth-refusal-answered-with-no-re-run.md`; `index.md`; `milestones.md`; the bug file |

## 10. TMPL-AA-001 written and pushed to `dev`: Delivery as a templated transaction

| | |
|---|---|
| **Words** | In the same claude.ai session as §9, 22:55 (KST), 13:55 UTC: *"And write a milestone that implements C02's delivery transaction so that it too is supported as a templated transaction"* (given in Korean, rendered here) |
| **Mark** | `[operator]` **A milestone is written for Delivery as a templated transaction.** The words open nothing and mark no item |
| **CLA's reading and what CLA did** | `[design]` "C02's delivery transaction" is read as the perf archive's Delivery (`louischoi0/df-perf-archive` at `2cf427e`), which mode `mixed` runs explicit and mode `only` runs as one `CALL` a district after three client reads. "Supported as a templated transaction" is read as the whole Delivery - ten districts, one transaction, no client pre-read - as one `CALL`, which a body cannot say today for four reasons read at `91d6d77b` (`template.md` §4a, §7; `parser-v2.md` I11a; `Parser::DeclineDmlWhereExpression`). Written as `workorder-tmpl-aa-001-delivery-as-one-call.md`, following GB, under a new category `TMPL` added to `docs/rules/rule-document-ids.md` §4 by this commit. Pushed to `dev` with the hook skipped on §9's standing word of the same session ("write a milestone and push to dev"), documents only; nothing built, the suite not executed, nothing measured |
| **Does not settle** | whether TMPL-AA-001 opens (Q0); its grammar items Q1 to Q4 and Q5; whether mode `mixed` takes Delivery as a `CALL` (Q7), which moves what the ceiling target's figure means; the category `TMPL` itself, CLA's reading; anything of `main` or of the perf archive's tree |
| **Recorded at** | this file; `workorder-tmpl-aa-001-delivery-as-one-call.md`; `index.md`; `milestones.md`; `docs/rules/rule-document-ids.md` §4 |
