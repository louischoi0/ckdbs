# 43-reclaim-crash: space reuse, version chains and recovery

State of this file: in progress (first part written 2027-01-02 05:35 UTC).

## Coverage

- `repro/h43_torture.py`: 2 to 4 writer processes over four relations (btree, heap, heap under a `$pkey_` index, btree with an embedded key; each with a `k` index and a unique `u` index), spilled `varchar`, `bytea` and `vector(24)` values of equal, near-equal and chained lengths, 20 % rollbacks, key moves, runs of deletes, deleted keys inserted again; reader processes (single statements over 6 to 9 access paths, `REPEATABLE READ` re-reads, portals paused between batches); one DDL process. `kill -9` or a stop each round, repeated kills during recovery. Oracle: each transaction stamps a head row, so each snapshot is compared row by row with the writer's own history at that stamp.
- Seed 11 (1,024 frames): 37 rounds, 2,301 writer snapshots, 0 violations. Seed 21 (2,048 frames, 4 cores, 4 writers): 25 rounds, 1,860 writer snapshots, 0 violations.
- `repro/h43_snap_ddl.py`: an old view beside `DROP COLUMN`, `PURGE DROPPED COLUMNS`, `ADD COLUMN`, `ALTER COLUMN TYPE`, `CREATE INDEX`, `REINDEX`, `PURGE INDEX`; spilled columns swapped and assigned to themselves, then churned. Both storage kinds, no wrong answer.

- Seed 12 (Release, 3 cores, short rounds): 28 rounds, 828. Seed 22 (btrees, 800 keys a writer): 16 rounds, 282. Seed 23 (heaps): 24 rounds, 657; its one report is a documented refusal of a read under a full pool (`eviction.md` 3.3, "A refused read is not re-run"). Seed 14 (equal and chained lengths): 39 rounds, 1,641, 0 violations.
- Power cut (`repro/h43_power.c`): first run 6 rounds, 138 writer snapshots, 0 violations; the longer runs are pending.

## Findings

None so far.

## Not reproduced

- **A heap slot a long rollback retired, freed and taken by another transaction before the rollback's `TXN_ABORT`, then a crash.** `HeapSlotRelease::Collect` (`src/exec/heap_release.cpp:106`) takes a dead slot without asking whether its writer is in flight, and recovery's heap arm refuses the mount where another key stands at a loser's address (`src/txn/recovery_undo.cpp:216`). `repro/h43_rollback_slot.py`, 6 attempts with rollbacks of 1.9 to 5.9 s beside up to 1,874 inserts on the other core: no slot was reused. Reason found by reading: the purge judges an index entry under its row's tuple unit (`index.md` IX2b), which the rollback holds to its end, so the entry stays and `Verify` keeps the slot back.


**Stopped at 2027-01-02 15:28 (KST)** by the run's 85 % budget line, before the
hunter's own close. Empty sections above were not reached; they are not a pass.
