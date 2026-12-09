# Five create-fill-drop rounds grow the volume by more than one round's relation

**What is wrong.**
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
(`tests/drop_table_reclaim_test.cpp`) fails every time it is run:

```
tests/drop_table_reclaim_test.cpp:299: Failure
Expected: (growth) < (round_pages), actual: 68 vs 40
after round 1: 41 pages; after round 5: 109; one round's relation holds 40
```

Each round creates a relation, fills it with 3,000 rows, drops it, shuts
down cleanly, mounts and drives core 0's reclaim to no pending tombstone.
The cell's bound is that four more rounds leave fewer allocated pages than
one round's relation holds; they leave 68, 17 a round, against 40.

The cell's own comment names its allowance: "the undo pages a run leaves
behind (UP4, `txn.md` §4.1), which BF does not reclaim; it is far below one
round's relation pages at this fill". **Not established**: whether the 17
pages a round are that allowance grown past the bound - the cell's bound
gone stale under a change to what a fill leaves in undo - or relation pages
the reclaim no longer frees. The check that would say: `PagesOf` for the
dropped oid after the settle, and the undo extent's page count, per round.

**Verified at.** `f1ccec2d3`, whose build inputs are `origin/dev`'s at
`6da719f99` (`v3.6.20-5-g6da719f99`), and at `6bcd4f139`: built Debug and
run under `ctest` at both on 2026-12-07 during WAL-AF-001, which found it
and did not cause it. Failed again, with the same 68 against 40, at `60f47bf65` (`wf-wal-af-003`, WAL-AF-003-S1's base) on 2026-12-08, run twice from a copy of that tree, and on S1's own tree in its full suite. Failed again, the same 68 against 40, at `61a0993ec` (`origin/dev`, WAL-AG-001's opening commit) built Debug from a copy of that tree on 2026-12-08, and on WAL-AG-001-S1's tree in its full suite, whose mounts run no cadence checkpoint. Failed again on TMPL-AA-001-S1's tree (worktree `tmpl-aa-001-delivery-as-one-call`, base `61a0993ec`) in both of its full suites on 2026-12-09, and alone three times in a row there. Failed again, the same 68 against 40 (41 pages after round 1, 109 after round 5), on TMPL-AB-001-S1's first tree (worktree `wf-tmpl-ab-001`, over `17270e760`, whose build inputs are `2582d73b4`'s) in its full suite on 2026-12-09, and with the same figures on that stage's second tree (over `e27bfb0f1`) in its full suite the same day; not run again from a copy of that base in that session. Which commit first failed it is not established; no
entry of `known-gaps.md` and no file here named the cell.

**Reproduction.**

```
ctest --test-dir build -R 'DropTableReclaimTest.FiveCreateFillDropRounds'
```

**What it costs.** If the pages are undo's: nothing but a stale bound, and
space a fill-and-drop workload does not get back (already UP4's statement).
If they are the relation's: a dropped relation's pages are not all
reclaimed, which is space, never an answer - a page the reclaim leaves is
allocated and unreachable, counted by the volume census
(`sys.volume_census`). Neither reading is a quiet wrong answer.

**Fix.** Unscheduled. No work order carries it.
