# Raft marks - 2026-12-04

The operator's words of 2026-12-04 (KST; 2026-12-03 23:54 UTC), recorded
in English.

## 1. WAL-AC-001 amended: the undo record as the old bytes of the changed ranges; steal read first

| | |
|---|---|
| **Words** | On the perf archive's report, *"Why is the WAL file size larger than PostgreSQL's?"*; to CLA's answer (old row logged as undo, splits, page images), *"If a row's redo walks back up the chain anyway, would a HOT-update way hold up as a trade-off? I thought a full image had to be there for recovery to work at once."*; to CLA's answer (redo walks no chain; a page image, not a row image, is what a torn page needs; PostgreSQL's small update comes from keeping the old version in the heap page; the smaller lever is a delta in both halves, and whether KDS steals decides whether undo can be skipped), *"Put the undo delta in, and check first whether it steals."* (all given in Korean in a claude.ai session) |
| **Mark** | **`workorder-wal-ac-001-update-redo-as-changed-bytes.md` amended, still not opened**, by CLA on `wal-ac-001-undo-delta` from `d020817e` (`origin/dev`), documents only; nothing built, run or measured. `[operator]`: that the undo delta goes into WAL-AC-001, and that steal is checked first. `[source-read]`, CLA's, at `d020817e` (§1a of the order): **KDS steals** - the writeback's only gate is the log's (`docs/spec/eviction.md:45`, `src/storage/device_page_store.cpp:2329`), `txn.md` §3.3 (`docs/spec/txn.md:412`) says a loser's write may be on a page written back before a checkpoint, and recovery repeats history then rolls losers back from the undo pages (`src/wal/recovery.cpp:51-56`, `:97-108`). So the before-image stays durable; only its form is open. `[design]`, CLA's: U1 (a new undo type carrying the old bytes of the redo record's ranges), H7 to H10, R2 narrowed, R2a, R2b, Q8 to Q10 |
| **What CLA's answer said that the order corrects** | The answer said "the undo is the bigger cost" from the update's record sizes (146 B redo, 170 B undo). GA's paper reading of V3 puts the undo half's reach at 3.6 to 3.7 % of scenario 5's log after V1 (28 B an update), about the redo half's; the two together about 7 points, under GA-Q3's tenth. The larger undo-side part, the undo append's logging (V4, 12.3 to 12.7 %), is not in this order |
| **Does not settle** | whether the order is opened (Q0); the cells, the bar, the forms, the checks, the format event (Q1 to Q5, Q8, Q9); what an in-place writer under a U1 chain takes (Q10); V4 |
| **Recorded at** | this file; the order (§0, §1a, §2 to §9); `index.md`; `milestones.md` |
