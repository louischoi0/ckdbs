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
