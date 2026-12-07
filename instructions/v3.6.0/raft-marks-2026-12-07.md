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
