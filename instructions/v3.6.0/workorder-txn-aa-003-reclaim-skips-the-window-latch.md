# Work order TXN-AA-003 - `Reclaim` returns before the window latch when the floor cannot move: the window's hold that TXN-AA-001's spin cannot cover

Status: **OPEN 2026-12-05 (Q0 (b), CLA's proposal, adopted under auto
gate, runner run 1796476290351); S0 and S1 landed; S2, the close,
stopped 2026-12-05 on a measured regression in the overhead A/B
(§7c, KG-526).**
Written by CLA in a Claude
Code session on worktree `c02-milestone-orders` from `5a2715905`
(`origin/dev`, `v3.6.11-75-g5a2715905`), documents only, on the operator's
words of 2026-12-05, given in Korean and rendered here: *"Look at the C02
report on dev now and create milestones appropriately."* **Nothing was
built, run or measured.** Inside this file `S0`, `R1`, `Q1` are
`TXN-AA-003-S0`, `-R1`, `-Q1`.

**Follows TXN-AA-001** (`workorder-txn-aa-001-what-a-contended-row-waits-for.md`,
open, S0 landed, S1 not built at `v3.6.12`). TXN-AA-001's H1 reads the
window latch's wait as a reactor's sleep and wake, and names its own
refutation: *"the window's wait stays above 20 us (then the hold is long:
`Reclaim`)"*. The C02 research record found that hold long and frequent,
so TXN-AA-001-S1's spin gains nothing on the window unless the hold is
first made rare (`c02-engine-levers-2026-12-05.md` §4.3, LATCH-1 and
WINDOW-1). This order takes that next step on the same hypothesis; it does
not change TXN-AA-001's stages.

**Source**: the research record's lever WINDOW-1 (§4.3), verdict confirmed,
0.05 to 0.20 ms of the 5.25 ms cycle; "no spec decision was found"; nothing
owns `Reclaim`'s call rate.

Tags: as WAL-AD-002's; `[source-read]` at `5a2715905`, where every line
cited here reads as at `90716c791`.

## 0. What TXN-AA-003 is

The undo purge's horizon source runs `Reclaim()` and then reads `Floor()`
(`include/kds/txn/manager.hpp:340-343`), at every undo tail growth
(`src/txn/undo_log.cpp:68-79`, `:93-97`). `Reclaim` takes the window latch
(`src/txn/instance_visibility.cpp:375-382`) and walks the map twice while
a view is live (`:375-438`). `[measured]`, record §4.3: about 872,000
passes a 600 s window instance-wide, 1,450 a second, not the "few times a
second" TXN-AA-001-S0 assumed; 2,676,565 window waits of 108.8 µs each in
rep 1; the hold about 65 µs by the burst reading.

`[design]` `Reclaim` reads `FloorCandidate()` and returns, before the
latch, when the candidate is less than G ids above the current floor. G = 1
is exact and skips about three quarters of the passes; the record's
estimate needs G of 16 to 64. A floor lower than it could be is always
safe: it keeps more of the window, never less, and the pass itself is
unchanged.

## 1. What must be shown before it is built

- **The idle burn's termination** (`src/txn/manager.cpp:650-664`): the
  comment there says a burn terminates because `Reclaim` runs after it and
  drains the window. A skip that leaves the window undrained when the
  candidate rose by fewer than G ids would leave the gate open and every
  idle core burning again on its next tick - a superblock carve and a sync
  a tick. The burn's own call must reclaim unconditionally, or the
  argument restated for G.
- **Every caller of `Reclaim`** - `PublishCommit`, an attach, the burn, the
  horizon source - and which of them may skip.
- **`Floor()`'s readers**: a skipped pass leaves the floor where it was;
  every reader must already accept a floor older than the candidate
  (`docs/spec/txn.md` §4.1).

## 2. The hypotheses `[design]`

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | Under C02's load a G of 16 to 64 skips nine tenths or more of the horizon source's passes | a counter of passes taken and skipped, a spike (R2) | fewer than three quarters skipped at G = 64 |
| H2 | The window latch's waits a transaction fall by half or more | `contention_window_wait_us` and waits, `sys.meta` deltas, A/B | waits a transaction inside A's spread |
| H3 | No idle instance burns without end | the suite's idle cells; a cell that stops commits with cores attached and counts burns | burns past one an attached core after the commits stop |
| H4 | No reader's answer changes | the full suite, the simulator's corpus | any failure |

## 3. Rules

- **R1. Behind a setting that defaults to today's behaviour**, as
  TXN-AA-001's switches are: G = 0 is today's every-pass reclaim (Q1).
- **R2. A counter a stage needs** is landed only if it is a `sys` view
  column under `docs/rules/rules.md` §3a (no record waits, off collects
  nothing); otherwise it is a spike.
- **R3. The burn's argument is a proof before the build** (S0).
- **R4. The C02 A/B's method is the operator's** (`CLAUDE.md`), asked at
  the close; with TXN-AA-001-S1 built, the A/B reads WINDOW-1 alone and
  with LATCH-1 (the record: LATCH-1's window part is zero or negative
  without it).
- **R5. Landing** is `rule-dev-branch.md`'s; overhead measured once at the
  close.

## 4. Items for the operator (TXN-AA-003-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only; (b) through the close | (b) | (b): CLA's proposal, adopted under auto gate (runner run 1796476290351), 2026-12-05 |
| Q1 | G's form | (a) a setting, default 0 (today); (b) a constant | (a), until the close reads a value; a default moves only on the operator's word | (a): CLA's proposal, adopted under auto gate (runner run 1796476290351), 2026-12-05 |
| Q2 | Which callers may skip | (a) the horizon source only; (b) every caller but the burn and an attach | (a): it is the 1,450-a-second caller the record measured; the others are rare and carry the termination and attach arguments | (a): CLA's proposal, adopted under auto gate (runner run 1796476290351), 2026-12-05 |
| Q3 | The close's measurement | (a) C02 A/B, method the operator's; (b) the suite and the counters only | (a) | (a), method `DEV-GATED`, one rep an arm of 240 s ramp-up + 240 s window (the scenario's 120 s + 600 s cut to the close's 80 minutes, as WAL-AD-002-S1's), three arms: the opening commit, the closing commit at G = 64, the closing commit at G = 0 (the overhead arm); the G = 16 arm cut: CLA's proposal, adopted under auto gate (runner run 1796478002484), 2026-12-05 |
| Q4 | S0's H1 reading (added at S0): a spike run at C02 at S0, or the record's counters | (a) a spike at S0; (b) no run at S0: the record's counters, which cannot read H1 (§7a.4), and H1 read by S1's counter in S2's run | (b): the spike needs a release build and a C02 cell of 600 s a rep with uncommitted instrumentation, past S0's 25 minutes, and S2's run reads the same quantity from a landed counter | (b): CLA's proposal, adopted under auto gate (runner run 1796476290351), 2026-12-05 |
| Q5 | The skip's predicate (added at S0) | (a) the order's: the candidate below the **floor** + G; (b) the candidate below the **last pass's candidate** + G | (a) for S1, with a counter of the passes that leave the floor pinned below the candidate (§7a.5); (b) only if S2 reads H1 refuted by pinned passes | (a): CLA's proposal, adopted under auto gate (runner run 1796476290351), 2026-12-05 |

## 5. Stages

Three stages: a small milestone, tagged at its close when `dev` is merged
into `main` (no tag from `dev`).

| stage | what | gate |
|---|---|---|
| **S0** | The census and the proof: every `Reclaim` caller, the burn's termination under Q2, `Floor()`'s readers; H1 read by a spike at C02 if the operator allows a run, else by the record's counters | documents only; review |
| **S1** | The skip behind the setting (Q1), the counter if R2 admits it, `txn.md` §4.1's reclamation text and `manager.hpp`'s comment restated, H3's idle cell | review; full suite |
| **S2** | The close: H2 by Q3, overhead A/B (`ck-tester`, `build-release`), KG entries | the close's suite |

## 6. What TXN-AA-003 does not do

- It does not build WINDOW-2's latch-free commit lookup (a spec change and
  AN-Q3, the operator's) or WINDOW-3's burn threshold.
- It does not build or change TXN-AA-001-S1's spin.
- It moves no default, hard invariant or superblock version.

## 7. What must be met first

- The operator opens the order. Nothing else precedes S0; S2's paired
  reading with LATCH-1 needs TXN-AA-001-S1 built, and without it reads
  WINDOW-1 alone.

## 7a. S0 - the census and the proof

Read on `wf-txn-aa-003` at `88c62d407` (`v3.6.13-23-g88c62d407`),
documents only; every line below is `[source-read]` at that commit unless
tagged otherwise. The order's cited lines moved: the horizon source is
`include/kds/txn/manager.hpp:344-347`, the burn's comment and call
`src/txn/manager.cpp:664-678`.

### 7a.1 Every caller of `Reclaim`

`InstanceVisibility::Reclaim()` (`src/txn/instance_visibility.cpp:375-438`)
has four callers in the engine (tests call it directly as well:
`tests/instance_visibility_test.cpp`, `tests/visibility_test.cpp:139`,
`tests/catalog_test.cpp:2023`, `tests/fu_premise_cells_test.cpp:149`;
`sim/` calls it nowhere):

| caller | where | rate | may skip under Q2 (a) |
|---|---|---|---|
| an attach (the manager's constructor) | `include/kds/txn/manager.hpp:327` | once a core a mount | no: at mount the floor is raised from 0 to the post-recovery high-water by this pass (AN-R8); a skip would leave every pre-restart row read as a live writer's. On a mount's first attach the floor is 0 and the candidate the high-water, so the floor predicate would not skip it; a later core's attach can meet a floor already at the candidate and would be skipped. It stays unconditional by construction |
| `PublishCommit` | `src/txn/instance_visibility.cpp:350-352` | gated already: only when the window reaches `reclaim_at_`, which the last pass set to `max(1024, 2 x` the entries it left`)` (`:436`) - 512 or more commits after it, and more than 1,024 when it left more than 1,024 (a pinned floor); commits racing past the threshold before the pass resets it may each run one | no: rare, and it is what bounds the window under commits |
| the idle burn | `src/txn/manager.cpp:678` | once per burn, at most one per attached core per drain | no: carries the termination argument (§7a.2) |
| the undo purge's horizon source | `include/kds/txn/manager.hpp:344-347`, called by `UndoLog::ReclaimSettledPages` (`src/txn/undo_log.cpp:68-79`) from `TailFor` at every undo tail growth (`:97`) only | `[measured]` by the record §4.3: about 1,450 a second instance-wide at C02 | **yes** - the one caller that skips |

The burn's comment (`src/txn/manager.cpp:664-672`) says the window shrinks
"from `PublishCommit` and from an attach, and from nowhere else"; the
horizon source is a third shrinking caller the comment omits. The
omission is harmless to the argument (a pass it does not count only drains
more), and S1 restates the comment.

### 7a.2 The burn's termination under Q2 (a) - the proof (R3)

The argument at `src/txn/manager.cpp:664-677` needs one fact: **after a
burn raises a core's cursor, a full pass runs**, so that after at most one
burn per attached core the candidate passes every window entry, the window
drains below `kBurnWindowThreshold` (4,096, `include/kds/txn/manager.hpp:913`)
and the gate at `src/txn/manager.cpp:653` closes. **The proof below is
"no worse than today", not a termination proof**: today's argument holds
only while no live snapshot sits below the window's commits (step 4).

1. Under Q2 (a) the skip is confined to the horizon source's call; the
   burn calls the unconditional `Reclaim()` at `:678` as today. The pass
   that follows each burn is therefore unchanged.
2. A skip can open a burn today's code would not: the burn's gates are
   the core's idleness (its own cursor unmoved since the previous tick),
   `PinsFloor`, and the window's size, and a skipped horizon-source pass
   leaves the window larger by the entries with ids in `[floor,
   candidate)`. Under the floor predicate (Q5 (a)) that range spans fewer
   than G ids **for the values the check read** (both reads are outside
   the latch, so a concurrent pass may have moved either), and ids are
   unique, so fewer than G entries. At G = 64 against a gate of 4,096 that
   is under 1.6 % of the threshold.
3. A burn so opened is a burn like any other: its own pass is
   unconditional (step 1), so it ends as today's burns end.
4. **Today's own gap, unchanged by the skip** (KG-525): an entry committed
   after the oldest live snapshot pins `reachable`
   (`src/txn/instance_visibility.cpp:401-405`). With 4,096 or more such
   entries held by an old snapshot while the commits stop, a burn's pass
   cannot drain the window, the next idle core with the lowest cursor pins
   the floor, and the idle cores burn in turn on their drain ticks until
   the snapshot ends (for an explicit transaction, at most
   `txn_lifetime_ceiling_ms`). Unrun; review reading, confidence medium.

So under Q2 (a) the skip adds no burn that today's code would not end, for
any G. H3's idle cell (S1) is the check, with a variant holding a `READ
ONLY` snapshot that reads KG-525's case rather than gating on it.

### 7a.3 `Floor()`'s readers

A skipped pass changes nothing at all: neither the window nor the floor
nor `reclaim_at_`. Every reader therefore sees a state some earlier pass
left, which is a state every reader accepts today between two passes.
The readers, and what an older floor costs each:

| reader | where | on a floor lower than the candidate |
|---|---|---|
| `ReadView::Visible` | `include/kds/txn/read_view.hpp:111-114` | an id in `[floor, candidate)` misses the floor branch and is answered by `LookupCommit`, which still holds its entry (the entry is erased only by the pass that raises the floor past it, `src/txn/instance_visibility.cpp:407-414`). Same answer, one latched lookup more |
| `LookupCommit` | `src/txn/instance_visibility.cpp:356-368` | reads the window and the floor under one hold; both are unchanged by a skip, so AN-R12's whole-or-nothing reading holds |
| `ResolvedForEveryReader` | `src/txn/manager.cpp:887-913` | as `Visible`: the window answers the ids the floor no longer does; a retire waits for its commit LSN against the horizon. Costs a later retire (space), never an answer |
| `SettlementNow` and the catalog's delete-mark sweep | `src/txn/manager.cpp:881-885`, `src/server/command_dispatcher.cpp:12798-12799` | the sweep runs when the settlement (floor, horizon, pending-commit bound) or the mark count changes; a floor that stays put defers only what the floor alone would have released, until a term moves, and an id the floor has not passed is still judged through the window |
| the undo purge's horizon | `include/kds/txn/manager.hpp:346`, `src/txn/undo_log.cpp:74-77` | a page is recycled when its newest writer is below the floor; a floor up to G - 1 ids lower keeps at most the pages whose newest writer lies in that range, until the next pass. Space, not an answer |

`docs/spec/txn.md` §4.1 states the condition every reader rests on: the
floor is a trx id below which every transaction is resolved and no id will
be issued again, read live, with the window and the floor read together
under one hold. A floor below the candidate satisfies it (every id below
a lower floor is below the higher one); `txn.md` §4.1 already admits a
floor below the candidate ("reclamation never raises the floor past a
commit some live or future snapshot cannot see", the undo purge's
paragraph; the pinned pass, `src/txn/instance_visibility.cpp:393-405`),
though its definition paragraph calls the floor "the minimum issue cursor
over attached cores", which S1's restatement corrects.
**Not `[quiet-wrong]`**: no reader's answer depends on which of two
consistent (window, floor) pairs it reads.

### 7a.4 H1 - what the record's counters can and cannot read (Q4 (b))

The record's counters (`undo_pages_recycled`, window waits) count passes
and waits; none counts the candidate's distance from the floor at a pass,
so **H1 is not readable from them: unverified**, read by S1's counter in
S2's run (Q4 (b)).

Estimate: under the floor predicate, at C02's rates the skip share of the
horizon source's calls is about `1 - 394 / (1,450 x G)` while the floor
tracks the candidate - 0.73 at G = 1 (the record's "about three quarters"),
0.98 at G = 16, 0.996 at G = 64 (basis: the candidate is the pinning
core's cursor, which moves about 394 ids a second, the record's verifier
correction (4), `bench/v3.6.12/archive/c02-engine-levers-2026-12-05/latches.verdict.json`,
against 1,450 calls a second, record §4.3 - not the instance's 3,150
transactions a second, which spread over every core's block; the floor
moves only at a pass, so a pass is due once the candidate has gained G
ids, about `G / 394` s, in which `1,450 x G / 394` calls arrive;
confidence: low - the 394 is one reading, and the candidate moves in jumps
when the pinning core changes).

### 7a.5 A premise the estimate rests on: the floor tracks the candidate

`[source-read]` A pass raises the floor to `reachable`, not to the
candidate: an entry below the candidate whose commit is above the horizon
(the oldest published snapshot, capped by every pending commit's marker)
pins the floor at its own id (`src/txn/instance_visibility.cpp:393-405`).
While the floor is pinned more than G ids below the candidate, the floor
predicate never skips, however little the candidate moved. How often a
C02 pass ends pinned is **unverified**: it depends on how often a
transaction with an id below the slowest core's cursor commits after the
oldest live snapshot, which per-core id blocks (`txn.md` §4.2) make
unreadable from the source. The record's verifier reached the same
reading: "A long-lived view pins reachable below the candidate, the gate
then never skips and behaviour is today's (no regression, no gain)"
(`bench/v3.6.12/archive/c02-engine-levers-2026-12-05/latches.verdict.json`,
WINDOW-1's verdict); H1a states it as a falsifiable hypothesis.

`[hypothesis]` H1a: under C02 fewer than one pass in ten ends with the
floor pinned more than 64 ids below the candidate. Refuted by: S1's
counter of pinned passes reading one in ten or more in S2's run. If
refuted, H1 is refuted by structure, not by G, and Q5 (b) - skip while
the candidate is less than G above the **last pass's candidate** - is the
next form: equally safe (any skip is, §7a.3), it skips pinned passes too,
and its cost is that a pinned floor the horizon has since released waits
for the candidate to gain G ids or for the next `PublishCommit` pass
(once the window reaches `max(1,024, 2 x` what the last pass left`)`,
§7a.1) to rise. Q5 (a) is built first because it is the
order's design, it needs no state beyond the floor, and its idle behaviour
is the plain one in §7a.2.

### 7a.6 What S1 builds, as S0 leaves it

- The skip in the horizon source's call only (Q2 (a)): `Reclaim` stays
  unconditional; a second entry taking G returns before the latch when
  `G != 0 && FloorCandidate() < Floor() + G` - the `G != 0` test first,
  because the two reads are unordered and outside the latch, so without it
  a pass raising the floor between them would skip at G = 0 (R1, Q1 (a)).
- Counters, if R2 admits them as `sys` view columns: horizon-source passes
  taken, skipped, and passes ending pinned more than G ids below the
  candidate (H1, H1a).
- `txn.md` §4.1's reclamation text and the comments at
  `include/kds/txn/manager.hpp:328-343` and `src/txn/manager.cpp:664-677`
  restated (the third shrinking caller, the skip).
- H3's idle cell: commits stop with two or more cores attached and the
  window above the burn threshold; burns counted, one an attached core at
  most; and a variant holding a `READ ONLY` snapshot across the stop,
  which reads KG-525 and is not a gate.

## 7b. S1 - the skip behind `reclaim_skip_ids`

Built on `wf-txn-aa-003` from `6a0ea8972`; `[source-read]` at S1's commit.

- **The setting** (Q1 (a), R1): boot key `reclaim_skip_ids`, an id count,
  default 0, refused above 2^48 - 1 (`Expeditor::Config`), handed to the
  instance visibility in `Expeditor::Open` right after it is built, before
  any core attaches (`InstanceVisibility::SetHorizonReclaimGap`). Named by
  the quantity, as `kds.conf.sample`'s neighbours are; no existing setting
  expresses it.
- **The skip** (Q2 (a), Q5 (a)): `InstanceVisibility::HorizonReclaim()`,
  the horizon source's whole body (`include/kds/txn/manager.hpp`'s
  `SetHorizonSource` lambda). G read first; at G = 0 it is `Reclaim()`
  then `Floor()`, as before. At G > 0 it reads the floor, then the
  candidate, both unlatched, and returns the floor read when the candidate
  is below it or fewer than G ids above it. `Reclaim()` is unchanged and
  is what the attach, `PublishCommit` and the burn call.
- **The counters** (R2): three contention tallies, per-core relaxed
  words read by `sys.meta` (`docs/rules/rules.md` §3a: a wait-free word a
  core writes, no switch, consumed by whoever reads the view):
  `contention_horizon_reclaims`, `_skipped`, `_pinned` - a pass that ended
  with the floor more than G ids below the candidate it read (at G = 0,
  any pinned pass). H1 reads `skipped / (reclaims + skipped)`, H1a
  `pinned / reclaims`, both in S2's run.
- **Restated**: `docs/spec/txn.md` §4.1 (the floor's definition now names
  the candidate and the pinned pass; the undo purge's paragraph the skip,
  the callers that never skip, and that a pinned floor never skips),
  `docs/spec/client-manual.md`, `manual/server/server.md`,
  `kds.conf.sample`, the comments at the horizon source and the burn.
- **Cells** (`tests/instance_visibility_test.cpp`): G = 0 parity against
  `Reclaim`; the skip with the window latch held by the test (an answer
  within 5 s is the proof the skip took no latch) and the pass at G; the
  pinned count with a live snapshot; **H3**: two attached cores, the
  window 4,608 entries, the commits stopped, G = 2^48 - 1 (so a burn whose
  pass could skip would drain nothing) - at most one burn a core in 10
  ticks, gate shut; **KG-525's variant** (not a gate): a snapshot held
  across the stop reads 18 burns in 10 ticks on 2 idle cores
  `[measured]`, and at most 2 once it ends.

## 7c. S2 - the close's measurement

Run on `wf-txn-aa-003` at `694c0c395` (`v3.6.16-6-g694c0c395`, no build
input differing from `0dc3059d0`), `DEV-GATED`, C02 240 s + 240 s a rep;
results `bench/v3.6.16/results-txn-aa-003-close-v3.6.16-6-g694c0c395.md`.

- **H1 holds**: 96.6 % of the horizon source's passes skipped at G = 64.
- **H1a refuted**: 87.1 % of the passes run at G = 64 ended pinned more
  than 64 ids below the candidate (41.7 to 44.2 % at G = 0). H1 held
  regardless, so Q5 (b) is not needed for H1; it would reach at most the
  3.4 % of passes left.
- **H2 holds**: against the same binary at G = 0, window waits a
  transaction -77.7 % (1.425 -> 0.318), window wait -89.7 % (119.0 ->
  12.2 µs); NOPM +0.4 %. C02's bound is commit flush and row locks.
- **The overhead A/B reads a regression**: the closing commit at G = 0
  against the opening commit, NOPM -6.4 % and -4.7 %, server CPU a
  transaction +4.9 % and +4.1 % in two pairs (the second ordered closing
  arm first); cause unread, the source gives it no mechanism (KG-526).
  The close stops on it: no merge to `dev`, no row moved to closed.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-05, not opened

- Written from `c02-engine-levers-2026-12-05.md` §4.3 on
  `c02-milestone-orders` from `5a2715905`, documents only; the cited lines
  re-read at `5a2715905`.

### TXN-AA-003-S0 - landed 2026-12-05

- [opened] Order opened under auto gate (runner run 1796476290351) on
  `wf-txn-aa-003` from `88c62d407`; Q0 (b), Q1 (a), Q2 (a), Q4 (b), Q5 (a)
  marked as CLA's proposals adopted under auto gate.
- [verified] §7a: four engine callers of `Reclaim`, only the horizon
  source skips; no `Floor()` reader's answer changes under a skipped pass
  (not `[quiet-wrong]`); the skip adds no burn today's code would not end.
- [hypothesis] H1a (§7a.5): fewer than one C02 pass in ten ends with the
  floor pinned more than 64 ids below the candidate; read by S1's counter
  in S2's run. H1 unverified: estimate 0.98 skipped at G = 16 (§7a.4).
- [error] KG-525, from before this order: an old snapshot can keep the idle
  burn running while the commits are stopped (source reading, unrun).
- Review (`critics-developer`): six factual fixes applied in the text
  (§7a.4's rate 394 ids/s, not 3,150 TPS; `PublishCommit`'s cadence;
  the attach row; the sweep's settlement terms; the `txn.md` citation;
  one line number); findings 1 to 4 applied (KG-525 and §7a.2's "no worse
  than today" reading, the `G != 0` guard, the verdict's citation, step
  2's contradiction); finding 5 (repeated auto-gate wording in the marks)
  rejected: the run's instruction requires each mark to name it.
- Documents only: no build, no suite run (a docs-only change, `CLAUDE.md`
  "Never push"), no measurement; overhead measured at the close.

### TXN-AA-003-S1 - landed 2026-12-05

- [implemented] `reclaim_skip_ids` (default 0, today's behaviour) and
  `InstanceVisibility::HorizonReclaim`, the horizon source's pass, which
  returns before the window latch while the candidate is fewer than G ids
  above the floor; `Reclaim` unconditional for the attach, `PublishCommit`
  and the burn (§7b). Three `sys.meta` contention tallies for H1 and H1a.
- [verified] H3 in-process: at G = 2^48 - 1, two idle cores, window 4,608,
  at most one burn a core in 10 ticks and the gate shut.
- [measured] KG-525 reproduced in-process: 18 burns in 10 ticks on 2 idle
  cores with an old snapshot held, at most 2 after it ends (not a gate).
- Review (`critics-developer`): no correctness defect; four comment errors
  fixed in place (the race's direction, `MaybeBurnIdleBlock`'s name, the
  set site `Expeditor::Open`, G = 2 in the parity cell); applied: the H3
  cell made to fail if the burn's pass could skip (G = the id space), the
  latch-held skip cell given a 5 s deadline on a second thread instead of
  a hang, the test helpers folded (`TickIdle`, `CommitOne`), `txn.md`
  §4.1's sentence that a pinned floor never skips. Rejected: exposing
  `kBurnWindowThreshold` for the test (a raised threshold already fails
  the cells' `burns >= 1`); folding `ReclaimPass`'s local (no gain).
- Full suite (Debug, `ctest -LE bs-nightly -j4` under `mlock build`): 0
  failed of 6,011, 304 s; 3 cells disabled and 2 skipped in their own source, none of them this change's. Overhead
  not measured; measured at the milestone's close (S2).

### TXN-AA-003-S2 - stopped 2026-12-05

- [opened] Q3 marked (a), `DEV-GATED`, three arms, G = 16 cut: CLA's
  proposal, adopted under auto gate (runner run 1796478002484). The work
  branch fast-forwarded to `origin/dev` `694c0c395` (no build input moved).
- [verified] H1: 0.966 of the horizon passes skipped at G = 64.
- [refuted] H1a: 0.871 of the passes run ended pinned at G = 64.
- [verified] H2: window waits a transaction -77.7 %, wait -89.7 %, against
  G = 0 on the same binary; NOPM +0.4 %.
- [error] Overhead A/B: the closing commit at G = 0 reads NOPM -6.4 % and
  -4.7 %, server CPU a transaction +4.9 % and +4.1 %, against the opening
  commit in two pairs; cause unread (KG-526). Arm B's first attempt was
  discarded by the harness's guard (foreign CPU 0.27 cores) and re-run.
- [stopped] The close stopped on the measured regression with the 80-minute
  budget spent (13:40 to 14:55 UTC; the lock never waited). Not run: the
  `critics-developer` review of S2's documents, the close's suite (S1's
  0 failed of 6,011 stands on identical build inputs), the merge into
  `dev`. Results file and archive committed on `wf-txn-aa-003` only.
