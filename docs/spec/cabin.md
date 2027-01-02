# Cabin — value-observed authoritative metadata store (spec, v1)

Status: **DECIDED** — C1–C7 fixed; items marked `[PROPOSED]` / `[OPEN]`
are not.
Depends on: **`docs/rules/keystoneid-invariant.md` (K1–K5, adopted)**,
Keystone tuple key contract (super column), B+tree tuple key facade (B1–B3), patterns +
fingerprint (P-series), waystone trail model, thread-per-core
cooperative scheduling, MVCC undo-chain model.
Related docs: `waystone-concpets.md`, `pattern-tracking-levels.md`,
`cabin-controller.md` (the Cabin controller), `assertion.md`
(the Bound class, §12).

Decisions fixed by this spec:

- **C1** — Cabin is authoritative **only for observed values**.
- **C2** — entries store **Keystone ids (tuple keys), never tuple locations**.
- **C3** — ~~expression (filtered-index style) cabins are out of v1~~.
  **Struck by AQ** (AR1-6): a Cabin is a key function `F`, and an
  expression or a predicate is a shape of `F` (§2, §3).
- **C4** — Cabin, Waystone, and patterns are distinct structures that
  **interlock cooperatively**; none absorbs another.
- **C5** — observation may extend to **every value of the column**;
  full coverage is permitted, at which point a Cabin converges to a
  lazily built secondary index.
- **C6** — entries carry a **location hint** (page, epoch, slot)
  alongside the tuple key: advisory, reader-verified under the same rules as
  waystone entries, falling back to tuple key descent and healed in place on
  failure. Entry size 24 B.
- **C7** — a column declares at `CREATE TABLE` **who may decide** it
  carries a Cabin: `NO CABIN` (never, by any route), `CABIN AUTO` (the
  engine may — the cabin optimizer, off by default), or `CABIN`
  (created now, and its values observed on the **literal probe's** first
  selection; the correlated probe takes `n = 2` regardless, §4a). See
  §8.1. **Since AQ it binds the expression too**: a `NO CABIN` column is
  no input of any Cabin's `F`.

---

## 1. What a Cabin is

A Cabin is a per-(relation, key column) metadata store that tracks the
tuples matching *observed values* of that column. Where a traditional
secondary index covers every tuple of a relation unconditionally, a
Cabin covers exactly the values that queries have touched — the record
is materialized by observation, and only there does it hold authority.

Three structures share the access path, one per trust class:

| structure | authority | write cost | droppable |
|---|---|---|---|
| clustered tuple key tree | always authoritative | per-write maintenance | never |
| **Cabin** | **authoritative for observed values** | probe + append, observed values only | per value |
| Waystone trail | never authoritative (advisory) | zero | wholesale |

Cabin's defining invariant (the whole spec hangs on it), stated
precisely — per snapshot, and one-sided:

> **Observed ⇒ complete (superset form).** For every observed value `v`
> and every active snapshot `S`: v's entry set ⊇ { tuple key : tuple visible
> in S whose key column equals v }. Missing a qualifying tuple key violates
> authority; a surplus entry never does — surplus is removed at read
> time by verification (§4). The empty set (after verification) is an
> authoritative "no rows".

Two corollaries fall out:

- An observed value's **empty entry set is an authoritative "no rows"** —
  negative answers and exists-checks are sound for observed values,
  something no advisory structure can offer (absence has a witness: the
  write hook of §5).
- **Un-observing is always legal.** Dropping a value's entry set together
  with its observed mark returns queries for `v` to the authoritative
  scan path — a performance loss, never a correctness one. This is the
  value-granular analog of waystone invariant 8, and it is what keeps an
  *authoritative* structure evictable.

## 2. Scope

A Cabin is a **key function** `F: tuple -> K` over one relation (AR1-4),
declared `CREATE CABIN ON <rel> (<F>)`, in one of three shapes:

| shape | `F` | key | served for |
|---|---|---|---|
| **column** | a non-tuple-key column `x` | `x`'s value | `x = v` (§4), `x = outer.y` (§4a) |
| **expression** | an immutable function of columns, `DATE(ts)` | `F`'s value; NULL observes nothing | `F(cols) = v`; and, for a function declaring a **cover**, a range of its argument bounded on both sides (§4d) |
| **predicate** | a conjunction of comparisons of a column or an immutable call with a literal, `state = 'closed' AND amount > 1000` | the one value `true`, for every row `p` holds on | a step whose own conjuncts include every conjunct of `p`, exactly (§4d) |

- The tuple key column needs no Cabin (the clustered tree is its Cabin); an
  `F` reading only it, or no column, is refused.
- **Not built**: multi-column keys, range observation of a column, the
  monotone method of AR1 §9.2 and the sortable directory it needs (D3), a
  correlated probe of `F`, automatic creation of an expression or predicate
  Cabin (`CABIN AUTO` stays a column policy), `OR`/`NOT`/`BETWEEN`/subquery
  /column-to-column comparisons inside a predicate.
- Single relation only. Join acceleration stays with Waystone (§7);
  a Cabin never spans relations, so the write hook touches one relation's
  sets under one partition latch (§6).

## 3. Data model

```
Cabin            := (rel_oid, F)                     — catalog object
observed set     := { value → entry-set ref }        — the directory
entry set (v)    := list of CabinEntry               — C2 + C6

CabinEntry (24 B):
  tuple_key    u64   — Keystone id            (authoritative tier)
  page_id      u32   — last-seen heap page    (advisory tier)
  page_epoch   u32   — heap epoch at write
  slot         u16
  flags        u16   — bit 0: kHintValid
  reserved     u32
```

**C2 — authority lives in the tuple key, never the location.** The tuple key is
resolved through the clustered tree when the hint fails; under the
Keystone id contract (K1, K2) a stored id is a
**name no write rebinds in place**: it can dangle, and a committed id names
another row only after its row was deleted or moved off the key by a key
`UPDATE` (`heap-and-tuple.md` §4.1f); an entry naming a rolled-back or deleted key
can meet a new row (W12, BD-R4, `heap-and-tuple.md` §4.1c, §4.1d), which the
read-time key re-check filters. This buys four things:

1. **Relocation invariance** — a leaf division or compaction moves rows
   without ever touching a Cabin, exactly as decided for secondary
   indexes in B2 (value = tuple key indirection). An authoritative structure
   that required maintenance on relocation would couple two subsystems
   that are deliberately independent.
2. **No incarnation checks** — a tuple key needs no epoch or identity
   protocol; by K1 there is at most one committed tuple it can mean at any
   instant, and a rolled-back or deleted key named again is caught by the
   read-time key re-check. MVCC
   visibility is evaluated on the tuple as always.
3. **Dangling ⇒ skip** — a tuple key absent from the clustered tree names no
   row now. A committed key names another row only after its row was
   deleted. A rolled-back insert's key, and a deleted one, is
   free and may be named again (W12, BD-R4, `heap-and-tuple.md` §4.1c,
   §4.1d);
   a row found under it later is re-checked against the key column like
   any other, and the insert that placed it witnessed it itself (§5). So
   a dangling entry is droppable on sight.
4. **Compactness** — 24 B per tuple keeps C5's full-coverage limit
   affordable (§8).

**C6 — the advisory tier on top.** The location hint is waystone-class
advice riding on cabin-class truth: verified by the reader under the
**same rules as waystone entries** (shared validation code, not a
parallel implementation — two verifiers would be where the bugs live):
fetch hinted page → epoch match → Keystone id at slot equals entry tuple key →
then the mandatory MVCC + key re-check of §4. Any failure falls back
to tuple key descent — results never change — and the hint is **healed in
place** after a successful fallback (under the set's partition latch, and
WAL-free in the unlogged class of §9). Hints cost
nothing to produce: the recording scan and the insert hook both hold
the location in hand when they write the entry. They also enable a
serve-time optimization: sorting a value's entries by page_id batches
same-page tuples into one fetch under the no-pin R1 regime.

## 4. Read path

Compilation stays deterministic: whether `(rel, col)` has a Cabin is
catalog state, so a step's kind remains `f(shape, catalog)` given the
relations before it — a non-tuple-key equality step on a cabined column
compiles to a **cabin probe with scan fallback**; nothing about the *data*
chooses a step's kind or its Cabin. The order of a planned join around a
Cabin step may read the join planner's relation statistics
(`plan-stats.md`), never a Cabin's runtime state.

**Which Cabins the catalog state offers a step depends on who made them**
(CX-Q6 (a), `parser-v2.md` I12): a declared Cabin (`origin = user`) is the
ladder's for every step, as above; a controller-made one (`origin = auto`)
is offered only to a step an administrator's plan pins `ACCESS <relation>
CABIN (<column>)`, and to every other step the relation reads as though
that Cabin were not there. Everything below - the probe, the witness, what
a set speaks for - is the same for both once a step has one.

At execution, for key value `v`:

1. Probe the observed set (the instance's store, under the cabin's
   partition latch).
2. **Hit** → serve the entry set authoritatively. Per entry: try the
   location hint first (C6 verification — epoch, then id-at-slot);
   on hint failure resolve the tuple key via the clustered tree and heal the
   hint. Either way, then **verify** — MVCC visibility for this
   snapshot, plus re-check of the key-column equality — and apply
   remaining residuals. Verification is not an optimization choice: it
   is what licenses the append-only maintenance model of §5 (entry
   sets are supersets; the read does the subtraction). A tuple key absent
   from the clustered tree is a **skip**, never an error, and
   duplicate tuple keys within a set are served once (seen-set dedup —
   duplicates are expected under append-only maintenance, §5). An
   empty post-verification result returns zero rows with authority.
3. **Miss** → run the authoritative scan as today, and (policy
   permitting, §8) *record while scanning*: this execution's matches
   become `v`'s entry set, and `v` enters the observed set when — and
   only when — the scan completes.

The miss path is why the first query for a value costs nothing extra in
big-O: it was going to scan anyway; recording is a side effect. In the
constant, the recording walk decodes the filter's columns, and the tuple key
only for a row whose key matches — everything the recording reads and
nothing else — so what recording adds to the walk it shadows is one key
comparison per walked row.

### 4a. The correlated probe

A cabined column bound by equality to an *earlier step's* or an enclosing
chain's column — a join key, a correlated `EXISTS` — probes the Cabin
**per outer row**, with the value read from the frame instead of a
compile-time literal (`CabinProbe::key_from`). Everything downstream of
the key construction is §4's machinery unchanged: an observed value
serves its set, a miss walks and (policy permitting) records, a failed
hint resolves through the clustered tree. This is IX17's shape one trust
class over (`index.md` §8a). The
statement-local inner build (`docs/spec/join-inner-build.md`) does not
compete for the claim: a Cabin is declared, authoritative and survives
the statement; the build is undeclared, unauthoritative and dies with it.
Ladder order encodes the economics — a converged Cabin serve beats any
per-statement rebuild — so the Cabin keeps priority and the build takes
only what nothing banked can serve. **That includes the probe's own
misses** (DQ, `join-inner-build.md` §5a): the step carries the build's
annotation, and a miss that records nothing — a first sighting, a capped
value, a recording the banking gate declines — is answered from the
statement's map instead of a walk of the inner relation. In a correlated
`EXISTS`, `NOT EXISTS` or `IN` sub-chain that map is the build's prefix
form. The recording
walk below is unchanged and is the only walk a set is banked from; the map
is never banked.

Selection is `f(shape, catalog)`, last of the **banked**-structure arms:
after both index forms (an index is complete for every key value) and
after the literal Cabin (a compile-time key needs no per-row read), and
only across an identical `(type_val, len)` descriptor, where a decimal
counts by its scale and not its precision — the write hook
observes values coerced to the cabin column's type, so only an identical
descriptor makes the outer row's decoded value the form the set was keyed
on.

The economics are §8's per key, multiplied by the outer side's key
distribution. **The correlated form earns observation per key at
`n = 2`, declaration or not.** C7's "declared records on first selection"
is an argument about the literal shape, where the operator named the one
value the statement probes; a join probes a value per outer row that
nobody named, and under a never-repeating key distribution a first-touch
rule would record a dead set — and its forever write-hook tax — for every
key it would never see again, with one SELECT able to flood
`cabin_max_values` on its own. Per key: the first touch costs one
sighting insert and records nothing; a genuinely repeating key — across
statements, or across one join's outer rows — records on its second touch and
serves from its third. A join whose keys mostly repeat converts its
O(outer × inner) walk into O(distinct-keys × inner + hits), one counted
miss later — provided the two touches land inside one sighting window:
the table's wholesale reset (`kMaxSightings`, the store's one crude
eviction) can keep a key oscillating below threshold when repeats are
separated by more distinct keys than the window holds. A join whose keys
never repeat pays a hash insert per key and nothing else. The literal
probe's `n = 1` is untouched. What one statement can flood is bounded to
its intra-statement repeats.

`correlated_scans` counts at the sub-chain driving step's **actual
walk**: a miss counts, a serve does not, and a converged EXISTS's counter
goes quiet exactly when the quadratic work does.

**The correlated `EXISTS` converges, by sub-chain mode.** An EXISTS whose
outer key has a qualifying match stops each walk at the first hit, and a
stopped walk's set is partial (C1), so it could never commit. Inside a
sub-chain there is no quota (V09 refuses the tail at subquery depth), so
every stop is the sub-chain's own short-circuit, whose answer is already
decided — and a walk carrying a live recording therefore runs on
*through* the stop, visiting the remaining rows for the recording block
alone, and commits a whole set. The probe that records a key pays a full
walk instead of the short-circuited prefix — the observation charge,
once — and every repeat after it serves at hit cost with the
short-circuit landing on the set's first entry. Under `n = 2` the first
touch only sights and keeps the short-circuited prefix, the second
carries the charge, the third serves. **The caps bound the license**: a
value the per-cabin value cap could never admit is refused *before* the
walk (`MayObserve`) and keeps the short-circuited cost outright, and a
set that outgrows the per-value entry cap mid-walk revokes the license
there — the walk ends at the next stop and nothing is committed. Without
both, a cap-refused value would re-arm on every probe and each doomed
attempt would be a full relation walk — an accelerator turning a
rows-returning statement into a budget refusal, which §1 forbids.
Top-level statements are untouched: there a stop can be a quota, whose
bounded-work property a completed walk would break, and the mode is never
set on a top-level runner.

**The serve emits in the walk's order, not entry order.** An UPDATE that
moves an earlier tuple key into an observed value appends that tuple key at the set's
end, and serving entry-order would reorder a reply against I12's
within-step contract — reachable by a plain single-relation probe, not
only by a join. The serve sorts to the walk's order before emission, which is
tuple key order — a page's slot order is its key order (`heap-and-tuple.md`
§4.1: a btree leaf's by placement, BD-R1) — IX8a's rule.

### 4b. What a set speaks for, and what a step may answer from it

**A set is authoritative for the observed value across the instance, and
every walk covers the whole relation.** The store is one for the instance,
into which every core appends (AT-S7), and no step is assigned a slice of
a relation, so a step banks from and serves to a walk of the whole relation
and there is nothing for a set to answer short or twice. §1's promise
holds unqualified. A walk that *stops* early is C1's: its set is partial
and never commits (§4a). A relation is one structure (`crosscore.md` CC8),
so there is no transition for a set to be discarded across.

### 4c. What the serve path reports

**The serve keeps no counter of its own.** A Cabin's serve is read from
`SHOW CABINS`' per-cabin `observed=`, `entries=`, `hits=` and `misses=`
and from `ANALYZE`'s per-step `cabin_hits=`/`cabin_misses=` (§7).

### 4e. A value list (CU-S2)

`sym IN ('a', 'b')` on a column that carries a **column** Cabin is a Cabin
step carrying a key set (`parser-v2.md` I10, `step_chain.hpp`'s `KeySet`):
one item per distinct value of the list, less its NULLs, which equal no
row. An expression or predicate Cabin takes no list, and a list holding a
value the Cabin cannot key is no set.

**It is the last of the Cabin arms, and takes only a step that would
otherwise walk its relation whole** (CU-Q12 (a), the operator's mark of
2026-11-16): below the single-value probe of §4 and every expression,
predicate, correlated and cover arm, above the filter scan, and never on a
step with a strict tuple key range, which bounds its walk. The reason is
the paragraph after next: a set observes nothing, so over an arm that
records what it misses, or one keyed per outer row, it would turn a
statement that arm serves into a walk no run of the statement ends.

At execution every value's key is made and its set looked up:

1. **Every value observed** - an observed empty set included - the step is
   served from the union of the sets by §4's serve path, which already
   deduplicates by tuple key across the sets it is handed and sorts into
   tuple key order. **The deduplication is a correctness statement**
   `[quiet-wrong]` (CU-R2): a row witnessed under two values of the list is
   in both sets, and the list's conjunct passes it either way.
2. **One value unobserved** - or more distinct values than
   `cabin_max_values` - the whole step walks. An unobserved value's rows
   are in no set, so a partial union is no answer. This is the cover's
   rule (§4d), for its reason and by its code (`ServeAllOrWalk`).

**A list observes nothing and banks nothing.** A walk under a list names
no one value whose rows it could bank, so a list is served only once
single-value statements have observed each of its values. A value written
twice in the list is one item: `ANALYZE`'s `key_set=<n>` counts sets asked.
A list that misses is still counted against its Cabin (`cabin_misses`,
the controller's coverage share), a miss it cannot itself turn into a hit.

The list's conjunct stays in the residual (CU-R1) and is the re-check §6
requires of every served row; the leaf of the value whose set held the row
is asked first (CU-Q9). A Cabin set keeps the Cabin step's exclusion from
the sort elision.

### 4d. Expression, predicate and cover serving (AQ)

A key may call a function a created extension supplies (`ext.f(col)`, FP-S4,
`extension.md` §4b): resolved as a WHERE's call is, `kImmutable` only, its
`cover` used as `DATE`'s is. **A Cabin whose extension is unavailable is
unserved and its relation takes no write** until the module returns or the
Cabin is dropped - C1's completeness cannot be kept by a write that does not
evaluate the key.

**Identity is the compiled `F`, never its hash** `[quiet-wrong]`. `F` has
one canonical text, built from its lowered form - column **positions**, the
function's catalog name, the operator and the literal after coercion, every
field of it; a predicate's conjuncts sorted and de-duplicated
(`exec/cabin_expr.hpp`). Two `F`s are one Cabin's key exactly when their
texts are equal; `expr_id` is that text's FNV-1a with every literal folded
to its kind (AR1 §6), a lookup key that `state = 'open'` and `state =
'closed'` share and that decides nothing. `CREATE CABIN` refuses a second
Cabin on one `F`, and a probe matches a Cabin by text.

**The probe is a hint on top of the conjuncts, which stay** (AQ-R5): a
function conjunct `F(cols) = v` stays in `fn_residual`, a predicate's
conjuncts in `residual` and `fn_residual`, and each re-checks every served
row - the key re-check §4 requires, for a key that is not a column. A step
downgraded to a walk answers the same.

**A predicate is matched conjunct for conjunct** `[quiet-wrong]` (AQ-R6): a
predicate Cabin serves a step when every conjunct of `p` equals, by
canonical text, one of the step's own **lowered** conjuncts. Nothing is
normalised beyond the lowering every conjunct gets - no `<` against `>`, no
`>= 1001` against `> 1000` - and a statement's `BETWEEN`, which lowers to
its two bounds, carries those bounds (AQ-Q15). A wrong match would serve
`E(true)` to a WHERE that does not imply `p` and lose a row, so the rule
errs toward the walk. A conjunct on an enclosing row's column is not the
step's own.

**Cover** (AQ-R8): an expression Cabin whose function declares a cover
(`FunctionEntry::cover`; `DATE` alone) serves a step that bounds its
argument on both sides (`>=`/`>` with `<=`/`<`, a `BETWEEN`'s halves, or an
equality) from the union of the sets of every key the bounds map to - for
`DATE`, every day the interval touches, an open bound keeping its own day.
**All or nothing**: one unobserved key walks the step, and a cover wider
than `cabin_max_values` walks without asking. The bounds stay in the
residual and trim the cover's surplus. A cover records nothing - it names
no one value a walk could bank.

**The witness for `F`** `[quiet-wrong]` (AQ-R4): `NoteCabinWrite` evaluates
every expression and predicate Cabin's `F` on the new row at INSERT, and at
UPDATE when an input of `F` moved, appending under `F(new)` - AR1 §10's
"an input column of `F` changed", §5's third row over `F`'s inputs. A key
it cannot compute discards the Cabin's sets (un-observing is always legal);
the recording walk compares `F(row)`, the same evaluation, so a recorded
set and a witnessed one are one function.

## 5. Write path — the witness

The write hook is what "observed ⇒ complete" costs. The superset
invariant (§1) makes every mandatory action an **append**; removal is
never performed on the hot path — eager removal is not merely
unnecessary but *incorrect*, because an older snapshot may still be
entitled to match the entry through the undo chain. Per Cabin, a column
Cabin at any position - the hook walks `TableAccess::cabin_columns`, every
cabined position, because both readers (the compiled probe and the
foreign-key reverse check) serve any position `CabinOn` names:

| operation | action | why it preserves authority |
|---|---|---|
| INSERT | probe observed(new.v); on hit, **append** tuple key — O(1), no scan | a missed append is the only way completeness can break |
| DELETE | **nothing** — removal forbidden | older snapshots still see the row via undo; read-time visibility excludes it for newer ones |
| UPDATE, key column unchanged | nothing | — |
| UPDATE, key v→v′ | **append** tuple key to v′'s set if v′ observed; leave v's set untouched | v′ readers need the entry; v's entry is *required* by pre-update snapshots and is a read-filtered surplus for newer ones |

(An UPDATE of the tuple key itself is the old key's DELETE row and the new key's INSERT row of this table: `heap-and-tuple.md` §4.1f.)

Nothing prunes: a surplus entry stays until its value is un-observed.
Any physical removal of surplus entries is bound by two rules, one per
class:

- **Dangling entries** — tuple key not present in the clustered tree. A
  committed key names another row only after its row was deleted, and a
  rolled-back or deleted key named again is re-checked against the key
  column and witnessed by its own insert (W12, BD-R4, `heap-and-tuple.md`
  §4.1c, §4.1d):
  droppable on sight, no
  horizon reasoning - the retire itself did the horizon reasoning.
- **Non-matching entries** — the tuple exists but no longer matches
  `v`. Droppable only past the same oldest-active horizon that undo
  truncation uses (a pre-update snapshot may still match the entry).
  No new horizon machinery is invented.

**Read-time deduplication** is required independently of any pruning: a
value round-trip (`v→v′→v`) duplicates an id under append-only
maintenance. Serving dedupes with a seen-set.

Cost honesty: a relation with cabins pays one directory probe per write
per Cabin. In-memory, O(1), one partition latch above one core — but not
zero, and it is the price of authority. Relations with no Cabin pay nothing.

## 6. Why this is sound in KDS specifically

The classic hazard of build-by-observation is the write that slips
between the recording scan and activation. A write runs where the session
is, a read too, and one store serves every core (AT-S7): two reactors
reach one set, so *scan + record + mark observed* is not atomic with
respect to other statements that touch the relation.

**The announce is what closes it**, for both builds - the serve path's
and the controller's (`BuildSeededSets`, since AY-S6). A walk that intends to bank does
not walk and then mark; it marks first, with an **empty set `Find`
refuses to serve**, and merges its matches into that set at the end. The
write hook appends into an announced set exactly as into an observed one,
so every write on every core from the announce onward is in the set
before the walk's own matches join it. A surplus entry is legal (§1); a
missing one is the break. **A `DROP CABIN`, a discard or an un-observe
during the walk takes the announced set with those appends in it, so the
walk's commit then banks nothing**: the announce outlives the drop and ends
with its walk, since a statement compiled before the drop may still probe
the Cabin. What an announce cannot cover — a write already
made when it ran — is the banking gate's, and §6a states the two halves
as one rule.

The second classic hazard — identifier reuse corrupting stale
references — is met by the Keystone invariant (K1): a key names one row
at a time, a deleted key's next row is a new row whose own insert is
observed (`heap-and-tuple.md` §4.1d), and every serve re-checks the row it
finds under a stored key. This spec is valid
**only** under it and under §6a's rule.

### 6a. A set is banked only from a view nothing can contradict

§6's announce covers every write made **during** the walk, on any core.
What it does not reach is a write the scan *could not see*, made before
the announce and resolving afterwards:

- a transaction **in flight** when the walk ran has rows the walk could not
  see, and the moment it commits they are live and missing from a set that
  is authoritative for every later reader. Nothing rolls back, so no event
  exists that a repair could hang from;
- the walk's **own** transaction may have hidden a row from itself — by
  delete-marking it, or by an `UPDATE` that moved it off the probed value —
  and its `ROLLBACK` restores the row while nothing restores the entry.
  `NoteCabinWrite` runs on the INSERT and UPDATE write paths and never on
  rollback, so no append repairs it.

Both are the C1 break the store's header forbids in as many words
("missing a qualifying tuple key violates authority"). The second, in nine
operations:

```sql
CREATE CABIN ON t(v);  INSERT INTO t VALUES (0, 'a');
BEGIN;  DELETE FROM t WHERE v = 0;
SELECT * FROM t WHERE v = 0;   -- 0 rows, and would bank the empty set for v = 0
ROLLBACK;                      -- the row is live again
INSERT INTO t VALUES (0, 'b');
SELECT * FROM t WHERE v = 0;   -- would return the second row alone
```

**The rule, in three questions and one order.** `WalkAndRecord` declines
when the walk's read view was minted beside an in-flight transaction or
belongs to one:

    !view.in_flight_at_mint && view.own_trx_id == kNoTrxId

then announces the build, and only then asks the instance again:

    !visibility->AnyUnresolved() &&
    visibility->CommitCeiling() == view.snapshot_lsn

**`in_flight_at_mint` is the instance's fact** (AT-S7). One store serves
every core, so a transaction in flight on another core writes rows this view cannot see and
commits them the moment it ends. The mint asks both — its own list, and
`InstanceVisibility::AnyUnresolved`. There is no "no instance" case: a
manager handed none builds its own, on which `AnyUnresolved` *is* the
local answer. The list is kept because it is the sharper of the two at
the mint — it is the only one that can exclude this view's own
transaction, which the count cannot.

**Why the second pair is asked after the announce, and why it is asked at
all.** Between the mint and the announce another core may begin a
transaction and write this value: the mint's bit was stamped before that
transaction existed, and the announce installed its set after that write.
`AnyUnresolved` catches it while it is still unresolved, and a commit
ceiling that has moved catches it once it has committed — a commit in
that window is invisible to the walk about to run. The order is what
makes the answers mean anything: the announce takes the partition's
latch, so a write the hook has already taken released that latch before
it, and the transaction's own publication is therefore visible to the two
loads that follow.

**The ceiling read is `CommitCeiling`, the published maximum, and not
`SnapshotCeiling`.** The snapshot ceiling is that maximum capped by every
core's pending-commit marker, and `TransactionManager::Commit` clears its
marker *after* it has published its window entry and dropped out of the
unresolved count — `PublishCommit`, then `PublishCoreBounds`, then
`EndCommit`. In that interval a writer that committed above this snapshot
answers `AnyUnresolved` false and leaves the snapshot ceiling pinned at
this view's own snapshot, so both halves of the gate pass and the set is
banked missing that writer's rows: the C1 break, reached without any
mint/announce window at all. The published maximum is raised inside
`PublishCommit`'s hold and therefore strictly before the count drops, so
the pair has no such interval. What it costs is a decline for a commit
that was merely *pending* when this view was minted, which is the legal
direction.

Declining is free by §1's corollary — an unobserved value is answered by
the authoritative scan, a performance event and never a wrong one — and
`SHOW CABINS` reports `unbankable_views=` so an operator can tell "nobody
probed this column" from "every probe that would have recorded ran
against a busy instance".

**The assumption this rests on, named because nothing else names it**:
`TransactionManager::Begin` allocates an id and pushes into `live_`
*eagerly*, for read-only and `REPEATABLE READ` transactions alike, so every
one of them makes every view minted beside it on that core carry
`in_flight_at_mint`. If ids ever become lazily allocated for read-only
transactions — an ordinary optimization — a
session holding a pre-record view stops being visible to this guard, the
break returns, and **no test fails**. Anyone touching that allocation owes
this rule a second look.

**A set is served only to a reader at or above the snapshot it was banked
at** (KG-521's cure). The gate sees transactions that hold ids; a reader
that holds a view and none - a `BEGIN READ ONLY` transaction (`txn.md` §1),
an autocommit `SELECT` - is invisible to it, and a set banked after a
commit the reader cannot see lacks the row that commit deleted or moved
off the value, which the reader's snapshot still sees. So each set carries
`banked_lsn`, the `snapshot_lsn` of the view its walk read at (the seeded
build's check view for the controller's sets), and `CabinStore::Find`
answers "not observed" to a reader whose `snapshot_lsn` is below it: that
reader walks. A reader at or above it is served, the hook's appends from
the announce on covering every commit between the two. The heal keeps its
set's mark (the same rows, re-hinted); the heal's own read
(`kAnySnapshot`) answers no query. Pinned by
`tests/cabin_older_snapshot_test.cpp` (three sessions, a `READ ONLY`
`REPEATABLE READ` reader, a `DELETE` and an `UPDATE` off the value), red
before the mark existed.

**What it costs, stated rather than discovered**, which is wider than it
sounds:

- `in_flight_at_mint` is a property of the *instance* since AT-S7, not of
  the relation and no longer of one core, so **one** session idling on an
  open `BEGIN` anywhere stops every Cabin on every core from building —
  including relations that transaction has never touched. Not "a workload
  that stays in transactions": one session is enough, and the blast radius
  grew with the store. The two instance loads at the announce are the same
  shape: an autocommit write in flight on any core declines a build. What
  buys that back is the announce itself, which took the *walk* out of the
  window entirely — before it, every write during a walk was lost and the
  window was as long as the scan.

Both are the honest price of an authoritative structure whose promise
outlives the statement that filled it, and the conservative side is the
only safe side.

**The other site that banks a set enforces the same authority by a
different test.** `CabinOptimizerExecutor::BuildSeededSets` builds under a
check view and aborts the whole build on a `kBusy` row, which is stronger
where it applies; an editor who fixes one site and not the other leaves
half the rule standing.

Two narrower rules are **rejected**. "A transaction that has delete-marked
nothing may record" is unsound, because a value-changing `UPDATE` hides a
row from the probed value just as a delete-mark does. Un-observing on
rollback repairs the second bullet and cannot touch the first — a
transaction that *commits* rows the recorder could not see never rolls
back, so there is no moment at which to drop the value; a repair that
covers half a rule leaves the rule broken.

## 7. Interlock — three structures, one story (C4)

Distinct trust classes, cooperative operation; none replaces another:

- **Patterns nominate.** Which columns are worth observing is not
  guessed from raw traffic: a statement's fingerprinted shape names the
  filtered columns - counted by the optimizer whether or not the shape is
  opted in to Waystone (`waystone-concpets.md` §4b) - and the observed shape
  is the only source; there is no user-declared pattern.
- **Waystone does not feed promotion.** A trail header's `use_count` is
  written 0 and advanced by nothing, and §8.1's controller reads its own
  three signals (`cabin-controller.md` PO2); the recording scan measures
  a value's exact cardinality. Waystone and Cabin are not competitors.
- **Cabin serves; Waystone still accelerates.** In a chain like
  `…FROM account JOIN trade ON trade.account_id = account.id WHERE
  trade.sym = $sym`, the sym step is served by the Cabin
  (authoritative), the tuple key join step by probe/trail replay (advisory),
  and location hints on cabin entries (C6) are waystone-class advice
  riding on cabin-class truth. Each layer degrades independently:
  hints go stale → tuple key descent; value evicted → scan; trail evicted →
  descent. Correctness never depends on any of them.
- **ANALYZE narrates all three.** Per step: cabin hit/miss, trail
  replay/fallback, and the recording events themselves.
- **The Cabin layer is not a scoped one** (AT-S7). Its sets are the
  instance's and speak for the observed value whole, and no step reading
  one is scoped either (§4b): what is scoped is Waystone's trail by
  invariant 8 and the clustered tree's range.

## 8. Materialization policy and the full-coverage limit (C5)

Materialization is demand-driven — a value's set is built by the read
path's witness (§4) and never ahead of a probe — and bounded by two caps
that **refuse to observe rather than truncate**: `cabin_max_values`
(`CabinLimits::max_values`, default 4096) per Cabin and
`cabin_max_entries_per_value` (default 4096) per set. Nothing may depend
on either number.

### 8.1 The per-column policy (C7)

Above all of that sits one declaration, made per column at `CREATE TABLE`
and fixed for the relation's life. It answers a question no measurement
can: **who is allowed to decide that this column carries a Cabin?**

| written | policy | meaning |
|---|---|---|
| `col type NO CABIN` | disabled | No Cabin on this column, ever, by any route. `CREATE CABIN` is refused; auto-creation will never consider it. |
| `col type CABIN AUTO` | auto | The engine may create one when its own signals say the column has earned it — the Cabin controller (`docs/spec/cabin-controller.md`), see below. |
| `col type CABIN` | enabled | A Cabin is created at `CREATE TABLE`, and its values are observed on **first** selection. |
| `col type` | unset | Read as *auto* by every reader, and stored distinctly so "nothing was said" stays distinguishable from "the engine may decide". |

Three things this settles.

**The axis is authority, not on/off.** A Cabin is a standing cost — a
directory probe on every write to the relation — paid against a benefit
that depends entirely on the workload. So the useful question is not
"should this column have one" but "whose judgement decides", and the three
answers are the operator's, the engine's, and nobody's.

**`enabled` implies n=1, not just creation.** A declared Cabin observes a
value on its first selection where an engine-created one waits for the
second: *a declaration is the evidence that waiting exists to gather*. An
operator who wrote `CABIN` on a column has already said it is probed by
value; asking traffic to prove it again asks a question that was
answered. **n=1 covers the literal probe and not the correlated one.**
That argument is about a value the *statement named*; §4a's correlated
form probes a value per outer row that nobody named, so a declaration is
no evidence about it and it takes `n = 2` whatever this column says — the
same sentence `fk_check`'s reverse check reasons by, that a value asked
once must not buy a standing write-hook cost.

**`auto` is consumed by the cabin optimizer**
(`docs/spec/cabin-controller.md`): the instance's one background
controller that CREATEs, EXTENDs, HEALs and DROPs Observational Cabins
under a fixed-point cost-benefit core — its threshold is the θ_create
hysteresis margin over measured scan cost and frequency. It creates
through the single `Catalog::CreateCabin` door, stamps its rows **origin
`kCabinOriginAuto`** — the ownership tag its jurisdiction rule and
ANALYZE's `cabin_optimizer=true` mark both read, and what separates a
Cabin the engine may drop on its own judgement from one an operator
declared — and is **off by default** (`cabin_optimizer`). With the
controller off, a column declared `auto` behaves exactly as an undeclared
one. **The policy answers who may decide the column carries a Cabin, not
who decides a statement reads through it**: a Cabin the controller created
serves a read only where an administrator's plan names it
(`cabin-controller.md` PO11), so `auto` lets the engine build and leaves
every statement's arm where it was.

**Its input is the instance's** (AT-S8). A Cabin *probe* on any core
reaches the signals, because the store that forwards to them is the
instance's (AT-S7); the **scan-shape** signal is recorded by every core's
dispatcher, each handed the one collector through `OptimizerSurface`
(AT-S8 step 3). So a relation read only from cores other than core 0
feeds CREATE as well as EXTEND.

A policy on the **tuple key column is refused**, not ignored: the tuple key's
Cabin is the clustered tree (§2), so any of the three would be a statement
about something that cannot exist, and silently dropping the clause would
leave an operator believing they had said something.

The policy is stored on the `sys.columns` row and enforced in exactly two
places: `CREATE TABLE` creates the Cabin an *enabled* column asks for, and
`Catalog::CreateCabin` refuses a *disabled* one whoever asks — the single
door every Cabin comes through, so no creator can skip the check. The
Cabin `CREATE TABLE` creates is that statement's own row, written under
its transaction and on its trail, so a rollback of the relation takes the
Cabin with it (`ddl-transactional.md` §5).

**C5 changes the ceiling, not the policy.** Full observation of a
column is *permitted*: with 24 B entries (C6), a fully observed Cabin
weighs roughly three times a secondary index's leaf level — still far
from a data copy — and that is functionally what it has become, built
lazily, paid for value by value, each increment individually evictable.
The traditional index is thus the limit case of a Cabin, not a competing
feature. What C5 does **not** do is make full coverage a goal:
materialization remains demand-driven, and the caps above decide how far
toward the limit any Cabin actually travels.

## 9. Durability class

An Observational Cabin is **unlogged authoritative**: the completeness
promise holds only while the system is up and the write hook is live, so
a restart declares every Cabin fully unobserved and traffic rebuilds them
— invariant-preserving by C1's own terms, and it keeps the write hook
WAL-free (the probe+append never touches the log). The directory and the
entry sets are the instance's one store (`stats/cabin_store.hpp`: 16
partitions by `cabin_id`, a latch each, armed above one core only) and
memory-resident; no page class holds them.
The Bound class is logged (§12).

## 10. Catalog

`sys.cabins` (`SysCabinRow`, 37 bytes on disk since superblock 26,
`include/kds/catalog/rows.hpp`; a version-25 volume is refused, no row is
read by its old length):

```
sys.cabins
  cabin_id     u64     (AllocateRowId(kSysCabinsTable))
  rel_oid      u64
  observed_ct  u64     (values currently observed; best-effort)
  expr_id      u64     (F's lookup key; 0 for a column Cabin)
  column_no    u16     (the column shape's position, never 0; 0 for the others)
  origin       u8      (unset / auto / user)
  status       u8
  shape        u8      (unset / column / expression / predicate)
```

An expression or predicate Cabin's `F` is stored as its canonical text in
**`sys.cabin_exprs`** (oid 153, root page 15), the third declaration
relation (`exec/declaration_relation.hpp`), one row per Cabin with its
`cabin_id` in `aux`; a column Cabin has none. The text names columns by
position, so `RENAME COLUMN` keeps the Cabin (`alter.md`) and `DROP
COLUMN` is refused while any Cabin's key reads the column. The catalog's
declaration loader recompiles each `F` when a relation's entry is filled
(`TableAccess::expr_cabins`) and fails the fill on a text it cannot read;
the text is written before the row and removed after it.

`CREATE CABIN ON trade(sym)`, `CREATE CABIN ON trade (DATE(ts))`, `CREATE
CABIN ON trade (state = 'closed' AND amount > 1000)` and the matching `DROP
CABIN` are the user path; an expression or predicate form takes the
relation `X` (AQ-Q13) and compiles its key against the schema as it stands
under that grant - compiled from an older memo, a key could name a column a
`DROP COLUMN` had just taken, and the relation's every later fill would be
refused on it. The cabin optimizer's rows carry `origin = auto`,
the tag that marks a Cabin the engine may drop on its own judgement.
**A column Cabin an enabled administrator's plan names is dropped by
nobody** (CX-Q4 (a); `parser-v2.md` I12): `DROP CABIN ON t(c)` is refused
naming the plan, and the controller's DROP is skipped, until `DROP PLAN`
or `ALTER PLAN ... DISABLE`. **Nor is one whose row an open transaction
wrote** (`ddl-transactional.md` §5), until that transaction ends.
`SHOW CABINS` gives each Cabin's `shape` and `key`.

## 11. Out of scope / open

Multi-column keys, range observation of a column, monotone serving and D3's
sortable directory, automatic creation of expression and predicate Cabins
(AQ-Q5), budgets and demotion of write-hot values, pruning cadence, and the
controller's tuning are decisions unrecorded here.

---

## 12. Cabin classes — Observational and Bound

This section is the revision `docs/spec/assertion.md` §5 requires, and it
is **normative for the class boundary only**. Its authority is derived:
where this section and `assertion.md` §5 disagree on any property in the
table below, the assertion spec wins and this file is wrong — the two are
meant to be readable as one.

**One sentence: a Bound Cabin is a Cabin that is required to have observed
everything, forever.** The same relationship `index.md` IX1 states for a
secondary index ("an index is a Cabin that observed everything"), with two
properties added that an index does not have — the coverage is *pinned*
rather than merely maintained, and each group carries a **running
aggregate** that a check reads instead of iterating the set. The page
format and the lookup machinery are shared; the **lifecycle contracts are
not**.

### 12.1 The class table

| Property | Observational Cabin | Bound Cabin |
|---|---|---|
| Source of completeness (AR1 §9) | The witness, per observed key: a key's set is complete because every write since its announce appended to it (§5, §6); a cover's union is complete because each of its keys' sets is | The pinned build plus the witness for every group, at every write |
| Population | Lazy — observed values only (§5's witness, n=2/n=1) | Eager — full coverage of the group-column combination, built at `CREATE ASSERTION` |
| Coverage contract | Partial by design; a value is either observed or it is not | 100% of the target relation's live rows, with no per-value opt-out |
| Eviction | Allowed — §1's corollary, un-observing is always legal | **Forbidden.** Pages are pinned; un-observing is unavailable |
| Failure response | Un-observe and fall back to the scan: a performance event | **Fail the statement.** Same line `index.md` draws for index maintenance, and for the same reason: a Bound Cabin missing an entry is *wrong*, not slow |
| Durability | Unlogged authoritative (§9); memory-resident; rebuilt by traffic after a restart | **Logged, headered authority class**: WAL-before-data, checksummed, crash-consistent, enforceable at restart with no rebuild scan |
| Role | Advisory acceleration — chooses where to look | Authoritative constraint substrate — decides whether a write is admitted |
| Entry size | 24 B (`stats::CabinEntry`, C6) | **32 B** — the same fields plus the row's aggregate value inline |
| Key | One non-tuple-key column's value, held by value | The `GROUP BY` column list, hashed into a group directory |
| Instances | One per `(relation, column)` | One per **assertion** (§5.3); never shared |

**The scope of the two classes differs and §4b is where the
Observational one is stated.** An Observational set is authoritative for
the observed value across the instance, and every step reading one walks
the whole relation; a Bound Cabin's coverage contract is 100% of the
target relation's live rows, and a scope narrower than the relation would
be a contract change rather than an authority one.

**Observational Cabin semantics are untouched by this section.** Every
property §§1-11 of this document states — the superset invariant, append-only
maintenance, "removal is forbidden", read-time verification by MVCC plus the
key re-check, caps that refuse to observe and never truncate, un-observing as
the response to any failure, dangling entries droppable on sight (K1) —
continues to hold verbatim for the observational class, and no observational
code path may consult the class table above. A Bound Cabin being logged
decides nothing about the Observational class's durability, because the two
classes' durability follows from their coverage contracts, not from a shared
implementation choice.

### 12.2 Entry layouts

Observational, 24 B — `include/kds/stats/cabin_store.hpp`, pinned by its
own `static_assert`: `tuple_key` (u64) | `page_id` (u32) | `page_epoch` (u32)
| `slot` (u16) | `flags` (u16) | `reserved` (u32).

Bound, 32 B (`BoundCabinEntry`, `include/kds/storage/cabin_bound_page.hpp`,
`kEntryBytes = 32`) — the observational layout plus one 64-bit field:

| Field | Width | Notes |
|---|---|---|
| tuple key | 52 bit of a u64 | Keystone id. **Authoritative**, under K1: it may dangle, and names another row only after its row was deleted - harmless, because no bound entry's tuple key is resolved to read a row, and `DELETE` wrote the old row's departure first - and an aborted reservation's entry is removed and marked `kEntryOrphaned` before the undo frees its key (AS6b) |
| flags | 8 bit | includes the `RESERVED` bit for an in-flight entry (assertion §6) |
| reserved | 8 bit | written 0, ignored; the word is the Keystone word's layout (BK-R2) |
| location hint (page id / epoch / slot) | 64 bit | **advisory**, verified through the one verifier `exec/tuple_verify.hpp`; on failure fall back to a tuple key descent and heal in place |
| aggregate value | 64 bit | the row's `SUM` column value, inline (int64). For a `COUNT(*)` assertion it is written **1** |

The normative facts are: **fixed 32 B, tuple key authoritative, hint advisory, value
inline.** The packing is bound by the engine's on-disk rules —
`static_assert` on size and offsets, fixed-width integers, explicit
shift/mask serialization, no compiler bitfields. The class has its own page
type, `PageType::kCabinBound = 13`.

### 12.3 Group directory and group header

A Bound Cabin is keyed by a **group** — a tuple of values over the assertion's
`GROUP BY` column list — where an observational Cabin is keyed by one column's
value. The directory maps `group_key_hash → group header`, and a group header
holds:

- `count` (int64) — committed **plus reserved** cardinality of the group;
- `sum` (int64, checked arithmetic) — committed plus reserved sum, for a `SUM`
  assertion. Overflow is a statement error, never wraparound (AG3);
- the entry-list linkage into this Cabin's headered pages.

Two consequences worth stating because they are what the structure is for.
**An admission check reads only the group header: O(1), no entry iteration** —
entries exist for violation diagnostics, for re-summation against the header
during verification, and for the abort path, and are not on the check hot
path. And **the running aggregate is not a separate store** (AS5): it is a
field of this header, restored by WAL replay and checkable against the entry
list, so there is exactly one number per group and no reconciliation problem
between two.

A group-key hash collision must isolate the colliding groups — a header is
found by hash and then confirmed against the stored group key, never trusted
on the hash alone. A Cabin's answer is authoritative here, so the
value-held-by-value rule §3 gives for the observational class carries over
with the group key in place of the value.

### 12.4 Lifecycle contracts

| Phase | Observational | Bound |
|---|---|---|
| Creation | A value becomes observed by the witness on the read path (n=2), or by `CREATE CABIN` (n=1) | `CREATE ASSERTION` full-scans the relation, builds every group, and **fails the CREATE** on any pre-existing violation, discarding the partial build (AS7) |
| Steady state | Append-only; a cap refuses to observe a new value | Append-only for entries plus a header delta; admission may **refuse the write** |
| In-flight | No notion — a Cabin never gates a statement | An entry may be `RESERVED`; commit clears the flag, abort removes the entry and subtracts its delta through the undo chain |
| Removal | Any failure, cap, or pressure may un-observe a value at any time | Only `DROP ASSERTION` removes one, which tears the structure down and unpins its pages (`ASSERT_DROP`). `DROP TABLE` on a relation carrying an assertion is `Restrict` |
| Restart | Every value reads as unobserved; traffic rebuilds | Replay restores headers and entries exactly; the constraint is enforceable immediately, with **no enforcement gap** |

`DELETE` never calls the observational class's write hook, because removal
is forbidden (§5 — an older snapshot may still match through the undo
chain). It **does** write the bound class's departure (`ReserveDelete`:
maintenance, and an admission only where the departure raises its group,
`assertion.md` §4.2), so a deleted row's net contribution is 0 - and
the row's retire, which runs after it, writes none (`heap-and-tuple.md` §4.1c), or the
group would be understated. The two classes' rules are unrelated and neither
may be cited for the other.
