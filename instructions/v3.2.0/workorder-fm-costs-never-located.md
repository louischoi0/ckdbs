# Work order FM - costs measured and never located: the per-statement and per-row figures a close reported and nobody attributed

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 17 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FM-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Eviction", "The native fold (EH)",
"Testing", "Multi-core state", "Multi-core state, continued", "Keystone
ids", "Statement scheduling", "Expressions in `UPDATE ... SET` (BJ)", "The
scan row (BM)", "The frame table's structure latch (DO)", "Per-core
structures kept (BP)", "Unique indexes (BX)", "The query layer and the DML
forms (BU)", "The advisory optimizer, in the background (CA)", "The join
planner (CB)", "What a statement shape costs (DF-S1)", "Transactions and the
read horizon (DF-S2)", "Index and relation usage (DF-S3)", "A row is one
binding's (DI-S1)", "Captured plans (CX)", "Key sets (CU)", "A write found
by a key (DU)", "Ordered walks (CV)", "Locking reads (DC)", "The online
index build (CI)", "The heap as data pages (DN)", "The unasked index purge
(DW)", "A primary key over the Keystone (DR)";
`instructions/v3.2.0/known-gaps-coverage.md`.

## 0. What FM is

Kind: measurement first; code only where a cost is located.

Forty-four entries are a figure with "cause not found", "not attributed",
"not isolated", "not separated", or a measured trade not taken: a resident
scan 2.5 % to 3.7 % slower since BE; the 48-bit walk; a 0.4 s stall inside
foreground time; a `cores = 1` every-row `UPDATE` 3 % to 6 % slower since BQ
joined BP; a walked `UPDATE` dearer since CG-S1; point statements 1.2 % to
2.0 % slower at CX's close; a point read about 1 % dearer since EB; a
relation loaded after mount running some joins 12 % to 30 % slower than a
restored copy. Several entries say the same thing of their host:
`perf_event_paranoid` is 4 and there is no PMU. They come last because every
other order moves the same figures, and because locating them needs one
thing none of them had - a host with counters.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

44 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-001 | 16 | Eviction | A resident scan is 2.5-3.7 % slower than before BE, and the rest of the cause is not found | measure | FM-S1 |
| KG-002 | 28 | Eviction | The cold scan protects only a hot set touched more often than the scan laps the pool | mark | FM-S1 |
| KG-008 | 116 | The native fold (EH) | A grouped fold still takes every row through the frame | measure | FM-S1 |
| KG-009 | 124 | The native fold (EH) | The group table is reallocated every grouped statement | measure | FM-S1 |
| KG-010 | 127 | The native fold (EH) | A core keeps up to eight pooled aggregators' capacity | measure | FM-S1 |
| KG-013 | 175 | Testing | DH's close measured five cells and one recovery round; the controls were not measured | measure | FM-S5 |
| KG-048 | 704 | Multi-core state | A converged cabined join reads dearer after DQ, and the cause is not isolated | measure | FM-S4 |
| KG-053 | 811 | Multi-core state, continued | An unexplained ~0.4 s stall inside foreground time, on the post-AT engine only | measure | FM-S5 |
| KG-062 | 951 | Keystone ids | The whole-relation walk is 1.2-1.8 % slower at 48 bits between fair placements of the two binaries, and no call accounts for it | measure | FM-S1 |
| KG-090 | 1429 | Statement scheduling | Three things DT-S0's measurement met and nobody owns | measure | FM-S3 |
| KG-094 | 1505 | Statement scheduling | What DE costs work that never misses | measure | FM-S2 |
| KG-112 | 1762 | Expressions in `UPDATE ... SET` (BJ) | What it costs, measured at `e458e272` | measure | FM-S2 |
| KG-119 | 1832 | The scan row (BM) | A rejected scan row costs 27.4 ns after BT, and what is left of its fixed cost is what BT-R3 keeps | measure | FM-S1 |
| KG-120 | 1845 | The scan row (BM) | A recent row's visibility is not memoized | measure | FM-S1 |
| KG-121 | 1853 | The scan row (BM) | A step's first visible row of a statement takes the full path | measure | FM-S1 |
| KG-123 | 1859 | The scan row (BM) | The every-row `UPDATE` may still pay a few µs for BM-S2 | measure | FM-S1 |
| KG-133 | 1973 | The frame table's structure latch (DO) | The per-fetch holds are still the instance's one latch | measure | FM-S1 |
| KG-134 | 1985 | The frame table's structure latch (DO) | The scan ring's and the writeback's unpins, and `PageRef::MarkDirty`, still look the frame up by page id | measure | FM-S1 |
| KG-140 | 2016 | Per-core structures kept (BP) | A `cores = 1` every-row `UPDATE` runs 3-6 % slower since BQ joined BP's branch, cause not found | measure | FM-S3 |
| KG-167 | 2225 | Unique indexes (BX) | A unique build over string keys sharing their 32-byte prefix costs O(n²) entry visits | measure | FM-S4 |
| KG-174 | 2260 | Unique indexes (BX) | An `UPDATE` that walks its relation costs more server CPU since CG-S1 | measure | FM-S3 |
| KG-175 | 2291 | Unique indexes (BX) | Each `ON CONFLICT DO UPDATE` arm row re-runs `UpdateParsed`'s statement setup | measure | FM-S3 |
| KG-182 | 2327 | The query layer and the DML forms (BU) | Costs measured at BU's close, not cut | measure | FM-S4 |
| KG-187 | 2382 | The advisory optimizer, in the background (CA) | A pinned floor still costs a latched lookup per writer, per statement | measure | FM-S2 |
| KG-207 | 2589 | The join planner (CB) | A relation created and loaded after mount runs some join plans 12-30 % slower than one restored from a copy of the same data | measure | FM-S1 |
| KG-218 | 2677 | What a statement shape costs (DF-S1) | The cost columns cost a point read +0.44 us of server CPU | measure | FM-S2 |
| KG-227 | 2726 | Transactions and the read horizon (DF-S2) | Measured with DF-S3 and DF-S4, not apart | measure | FM-S2 |
| KG-234 | 2766 | Index and relation usage (DF-S3) | An index-served read pays +0.18 us of server CPU | measure | FM-S2 |
| KG-247 | 2828 | A row is one binding's (DI-S1) | DI's cost on a write is not resolved | measure | FM-S3 |
| KG-293 | 3208 | Captured plans (CX) | Point statements are 1.2 % to 2.0 % slower at CX's close than where CX opened, and the cost is DF-S1's | measure | FM-S2 |
| KG-321 | 3467 | Key sets (CU) | What the close did not measure | measure | FM-S4 |
| KG-330 | 3549 | A write found by a key (DU) | DU and DT were joined at a merge, and the joined tree was not measured | measure | FM-S3 |
| KG-346 | 3644 | Ordered walks (CV) | A reverse walk across many leaves is not measured | measure | FM-S1 |
| KG-356 | 3711 | Locking reads (DC) | A point `SELECT` without the clause reads 0.10 to 0.13 us slower at DC's close than at its opening | measure | FM-S2 |
| KG-362 | 3760 | The online index build (CI) | Every core pays the open-DDL resolution for a build's length | measure | FM-S4 |
| KG-395 | 3994 | The heap as data pages (DN) | A heap's one-row INSERT costs about 15 % more than a btree twin's | measure | FM-S3 |
| KG-403 | 4039 | The heap as data pages (DN) | A placement hint declined for its `min_key` is fetched again per insert | measure | FM-S2 |
| KG-425 | 4166 | The unasked index purge (DW) | Not explained | measure | FM-S5 |
| KG-434 | 4226 | A primary key over the Keystone (DR) | A relation whose key is one `int64` first column executes tests for the other key forms | measure | FM-S2 |
| KG-435 | 4238 | A primary key over the Keystone (DR) | The cost the close found on a multi-row load was offset, not found | measure | FM-S3 |
| KG-436 | 4245 | A primary key over the Keystone (DR) | The btree's walked `UPDATE` reads 5.9 % cheaper than at the commit DR opened from | measure | FM-S3 |
| KG-440 | 4281 | A primary key over the Keystone (DR) | A point read costs about 1 % more server CPU since EB | measure | FM-S2 |
| KG-441 | 4288 | A primary key over the Keystone (DR) | A string key's cost grows with the keys sharing its first 32 bytes | measure | FM-S4 |
| KG-442 | 4291 | A primary key over the Keystone (DR) | A write by a unique key is not measured above one core | measure | FM-S3 |

## 2. Rules

- **FM-R1.** `bench/README.md`'s five rules; every figure names `git
  describe --tags`.
- **FM-R2.** A figure is re-measured before it is chased: an entry whose
  delta is gone at the opening commit is struck with the results file that
  shows it.
- **FM-R3.** A placement effect is named as one only with a same-bytes copy
  as the null (BK's "baseline for the next run").
- **FM-R4.** A cut is built only for a located cost, and is weighed on the
  CRUD axes: read 45, update 25, insert 20, delete 10.
- **FM-R5.** The standing budget holds: 20 minutes a stage's measurement,
  about an hour the close's.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FM-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FM-Q0 | Is FM opened, and with what scope? | S0 on a host with a PMU; then the entries still standing, heaviest weighted cost first | (b) on the present hosts, without counters | - |
| FM-Q1 | The host. | the operator's: a machine where `perf` may read counters, named before S0; without one FM's S1 is a re-measurement only | - | - |
| FM-Q2 | Entries that are an accepted trade (KG-048, KG-218, KG-009, KG-002). | re-measured once and, if unchanged, moved to the owning spec as EW-Q3 does | (b) reopened | - |
| FM-Q3 | The scan queue BG left unbuilt (KG-002) and the per-fetch holds CW left (KG-133, KG-134). | the operator's: each was closed with nothing built on a measurement; FM re-measures their premise and proposes nothing new unless it moved | - | - |
| FM-Q4 | What is built. | at most the three heaviest located costs, each as a stage with its own A/B; the rest listed with their location for later orders | (b) every located cost | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FM-S0** | the re-measurement: every entry's cell run at the opening commit against the commit the entry names where it still builds, on FM-Q1's host | all of §1 | one results file: gone, standing, or not reproducible |
| **FM-S1** | the walk and the scan row | KG-001, KG-002, KG-008, KG-009, KG-010, KG-062, KG-119, KG-120, KG-121, KG-123, KG-133, KG-134, KG-207, KG-346 | each standing figure attributed to a function or to placement |
| **FM-S2** | the point statement's fixed cost | KG-094, KG-112, KG-187, KG-218, KG-227, KG-234, KG-293, KG-356, KG-403, KG-434, KG-440 | the sum of the entries against one point read's server CPU |
| **FM-S3** | writes | KG-090, KG-140, KG-174, KG-175, KG-247, KG-330, KG-395, KG-435, KG-436, KG-442 | attributed; KG-090's three items each given an owner |
| **FM-S4** | strings, joins, builds and the layer | KG-048, KG-167, KG-182, KG-321, KG-362, KG-441 | attributed |
| **FM-S5** | what no measurement explained | KG-013, KG-053, KG-425 | reproduced or struck |
| **FM-S6** | the cuts FM-Q4 allows, and the close | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FM does not do

- It sets no constant without a measurement and compares no v3 figure with a
  v2.x one.
- It does not re-run a closed milestone's close; it reads the entry's own
  cell.

## 6. What must be met first, and what waits for it

**Before FM**: every other order of this set that is opened, FE-S1 and FK-S1
above all. An entry may be re-measured earlier (S0) at any time; nothing is
built before the others close or are declined.

**FM before**: nothing.

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
