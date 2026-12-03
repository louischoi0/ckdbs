# Work order FM - costs measured and never located: the per-statement and per-row figures a close reported and nobody attributed

Status: **CLOSED NARROW 2026-12-01** (opened 2026-12-01 under auto gate, runner runs 1796139298410 and 1796140081542, worktree `wf-fm`; §7). Written 2026-11-29 (`instructions/v3.5.0/raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 17 of the seventeen written on that word;
`instructions/v3.5.0/known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 was
marked at writing**: each carried CLA's proposal; all five were marked at
opening under auto gate (§3, "Marks").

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
`instructions/v3.5.0/known-gaps-coverage.md`.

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
counted over its top-level entries, the number `instructions/v3.5.0/known-gaps-coverage.md` uses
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

### Marks (2026-12-01, run 1796140081542, worktree `wf-fm`, opening commit `5bb512ce6`)

Every mark below is **CLA's proposal, adopted under auto gate (runner run
1796140081542)**; none is the operator's word.

- **FM-Q1**: no host with counters was named, and the run's host has none:
  aarch64 under PRoot (a Fedora container on Termux), 4 of 10 CPUs in the
  session's affinity, load average about 20, `perf` absent, no
  `/sys/bus/event_source` device, no valgrind; installing a tool is a
  privileged command, refused. Adopted: **S1 to S5 are a re-measurement only**,
  as (a) says for the case with no such host, and no cost is attributed to a
  function.
- **FM-Q0**: opened. (a)'s first half (S0 on a PMU host) cannot be met; its
  second (the standing entries, heaviest weighted cost first) is kept. The
  host builds the engine only with an Android portability diff kept outside
  the tree (`$HOME/bench-runs/fm/android-host.patch`: `#if __ANDROID__`
  branches and the API-33 target, sha256 `1725a6aa...c5c3f`), so every
  binary FM measured is the opening commit plus that diff, never committed.
- **FM-Q2**: (a).
- **FM-Q3**: (a).
- **FM-Q4**: (a), bounded by §6: nothing is built before every other order
  of the set closes or is declined, and FC, FF, FG, FH, FI, FJ, FK and FL are
  written and not opened at `5bb512ce6`. **FM builds no cut**; S6 lists
  what was located with its owner.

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

### FM-S0 - the re-measurement (landed 2026-12-01, worktree `wf-fm`)

On `wf-fm` at the opening commit `5bb512ce6`
(`bench/v3.5.3/results-fm-s0-v3.5.3-258-g5bb512ce6.md`, driver
`tools/fm_s0.py`). **The host resolves no inter-commit entry**: a point
statement is about 350 us of server CPU here (PRoot's per-syscall cost; FX's
host read 6.6 us), and two servers of one binary differ by -7.6 % to -1.6 % a
statement, -2.3 % to +40 % a row and -35 % to +3.5 % a unique build. No older
commit was built (641 s a build, and the null is wider than every delta FM's
entries carry), so FM-R2's strike reaches no entry. Verdict per entry, read
at `5bb512ce6`:

| verdict | entries |
|---|---|
| **standing**, shown above the null | KG-008 as a path (a grouped fold 3.7 times the native fold a row; the factor carries the grouping's encode and probe as well as the frame, the frame's share not separated, the entry's PostgreSQL figure not re-measured), KG-167 (a unique build over keys sharing a 40-byte prefix grows as n^1.93) |
| **not resolved by its cell** | KG-346: the reverse walk over 15,000 rows (107 leaves) reads +0.7 % and -0.8 % against the forward walk in server CPU, which the rows' delivery dominates; at review, `ANALYZE`'s DB time on one scratch server read `rev` 9.6 % above `fwd` (8 interleaved runs each, no null), so the cell does not answer it |
| **not reproducible on this rig**: an inter-commit delta inside the null, no older binary | KG-001, KG-062, KG-094, KG-112, KG-119, KG-123, KG-140, KG-174, KG-218, KG-227, KG-234, KG-247, KG-293, KG-356, KG-435, KG-436, KG-440; and KG-395, within one commit (heap against btree INSERT +3.2 % on A, -1.9 % on C) |
| **not run at S0**: a rig of its own, left to its stage | KG-002, KG-009 (the reallocation's cost needs an arm that keeps the table), KG-013, KG-048, KG-053, KG-090, KG-120, KG-121, KG-133, KG-134, KG-175, KG-182, KG-187, KG-207, KG-321, KG-330, KG-362, KG-403, KG-425, KG-434, KG-441 (a read's and an insert's cost a key of the run; KG-167's cell shows only the run it rests on), KG-442 |
| **not a figure**: a kept trade in memory, no delta to take | KG-010 |

Suite: not executed in this stage; owed none - the stage adds no build input
(`bench/`, `instructions/`, `tools/*.py`, which no `ctest` cell runs), and the
opening tree `5bb512ce6` is byte-identical to `f5dffc257` (tree
`ac2b43976`), whose suite GB-S0 records as 5,730 of 5,730 (`ctest -LE
bs-nightly -j4`, Debug, run at `4cefe2534` plus GB-S0's files, which add no
build input). Overhead not
measured; measured at the milestone's close.

**Review** (`critics-developer`, one pass): every figure matched the raw
JSON; four verdicts claimed more than the run measured and were corrected
in place - KG-346 from "answered" to not resolved (the cell's CPU is the
rows' delivery; `ANALYZE`'s DB time on a scratch server read the reverse walk
9.6 % dearer, one rig with no null), KG-441 from standing to not run (only
KG-167's build cell ran), KG-008 narrowed to a path, KG-009 from "not a
figure" to not run (a CPU trade FM-Q2 (a) re-measures) - and the null was
widened to the build cells' -35 %. Applied after the run, so S0's figures are
the earlier driver's: the server class taken from `dk_close.Server` (an
`extra_conf` argument, default empty, no change to DK's runs), the views
rendered by their declared types (`kwp.render_value`), `sys.wait_stats` read
before and after the last run's window, and a settle before every timed
block, so the preload's log flush and a previous `DROP`'s reclaim stay out of
it (the review's candidate for `reject`'s and `updall`'s high modes).
Rejected: none.

### FM-S1 - the walk and the scan row (landed 2026-12-01, worktree `wf-fm`)

On `wf-fm` at `19e06ba24`, the opening commit's binary
(`bench/v3.5.3/results-fm-s1-v3.5.3-259-g19e06ba24.md`). Without counters
no figure is attributed to a function or to placement; each entry is read as
follows.

| entry | at S1 |
|---|---|
| KG-346 | **standing, measured**: a reverse filtered walk over 705 leaves takes 18.3 ms of DB time against the forward walk's 15.0 ms (+22 % on A, +20 % on C, 30 of 30 and 29 of 30 pairs; the null 4.6 %), about 4.3-4.7 us a leaf on this host; the rejecting filter only, no deep `OFFSET`; the place is not named |
| KG-207 | **not reproduced** in the restart form: a join over relations loaded in the run reads 0.79 to 1.23 times after a restart of the same file over 10 rounds with both phases on one CPU (median round 1.04 on A, 0.96 on C), no direction, a spread that does not exclude the entry's 12 %; the entry's restored copy not run |
| KG-001, KG-062, KG-119, KG-123 | not reproducible on this rig: the per-row cells spread 2.1 to 2.4 times over one cell's rounds on one arm (177 to 538 ns a row across `reject`, `fwdf`, `revf`), wider than every entry figure |
| KG-008 | standing as a path (S0); no function named |
| KG-002, KG-009, KG-120, KG-121, KG-133, KG-134 | not run: a second build of a rig (KG-002), a code change FM may not build (KG-009), a function's share with no profiler (KG-120, KG-121, KG-133, KG-134) |
| KG-010 | not a figure |

**An idle server burns 81 to 94 ms of CPU a second on this host** (read by
hand over five idle seconds, not archived), and the
driver's server-CPU figure counts it over a block's whole wall time - about
100 us of a point statement's 350 us - so the host's wall-time noise is CPU
noise here. `settle()`'s threshold lay below that burn and never settled (38
of 40 blocks at its limit in the re-run): the FM-S0 review's candidate (the
preload's work inside the window) is untested, neither refuted nor
confirmed; the driver now waits for less than 15 ms in 100 ms. `updall`'s
null fell from +12.0 % to -1.7 % with no cause shown.

**Review** (`critics-developer`, one pass): every figure matched the JSON;
eight claims corrected in place (a spread stated as 3 times was 2.4, the
walk's share of its statement's CPU, the `sys.ash` counts being the third
server's whole life rather than the window, KG-346's deep `OFFSET` not run,
KG-207's limits), and three driver defects fixed - `join_restart`'s phases
on two CPUs, a missing DB time appended as `None`, a special cell's result
not written until the next cell. Its warning that `settle()` recorded nothing
was taken: counted in the re-run, it showed the settle had never held, and
the refutation the first text claimed is withdrawn. Taken: the dispatch as
a table, `settle()` counting its give-ups. Rejected: renaming KG-346's
verdict - "standing, measured" is kept, as the entry's figure now exists and
the cost it names stands.

Suite: not executed; owed none, as at FM-S0 (no build input). Overhead not
measured; measured at the milestone's close.

### FM-S2 - the point statement's fixed cost (landed 2026-12-01, worktree `wf-fm`)

On `wf-fm` at `b6e6ab071`, the opening commit's binary
(`bench/v3.5.3/results-fm-s2-v3.5.3-260-gb6e6ab071.md`). The driver now also
reads each timed statement's own `sys.statement_stats` row: a point read is
103.9 us of `cpu_us` (ON_CPU by the engine's monotonic clock, not thread
CPU) a call against 381.0 us of the process's CPU, and its same-bytes null
is +0.5 % (the process figure's -1.0 % in this run, -7.6 % at FM-S0);
`update1`'s is wider on `cpu_us`, +8.9 % against +5.0 %.

**The sum the stage ends in**: KG-094, KG-218 (or KG-293, the same DF-S1
cost), KG-227, KG-356 and KG-440, by their own figures, are +0.66 to +1.42 us
of a point read - 3.1 % to 5.7 %, each a share of the read it was measured on
(20-33 us at DE, DF, CX and DC; 6.5-8 us at EB) - taken at different commits
and not shown additive. KG-234 (+0.18 us) is an index read's and
KG-112 (+0.25 to +0.70 us) a point `UPDATE`'s; KG-187, KG-403 and KG-434
carry no figure.

| entry | at S2 |
|---|---|
| KG-094, KG-112, KG-218, KG-227, KG-234, KG-293, KG-356, KG-440 | not reproducible on this rig: inter-commit deltas, no older binary built; the point cell's rounds range 75.6-108.5 us a call |
| KG-187, KG-403, KG-434 | not run: a rig of its own each (KG-434's tests need the forms dispatched apart to be priced, a change FM does not build) |
| KG-395 (FM-S3's) | **its direction seen, larger, on another twin**: a heap's one-row INSERT 128.5 us of `cpu_us` a call against its btree twin's 95.4 us, +35 % on A, +37 % on C, every heap round above every btree round; the nulls -2.4 % and -0.6 %. Not DN's twin (no secondary index, an issued key) and not interleaved (the btree cell's rounds ran before the heap cell's), so not a reproduction of the entry's +15 %; FM-S3 owns it |

**Review** (`critics-developer`, one pass, over S2 and FM-S1's addenda):
three conclusions overstated the run and were corrected in place - the sum's
denominator (KG-094, KG-218, KG-227, KG-293 and KG-356 were measured where a
point read cost 20-33 us, not 6.5-7, so the sum is 3 % to 6 % of each entry's
own read), what `cpu_us` is (ON_CPU on the engine's clock, a poll's time less
its booked waits, not thread CPU), and KG-395 (another twin and not
interleaved: its direction, larger, not a reproduction) - plus two small
figures, the settle row's reach (15 ms passes at once and no longer sees
residue below about 6 ms in 100 ms) and, for S1, a table split and the idle
burn stated as read by hand and unarchived. Proposed and not taken:
`shape_cost()` matching on the shape's text and dividing by `timed_calls`
(no mismatch is possible at this run's sizes; the driver stops, rather than
misreads, on a short count). Rejected: none.

Suite: not executed; owed none (no build input). Overhead not measured;
measured at the milestone's close.

### FM-S3 - writes (landed 2026-12-01, worktree `wf-fm`)

On `wf-fm` at `f7d1a2687`, the opening commit's binary
(`bench/v3.5.3/results-fm-s3-v3.5.3-261-gf7d1a2687.md`), every figure a
statement's own `sys.statement_stats` row, the two shapes of a cell
interleaved on one server.

| entry | at S3 |
|---|---|
| KG-395 | **standing, its sign reproduced on DN's twin** (interleaved, both with an index on `v`, named keys): a heap INSERT +25 % on A and +39 % on C, 8 of 8 rounds each (the run with the pinning fixed; the first run +29 %, +34 %), about twice DN's +15 % in proportion; **located no further than DN's close**: it logs 839.8 bytes a row against the btree's 563.1 at each shape's floor, consistent with the Keystone index's entry DN named; its CPU beyond that record not separated. The key read +4 %/+9 %, the UPDATE by key +10 %/+12 % (inside their rounds) |
| KG-090 | **each item given an owner**: (1) the co-located sessions' 5 ms p99 beside point `UPDATE`s - cause not attributed; a candidate owner, FZ's written order (not opened), whose subject is the run queue's wait (`docs/spec/sched.md`), to confirm or rule out (not run here); (2) the walked `UPDATE` that matches no row - **its log half gone, as the entry already said** (64 bytes a statement: a `TXN_BEGIN` and an end record, 32 bytes each; no leaf image; by the code as read a `TXN_COMMIT`, not EQ's end, since the walk holds its relation's `IX` across its pauses), **its time half standing and not located** (1.98 and 2.57 times the `SELECT` walk, 8 of 8 rounds each - DT-S0's 2.7 stands; the first run 1.44 and 1.65; not write fetches, which `sched.md` §3's look takes only for a qualifying row), owner `docs/spec/sched.md` §3's walked write; (3) the refusals under a pool a quarter of its relation - `docs/spec/eviction.md` §3.3, DX's drain and re-run (not run here) |
| KG-442 | **standing; its answers checked at `cores = 2`, its cost not measured**: two sessions racing one unique key, 8 rounds of 300 pairs - 4,720 committed increments, the row's `w` 4,720 (the first run 4,704 and 4,704); 2,400 inserts standing and 2,400 refused `AlreadyExists`, one per value. The sessions' cores were not recorded, so a race across two cores is not shown, and an insert pair shares a step, not a moment |
| KG-175 | not reproducible on this rig: upsert against point UPDATE 0.93 on A, 1.12 on C (the first run 1.05, 0.91) |
| KG-140, KG-174, KG-247, KG-435, KG-436 | not reproducible: deltas between commits, no older binary |
| KG-330 | not run: a paused keyed-write rig of its own |

The driver now reads a shape's figures as a delta of `sys.statement_stats`
over the block (a single-row named `INSERT` shares its shape with the
multi-row preload), and gives a paired or raced cell no sampled last run:
S3's file says so in place of a `Waits (last run)` section. The review found
`paired()` pinning each arm only at its turn, so from round 1 the round's
first arm shared its CPU with the idle other arm; fixed in the driver after
the run (both arms pinned at the round's head, as `main()` does) and the four
cells run again (`s3b.json`); the verdicts above are that run's, and the first
agrees in every direction.

**Review** (`critics-developer`, one pass): every figure matched; fixed - the
pinning above, the null range (-7.9 %, not -4.4 %), a `log_bytes` paragraph
the data contradicted, the 64 bytes' record (a begin and a `TXN_COMMIT` by
the code as read, not EQ's end: the walk holds `IX`), the walk's time
wrongly put on write fetches (`sched.md` §3 takes a leaf for writing only for
a qualifying row), the refusal rule (`txn.md` §5 refuses a session's first
four losses in a row), a `--k-race` bound; toned down - KG-395 "partly
located" to located no further than DN's close, KG-442 to its answers
checked and its cost not measured, KG-090 (1)'s owner to a candidate.
Proposed and not taken: recording each race session's core (a further cell),
one helper for the round's pinning (three call sites, two of them alike).
Rejected: none.

Suite: not executed; owed none (no build input). Overhead not measured;
measured at the milestone's close.

### FM-S4 - strings, joins, builds and the layer (landed 2026-12-01, worktree `wf-fm`)

On `wf-fm` at `2e1731e78`, the opening commit's binary
(`bench/v3.5.3/results-fm-s4-v3.5.3-262-g2e1731e78.md`).

| entry | at S4 |
|---|---|
| KG-441 | **standing on an insert, reproduced**: a `varchar(64)` primary key whose keys share a 40-byte prefix takes an insert +434/+481 us over distinct keys at a run of 256 and +2,561/+2,708 us at 2,048 (6 of 6 rounds each), about linear in the run, 1.3 to 1.9 us a key here; **a read by the whole key shows no such growth** (+31/-13 us at 256, +70/+19 us at 2,048, inside the read's own null of up to 31 %), the candidate the hashed home answering an autocommit read before the index (`heap-and-tuple.md` §3.1c), not checked; not located |
| KG-167 | standing (FM-S0: a unique build over a shared prefix grows as n^1.93) |
| KG-321 | **its DELETE measured on its own**: by the tuple key 0.83/1.05 times the UPDATE by the same key; by a list of ten 2.03/2.16 times one point UPDATE (6 of 6), at one core; the Cabin set, a join's inner step and `cores` above 1 not run |
| KG-048 | not reproducible: a delta between commits, no older binary |
| KG-362 | not run: a two-core rig with an online build on one core |
| KG-182 | not run: a list of designs with no figure to re-take |

Suite: not executed; owed none (no build input). Overhead not measured;
measured at the milestone's close.

**Review** (`critics-developer`, one pass): the cells and every figure
checked; fixed - two nulls off by 0.1 point, a column of floors labelled as
calls, the string read's own null added (-18.5 % and -30.8 %, so the read's
differences are inside it), the insert's growth restated as a slope between
the sizes (1.19 and 1.24 us a key of the run, 130 to 163 us left at a run of
none); taken after it - `delete_key` building the 7k ids it uses rather than
12k. Rejected: none.

### FM-S5 - what no measurement explained (landed 2026-12-01, worktree `wf-fm`)

On `wf-fm` at `096a5c12e`, the opening commit's binary
(`bench/v3.5.3/results-fm-s5-v3.5.3-263-g096a5c12e.md`). The stage ends in
"reproduced or struck"; none of the three is either.

| entry | at S5 |
|---|---|
| KG-425 | **not reproduced**: DW's own two-core mix with the driver on ran 13 passes in 120 s, one or two between samples 7 to 12 s apart from the first on, each reading about 60,000 entries - no fall, the rate one in about nine seconds from the start, so a fall from one a second cannot show; not struck, the entry's host being the one it was seen on |
| KG-013 | not run: DH's A against B, two older binaries |
| KG-053 | not run: AT's `f6f2073` against `df8cc5f`, two older binaries, an eight-core cell |

`tools/dw_close.py` takes `--server-cpus` and `--writer-cpu-base` (its
defaults unchanged), so its mixes run on a host with fewer CPUs.

Suite: not executed; owed none (no build input). Overhead not measured;
measured at the milestone's close.

**Review** (`critics-developer`, one pass, over S5 and the ten notes FM
appended to `known-gaps.md`): every figure matched; fixed - the samples'
spacing (7 to 12 s, not 10-11), a help text that hid that `--server-cpus`
reaches `part1` too, three notes (KG-167's 80 times without its key-length
caveat, KG-441's garbled candidate, KG-442's missing results path); taken
after it - the results file now says why the candidate's regime is never
entered here (the writes set the pass rate at a fifth of the live entries).
Rejected: none.

### FM-S6 - the cuts and the close (closed narrow 2026-12-01, worktree `wf-fm`)

**No cut is built.** FM-Q4 (a) allowed at most three, and §6 bars any before
every other order of the set closes or is declined; FC, FF, FG, FH, FI, FJ,
FK and FL are written and not opened. The costs FM located - as far as a host
with no counters locates anything: a shape and a size, never a function -
with the document that owns each:

| entry | what FM read, at `5bb512ce6` | owner |
|---|---|---|
| KG-395 | a heap's one-row INSERT +25 % to +39 % of its btree twin's `cpu_us`, and 276 bytes more log a row (the Keystone index's entry) | `docs/spec/heap-and-tuple.md` §3.1b (DN) |
| KG-090 (2) | a walked `UPDATE` matching no row 2.0 to 2.6 times the `SELECT` walk | `docs/spec/sched.md` §3 |
| KG-346 | a reverse walk +20 % to +22 % of DB time over 705 leaves | `docs/spec/index.md` IX8c, `parser-v2.md` I11 (CV) |
| KG-441 | an insert by a string primary key about 1.2 us a key of its shared-prefix run (this host) | `docs/spec/heap-and-tuple.md` §3.1b (DR's key over the Keystone), a limit it states |
| KG-167 | a unique build over a shared prefix as n^1.93 | `docs/spec/index.md` §10.2 (BX-R7) |
| KG-008 | a grouped fold 3.7 times the native fold a row, the grouping's own work included | `docs/spec/aggregate.md` §1 (EH's bytes fold) |

**FM-Q2 (a)**: none of KG-002, KG-009, KG-048 and KG-218 was re-measured
unchanged (not run, or not reproducible here), so none is moved to its spec;
they stay in `known-gaps.md`. Ten entries carry FM's reading there (KG-008,
090, 167, 207, 321, 346, 395, 425, 441, 442); the rest are read in this log
and unchanged in the file.

**The close measurement: not run, and owed none of the usual kind.** FM
changed no build input - its commits are `bench/`, `docs/`, `instructions/`
and `tools/*.py` - so the engine at its close is the opening commit's engine
byte for byte, and an A/B of the milestone's code change would set a binary
against itself. Measurement and build time over the milestone: about 47
minutes of the 80 (one 641 s build, the stages' runs and smoke runs).

**Suite**: not executed by FM. The tree at the close, `origin/dev` merged in
at `ecf2850e1`, has the build inputs of `7acb8e0ea` byte for byte (GB-S1),
whose suite reads 5,733 of 5,733 (`ctest -LE bs-nightly -j4`, Debug).

**Why narrow**: FM-Q0 (a)'s host with counters was not had, so S1's, S3's
and S4's "attributed" is met by no entry (S2's sum is given; S3's owners are
given, KG-090 (1)'s a candidate), and S5's "reproduced or struck" by none of
its three; no older commit was built, so no inter-commit entry is reproduced
or struck (18 read inside the null - 17 at S0, KG-048 at S4 - and KG-013 and
KG-053, two older binaries each, not run); KG-009 and KG-182 and several
cells (KG-002, 120, 121, 133, 134, 187, 330, 362, 403, 434) were not run.
What closed: two entries measured where they said unmeasured (KG-346,
KG-321's DELETE), KG-442's answers checked at `cores = 2` (its cost not
measured, a race across two cores not shown), KG-090's items owned, KG-395,
KG-441 and KG-167 reproduced, KG-207 and KG-425 not reproduced on this host.
Superblock unchanged (43): no version raised.

**Review** (`critics-developer`, one pass over the close): fixed - two
owners' sections (KG-441's limit is `heap-and-tuple.md` §3.1b, KG-008's fold
`aggregate.md` §1), KG-442 overstated as measured in three files, and "Why
narrow" made to name each stage's own end against §4. Rejected: none.
