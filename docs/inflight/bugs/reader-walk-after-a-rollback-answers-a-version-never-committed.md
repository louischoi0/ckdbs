# A reader's undo walk made after its row's writer rolled back answers a version never committed

**What is wrong.** A reader copies a row whose writer its snapshot cannot
see, releases the leaf, and only then walks the row's undo
(`src/exec/step_vm.cpp`, "MVCC, phase 2: the walk, with no span live").
Nothing keeps the writer undecided across that span. A registered snapshot
holds the floor below a **commit** it cannot see
(`InstanceVisibility::RunReclaim`: only a window entry above the horizon
pins the floor); a writer that **rolled back** has no entry, so once its
rollback is done a reclamation pass raises the floor past its id whatever
snapshots are live. `ReadView::Visible` answers every id below the floor
visible. Two wrong reads follow, by the same steps as the foreign key
reverse check's before its cure (`known-gaps.md` KG-051):

- **The writer wrote the row twice.** The head record's earlier writer is
  the writer itself; the walk classifies it after the floor has passed it,
  reads it as visible, and answers the writer's own first version - a row
  no transaction committed. **Run** (below).
- **A growth reuses the page the head record lies on** (the purge settles
  a page by the floor alone, `include/kds/txn/undo_log.hpp`). The walk
  reads whatever record is at the head's address: `Corruption` if it is
  another key's, and another relation's row with the same Keystone id as
  the row's earlier version. **By reading, not run** on this path.

`docs/spec/txn.md` §3.7 and `include/kds/txn/visibility.hpp` say a view
registered with the horizon cannot meet a recycled record; that holds for a
writer that committed, not for one that rolled back.

**Verified at** `da3df5af8` plus the KG-051 cure's commit, on worktree
`agent-a1e6ca593327fc5fd`, Debug build, one thread:
`FkParentHoldTest.DISABLED_AReadersWalkAfterItsRowsWriterRolledBackAnswersAVersionNeverCommitted`
(`tests/fk_parent_hold_test.cpp`; run with
`--gtest_also_run_disabled_tests`). `k(1, pid = 7, n = 0)` committed; a
mover runs `UPDATE k SET pid = 8 WHERE id = 1` and `UPDATE k SET n = 5
WHERE id = 1`; inside the reader's fetch of the head's undo page the mover
rolls back and `InstanceVisibility::Reclaim` runs. `SELECT pid, n FROM k
WHERE id = 1` answers `8,0`; the committed row is `7,0`.

**What the reproduction does not show.** The seam
(`testing_race::ActOnFetchStore`) stands in for another core, on one
manager and one log. One core's reader does not suspend between its leaf's
release and its walk, unless the undo page's fetch is one that parks
(`eviction.md`, the disk queue) - not traced. Two cores have not driven
it. The window is the reader's span between a leaf's release and its
classification of the head record's earlier writer, in which another core
must finish a rollback of that row and any core run a reclamation pass.

**Cost.** A quiet wrong answer: a `SELECT` returns a row version that was
rolled back.

**Fix, not scheduled.** The reverse check's two tests apply as they stand
(`foreign-keys.md` §4): bracket the walk with `UndoLog::RecycleEpoch` and
ask the view about the head's writer again after it, re-reading the row on
a failure. On the read path that is two atomic loads and one window lookup
for each row walked, and a re-read of the row. Holding the floor at a
registered reader's oldest unresolved writer would close it at the source
and keeps undo longer. Neither is chosen.
