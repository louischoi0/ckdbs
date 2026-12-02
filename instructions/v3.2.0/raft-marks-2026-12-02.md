# Raft marks - 2026-12-02

The operator's words of 2026-12-02 (UTC), recorded in English.

## 1. GC written: the commit's wait outside its sync, an exploratory order with spikes

| | |
|---|---|
| **Word** | *"There is a report that most of the commit wait arises outside the disk fsync. One fsync is 0.1 to 0.7 ms and the mean wait is 5 to 15 ms"*; then *"Even if the head and the tail are synced apart, can the head not be written at once as far as its safe region?"*; then *"Write a milestone that explores and experiments with these three options. What matters most is simplicity, that it works deterministically, and that the commit wait is relieved as far as possible"* (all given in Korean, rendered here). Between them, CLA's answers in a claude.ai session, from the tree at `b423f5463` and FN-S2's and FN-S3's files: the commit's wait is five spans - the park to the drain, the flush, the ask to the sync's start, the sync, the durable point to the resume - of which the report's sync is one, and no counter separates them; the stream already has two buffers and admits one flush in flight for the instance, a second flusher spinning in a yield loop on its reactor thread (`src/wal/stream.cpp:578-580`); and three changes to the flush: several writes in flight under a contiguous watermark, a flush handed over instead of waited out, and a flush at the park |
| **Mark** | **`workorder-gc-commit-wait-outside-the-sync.md` written, not opened**, by CLA in a claude.ai session on `gc-commit-wait-flush-path`, a branch of the session's clone, from `b423f5463` (`v3.5.3-275-gb423f5463`, `origin/dev`), documents only; nothing built, run or measured. **The operator's 0.1 to 0.7 ms and 5 to 15 ms are the operator's reading of a report**; CLA read no results file for them. **That GC tries these three, and that it is judged by simplicity, determinism and the wait relieved, are the operator's.** The order of the trials (B, C, then A; GC-R2), what "deterministic" binds (GC-R3), that a spike reaches no `dev` tree (GC-R5), the bar (GC-Q5, `[provisional]`), the hypotheses, every stage and GC-Q0 to GC-Q9's proposals are CLA's, unmarked |
| **Does not settle** | GC's opening or its order against FZ, FS and GB (GC-Q0); what "deterministic" binds (GC-Q1); candidate A's four `[quiet-wrong]` items, each reserved for the operator's own mark (GC-Q4, GC-R6); the bar (GC-Q5); whether GC builds what it proposes (GC-Q7); the roll's latch (KG-040, DY-Q6), which GC does not re-open; a commit, a merge, a push, a tag or a version |
| **Recorded at** | this file; `workorder-gc-commit-wait-outside-the-sync.md`; `index.md`; `instructions/milestones.md` |

## 2. GC merged into `dev` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"push to remote dev"* |
| **Mark** | **§1's commit `8ed59d3a6` and this record merged into `dev` and pushed**, from `gc-commit-wait-flush-path` in a claude.ai session's clone: a merge commit made over `origin/dev` (`docs/rules/rule-dev-branch.md`'s commands; no local `dev` moved), documents only (`instructions/`). Pushed with `--no-verify` on the hook's own terms, documentation only: **no hook ran and the suite was not executed**; no build input changed. No `critics-developer` review was made of the order |
| **Does not settle** | GC's opening or any GC-Q; `main`, which the push leaves behind `dev` and which the operator merges; a tag or a version |
| **Recorded at** | this file; `index.md` |

## 3. DY reopened: `relaxed`'s window at a kill accepted, DY-Q6 re-marked (a)

| | |
|---|---|
| **Word** | *"State relaxed's loss window as 'the sync interval, even at a kill', and accept it. The other D must not be affected."* (given in Korean, rendered here), as the operator's note to the milestone runner's run 1796176803226 of DY in workflow mode, auto gate on |
| **Mark** | **DY-Q6 (a), the operator's own mark**, replacing (b) of 2026-11-29 (`raft-marks-2026-11-29.md` §13): a `relaxed` commit acknowledged between a roll's switch and the first device sync after it is lost at a process kill, as at a power cut, and `wal.md` §1 says so. **The second sentence is recorded as DY-R7**: no class but `relaxed` changes its meaning or its cost. **Adopted under auto gate, each CLA's proposal and none the operator's own mark**: the reopening of the closed order for DY-S1 to DY-S3; DY-Q5 (a); DY-Q7 (a); P0.5 without its writer clause. On `wf-dy` from `e6205c898` (`v3.5.3-280-ge6205c898`) |
| **Does not settle** | DY-Q6 (c), the mount that adopts a temporary segment, which FX-S3 found not provable on today's header and which this word does not ask for; DY-Q7's bound if DY-S2's premise run shows it missing DY-R6; `main`, a tag or a version |
| **Recorded at** | this file; `workorder-dy-segment-roll-off-the-latch.md` (header, "Marks", §5, §7); `index.md`; `instructions/milestones.md` |

## 4. GD written: the statement's coroutine frames, counted and then cut

| | |
|---|---|
| **Word** | *"Is there any part where kdbs cannot move forward because of a limit of the C++ language?"*; then *"Write the milestone"* (both given in Korean, rendered here). Between them, CLA's answer in a claude.ai session, from the tree at `6731f3d5`: no blocker in the tree is the language's; three costs are - the C++20 coroutine frame's heap allocation (`coro.hpp:26-30`), which set `sched.md:47`'s rule and through it rejected DE's C3; the standard containers' `std::bad_alloc` against the no-throw rule, which makes an allocation failure a fail-stop; and object lifetime (`memcpy` field helpers, a C++20 range-for temporary) - of which the first is the one worth an order, through a per-core frame pool and the audit's H31 and H46 |
| **Mark** | **`workorder-gd-coroutine-frame-cost.md` written, not opened**, by CLA in a claude.ai session on `gd-coroutine-frame-cost`, a branch of the session's clone, from `6731f3d5` (`v3.5.3-283-g6731f3d5`, `origin/dev`), documents only; nothing built, run or measured. **That GD is written, and on the frame's cost, is the operator's word on CLA's answer.** The candidates (C1 the frames that never suspend removed, C2 a thread-local recycling cache under `promise_type::operator new`, C3 the per-statement objects beside them), the hypotheses, GD-R1 to GD-R9, the bar (GD-Q3) and GD-Q0 to GD-Q7's proposals are CLA's, unmarked |
| **Does not settle** | GD's opening or its order against GB, GC, FZ and FS (GD-Q0); whether C2 is built (GD-Q3); a recoverable frame allocation (GD-Q5); `sched.md:47`'s rule (GD-Q6); a commit, a merge, a push, a tag or a version |
| **Recorded at** | this file; `workorder-gd-coroutine-frame-cost.md`; `index.md`; `instructions/milestones.md` |

## 5. GD's items marked (a)

| | |
|---|---|
| **Word** | *"Follow the proposals and push"* (given in Korean, rendered here), to CLA's report of §4 |
| **Mark** | **GD-Q0 to GD-Q7 marked (a)**, each CLA's proposal in `workorder-gd-coroutine-frame-cost.md` §5: S0 and S1 at once when GD opens, a stop at S2 (Q0); the in-process counting executable plus `perf` samples (Q1); the shapes (Q2); C2 built only past the 3-frame and 3 % bar (Q3); C3 counted and left (Q4); a frame allocation failure stays a fail-stop (Q5); `sched.md:47` unchanged (Q6); the cache in `promise_type` only (Q7). None carried `[quiet-wrong]` |
| **Does not settle** | GD's opening; the operator's word on C2 at S2's stop; `main`, a tag or a version |
| **Recorded at** | this file; `workorder-gd-coroutine-frame-cost.md` (header, §5, §5a, §9); `index.md` |

## 6. GD merged into `dev` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Follow the proposals and push"* (§5) |
| **Mark** | **§4's and §5's commits and this record merged into `dev` and pushed**, from `gd-coroutine-frame-cost` in a claude.ai session's clone: a merge commit made over `origin/dev` (`docs/rules/rule-dev-branch.md`'s commands; no local `dev` moved), documents only (`instructions/`). Pushed with `--no-verify`, documentation only: no hook ran and the suite was not run |
| **Does not settle** | GD's opening; `main`, which the operator merges; a tag or a version |
| **Recorded at** | this file; `index.md` |

## 7. GE written: the commit's two syncs, W3 and W4

| | |
|---|---|
| **Word** | *"We must focus on reducing the W2 and W3 waits"*; then *"W3, W4"* (both given in Korean, rendered here). Between them, CLA's answer in a claude.ai session, from the tree at `f08882569` and GC-S2's file: `w2_flush` is 0.0 to 0.1 % of a parked `group` commit's wait and `w3_sync_wait` and `w4_sync` 42.8 to 60.0 % and 39.3 to 56.1 %; W3 is the sync in flight waited out and its size follows W4's long tail; three levers - two syncs in flight, a write durable when it returns, the long syncs' cause on a shared device - and an exploratory order offered |
| **Mark** | **`workorder-ge-commit-wait-two-syncs.md` written, not opened**, by CLA in a claude.ai session on `ge-commit-wait-two-syncs`, a branch of the session's clone, from `f08882569` (`v3.6.1-6-gf08882569`, `origin/dev`), documents only; nothing built, run or measured. **That GE's subject is W3 and W4 is the operator's word; that an order is written is CLA's reading of the reply to its offer.** The candidates (D the log on its own device, E a second sync in flight, F a write durable when it returns), the hypotheses, GE-R1 to GE-R10, the bar (GE-Q2, `[provisional]`) and GE-Q0 to GE-Q7's proposals are CLA's, unmarked |
| **Does not settle** | GE's opening or its order against FZ, GB, GD and DY (GE-Q0); the second device (GE-Q1); the bar (GE-Q2); E's and F's `[quiet-wrong]` items, each reserved for the operator's own mark (GE-R6); whether GE builds what it proposes (GE-Q6); FA-S4's one-core policy (GE-Q5); a merge into `dev`, a push, a tag or a version |
| **Recorded at** | this file; `workorder-ge-commit-wait-two-syncs.md`; `index.md`; `instructions/milestones.md` |

## 8. GE merged into `dev` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Push the work order you wrote for now"* (given in Korean, rendered here), after the branch `ge-commit-wait-two-syncs` had been pushed at `c0fddaa00` |
| **Mark** | **`ge-commit-wait-two-syncs` merged into `dev` with `--no-ff` and pushed**, documents only (`instructions/`); no build input, so no suite runs for it and none is reported. GE stays written, not opened |
| **Does not settle** | GE's opening or any GE-Q; `main`, which the push leaves behind `dev` and which the operator merges; a tag or a version |
| **Recorded at** | this file; `index.md` |

## 9. GF written: the next segment's body off the commit's sync (KG-506)

| | |
|---|---|
| **Word** | *"Has the work that zeroes and fsyncs the next 64 MiB segment body gone ahead?"*; then *"Write the work order for KG-506"*; then, after an interruption, *"go ahead"* (each given in Korean or as written, rendered here). Between the first two, CLA's answer in an interactive session, from `wf-ge` at `3ca55992f`: nothing is built; GE-S3 measured an arm that wrote no body and is no form of a fix (not run through the suite or the simulator, one start refused on a pooled body holding an earlier log); the form that would take the arm's fall, a retired segment's file taken as the next body, is `[quiet-wrong]` at recovery's reading of the log's tail; no order owns it; an order was recommended |
| **Mark** | **`workorder-gf-segment-body-off-the-commits-sync.md` written, not opened**, by CLA on worktree `gf-segment-body-order` from `b838f688d` (`v3.6.2-23-gb838f688d`, `origin/dev`), documents only; nothing built, run or measured. **That an order is written for KG-506 is the operator's word.** The letter GF, the candidates (P the build paced, R the retired segment's file), H1 to H5, GF-R1 to GF-R10, the bar (GF-Q1, `[provisional]`) and GF-Q0 to GF-Q10's proposals are CLA's, unmarked |
| **Does not settle** | GF's opening or its order against GE, DY and GB (GF-Q0); the bar (GF-Q1); FA-S4's one-core policy (GF-Q2); the pool across a mount and its bound (GF-Q3, GF-Q4); the residue in an archive and a backup (GF-Q5); the clean end on a recycled tail and the archive's copy (GF-Q9, GF-Q10); R's `[quiet-wrong]` items, each reserved for the operator's own mark (GF-R3); whether GF builds what it proves (GF-Q7); a merge into `dev`, a push, a tag or a version |
| **Recorded at** | this file; `workorder-gf-segment-body-off-the-commits-sync.md`; `index.md`; `instructions/milestones.md` |

## 10. GG written: a commit delay, as an experiment

| | |
|---|---|
| **Word** | *"How does PG's commit delay work?"*; then *"Write an experimental commit delay milestone. 1. Test with 4m, 8m and 16m. 2. It must be possible to turn it off and on by an option, and off there must be no overhead. 3. It is to fit KDBS and to resolve the TPC bench scenario's performance falling short of PG's."* (each given in Korean, rendered here). Between the two, CLA's answer in a claude.ai session, from its own reading and not re-read in a source: PostgreSQL's flush leader sleeps `commit_delay` holding its flush lock when at least `commit_siblings` other transactions are active, then flushes to the newest insert position |
| **Mark** | **`workorder-gg-commit-delay.md` written, not opened**, by CLA on `gg-commit-delay`, a branch of the session's clone, from `34c316050` (`v3.6.4`), documents only; nothing built, run or measured. **That a commit delay is tried, the three values, the switch, "no overhead off" and the aim are the operator's word.** The letter GG, the reading of "4m, 8m, 16m" as milliseconds (GG-Q1), the two forms (T the writer's wait, U its cut by a count), H1 to H8, GG-R1 to GG-R11 and GG-Q0 to GG-Q9's proposals are CLA's, unmarked. **The order departs from GC-R3 (a) and (d)** ("no clock decides", "no commit delay") behind a switch off by default |
| **Does not settle** | GG's opening (GG-Q0); the unit of the three values (GG-Q1); the switch's reach (GG-Q2); U's count (GG-Q3); which asks wait, of which `relaxed`'s tick is `[quiet-wrong]` and reserved for the operator's own mark (GG-Q4); one core (GG-Q5); the grid and PostgreSQL's side (GG-Q6, GG-Q7); what becomes of the switch at the close and the bar (GG-Q8, GG-Q9); a merge into `dev`, a push to `dev` or `main`, a tag or a version |
| **Recorded at** | this file; `workorder-gg-commit-delay.md`; `index.md`; `instructions/milestones.md` |
