# Raft marks - 2026-11-21

The operator's words of 2026-11-21, recorded in English.

## 1. DL landed: push no verify

| | |
|---|---|
| **Word** | *"go ahead"*, given at DL's push gate, after the report that ended "the work is held only by the push gate" |
| **Mark** | **DL lands on `main`**: the work branch `worktree-dl-statistics-queue-no-statement`, synced with `origin/main` at `01a7609b` (documents and bench only) and again at `2c2639df` (DD's `PURGE INDEX` and DN-S0/DN-S1, with build inputs), merged `--no-ff` and pushed. The full suite ran 0 failed of 5,052 on the merged tree, whose build inputs are the pushed tree's, so the push goes out with `--no-verify` (the pre-push hook skipped, the suite not run again by it). `tsan` ran 235 cells with no report at `43cecfa0`; `bs-nightly` not run. The close measurement: `bench/v3.4.17/results-dl-close-v3.4.17-11-g30e169df.md` |
| **Skipped on that word** | the pre-push hook |
| **Does not settle** | a tag or a version; the reader storm's tail and DL-Q4's two words, left in `known-gaps.md` |
| **Recorded at** | this file; the DL order's header and §7; its row in `instructions/v3.2.0/index.md` |

## 2. DK opened on the standing go-ahead

| | |
|---|---|
| **Word** | *"The open milestones by priority, /go-ahead-achieving-milestone"* (given in Korean; recorded in English) |
| **Which milestone** | The one opened order not closed is DN, and it waits at DN-S1's gate for the operator's mark on the amended hard invariants (`instructions/v3.4.0/raft-marks-2026-11-20.md` §28); its worktree is held by another live session. So CLA took the highest-priority order written and not opened: **DK**, the btree descent. Why first: it is on every keyed statement's path; it carries a refusal with nothing racing (the stale root), a defect a client can meet; and its S0 run is the one DM-S0's M1 shares (`instructions/v3.4.0/workorder-dm-leaf-upper-bound.md` DM-Q1). CR's items need a contract change in `txn.md` §5, CW's protocol is wider, and DG's own proposal is "no order" (DG-Q0 (c)) |
| **Mark** | **DK is opened** on worktree `dk-descent-low-key` from `2c2639df` (`v3.5.0-12-g2c2639df`). DK-Q1..Q9 are adopted as CLA proposed, **on the operator's standing go-ahead of 2026-11-21 (go-ahead-achieving-milestone)**, each at the stage that reached it; none is the operator's own per-item mark. DK-S0 done: D1 go (DK-Q2 (a)), D2 go (DK-Q3 (a), by its refusal clause), D3 handed to CW (DK-Q1 (a)); `bench/v3.5.0/dk-s0-premise-v3.5.0-13-g187ff9b1.md` |
| **Closed** | **DK closed narrow on the work branch** at the same go-ahead: DK-S1 (D1) `7622d619`, DK-S2 (D2) `9a551ddd`, DK-S3 nothing built, DK-S4 measured (`bench/v3.5.0/results-dk-close-v3.5.0-15-g9a551ddd.md`: level with `2c2639df` in every cell; refusals not lowered). Adopted on the standing go-ahead, none the operator's own mark: DK-Q1, Q2, Q3, Q4, Q5, Q7, Q8, Q9 (a), and two items CLA added at DK-S2, **DK-Q10 `[quiet-wrong]` (a)** (no write hop from the named root) and DK-Q11 (a) (the `descent_hops` tally); DK-Q6 not reached |
| **Does not settle** | a push, a merge to `main`, a tag or a version; DN-S1's gate |
| **Recorded at** | this file; the DK order's header, §4 and §7; the DK row in `instructions/v3.2.0/index.md` |

## 3. DG opened on the standing go-ahead

| | |
|---|---|
| **Word** | *"/go-ahead-achieving-milestone DG"*: the operator named DG |
| **Mark** | **DG is opened** on worktree `dg-wal-segment-body` from `46ee8a6e` (`v3.5.0-34-g46ee8a6e`). DG-Q0..Q10 are adopted as CLA proposed, (a) in each, **on the operator's standing go-ahead of 2026-11-21 (go-ahead-achieving-milestone)**. None is the operator's own per-item mark. DG-Q5 (a) is revised against the tree: CZ's C1 is on `main` (CZ-S3, `0f4edbd5`), so both arms of DG-S0 carry C1 as it was built, with no switch |
| **Correction** | §2 read DG's own proposal as "no order" (DG-Q0 (c)). That was wrong. (c) is the alternative the order sets beside its proposal, and CLA's proposal is (a): an order on the fill, exploratory |
| **What the adoption itself stops** | DG-Q1 (a) makes V0 the operator's reading of DG-S0's table. DG-Q2 (a) gives the choice of candidate to the operator at V0, and gives P2 and P3 (`[quiet-wrong]`) a mark each. So under these adoptions DG-S1..S3 cannot proceed on the standing word, and the milestone stops at V0 |
| **DG-S0** | Done on the same word (the order's §7, "DG-S0"). The driver's `--insert-rate` is at `e9952d64`; the measurement is `bench/v3.5.0/results-dg-s0-premise-v3.5.0-36-ge9952d64.md`, and its §1 is V0's table. It ran 23.9 minutes against the standing 20 and states the cut. **The milestone stops at V0** |
| **Does not settle** | V0, V1, the candidate, a push, a merge to `main`, a tag or a version |
| **Recorded at** | this file; the DG order's header, §4 and §7; the DG row in `instructions/v3.2.0/index.md` |

## 4. DG-S0 pushed with `--no-verify`

| | |
|---|---|
| **Word** | *"push no verify"*, given at DG's V0 stop |
| **Mark** | **DG-S0 lands on `main`**: the work branch `worktree-dg-wal-segment-body` (`2c2ed8dd`, `e9952d64`, `ea8fd59d` and this record), merged `--no-ff` onto `origin/main` `46ee8a6e` and pushed. The branch changes no build input (bench, `tools/`, documents only), so no suite was run for it and none was run by the hook |
| **Skipped on that word** | the pre-push hook |
| **Does not settle** | V0, V1, the candidate (DG-Q2), a tag or a version |
| **Recorded at** | this file |

## 5. DG closed, abandoned, with nothing built

| | |
|---|---|
| **Word** | *"Abandon and close the DG milestone. Do not land any code; leave only the record."* (given in Korean; recorded in English) |
| **Mark** | **DG is closed and abandoned at V0.** V0 is not read, no candidate is chosen (DG-Q2), and DG-S1..S3 are not run. No engine code lands: DG-S0's measurement spike stays a patch in the bench archive and was never in the tree's history. The segment body stays as it is (`wal.md` §4.1). DG-Q0..Q10, adopted on the standing go-ahead and none the operator's own mark, lapse with the order |
| **Kept as the record** | DG-S0's results file `bench/v3.5.0/results-dg-s0-premise-v3.5.0-36-ge9952d64.md` and its archive; the census (the order's §7); the measured commit stall in `known-gaps.md`'s WAL roll entry, now owned by no order |
| **Already on `main` before the word** | the driver's `--insert-rate` in `tools/bl_mixed.py` (`e9952d64`, landed at `dcab41e5`): a benchmark driver flag, not engine code. It is left in place, not reverted |
| **Does not settle** | a push of this record, a tag or a version; the worktree's and branch's deletion |
| **Recorded at** | this file; the DG order's header and §7; its row in `instructions/v3.2.0/index.md`; `docs/inflight/known-gaps.md` |

## 6. DD-S4 ruled (b): the driver is DN-S2's; DN taken up on the standing go-ahead

Numbered §6 because §5 is held by DG's close record on the work branch
`worktree-dg-wal-segment-body` (`e98163d2`), not landed.

| | |
|---|---|
| **Word** | *"$!b /go-ahead-achieving-milestone"*, given after CLA's report on DD put three options for DD-S4 and proposed (b) (given in Korean; recorded in English) |
| **Mark** | **DD-S4 is option (b), the operator's own mark**: the driver that removes index entries unasked is not built as DD-S4. It is designed and built inside DN-S2, after the operator's mark at DN-S1's gate, together with DN's record that no entry of **any** index of a relation names a slot (DN-R2; DD's §0a item 5). The ground: DD's `PURGE INDEX` purges one index, while slot reuse on a DN heap needs a fact about every index of the relation, so a driver built per index now would be rebuilt at DN-S2. **DD stays closed**, its DD-S4 moved to DN-S2; for a btree relation, entry removal stays an administrator's `PURGE INDEX` (DD-Q4 (a)) |
| **Which milestone** | The word names no milestone; the mark puts the driver's work in DN, so the milestone is **DN** (the skill's §1, item 2), on worktree `dn-dd-s4-into-dn-s2` from `dcab41e5` (`v3.5.0-39-gdcab41e5`) |
| **The stop** | **DN stops at DN-S1's gate at once.** That gate is the operator's mark on the amended hard invariants (the DN order's §8: invariant 4 under DN-D7, 9, 11's restatement, with DN-Q13 (c) and DN-Q14 (a), both `[quiet-wrong]`). A hard invariant is amended only under a recorded mark of the operator's (DN-S1's log), which the standing go-ahead is not (the skill's §5). **Still owed before DN-S2, apart from the mark**: DN-Q11's descending named load, measured |
| **Does not settle** | DN-S1's gate; DN-Q13, DN-Q14; the driver's design (DN-S2's); a push, a merge to `main`, a tag or a version |
| **Recorded at** | this file; the DD order's header, §5 and §7; the DN order's header, §5 and §7; their rows and this file's row in `instructions/v3.2.0/index.md`; `docs/inflight/known-gaps.md` (Index entry purge) |

## 7. §6's record pushed with `--no-verify`

| | |
|---|---|
| **Word** | *"approve"* (given in Korean; recorded in English), in reply to CLA's report that ended by asking for a push word for `2d930204` |
| **Mark** | **§6's record lands on `main`**: the work branch `worktree-dn-dd-s4-into-dn-s2` (`2d930204` and this record), merged `--no-ff` onto `origin/main` `dcab41e5` and pushed. Documents only, so no suite was run for it and none was run by the hook |
| **Skipped on that word** | the pre-push hook |
| **Does not settle** | DN-S1's gate: CLA read the word as the push it was asked for, not as the mark on DN's §8, which is asked for separately; a tag or a version |
| **Recorded at** | this file; this file's row in `instructions/v3.2.0/index.md` |

## 8. DO written: the frame table's long holds

| | |
|---|---|
| **Word** | *"Yes."*, given after CLA's account of CW's C1 - what it buys without the rest of CW - and its proposal to cut "the structure latch's long holds removed" out as a small milestone of its own, ending with the question whether to write it (given in Korean; recorded in English) |
| **Mark** | **DO is written, not opened**: `instructions/v3.5.0/workorder-do-frame-table-long-holds.md`, on `main` at `3a07ad49`, documents only. That it is an order of its own, cut out of CW's C1, is the operator's yes to CLA's proposal; the letter, the candidates (E1-E4), the rules (DO-R1..R6) and the stages are CLA's proposals, DO-Q0..Q8 unmarked |
| **Corrected** | Two claims CLA made in the conversation are false on the tree, and the order says so in its §0: that `EvictColdFrames` holds the structure latch across full laps in production (it has test callers only; production sweeps are bounded batches, at most 512 slot visits a hold), and that the hit path's usage bump should be made to read before it writes (it already does, `device_page_store.cpp:1089`) |
| **Does not settle** | DO-Q0..Q8; whether DO opens; CW's C1, which DO-Q8 (a) would amend to read "after DO" at DO's close; a push |
| **Recorded at** | this file; the DO order's header, §0 and §7; the DO row and this file's row in `instructions/v3.2.0/index.md` |

## 9. DO pushed with `--no-verify`

| | |
|---|---|
| **Word** | *"Push it."* (given in Korean; recorded in English), in reply to CLA's report that ended by asking whether to push `d4fc645e` |
| **Mark** | **§8's order lands on `main`**: `0c24d15a` (the DO order, its index row and §8; `d4fc645e` in the session's read-only clone, applied here by `git am`, which gave it a new hash) and this record, on `origin/main` `3a07ad49`, pushed. Documents only, so no suite was run for it and none was run by the hook |
| **Skipped on that word** | the pre-push hook |
| **Does not settle** | DO-Q0..Q8; whether DO opens; a tag or a version |
| **Recorded at** | this file; this file's row in `instructions/v3.2.0/index.md` |

## 10. DN-S1's gate: §8 marked as staged; DN carried on the standing go-ahead

| | |
|---|---|
| **Word** | *"For now follow the proposal, and for what remains /go-ahead-achieving-milestone"* (given in Korean; recorded in English), after CLA's account of the DN order's §8 item by item |
| **Mark** | **The operator's own mark on the DN order's §8 as staged**: invariant 4 (under DN-D7), invariant 9's fall-through clause, invariant 11's restatement, `heap-and-tuple.md` §3.1b and §4.1c, `index.md` IX1, `foreign-keys.md` F1 and `keystoneid-invariant.md` K3, word for word; with **DN-Q13 `[quiet-wrong]` (c)** (a heap's single `int64` PK is declared first) and **DN-Q14 `[quiet-wrong]` (a)** (a declared-PK heap keeps a deleted row's Keystone entry until `PURGE`; a hidden-Keystone heap refuses a named key at or below its issue mark). The account's stated cost of DN-Q14 (a), that a KWP load into a hidden-Keystone heap names its keys ascending, is marked with it. "For now" is recorded as said |
| **Standing go-ahead** | DN-S2 to DN-S4 on the standing go-ahead of 2026-11-21 (go-ahead-achieving-milestone): every further item is CLA's proposal, adopted and recorded as such, never as the operator's mark |
| **Does not settle** | a push, a merge to `main`, a tag or a version |
| **Recorded at** | this file (numbered §8 on the work branch, §10 at its merge behind DO's §8 and §9); the DN order's header, §4 and §7; its row in `instructions/v3.2.0/index.md` |

## 11. DN landed: push no verify

| | |
|---|---|
| **Word** | *"push no verify"*, given at DN's push gate, after the report that DN closed on its work branch |
| **Mark** | **DN lands on `main`**: the work branch `worktree-dn-heap-s2` (worktree `dn-dd-s4-into-dn-s2`, DN-S1's record to DN-S4's close at `f20ca0e2`, synced with `origin/main` at `55b61512` in `39b227b0`) merged `--no-ff` and pushed with `--no-verify`. The full suite ran 0 failed of 5094 at `9c061907`, and nothing after it changed a build input - the merge of `origin/main` and DN-S4 are documents and bench only - so the hook was not run again; `scripts/sim.sh` 280 runs, 0 failures, there. The close: `bench/v3.5.0/results-dn-close-v3.5.0-48-g9c061907.md`. **Superblock 39**: a volume made by an earlier build does not mount |
| **Skipped on that word** | the pre-push hook |
| **Does not settle** | a tag or a version; the gaps in `known-gaps.md`'s DN section |
| **Recorded at** | this file; this file's row in `instructions/v3.2.0/index.md` |


## 12. DO opened on the standing go-ahead

| | |
|---|---|
| **Word** | *"/go-ahead-achieving-milestone DO"*: the operator named DO |
| **Mark** | **DO is opened** on the session's worktree `dg-wal-segment-body`, on a new branch `worktree-do-frame-table-long-holds` from `48a3276c` (`v3.5.0-55-g48a3276c`); DG's branch and its unpushed record `e98163d2` are untouched. DO-Q0..Q8 are adopted (a) as CLA proposed, and DO-Q9 (the bar's value, 1 ms at 1 Mi resident frames) is added at DO-S0 and adopted (a), **on the operator's standing go-ahead of 2026-11-21 (go-ahead-achieving-milestone)**; none is the operator's own per-item mark. DO-Q3 (a) keeps E2 behind a written proof and the operator's own mark on it. **DO-Q10** (E1 and E3 land though alone they miss the bar) added at DO-S1 and adopted (a) on the same go-ahead. DO-S0 to DO-S2 built on the work branch (`47f7016c` to `7116b668`); **DO-S3's proof is written (the order's §5a) and E2 waits for the operator's own mark**, which this go-ahead does not reach |
| **Does not settle** | E2 (DO-S3's mark is the operator's); a push, a merge to `main`, a tag or a version |
| **Recorded at** | this file; the DO order's header, §4 and §7; its row in `instructions/v3.2.0/index.md` |

## 13. DO's built stages landed: push no verify

| | |
|---|---|
| **Word** | *"push no verify"*, given at DO's stop, after the report that DO-S0 to DO-S2 were built and the close measured, with DO-S3's proof waiting for the operator's mark |
| **Mark** | **DO-S0 to DO-S2 and the close's record land on `main`**: the work branch `worktree-do-frame-table-long-holds` (worktree `dg-wal-segment-body`, `47f7016c` to `e3348475` and this record), merged `--no-ff` over `origin/main` `48a3276c`, which had not moved, and pushed with `--no-verify`. The full suite ran 0 failed of 5101 at `7116b668`, and nothing after it changed a build input (`e3348475` and this record are documents and bench only), so the hook was not run again. The close: `bench/v3.5.0/results-do-close-v3.5.0-61-g7116b668.md` |
| **Skipped on that word** | the pre-push hook |
| **Does not settle** | DO-S3: E2 still waits for the operator's own mark on the order's §5a, so DO is not closed; a tag or a version |
| **Recorded at** | this file; this file's row in `instructions/v3.2.0/index.md` |
