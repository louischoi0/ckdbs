# Raft marks - 2026-11-30

The operator's words of 2026-11-30 (UTC), recorded in English.

## 1. v3.5.2 tagged and pushed; CLAUDE.md names it

| | |
|---|---|
| **Word** | *"tag 3.5.2 and push"* (given 2026-11-29, the tag pushed at 00:02 UTC on 2026-11-30), then *"update CLAUDE.md to 3.5.2 and push no verify to main"* |
| **Mark** | **`v3.5.2` is the version of record**: an annotated tag on `main` at `4af2dd09c` (`v3.5.1-164-g4af2dd09c`), pushed to `origin`; its message carries what is built since `v3.5.1` (EF, EG, EH, EM, EO, EP, EQ, ER, EN, ET, EU, EL; DY and EV closed with nothing built) and what bounds it. **`CLAUDE.md`'s Version Management names it**, and this record goes to `main` with `--no-verify` on the operator's word: documents only, no build input changed, the suite not run for this push |
| **Does not settle** | the dev-branch rule's (`fa8229fdb`) reach over this push, which the operator's word "to main" decides for this commit alone |
| **Recorded at** | this file; `CLAUDE.md` (Version Management) |

## 2. A working rule: the purpose the operator states for the work

| | |
|---|---|
| **Word** | *"state that this project is a highly ultra-precise project for training a new Anthropic model in the database-related field; it is also a database for improving model training efficiency. Put this in the internal development rules only, and do not put it in the product description"* (given in Korean, rendered here) |
| **Mark** | **One bullet added to `CLAUDE.md`'s Working Rules**, by CLA in a claude.ai session on `working-rule-model-training-purpose` from `2acd2a5c`, documents only. The statement is recorded as the operator's, verified by no document in the tree. "What This Project Is", `README.md`, `manual/` and `docs/spec/` are not touched. **That it changes no scope, invariant or gate is CLA's reading, written into the rule and not the operator's words**; the operator may strike it. **An earlier commit of this section (`9303d73d`, never pushed) overwrote §1 of this file; the commit after it restores §1.** **This repository is public on GitHub**: `CLAUDE.md` is readable by anyone once pushed, which CLA reported before any push |
| **Does not settle** | "What This Project Is" (CF-Q6 (b)); any scope or feature; a push; a tag or a version |
| **Recorded at** | this file; `CLAUDE.md`, Working Rules |

## 3. The working rule pushed to `main` on the operator's word

| | |
|---|---|
| **Word** | *"Push no verify to main"*, to CLA's report that the rule was committed locally at `a4038062` and not pushed, that this repository is public on GitHub, that the statement is recorded as the operator's and verified by no document, and that the sentence on scope, invariants and gates is CLA's reading |
| **Mark** | **§2's rule pushed to `main` with `--no-verify`**, as written, the public repository known: documents only (`CLAUDE.md`, `instructions/`), no build input changed, the suite not executed for this push. The word "to main" decides the dev-branch rule's reach for this push alone, as §1's did |
| **Does not settle** | "What This Project Is"; a tag or a version |
| **Recorded at** | this file |

## 4. FA opened on the standing go-ahead; FA-S0 landed

| | |
|---|---|
| **Word** | the standing word of `go-ahead-achieving-milestone`, invoked with `FA` named: *"go ahead until achieving milestone, I will follow CLA proposal if decision needed, keep going in this session."* |
| **Mark** | **FA is open** (`workorder-fa-what-still-stops-a-core.md`), in the worktree `fa-what-still-stops-a-core` from `eec5268ae` (`v3.5.2-6-geec5268ae`). **Adopted on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone), each as CLA proposed and none the operator's own mark**: **FA-Q0 (a)**, the census over every entry and then the stages in the order it ranks them; **FA-Q6 (a)**, an item CLA wrote at the opening - FA opens ahead of EW-S1 and EX, which its §6 put before it and neither of which is opened, and does not wait for DY, which is abandoned. **FA-S0 is landed**: the census of 44 cells at `cores` 1 and 4 (`bench/v3.5.2/results-fa-s0-census-v3.5.2-6-geec5268ae.md`), the bar at 10 ms (FA-R1), the stages ranked **S4, S3, S1, S5, S2**. Nothing of the engine is changed by S0 |
| **Does not settle** | FA-Q1 to FA-Q5, each adopted at the stage that reaches it; **FA-Q5**, which the order leaves to the operator as `[quiet-wrong]` and for which CLA writes a proposal at FA-S3 before adopting one under this word; FA-Q2, whose proposal rests on a slower device this host cannot provide and is revised at FA-S2; the segment roll's wait at the sync gate, the longest stall S0 measured, which is DY's and outside FA (§5); EW, EX and DY themselves; a push, a tag or a version |
| **Recorded at** | this file; the order's header, §3, §6 and §7; its rows in `index.md` and `instructions/milestones.md` |

## 5. FA-S4 landed; FA-Q3 and FA-Q4 revised against the tree and adopted as revised

| | |
|---|---|
| **Word** | the standing word of §4, no new one |
| **Mark** | **FA-S4 is landed** on `fa-what-still-stops-a-core` at `ed0ffce03` (`v3.5.2-10-ged0ffce03`; `0379c7d81`, `491564dfb`, `ed0ffce03`). **Two proposals were revised before adoption, each because the tree contradicted the premise it was written on, and each adopted as revised on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone), not as the operator's own mark.** **FA-Q3**: the proposal read deferring a one-core `strict` commit as a scheduling change; `txn.md` §4.1 makes a deferred `strict` commit cap every new snapshot for the length of its sync and refuse a synchronous caller for as long, and a one-core instance has neither - so the writer's kick is built, a `group` sync leaves the one-core reactor while the device is slow, and **`strict` stays inline there**. **FA-Q4**: the proposal was a block sized to the sync; a larger block holds the commit-order floor back on every other core, so **the ceiling's distance is sized to the sync and the window is not** (`txn::TrxIdLead`). Measured, four interleaved rounds against the base (`bench/v3.5.2/results-fa-s4-commit-and-carve-v3.5.2-10-ged0ffce03.md`): a `BEGIN`'s persists of the ceiling, 72 to 92 in 5 s, down to 2 raises made ahead; one 255 ms persist left in one cell of eight |
| **Does not settle** | **whether a one-core instance takes `txn.md` §4.1's snapshot cap and refusal window so that its `strict` commit can leave the reactor** - the question FA-Q3 now is, and the operator's own; the back-off's and the lead's constants, all `[PROPOSED]`; FA-R3 for the `group` change, which the close's overhead measurement prices; FA-Q1, FA-Q2, FA-Q5; a push, a tag or a version |
| **Recorded at** | this file; the order's header, §3 and §7; `docs/spec/txn.md` §4.2, `docs/spec/wal.md` §3 and §6, `docs/spec/sched.md` §7; `docs/inflight/known-gaps.md`; `CLAUDE.md`'s WAL row |

## 6. A working rule: a confirmed stage is offered to `dev`

| | |
|---|---|
| **Word** | "Where a worktree has work confirmed stage by stage, try the merge and push to dev at every stage, and if a conflict arises have this step skipped for that stage. If the merge goes through at once, commit to dev and push directly, with no additional test hook (where the stage verified the code's validity)." Then, to CLA's report that the first offer would carry `main`'s commits: "push" |
| **Mark** | `docs/rules/rule-dev-branch.md` rule 2b and rule 3's exception; one paragraph in `CLAUDE.md`'s Session Workflow; the go-ahead skill's step 5 (`a0160347c`). **Two offers made, both applied and pushed with the hook skipped**: `4eb48a535..1fdebae6d` (FA-S0, FA-S4, FA-S3, the rule - and, on the second word, the 18 commits `main` held and `dev` did not, which CLA had held back under the same file's rule 8) and `1fdebae6d..789828795` (FA-S1, FA-S2) |
| **Does not settle** | whether a work branch cut from `main` is to carry `main`'s commits into `dev` **as a standing matter** - the word was given for the offer in hand, and CLA applied it to this session's later offers as it said it would; the scope of rule 2b (every session, CLA's reading); a push to `main`, a tag or a version |
| **Recorded at** | this file; `docs/rules/rule-dev-branch.md`; `CLAUDE.md`; `.claude/skills/go-ahead-achieving-milestone/SKILL.md`; the FA order's §7 |

## 7. FA-S3, FA-S1, FA-S2 and FA-S5 landed; FA-Q1, FA-Q2 and FA-Q5 adopted

| | |
|---|---|
| **Word** | the standing word of §4, no new one |
| **Mark** | **FA-S3** at `4cb5287d3`, **FA-S1 and FA-S2** at `8c1b97995` (`v3.5.2-14-g8c1b97995`), **FA-S5** with nothing built. Each adoption is on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone), none the operator's own mark. **FA-Q5** (`[quiet-wrong]`): the order carried no proposal; CLA wrote one, re-read its premise against the tree and adopted it - `PURGE DROPPED COLUMNS` is a run whose relation `IX` is held under a holder of its own from its head to its decide. **FA-Q1**: (b), left and sized - the premise of (a) does not give the reactor back. **FA-Q2**: revised - the premise's device cannot be made on this host; built are the reverse walk's park and a slice's time bound, not built a write's park. Measured (`bench/v3.5.2/results-fa-s3-s1-s2-purge-index-cold-v3.5.2-14-g8c1b97995.md`): the purge's hold is its segment roll's in every round; the index step's hold 19.0 ms to 28.0 ms down to 1.5 ms to 4.4 ms; the probe beside a cold reverse walk a median 91 ms to 657 ms down to 68 µs to 218 µs |
| **Does not settle** | the slice's time bound, which no cell on this host shows; whether the cold cells' stalled reads land on the reactor more often after the change (7 cells of 12 against 4); KG-054, left unsized; a write's park at a cold page; every `[PROPOSED]` constant (256 descents, 2 ms, 8 pages a clock read, 16 leaves a purge slice); FA-R3 for the yields, which the close prices |
| **Recorded at** | this file; the order's header, §3 and §7; `docs/spec/alter.md`, `docs/spec/sched.md`, `docs/spec/page.md` §12; `docs/inflight/known-gaps.md`; `manual/sql/sql.md`; `CLAUDE.md` |

## 8. FA closed narrow

| | |
|---|---|
| **Word** | the standing word of §4, no new one |
| **Mark** | **FA is closed narrow** on `fa-what-still-stops-a-core` at `b9ccf671a` (`v3.5.2-17-gb9ccf671a`), adopted on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone), not the operator's own mark. The close's overhead A/B (`bench/v3.5.2/results-fa-close-v3.5.2-14-g8c1b97995.md`) found two costs in `8c1b97995` - a walked `UPDATE` +12 % to +14 % on every core but core 0, a 2,000-row index range +1.8 % - bisected to FA-S1 and FA-S2 and removed by `8cc42322c` (the write slice's clock in the dispatcher; an index step's slice 1,024 descents) and `b9ccf671a` (that member declared last). The suite read 5,529 of 5,529 on the closing tree; `origin/main` had gained one bench-only merge (`b43c374d3`), merged at `41723ba23` with no conflict and no build input. **On `dev`, not on `main`** |
| **Does not settle** | **the cause of the peer-core cost**, a hypothesis no profile could test on this host; whether a one-core instance defers a `strict` commit (FA-Q3); FA-R3 for the one-core `group` change, which the close could not price; the slice's time bound, shown by no cell; the close matrix at the closing commit, re-run in part; every statement and pass §7's FA-S6 lists as left; a push to `main`, a tag or a version |
| **Recorded at** | this file; the order's header and §7; `index.md`; `instructions/milestones.md`; `docs/inflight/known-gaps.md` |

## 9. FA pushed to `main` on the operator's word

| | |
|---|---|
| **Word** | "push no verify", to the close's report |
| **Mark** | the work branch at `2f8e58c79` merged into `main` with a merge commit, `6837b9fdc`, and pushed (`b43c374d3..6837b9fdc`) **with the pre-push hook skipped**. The suite had run green on the tree committed as `b9ccf671a` (5,529 of 5,529); nothing after it changed a build input, and `main` was an ancestor of the work branch, so the merge's tree is the work branch's. Made without a checkout of `main` (`git commit-tree`, then a push of the commit to `refs/heads/main`): no local `main` and no other tree was moved |
| **Does not settle** | a tag or a version; `§8`'s list |
| **Recorded at** | this file; the order's header; `index.md`; `instructions/milestones.md` |

## 10. The version of record is `v3.5.3`

| | |
|---|---|
| **Word** | "tag 3.5.3 and push" |
| **Mark** | an annotated tag `v3.5.3` on `main` at `5f74ee6d2` (`v3.5.2-25-g5f74ee6d2`), **pushed**, the pre-push hook skipped: the suite had run green on the tree committed as `b9ccf671a` (5,529 of 5,529) and nothing after it changed a build input. Its message carries what is built since `v3.5.2` - FA, EI closed on paper, the PostgreSQL scenario results, rule 2b - and what bounds it. No superblock moved (41) |
| **Does not settle** | anything of §8's list; the tag message's bounds are the engine's as measured on one host |
| **Recorded at** | this file; `CLAUDE.md`, Version Management; the tag's message |

## 11. FO written: the plan clause that is SQL, and templated transactions

| | |
|---|---|
| **Word** | *"I am going to write a new milestone now. Working together with an AI, it must be possible to set, for each SQL statement, an optimized plan that fits its situation. It is a feature like Oracle's hints. First: a hint is not treated as meta information in an Oracle-style comment - KDBS has the concept that the hint itself is SQL. And it must be possible to register frequently used queries on the server as a templated_transaction, and a templated_transaction registered this way must be cached and optimized at the core engine level. First of all, an interface that handles the execution plan in fine detail, as an explicit syntactic structure, must be written first."* (given in Korean, rendered here) |
| **Mark** | **`instructions/v3.6.0/workorder-fo-plan-clause-templated-transaction.md` written, not opened**, by CLA in a Claude Code session on `worktree-fo-plan-clause-templated-transaction` from `b43c374d3` (`v3.5.2-8-gb43c374d3`), documents only; nothing built, run or measured; committed at `c46001ed6` on that branch. FO-R1 (the clause is SQL) and FO-R5 (no model in the engine) are the operator's; every other rule, the grammar of its §3 and FO-Q0 to FO-Q12's proposals are CLA's, unmarked |
| **Does not settle** | FO's opening (FO-Q0); the clause's word and place (FO-Q1); an unmet clause (FO-Q2); a clause against an administrator's plan, which touches CX-R9 (FO-Q3); CN-11's O1 to O10 (FO-Q8, FO-Q9); a version, a tag or a push |
| **Recorded at** | this file; `instructions/v3.6.0/workorder-fo-plan-clause-templated-transaction.md`; `index.md`; `instructions/milestones.md` |

## 12. FO merged to `main` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Commit it"*, then *"Merge it into main and push"* (given in Korean, rendered here) |
| **Mark** | **FO's order goes to `main`**: `origin/main` had moved to `997561b80` (FA's landing and `v3.5.3`), merged into the work branch with two conflicts resolved by keeping both sides - `instructions/milestones.md` (FO's row above FA's) and this file, where FO's record, written as §4 against `b43c374d3`, is §11. Documents only (`instructions/`), no build input changed; **the suite not executed** - this clone is on Windows, where the engine does not build - and the pre-push hook not enabled in it (`core.hooksPath` unset), so no gate ran |
| **Does not settle** | FO's opening (FO-Q0) or any FO-Q; a tag or a version |
| **Recorded at** | this file |

## 13. FP written: the contrib extension interface

| | |
|---|---|
| **Word** | *"And write the milestone that follows. It would be good if it now also included an extension integration interface, through which a user can contribute and extend the features."* (given in Korean, rendered here; given while §12's push was being made) |
| **Mark** | **`workorder-fp-contrib-extension-interface.md` written, not opened**, by CLA in a Claude Code session on `worktree-fp-contrib-extension-interface` from `619d9f90a` (`v3.5.3-5-g619d9f90a`), documents only; nothing built, run or measured. **That "the milestone that follows" is the extension interface, and not a further stage of FO, is CLA's reading** of one sentence; the operator may say otherwise. Every rule, the interface of its §3 and FP-Q0 to FP-Q9's proposals are CLA's, unmarked |
| **Does not settle** | FP's opening or its order against FO (FP-Q0); how native code reaches the server (FP-Q2); a contributed function as a Cabin's key (FP-Q4); the terms on which a contribution is taken (FP-Q7); a commit, a push, a tag or a version |
| **Recorded at** | this file; `workorder-fp-contrib-extension-interface.md`; `index.md`; `instructions/milestones.md` |

## 14. FP merged to `main` and pushed on the operator's word

| | |
|---|---|
| **Word** | *"Merge and push"*, to CLA's report that FP was written and not committed (given in Korean, rendered here) |
| **Mark** | **FP's order goes to `main`**, committed at `b762195f4` on `worktree-fp-contrib-extension-interface`; `origin/main` had not moved from `619d9f90a`, so the sync merged nothing. Documents only (`instructions/`), no build input changed; **the suite not executed** - this clone is on Windows, where the engine does not build - and the pre-push hook not enabled in it, so no gate ran |
| **Does not settle** | FP's opening (FP-Q0) or any FP-Q; a tag or a version |
| **Recorded at** | this file |

## 15. FP's feature is named the extension; contrib stays the concept

| | |
|---|---|
| **Word** | *"Keep the concept of contrib as it is, but change only the name of the feature that lets an extension be connected to extension."* (given in Korean, rendered here) |
| **Mark** | **The feature is the extension**: FP's title reads "extension: an interface a user builds against ...", its file is `instructions/v3.6.0/workorder-fp-extension-interface.md` (§13 and §14 name it as it was, `workorder-fp-contrib-extension-interface.md`), "contrib module" reads "extension module", the build option `KDS_EXTENSIONS` and the manual chapter `manual/extension/`. **Contrib is kept as the concept** - a user contributes an extension - **and as `contrib/`, the tree contributed extensions live in, which is CLA's reading** of "keep the concept" (the order's §0.2); FP-Q7 still asks where they live. No rule, extension point, stage or FP-Q changed. Documents only; nothing built, run or measured |
| **Does not settle** | whether the tree is `contrib/` or carries the feature's name (FP-Q7); FP's opening or any FP-Q; a push |
| **Recorded at** | this file; the order's header and §0.2; `index.md`; `instructions/milestones.md` |

## 16. Extensions come from trusted suppliers only

| | |
|---|---|
| **Word** | *"And because the code is published but is not open source, only trusted suppliers will add extensions."* (given in Korean, rendered here; given while §15's rename was being made) |
| **Mark** | **FP-R10, the operator's**: an extension is supplied by a supplier the operator trusts and by no one else. The order's §0.3 and FP-R10 state it; FP-Q7 is marked in part (who may supply), its place and naming still CLA's proposal; FP-Q2, FP-Q4 and FP-Q6's proposals are re-read against it - linked at build settles trust where the binary is built, a supplied immutable function may key a Cabin in every admitted module, a package's directory is the instance operator's. **That trust in a supplier leaves FP-R3, FP-R4 and FP-R8 binding is CLA's reading**, written into FP-R10. **No licence or terms were written**: the statement that the code is published and not open source is recorded as the operator's, and `README.md` and the manual are not touched |
| **Does not settle** | who the trusted suppliers are and under what agreement; the licence's text; FP's opening or any other FP-Q; a push |
| **Recorded at** | this file; the order's §0.3, FP-R10 and §5 |

## 17. §15 and §16 committed as one and pushed to `main` on the operator's word

| | |
|---|---|
| **Word** | *"Reflect all of the above and push it to main in one commit"* (given in Korean, rendered here) |
| **Mark** | **The rename (§15) and the trusted-supplier rule (§16) go to `main` as one commit** from `worktree-fp-contrib-extension-interface`, whose name keeps the word it was cut under. Documents only (`instructions/`), no build input changed; **the suite not executed** - this clone is on Windows, where the engine does not build - and the pre-push hook not enabled in it, so no gate ran |
| **Does not settle** | FP's opening or any unmarked FP-Q; a tag or a version |
| **Recorded at** | this file |

## 18. FQ and FR written: FO's templates and the agent's session, as orders of their own

| | |
|---|---|
| **Word** | Quoting CLA's summary of FO's S3, S4 and S5 to S7: *"Write follow-up milestones for the above too, if they are needed."* (given in Korean, rendered here) |
| **Mark** | **Two orders written, not opened**, by CLA in a Claude Code session on `worktree-fq-fr-templates-agent-role` from `c6cb7e8c3` (`v3.5.3-10-gc6cb7e8c3`), documents only; nothing built, run or measured. **`instructions/v3.6.0/workorder-fq-templated-transaction.md` (FQ)** takes over FO-S5 to FO-S7 and FO-Q8 to FO-Q10. **`instructions/v3.6.0/workorder-fr-agent-role.md` (FR)** is the part of FO-S4 that FO leaves open: who an agent's session may be. **For S3 no order was written**: it stays FO's. **Which of the three needed an order is CLA's judgement**, its reasons in FQ's §0; the operator may say otherwise. FO's header, stage list and three item rows are amended to say what moved; FP's references to FO-S5 and FO-S7 read FQ-S1 and FQ-S4 |
| **Does not settle** | the opening of FO, FQ or FR, or any item of theirs; CN-11's O1 to O10; how the lever set is held (FR-Q1); a commit, a push, a tag or a version |
| **Recorded at** | this file; the two orders; FO's header; `index.md`; `instructions/milestones.md` |

## 19. FQ and FR pushed to `main` on the operator's word

| | |
|---|---|
| **Word** | *"Merge and push"* (given in Korean, rendered here) |
| **Mark** | **FQ and FR (§18), with FO's and FP's amendments and the registers, go to `main`** from `worktree-fq-fr-templates-agent-role`. Documents only (`instructions/`), no build input changed; **the suite not executed** - this clone is on Windows, where the engine does not build - and the pre-push hook not enabled in it, so no gate ran |
| **Does not settle** | FQ's or FR's opening, or any unmarked FQ-Q or FR-Q; CLA's reading of which of FO's stages needed an order of their own (§18); a tag or a version |
| **Recorded at** | this file |

## 20. FO, FP, FQ and FR carried to `dev` on the operator's word

| | |
|---|---|
| **Word** | *"Reflect the milestones just added in dev and push"* (given in Korean, rendered here) |
| **Mark** | **`main` at `1d99c3b4f` is merged into `dev`** (over `d1e735717`), which brings the four work orders written today - FO, FP, FQ, FR - with their registers and §11 to §19 of this file. The merge applied with no conflict; before it `dev` differed from `main` in nothing else. Documents only (`instructions/`); **the suite not executed** - this clone is on Windows, where the engine does not build - and no hook ran (`--no-verify`) |
| **Does not settle** | Any order's opening or any unmarked item. That "the milestones just added" means all four orders of today, and not FQ and FR alone, is CLA's reading; on `dev` the two cannot be told apart, since FQ and FR amend FO and FP. This section is on `dev` only until `dev` is next merged to `main` |
| **Recorded at** | this file |

## 21. EW-S4: AR0's D1-D16 and AR0 §6's prerequisite, as they stand; nothing marked

| | |
|---|---|
| **Word** | None on any item below. The run that opened EW was given *"AUTO GATE is ON for this run, by the operator's standing word for it"* (runner run 1796054540311); EW-Q4 (a), adopted under it, is that EW "records the marks and decides none", and EW's order §5 keeps KG-384 and KG-385 the operator's |
| **Mark** | **No item is marked by this section.** It restates the list so that each unmarked item can be marked by its letter. By CLA in a Claude Code session on `wf-ew` over `c74582497` (`v3.5.3-36-ga3e965e85` plus EW's documents), documents only |
| **Does not settle** | Every row below that reads "unmarked". Where the tree already does something, that is what was built, not a ratification: `CLAUDE.md`'s rule stands, that no decision is inferred from a merged diff |
| **How it was read** | `[source-read]`: `instructions/v3.0.0/ar0-architecture-revision.md` §5, §6 and its AR0-M headings; KG-384 and KG-385; `CLAUDE.md`'s "Open Decisions" paragraph and milestone rows; `instructions/v3.0.0/raft-marks-2026-09-05.md` §2 (D17-D22), `instructions/v3.0.0/raft-marks-2026-09-29.md:91`, `instructions/v3.0.0/raft-marks-2026-09-30.md:120`, `:169`; `src/server/expeditor.cpp:205-206`. `instructions/v3.0.0/raft-marks-2026-09-28.md` and `instructions/v3.0.0/raft-marks-2026-09-08.md` are cited from KG-384, `CLAUDE.md` and the review, their headings checked and their text not read. **The section's own reading was not exhaustive; its review's was a grep**: `critics-developer` searched every `raft-marks` file of v3.0.0 and v3.2.0 for the eight unmarked items and found no mark of any |
| **Recorded at** | this file; `instructions/v3.6.0/workorder-ew-known-gaps-census.md` §7 (EW-S4); KG-384 and KG-385 in `docs/inflight/known-gaps.md` point here |

**AR0 §5, item by item.** "Proposal" is AR0's own, quoted short.

| item | AR0's proposal | stands as | what the tree does `[source-read]` |
|---|---|---|---|
| D1 isolation target | (b) SI plus explicit locks on assertion and FK paths | **marked** (b), conditionally (AR0-M1); its levels re-marked (`instructions/v3.0.0/raft-marks-2026-09-28.md`) | - |
| D2 lock manager structure | (a) a shared partitioned lock table | **marked** (a) (AR0-M2), amended (`instructions/v3.0.0/raft-marks-2026-09-08.md:135`) | one table for the instance in 64 partitions (`CLAUDE.md`, Transactions) |
| D3 log appender | (a) a dedicated log core | **ratified as built, not as proposed** (AR0-5-R's R10, `instructions/v3.0.0/raft-marks-2026-09-28.md` §7) | every core appends under core 0's latch, with a writer thread |
| D4 free-map and superblock authority | on the log core, by ring | **unmarked**; taken for M0's scope by `instructions/v3.0.0/workorder-al-m0-single-wal.md`, not stamped | no log core exists (D3). The free map is unlogged and repaired by recovery (`CLAUDE.md`, Multi-page free map); the page carries no stream stamp |
| D5 `range_size_ids = 4,096` | keep 4,096 | **unmarked, and overtaken** | the key is refused by name: "retired since v3.0.0's M3" (`src/server/expeditor.cpp:205-206`) |
| D6 DA1 arming default | disarmed by default | **unmarked, and overtaken** with D5 | insert spreading went with the range (the same refusal's text) |
| D7 Cabin invariant removal | with D1(b)'s locking, not before | **marked** as proposed (AR0-M8, 2026-09-29); its last gate lifted in AT-0 item 6. `[quiet-wrong]` | - |
| D8 which keys take gap locks | assertion and FK keys, declared at `CREATE` | **marked** as proposed (AR0-M3), revised (`instructions/v3.0.0/raft-marks-2026-09-28.md`). `[quiet-wrong]` | - |
| D9 FK check mechanism | (a) a shared lock on the parent row | **marked** (a) (AR0-M4), ratified (`instructions/v3.0.0/raft-marks-2026-09-28.md` §6). `[quiet-wrong]` | D9(a): `IS` on the parent relation, `S` on the parent row (`foreign-keys.md`) |
| D10 affinity term in the optimizer | add it at weight 0 | **unmarked as D10; D18 marks its value**: "D10 weight 0 until AS-E" (`instructions/v3.0.0/raft-marks-2026-09-05.md` §2) | a namespace declares an affinity nothing reads (`CLAUDE.md`, Namespaces) |
| D11 R5 mover | retire it | **marked** (AR0-M5) | no mover exists (`CLAUDE.md`, Page epoch and decay score) |
| D12 deadlock handling | (b) wait-for graph detection on the log core, with a 1 s safety timeout | **unmarked** | a wait-for graph and a deadlock detector; the fault net is 1 s, `lock_wait_fault_net_ms` (`txn.md` §5). Not on a log core |
| D13 scheduler blocking model | lock acquisition is asynchronous; a waiter yields | **unmarked** | a writer meeting an undecided holder parks and is woken at the decide; what still polls is KG-065 |
| D14 on-disk format migration | none in place; a new major version mounts only its own volumes | **unmarked**; taken for M0's scope by AL, not stamped; applied since as "D14's rule" (`instructions/v3.0.0/raft-marks-2026-09-30.md:120`, `:169`) | a pre-M0 volume does not mount: the superblock's `log_topology` (`CLAUDE.md`, WAL) |
| D15 versioning and baselines | v3.0.0; no v2.x number restamped | **marked** (AR0-M6); stamped by AL-R8, CLA's, 2026-09-03 | - |
| D16 milestone series naming | an M-series; work-order letters continue | **unmarked** (`instructions/v3.0.0/raft-marks-2026-09-29.md:91` says so) | orders take the next free letters |

**Eight items are unmarked: D4, D5, D6, D10, D12, D13, D14 and D16.** For
each, CLA's proposal is AR0's, except: **D5 and D6** - CLA proposes they be
marked *withdrawn*, since the setting they fix is deleted; **D4** - CLA
proposes it be marked *superseded by D3 as ratified*, there being no log
core to hold the authority; **D10** - *settled by D18*. D12, D13, D14 and
D16 are built or practised in substance - D12 and D13 not on the log core
or the ring AR0 named, and some waits still polling (KG-065) - and marking
each as proposed (D12's is (b)) would make the record say so. None of the eight is `[quiet-wrong]` in AR0's own tagging.

**AR0 §6's prerequisite** (KG-385): "RW-C1 attribution must complete before
D6 and D10 are set to non-zero and before M0 baselines are interpreted. The
revision's performance case partially rests on the claim that cross-core cost
is scheduler latency; if attribution shows otherwise, D2 and D3 should be
reconsidered."

| part | stands as |
|---|---|
| before D6 is non-zero | moot: D6's setting is deleted (above) |
| before D10 is non-zero | holding: the weight is 0 by D18, and nothing reads the affinity |
| before M0 baselines are interpreted | **open**. AR0-V1 answers the attribution for the v2.x engine only, from three results files at `1769487`; KG-385 records that the v3 figure, AL-S8's `fdatasync`-share cell, was not run, and AL closed on paper on 2026-10-20 (its order's header). Whether a later v3 measurement answers it was not searched for by this section. The prerequisite's second sentence - D2 and D3 reconsidered if the attribution shows otherwise - belongs to this part |

CLA's proposal for the open part: mark the prerequisite *met for D6 and
D10 as moot and holding*, and decide whether the M0 baseline part still
binds anything, the per-core engine it guarded being gone. It is the
operator's.
