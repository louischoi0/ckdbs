# The known gaps, entry by entry: which order covers each, and the order they come in

Written 2026-11-29 on the operator's word (`raft-marks-2026-11-29.md` §10):
*"Sort out the items of the known gaps that no milestone has dealt with, and
write milestones so that all of them are covered. It need not be one to one:
work out what must come before what, number them, then commit and push all
of it."* (given in Korean, rendered here). By CLA in a claude.ai session in
the main checkout on `main` at `41da315bf`, documents only. **It is an index
and decides nothing**: each order's header is the authority on its status,
and `docs/inflight/known-gaps.md` on what an entry says.

`known-gaps.md` at `41da315bf` holds **455 top-level entries** under 58
headings. 24 of them were already the subject of an order that is written or
open (EC 13, ED 6, DY 3, CR 2); the other 431 were covered by no order that
is not closed, and the seventeen orders EW through FM, written with this
file, take every one of them. **Covered means an order names the entry in
its §1**, not that anything is decided, built or opened.

## 1. How an entry is numbered

`KG-<n>` is the entry's position in `known-gaps.md` at `41da315bf`, counting
the top-level list entries (a line that begins `- `) from the top of the
file; `line` is its first line there. `git show
41da315bf:docs/inflight/known-gaps.md` is the file these numbers and lines
are true of. The commit that adds this map also adds a pointer paragraph at
the head of `known-gaps.md`, which moves every entry down by 8 lines from
the `line` given here. The numbers are not yet in `known-gaps.md` itself:
writing them there, and re-verifying every entry at one commit, is EW-S1.

## 2. The sequence

The number is the order in which CLA proposes the orders be opened, from
what each must have met before it; the letters EW to FM were given in that
same order. Orders written before this file (EC, DY, CR, ED) are placed
where the new ones depend on them. "Must be met first" names a stage where a
stage is enough. **The sequence is CLA's proposal and opens nothing.**

| # | order | status | what | must be met first | entries |
|---|---|---|---|---|---|
| 1 | [EW](workorder-ew-known-gaps-census.md) | written | the known gaps counted: every entry re-verified at one commit, given a number and an owner, and what is a decision moved to the spec that owns it | nothing | 16 |
| 2 | [EC](workorder-ec-multi-core-crash-harness.md) | written | a multi-core instance crashed and mounted under a seed | nothing (independent of EW: it re-reads its own entries) | 13 |
| 3 | [EX](workorder-ex-quiet-wrong-entries.md) | written | the quiet-wrong entries: each closed, shown unreachable by a cell that would fail, or put to the operator | EW-S1 | 13 |
| 4 | [EY](workorder-ey-half-done-residue.md) | written | what a crash, a full pool or a refused step leaves half done | EW-S1, EX; EC for its cells above one core | 21 |
| 5 | [DY](workorder-dy-segment-roll-off-the-latch.md) | open (DY-S0 only) | a WAL segment roll that does not hold the append latch across its I/O | the operator's word on DY-Q0 | 3 |
| 6 | [CR](workorder-cr-read-committed-rerun.md) | written | a READ COMMITTED write that lost to a newer version is run again | its own S0 | 2 |
| 7 | [EZ](workorder-ez-waits-that-end-as-refusals.md) | written | waits that end as refusals: a wake that is not a grant, what still polls, and the windows a DDL leaves | EW-S1, EX, CR's S0 | 21 |
| 8 | [FA](workorder-fa-what-still-stops-a-core.md) | written | what still stops a core: the statements, the passes and the syncs that do not give their reactor back | EW-S1, EX; DY for its close | 21 |
| 9 | [FB](workorder-fb-sessions-and-their-bounds.md) | written | sessions: a cancel that is taken, a placement that knows core 0, and bounds that hold | EZ, FA-S1; DY for its placement stage | 21 |
| 10 | [FC](workorder-fc-space-given-back.md) | written | space given back: pages no root reaches, values never released, and the purges that nothing drives | EX, EY, FA-S3 | 37 |
| 11 | [FD](workorder-fd-log-volume-and-replay-range.md) | written | the log's volume, the replay range above one core, and what the per-core engine left | EW-S1; DY | 10 |
| 12 | [ED](workorder-ed-backup-second-pass.md) | written | backup, a second pass | its own S0 | 6 |
| 13 | [FE](workorder-fe-what-the-views-do-not-say.md) | written | what the views do not say: the statistics stores', the wait events' and `ANALYZE`'s residue | EW-S1 | 56 |
| 14 | [FF](workorder-ff-planner-inputs.md) | written | the planner's inputs: priors, selectivity, and an arm chosen by a count rather than a rank | FE-S1 | 16 |
| 15 | [FG](workorder-fg-plan-and-compile-kept.md) | written | the plan and the compile kept: what managed plans and the prepared statement left | FF-S1 | 21 |
| 16 | [FH](workorder-fh-access-paths-one-shape-wide.md) | written | access paths one shape wide: key sets, ordered walks, keyed writes and the key forms | FF-S3 | 32 |
| 17 | [FI](workorder-fi-sql-surface.md) | written | the SQL surface: refusals with no byte, forms refused by name, and where the dialect differs | EW-S1; CR for one item | 20 |
| 18 | [FJ](workorder-fj-cabin-and-waystone-residue.md) | written | Cabin and Waystone: the one store's gate, the controller that accelerates nothing unasked, and the directories | FG-S1, FH-S1 | 29 |
| 19 | [FK](workorder-fk-backup-remainder-tools-drivers.md) | written | backup's remainder, the tools and the scenario drivers | EW-S1; ED for its backup stage | 7 |
| 20 | [FL](workorder-fl-cells-the-suite-lacks.md) | written | cells the suite lacks: what is argued and not tested, and the mutants nothing kills | EC, and the orders that rewrite a path | 46 |
| 21 | [FM](workorder-fm-costs-never-located.md) | written | costs measured and never located: the per-statement and per-row figures a close reported and nobody attributed | every order above that is opened | 44 |

Why this order, in five lines:

- **The file first** (EW): every other order cites entries, and the file's
  own rule is that an entry older than its subsystem's last change is
  re-verified or struck.
- **Wrong answers before refusals, refusals before costs** (EX, then EY and
  EZ, then FA to FD): the `[quiet-wrong]` entries are verified before code is
  added on their paths.
- **The harness and the roll are other orders'** (EC, DY): the crash cells
  above one core wait for EC, and every figure taken beside a rolling log
  waits for DY.
- **The columns before what reads them** (FE before FF and FM; FF before FG,
  FH and FJ): an arm chosen by a count needs the count, and an unlocated cost
  is located with the views.
- **Cells and costs last** (FL, FM): a cell is written once against the path
  that stands, and a cost is chased once nothing else is moving it.

## 3. Entries an order shares

- **KG-142** (backup, "Not built"): incremental backup, compression and
  encryption are ED's; a streaming standby is EJ's to explore (written, not
  opened); an object-storage target, a parallel copy, concurrent backups and a
  logical dump are named in FK-Q4.
- **KG-132** (the fuzzy table's premise): EY's; its two-core cell is written
  on EC's harness.
- **KG-155, KG-156, KG-201** (the sim's missing ops): EC-Q6 (a) proposes
  them outside EC, so FL takes them (FL-Q1).
- **KG-144** (a restore leaks): ED's order reads it as DV's; DV closed
  narrow with no sweep, so FC takes it.
- **KG-161** (`PURGE DROPPED COLUMNS` does not yield): FA's; its gate is
  `[quiet-wrong]` and is FA-Q5, the operator's.

## 4. The map

Reading, for an entry of a new order, is CLA's first reading of the entry's
text (each order's §1 defines the words); `-` for an entry of an earlier
order, whose own text says what it does with it.

| KG | line | section | entry | order | stage | reading |
|---|---|---|---|---|---|---|
| KG-001 | 16 | Eviction | A resident scan is 2.5-3.7 % slower than before BE, and the rest of the cause is not found | FM | FM-S1 | measure |
| KG-002 | 28 | Eviction | The cold scan protects only a hot set touched more often than the scan laps the pool | FM | FM-S1 | mark |
| KG-003 | 39 | Eviction | A full pool still refuses what DX-S2's re-run does not reach | EY | EY-S1 | fix |
| KG-004 | 62 | Eviction | The executor does not scan through EV6's ring, by decision | EW | EW-S3 | state |
| KG-005 | 71 | Eviction | Two of BE's rules are argued, not tested | FL | FL-S2 | cell |
| KG-006 | 82 | Eviction | A rollback compensation is refused a frame where drain mode cleans nothing, and that leaves the write un-undone | EY | EY-S1 | fix |
| KG-007 | 102 | Eviction | Writers outside a statement meet the ordinary refusal | FL | FL-S2 | cell |
| KG-008 | 116 | The native fold (EH) | A grouped fold still takes every row through the frame | FM | FM-S1 | measure |
| KG-009 | 124 | The native fold (EH) | The group table is reallocated every grouped statement | FM | FM-S1 | measure |
| KG-010 | 127 | The native fold (EH) | A core keeps up to eight pooled aggregators' capacity | FM | FM-S1 | measure |
| KG-011 | 133 | Testing | A scenario driver's latency is the engine's plus a Python client's, and three parts of the client's are still not equal to the PostgreSQL twin's | FK | FK-S1 | fix |
| KG-012 | 164 | Testing | An indexed `books-by-genre` is slower than the unindexed one at 10,000 loans | FF | FF-S3 | fix |
| KG-013 | 175 | Testing | DH's close measured five cells and one recovery round; the controls were not measured | FM | FM-S5 | measure |
| KG-014 | 190 | Testing | No cell crashes a multi-core instance under the rotated checkpoint gate and mounts it | EC | - | - |
| KG-015 | 205 | Testing | Restore and PITR over a log of packed images are covered only implicitly | ED | - | - |
| KG-016 | 212 | Testing | The sim's constraint stream cannot kill a mutant that ignores held assertion contributions | EC | - | - |
| KG-017 | 226 | Testing | A split page created after the split's first write is guarded by one unit cell, not the sim | EC | - | - |
| KG-018 | 242 | Testing | `DropTableReclaimServingTest.ATwoCoreMountReclaimsOnceEveryCoreHasCheckpointedWhileServing` failed once under host load | EC | - | - |
| KG-019 | 252 | Testing | `ContentionCountersTest.APageLatchWaitCountsItsSpinTurns` failed once under `-j8` load | EC | - | - |
| KG-020 | 257 | Testing | `SetExprTwoCoreRigTest.TwoCoresIncrementingOneRowLoseNoIncrement` timed out once under `-j8` | EC | - | - |
| KG-021 | 270 | Testing | `IdAllocationAcrossCores.TwoCoresWritingOneRelationIssueOneSequence` times out under `-j8` | EC | - | - |
| KG-022 | 288 | Testing | An expeditor's `Start()` failed once under `-j8` and did not reproduce | EC | - | - |
| KG-023 | 299 | Testing | AX-S2b's release-kick cell failed once under `-j8` and did not reproduce | EC | - | - |
| KG-024 | 309 | Testing | A `strict` park cell failed once under `-j8` and did not reproduce | EC | - | - |
| KG-025 | 325 | Testing | A rollback's schema-word move has no cell that kills its removal since AX-S2 | FL | FL-S1 | cell |
| KG-026 | 337 | Testing | The assertion scan's floor is a fixed defect with no regression test under it | FL | FL-S1 | cell |
| KG-027 | 350 | Testing | `wal_ring_full_refusals` is proved zero where it must be and unproved where it fires | FL | FL-S1 | cell |
| KG-028 | 358 | Testing | A stale headerless bit an older build left is not repaired | EY | EY-S3 | fix |
| KG-029 | 368 | Testing | A split-sized record can still lose its drains, and fail-stop the log | EY | EY-S2 | fix |
| KG-030 | 380 | Testing | Two drivers' text still describes the old heap | FK | FK-S1 | fix |
| KG-031 | 392 | WAL | A log this build wrote is not one a pre-DH build of the same superblock can always replay | EY | EY-S2 | fix |
| KG-032 | 410 | WAL | Only the write fetch's image is packed | FD | FD-S1 | measure |
| KG-033 | 417 | WAL | Where pages are faulted in often, a write still pays most of the image's price | FD | FD-S1 | fix |
| KG-034 | 431 | WAL | Above one core the replay range is up to `cores` checkpoint intervals, and one more for each turn a core loses | FD | FD-S1 | fix |
| KG-035 | 460 | WAL | A refused catalog report on a new page, or a catalog row no empty page holds, spends one page | FC | FC-S1 | fix |
| KG-036 | 470 | WAL | `MountAnchorOf` still loops over 64 anchor slots where only slot 0 can be non-zero | FD | FD-S2 | fix |
| KG-037 | 481 | WAL | A sync's cost still grows with the live run by one test a segment, and nothing bounds how fast the run is recycled | FD | FD-S1 | fix |
| KG-038 | 502 | WAL | Two inline syncs are still booked to no wait event | FE | FE-S2 | measure |
| KG-039 | 518 | WAL | On a one-core instance a `strict` commit syncs on its reactor, so every other session waits out each commit's sync | FA | FA-S4 | fix |
| KG-040 | 538 | WAL | A segment roll does I/O inside the instance's append latch, and at `relaxed` under a bulk writer its hold is hundreds of milliseconds | DY | - | - |
| KG-041 | 593 | Multi-core state | A peer's superblock is the volume's whole image | EW | EW-S2 | strike |
| KG-042 | 598 | Multi-core state | The transaction lifetime ceiling bounds explicit transactions only, and defers to a statement that is running | FB | FB-S1 | fix |
| KG-043 | 621 | Multi-core state | A core that stops is not an idle core, and it pins the instance's commit-order floor for good | EY | EY-S5 | fix |
| KG-044 | 631 | Multi-core state | Two cores recording one pattern can strand a trail in a directory slot | FJ | FJ-S4 | fix |
| KG-045 | 645 | Multi-core state | Nothing deepens a Waystone directory, and a deepening would be a third root writer | FJ | FJ-S4 | fix |
| KG-046 | 659 | Multi-core state | A Cabin builds rarely on a busy instance, and that is the price of one store | FJ | FJ-S1 | fix |
| KG-047 | 683 | Multi-core state | A cabined join whose misses are all recording touches walks once per outer row, and can be refused for its budget where the uncabined join answers | FJ | FJ-S1 | mark |
| KG-048 | 704 | Multi-core state | A converged cabined join reads dearer after DQ, and the cause is not isolated | FM | FM-S4 | measure |
| KG-049 | 742 | Foreign keys | A statement that fails for any reason but a foreign-key violation keeps every absent parent's `S` it resolved | EZ | EZ-S1 | fix |
| KG-050 | 753 | Foreign keys | The borrow ledger's `Holds` is a linear scan, and D9(a) asks it more | EZ | EZ-S3 | fix |
| KG-051 | 765 | Foreign keys | A moved row's undo head is read after the leaf visit, under a view that holds back no floor | EX | EX-S1 | prove |
| KG-052 | 794 | Multi-core state, continued | Two concurrent `CREATE ASSERTION`s can place `sys.assertions` rows out of issue order | EY | EY-S4 | fix |
| KG-053 | 811 | Multi-core state, continued | An unexplained ~0.4 s stall inside foreground time, on the post-AT engine only | FM | FM-S5 | measure |
| KG-054 | 820 | Multi-core state, continued | The Cabin controller's seeded build stops core 0 for a whole-relation walk | FA | FA-S3 | fix |
| KG-055 | 836 | Multi-core state, continued | A multi-core test instance binds its probed port with SO_REUSEPORT | FL | FL-S1 | cell |
| KG-056 | 844 | Multi-core state, continued | A write from a stale root that is a leaf is still refused after five attempts | EX | EX-S4 | fix |
| KG-057 | 857 | Multi-core state, continued | An eight-core append workload reaches the clustered tree's bounded re-descent refusal, and the cause is not established | EX | EX-S4 | prove |
| KG-058 | 878 | Multi-core state, continued | No cell drives a stale writeback against a re-faulted frame | EC | - | - |
| KG-059 | 888 | Keystone ids | An engine-internal purge of a user relation still owes a keyed tombstone, and none is built; `PURGE` frees a key by design | FC | FC-S3 | mark |
| KG-060 | 903 | Keystone ids | What bounds `PURGE` | FC | FC-S3 | measure |
| KG-061 | 939 | Keystone ids | An omitted tuple key on a btree can be refused `AlreadyExists` | EZ | EZ-S2 | fix |
| KG-062 | 951 | Keystone ids | The whole-relation walk is 1.2-1.8 % slower at 48 bits between fair placements of the two binaries, and no call accounts for it | FM | FM-S1 | measure |
| KG-063 | 976 | Transactions | An autocommit `SELECT` can answer a commit a crash would lose | EX | EX-S5 | mark |
| KG-064 | 992 | Locks | A named key meeting another transaction's undecided insert past 2^16 versions is refused rather than waited on | EZ | EZ-S2 | fix |
| KG-065 | 1005 | Locks | A write refused by a lock unit waits on that unit's slot, and a wake is not a grant | EZ | EZ-S3 | fix |
| KG-066 | 1054 | Locks | The decide slot is designed and not built | EW | EW-S2 | strike |
| KG-067 | 1078 | Locks | The per-relation lock header is not built, and its eight-core number reproduces BP-H10's | EZ | EZ-S3 | mark |
| KG-068 | 1095 | Locks | A parent `UPDATE` no longer waits for child writers, and one class of deadlock replaced the one that removed | EW | EW-S3 | state |
| KG-069 | 1114 | Locks | A hot row's client-visible refusal is not a lock's | CR | - | - |
| KG-070 | 1122 | Locks | The relation `IS` is declared at the bind for every relation a statement names | EW | EW-S3 | state |
| KG-071 | 1129 | Locks | A resolution `ResolveNames` discards keeps its `IS` | EZ | EZ-S1 | fix |
| KG-072 | 1138 | Locks | A DDL that opens and closes inside one statement leaves that statement's cache window open | EX | EX-S2 | prove |
| KG-073 | 1168 | Locks | A KWP load chunk refused by a relation `X` rolls back the whole load | EW | EW-S3 | state |
| KG-074 | 1186 | Page reclamation | Pages no root reaches stay leaked | FC | FC-S1 | measure |
| KG-075 | 1232 | Page reclamation | Every `WAYSTONE OFF`, and every committed `DROP TABLE` that ends an opt-in, leaves that row's Waystone pages allocated; a mount no longer does | FC | FC-S1 | fix |
| KG-076 | 1252 | Page reclamation | At `cores > 1`, a reclaim waits for every core's first checkpoint | FC | FC-S1 | fix |
| KG-077 | 1257 | Page reclamation | A crash forgets the free list | FC | FC-S1 | fix |
| KG-078 | 1260 | Page reclamation | A drop committed during a run is freed at the next checkpoints, not at once | FC | FC-S1 | fix |
| KG-079 | 1266 | Page reclamation | A refused reclaim stays pending | FC | FC-S1 | fix |
| KG-080 | 1270 | Page reclamation | `SHOW PAGE` of a reused id shows its new owner's bytes | FE | FE-S4 | fix |
| KG-081 | 1272 | Page reclamation | BF-R10's per-page owner checks inside a descent, a chain walk and a var-heap fetch are not built | FC | FC-S1 | mark |
| KG-082 | 1277 | Page reclamation | An orphan Cabin set lives until a restart | FJ | FJ-S3 | fix |
| KG-083 | 1285 | Page reclamation | A tree freed in one pass would pass every cell | FL | FL-S1 | cell |
| KG-084 | 1289 | Page reclamation | A `REINDEX` on a relation whose anchor is full is refused | FC | FC-S1 | fix |
| KG-085 | 1296 | Page reclamation | A `REINDEX` whose backfill fails is not tested on its own | FL | FL-S2 | cell |
| KG-086 | 1304 | Page reclamation | A backfill can be refused, or index a stranger, through a recycled undo record | EX | EX-S1 | prove |
| KG-087 | 1317 | Statement scheduling | Only a `SELECT`'s outermost walk, a write's walk and key loop, a relation-`X` build (or an online `CREATE INDEX`), a `GATHER STATISTICS` and a `PURGE INDEX` yield | FA | FA-S1 | fix |
| KG-088 | 1355 | Statement scheduling | What a write's pause costs and what it can refuse | FA | FA-S1 | measure |
| KG-089 | 1417 | Statement scheduling | A write's page miss still stops its core: DT measured it and built nothing for it | FA | FA-S2 | fix |
| KG-090 | 1429 | Statement scheduling | Three things DT-S0's measurement met and nobody owns | FM | FM-S3 | measure |
| KG-091 | 1444 | Statement scheduling | A `DELETE` on a relation with an assertion opens no no-refuse window between its reservation and its undo record | EY | EY-S1 | prove |
| KG-092 | 1454 | Statement scheduling | A page read still stops its core for every reader but two | FA | FA-S2 | fix |
| KG-093 | 1473 | Statement scheduling | What the read that leaves costs, and where it stops | FA | FA-S2 | measure |
| KG-094 | 1505 | Statement scheduling | What DE costs work that never misses | FM | FM-S2 | measure |
| KG-095 | 1532 | Statement scheduling | A yielding build still stalls its core at a WAL segment roll | DY | - | - |
| KG-096 | 1540 | Statement scheduling | A live build's waiters can still meet the fault net | EZ | EZ-S4 | fix |
| KG-097 | 1557 | Statement scheduling | A cancel is observed only where a walk - a `SELECT`'s or a write's - or a build run (a relation-`X` build, `GATHER STATISTICS`, `PURGE INDEX`) yields, or at the next frame | FB | FB-S2 | fix |
| KG-098 | 1566 | Statement scheduling | A core holds at most 256 suspended walks | FB | FB-S1 | fix |
| KG-099 | 1570 | Statement scheduling | What the suite does not cover | FL | FL-S4 | cell |
| KG-100 | 1600 | Placement per transaction (BL) | A bulk writer stalls point readers through the segment roll; at `418670a3` a held placement that keeps readers off core 0 spares them most of it, and the shipped balancer does not hold one | DY | - | - |
| KG-101 | 1634 | Placement per transaction (BL) | BL-S3's balancer places readers on core 0 under a bulk writer | FB | FB-S3 | fix |
| KG-102 | 1646 | Placement per transaction (BL) | Tools that pin a session by reconnecting until `SHOW META` names a core | FK | FK-S1 | fix |
| KG-103 | 1654 | Placement per transaction (BL) | The staleness test assumes an idle reactor publishes often | FB | FB-S3 | fix |
| KG-104 | 1658 | Placement per transaction (BL) | BL-R5 is built only in part | FB | FB-S3 | mark |
| KG-105 | 1663 | Placement per transaction (BL) | A session's level is not observable per session | FE | FE-S5 | fix |
| KG-106 | 1669 | Placement per transaction (BL) | BL-R7's remainder: a declared partition does not bring a `transactional` reader inside 2x its isolated p99 | FB | FB-S3 | fix |
| KG-107 | 1710 | Placement per transaction (BL) | What the suite does not cover | FL | FL-S4 | cell |
| KG-108 | 1722 | Expressions in `UPDATE ... SET` (BJ) | Refused by name at their byte, never parsed and dropped | FI | FI-S3 | fix |
| KG-109 | 1729 | Expressions in `UPDATE ... SET` (BJ) | An expression in `INSERT ... VALUES`, a select list or a WHERE | EW | EW-S2 | strike |
| KG-110 | 1733 | Expressions in `UPDATE ... SET` (BJ) | Where it differs from the reference dialect, on purpose | EW | EW-S3 | state |
| KG-111 | 1754 | Expressions in `UPDATE ... SET` (BJ) | What the suite does not cover | FL | FL-S1 | cell |
| KG-112 | 1762 | Expressions in `UPDATE ... SET` (BJ) | What it costs, measured at `e458e272` | FM | FM-S2 | measure |
| KG-113 | 1774 | The read and update paths (BN) | A prepared statement's parse is kept only where it is a named statement's and its bind carries no NULL | FG | FG-S3 | fix |
| KG-114 | 1788 | The read and update paths (BN) | A text statement over KWP lexes its text twice | FG | FG-S3 | fix |
| KG-115 | 1798 | The read and update paths (BN) | Waystone records a trail for a point `SELECT` by tuple key only if an operator opted the shape in | FJ | FJ-S4 | measure |
| KG-116 | 1808 | The read and update paths (BN) | The request path's floor is the kernel's | EW | EW-S3 | state |
| KG-117 | 1812 | The read and update paths (BN) | A spilled value an UPDATE re-assigns is still never released | FC | FC-S2 | fix |
| KG-118 | 1817 | The read and update paths (BN) | What the suite does not cover | FL | FL-S1 | cell |
| KG-119 | 1832 | The scan row (BM) | A rejected scan row costs 27.4 ns after BT, and what is left of its fixed cost is what BT-R3 keeps | FM | FM-S1 | measure |
| KG-120 | 1845 | The scan row (BM) | A recent row's visibility is not memoized | FM | FM-S1 | measure |
| KG-121 | 1853 | The scan row (BM) | A step's first visible row of a statement takes the full path | FM | FM-S1 | measure |
| KG-122 | 1856 | The scan row (BM) | The kernel holds a conjunct against a literal only | FH | FH-S4 | fix |
| KG-123 | 1859 | The scan row (BM) | The every-row `UPDATE` may still pay a few µs for BM-S2 | FM | FM-S1 | measure |
| KG-124 | 1885 | Carve and checkpoint stalls | A `relaxed` carve's longest stall is still a data-file `fsync` at `cores = 1` | FA | FA-S4 | fix |
| KG-125 | 1899 | Carve and checkpoint stalls | The early carve's page-0 write can wait out a staged checkpoint batch | FA | FA-S4 | fix |
| KG-126 | 1906 | Carve and checkpoint stalls | What a cadence checkpoint still does on its reactor, since DZ | FA | FA-S4 | measure |
| KG-127 | 1923 | Carve and checkpoint stalls | The collector's slice is sized and not measured apart | FA | FA-S4 | measure |
| KG-128 | 1929 | Carve and checkpoint stalls | A claim staged across a park is longer than a write's | FA | FA-S4 | fix |
| KG-129 | 1938 | Carve and checkpoint stalls | A paced publish's map write can carry the bit of a page another core created unlogged after the collection | EY | EY-S4 | fix |
| KG-130 | 1953 | The frame table's structure latch (DO) | A synchronous dirty-table walk stalls its caller for the whole walk | FA | FA-S5 | fix |
| KG-131 | 1958 | The frame table's structure latch (DO) | A fetch can still wait milliseconds with no long hold | FA | FA-S5 | fix |
| KG-132 | 1963 | The frame table's structure latch (DO) | The fuzzy table's premise is checked in debug builds only, and recorded, not fatal | EY | EY-S5 | fix |
| KG-133 | 1973 | The frame table's structure latch (DO) | The per-fetch holds are still the instance's one latch | FM | FM-S1 | measure |
| KG-134 | 1985 | The frame table's structure latch (DO) | The scan ring's and the writeback's unpins, and `PageRef::MarkDirty`, still look the frame up by page id | FM | FM-S1 | measure |
| KG-135 | 1987 | The frame table's structure latch (DO) | A stale fetch of a claimed id given back unpublished | EX | EX-S2 | prove |
| KG-136 | 1999 | Per-core structures kept (BP) | Every core checkpoints in its turn | FD | FD-S1 | fix |
| KG-137 | 2007 | Per-core structures kept (BP) | A whole catalog memo drops when the schema word moves for a root a level grew over | FD | FD-S1 | fix |
| KG-138 | 2010 | Per-core structures kept (BP) | The per-core id window | FD | FD-S1 | measure |
| KG-139 | 2013 | Per-core structures kept (BP) | The per-core in-flight table | FD | FD-S1 | fix |
| KG-140 | 2016 | Per-core structures kept (BP) | A `cores = 1` every-row `UPDATE` runs 3-6 % slower since BQ joined BP's branch, cause not found | FM | FM-S3 | measure |
| KG-141 | 2025 | Per-core structures kept (BP) | BP-H10's fence premium is +5.1 % | EZ | EZ-S3 | fix |
| KG-142 | 2033 | Backup and restore (BR) | Not built | ED | - | - |
| KG-143 | 2036 | Backup and restore (BR) | A torn page in a path D copy is refused, not healed | ED | - | - |
| KG-144 | 2045 | Backup and restore (BR) | A restore leaks | FC | FC-S1 | fix |
| KG-145 | 2052 | Backup and restore (BR) | PITR targets an LSN, not a time | ED | - | - |
| KG-146 | 2054 | Backup and restore (BR) | The reference client's SCRAM and TLS have no cell in the suite | FL | FL-S4 | cell |
| KG-147 | 2061 | Backup and restore (BR) | No cell sends a `BACKUP` label or target that holds a single quote | FL | FL-S1 | cell |
| KG-148 | 2069 | Backup and restore (BR) | The LVM reference script is not run here | FK | FK-S2 | fix |
| KG-149 | 2071 | Backup and restore (BR) | A hung `archive_command` is bounded only where an operator set the bound | FK | FK-S2 | mark |
| KG-150 | 2078 | Backup and restore (BR) | A backup starts a thread after startup, which `sched.md` §9's invariant 1 forbids and no document declares | ED | - | - |
| KG-151 | 2088 | Backup and restore (BR) | What BR costs when on | FK | FK-S2 | measure |
| KG-152 | 2095 | Backup and restore (BR) | The copier's rate (256 MiB/s) and chunk (128 pages), the fail-closed reserve (4 segments) and the hour that ends an idle backup stay `[provisional]` | ED | - | - |
| KG-153 | 2105 | Transitions (BV) | Not built | FI | FI-S3 | mark |
| KG-154 | 2111 | Transitions (BV) | A crash between a `DROP TABLE`'s commit and the retirement of its Transitions leaves an inert row | EY | EY-S4 | fix |
| KG-155 | 2116 | Transitions (BV) | The sim harness has no Transition op | FL | FL-S3 | cell |
| KG-156 | 2121 | Transitions (BV) | The sim harness generates one hidden-Keystone relation, with the shapes only, in autocommit | FL | FL-S3 | cell |
| KG-157 | 2137 | Transitions (BV) | `CREATE`/`DROP TRANSITION` inside an explicit transaction commit at the statement | FI | FI-S4 | fix |
| KG-158 | 2146 | Column slots and `ADD`/`DROP COLUMN` (BW) | A positional `INSERT` written before a column change is caught by its count only in part | EX | EX-S5 | fix |
| KG-159 | 2158 | Column slots and `ADD`/`DROP COLUMN` (BW) | An `UPDATE`'s bare literal is refused by the encoder with no byte | FI | FI-S1 | fix |
| KG-160 | 2169 | Column slots and `ADD`/`DROP COLUMN` (BW) | Rows are never resized after a `DROP COLUMN` | FC | FC-S5 | mark |
| KG-161 | 2176 | Column slots and `ADD`/`DROP COLUMN` (BW) | `PURGE DROPPED COLUMNS` does not yield its core | FA | FA-S3 | fix |
| KG-162 | 2183 | Column slots and `ADD`/`DROP COLUMN` (BW) | The CABIN AUTO controller's memory-resident entry is keyed by (relation, position) | FJ | FJ-S3 | fix |
| KG-163 | 2189 | Column slots and `ADD`/`DROP COLUMN` (BW) | Readers see an open `ADD`/`DROP COLUMN` | EZ | EZ-S4 | fix |
| KG-164 | 2194 | Column slots and `ADD`/`DROP COLUMN` (BW) | A column `CREATE CABIN` takes no relation lock | FJ | FJ-S3 | fix |
| KG-165 | 2207 | Expression and predicate Cabins (AQ) | A `DROP TABLE` inside an explicit transaction leaves its expression Cabins' texts in `sys.cabin_exprs` | EY | EY-S4 | fix |
| KG-166 | 2215 | Expression and predicate Cabins (AQ) | A column Cabin's `CREATE` and `DROP` take no relation lock | FJ | FJ-S3 | fix |
| KG-167 | 2225 | Unique indexes (BX) | A unique build over string keys sharing their 32-byte prefix costs O(n²) entry visits | FM | FM-S4 | measure |
| KG-168 | 2228 | Unique indexes (BX) | A busy verdict counts any undecided writer of a row the run names | EZ | EZ-S2 | fix |
| KG-169 | 2233 | Unique indexes (BX) | Row 2 onward of a multi-row `INSERT`, and a KWP load row past its chunk's first, meeting an undecided writer of its key is refused `TxnConflict` | EZ | EZ-S2 | fix |
| KG-170 | 2237 | Unique indexes (BX) | `ON CONFLICT` reacts to one arbiter | FI | FI-S3 | mark |
| KG-171 | 2245 | Unique indexes (BX) | `ON CONFLICT DO UPDATE`'s unique-index re-read has no forced-interleaving cell | FL | FL-S1 | cell |
| KG-172 | 2250 | Unique indexes (BX) | Under READ COMMITTED inside an explicit transaction, `ON CONFLICT DO UPDATE`'s arm reads at the statement's view | FI | FI-S4 | fix |
| KG-173 | 2257 | Unique indexes (BX) | `sys.relation_stats` counts `ON CONFLICT DO UPDATE`'s updated rows as inserts | FE | FE-S4 | fix |
| KG-174 | 2260 | Unique indexes (BX) | An `UPDATE` that walks its relation costs more server CPU since CG-S1 | FM | FM-S3 | measure |
| KG-175 | 2291 | Unique indexes (BX) | Each `ON CONFLICT DO UPDATE` arm row re-runs `UpdateParsed`'s statement setup | FM | FM-S3 | measure |
| KG-176 | 2297 | Unique indexes (BX) | An `ON CONFLICT DO UPDATE` wait after its first write is a refusal | EZ | EZ-S2 | fix |
| KG-177 | 2309 | The query layer and the DML forms (BU) | The query grammar's refusals by name reach no client | FI | FI-S1 | fix |
| KG-178 | 2314 | The query layer and the DML forms (BU) | A statement opening with `(` | FI | FI-S1 | fix |
| KG-179 | 2316 | The query layer and the DML forms (BU) | An aggregate reading an enclosing query's column inside a subquery | FI | FI-S2 | fix |
| KG-180 | 2319 | The query layer and the DML forms (BU) | A lone `NULL` is `varchar` | FI | FI-S2 | fix |
| KG-181 | 2323 | The query layer and the DML forms (BU) | `UPDATE ... FROM` reads its `FROM` row only in its WHERE | FI | FI-S3 | fix |
| KG-182 | 2327 | The query layer and the DML forms (BU) | Costs measured at BU's close, not cut | FM | FM-S4 | measure |
| KG-183 | 2332 | The query layer and the DML forms (BU) | Without a transaction manager | EW | EW-S3 | state |
| KG-184 | 2334 | The query layer and the DML forms (BU) | `ON CONFLICT`'s pre-check | EZ | EZ-S2 | fix |
| KG-185 | 2344 | The advisory optimizer, in the background (CA) | The advisory work still runs on the statement | FJ | FJ-S2 | fix |
| KG-186 | 2356 | The advisory optimizer, in the background (CA) | Scenario 2's booking rate is not a hot row's lock held across the group fsync (lock waits are 0.03 % of its DB time); a booker's time is CPU and its own commit acknowledgement | EW | EW-S3 | state |
| KG-187 | 2382 | The advisory optimizer, in the background (CA) | A pinned floor still costs a latched lookup per writer, per statement | FM | FM-S2 | measure |
| KG-188 | 2386 | The advisory optimizer, in the background (CA) | Scenario 2's `--verify` reports 8-12 % failed I1 checks in every arm, the base included | FK | FK-S1 | fix |
| KG-189 | 2398 | The Waystone opt-in (CF) | Warm-up after every mount | FJ | FJ-S4 | fix |
| KG-190 | 2402 | The Waystone opt-in (CF) | An opt-in lapses at a `kFingerprintVersion` bump | FJ | FJ-S4 | fix |
| KG-191 | 2408 | The Waystone opt-in (CF) | The refill: a whole-chain scan of `sys.patterns` per core per schema word move, while anything is opted | FJ | FJ-S4 | measure |
| KG-192 | 2415 | The Waystone opt-in (CF) | An opt-in is a shape under what it bound | FJ | FJ-S4 | fix |
| KG-193 | 2431 | The Waystone opt-in (CF) | The opted path's own costs are left as built | FJ | FJ-S4 | fix |
| KG-194 | 2439 | The Waystone opt-in (CF) | The mount's per-opted-row directory create is unmeasured | FJ | FJ-S4 | measure |
| KG-195 | 2445 | The Waystone opt-in (CF) | Measured at CF-S2's close, at `cores = 1` | FJ | FJ-S4 | measure |
| KG-196 | 2468 | Catalog chains past the old ceiling | A cold `sys.tables` walk can spend an `INSERT`'s no-refuse window | EY | EY-S1 | fix |
| KG-197 | 2484 | Catalog chains past the old ceiling | `WAYSTONE ON` scans the whole of `sys.patterns` under page 9's exclusive hold | FA | FA-S3 | fix |
| KG-198 | 2503 | Catalog chains past the old ceiling | Every mount dirties every `sys.patterns` page | FJ | FJ-S4 | fix |
| KG-199 | 2514 | Catalog chains past the old ceiling | The delete-mark purge walks the whole catalog with no yield | FA | FA-S3 | fix |
| KG-200 | 2523 | Catalog chains past the old ceiling | A cycle among `sys.statistics` growth pages that all carry its oid is re-formatted for the whole walk budget before it is cut | EY | EY-S3 | fix |
| KG-201 | 2535 | Catalog chains past the old ceiling | The sim's restore with `skip_recovery` runs no advisory discard | FL | FL-S3 | cell |
| KG-202 | 2549 | The join planner (CB) | An aggregated join's `SUM` can overflow in one join order and not in another | FF | FF-S4 | fix |
| KG-203 | 2559 | The join planner (CB) | A reordered plan's `ANALYZE` numbers steps one way and columns another | FE | FE-S1 | fix |
| KG-204 | 2565 | The join planner (CB) | The planner prices a relation at `kAssumedRelationRows` until its prior is published | FF | FF-S1 | fix |
| KG-205 | 2573 | The join planner (CB) | A join subset no run measured is estimated from priors and constant selectivities | FF | FF-S2 | fix |
| KG-206 | 2581 | The join planner (CB) | The prior samples at most four root children and their leaves | FF | FF-S1 | fix |
| KG-207 | 2589 | The join planner (CB) | A relation created and loaded after mount runs some join plans 12-30 % slower than one restored from a copy of the same data | FM | FM-S1 | measure |
| KG-208 | 2603 | The join planner (CB) | A block of more than four relations is ordered greedily from priors alone | FF | FF-S2 | fix |
| KG-209 | 2607 | The join planner (CB) | Which kind serves a step is still chosen by rank, not by statistics | FF | FF-S3 | fix |
| KG-210 | 2617 | The `sys` views and the statistics stores (BO) | Six refusals over a view name no byte | FI | FI-S1 | fix |
| KG-211 | 2623 | The `sys` views and the statistics stores (BO) | `SHOW PAGE` names every page that is not a btree page `HEAP` | FE | FE-S4 | fix |
| KG-212 | 2628 | The `sys` views and the statistics stores (BO) | A view's read costs the writer of a latched part the records that meet its copy | FE | FE-S5 | fix |
| KG-213 | 2640 | The `sys` views and the statistics stores (BO) | DL-Q4's two words are unpriced | FE | FE-S5 | fix |
| KG-214 | 2647 | The `sys` views and the statistics stores (BO) | A shape past a part's 4,096 statement shapes loses its record, every time | FE | FE-S3 | fix |
| KG-215 | 2653 | The `sys` views and the statistics stores (BO) | An in-process restart keeps the statistics stores | FE | FE-S5 | fix |
| KG-216 | 2657 | The `sys` views and the statistics stores (BO) | A checkpoint task's park reads its status before its generation | EY | EY-S5 | fix |
| KG-217 | 2672 | What a statement shape costs (DF-S1) | A write's read cost is in no column | FE | FE-S1 | fix |
| KG-218 | 2677 | What a statement shape costs (DF-S1) | The cost columns cost a point read +0.44 us of server CPU | FM | FM-S2 | measure |
| KG-219 | 2685 | What a statement shape costs (DF-S1) | `sys.statement_stats` and `sys.statement_histogram` copy every shape under each part's latch | FE | FE-S3 | measure |
| KG-220 | 2688 | What a statement shape costs (DF-S1) | `sys.refusal_stats` assumes one writer a core | FE | FE-S5 | fix |
| KG-221 | 2692 | What a statement shape costs (DF-S1) | No cell | FL | FL-S5 | cell |
| KG-222 | 2703 | Transactions and the read horizon (DF-S2) | A view's age is its minter's statement head, not a clock read at the mint | FE | FE-S4 | fix |
| KG-223 | 2712 | Transactions and the read horizon (DF-S2) | The horizon's three fields are not one snapshot | FE | FE-S4 | fix |
| KG-224 | 2716 | Transactions and the read horizon (DF-S2) | A reader of the fields reads its own view | FE | FE-S4 | fix |
| KG-225 | 2719 | Transactions and the read horizon (DF-S2) | A view the engine holds outside a session has no row in `sys.session_state` | FE | FE-S4 | fix |
| KG-226 | 2723 | Transactions and the read horizon (DF-S2) | The counts assume one writer a core | FE | FE-S5 | fix |
| KG-227 | 2726 | Transactions and the read horizon (DF-S2) | Measured with DF-S3 and DF-S4, not apart | FM | FM-S2 | measure |
| KG-228 | 2732 | Transactions and the read horizon (DF-S2) | `wait_aborts` takes a statement whose descent noted a stale path | FE | FE-S4 | fix |
| KG-229 | 2736 | Transactions and the read horizon (DF-S2) | No cell | FL | FL-S5 | cell |
| KG-230 | 2749 | Index and relation usage (DF-S3) | `sys.access_stats` has no `rows_examined` and `rows_matched` | FE | FE-S1 | fix |
| KG-231 | 2754 | Index and relation usage (DF-S3) | An index a write's `WHERE` subquery reads through is counted nowhere | FE | FE-S1 | fix |
| KG-232 | 2758 | Index and relation usage (DF-S3) | `lock_deadlocks` is not every deadlock | FE | FE-S4 | fix |
| KG-233 | 2761 | Index and relation usage (DF-S3) | `last_used` is a statement's head, not the run's own instant | FE | FE-S4 | fix |
| KG-234 | 2766 | Index and relation usage (DF-S3) | An index-served read pays +0.18 us of server CPU | FM | FM-S2 | measure |
| KG-235 | 2771 | Index and relation usage (DF-S3) | No cell | FL | FL-S5 | cell |
| KG-236 | 2782 | Space (DF-S4) | `est_delete_marked` exists only for a relation the steward seeds | FE | FE-S4 | fix |
| KG-237 | 2787 | Space (DF-S4) | It is a sample of at most four leaves | FE | FE-S4 | fix |
| KG-238 | 2790 | Space (DF-S4) | An append is counted nowhere | FE | FE-S4 | fix |
| KG-239 | 2792 | Space (DF-S4) | The count is taken under the divided leaf's exclusive hold | FE | FE-S4 | fix |
| KG-240 | 2795 | Space (DF-S4) | `est_delete_marked` can be older than the relation's last seed | FE | FE-S4 | fix |
| KG-241 | 2797 | Space (DF-S4) | `leaf_divisions` and `leaf_compactions` are the process's | FE | FE-S5 | fix |
| KG-242 | 2799 | Space (DF-S4) | No cell | FL | FL-S5 | cell |
| KG-243 | 2809 | A row is one binding's (DI-S1) | A `SELECT` the native grammar does not parse has no fetch id | FE | FE-S5 | fix |
| KG-244 | 2816 | A row is one binding's (DI-S1) | A statement refused part way through its bind is the row of what it had declared by then | FE | FE-S5 | fix |
| KG-245 | 2819 | A row is one binding's (DI-S1) | More than 16 distinct relations are not told apart | FE | FE-S3 | fix |
| KG-246 | 2821 | A row is one binding's (DI-S1) | A dropped relation's rows stay until a restart | FE | FE-S3 | fix |
| KG-247 | 2828 | A row is one binding's (DI-S1) | DI's cost on a write is not resolved | FM | FM-S3 | measure |
| KG-248 | 2834 | A row is one binding's (DI-S1) | A shape's slot grew to 768 bytes from 624 and its key to 168 from 24 | FE | FE-S3 | measure |
| KG-249 | 2837 | A row is one binding's (DI-S1) | `sys.ash`'s `fingerprint` is the text's | FE | FE-S5 | fix |
| KG-250 | 2839 | A row is one binding's (DI-S1) | No cell | FL | FL-S5 | cell |
| KG-251 | 2849 | The Cabin controller's signal is a candidate's (DI-S2) | A candidate is a relation and a column position, not a column | FJ | FJ-S2 | fix |
| KG-252 | 2854 | The Cabin controller's signal is a candidate's (DI-S2) | A fingerprint whose candidacy moves between two columns of one relation is two signals | FJ | FJ-S2 | fix |
| KG-253 | 2858 | The Cabin controller's signal is a candidate's (DI-S2) | One fingerprint is now as many signals as the relations it targets, plus one for its executions with no candidacy, under the same 4,096 cap | FJ | FJ-S2 | measure |
| KG-254 | 2865 | The Cabin controller's signal is a candidate's (DI-S2) | A dropped relation's signals are not forgotten at the drop | FJ | FJ-S2 | fix |
| KG-255 | 2874 | Wait events and ASH (CJ) | `sys.ash` never shows ON_CPU | FE | FE-S5 | fix |
| KG-256 | 2877 | Wait events and ASH (CJ) | `ash_capture_arg_hash` does nothing outside its unit test | FE | FE-S5 | mark |
| KG-257 | 2882 | Wait events and ASH (CJ) | Records not filled | FE | FE-S2 | fix |
| KG-258 | 2886 | Wait events and ASH (CJ) | An unscoped park | FE | FE-S2 | fix |
| KG-259 | 2889 | Wait events and ASH (CJ) | A reactor's idle block is not capped at the next sample time | FE | FE-S2 | fix |
| KG-260 | 2892 | Wait events and ASH (CJ) | `session_id` | FE | FE-S5 | fix |
| KG-261 | 2894 | Wait events and ASH (CJ) | The settings are process-wide | FE | FE-S5 | fix |
| KG-262 | 2896 | Wait events and ASH (CJ) | A `sys` view answers no aggregate | FE | FE-S5 | fix |
| KG-263 | 2898 | Wait events and ASH (CJ) | `sim/` drives no core runtime | EC | - | - |
| KG-264 | 2900 | Wait events and ASH (CJ) | S4 | FE | FE-S2 | fix |
| KG-265 | 2911 | Streamed replies (CE) | A parked walk is bounded by the lifetime ceiling's value, 60 s by default | FB | FB-S1 | fix |
| KG-266 | 2928 | Streamed replies (CE) | Only a walk longer than one slice streams | FB | FB-S2 | fix |
| KG-267 | 2937 | Streamed replies (CE) | A cancel of a parked walk is read on its core's next poll | FB | FB-S2 | fix |
| KG-268 | 2941 | Streamed replies (CE) | The two park cells assume the host's send buffer | FL | FL-S1 | cell |
| KG-269 | 2944 | Streamed replies (CE) | What `ce_streaming_reply_test.cpp` does not cover | FL | FL-S4 | cell |
| KG-270 | 2957 | `READ ONLY` transactions (CS) | A `READ ONLY` transaction holds a reader-lease slot for its whole life | FB | FB-S1 | fix |
| KG-271 | 2963 | `READ ONLY` transactions (CS) | Only the declared form is cheap | FB | FB-S5 | mark |
| KG-272 | 2968 | `READ ONLY` transactions (CS) | KWP has no access byte | FB | FB-S4 | fix |
| KG-273 | 2971 | `READ ONLY` transactions (CS) | The refusal is on the routing token, not the parse | FI | FI-S1 | fix |
| KG-274 | 2975 | `READ ONLY` transactions (CS) | What the cells do not cover | FL | FL-S4 | cell |
| KG-275 | 2984 | Plan statistics (CY) | Relation priors and managed objects are kept across a clean shutdown only | FF | FF-S1 | fix |
| KG-276 | 2993 | Plan statistics (CY) | A `GATHER` is behind OLTP by its slicing only | FF | FF-S4 | fix |
| KG-277 | 3008 | Plan statistics (CY) | No column or column-group statistics | FF | FF-S2 | mark |
| KG-278 | 3014 | Plan statistics (CY) | The shutdown's write is covered by hand-driven cells only | FL | FL-S2 | cell |
| KG-279 | 3023 | Plan statistics (CY) | The closing mark is a count, not a checksum | FF | FF-S1 | fix |
| KG-280 | 3031 | Captured plans (CX) | A compile of a captured shape can wait for the captured-plan table's latch | FG | FG-S2 | fix |
| KG-281 | 3041 | Captured plans (CX) | A capture is lost if the instance crashes within about a second of it | FG | FG-S2 | fix |
| KG-282 | 3053 | Captured plans (CX) | A captured plan has no state of its own | FG | FG-S1 | fix |
| KG-283 | 3063 | Captured plans (CX) | An administrator's plan is checked against one statement, once | FG | FG-S1 | fix |
| KG-284 | 3075 | Captured plans (CX) | A declined variant marks nothing | FG | FG-S1 | fix |
| KG-285 | 3085 | Captured plans (CX) | Plan DDL does not wait for plan DDL | FG | FG-S2 | fix |
| KG-286 | 3093 | Captured plans (CX) | Every `ALTER PLAN` leaves its old row's text in `sys.plans`' var-heap until the next mount's sweep | FG | FG-S2 | fix |
| KG-287 | 3099 | Captured plans (CX) | A multi-variant plan lexes a write's text a second time at every compile | FG | FG-S3 | measure |
| KG-288 | 3113 | Captured plans (CX) | A block run in an order other than its written one compiles twice, and only a key-descent chain is kept across executions | FG | FG-S3 | fix |
| KG-289 | 3146 | Captured plans (CX) | A keyed inner that its own filter leaves small is descended per outer row, never built | EW | EW-S2 | strike |
| KG-290 | 3162 | Captured plans (CX) | A kept parse is materialized at every execution | FG | FG-S3 | fix |
| KG-291 | 3172 | Captured plans (CX) | With the cabin controller on and no plan naming its Cabins, the controller accelerates nothing | FJ | FJ-S2 | fix |
| KG-292 | 3194 | Captured plans (CX) | A one-relation plan puts every one-relation `SELECT` through the plan table, a point read included | FG | FG-S3 | fix |
| KG-293 | 3208 | Captured plans (CX) | Point statements are 1.2 % to 2.0 % slower at CX's close than where CX opened, and the cost is DF-S1's | FM | FM-S2 | measure |
| KG-294 | 3221 | Captured plans (CX) | A named Cabin pin is by the column's name, and its drop RESTRICT has a window | FG | FG-S2 | fix |
| KG-295 | 3242 | Captured plans (CX) | A plan a rename put out of reach reads `invalid`, where the rename is established from its row | FG | FG-S1 | fix |
| KG-296 | 3269 | Captured plans (CX) | What CX-S1b's cells do not reach | FL | FL-S5 | cell |
| KG-297 | 3284 | Captured plans (CX) | A row naming a dropped relation can outlive the drop until the next mount | FG | FG-S2 | fix |
| KG-298 | 3297 | Captured plans (CX) | A mount refuses on a `sys.plans` it cannot scan or cannot delete from | FG | FG-S2 | fix |
| KG-299 | 3302 | Captured plans (CX) | The persisting task's failure path has no cell | FL | FL-S2 | cell |
| KG-300 | 3311 | Captured plans (CX) | A shape whose relation never gets a prior is searched at every compile, with no memo | FG | FG-S2 | fix |
| KG-301 | 3323 | Captured plans (CX) | Four of the capture's paths have no cell that reaches them through a compile | FL | FL-S5 | cell |
| KG-302 | 3336 | Captured plans (CX) | A capture can be made by a compile the statement then discards | FG | FG-S1 | fix |
| KG-303 | 3345 | Captured plans (CX) | A shape running uncaptured is visible only in aggregate | FE | FE-S5 | fix |
| KG-304 | 3357 | Key sets (CU) | A Cabin set is served only when every value is already observed, and a list observes nothing | FJ | FJ-S1 | fix |
| KG-305 | 3362 | Key sets (CU) | A list on a join's inner relation is a filter wherever the join key enters that relation by an index or a Cabin | FH | FH-S1 | fix |
| KG-306 | 3368 | Key sets (CU) | An index set displaces a literal Cabin probe and a strict tuple key range | FH | FH-S1 | fix |
| KG-307 | 3372 | Key sets (CU) | A list that misses is counted against its Cabin and can never be the statement that ends the miss | FJ | FJ-S1 | fix |
| KG-308 | 3380 | Key sets (CU) | Two declines have no cell | FL | FL-S1 | cell |
| KG-309 | 3384 | Key sets (CU) | One list an index probe | FH | FH-S1 | fix |
| KG-310 | 3387 | Key sets (CU) | A list that reaches a longer prefix displaces a single probe | FH | FH-S1 | fix |
| KG-311 | 3393 | Key sets (CU) | No item an index's key encoder refuses was found to construct | FL | FL-S1 | cell |
| KG-312 | 3397 | Key sets (CU) | A write whose `WHERE` holds a subquery walks its relation twice, whatever key the clause names | FH | FH-S3 | fix |
| KG-313 | 3406 | Key sets (CU) | A write over a bound on the tuple key reads its window since DU-S1 | FH | FH-S3 | fix |
| KG-314 | 3409 | Key sets (CU) | A list on a relation the write only reads | FH | FH-S3 | fix |
| KG-315 | 3412 | Key sets (CU) | A write finds its rows through an index since DU-S2, and through no Cabin | FH | FH-S3 | fix |
| KG-316 | 3417 | Key sets (CU) | A write by list gives its core back every slice of descents | FA | FA-S1 | fix |
| KG-317 | 3424 | Key sets (CU) | What CU-S3's cells do not cover | FL | FL-S5 | cell |
| KG-318 | 3432 | Key sets (CU) | The shape is exact | FH | FH-S1 | fix |
| KG-319 | 3436 | Key sets (CU) | A set is taken at every relation size | FF | FF-S3 | fix |
| KG-320 | 3447 | Key sets (CU) | A statement driven by a set never yields, takes no cancel and streams no row before its end | FA | FA-S1 | measure |
| KG-321 | 3467 | Key sets (CU) | What the close did not measure | FM | FM-S4 | measure |
| KG-322 | 3477 | Key sets (CU) | Each list length is its own statement shape | FE | FE-S3 | fix |
| KG-323 | 3483 | Key sets (CU) | The Cabin controller no longer sees a filter beside a list | FJ | FJ-S1 | fix |
| KG-324 | 3487 | Key sets (CU) | What the cells do not cover | FL | FL-S5 | cell |
| KG-325 | 3501 | A write found by a key (DU) | The arm is taken by rank and never by a count, and past a share of the relation the index arm costs more than the walk it replaced | FF | FF-S3 | measure |
| KG-326 | 3520 | A write found by a key (DU) | On a heap a keyed write is in key order and its walk was in page order | EW | EW-S3 | state |
| KG-327 | 3530 | A write found by a key (DU) | A wait is forgone for a version put on the page after the collection passed its entry | EZ | EZ-S2 | fix |
| KG-328 | 3538 | A write found by a key (DU) | A collection is held in memory whole | FH | FH-S3 | fix |
| KG-329 | 3542 | A write found by a key (DU) | A held row's resume collects again | FH | FH-S3 | fix |
| KG-330 | 3549 | A write found by a key (DU) | DU and DT were joined at a merge, and the joined tree was not measured | FM | FM-S3 | measure |
| KG-331 | 3568 | A write found by a key (DU) | A collection's read error is the statement's | FH | FH-S3 | fix |
| KG-332 | 3572 | A write found by a key (DU) | A write whose `WHERE` holds a subquery takes no arm and no bound | FH | FH-S3 | fix |
| KG-333 | 3575 | A write found by a key (DU) | `PURGE` takes no list and no index | FH | FH-S3 | fix |
| KG-334 | 3577 | A write found by a key (DU) | A one-sided or strict range on an indexed column is no index range | FH | FH-S3 | fix |
| KG-335 | 3579 | A write found by a key (DU) | A write's plan is narrower than a read's | FG | FG-S4 | fix |
| KG-336 | 3587 | A write found by a key (DU) | `ANALYZE` of a write names the arm that answered and nothing of its cost | FE | FE-S1 | fix |
| KG-337 | 3591 | A write found by a key (DU) | Bytes a refusal names under `ANALYZE` are counted from the statement's first word | FE | FE-S1 | fix |
| KG-338 | 3593 | A write found by a key (DU) | What DU's cells do not cover | FL | FL-S5 | cell |
| KG-339 | 3606 | Ordered walks (CV) | A root growth on another core makes the rest of a reverse walk pay hops | FH | FH-S2 | measure |
| KG-340 | 3613 | Ordered walks (CV) | A reverse walk's leaf miss is a blocking read on its reactor | FA | FA-S2 | fix |
| KG-341 | 3619 | Ordered walks (CV) | A reverse walk makes one descent per leaf | FH | FH-S2 | fix |
| KG-342 | 3623 | Ordered walks (CV) | The reverse walks are priced without their descents | FH | FH-S2 | fix |
| KG-343 | 3628 | Ordered walks (CV) | `ORDER BY <tuple key> DESC` without a `LIMIT` is still a sort | FH | FH-S2 | fix |
| KG-344 | 3630 | Ordered walks (CV) | An ordered index step's decline holds every match | FH | FH-S2 | fix |
| KG-345 | 3638 | Ordered walks (CV) | An ordered index walk resolves entry by entry | FH | FH-S2 | fix |
| KG-346 | 3644 | Ordered walks (CV) | A reverse walk across many leaves is not measured | FM | FM-S1 | measure |
| KG-347 | 3656 | Locking reads (DC) | `FOR UPDATE` takes `U`, which is PostgreSQL's `FOR NO KEY UPDATE` | EX | EX-S5 | mark |
| KG-348 | 3664 | Locking reads (DC) | A locking read finds its rows by the write's arms and no others | FH | FH-S3 | fix |
| KG-349 | 3674 | Locking reads (DC) | A `READ COMMITTED` locking read can be refused in the window between its view and its claim | CR | - | - |
| KG-350 | 3683 | Locking reads (DC) | A wake is not a grant | EZ | EZ-S3 | fix |
| KG-351 | 3687 | Locking reads (DC) | A range on the tuple key, and a read with no `WHERE`, declare a window held to the decide | EZ | EZ-S1 | fix |
| KG-352 | 3693 | Locking reads (DC) | Nothing bounds the reply of an uncapped portal | FB | FB-S1 | fix |
| KG-353 | 3699 | Locking reads (DC) | Rows are claimed that are not returned, and nothing gives one back before the decide | EZ | EZ-S1 | fix |
| KG-354 | 3704 | Locking reads (DC) | Not built, refused by name | FI | FI-S3 | mark |
| KG-355 | 3708 | Locking reads (DC) | `sys.statement_stats` counts a locking read's calls, time and rows and not what it examined | FE | FE-S1 | fix |
| KG-356 | 3711 | Locking reads (DC) | A point `SELECT` without the clause reads 0.10 to 0.13 us slower at DC's close than at its opening | FM | FM-S2 | measure |
| KG-357 | 3717 | Locking reads (DC) | What the cells do not cover | FL | FL-S5 | cell |
| KG-358 | 3731 | The online index build (CI) | The backfill's skip of a row `PURGE` retired under it has no test | FL | FL-S2 | cell |
| KG-359 | 3742 | The online index build (CI) | CI-R7 has no test that fails without it | EX | EX-S3 | prove |
| KG-360 | 3748 | The online index build (CI) | A writer transaction open past the fault net refuses the build | EZ | EZ-S4 | fix |
| KG-361 | 3755 | The online index build (CI) | A build holds every core's undo for its length | FC | FC-S2 | fix |
| KG-362 | 3760 | The online index build (CI) | Every core pays the open-DDL resolution for a build's length | FM | FM-S4 | measure |
| KG-363 | 3765 | The online index build (CI) | A refusal between H2 and H3 leaks the root page | FC | FC-S1 | fix |
| KG-364 | 3767 | The online index build (CI) | The drain draws one wait-for edge | EZ | EZ-S4 | fix |
| KG-365 | 3769 | The online index build (CI) | A stream of online builds can keep an `X`-taker waiting | EZ | EZ-S4 | fix |
| KG-366 | 3779 | Access statistics in memory (DA) | DA-S3 is done at superblock 38 | EW | EW-S2 | strike |
| KG-367 | 3783 | Access statistics in memory (DA) | A forget orders the writes, not the statements | FE | FE-S3 | fix |
| KG-368 | 3786 | Access statistics in memory (DA) | A part's bound is per core | FE | FE-S3 | fix |
| KG-369 | 3790 | Access statistics in memory (DA) | A dropped relation's shapes stay until a restart | FE | FE-S3 | fix |
| KG-370 | 3799 | Connections and sessions (DJ) | `max_connections` bounds sessions, not sockets | FB | FB-S4 | fix |
| KG-371 | 3807 | Connections and sessions (DJ) | A refused session has paid for its handshake | FB | FB-S4 | fix |
| KG-372 | 3810 | Connections and sessions (DJ) | The idle close tells best effort | FB | FB-S4 | fix |
| KG-373 | 3815 | Connections and sessions (DJ) | The idle timeout is loose by a quarter | FB | FB-S4 | fix |
| KG-374 | 3818 | Connections and sessions (DJ) | A debug text session is closed by the timeout and counted nowhere | FB | FB-S4 | fix |
| KG-375 | 3820 | Connections and sessions (DJ) | The three keys are boot keys | FB | FB-S4 | fix |
| KG-376 | 3823 | Connections and sessions (DJ) | No per-role, per-user or per-address limit | FB | FB-S4 | fix |
| KG-377 | 3824 | Connections and sessions (DJ) | What `connection_limits_test.cpp` and the two `expeditor_test.cpp` cells do not cover | FL | FL-S4 | cell |
| KG-378 | 3836 | Assertion admission | A departure that raises a SUM is never admitted | EX | EX-S5 | mark |
| KG-379 | 3856 | Assertion reservations (CK, CL) | An abort's unwind refused part-way stops the instance's log | EY | EY-S2 | fix |
| KG-380 | 3861 | Assertion reservations (CK, CL) | The sim checks a loser only after a restart | FL | FL-S3 | cell |
| KG-381 | 3865 | Assertion reservations (CK, CL) | A reservation under `kBootstrapXid` | EY | EY-S4 | fix |
| KG-382 | 3869 | Assertion reservations (CK, CL) | A checkpoint's `ASSERT_PENDING` list is as long as the open reservations, and is written under the registry's one directory latch | FA | FA-S3 | fix |
| KG-383 | 3882 | Assertion reservations (CK, CL) | `kEntryReserved` no longer means "in flight" | EX | EX-S3 | fix |
| KG-384 | 3889 | Decisions the revision has not taken | AR0's D1-D16: what is taken | EW | EW-S4 | mark |
| KG-385 | 3899 | Decisions the revision has not taken | AR0 §6's prerequisite is answered only for the engine AR0 replaces | EW | EW-S4 | mark |
| KG-386 | 3911 | Power cuts (BS-S4) | A torn page of a logged class is healed; four tears are still refused | EY | EY-S3 | fix |
| KG-387 | 3936 | Power cuts (BS-S4) | Unverified: an index job's `ANCHOR_SLOT_REMOVE` beside a `DROP TABLE` reclaim | EY | EY-S3 | prove |
| KG-388 | 3942 | Power cuts (BS-S4) | The simulated cuts are narrower than a disk's | EC | - | - |
| KG-389 | 3958 | The audit's logic defects (G27-G42) | A `CREATE TABLE` of tens of thousands of columns is refused late | FI | FI-S1 | fix |
| KG-390 | 3966 | The audit's logic defects (G27-G42) | The Cabin controller parks a candidate on a failed catalog read it cannot tell from a permanent refusal | FJ | FJ-S2 | fix |
| KG-391 | 3972 | The audit's logic defects (G27-G42) | A volume that already holds a truncated name is not repaired | EY | EY-S3 | fix |
| KG-392 | 3977 | The audit's logic defects (G27-G42) | No cell covers a restore's unreadable archive or unreadable archived segment | FL | FL-S2 | cell |
| KG-393 | 3981 | The audit's logic defects (G27-G42) | `IsPinnedClassFrame` takes the map latch for every Bound Cabin frame it is asked about, on a volume with a Waystone directory | FJ | FJ-S3 | fix |
| KG-394 | 3986 | The audit's logic defects (G27-G42) | `FindIndexByName` has no caller in the engine | FD | FD-S2 | fix |
| KG-395 | 3994 | The heap as data pages (DN) | A heap's one-row INSERT costs about 15 % more than a btree twin's | FM | FM-S3 | measure |
| KG-396 | 4001 | The heap as data pages (DN) | A heap's Keystone bounded at one end, with no order to stop it, is a walk | FH | FH-S2 | fix |
| KG-397 | 4009 | The heap as data pages (DN) | A heap's planner prior counts its deleted rows until they are released | FF | FF-S1 | fix |
| KG-398 | 4017 | The heap as data pages (DN) | A new join shape is priced blind for about 10 ms | FF | FF-S1 | fix |
| KG-399 | 4023 | The heap as data pages (DN) | The query layer refuses `keyidentity` | FI | FI-S2 | fix |
| KG-400 | 4027 | The heap as data pages (DN) | Partly filled pages are abandoned at each restart | FC | FC-S5 | fix |
| KG-401 | 4031 | The heap as data pages (DN) | The release is slow and walks whole | FC | FC-S5 | fix |
| KG-402 | 4036 | The heap as data pages (DN) | `PURGE` on a heap walks the whole heap | FC | FC-S3 | fix |
| KG-403 | 4039 | The heap as data pages (DN) | A placement hint declined for its `min_key` is fetched again per insert | FM | FM-S2 | measure |
| KG-404 | 4043 | The heap as data pages (DN) | `PURGE`'s `[quiet-wrong]` horizon premise is load-bearing on every heap `DELETE` | EX | EX-S3 | fix |
| KG-405 | 4048 | The heap as data pages (DN) | A take-back's unlogged index entry can name a freed slot after a crash | EY | EY-S4 | fix |
| KG-406 | 4057 | Index entry purge (DD) | Nothing drives it on a btree unless `index_purge_driver` is on, and the key is off by default | FC | FC-S4 | mark |
| KG-407 | 4063 | Index entry purge (DD) | A purge of a row `PURGE`'s window is about eight times dearer an entry | FC | FC-S3 | fix |
| KG-408 | 4069 | Index entry purge (DD) | A leaf's first entry is never removed | FC | FC-S4 | fix |
| KG-409 | 4073 | Index entry purge (DD) | Spilled covered churn under one key is never purged | FC | FC-S3 | fix |
| KG-410 | 4075 | Index entry purge (DD) | A DDL on another core is not queued for by the purge | FC | FC-S4 | fix |
| KG-411 | 4080 | Index entry purge (DD) | Not tested | FL | FL-S2 | cell |
| KG-412 | 4083 | Index entry purge (DD) | The simulator draws it on one seed in four with a lock table | FL | FL-S3 | cell |
| KG-413 | 4094 | The unasked index purge (DW) | It is off by default | FC | FC-S4 | mark |
| KG-414 | 4098 | The unasked index purge (DW) | What it costs where it works | FC | FC-S4 | measure |
| KG-415 | 4112 | The unasked index purge (DW) | A row that goes back and forth between a few values pays for nothing | FC | FC-S4 | measure |
| KG-416 | 4121 | The unasked index purge (DW) | A slice is 16 leaves on core 0's reactor, and a statement of that core waits it out | FC | FC-S4 | fix |
| KG-417 | 4128 | The unasked index purge (DW) | One pass at a time, first queued first walked, 320 leaves a second at most | FC | FC-S4 | fix |
| KG-418 | 4136 | The unasked index purge (DW) | An older view makes a pass fruitless, and nothing backs off | FC | FC-S4 | fix |
| KG-419 | 4142 | The unasked index purge (DW) | Its state is memory's, and so is its signal's | FC | FC-S4 | fix |
| KG-420 | 4147 | The unasked index purge (DW) | A rolled-back `INSERT`'s dead entries are in no count | FC | FC-S4 | fix |
| KG-421 | 4151 | The unasked index purge (DW) | A heap's first pass may be bought by its deletes | FC | FC-S4 | fix |
| KG-422 | 4154 | The unasked index purge (DW) | The row is not purged | FC | FC-S4 | fix |
| KG-423 | 4159 | The unasked index purge (DW) | A leaf's first entry stays | FC | FC-S4 | fix |
| KG-424 | 4162 | The unasked index purge (DW) | `sys.meta`'s `index_purge` section is core 0's | FE | FE-S5 | fix |
| KG-425 | 4166 | The unasked index purge (DW) | Not explained | FM | FM-S5 | measure |
| KG-426 | 4174 | The unasked index purge (DW) | Not tested | FL | FL-S5 | cell |
| KG-427 | 4188 | Views (DP) | A non-absorbable view folds its whole body on every read | FH | FH-S5 | fix |
| KG-428 | 4192 | Views (DP) | `ANALYZE` does not mark which conjuncts came from a view | FE | FE-S1 | fix |
| KG-429 | 4195 | Views (DP) | A body's refusal at `CREATE VIEW` carries the body's own byte | FI | FI-S1 | fix |
| KG-430 | 4197 | Views (DP) | A plan made through a view is never judged out of reach by a rename | FG | FG-S1 | fix |
| KG-431 | 4201 | Views (DP) | A view's column dependencies are by name, a superset | FI | FI-S2 | fix |
| KG-432 | 4205 | Views (DP) | The posterior statistics key and the `planned` memo key carry the base relations only | FF | FF-S2 | fix |
| KG-433 | 4211 | Views (DP) | Not tested on two cores | FL | FL-S1 | cell |
| KG-434 | 4226 | A primary key over the Keystone (DR) | A relation whose key is one `int64` first column executes tests for the other key forms | FM | FM-S2 | measure |
| KG-435 | 4238 | A primary key over the Keystone (DR) | The cost the close found on a multi-row load was offset, not found | FM | FM-S3 | measure |
| KG-436 | 4245 | A primary key over the Keystone (DR) | The btree's walked `UPDATE` reads 5.9 % cheaper than at the commit DR opened from | FM | FM-S3 | measure |
| KG-437 | 4247 | A primary key over the Keystone (DR) | A page by key keeps its cost beside a conjunct on another column | FH | FH-S1 | fix |
| KG-438 | 4259 | A primary key over the Keystone (DR) | A moved key's old entry is purged only beside a retired slot, unless `index_purge_driver` is on | FC | FC-S4 | fix |
| KG-439 | 4271 | A primary key over the Keystone (DR) | `ON CONFLICT DO NOTHING` on the tuple key skips a row whose key is held before the row's own refusals are asked | FI | FI-S1 | fix |
| KG-440 | 4281 | A primary key over the Keystone (DR) | A point read costs about 1 % more server CPU since EB | FM | FM-S2 | measure |
| KG-441 | 4288 | A primary key over the Keystone (DR) | A string key's cost grows with the keys sharing its first 32 bytes | FM | FM-S4 | measure |
| KG-442 | 4291 | A primary key over the Keystone (DR) | A write by a unique key is not measured above one core | FM | FM-S3 | measure |
| KG-443 | 4294 | A primary key over the Keystone (DR) | A hashed key's home serves one shape | FH | FH-S4 | fix |
| KG-444 | 4306 | A primary key over the Keystone (DR) | Not tested on the hashed form | FL | FL-S1 | cell |
| KG-445 | 4308 | A primary key over the Keystone (DR) | A row off its home stays off it | FH | FH-S4 | fix |
| KG-446 | 4314 | A primary key over the Keystone (DR) | A hashed relation's `SHOW BUDGET` reads half its ids as issued | FE | FE-S4 | fix |
| KG-447 | 4317 | A primary key over the Keystone (DR) | A hashed relation's walk is in hash order | FH | FH-S4 | fix |
| KG-448 | 4322 | A primary key over the Keystone (DR) | A row may name another key's home | FH | FH-S4 | fix |
| KG-449 | 4325 | A primary key over the Keystone (DR) | A descending prefix of an embedded key is sorted | FH | FH-S2 | fix |
| KG-450 | 4334 | A primary key over the Keystone (DR) | An embedded key's literal prefix with a join on a column past the key is a range per outer row | FH | FH-S1 | measure |
| KG-451 | 4343 | A primary key over the Keystone (DR) | `PURGE` on an embedded key names a live key by its id | FI | FI-S1 | fix |
| KG-452 | 4346 | A primary key over the Keystone (DR) | A btree's indexed key keeps its dead entries until a purge, and its delete-marked rows until a statement | FC | FC-S4 | fix |
| KG-453 | 4353 | A primary key over the Keystone (DR) | An embedded relation's `next_id` is its highest key's id plus one | FE | FE-S4 | fix |
| KG-454 | 4356 | A primary key over the Keystone (DR) | `WAYSTONE ON` over a read by an embedded key is refused `Unsupported` | FJ | FJ-S1 | fix |
| KG-455 | 4360 | A primary key over the Keystone (DR) | Not tested | FL | FL-S1 | cell |
