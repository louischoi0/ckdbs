# AUDIT_001 - whole-engine audit by reading

Opened 2027-01-02 11:43 KST, closed 12:09 KST. Tree: worktree
`audit-whole-engine` at `08b0c1efe` (`v3.7.12`, `origin/main`). No tracked
source was changed.

Files: `INDEX.md` (all 212 findings), `findings/` (one file per reader, with
scenario, what was checked, proposal and trade-off), `repro/` (scripts; outputs
in `repro/out/`), `mechanical-dead-candidates.md`, `slices/`, `BRIEF.md`.

## 1. Verdict

The engine has wrong answers and mount refusals that need no hardware fault.
Of the 21 findings rated critical or high (20 distinct defects), **12 were
reproduced by running the server or the library**, 2 were confirmed in the code
a second time, and 6 rest on reading. The defects sit at the joints between
subsystems, not inside them: a catalog memo beside DDL, a rollback beside a
crash, a latch beside a nested walk.

Fix first: 23-1 and 23-2 (one statement kills the instance), 18-1 and 06-1
(a crash leaves a volume that will not mount, or a table that lost leaves),
then 31-1 with 02-1 (dangling foreign keys, missed rows), 24-1 and 09-1.

## 2. Scope and method

- Read: every line of `src/`, `include/` and `contrib/`, 203,106 lines in 25
  slices, one reader a slice; each reports its slice read whole. Four
  cross-cutting traces followed: compiled statements beside DDL (31), crash
  schedules (32), answer equality across access paths (33), shared writes per
  statement (34). `tests/`, `sim/`, `tools/` and `scripts/` were read only
  where a claim needed them.
- Dead code was also asked of the linker (`--gc-sections`).
- Reproductions ran on Debug and Release builds of `08b0c1efe`.
- A differential run compared 653,972 random `SELECT`s (inner joins, nested
  `IN`/`NOT IN`/`EXISTS`, `OR`, aggregates, NULLs) with SQLite: **0
  differences**, 4 seeds, tables of at most 40 rows, int64 only, one session.
  Adding subqueries that project an enclosing column gave 205 differences in
  about 139,000 answered statements. The six printed all have 09-1's shape; the
  other 199 were not inspected.
- **Not executed**: the test suite. **Not measured**: any throughput, latency or
  scaling figure. Sections 5 and 6 rank by counts in the code, not by cost.

Status words: **REPRODUCED** (run, output in `repro/out/`), **CONFIRMED** (the
cited code read a second time outside the reader), **READ** (one reader's
source reading; two where stated).

## 3. Quiet-wrong

### 3.1 High and critical

| # | What goes wrong | Status | Proposal |
|---|---|---|---|
| 06-1 | After a crash, reclaim of an undone `CREATE TABLE` finds unlinked leaves by owner oid. A new relation issued the same oid loses live leaves: ids vanish, walks stop on a missing page | REPRODUCED (library test with a control) | At a mount's `undone_create` job skip the pending-leaf and index-job steps; seed `oid_sequence` above undone oids |
| 31-1 A | A `CALL` validates the catalog memo at its head only. A `REINDEX` and an insert committed mid-call are missed by a later body statement | REPRODUCED: 124 of 124 rounds where the insert preceded the call's end by over 25 ms; control without `REINDEX` 0 of 207 | Ask `MemoIsCurrent()` at each body statement |
| 31-1 B, 02-1 | A child table created and filled while a parent `DELETE` or key `UPDATE` runs is not checked; a dangling foreign key commits | REPRODUCED: 249 of 465 `CALL`s; also a plain `DELETE` at `cores = 2` | Ask the memo again after the parent row's `X` is granted, before `fkeys_in` is trusted |
| 24-1 | `DROP CABIN` erases an in-flight recording's mark, so the walk banks a set without a row committed during it; a join compiled before the drop is served that set | REPRODUCED: 3 misses in 464 rounds, 3 in 47 | Keep the mark as false in `Forget`; `Commit` refuses a key with no mark |
| 09-1 | A subquery projecting an enclosing block's column (`x IN (SELECT outer.y FROM ...)`) is classified as reading nothing outside: empty, missing or surplus rows | REPRODUCED | Count `SubChain::value` in the three reference tests (`step_compiler.cpp:3178-3247`, `:5070-5101`) |
| H2 (recorded 2026-11-20) | A write or `FOR UPDATE` whose `WHERE` holds a subquery claims collected rows without testing the `WHERE` again. A `DELETE` removed a row that never matched | REPRODUCED for `UPDATE` and `DELETE` | Test the `WHERE` again after the claim; correct `txn.md:1251-1260`, which says "never a wrong answer" |
| 08-1 | A hole in the WAL archive ends `--restore-target latest` or a time target at the hole, silently | CONFIRMED | List later archived segments; refuse and name the missing one |
| 18-2 | Media damage in an earlier unsealed log segment reads as a torn tail; later commits are dropped silently | CONFIRMED | `Corruption` when an unsealed segment is not the last |

### 3.2 Medium and low

- 15-4 / 02-2, **REPRODUCED**: a rename acknowledged as done is undone by
  `ROLLBACK` after an `ALTER` of the same column, leaving two live columns of
  one name.
- 11-4, 11-5, **REPRODUCED**: `NOT IN ((SELECT ...))` over an empty result drops
  every row; an `ORDER BY` position past int64 wraps to another column.
- 02-3 (`DROP TABLE` can drop a relation renamed away while it waited), 08-2,
  08-3, 08-5, 18-3, 17-1 (restore accepts a wrong, short or damaged source and
  reports success), 31-2, 07-5, 23-9: READ.
- 12-1 / 23-7: `WHEN ARG(k)` reads the wrong argument. Wrong plan, same rows.

## 4. Risks and errors

### 4.1 High and critical

| # | What happens | Status | Proposal |
|---|---|---|---|
| 23-1 | Nested subqueries in `a = NOW() - (SELECT ...)` recurse in the parser with no bound. 19,225 bytes of SQL killed the server with SIGSEGV, Debug and Release; `C_PARSE` alone reaches it `[source-read]` | REPRODUCED | One nesting counter on every recursive production |
| 23-2 | A `UNION ALL` chain compiles one recursion per operand. 171,008 bytes killed the server, both builds | REPRODUCED | Cap the operands, or compile the chain in a loop |
| 18-1 | Insert then update of one row, then a crash during `ROLLBACK`: every later mount refuses `Corruption`. Matches the open bug `mount-undo-finds-no-leaf-for-a-row-after-io-faults.md` | REPRODUCED: 5 of 8 kills | When overwrite or delete-mark undo finds no row, accept an older insert of the same key in the chain as already undone |
| 32-1 | The same class for the var-heap: a cut between a spill's undo record and the `PAGE_INIT` on a reused leaf refuses every mount | READ | Treat a page of another class or owner as nothing to release, in recovery |
| 16-1 | If page 1 reads as zeros the volume is taken as new: pages 0, 1, 5, 6, 7 and 17 were overwritten before the identity refusal, and restoring page 1 did not help | REPRODUCED | Check the log identity and page 0 before any bootstrap write |
| 15-1 | `BEGIN; CREATE TABLE ... CABIN; DROP CABIN; ROLLBACK` stops the instance's log for every session until restart | REPRODUCED | Refuse `TxnConflict` when the row retired is another open transaction's |
| 15-2 | The same through the Cabin controller (off by default), then a refused mount | READ | Closed by 15-1's check |
| 01-1 | A `CALL` ending in a walked `SELECT` sends rows before its commit and is rolled back if the client reads slowly (12,000 of 30,000 rows, then `ERR`) | REPRODUCED | Hold the body's rows until commit, or let the send wait |
| 10-1, 03-2 | The outer leaf stays latched through the inner walk; a writer on another core spins its reactor. With writers present all 8 sessions on both cores stalled for the walk in 3 of 3 Release runs; without them one core's sessions did not | REPRODUCED | Release the leaf before the inner step; resume by key or slot |
| 03-1, 10-2 | An unlink takes left then right, a self-join right then left: two cores spin for good | READ, by two readers | 10-1's fix, or try-acquire in the unlink |
| 15-3 | `CheckNameFree` rescans `sys.objects` while holding a later page: page-latch deadlock | READ | Spell the name after the page is released |
| 10-3 | `max_rows_touched` restarts for each outer row of a write with a subquery: about 10^12 decodes admitted, with no yield or cancel | READ | One budget per statement |
| 07-1 | Unauthenticated connections exhaust descriptors; a log segment roll then fails and stops the log | READ | Back off on `EMFILE`; cap sockets before authentication; reserve descriptors for the log |

### 4.2 Medium, by theme

- **Index and storage**: 22-1 (**REPRODUCED**: a wide index becomes permanently
  `Corruption` at row 65,537; `DROP INDEX` recovers), 21-1, 06-2.
- **Resource bounds missing**: 23-3, 23-4, 07-2, 07-3, 07-4, 19-2, 14-3.
- **Backup**: 08-4 (two `BACKUP ABORT`s free live state), 08-6, 25-1.
- **Transactions**: 19-1 (deadlock hidden until the fault net), 14-4 (false
  `ASSERTION_VIOLATION`), 01-2.
- **Plans and DDL**: 12-2 (an order captured on empty tables stays for good),
  14-2, 02-4, 16-2.
- **Core 0**: 20-3 and 25-2 (maintenance back to back, no bound).

### 4.3 Root causes

1. **A memo trusted past its check**: 02-1, 31-1, 31-2, 02-3, 02-4. One rule
   closes them: a fact from the memo is asked again after the lock that makes it
   stable.
2. **Compensation meets a state it has already produced**: 18-1, 32-1, 15-1,
   15-2, 06-1. Mount undo needs "already undone" as an answer.
3. **A latch held across unbounded work**: 10-1, 10-2, 15-3, 22-4.
4. **No depth or count bound before the work**: 23-1 to 23-4, 10-3.
5. **Restore takes absence for the end**: 08-1, 08-5, 17-1, 18-2, 18-3.

## 5. Optimisation

Ordered by reader's severity and the read 45 / update 25 / insert 20 / delete 10
weights. Nothing here is measured; each needs an A/B before and after.

1. **Subqueries**: 09-2, 10-4 (an uncorrelated subquery is re-run for each outer
   row, against the spec), 09-4 (one sub-chain makes every step decode all
   columns). One change with 10-3.
2. **Comma joins**: 11-1, **REPRODUCED**: `FROM a, b WHERE a.id = b.id` through
   the query layer builds the cross product and is refused at 2,000 x 2,000
   rows, where `JOIN ... ON` answers. 11-2: no `LIMIT` or column pushdown.
3. **Cabin and index reads**: 10-6, 24-2, 10-7, 09-3.
4. **Updates**: 13-2, 14-6, 04-4 (a row is decoded and its spills fetched when
   no hook needs them), 22-2.
5. **Foreign keys**: 13-4, a parent `DELETE` walks the whole child even with an
   index on the key.
6. **Prepared statements**: 23-5, `LIMIT ?`, `OFFSET ?` and `LIKE ?` parse again
   at every execution.
7. **Space**: 22-3, midpoint splits leave ascending index leaves half full.
8. **Background**: 13-1, 13-3, 06-3, 24-3.
9. **Recovery**: 14-5, quadratic in a rollback's reservations.

## 6. Core scaling

Counts per statement, tree height 3, one hot relation (34-trace; source counts):

| | Latch holds | Atomic writes on one shared gauge line | Walks over all cores' visibility slots |
|---|---|---|---|
| Point `SELECT` | 9 | 6 | 2 |
| Autocommit `UPDATE` | 31 | 18 | 5 |
| Autocommit `INSERT` | 46 | 28 | 3 |

Expected first limits, by count:

- Reads: the relation's lock partition (H45), the root page (KG-133), the pin
  gauge (20-6).
- Updates: the WAL stream latch (17-2), the lock partition, the window latch
  (34-1, 34-3).
- Inserts: the rightmost leaf (22-4); page 7, taken exclusive for each issued
  key across unrelated relations (15-5 for named keys; BA-S11 designed, unbuilt).
- Only with the feature in use: assertions (14-7), templates (12-3), heaps
  (13-5), misses and writeback (20-1 to 20-5).
- Placement: 05-1, 05-2 and the background work on core 0 (06-6).

Recommendation: remove the work that has no reader first: 20-6 (the pin gauge in
release), 04-1 / 14-1 (the assertion latch with no assertion declared), 34-5,
H45's conditional wake, H53. Basis: by count, `INSERT` 46 to 39 holds, `UPDATE`
31 to 24, `SELECT` 9 to 8, with no protocol change. Trade-off: several edits on
the hottest paths, and the gain is unmeasured.
Then the cache-line layout (34-1, 34-4, 34-7, 19-4), 34-2 (`[quiet-wrong]` if
done carelessly), and BA-S11, which needs the operator's BA-Q8.

## 7. Dead code and removal candidates

**Dead or serving nobody** (delete; no behaviour change):

- `Aggregator::Merge`, `MergeGroup` (11-7); `Coro::Resume`, `sched::WaitFor`
  (25-9); `FingerprintAccumulator::Reset`, `complete` (23-10);
  `CabinStore::observed_value_count`, `FindWaitEvent` and others (24-8);
  `heap::ChainTail`, `BumpPageEpoch` (21-9); `WalStream::Seal` (17-4); two
  unused Cabin statuses (16-8); the column-less `CREATE TABLE` handler (01-4).
- The early transaction-id carve, called every tick and a no-op in a served
  instance (19-6).
- The Bound Cabin location hint, 8 of 32 bytes written per asserted row and read
  by nothing (21-7). A format change, so only with another superblock move.

**Carried in the server for test fixtures only**: the dispatcher's 13 `own_*`
stores and 76 null tests (05-7), its no-manager write arm (02-7), the un-shared
half of `CoreRuntime` (06-8). Trade-off: wide fixture edits (`Dispatch` has over
2,000 uses in tests).

**Used, but better removed** (the operator's decision):

| Feature | Cost carried | Lost if removed |
|---|---|---|
| Cabin controller (24-7) | 2,507 lines, off by default; its Cabins serve no statement unless an administrator's plan names them; owns 15-2, 24-6, H15, KG-054 and the decay bug | Automatic Cabin creation. A report of candidate columns could stay |
| Separate load endpoint (07-12) | About 830 lines, a second transport on core 0 with no TLS or authentication; whole chunks and the commit's sync run in the I/O handler | Nothing, if load frames move onto the default port; that is a milestone |
| `planned` order memo (12-4) | About 112 KiB a core, unread under the default | Repeated searches under `join_order = planned`. Allocating it lazily is the small form |

## 8. Order of work proposed

1. 23-1, 23-2: small, and any session that can send SQL can stop the instance.
2. 18-1, 32-1, 06-1, 15-1 with 15-2: recovery and rollback. Add
   insert-then-update and insert-then-delete to the cut-at-every-record cell.
3. 02-1 with 31-1; 24-1; 09-1; H2: wrong answers in normal operation.
4. 16-1, 08-1, 18-2, 08-2, 08-3: restore and identity checks refuse instead of
   guessing.
5. 10-1, which also closes 10-2 and 03-2; 15-3; 10-3 with 09-2 and 10-4.
6. 07-1, 01-1, 22-1.
7. Section 6's first step, after a baseline under a method the operator names.
8. Section 7's deletions.

Trade-off of this order: throughput work waits behind correctness.

## 9. Limits

- The 6 high findings marked READ, and nearly all medium and low ones, rest on
  reading. Each finding file states what was checked and its confidence.
- Trace 33 covered path equality by reading and did not reach 09-1, 31-1 or
  24-1, which other readers found. Absence of a finding is not a proof.
- Timings in `repro/out/r10.txt` show a stall, not a performance figure.
- Findings recorded earlier and still open are listed at the end of each
  `findings/` file and are not counted in the 212, H2 included.
- 31-1 B's first script (`r31.py`) hit in one run and missed in another;
  `r31b.py` is the one with counts. `r24.py` does not meet 24-1's conditions and
  says nothing about it; `r24b.py` does.
