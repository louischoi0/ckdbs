# Raft marks - 2026-11-29

The operator's words of 2026-11-29 (UTC), recorded in English.

## 1. ET written: a writing commit's sync covers only the segments written since their last sync

| | |
|---|---|
| **Word** | *"write milestone 1"* (given in Korean, rendered here), to CLA's report of the work landed since `012820e3` (EP, EQ, ER closed), whose first proposed next step was the breadth of a writing commit's sync |
| **Mark** | **ET written, not opened** (`workorder-et-sync-only-what-was-written.md`), on `main` at `f011ecbb` (`v3.5.1-94-gf011ecbb`), documents only, in a claude.ai session. The consumer is EQ-S2's finding: a `strict` payment's one sync `fdatasync`s every live segment, 5 of which 4 are clean (`bench/v3.5.1/results-eq-s2-flush-attribution-v3.5.1-86-g7328873d0.md`). ET is BQ's rung 3 (H3), declined at BQ-Q6 (a), DY-S0 (DY-Q2 (b), unmarked) and EG (EG-R2) against bars other than a commit's. Every ET-Q item carries CLA's proposal; **ET-Q0 (ownership against DY-Q2) and ET-Q1 (`[quiet-wrong]`) are written as not to be adopted on the standing go-ahead** |
| **Does not settle** | opening ET; DY-Q2; any ET-Q item; a tag or a version |
| **Recorded at** | this file; ET's order; its rows in `instructions/v3.2.0/index.md` and `instructions/milestones.md` |

## 2. ET opened on the operator's word: the proposals adopted, the last stage reached through the gates, and the close pushed with the hook skipped

| | |
|---|---|
| **Word** | *"adopt as proposed, proceed to the last stage following the gates, and when it ends, push no verify too"* (given in Korean, rendered here), to CLA's report that ET-Q0 and ET-Q1 would stop a standing go-ahead at ET-S0's end; run by a scheduled `go-ahead-achieving-milestone` at 03:27 UTC |
| **Mark** | **ET opened** on worktree `et-sync-only-what-was-written` from `7a4b1a50a`. **ET-Q0 (a) and ET-Q1 (a) are the operator's own marks** (the word answers the stop CLA reported for exactly those two). **ET-Q2 to ET-Q6 (a)**: CLA's proposals, adopted on that word. **DY-Q2 is marked (b)** by ET-Q0 (a): the narrowed sync is left out of DY and owned by ET; EG's reading of EG-R2 stands for EG. **The push of ET's close to `main` with `--no-verify` is authorized in advance**, on a clean close only: a failed gate (a gap in the proof, a failed review, a red suite, a measured regression) stops the chain before the merge |
| **Does not settle** | DY-Q0, DY-Q5 to DY-Q7; a tag or a version |
| **Recorded at** | this file; ET's order (header, §5's marks); DY's order (§4's marks, DY-Q2); the index rows |

## 3. ET landed and pushed with the hook skipped, on §2's word

| | |
|---|---|
| **Word** | §2's advance authorization, "when it ends, push no verify too" |
| **Mark** | **ET merged to `main`** by `--no-ff` at `b991582a`, its tree the work branch's merge of `origin/main` at `9dd49c0ff`, and **pushed with `--no-verify`**: the full suite (`ctest -j4 -LE bs-nightly`, every cell the hook runs) ran 5472/5472 green on `9dd49c0ff`'s build inputs, so the hook was skipped. ET-Q2's bar is read as met on the separated p50s and the counts and not on the counter's mean, which does not resolve on a swapping host (the order's ET-S2 entry); no cell was resolvably slower |
| **Does not settle** | a tag or a version |
| **Recorded at** | this file; `instructions/milestones.md`'s landed column |
