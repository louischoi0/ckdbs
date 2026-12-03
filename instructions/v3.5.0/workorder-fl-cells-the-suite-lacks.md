# Work order FL - cells the suite lacks: what is argued and not tested, and the mutants nothing kills

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 16 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FL-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Eviction", "Testing", "Multi-core
state, continued", "Page reclamation", "Statement scheduling", "Placement
per transaction (BL)", "Expressions in `UPDATE ... SET` (BJ)", "The read and
update paths (BN)", "Backup and restore (BR)", "Transitions (BV)", "Unique
indexes (BX)", "Catalog chains past the old ceiling", "What a statement
shape costs (DF-S1)", "Transactions and the read horizon (DF-S2)", "Index
and relation usage (DF-S3)", "Space (DF-S4)", "A row is one binding's
(DI-S1)", "Streamed replies (CE)", "`READ ONLY` transactions (CS)", "Plan
statistics (CY)", "Captured plans (CX)", "Key sets (CU)", "A write found by
a key (DU)", "Locking reads (DC)", "The online index build (CI)",
"Connections and sessions (DJ)", "Assertion reservations (CK, CL)", "The
audit's logic defects (G27-G42)", "Index entry purge (DD)", "The unasked
index purge (DW)", "Views (DP)", "A primary key over the Keystone (DR)";
`instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FL is

Kind: tests only; the push gate and the nightly.

Forty-six entries say, in one form or another, "no cell": a rule argued and
not tested, a fix with no regression test under it, a failure path no cell
reaches, a call whose removal passes the suite, a "what the suite does not
cover" list at a milestone's close. They are spread over every section of
`known-gaps.md` and are one kind of work. FL comes after the orders that
change the paths, so that a cell is written once against what stands, and
after EC, whose harness is what most of the multi-core and crash cells need.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

46 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-005 | 71 | Eviction | Two of BE's rules are argued, not tested | cell | FL-S2 |
| KG-007 | 102 | Eviction | Writers outside a statement meet the ordinary refusal | cell | FL-S2 |
| KG-025 | 325 | Testing | A rollback's schema-word move has no cell that kills its removal since AX-S2 | cell | FL-S1 |
| KG-026 | 337 | Testing | The assertion scan's floor is a fixed defect with no regression test under it | cell | FL-S1 |
| KG-027 | 350 | Testing | `wal_ring_full_refusals` is proved zero where it must be and unproved where it fires | cell | FL-S1 |
| KG-055 | 836 | Multi-core state, continued | A multi-core test instance binds its probed port with SO_REUSEPORT | cell | FL-S1 |
| KG-083 | 1285 | Page reclamation | A tree freed in one pass would pass every cell | cell | FL-S1 |
| KG-085 | 1296 | Page reclamation | A `REINDEX` whose backfill fails is not tested on its own | cell | FL-S2 |
| KG-099 | 1570 | Statement scheduling | What the suite does not cover | cell | FL-S4 |
| KG-107 | 1710 | Placement per transaction (BL) | What the suite does not cover | cell | FL-S4 |
| KG-111 | 1754 | Expressions in `UPDATE ... SET` (BJ) | What the suite does not cover | cell | FL-S1 |
| KG-118 | 1817 | The read and update paths (BN) | What the suite does not cover | cell | FL-S1 |
| KG-146 | 2054 | Backup and restore (BR) | The reference client's SCRAM and TLS have no cell in the suite | cell | FL-S4 |
| KG-147 | 2061 | Backup and restore (BR) | No cell sends a `BACKUP` label or target that holds a single quote | cell | FL-S1 |
| KG-155 | 2116 | Transitions (BV) | The sim harness has no Transition op | cell | FL-S3 |
| KG-156 | 2121 | Transitions (BV) | The sim harness generates one hidden-Keystone relation, with the shapes only, in autocommit | cell | FL-S3 |
| KG-171 | 2245 | Unique indexes (BX) | `ON CONFLICT DO UPDATE`'s unique-index re-read has no forced-interleaving cell | cell | FL-S1 |
| KG-201 | 2535 | Catalog chains past the old ceiling | The sim's restore with `skip_recovery` runs no advisory discard | cell | FL-S3 |
| KG-221 | 2692 | What a statement shape costs (DF-S1) | No cell | cell | FL-S5 |
| KG-229 | 2736 | Transactions and the read horizon (DF-S2) | No cell | cell | FL-S5 |
| KG-235 | 2771 | Index and relation usage (DF-S3) | No cell | cell | FL-S5 |
| KG-242 | 2799 | Space (DF-S4) | No cell | cell | FL-S5 |
| KG-250 | 2839 | A row is one binding's (DI-S1) | No cell | cell | FL-S5 |
| KG-268 | 2941 | Streamed replies (CE) | The two park cells assume the host's send buffer | cell | FL-S1 |
| KG-269 | 2944 | Streamed replies (CE) | What `ce_streaming_reply_test.cpp` does not cover | cell | FL-S4 |
| KG-274 | 2975 | `READ ONLY` transactions (CS) | What the cells do not cover | cell | FL-S4 |
| KG-278 | 3014 | Plan statistics (CY) | The shutdown's write is covered by hand-driven cells only | cell | FL-S2 |
| KG-296 | 3269 | Captured plans (CX) | What CX-S1b's cells do not reach | cell | FL-S5 |
| KG-299 | 3302 | Captured plans (CX) | The persisting task's failure path has no cell | cell | FL-S2 |
| KG-301 | 3323 | Captured plans (CX) | Four of the capture's paths have no cell that reaches them through a compile | cell | FL-S5 |
| KG-308 | 3380 | Key sets (CU) | Two declines have no cell | cell | FL-S1 |
| KG-311 | 3393 | Key sets (CU) | No item an index's key encoder refuses was found to construct | cell | FL-S1 |
| KG-317 | 3424 | Key sets (CU) | What CU-S3's cells do not cover | cell | FL-S5 |
| KG-324 | 3487 | Key sets (CU) | What the cells do not cover | cell | FL-S5 |
| KG-338 | 3593 | A write found by a key (DU) | What DU's cells do not cover | cell | FL-S5 |
| KG-357 | 3717 | Locking reads (DC) | What the cells do not cover | cell | FL-S5 |
| KG-358 | 3731 | The online index build (CI) | The backfill's skip of a row `PURGE` retired under it has no test | cell | FL-S2 |
| KG-377 | 3824 | Connections and sessions (DJ) | What `connection_limits_test.cpp` and the two `expeditor_test.cpp` cells do not cover | cell | FL-S4 |
| KG-380 | 3861 | Assertion reservations (CK, CL) | The sim checks a loser only after a restart | cell | FL-S3 |
| KG-392 | 3977 | The audit's logic defects (G27-G42) | No cell covers a restore's unreadable archive or unreadable archived segment | cell | FL-S2 |
| KG-411 | 4080 | Index entry purge (DD) | Not tested | cell | FL-S2 |
| KG-412 | 4083 | Index entry purge (DD) | The simulator draws it on one seed in four with a lock table | cell | FL-S3 |
| KG-426 | 4174 | The unasked index purge (DW) | Not tested | cell | FL-S5 |
| KG-433 | 4211 | Views (DP) | Not tested on two cores | cell | FL-S1 |
| KG-444 | 4306 | A primary key over the Keystone (DR) | Not tested on the hashed form | cell | FL-S1 |
| KG-455 | 4360 | A primary key over the Keystone (DR) | Not tested | cell | FL-S1 |

## 2. Rules

- **FL-R1.** A cell is accepted when a named mutant is red under it: the
  mutant goes into `scripts/bs/mutants.sh`, or the entry's own "removing X
  passes the suite" is the mutant.
- **FL-R2.** No wall-clock bound is added to the push gate; a cell that
  needs time uses EC's virtual clock or lives under `bs-nightly`.
- **FL-R3.** A cell that cannot be written says why in `known-gaps.md`, with
  the seam it would need.
- **FL-R4.** FL changes no engine behaviour; a seam it needs is compiled out
  of release (EC-R3's form).
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FL-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FL-Q0 | Is FL opened, and with what scope? | S0 sorts every entry by the harness it needs; S1 (no harness needed) at once, the rest as EC lands | (b) after EC only | - |
| FL-Q1 | The sim's missing ops (KG-155, KG-156, KG-201, KG-380, KG-412). | inside FL - EC-Q6 (a) put them outside EC: a Transition op, more than one heap, explicit transactions on heaps, the advisory discard on a restore | (b) outside | - |
| FL-Q2 | `tsan` runs of the two-core cells the entries name. | added to the nightly, each failure a `bugs/` file | (b) run once and reported | - |
| FL-Q3 | Entries whose subsystem a later order of this set rewrites. | their cells are written by that order's stage and struck from FL's table at its close | (b) written twice | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FL-S0** | the sort: each entry by what its cell needs - nothing, a two-core rig, EC's harness, a device fault, a real socket, `asan`/`tsan` | all of §1 | the sorted table; the mutant named for each |
| **FL-S1** | cells that need no new harness | KG-025, KG-026, KG-027, KG-055, KG-083, KG-111, KG-118, KG-147, KG-171, KG-268, KG-308, KG-311, KG-433, KG-444, KG-455 | each mutant red |
| **FL-S2** | failure paths: a pool, a device, a refused step | KG-005, KG-007, KG-085, KG-278, KG-299, KG-358, KG-392, KG-411 | each path reached by a fault the sim or the rig injects |
| **FL-S3** | the sim's ops and streams | KG-155, KG-156, KG-201, KG-380, KG-412 | FL-Q1 marked |
| **FL-S4** | the wire and the session: cancel, TLS and SCRAM, a session that moves, a parked reply | KG-099, KG-107, KG-146, KG-269, KG-274, KG-377 | cells through `TcpServer` |
| **FL-S5** | the lists at a milestone's close | KG-221, KG-229, KG-235, KG-242, KG-250, KG-296, KG-301, KG-317, KG-324, KG-338, KG-357, KG-426 | each line of each list a cell or a stated seam |
| **FL-S6** | the close: the suite's runtime, the nightly's, the coverage floor per subsystem re-read | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FL does not do

- It builds no harness (EC's) and re-expresses no flaky wall-clock cell
  (EC-Q4's).
- It fixes nothing a new cell finds: a red cell on an unmutated tree is a
  `bugs/` file and its own order.

## 6. What must be met first, and what waits for it

**Before FL**: EW-S1 and EC for S2..S5; EX, EY, EZ, FA, FB, FC, FG, FH, FI
and FJ for the entries FL-Q3 hands to them.

**FL before**: FM.

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
