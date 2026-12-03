# Work order FA - what still stops a core: the statements, the passes and the syncs that do not give their reactor back

Status: **CLOSED narrow 2026-11-30** (`raft-marks-2026-11-30.md` §4 to §8),
opened and closed on the operator's standing go-ahead of 2026-11-30
(go-ahead-achieving-milestone, invoked with this order named): worktree
`fa-what-still-stops-a-core`, from `eec5268ae` (`v3.5.2-6-geec5268ae`) to
`b9ccf671a` (`v3.5.2-17-gb9ccf671a`), its closing code. **On `main` at
`6837b9fdc`**, merged and pushed on the operator's word ("push no verify",
2026-11-30) with the pre-push hook skipped; every stage had been offered to
`dev` before it under `docs/rules/rule-dev-branch.md` rule 2b. **Built**: the transaction-id ceiling kept durable ahead
of the cores' windows; a one-core `group` sync that leaves the reactor while
the device is slow; `PURGE DROPPED COLUMNS` as a run; the outermost index
step yielding between its descents; the reverse walk parking at a read that
would wait; a slice ending at its time. **Narrow, for what §7's FA-S6
names**: the statements that still do not yield, KG-054, a write's park at a
cold page, a one-core `strict` commit's deferral (the operator's own to
mark), a time bound no cell on this host shows, a `group` change the close
could not price, and a close matrix not re-run whole at the closing commit.
**No item below is the operator's own mark**: FA-Q0 (a), FA-Q1 (b) and
FA-Q6 (a) are adopted under that go-ahead as CLA proposed, FA-Q2, FA-Q3 and
FA-Q4 as CLA revised them first, and FA-Q5, which carried no proposal, on
one CLA wrote.

**WRITTEN 2026-11-29** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 5 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. As written, no item of §3
was marked and FA-S0 waited for the operator's word; the paragraph above says
what has moved since.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "WAL", "Multi-core state,
continued", "Statement scheduling", "Carve and checkpoint stalls", "The
frame table's structure latch (DO)", "Column slots and `ADD`/`DROP COLUMN`
(BW)", "Catalog chains past the old ceiling", "Key sets (CU)", "Ordered
walks (CV)", "Assertion reservations (CK, CL)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FA is

Kind: scheduling; latency of co-located sessions.

DT, DE, DZ and DO each cut the longest holds of a reactor and each left a
list. Together the lists are every way one session, or one background pass,
still makes every other session of its core wait: an `INSERT` and a write by
one key never yield; a parent `DELETE`'s reverse foreign-key check walks a
child relation under one leaf's hold; a write's page miss blocks; a one-core
`strict` commit syncs on its reactor; a carve can wait out a data-file sync;
the checkpoint keeps pieces on its reactor; and `PURGE DROPPED COLUMNS`, the
catalog's delete-mark purge, `WAYSTONE ON`'s scan and the Cabin controller's
seeded build are whole walks in one callback. FA is one order because they
share one measure - the longest poll of a reactor - and one mechanism
family: a slice, a park, or a thread.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

21 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-039 | 518 | WAL | On a one-core instance a `strict` commit syncs on its reactor, so every other session waits out each commit's sync | fix | FA-S4 |
| KG-054 | 820 | Multi-core state, continued | The Cabin controller's seeded build stops core 0 for a whole-relation walk | fix | FA-S3 |
| KG-087 | 1317 | Statement scheduling | Only a `SELECT`'s outermost walk, a write's walk and key loop, a relation-`X` build (or an online `CREATE INDEX`), a `GATHER STATISTICS` and a `PURGE INDEX` yield | fix | FA-S1 |
| KG-088 | 1355 | Statement scheduling | What a write's pause costs and what it can refuse | measure | FA-S1 |
| KG-089 | 1417 | Statement scheduling | A write's page miss still stops its core: DT measured it and built nothing for it | fix | FA-S2 |
| KG-092 | 1454 | Statement scheduling | A page read still stops its core for every reader but two | fix | FA-S2 |
| KG-093 | 1473 | Statement scheduling | What the read that leaves costs, and where it stops | measure | FA-S2 |
| KG-124 | 1885 | Carve and checkpoint stalls | A `relaxed` carve's longest stall is still a data-file `fsync` at `cores = 1` | fix | FA-S4 |
| KG-125 | 1899 | Carve and checkpoint stalls | The early carve's page-0 write can wait out a staged checkpoint batch | fix | FA-S4 |
| KG-126 | 1906 | Carve and checkpoint stalls | What a cadence checkpoint still does on its reactor, since DZ | measure | FA-S4 |
| KG-127 | 1923 | Carve and checkpoint stalls | The collector's slice is sized and not measured apart | measure | FA-S4 |
| KG-128 | 1929 | Carve and checkpoint stalls | A claim staged across a park is longer than a write's | fix | FA-S4 |
| KG-130 | 1953 | The frame table's structure latch (DO) | A synchronous dirty-table walk stalls its caller for the whole walk | fix | FA-S5 |
| KG-131 | 1958 | The frame table's structure latch (DO) | A fetch can still wait milliseconds with no long hold | fix | FA-S5 |
| KG-161 | 2176 | Column slots and `ADD`/`DROP COLUMN` (BW) | `PURGE DROPPED COLUMNS` does not yield its core | fix | FA-S3 |
| KG-197 | 2484 | Catalog chains past the old ceiling | `WAYSTONE ON` scans the whole of `sys.patterns` under page 9's exclusive hold | fix | FA-S3 |
| KG-199 | 2514 | Catalog chains past the old ceiling | The delete-mark purge walks the whole catalog with no yield | fix | FA-S3 |
| KG-316 | 3417 | Key sets (CU) | A write by list gives its core back every slice of descents | fix | FA-S1 |
| KG-320 | 3447 | Key sets (CU) | A statement driven by a set never yields, takes no cancel and streams no row before its end | measure | FA-S1 |
| KG-340 | 3613 | Ordered walks (CV) | A reverse walk's leaf miss is a blocking read on its reactor | fix | FA-S2 |
| KG-382 | 3869 | Assertion reservations (CK, CL) | A checkpoint's `ASSERT_PENDING` list is as long as the open reservations, and is written under the registry's one directory latch | fix | FA-S3 |

## 2. Rules

- **FA-R1.** The bar is a reactor's longest poll outside a statement's own
  slice, read from `sched_hold_out_run` and the wait views, per cell; S0 sets
  its value from what DZ and DT met (10 ms) unless the operator sets another.
- **FA-R2.** A pass made a run holds nothing across a yield that a statement
  could wait on past the fault net.
- **FA-R3.** A slice costs work that never waits nothing a same-binary
  control can show (DT-R4's form).
- **FA-R4.** Where making a pass a run is `[quiet-wrong]` (KG-161's gate),
  it is its own item and the operator's mark.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FA-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FA-Q0 | Is FA opened, and with what scope? | S0's census over every entry, then the stages in the order S0 ranks them by the co-located p99 they cost | (b) the background passes only (S3), which touch no statement | **(a)**, adopted on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone); S0 ranks by the reactor's longest hold, FA-R1's own measure, with the probe's latency beside it (§7) |
| FA-Q1 | The reverse foreign-key check under the parent leaf's hold (KG-087). | S0 sizes it; the check is made before the leaf is taken exclusive where D9(a)'s `S` already keeps child writers off, argued in the item | (b) left, sized | **(b), adopted on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone) - the proposal's premise does not carry (a) when re-read against the tree** `[source-read]`, `[measured]`. Sized by FA-S0: 10.8 ms to 12.1 ms a deleted parent row over a 400,000-row child with no Cabin on its foreign-key column, linear in the child. **(a) moves the check out of the leaf's hold, and what stops the core is the child's walk, not the hold**: the walk runs on the statement's stack wherever it is made, so (a) frees the parent leaf for another core's reader and gives the reactor nothing back. Giving the reactor back means a pause inside one row's write - after its claim, before its mark - and a `DELETE` pauses between leaves (`WalkBtreeLeaves`). The check's view must also be minted after the row's `X` (`CheckNoChildrenBeforeDelete`'s first comment, AY-Q8), which (a) as written does not keep. **The engine's remedy for the cost is built**: a column Cabin on the child's foreign-key column answers the check by a probe (`foreign-keys.md`), and no walk is made |
| FA-Q2 | A write's page miss (KG-089, KG-092). | re-measured on a device as slow as DE-S0's; the cold-leaf park is built only past DT-Q1's bar there | (b) built regardless; (c) left | **(a) revised against the host before adoption, 2026-11-30, and adopted as revised on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone)**. **The premise cannot be met and is not needed** `[measured]`: no device as slow as DE-S0's exists on this host and none can be made (FA-S0: one NVMe, no `io` controller in the user's cgroup, no `sudo`), and against FA-R1's bar one read is not the question - a read is 61 µs to 201 µs here and 463 µs on DE-S0's device, a twentieth of 10 ms at the worst. **What FA-S0's cold cells show is one read, and where it is made** `[measured]`: beside the cells' page-cache dropper a read took up to 24 ms to 36 ms (`io.page_read`'s longest); the forward walk, whose read leaves the reactor, held it 2.5 ms, and the reverse walk, whose read did not, 26.8 ms to 30.4 ms. The cold write cell is writes by one key - its holds, 13.3 ms to 24.2 ms, are one statement's and are not attributed. **Built**: (i) **the reverse walk's descent parks at a read that would wait**, as the forward walk's leaf does (KG-340); (ii) **a slice ends at its count or at its time**, 2 ms from its boundary and asked every 8 pages or descents - a statement's first slice from its first ask - for a `SELECT`'s walks and index step and for a write's walk and key loops (`exec::SliceClock`). **Not built**: a write's park at a cold page (KG-089, KG-092) - a write's miss still stops its core for the read's length, and no cell here separates a cold walked write from the device's own stalls |
| FA-Q3 | A one-core `strict` commit (KG-039). | the deferred path at one core: the writer kicks the one reactor, as the entry's "to build" says | (b) left: `group` is the one-core answer | **(a) revised against the tree before adoption, 2026-11-30, and adopted as revised on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone)**: the writer kicks the one reactor, and the `strict` commit is **not** deferred there. The proposal read deferral as a scheduling change, and it is not one `[source-read]`: `docs/spec/txn.md` §4.1 makes a deferred `strict` commit publish only once durable, its pending-commit marker capping every new snapshot for the length of its sync - the level table's disclosed `READ COMMITTED` exception - and a synchronous caller that meets what it holds is refused for as long; a one-core instance has neither today. **Built**: the kick, with `strict` kept on its statement's stack (`WalManager::KeepStrictCommitsInline`), and a one-core `group` sync that is the writer's **once the device is slow** (`WalManager::SyncGroupInlineWhileFast`) - the hand-off taken always was measured at 0.36 to 1.25 of the base's commits over eight rounds, lower in seven, because it costs a batch two thread wake-ups (§7). **Not adopted, and the operator's own to mark**: whether a one-core instance takes the cap and the window in exchange for a `strict` commit that leaves its reactor. KG-039 stays open on that question alone, and (b)'s sentence is true for the first time: `group` is the one-core rung that does not stop its core |
| FA-Q4 | The carve (KG-124, KG-125). | a block sized to the sync, the entry's unbuilt remedy, priced in S0 | (b) left | **(a) revised against the tree before adoption, 2026-11-30, and adopted as revised on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone)**: what is sized to the sync is the **ceiling's distance**, never the block. A block sized to the issue rate was built first, passed the suite, and was withdrawn on its review before any commit `[source-read]`: the commit-order floor is the minimum over cores of each core's id cursor (`InstanceVisibility::FloorCandidate`), so a core in a block 64 to 512 times larger holds every other core's commits in the commit window that much longer - a cost on every read above one core, which no cell measures. **Built**: windows stay `kTrxIdBlockSize` and are cut from one instance-wide carve point; core 0's tick keeps the persisted ceiling four seconds of the rate ahead, its sync on the data-sync thread (`txn::TrxIdLead`, `txn.md` §4.2). The "to price in S0" is S0's: 77 to 86 persists on a `BEGIN`'s path in 5 s, 327 ms to 1,025 ms each |
| FA-Q5 | `PURGE DROPPED COLUMNS` as a run (KG-161). `[quiet-wrong]`: a clean under a column set the gate was not asked for zeroes a live column's cells or flags a slot whose rows still hold bytes. **The proposal was written by CLA at FA-S3, 2026-11-30** - the order carried none ("the operator's") | **The statement in three parts.** A head that waits for the relation and asks the statement-epoch gate as before, in a transaction that writes nothing and ends there; a walk in slices of 16 leaves that holds **no transaction** and yields between two; a tail that sweeps and flags in a DDL transaction of its own. **The relation's `IX` is held under a holder of the run's own from the head's grant to the decide**, so no column DDL is granted in between and every slice and the tail read the column set the gate was asked for. Changed only with cells that kill the mutants: no hand-on, and no fence | (b) `PURGE INDEX`'s shape - the `IX` a slice, a column-set digest compared at each: kinder to a DDL that asks meanwhile, and a new comparison on the `[quiet-wrong]` path; (c) left, sized (171 ms to 355 ms a statement at 400,000 rows) | **(a), adopted on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone), after the premise was re-read against the tree** `[source-read]`: (1) **the gate stays answered across a yield** - a statement head publishes `kEntering`, reads the word and publishes it (`statement_epoch.hpp`), so one that begins after the gate publishes a word at or above `W`; (2) **the column set cannot move** - a column DDL asks the relation `X`, which the run's `IX` refuses, and `TryAcquire` never queues (`lock_table.hpp`), so the tail's own `IX` is granted beside the run's whatever waits; (3) **a statement between two slices on the purge's core is one another core could already run beside the whole walk**, so the yield admits no interleaving the statement did not have above one core; (4) the cleans are at `kNoTxnId` and a clean row is left, so a slice run twice changes nothing. **Revised against DT-Q6 (b)'s reading** ("an index build's shape", its DDL transaction held across the walk): a write scope registers a view, and a view of the run's own held across its yields is a reader the rows written between two slices are not resolved for - the run would block its own cleans. So no transaction is held, `PURGE INDEX`'s reason. Both mutants were built and are killed (§7) |
| FA-Q6 | **Written 2026-11-30, by CLA, at the opening.** §6 puts EW-S1 and EX before FA and DY before FA's close; neither EW nor EX is opened, DY is abandoned (`instructions/milestones.md`), and the operator named FA as the milestone to achieve. Is FA opened ahead of them? | **FA opens now.** S0 measures every entry of §1 again at one commit, which is what EW-S1 would do for these 21; no `KG-<n>` is written into `known-gaps.md` (EW-Q1 stays unmarked); KG-161, the one entry whose gate is EX's subject, keeps its own item (FA-Q5). DY being abandoned, the close does not wait for it: every cell reports its rolls' share apart, as §5 already asks. Reason: the sequence in `known-gaps-coverage.md` is CLA's proposal and "opens nothing", and what it protects - an entry re-verified before code is added on its path - S0 does for FA's entries | (b) FA waits until EW-S1 and EX are opened and met | **(a)**, adopted on the operator's standing go-ahead of 2026-11-30 (go-ahead-achieving-milestone) |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FA-S0** | the census: every entry's longest poll measured in one harness at `cores` 1 and 4, ranked | all of §1 | the ranking; the bar's value |
| **FA-S1** | statements that never yield: `INSERT`, a write by one key, a collection, a set-driven statement, the reverse foreign-key check | KG-087, KG-088, KG-316, KG-320 | FA-Q1 marked; what yields measured |
| **FA-S2** | a page read on the reactor: a write's miss, a reverse walk's leaf, the readers DE left | KG-089, KG-092, KG-093, KG-340 | FA-Q2 read on the slow device |
| **FA-S3** | background passes in one callback | KG-054, KG-161, KG-197, KG-199, KG-382 | each a run or a slice; FA-Q5 marked for KG-161 |
| **FA-S4** | the commit, the carve and the checkpoint's residue | KG-039, KG-124, KG-125, KG-126, KG-127, KG-128 | the longest poll under the bar at 1 Mi dirty frames; a crash cell for the staged persist |
| **FA-S5** | the frame table's synchronous walk and its fetch waits | KG-130, KG-131 | measured; built only past the bar |
| **FA-S6** | the close: the same harness again, the overhead measurement | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FA does not do

- It does not release the append latch across a segment roll (DY's: KG-040,
  KG-095, KG-100); every cell of FA reports the roll's share apart so that it
  is not charged to FA.
- It does not build the scan ring's own order or the optimistic page read
  (BG and CW, closed).

## 6. What must be met first, and what waits for it

**Before FA**: EW-S1 and EX. DY must be met before FA's close can read its
bar in a cell whose log rolls; FA's S0..S3 do not wait for it. **FA was
opened ahead of all three** (FA-Q6 (a), §3): S0 re-measures FA's own entries,
and DY, abandoned, is answered by reporting each cell's rolls apart.

**FA before**: FB (a cancel is taken where a statement yields, so KG-097 and
KG-267 follow FA-S1), FC (a purge pass that is a run) and FM.

## 7. Stage log (CLA, appended as stages land)

### FA-S0 - the census (landed 2026-11-30)

On `fa-what-still-stops-a-core`, the engine at `eec5268ae`
(`v3.5.2-6-geec5268ae`). **Results**:
`bench/v3.5.2/results-fa-s0-census-v3.5.2-6-geec5268ae.md`, with its records
under `bench/v3.5.2/archive/fa-s0-census-v3.5.2-6-geec5268ae/`. **Driver**:
`tools/fa_s0_census.py`, tables by `tools/fa_s0_report.py`. Overhead not
measured; measured at the milestone's close (S0 changes no engine source).

**The suite at the base**: `ctest -LE bs-nightly -j4` in the worktree's own
Debug tree at `eec5268ae`, 5,498 of 5,498 run passed in 197.53 s; 2 cells are
disabled in the tree and 2 are skipped without `KDS_TEST_LARGE_CATALOG`. S0
adds no build input, so the suite was not run again for it.

**The bar (FA-R1)**: 10 ms, what DT and DZ met; the operator set no other.

**The ranking**, by the longest hold the engine itself can remove at 400,000
rows: the transaction-id carve on a `BEGIN`'s path (327 ms to 1,025 ms);
`PURGE DROPPED COLUMNS` less its rolls (171 ms to 355 ms); a join's inner
walks under one outer page (82 ms to 84 ms for 8); a commit's log sync on a
one-core reactor (13.7 ms to 64.7 ms, 89 to 226 holds over 10 ms in 5 s); the
collection of a write found through an index (52 ms to 57 ms); six
statements at 10 ms to 29 ms each; a synchronous dirty-table walk (10.5 ms at
262,144 frames). **The stages run in that order: S4, S3, S1, S5, S2, then
S6** (FA-Q0 (a)).

**What S0 found that §1 does not say**, each measured unless tagged:

- **KG-039 is wider than its text**: at one core `group`'s drain syncs inline
  too - 11,993 inline syncs for 11,993 batches, outside any poll - and holds
  the reactor more often than `strict` does (221 to 226 holds over 10 ms in 5
  s against 89 to 127). `relaxed`'s interval sync is the writer thread's at
  one core.
- **KG-087's `INSERT` is bounded by `max_insert_rows`**, 1,024 by default,
  for `VALUES` and for `INSERT ... SELECT` alike: 1.6 ms to 2.1 ms at the cap,
  under the bar. What is not bounded is an `INSERT ... SELECT`'s source, read
  whole before the cap is asked, and an insert under an assertion (14.2 ms to
  14.5 ms for 1,000 rows).
- **KG-054's walk is an `EXTEND`'s, not a `CREATE`'s** `[source-read]`
  (`src/exec/cabin_optimizer_exec.cpp`, `ApplyCreate`: a first-time column's
  seeds are empty), and an extend needs coverage misses that only a statement
  under an administrator's plan naming the Cabin records. **Not provoked**;
  the cell measures the create (1.3 ms to 7.1 ms). To check it: a cell that
  writes `CREATE PLAN ... ACCESS <relation> CABIN (<column>)` before it probes
  unobserved values.
- **KG-197, KG-199 and KG-382 are under the bar at the sizes read**: 1,500
  opted rows (no figure above the cell's 3.2 ms floor), 2,000 relations (2.4
  ms to 2.9 ms), 20,000 open reservations (2.4 ms to 2.5 ms). Each is linear
  in a size S0 read once.
- **The longest stall measured is not FA's**: a segment roll that meets the
  writer thread's sync waits for it at the sync gate under the stream latch
  (491 ms to 1,248 ms of roll hold in the slow mode of two cells), and at
  four cores core 0 is held outside any poll for as long. KG-040, KG-095 and
  KG-100 are DY's, DY is abandoned, and §5 keeps them out of FA: every cell
  reports its rolls' share apart, and nothing here is built for it.
- **Two waits are not located**: a reactor held 25 ms to 27 ms outside any
  poll beside a writer-thread interval sync, twice; and KG-088's wait beside
  a sliced write (a probe waited up to 25.6 ms beside slices of at most 6.9
  ms). The second is S1's to measure.
- **KG-125 and KG-128 were not re-read in S0**: both are `[source-read]`
  entries no cell reaches; S4 reads them.
- **The cold cells are weak evidence**, and say so: the device's time a read
  (61 µs to 201 µs) is measured, no hold is attributed to a page read.
- **FA-Q2 (a)'s device does not exist on this host** `[measured]`: one NVMe
  (O_DIRECT probe p50 89 µs), the user's cgroup holds `cpu memory pids` and no
  `io` controller, and `sudo` asks for a password, so neither a slower disk,
  an `io.max` throttle nor a `dm-delay` is available. S2 revises the proposal
  before it adopts one.

**What was cut**: one relation size; two runs a cell (five for the two
bimodal cells); the checkpoint and the frame table at 262,144 frames, not 1
Mi; 17 min 13 s of measurement against the stage's 20 min, 7 min 56 s of it
in two passes that were discarded.

**Review** (`critics-developer`, the driver, read while the first pass ran,
findings only): **no figure computed wrongly**; twelve findings on what a
line said and how a cell failed. **Applied**: each figure carries its core,
and a maximum that moved is printed apart from one that only bounds (1, 2,
3); the probe's and the action session's cores are recorded and a move is
flagged (4, 5); both `sys.meta` reads are checked core by core and a moved
control session is placed again (6); the probe's window is cut by completion
(7); an empty probe prints `n/a` (8); a refusal, an error count and an
unbuilt Cabin are printed on the line (9); a wait's lifetime maximum is named
`max_us_since_start` (10); a failed cell is recorded and the run goes on
(12); one reply helper and one `workers` form (the two cuts proposed).
**Rejected**: finding 11's alternative, a smaller memory slack for the cold
cells - the memory limit itself was dropped instead, after it killed a cell's
server, for a thread that drops the page cache; its other half, the label, is
applied. The whole census was run again with the reviewed driver, and those
are the runs the results file reports.

**A fact about the host**, for whoever reads the journal of that hour: one
cell's server was killed by the memory-cgroup limit the driver had set
(01:19:50 UTC, the driver's own scope and nothing else), which systemd logs
as `-.slice: The kernel OOM killer killed some processes in this unit`. The
restart of `milestone-runner.service` beside that line was a `systemctl` from
a tmux scope, not this session's.

### FA-S4 - the commit, the carve and the checkpoint's residue (landed 2026-11-30)

On `fa-what-still-stops-a-core`, in three commits: `0379c7d81` (step A),
`491564dfb` (step B), `ed0ffce03` (step A amended), the last
`v3.5.2-10-ged0ffce03`. **Results**:
`bench/v3.5.2/results-fa-s4-commit-and-carve-v3.5.2-10-ged0ffce03.md`.
Overhead not measured; measured at the milestone's close.

**Built.**

- **The carve (KG-124, FA-Q4 as revised).** A served instance's cores cut
  their 4,096-id windows from one durable lead, which core 0's tick keeps
  four seconds of the rate ahead with its sync on the data-sync thread
  (`txn::TrxIdLead`, `txn.md` §4.2). A `BEGIN` that drains its window persists
  nothing. Measured against the base, four interleaved rounds: 72 to 92
  raises of the ceiling in 5 s down to 2; the longest hold at one core 14.5 ms
  to 371.6 ms down to nothing above the cell's floor; at four cores 1.4 ms to
  1,054 ms down to 1.2 ms to 13.8 ms in three rounds **and 255 ms in one**,
  where a burst from idle outran its first raise.
- **A one-core `group` commit (KG-039, FA-Q3 as revised).** The writer kicks
  core 0, and the drain gives it the syncs that follow an inline sync over
  5 ms, keeping the sync while the device is fast
  (`WalManager::SyncGroupInlineWhileFast`). Beside a clean device: 0.97 to
  1.01 of the base's statements and the same holds. Beside a slower one, in
  the one round that had it: 7 holds over 10 ms against 41, at 0.41 of the
  base's statements - a figure the device's state confounds (the results
  file's §3).

**Decided against the proposals, each recorded in §3.**

- **FA-Q3**: a one-core `strict` commit is **not** deferred. Deferring is
  `txn.md` §4.1's publish-after-durable, which caps every new snapshot for
  the length of the sync and refuses a synchronous caller for as long; a
  one-core instance has neither. KG-039 stays open on that question, the
  operator's own to mark.
- **FA-Q4**: what is sized to the sync is the ceiling's distance, never the
  block. A block sized to the issue rate was built, passed the suite (5,506
  of 5,506) and was withdrawn on its review before any commit: the
  commit-order floor is the minimum of the cores' id cursors, so a larger
  block holds every other core's commits in the commit window.
- **The hand-off is not taken always.** Step A first gave the writer every
  one-core `group` batch's sync. Its A/B read no hold over 10 ms in eight
  rounds and 0.36 to 1.25 of the base's statements, lower in seven: two
  thread wake-ups a batch. The amendment keeps the sync inline until one is
  slow.

**Not built, and why.**

- **KG-125** (the raise's page-0 write waiting out a staged checkpoint
  batch): re-read, `[source-read]`. Reachable only where a raise meets a
  checkpoint that collected page 0 between the raise's encode and its write,
  and a raise is now made once in seconds where a carve was made every 68 ms
  at the census's rate. Not measured beside a run; nothing built.
- **KG-126, KG-127** (a cadence checkpoint's residue; the collector's
  slice): under the bar where read - 1.22 ms to 1.31 ms the longest `system`
  poll at 262,144 dirty frames (FA-S0), no poll over 10 ms at 1 Mi at DZ's
  close, and neither file changed since. Nothing built.
- **KG-128** (a claim staged across a park): `[source-read]`, not a reactor's
  hold but through KG-125's path and a `SYNC`. Nothing built.
- **The stage's exit as §4 wrote it** - "the longest poll under the bar at 1
  Mi dirty frames; a crash cell for the staged persist" - is met in part: the
  1 Mi read is DZ's, not re-taken; the staged persist's crash order is pinned
  at the sequence (`TrxIdLeadTest`, a write told from a sync) and not by
  crashing a served instance.

**What is left on a reactor after it**, each in `known-gaps.md`: a one-core
`strict` commit's sync (FA-Q3); every inline `group` sync of 5 ms or less,
and the first slow one of a spell; a `BEGIN`'s persist where the lead has no
room - the instance's first id before its first tick, and a burst from idle
that outruns its first raise (the 255 ms above); and the segment roll's wait
at the sync gate, which is DY's.

**Reviews** (`critics-developer`, one a step, four in all).

- *Step A*: no defect. Applied: the flag set before the registry; the
  rationale in one place; the stale statements it listed; a kick assertion.
  Rejected: folding the flag into `SetWakeRegistry`'s signature (every caller
  would change for one site); a fixture helper for six lines.
- *Step B, the block sized to the rate*: **the floor**. The design was
  withdrawn on this finding, not patched.
- *Step B, the lead*: the durability order holds. Applied: `SetLead` moves
  the sequence's cursor to the carve point (a window is never below a
  published cursor); a block carved beside the lead is never cut by it; a
  data race in a cell; one log line a failure. The three cells for those
  guards were checked by mutation and fail with the guards removed.
  Rejected: the lead as the sequence's only mode in this step (it rewrites
  every fixture's carve and the simulator's - recorded in `known-gaps.md`); a
  separate tally for the maintainer's write; the elapsed interval for the
  rate.
- *Step A amended*: correct. Applied: the inline sync that ends a run waits
  for the writer to have none in flight; the hook's rule moved into
  `WalManager::DrainForIdlePolicy` where a cell pins it; cells by behaviour,
  no test-only accessors; the instance cell pins the first batch's inline
  sync. Nothing rejected.

**The suite**: 5,522 of 5,522 run passed at `ed0ffce03` (`ctest -LE bs-nightly
-j4`, Debug), and at each step before its commit. **One cell failed once**,
in the first run over step B's lead and in none of the session's other seven
full runs:
`StreamingReplyTest.AWalkParkedOnAClientThatDoesNotReadIsCancelledAtTheCeiling`
emitted no row inside 5 s. It runs on the two-core rig, which the lead is
not handed to; it passed 8 of 8 alone and 15 of 15 under a repeat of its
file. Not reproduced, cause not established, recorded in `known-gaps.md`
("Testing").

**FA-R3 is not shown met for the `group` change**: while the writer has the
syncs the committers pay two wake-ups a batch, and no control here shows
that as nothing. The close's overhead measurement prices it.

### FA-S3 - background passes in one callback (landed 2026-11-30)

On `fa-what-still-stops-a-core` at `4cb5287d3`. **Results**: `bench/v3.5.2/results-fa-s3-s1-s2-purge-index-cold-v3.5.2-14-g8c1b97995.md`
(measured at `8c1b97995`, `v3.5.2-14-g8c1b97995`, with FA-S1 and FA-S2).
Overhead not measured; measured at the milestone's close.

**Built: `PURGE DROPPED COLUMNS` is a run** (KG-161, FA-Q5 as written and
adopted in §3): a head that asks the gate in a transaction that writes
nothing, a walk of 16 leaves a slice with no transaction and no view, a tail
that flags in a DDL transaction of its own, and the relation's `IX` under a
holder of the run's own from the head's grant to the decide. Measured, six
interleaved rounds: the base holds its reactor 178 ms to 802 ms less its
longest roll; after it **the longest hold is the longest roll in every
round**, to within 1.2 ms, and in the two cells where the rolls were short no
hold passed 10 ms (7.65 ms and 2.35 ms, the base 194.78 ms and 228.26 ms).

**What is left of it**: the log's segment roll at the sync gate, 7 ms to
2,079 ms here, which the sliced purge meets on each of its two rolls where
the whole walk, flushing nothing until its end, often met none. DY's, and
reported apart (FA-Q6).

**Not built, and why.**

- **KG-054** (the Cabin controller's seeded build): re-read `[source-read]`.
  The walk is an `EXTEND`'s and FA-S0 did not provoke one; the controller is
  off by default; the build runs in the tick's timer callback with no
  statement and no session, so a run needs a task of its own that keeps
  `cabin.md` §6's announce-to-serve order across its yields - a correctness
  surface of its own, opened by no measurement here. Left, unsized.
- **KG-197, KG-199, KG-382**: under the bar at the sizes FA-S0 read - no
  figure above the cell's floor at 1,500 opted rows, 2.4 ms to 2.9 ms at
  2,000 relations, 2.4 ms to 2.5 ms at 20,000 open reservations - and each
  linear in a size read once. Nothing built; the entries keep their sizes.

**Review** (`critics-developer`): no defect on the gated path. Applied: a
heap cell for the page-id resume; the manual's sentence on what waits (an
online `CREATE INDEX` no longer waits for the purge, whose `IX` is a read
holder's); the holder's name to a waiter; the tail's refusal; a cell that
depended on the fault net; one slot walk for both purges; one tail function;
the entry's widened epoch hold. Nothing rejected. Three mutants are killed by
the cells that name them (no hand-on; no fence; a heap's run ending at its
first slice boundary).

**The suite**: 5,526 of 5,526 run passed at `4cb5287d3`.

### FA-S1 - statements that never yield (landed 2026-11-30)

On `fa-what-still-stops-a-core` at `8c1b97995`, one commit with FA-S2.
**Results**: `bench/v3.5.2/results-fa-s3-s1-s2-purge-index-cold-v3.5.2-14-g8c1b97995.md`. Overhead not measured; measured at the milestone's
close.

**Built: the outermost index step yields** between the descents that resolve
its rows, every 256 of them (64 for `analytic`). Measured, six rounds of
six at either core count: 19.0 ms to 20.4 ms a hold at one core and 22.6 ms
to 28.0 ms at four, down to 3.3 ms to 4.4 ms and 1.5 ms to 3.5 ms; the
probe's p99 from 14.5 ms to 26.3 ms down to 0.36 ms to 3.25 ms.

**FA-Q1 adopted as (b)**, the reverse foreign-key check left and sized (§3).

**What yields, measured (the stage's exit), and what does not.** Beside
FA-S0's sizes at `eec5268ae`, none of these is built for:

| statement | its hold in FA-S0 | why it is left |
|---|---|---|
| a join's inner walk under one outer page | 82 ms to 84 ms for 8 inner walks | the outer leaf is held shared while the inner step runs; a yield there needs the outer page's rows copied out first |
| a write found through an index: the collection | 52 ms to 57 ms for 50,000 entries | the collection has no cursor; a pause inside it is a second resume form |
| an index step's collection of its range | 3.3 ms to 4.4 ms here, what the step still holds (an estimate) | under the bar at 50,000 entries |
| the read pass of a write whose `WHERE` holds a subquery | 19.8 ms to 21.3 ms | a whole-relation walk with no cursor |
| a locking read's walk | 16 ms to 19 ms | DT-Q7 (a): no row leaves before every row is claimed |
| a 1,000-row `INSERT` under an assertion | 14.2 ms to 14.5 ms | an `INSERT` has no resume path |
| the reverse foreign-key check | 10.8 ms to 12.1 ms a parent row | FA-Q1 (b) |
| an `INSERT ... SELECT`'s source | 10.0 ms to 10.5 ms | read whole before the cap is asked |

**KG-088** (a write's pause): `upd_list` held 7.7 ms to 8.9 ms at one core
and its probe waited at most 12.5 ms to 13.7 ms, in both arms; FA-S0 read
19.3 ms to 25.6 ms. Longer than one hold in every pass, and not located
beyond that. **KG-316, KG-320**: FA-S0's readings stand (a write by list's
slices at most 6.9 ms; a set-driven statement 4.4 ms to 4.6 ms at 4,096
values).

### FA-S2 - a page read on the reactor (landed 2026-11-30)

On `fa-what-still-stops-a-core` at `8c1b97995`. **Results**: `bench/v3.5.2/results-fa-s3-s1-s2-purge-index-cold-v3.5.2-14-g8c1b97995.md`.
Overhead not measured; measured at the milestone's close.

**FA-Q2 revised against the host and adopted as revised** (§3): the slow
device its premise asks for cannot be made here, and FA-S0's cold cells show
one read and where it is made.

**Built.**

- **The outermost reverse walk parks at a read that would wait** (KG-340).
  Measured, six rounds of six: the probe beside a reverse walk of a cold
  relation waited a median 91 ms to 657 ms and waits 68 µs to 218 µs; its
  longest wait 249 ms to 1,443 ms, down to 0.42 ms to 20.3 ms.
- **A slice ends at its count or at its time** (`exec::SliceClock`), for a
  `SELECT`'s walks and index step and a write's walk and key loops. **No
  cell here shows it**: where a read is fast the count ends the slice first,
  and the cold cells' 20 ms to 27 ms holds are single stalled reads. It
  stands on its unit cell.

**Not built**: a write's park at a cold page (KG-089, KG-092), and KG-093's
remaining readers. A read still stops its core for its own length everywhere
but the three readers `page.md` §12 names.

**One thing the rounds do not settle**: the cold cells' stalled reads are
counted in 7 of arm B's 12 `cold_fwd` and `cold_wupd` cells against 4 of arm
A's 12. Whether that is the change's is not established; an unrecorded
interleaved probe of three rounds before it read none in either arm's
forward walk.

**Reviews** (`critics-developer`, two, of FA-S1 and FA-S2 together): no
wrong-result defect in either.

- *The first*: the slice's age started 8 pages into every slice, so the
  bound was looser than every document said and never reached an `analytic`
  slice. Applied: the age restarted at every boundary, at a write's resume
  and after a page-read park; one slice clock for reads and writes; the
  documents' statement of the bound; a stale sentence in `sched.md`.
- *The second*, of the reverse walk's park: a park that timed out was
  followed by another park, eight times a step, where DE-R7 asks a blocking
  read. Applied: one park a step, then a descent that reads where it stands;
  `page.md` §12's count of callers; the cell's statement of what it reaches.
- **Rejected**: an unwind guard for the arm (the path that would need it is
  an allocation failure, which the engine's own cell treats as a death; not
  verified further); dropping the test of a foreign arm (it guards another
  statement's note on a `[quiet-wrong]` rule); cells for every pairing of a
  walk and a time cut, a key-set index step, a heap index step and a cancel
  at the new boundary (the five sites share one function and one boundary,
  which the count's cells reach at each site).

Five mutants are killed by the cells that name them. **The suite**: 5,529 of
5,529 run passed on the tree committed as `8c1b97995`.

### FA-S5 - the frame table's synchronous walk and its fetch waits (landed 2026-11-30, nothing built)

**Measured in FA-S0, and under or at the bar** (`eec5268ae`, in process, at
262,144 frames): a synchronous dirty-table walk beside three readers took a
median 4.17 ms and 10.47 ms the longest of 29 (KG-130); a fetch waited 338
µs the longest of 9.26 million (KG-131). **Nothing is built**, by the
stage's own rule ("built only past the bar"), and for KG-130 for a second
reason `[source-read]`: at serving time the synchronous walk's caller is the
client's `SYNC` statement (`CommandDispatcher::HandleSync`), which makes its
log sync and its data-file sync on its statement's stack as well, so the walk
is not what bounds that statement's hold. The mount's and the shutdown's
callers serve nobody. A cadence run's walks are DZ's, sliced. At 1 Mi frames
the walk is past the bar by DO's reading (about 49 ms), which this host's
bench did not re-take. To build: `SYNC` as a request of the cadence run, not
a run of its own.

### The stages and `dev` (2026-11-30)

The operator added a rule while the milestone ran: a confirmed stage is
offered to `dev`, a conflict skips the offer, a merge that applies is pushed
with no further hook (`docs/rules/rule-dev-branch.md` rule 2b, `a0160347c`).
Two offers were made and both applied:

- `4eb48a535..1fdebae6d`: FA-S0, FA-S4, FA-S3 and the rule. The work branch
  is cut from `main`, so the merge also carried the 18 commits `main` held
  and `dev` did not - held back by CLA under rule 8 and pushed on the
  operator's word ("push").
- `1fdebae6d..789828795`: FA-S1 and FA-S2.

Both with the pre-push hook skipped; in both `dev` was an ancestor of the
work branch, so the merge's tree was the tree the suite ran on.

### FA-S6 - the close (2026-11-30)

**Closed narrow** on `fa-what-still-stops-a-core` at `b9ccf671a`
(`v3.5.2-17-gb9ccf671a`). **Results**: `bench/v3.5.2/results-fa-close-v3.5.2-14-g8c1b97995.md`.

**The close's measurement** (`ck-tester`, server CPU a statement,
interleaved, `relaxed`, pinned; the file's head states what each section was
measured at):

- **The matrix was taken on `8c1b97995`**, 15 rounds at one core and 9 + 9
  at four. At one core nothing stood outside the same-binary control but a
  2,000-row index range, +1.8 % (above the base in 12 rounds of 15). At four
  cores a walked `UPDATE` matching nothing cost +12 % to +14 % **on every
  core but core 0**, and nowhere else.
- **Located by bisection, not by cause**: absent at `ed0ffce03` and at
  `4cb5287d3`, present at `8c1b97995`, so FA-S1 and FA-S2's; still present
  with the write walk's time check taken out; no counter moves but the time
  inside the poll; no profiler exists on the host.
- **The remedy, two commits.** `8cc42322c`: the write slice's clock is a
  member of the dispatcher and `WalkSlice` its base layout again; an index
  step's slice is 1,024 descents, not 256. The peer-core cost read zero
  (1,964 µs to 1,982 µs on a peer against 1,969 µs to 1,978 µs on core 0)
  and the 2,000-row range no cost outside the control - and an autocommit
  `INSERT` then read about 3 % above its control. `b9ccf671a`: the member
  declared last, so no other member's place moves. Nine rounds: the `INSERT`
  0.998 of the base, the point `UPDATE` 1.014, the point `DELETE` 1.004, the
  peer-core cost still zero.
- **What it does not show.** The cause of the peer-core cost is a hypothesis
  (where a walk's scratch sits on its thread's stack), and the last step
  cannot be told from the placement of one binary copy against another: a
  second copy of the same bytes reads 1.3 % to 4.1 % above the first on the
  point shapes. A walked `UPDATE` at one core reads +0.7 % to +0.8 % in 9
  rounds of 9, not attributed. **Not measured at `b9ccf671a`**: the ranges
  of 100 and 50,000 rows, the full walk, the four-core matrix, and the
  one-core `group` cell, whose reading is the device's sync mode and never
  was a price - so **FA-R3 is not shown for FA-S4's `group` change**.
- **What the yield bought beside it**: a 50,000-row range reaches its client
  at 1.52 to 1.60 times the base's statements a second on `8c1b97995` (1.545
  at `8cc42322c`) for the same server CPU - the rows leave at each boundary
  and the client decodes while the server walks.
- **Time**: about an hour of measurement and four diagnostic builds, past the
  milestone's hour; what passed it is the diagnosis of the peer-core cost.

**Review of the remedy** (`critics-developer`): correct; one clock a
dispatcher is sound because a `WalkSlice` is made anew at every dispatch and
only the write walk carries one. Applied: the comments, which stated the
hypothesis as fact; a known-gaps figure taken at 256 descents. Rejected:
folding two lines into one and dropping `mutable` (code the suite and the
measurement ran on, for no behaviour). **The member's move to the end of the
class was not reviewed apart.**

**The suite**: 5,529 of 5,529 run passed on the tree committed as
`b9ccf671a` (`ctest -LE bs-nightly -j4`, Debug).

**The merge of `origin/main`**: `main` had gained one merge since FA opened
(`b43c374d3`, the PostgreSQL scenario results under `bench/v3.5.2/`, 707
files, all under `bench/`). Merged on the work branch at `41723ba23` with no
conflict. It brought no build input, so the suite was not run again: the
closing tree's source is `b9ccf671a`'s.

**What FA leaves on a reactor, each in `known-gaps.md`.**

- *Statements that do not yield* (FA-S1's table): a join's inner walk (82 ms
  to 84 ms in FA-S0), a write's collection through an index (52 ms to 57
  ms), a subquery's read pass, a locking read, an `INSERT` under an
  assertion, the reverse foreign-key check (FA-Q1 (b)), an `INSERT ...
  SELECT`'s source, an index step's own collection.
- *Syncs*: a one-core `strict` commit (FA-Q3, the operator's to mark); every
  inline `group` sync of 5 ms or less and the first slow one of a spell; a
  `BEGIN`'s persist where the lead has no room.
- *Passes*: KG-054, unsized; KG-197, KG-199 and KG-382, under the bar at the
  sizes read; the `SYNC` statement's walk and syncs (FA-S5).
- *Reads*: every page read but the three `page.md` §12 names.
- *Not FA's and the largest*: a segment roll's wait at the sync gate, 245 ms
  to 2,079 ms in the stages' rounds (DY's, abandoned).

**Decisions adopted under the standing go-ahead**, none the operator's own
mark: FA-Q5 (`[quiet-wrong]`, written by CLA, premise re-read) first; FA-Q0
(a); FA-Q6 (a), written by CLA at the opening; FA-Q3 and FA-Q4, revised
against the tree; FA-Q2, revised against the host; FA-Q1 (b).

