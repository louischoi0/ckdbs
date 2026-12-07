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
