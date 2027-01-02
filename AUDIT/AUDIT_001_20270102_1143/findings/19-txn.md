# 19-txn - transactions, visibility, undo, locks

Worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Every claim is read from
source; nothing was built, run or measured.

## Coverage

Read in full: `include/kds/txn/{holder_progress,instance_visibility,lock_table,manager,owed_values,read_view,recovery_undo,row_compensation,trx_id,undo_log,undo_page,varheap_release,visibility}.hpp`
and `src/txn/{instance_visibility,lock_table,manager,owed_values,recovery_undo,row_compensation,trx_id,undo_log,undo_page,varheap_release,visibility}.cpp`.
No slice file left out.

Owning specs: `docs/spec/txn.md` lines 1-1620 and the rest to 1975; `docs/rules/rules.md` §3's table
only, in part (the other sections not read). Outside the slice, in part: `src/server/command_dispatcher.cpp`
(wait loops, borrow sites, write walk), `src/exec/step_vm.cpp` 3790-3990, `src/exec/fk_check.cpp` 360-430,
`include/kds/sched/unit_stamps.hpp`, `include/kds/storage/varheap_reuse.hpp` 1-200, `include/kds/base/latch.hpp`.

## Findings

### 19-1. Under `lock_wake = first`, the server default, a waiter that is not woken keeps its wait-for edge to the decided holder, so an ordinary deadlock goes undetected until the fault net
Lens: risk (stall; also scaling under contention)
Severity: medium
Confidence: high
Where: `src/txn/lock_table.cpp:692-724` (`WakeAdmissible` flips only admissible waiters), `:382-413` (`NoteWaitFor` tests a cycle only when an edge is added), `include/kds/server/expeditor.hpp:532` (`lock_wake_first = true`); the one edge a park draws: `src/server/command_dispatcher.cpp:672`, `:1163`, `:1278`.
Scenario: explicit transactions H, W1, W2. H holds row r, W2 holds row s. W1 and then W2 wait on r: edges W1->H, W2->H. H commits. `WakeAdmissible` flips W1 and leaves W2, whose mode W1's claim excludes. W1 is granted r. W2 is still parked, so it does not re-ask, and its edge still names H. W1 now writes s, held by W2: `NoteWaitFor(W1, W2)` walks W2 -> H -> end, finds no cycle and parks. The real cycle is W1 -> W2 -> W1. It ends when W2's statement reaches `lock_wait_fault_net_ms` (1 s by default); both transactions hold their rows until then. The refusal names H, which decided long ago, as the holder "which has not decided" and reports an undetected deadlock. `LOCK ADVISORY ... WAIT` has the same shape (`:1278`), bounded by its own wait bound. The same gap opens when a third transaction barges into r ahead of W2. Under `every`, W2 is flipped, asks again and draws W2 -> W1, so one of the two edges closes the cycle and its waiter is refused at once.
Checked: the edge is drawn once per turn of the wait loop, and the loop turns only when the slot flips or the net fires. No other writer of `wait_edges_` exists (`NoteWaitFor`, `ClearWaitFor`). H's own edges are cleared at its release; edges that name H are not. `txn.md` §5 and the recorded residues of `first` (KG-528 to KG-531), KG-065 and KG-364 do not mention it. Never a wrong answer.
Proposal: when a selection under `kFirst` leaves waiters unflipped, or a grant is made past them, re-point their edges to the transaction that now holds the unit, with the cycle test run at that moment (collected under the partition latch, applied under `wait_latch_` after it is released). Trade-off: one trip to the instance-wide graph latch per contended handover. Simpler alternative: flip the waiters that are held off by a *new* holder once so they re-ask; that gives back part of the re-runs `first` saves. A two-core test with the three transactions above should pin it.

### 19-2. A transaction's rollback trail keeps every overwritten row's full before-image in heap memory, with no bound but `max_rows_touched`
Lens: risk, perf
Severity: medium
Confidence: high (that it is unbounded); the effect on a given host is not measured
Where: `src/txn/manager.cpp:259-273` (`NoteOverwrite`, `entry.image.assign`), `NoteInsertOver` `:321-336`, `include/kds/txn/manager.hpp:125-142`, caller `src/server/command_dispatcher.cpp:20748`; default limit 100,000,000 rows, `manual/server/server.md:176`.
Scenario: `UPDATE t SET v = 1` with no WHERE declares one range unit, so `max_locks_per_txn` does not bound it. Each row adds a 64-byte `TrailEntry` (by layout arithmetic) and a separate allocation of the row's size. 10 million rows of 200 bytes is at least 2.6 GB on the server's heap, outside `buffer_pool_frames`, and the default limit admits ten times that; the process can be killed by the OOM killer, taking every session with it. The same bytes are already in the undo record written one step earlier. At the decide `trail_.clear()` frees one allocation per row in one unyielding loop on the reactor, and `Abort` compensates the whole trail the same way (`manager.cpp:641-650`). On the UPDATE path the copy is one malloc and one memcpy per row, for a path weighted 25.
Checked: `known-gaps.md`, `bugs/`, `pending/` and `txn.md` record the trail as in-memory (§6) and state no bound or cost. `TrailEntry`'s comment gives a reason - rollback must work whether or not the undo record is reachable - so the copy is deliberate. An active transaction's undo pages are never recycled (`UndoLog`'s `kOpen` rule), so the record is reachable except on a device read failure, which the failed-compensation path already handles by stopping the log.
Proposal: keep the undo pointer in the trail entry and read the image back at rollback; keep the in-memory image only under a byte budget. Trade-off: a large rollback reads undo pages, and a read failure there fail-stops the log where today it would not. A cheaper first step: bound the trail's bytes per transaction and refuse `ResourceExhausted` past it.

### 19-3. Every lock-table operation scans its partition linearly and every named-key INSERT scans the transaction's whole ledger, so one bulk transaction costs O(N^2) and lengthens every other session's latch hold
Lens: perf, scaling
Severity: medium
Confidence: high on the code; the cost to other sessions is not measured
Where: `src/txn/lock_table.cpp:128-133` (`FindEntry`), `:183`, `:562-593` (`ReleaseHeld` finds, erases from the middle, then `WakeWaiters` latches and finds again, `:440-464`); `include/kds/txn/lock_table.hpp:608-613` (`HoldsCovering`), asked per row at `src/server/command_dispatcher.cpp:13622` (named-key INSERT), `:12773` (`TupleKeyPlaced`), `:10183`.
Scenario: a transaction inserting N rows with named keys, embedded primary keys included, takes one tuple unit a row. Row k asks `HoldsCovering`, a scan of k entries: about N^2/2 comparisons, 2*10^9 at the 65,536 cap. Its units also fill the 64 partitions, about 1,024 entries each, at that cap, so until it decides every other session's point write scans up to 1,024 entries under that partition's latch at its acquire and twice at its release. The bulk loader makes unrelated point writes slower on every core.
Checked: partly recorded. KG-050 has the ledger scan for foreign-key parents and the O(n^2/64) decide; H41 has `ReleaseIf` per unique-key row; H45 the third latch. Not recorded: the scan at acquire, the cost to *other* sessions, and the named-key INSERT's ledger scan, which needs no foreign key and no unique index.
Proposal: (a) have `TryAcquire` report "already covered" against "newly granted"; the covered test is already made at the entry, so the callers' `HoldsCovering` goes. That is a small change with no new structure. (b) Index each partition's entries by key hash (open addressing). (c) Do the wake selection inside `ReleaseHeld`'s hold when the entry has waiters, and skip it when it has none. Trade-off: (b) costs memory for idle partitions; (c) lengthens the release's hold only where there are waiters.

### 19-4. The instance's floor shares a cache line with the commit ceiling that every commit stores, and the fix proposed for the per-core slots does not cover it
Lens: scaling
Severity: low
Confidence: medium (layout read in source, not printed by a compiler; no figure)
Where: `include/kds/txn/instance_visibility.hpp:780-788` (`floor_`, `horizon_reclaim_gap_`, `commit_ceiling_`, 24 contiguous bytes), `:756-767` (`cores_with_unresolved_`, `open_ddl_`, `ddl_generation_`, `slots_in_use_`); readers `include/kds/txn/read_view.hpp:111`, `SnapshotCeiling`; writer `src/txn/instance_visibility.cpp:353`.
Scenario: a scan reads `floor_` for every row not stamped always-visible. Each commit on any core stores `commit_ceiling_` and invalidates that line on every scanning core, though the floor moves only at a reclaim pass. Likewise each 0<->1 change of a core's unresolved count writes the line that holds `slots_in_use_`, which every mint loads. The cost is one line transfer per commit per reading core.
Checked: H27, H38 and H40 (`docs/pending/v3-4-and-architecture-audit.md`) record the unaligned 72-byte `CoreVisibilitySlot`, which still stands at `instance_visibility.hpp:280`; none names these instance-level fields.
Proposal: put `floor_` and `slots_in_use_`, both read-mostly, on a line of their own, `commit_ceiling_` on another and `cores_with_unresolved_` on a third, in the same change as H27/H38. Trade-off: under 256 bytes an instance; take it only with an interleaved A/B at `cores` 4 and 8.

### 19-5. Each commit allocates a hash node inside the instance-wide window latch, and a reclaim pass walks the window twice and frees nodes inside it
Lens: perf, scaling
Severity: low
Confidence: high on the code; no figure
Where: `src/txn/instance_visibility.cpp:332-356` (`window_.try_emplace` under `window_latch_`), `:424-465` (`RunReclaim`: one walk to find the floor, one to erase), map at `include/kds/txn/instance_visibility.hpp` `window_`.
Scenario: every writing commit on every core takes this latch and may enter the allocator under it. A reader resolving a row above the floor takes the same latch (`LookupCommit`, `:361-373`), so an allocation that goes to the kernel, or a rehash, holds up every such reader. With the floor held by an old snapshot the window grows, and each admitted pass walks all of it under the latch.
Checked: the pass's frequency is amortised by `reclaim_at_` and `reclaim_skip_ids`, and the latch spins up to `latch_spin_us`, which helps only short holds. KG-525 and the first KG-526 record burn and CPU costs near this, not the allocation or the double walk.
Proposal: a flat open-addressed table keyed by id, or an id-indexed ring above the floor (ids are dense from per-core windows), with growth prepared outside the latch. Trade-off: a ring is sized by the id span, which an idle core's low cursor can stretch; the open-addressed table has no such case.

### 19-6. The early-carve half of `TrxIdSequence` does nothing in a served instance and is still called every tick
Lens: dead
Severity: low
Confidence: high
Where: `src/txn/trx_id.cpp:276-310` (returns at once when `lead_ != nullptr`), `include/kds/txn/trx_id.hpp:283`, `:323` (`ahead_`, `pending_`); both production sequences get a lead: `src/server/expeditor.cpp:1534`, and `src/server/core_runtime.cpp:244` from `expeditor.cpp:2645-2647`; tick callers `expeditor.cpp:3004`, `core_runtime.cpp:455`, through `TransactionManager::CarveAheadIfLow` (`include/kds/txn/manager.hpp:915`).
Scenario: no failure. A second carve path, with its own staged-sync state, exists for test fixtures that pass no lead (`tests/core_runtime_test.cpp:191`, the two-core rig) and so tests a mechanism the server does not run.
Checked: the comment at `manager.hpp:906-910` states that it does nothing in a served instance. Used by tests only, beside it: `LockTable::{EntryCount,WaiterCount,WaitEdgeCount,LatchOf}`, `InstanceVisibility::InFlightCount`, `TransactionManager::{ActiveCount,tracked_transactions}`, `has_block_ahead`, `has_block_pending`. Those are observation points and may stay.
Proposal: give the fixtures a `TrxIdLead`, then delete `CarveAheadIfLow`, `ahead_`, `pending_` and both tick calls. Trade-off: the tests of the early carve go with it, and the fixtures change.

### 19-7. Three statements in the spec and headers disagree with the code
Lens: risk (documentation)
Severity: low
Confidence: high
Where and what:
- `docs/spec/txn.md:716` says `in_flight_at_mint` is "another transaction was live on the minting core"; the code sets it from the instance-wide `AnyUnresolved()` (`src/txn/manager.cpp:109`), and `cabin.md:518` says it is the instance's fact. A reader who trusts `txn.md` could narrow the Cabin banking gate to one core, which would be quiet-wrong.
- `docs/spec/txn.md:408` and `include/kds/txn/undo_page.hpp:80` cite `UndoLog::PageCount()`, which does not exist (it is `LivePages()`).
- `docs/inflight/known-gaps.md` uses the number KG-526 for two different entries (`:2081`, `:6513`).
Scenario: a later change made from the wrong sentence.
Checked: read side by side at this commit.
Proposal: correct the two sentences; renumber one KG-526.

## Recorded and still open

- H27, H38, H40, H60 (`docs/pending/v3-4-and-architecture-audit.md`): unaligned 72-byte visibility slot; two ceiling walks a mint; a reader lease republishes all core bounds, walking `live_` twice (`src/txn/manager.cpp:806-830`, `:968-998`).
- H45: `ReleaseHeld` always takes the partition latch a second time (`src/txn/lock_table.cpp:592`). H41: `ReleaseIf` is one pass over the ledger.
- H19: a peer's idle-id burn runs only while the drain interval is above 0 (`src/server/core_runtime.cpp:452-454`).
- KG-050: ledger scan and O(n^2/64) decide. KG-051: a moved row's undo head is read after the leaf visit, cured by the recycle-epoch retry.
- KG-063, KG-458: a read or a unique refusal can answer a commit a crash would lose.
- KG-460: write skew outside the named units.
- KG-065: a wake is not a grant. KG-364: the index drain draws one edge to the front of its set.
- KG-067: a standing fence makes each tuple ask probe all 64 partitions. KG-069: a hot row's refusal is not a lock's.
- KG-525, KG-526 (first), KG-472: idle burn under an old snapshot, TXN-AA-003's CPU, the unpriced ceiling wait.
- KG-528 to KG-532: residues of `lock_wake = first` and of defaults that differ from the tree's.

## Checked and sound

- Mint against reclaim: the bound is lowered before the ceiling is read, markers are read before the horizon, and a marker is set under the window latch, so no snapshot covers a commit it cannot find.
- Floor computation: the unresolved bound is stored before the cursor and read after it, so the floor cannot pass a live id.
- In-flight tables: a descending scan against swap-remove cannot hide a live id, a republish included.
- Decide order (window entry, bounds, marker, retire, schema word, borrows): a waiter woken by the release finds the commit published; one still hidden by another marker waits on the ceiling.
- Floor passing a rolled-back writer during an undo walk: excluded by the leaf's shared hold; the foreign-key reverse walk, which has none, retries on the recycle epoch and on a newly visible writer (`src/exec/fk_check.cpp:360-420`).
- Fence counter: publish, then verify, under the taker's partition latch; a tuple and an interval cannot both be granted.
- Wake registration under the latch that saw the holder: release-then-wake in two holds loses no wake under either policy.
- Undo page recycling and relaxed-commit losers; recovery undo is idempotent over a part-finished rollback.
- Var-heap release: a slot cannot be reused before its releasing transaction's end record, so a mount's second release cannot hit another value.
- Transaction-id lead: no id is issued above a durable ceiling, and `SetLead` runs before the manager publishes a cursor on every core.
