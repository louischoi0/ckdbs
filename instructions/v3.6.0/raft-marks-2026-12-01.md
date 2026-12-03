# Raft marks - 2026-12-01

The operator's words of 2026-12-01 (UTC), recorded in English.

## 1. FS written: the hot row's hold, an exploratory order

| | |
|---|---|
| **Word** | *"Create an exploratory milestone on the basis of this analysis"* (given in Korean, rendered here), after CLA's answers in a claude.ai session to four questions of the same day: why the row lock wait grows at 32 terminals; whether snapshots do not already make it lock-free; what follows if a lock holder never parks; why one transaction makes network round trips |
| **Mark** | **`workorder-fs-hot-row-hold.md` written, not opened**, by CLA in a claude.ai session on `worktree-fs-hot-row-hold` from `d85f7e71e` (`v3.5.3-123-gd85f7e71e`), documents only; nothing built, run or measured. **That the order is exploratory and builds no remedy (FS-R1), and its scope against FN (FS-Q0, FS-Q1), are CLA's reading** of the word; every rule, stage and FS-Q0 to FS-Q6's proposals are CLA's, unmarked |
| **Does not settle** | FS's opening or its order against FN (FS-Q0); where the hold accounting lives (FS-Q2); any lever of §4; a commit to `main`, a push, a tag or a version |
| **Recorded at** | this file; `workorder-fs-hot-row-hold.md`; `index.md`; `instructions/milestones.md` |

## 2. FS pushed to `main` on the operator's word

| | |
|---|---|
| **Word** | *"Remote main push"* |
| **Mark** | **§1's commit `8d93b8361` pushed to `main`** (`d85f7e71e..8d93b8361`), a fast-forward from a claude.ai session's clone, documents only (`instructions/`). The pre-push hook is not enabled in that clone, so **no hook ran and the suite was not executed**; no build input changed |
| **Does not settle** | FS's opening or any FS-Q; `dev`, which that push left behind `main` |
| **Recorded at** | this file |

## 3. FS amended: the scheduling part of the hold, and the 19 fault-net waits' wait statistics

| | |
|---|---|
| **Word** | *"Do that. To analyse what decides the current parallel performance ceiling, I think the work of collecting and analysing wait statistics for the 19 waits that ended at the 1 s fault net is needed too"* (given in Korean, rendered here), to CLA's offer to add the run queue and a lock holder first on it to FS, after CLA's comparison of KDS's scheduling with PostgreSQL's |
| **Mark** | **`workorder-fs-hot-row-hold.md` amended, not opened**, by CLA in a claude.ai session on `worktree-fs-hot-row-hold` from `33c060d23` (`v3.5.3-153-g33c060d23`), documents only: §0 carries the PostgreSQL floor file (`bench/v3.5.1/results-pg-core-scaling-v3.5.1-124-g23e092f1b.md`, on `main` since `0829691a6`, after §1's writing: 7,814 tps at 32 terminals on the same 8 warehouses, 2.14 to 2.47 times KDS) and the run queue as a part of the hold; **S1 is now the ceiling's wait statistics with the 19 fault-net waits read first** (FS-Q4's line naming the holder's state), the accounting S2, the anatomy S3, S4 reserved, the levers S5 with a lock holder first on its run queue added, the close S6. **The stage order and every FS-Q's proposal are CLA's**, unmarked |
| **Does not settle** | FS's opening (FS-Q0) or any FS-Q; a push, a tag or a version |
| **Recorded at** | this file; `workorder-fs-hot-row-hold.md` (header, §0 to §5); `index.md`; `instructions/milestones.md` |

## 4. A benchmark rule: the last run of a repeated cell collects its waits

| | |
|---|---|
| **Word** | *"Then I am going to add a development rule for benchmarks. When a scenario cell is run repeatedly, have the last run collect the wait statistics using ASH. And have the benchmark results file keep this information too. When an analysis or a summary is asked for, mention this too"* (given in Korean, rendered here) |
| **Mark** | **`bench/README.md`, "The last run of a repeated cell collects its waits"**, and one bullet in `CLAUDE.md`'s Working Rules pointing to it, by CLA in the same session, documents only. **What is collected is CLA's reading** of "using ASH": on KDS `sys.ash` at `ash_interval_ms = 100` beside the `sys.wait_stats` and `sys.wait_histogram` deltas that carry what the sampler cannot (ON_CPU, `idle.client`); on PostgreSQL the `pg_stat_activity` sampler at 10 Hz; and that a changed sampling rate makes the last run a configuration reported apart. The operator may say otherwise |
| **Does not settle** | a driver or harness change that collects the waits itself (none is made; each run collects them as the rule says); results files written before the rule, which are not back-filled |
| **Recorded at** | this file; `bench/README.md`; `CLAUDE.md` (Working Rules) |

## 5. FN and FS amended: the measurement conditions - cores apart, the harness's load, and a network round trip

| | |
|---|---|
| **Word** | *"Add it, reflect it in the work order; this has to be on remote dev"* (given in Korean, rendered here), after CLA's answers in a claude.ai session to *"what about putting the clients on E-cores and pinning the server to P-cores?"* and *"would this model the real situation well?"*: CLA answered that the split removes the CPU sharing behind the closes' +/-10 % one-core floor, but that loopback has no network round trip (so the hold FS studies is understated), that an E-core harness can itself be the bound, and that the bench host's governor is `powersave` |
| **Mark** | **`workorder-fn-scenario-5-above-one-core.md` and `workorder-fs-hot-row-hold.md` amended, neither opened**, by CLA in a claude.ai session on `fn-fs-measure-conditions` from `d1b719ee0` (`v3.5.3-154-gd1b719ee0`), documents only. FN: §0 item 4, FN-R7 (server on P-cores, harness on E-cores, governor, frequency and harness load recorded, a saturated harness voids its cell), FN-R8 (an added round trip by `netem` on `lo`, an arm and never a default), FN-Q7 to FN-Q9, the close driver's arm and `tools/rtt_arm.sh` with a same-binary floor in FN-S1, FN-S3a the round trip. FS: FS-R7 and FS-Q7, S3, S5 and S6 read by round trip. **Which orders carry it, the settings 0 / 200 / 600 us and the 85 % harness bar (both provisional), and every FN-Q and FS-Q proposal are CLA's**, unmarked. Pushed to `dev` on the word ("on remote dev") |
| **Does not settle** | FN's or FS's opening; any FN-Q or FS-Q; the close driver's default placement (FN-Q9); the bench host's governor; a push to `main`, a tag or a version |
| **Recorded at** | this file; the two orders (header, rules, items, stages, stage log); `index.md`; `instructions/milestones.md` |

## 6. FT to FX written: the quiet-wrong entries of the known gaps, grouped into five orders

| | |
|---|---|
| **Word** | *"Look at the current known gaps, and write milestones that correct, improve and fix the quiet-wrong entries, sorted entry by entry and grouped"* (given in Korean, rendered here) |
| **Mark** | **Five orders written, none opened**, by CLA in a Claude Code session on worktree `quiet-wrong-residue` from `fc4311c25` (`v3.5.3-178-gfc4311c25`, `origin/dev`), documents only; nothing built, run or measured, and no entry re-verified. `docs/inflight/known-gaps.md` at `fc4311c25` holds 16 entries whose text carries `[quiet-wrong]`; 14 are taken, 2 are not. **FT** (`workorder-ft-wrong-answers-ex-left.md`): KG-072, KG-051. **FU** (`workorder-fu-quiet-wrong-premises-no-cell-holds.md`): KG-359, KG-404, and pins for KG-158, KG-378, KG-063, KG-459. **FV** (`workorder-fv-answers-a-client-acts-on.md`): KG-063, KG-458, KG-459. **FW** (`workorder-fw-admitted-by-decision.md`): KG-378, KG-460, KG-347, KG-158. **FX** (`workorder-fx-cures-that-are-quiet-wrong.md`): KG-056, KG-465, KG-040. **Not taken**: KG-290, which FG-S3 owns (written, not opened); KG-384, whose three `[quiet-wrong]` decisions (D7, D8, D9) the operator has marked. **The grouping, the sequence, every rule, every stage and every item's proposal are CLA's**, unmarked; that the word asks for orders written and not opened is CLA's reading |
| **Does not settle** | the opening of any of the five (FT-Q0 to FX-Q0); any `[quiet-wrong]` item, each reserved for the operator's own mark (FT-R4, FV-R5, FW-R2, FX-R3); DY-Q6 (b), which stands (FX-R4); a merge to `dev` or `main`, a push, a tag or a version |
| **Recorded at** | this file; the five orders; `index.md`; `instructions/milestones.md`; `instructions/v3.5.0/known-gaps-coverage.md` §4 (KG-458, KG-459, KG-460) and §5 |

## 7. FT to FX merged into `dev` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Commit, merge into dev and push"* (given in Korean, rendered here) |
| **Mark** | **§6's commit `95d1c140e` and this record merged into `dev` and pushed**, from worktree `quiet-wrong-residue`: a merge commit made over `origin/dev` at `fc4311c25` (`docs/rules/rule-dev-branch.md`'s commands; no local `dev` moved), documents only (`instructions/`). Pushed with `--no-verify` on the hook's own terms, documentation only: **no hook ran and the suite was not executed**; no build input changed. No `critics-developer` review was made of the five orders |
| **Does not settle** | the opening of any of the five or any FT-Q to FX-Q; `main`, which the push leaves behind `dev` and which the operator merges; a tag or a version |
| **Recorded at** | this file; `index.md` |

## 8. FY written: a split's pages packed in its record, the scope the operator's

| | |
|---|---|
| **Word** | *"Find the milestone related to shrinking the btree split WAL record"*, then, to CLA's answer that no order owns it (FD measured it and left it to FD-Q4's order, unwritten), *"Write it as the FY milestone"*; and while it was being written, *"I am running the TPC scenario now, and the WAL commit wait is too high against PostgreSQL; the WAL is larger too for the same data"* and *"The var-heap's fixed length probably had an effect as well, but for now keep the FY milestone to shrinking the btree split record"*, and then *"And the weight has to be on shrinking the WAL as a whole and on cutting the commit wait"* (all given in Korean, rendered here) |
| **Mark** | **`workorder-fy-packed-split.md` written, not opened**, by CLA in a Claude Code session on worktree `fy-packed-split` from `8da8cda0c` (`v3.5.3-185-g8da8cda0c`, `origin/dev`), documents only; nothing built, run or measured. **The scope is the operator's own mark**: `BTREE_SPLIT`'s record and no other source of log volume, which settles FY-Q3 (a). **The aim is the operator's own mark**: FY is judged by the whole log's size for the same data and by the commit wait (FY-R9, FY-R10; FY-Q1's threshold is stated on them; S0 reports scenario 5's log by record kind). **That the aim is what FY is measured by and does not widen what it changes is CLA's reading** of the two words together. **The TPC observation is the operator's**, of a run in progress; CLA read no results file for it and the order claims nothing about it. Every rule, stage, candidate and the other items' proposals (FY-Q0, FY-Q1's thresholds of 5 % and 8 % of the whole log, FY-Q2's new record kind, FY-Q4, FY-Q5) are CLA's, unmarked |
| **Does not settle** | FY's opening (FY-Q0); the record's form (FY-Q2, `[quiet-wrong]`, the operator's own mark by FY-R8); the var-heap's fixed length and every other record kind's share of the log, and the commit path itself (group commit, the sync, the roll), which no order written today owns as a remedy; a merge, a push, a tag or a version |
| **Recorded at** | this file; `workorder-fy-packed-split.md`; `index.md`; `instructions/milestones.md`; `instructions/v3.5.0/known-gaps-coverage.md` §3; `docs/inflight/known-gaps.md` (KG-032's pointer) |

## 9. FY merged into `dev` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Commit, merge into dev and push"* (given in Korean, rendered here) |
| **Mark** | **§8's commit `ba90ff6a4` and this record merged into `dev` and pushed**, from worktree `fy-packed-split`: a merge commit made over `origin/dev` (`docs/rules/rule-dev-branch.md`'s commands; no local `dev` moved), documents only (`instructions/`, and one line of `docs/inflight/known-gaps.md`). Pushed with `--no-verify` on the hook's own terms, documentation only: **no hook ran and the suite was not executed**; no build input changed. No `critics-developer` review was made of the order |
| **Does not settle** | FY's opening or any FY-Q; `main`, which the push leaves behind `dev` and which the operator merges; a tag or a version |
| **Recorded at** | this file; `index.md` |

## 10. FZ written: the run queue's wait, an exploratory order

| | |
|---|---|
| **Word** | *"The share of waiting in KDS's internal run queue is high as well, about 20 %. What is the cause?"*, and then, to CLA's answer, *"Write it as an exploratory milestone that deals with the run queue wait"* (both given in Korean, rendered here). CLA's answer, from the tree at `cccb421ad` and FN-S2's and FN-S3's files: `sched.run_queue` books a statement submitted and not yet polled, or yielded and waiting; it is 2 to 24 µs an operation at 8 terminals and 0.4 to 1.1 ms at 32 on the same cores, with half the CPUs idle at four cores; the likeliest cause is a queue a core with a transaction bound to its core, and four others (uneven placement, bursts behind a sync, reactor time outside statements, the operating system) are not told apart by any figure |
| **Mark** | **`workorder-fz-run-queue-wait.md` written, not opened**, by CLA in a Claude Code session on worktree `fz-run-queue-wait` from `cccb421ad` (`v3.5.3-188-gcccb421ad`, `origin/dev`), documents only; nothing built, run or measured. **The operator's 20 % is the operator's reading of a run in progress**; CLA read no results file for it. **That the order is exploratory is the operator's; that it lands statistics and builds no remedy (FZ-R1) is CLA's reading.** The hypotheses, every rule, stage and FZ-Q0 to FZ-Q6's proposals are CLA's, unmarked |
| **Does not settle** | FZ's opening or its order against FS and FN (FZ-Q0); any lever of FZ-S4, and "a transaction is one core's, whole", which FZ does not re-open; a merge, a push, a tag or a version |
| **Recorded at** | this file; `workorder-fz-run-queue-wait.md`; `index.md`; `instructions/milestones.md` |

## 11. FZ merged into `dev` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Commit, merge into dev and push"* (given in Korean, rendered here) |
| **Mark** | **§10's commit `bf8d0da6e` and this record merged into `dev` and pushed**, from worktree `fz-run-queue-wait`: a merge commit made over `origin/dev` (`docs/rules/rule-dev-branch.md`'s commands; no local `dev` moved), documents only (`instructions/`). Pushed with `--no-verify` on the hook's own terms, documentation only: **no hook ran and the suite was not executed**; no build input changed. No `critics-developer` review was made of the order |
| **Does not settle** | FZ's opening or any FZ-Q; `main`, which the push leaves behind `dev` and which the operator merges; a tag or a version |
| **Recorded at** | this file; `index.md` |

## 12. GA written: the fixed-length row in the log

| | |
|---|---|
| **Word** | *"Write the milestone for shrinking the WAL of the var-heap's fixed length too"* (given in Korean, rendered here), after §8's *"The var-heap's fixed length probably had an effect as well"* and *"the weight has to be on shrinking the WAL as a whole and on cutting the commit wait"* |
| **Mark** | **`workorder-ga-fixed-length-row-in-the-log.md` written, not opened**, by CLA in a Claude Code session on worktree `ga-var-heap-log-volume` from `4f0424791` (`v3.5.3-191-g4f0424791`, `origin/dev`), documents only; nothing built, run or measured, and no figure exists for its subject. **What the word names is CLA's reading and is GA-Q1**: the var-heap's own record carries a value's bytes and is not fixed-length, so the order takes the fixed-length row as the log sees it - the tagged cell's padding, the cells an update carries, the old row logged again through `UNDO_WRITE`, and a spilled value's two records. **The aim is the operator's** (§8) and is GA-R2. Every candidate, rule, stage and item's proposal - GA-Q2's 10 %, GA-Q3's order of candidates - is CLA's, unmarked. FY's order gains one line naming GA where it left this to the operator |
| **Does not settle** | GA-Q1, the scope itself; GA's opening (GA-Q0); the record's form (GA-Q3, `[quiet-wrong]`, the operator's own mark by GA-R9); the fixed-length rule, which GA does not re-open; a merge, a push, a tag or a version |
| **Recorded at** | this file; `workorder-ga-fixed-length-row-in-the-log.md`; `workorder-fy-packed-split.md` (§6, one line); `index.md`; `instructions/milestones.md` |

## 13. GA merged into `dev` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Commit, merge into dev and push"* (given in Korean, rendered here) |
| **Mark** | **§12's commit `a0164a6f9` and this record merged into `dev` and pushed**, from worktree `ga-var-heap-log-volume`: a merge commit made over `origin/dev` (`docs/rules/rule-dev-branch.md`'s commands; no local `dev` moved), documents only (`instructions/`). Pushed with `--no-verify` on the hook's own terms, documentation only: **no hook ran and the suite was not executed**; no build input changed. No `critics-developer` review was made of the order. **GA-Q1, what the operator's word names, was reported to the operator as CLA's reading before this push and is not answered by it** |
| **Does not settle** | GA-Q1 or any other GA-Q; GA's opening; `main`, which the push leaves behind `dev` and which the operator merges; a tag or a version |
| **Recorded at** | this file; `index.md` |

## 14. GB written: the templated transaction a business writes; its budget lifted, its line 1 %

| | |
|---|---|
| **Word** | Seven, given in Korean in a claude.ai session and rendered here, after CLA's report on FQ's close and its answers to why FQ built no compiled form and fixed no plan: *"The meaning of the templated transaction lies in an AI agent optimizing the hints operation by operation, and in its being cached and compiled so that it can run natively."* *"There is also the purpose of optimizing a read made for an update: it is to optimize the case where an update or an insert is made with the values a select returned."* To CLA's question which form that means: *"(a): one row is read by one key, and with that value the same row or another row is updated or inserted - for example, a balance read and then debited, a ledger entry written."* *"Taking the present requirements, intent and concept into account, write the follow-up milestone and release that milestone's budget. It must meet business needs: since it is OLTP-specialized, I want to optimize for situations such as ledger transactions, stock trading and e-commerce."* *"The path by which the agent and the template are linked is by using the extension."* *"And I will lower the line and relax the gate, so that it is built even if only an improvement of 1 % or more shows."* *"Once the milestone is written, commit and push it to the remote dev at once."* |
| **Mark** | **`workorder-gb-template-read-modify-write.md` written, not opened**, by CLA in a claude.ai session on `gb-template-read-modify-write`, a branch of the session's clone and no worktree, from `fe78d21ff` (`v3.5.3-236-gfe78d21ff`, `origin/dev`), documents only; nothing built, run or measured. **The operator's own, recorded as rules of the order**: the purpose (W1, W2), the form - one row by one key (W3), the three business cases as the consumer (W4), **the line at 1 % for GB** (GB-R5; FQ-Q4's 5 % stands for FQ's record and CX's cache is not re-decided), and **the budget lifted for GB** (GB-R6). **CLA's readings, each put to the operator as an item and not settled by the writing**: what "release the budget" covers - `CLAUDE.md`'s measurement budget, and no stage cut or narrowed because a run or a session ran out (GB-Q11); what "by using the extension" names - a domain's templates live in a package, and the agent reaches a template only as a plan revision of a package, never as its body (GB-Q1); how a 1 % reading is made over an A/B floor of about 3 % (GB-Q7). Every rule tagged `[design]`, every stage and every other GB-Q is CLA's proposal |
| **Does not settle** | Any GB-Q, GB-Q0 (the opening) included; CN-11's O4, O5, O6 and O10, which GB-Q3 and GB-Q5 ask for and which are `[quiet-wrong]` (GB-Q3, GB-Q4); a budget or a line for any order but GB; **the runner's own limits for a run**, which are not in this repository and which this session could not read (`louischoi0/orchestration` was refused to it); FR's lever set (FR-Q3); a tag or a version |
| **Recorded at** | this file; `workorder-gb-template-read-modify-write.md`; `index.md`; `instructions/milestones.md` |

## 15. GB merged into `dev` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Once the milestone is written, commit and push it to the remote dev at once"* (given in Korean, rendered here) |
| **Mark** | **§14's commit `406567dda` and this record merged into `dev` and pushed**, from `gb-template-read-modify-write` in a claude.ai session's clone: a merge commit made over `origin/dev` (`docs/rules/rule-dev-branch.md`'s commands; no local `dev` moved), documents only (`instructions/`). Pushed with `--no-verify` on the hook's own terms, documentation only: **no hook ran and the suite was not executed**; no build input changed. No `critics-developer` review was made of the order |
| **Does not settle** | Any GB-Q; GB's opening; the readings §14 names, reported to the operator with this push and not answered by it; `main`, which the push leaves behind `dev` and which the operator merges; a tag or a version |
| **Recorded at** | this file; `index.md` |
