# Raft marks - 2026-12-05

The operator's words of 2026-12-05 (KST), recorded in English. Sections
are appended as words arrive; an order's own stage log may carry earlier
marks of the same day.

## 1. BTREE-AB-001-Q1 marked (b): an emptied leaf unlinked by the retire, its page freed after a grace

| | |
|---|---|
| **Words** | On KG-520 (an emptied leaf stays in the chain; `oc_new_order`'s leaves 700 -> 5,902 in 600 s, against PostgreSQL, whose index vacuum takes an empty page out of the chain), *"It has to be retired at once and its page allocated."*; to CLA's answer - the unlink at once, but the page's reallocation after a grace, since a walk parked holding the leaf's id fetches it again by id (`src/exec/step_vm.cpp:2724-2745`, DE-Q8) and would read the page's next owner (`[quiet-wrong]`) - *"Go with the grace. To dev."* |
| **Mark** | **BTREE-AB-001-Q1 (b), F3, the operator's own mark** (TXN-AA-002-R6 met for F3): the engine's retire unlinks a btree leaf left with no keyed slot at once (left sibling, leaf and parent exclusive, one logged record), the leaf marked removed with its right link kept, and its page freed only after a grace outlasting every task that could hold its id. F2 and BTREE-AB-001-Q3 withdrawn. Recorded by CLA in a claude.ai session on `btree-ab-001-q1-unlink` from `e319e6c54` (`origin/dev`), documents only; nothing built, run or measured |
| **CLA's proposal not taken** | Q1 (a), F2 (a droppable bypass table): one or two stages, nothing on disk. The operator's F3 is persistent and bounds the chain across restarts |
| **Adopted with it, under the standing go-ahead** | BTREE-AB-001-Q7 (a): F1 (S1, no stored fact) kept beside F3 until S3 lands; the operator's words left it unanswered, and it is not `[quiet-wrong]` |
| **Does not settle** | the grace's form (BTREE-AB-001-Q5) and the unlink's record and a crash before the free (BTREE-AB-001-Q6), both `[quiet-wrong]`, the operator's, proposed at S2; whether a parent's leftmost child and an emptied parent are removable (S2); the close's method (Q4) |
| **Recorded at** | this file; `workorder-btree-ab-001-emptied-leaf-out-of-the-walk.md` (status, §0a, §2, §3, §4, §5, §6, §7); `index.md`; `milestones.md` |
