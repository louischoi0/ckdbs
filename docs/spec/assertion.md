# ASSERTION — Group-Level Declarative Constraints

Status: **ADOPTED (v1 scope), built and enforcing on every core**
Related documents: `docs/spec/cabin.md` (§12 is the Bound Cabin class split this spec requires), `docs/spec/wal.md`, `docs/spec/txn.md`, `docs/spec/foreign-keys.md`, `docs/spec/crosscore.md`. The U5 durability tier §5 cites is a design reference with no owning doc; the unique index BX built (`docs/spec/index.md` §10.2, IX11) is a write check, not that tier. ANALYZE's surface is `manual/sql/sql.md` §4.

---

## 1. Positioning

`CREATE ASSERTION` was standardized in SQL-92 as a schema-level, declarative
constraint over arbitrary database state. For over thirty years no major DBMS
has shipped it. The two blocking problems are well understood:

1. **Re-evaluation cost.** A naive implementation re-evaluates the full
   assertion predicate on every write. General predicates admit no tractable
   incremental-checking analysis.
2. **Concurrency.** Two transactions may each observe a satisfying state and
   commit writes that jointly violate the predicate. Preventing this
   classically requires predicate locking or serializable isolation, which
   introduces waiting and deadlock — unacceptable for OLTP.

KDS resolves both problems by construction rather than by generality:

- The supported predicate class is **deliberately restricted** (AS1) to group
  cardinality and group sum upper bounds, for which exact incremental state is
  cheap to maintain.
- Incremental state lives in a **Bound Cabin** (AS5/AS6): a pinned,
  full-coverage, logged authority-class variant of the existing Cabin
  structure. Checks are O(1) against a per-group running aggregate.
- Concurrency is handled by a **reservation protocol over one registry for
  the instance** (AS4, §6.1): every core checks and reserves into the one
  registry, under its latch, and an admission **holds** what it admitted so
  two cores cannot both fit a group that has room for one. **The admission
  is atomic; its refusal need not be final** — since
  AO-S6e-c a rejection caused by a reservation whose transaction is still
  in flight **waits** for that decide instead of failing (§6.2), on the
  lock family's own channel, so it is in the wait-for graph and a cycle of
  two reservations is refused naming deadlock. No retry storm and no
  livelock; the failure, when it comes, is deterministic.

Everything outside the supported class is a truthful refusal, in line with
the engine-wide contract: fewer features, exactly specified, fast and
correct.

---

## 2. Decision Record

| ID | Decision |
|----|----------|
| AS1 | v1 predicate class: group cardinality (`COUNT(*)`) and group sum (`SUM(col)`) constraints over a single `GROUP BY` column list. General `NOT EXISTS` / subquery predicates: refused. |
| AS2 | KDS-restricted syntax (`CREATE ASSERTION ... ON rel GROUP BY (...) CHECK ...`), not the SQL-92 free-form `CHECK (search condition)`. The grammar itself encodes the supported class; create-time validation is maximized. |
| AS3 | Statement-time checking only (fail-fast). `DEFERRABLE` is reserved in the grammar and rejected as `Unsupported`. |
| AS4 | Reservation protocol over the instance's one registry: every core reserves into it, and its directory is serialized by a latch of its own (§6.1). **"No waiting, no deadlock" is struck** (`ar0-architecture-revision.md:416-419` struck AS4 with D8; AO-S6e-c built the wait): a false rejection waits for the reserver's decide, and two transactions each holding a reservation the other needs are a real cycle the detector ends. |
| AS5 | No separate counter store. The Bound Cabin is the single structure: entries plus a per-group running aggregate maintained in the group directory header. Checks are computed against the Cabin in real time on the write path. |
| AS6 | Bound Cabin is a **logged, headered authority class** (same durability tier as the var-heap (V3) and unique indexes (U5)). Prerequisite: the Cabin class split defined in §5. |
| AS6a | Where assertion replay starts: a **per-checkpoint snapshot of the group headers** (`{group_id, key, count, sum}`), folded forward with `ASSERT_*` records **from the last checkpoint** — never from the cabin's birth, which would make RTO a function of the assertion's lifetime and make WAL retention a correctness setting. Every entry carries its `group_id` (§5.1) so the header→entry linkage is rebuilt from the cabin's own pages instead of persisted. Narrows AS5's "not a separate store" to "not a separate authority". Full statement: §7. |
| AS6b | An aborted entry is distinguishable on the page: `flags` bit 3, `kEntryOrphaned`, set when its reservation aborts; the linkage scan skips it. Full statement: §7. |
| AS7 | `CREATE ASSERTION` performs a full scan of the target relation to build the Bound Cabin and initial aggregates. Any existing violation fails the CREATE and discards the build. `NOT VALID` is reserved grammar, `Unsupported`. |
| AS8 | v1 assertions target exactly one relation. Multi-relation assertions: `Unsupported`. |
| AS9 | A violation is a **statement error** that poisons like every other write failure (§4.4). New Status code `AssertionViolation`; the error carries the assertion name and the violating group key. |
| AS10 | Catalog: `sys.assertions` storing the full declaration `source_text`, in user tuple format (§8.2). `DROP ASSERTION` supported. Dropping a relation referenced by an assertion is `RESTRICT`. ANALYZE reports per-statement assertion check counts and reservation failures. |
| AS11 | v1 supports **upper-bound constraints only**: comparison operators `<` and `<=`. Lower bounds (`>`, `>=`) are refused — they would require checking on DELETE and on decreasing UPDATE paths. **`=` is refused with them** (§3.1a): enforcing real equality needs the lower-bound half, so `=` costs exactly what `>=` costs. A departure is checked only where it raises its group's aggregate toward the ceiling - a negative summed value leaving, by a `DELETE` or a group-moving `UPDATE` (§4.2); every other departure is check-free. No lower bound exists, so §4.3's rule has no mirror: an undecided *raise* is counted by the header and is never room for anything. |

**Which refusal code** (`include/kds/base/status.hpp`): **`NotImplemented`**
for AS11's lower bounds and `=` ("v1 excludes", not "cannot"), `MIN`/`MAX`/`AVG`
bounds, `COUNT(<column>)`, `COUNT(DISTINCT ...)`, and a declaration longer than
one var-heap value can hold. **`Unsupported`** for AS3's and AS7's timing
clauses — an assertion is checked at statement time, always, so `DEFERRABLE`
and `NOT VALID` name a mechanism this design does not have rather than one it
has not built — and for `SUM` over `uint64`, at AG3 parity.

---

## 3. Syntax

```sql
CREATE ASSERTION <name>
  ON <relation>
  GROUP BY ( <column> [, <column> ...] )
  CHECK COUNT(*)      <op> <int_literal>
      | SUM(<column>) <op> <int_literal> ;      -- <op> is < or <=

DROP ASSERTION <name> ;
```

- `<op>` ∈ { `<`, `<=` } (AS11). `>`, `>=` and `=` parse but return
  `NotImplemented`.
- `DEFERRABLE` / `NOT DEFERRABLE` and `NOT VALID` are reserved tokens: they
  parse and return `Unsupported` (AS3, AS7).
- Assertion names live in the same namespace as other schema objects and must
  be unique.

### 3.1 Create-time validation (maximized)

`CREATE ASSERTION` fails immediately (before any scan) when:

- the target relation does not exist;
- any `GROUP BY` column does not exist in the relation;
- the `SUM` column does not exist or is not `int64` (v1 restriction; checked
  arithmetic per AG3 — an overflow during aggregate maintenance is a
  statement error, never silent wraparound);
- a `GROUP BY` column or the `SUM` column is the tuple key column:
  `NotImplemented` at that column token's byte - an `INSERT`'s admission
  runs before its id is issued, so it carries no tuple key value to group or
  sum by;
- the comparison operator is outside the v1 set;
- the bound literal is not a non-negative integer literal (v1: literals only,
  no expressions, consistent with TY3 conservatism);
- a duplicate assertion name exists;
- semantically degenerate forms: `CHECK COUNT(*) <= 0` and `CHECK COUNT(*) <
  1` can never admit a row and are rejected at create time. A group exists
  only because it holds at least one row, so any ceiling below 1 declares a
  relation that may never be written to again. The same argument deliberately
  does **not** extend to `SUM`, whose column may hold negative values, so no
  non-negative bound is provably unsatisfiable.

### 3.1a Why `=` is refused (AS11)

Accepting `=` as meaning `aggregate <= N` would have the engine enforce
something other than what the operator wrote: a client reading
`CHECK COUNT(*) = 5` would reasonably expect a group of three rows to be a
violation. A constraint that quietly means less than it says is worse than
one that is refused, because the refusal is visible at `CREATE` and the
reinterpretation is visible nowhere.

Enforcing the operator as written is not a cheaper option either. True
equality implies a **lower** bound, which is checked on DELETE and on every
decreasing UPDATE — exactly the write-path expansion AS11 exists to exclude.
So `=` costs what `>=` costs, and is refused beside it. Both remaining
operators map onto a ceiling exactly, reinterpreting nothing:

```
CHECK COUNT(*) <= 5   ->  count <= 5
CHECK COUNT(*) <  5   ->  count <= 4
```

### 3.2 Example

```sql
CREATE ASSERTION user_product_purchase_limit
  ON purchases
  GROUP BY (user_id, product_id)
  CHECK COUNT(*) <= 5;
```

---

## 4. Semantics

### 4.1 Enforced invariant

For every group `g` (a distinct tuple of values over the `GROUP BY` columns)
in the target relation, the aggregate of **committed and reserved** rows in
`g` never exceeds the declared bound. Reserved rows are those written by
in-flight statements that have passed admission (§6).

### 4.2 Checked write paths (v1, upper-bound only)

| Write | Check required | Notes |
|-------|----------------|-------|
| INSERT | Yes | Increases COUNT by 1 / SUM by the inserted value. |
| UPDATE, group columns unchanged, SUM column unchanged | No | Aggregate is invariant. |
| UPDATE, SUM column changed (group unchanged) | Only if the delta is positive | Negative delta cannot violate an upper bound. |
| UPDATE, group columns changed | Yes: the **destination** group, and the group left where the departing summed value is negative | Modeled as departure + arrival (checked). The departure is checked only where it raises the group it leaves (below). The arrival is held from its check until its record, so no other core's admission sees the group between the two mutations with room it does not have (§6.2). |
| DELETE | Only where the row's summed value is negative | Every `COUNT` departure and a non-negative summed value lower the aggregate or leave it where it was, and are not checked. A negative summed value leaving raises the sum and is admitted (below). |
| UPDATE of the tuple key (the row moves, `heap-and-tuple.md` §4.1f) | As a `DELETE` and an `INSERT` | The old key's departure and the new key's arrival. A row that arrives again in the same group at the same value leaves the aggregate invariant, and its departure is not asked. |

**A departure that moves its group toward the ceiling is admitted as the
arrival of the opposite contribution** (goal run G1796830201026, EX-Q3 adopted under the auto gate, not the operator's mark; it was
KG-378, `[quiet-wrong]`). A summed value `v < 0` leaving its group raises
the sum by `-v`: a `DELETE`'s departure, a group-moving `UPDATE`'s, and a
tuple key `UPDATE`'s whose row does not arrive again in the same group at
the same value. It goes through the one admission an arrival takes
(`AssertionEnforcer::AdmitDepartureLocked` into `AdmitLocked`): `-v` is
checked against the group's header with every held contribution counted,
and held at `-v` from the check until the departure's `ASSERT_RESERVE`
record is appended (§6.2). Where the group would then break its bound the
statement is refused `AssertionViolation` (§4.4's message, the departing
row's group), with nothing of that row reserved or written. Under `CHECK
SUM(x) <= 100 GROUP BY grp` with `(1, 1, -50)` and `(2, 1, 140)`, the
`DELETE` of row 1 is refused: the group would hold 140.

- **Every other departure is check-free at the cost it had**: every
  `COUNT` (a row contributes 1) and a summed value of zero or above. The
  question costs them one integer comparison, and no latch is taken for it.
- **A statement is judged row by row, in the order its walk meets the
  rows**, each departure against the group as the rows before it left it:
  a multi-row `DELETE` or `UPDATE` is admitted only if the bound holds
  after every row. This is conservative, never wrong: the statement's end
  state is the state after its last row, so no admitted statement ends
  above the bound. It can refuse a statement whose net effect fits -
  `DELETE FROM t WHERE grp = 1` over the two rows above is refused when
  `-50` is met first and admitted when `140` is - and the walk's order is
  no contract (`parser-v2.md`). Removing the positive values first, in a
  statement of their own, always fits.
- **An admitted raise counts from its admission**, as an arrival does: an
  undecided `DELETE` of a negative value refuses what no longer fits, and
  its `ROLLBACK` gives the raise back (`ASSERT_ROLLBACK`). A `DELETE` and
  an `INSERT` of the same row in one transaction are each judged at their
  own statement.
- **A `DELETE`'s refusal is delivered at once.** It does not wait for an
  undecided reservation in the aggregate that refused it (§6.2's wait is
  an `INSERT`'s and an `UPDATE`'s); a group-moving `UPDATE`'s departure
  waits under the conditions its arrival does.
- **Nothing on disk changed**: the departure's entry and record are what
  they were, the hold is memory only, and a crash loser's departure is
  given back at the mount as any reservation is (§7).
- **No lower bound can be declared** (AS11), so the mirror - a positive
  value leaving a group at its floor - does not exist.

This admission is the arrival's, so another transaction's undecided
lowering of the group is not room for it either (§4.3): under `CHECK SUM(x)
<= 100` with a group at 90, T1's undecided `DELETE` of a `+60` row leaves
the header at 30, and T2's `DELETE` of a `-50` row is refused - T1's
`ROLLBACK` would leave the group at 140.

The check runs inside the writing statement, the same way FK checks do —
no trigger machinery. Statement classes are unaffected; pattern
fingerprints are unaffected.

### 4.3 Timing and isolation

Checks execute at statement time against the group's current authoritative
aggregate (committed + reservations + holds) in the instance's registry. This is intentionally
**stricter than snapshot visibility**: a statement may be rejected because of
a concurrent uncommitted reservation. This is the correct trade for an
upper-bound admission constraint — it can produce false rejections only in
races where at most one of the contenders could have succeeded anyway, and it
can never produce a false admission.

**An undecided lowering is not room for another transaction** (CLA's
proposal, adopted under the auto gate of goal run G1798346882535, not the
operator's mark). A reservation is in its group's header from its
`ASSERT_RESERVE` record whichever way it moves the aggregate, and a
`ROLLBACK` gives it back with no bound asked. A reservation lowers its
group as a `DELETE`'s departure of a counted row or of a positive summed
value, a group-moving `UPDATE`'s departure, an `INSERT` of a negative
summed value, or an `UPDATE` lowering a summed value. So an admission adds
back, for every **other** undecided transaction - one with reservations
pending, or part-way through giving them back - the amount by which its
reservations on the group net below zero: **a group is checked at the
highest value any decide of the transactions in flight can leave it at**.

- **A seat freed by a `DELETE` is free once the `DELETE` commits.** Under
  `CHECK COUNT(*) <= 1` with one row in the group, session A's `BEGIN;
  DELETE` leaves the header at 0 and session B's `INSERT` into the group
  is refused `AssertionViolation`, or waits for A's decide where the
  statement can park (§6.2): A's `COMMIT` admits it, A's `ROLLBACK` makes
  the refusal true.
- **A transaction's own lowering is its own room**: both decide together.
  A's `INSERT` into the group after its own `DELETE` is admitted, and what
  it takes is then no one's.
- **The net is per transaction and group.** A transaction that raised a
  group and then lowered it by as much withholds nothing; one whose
  reservations net above zero is counted by the header alone.
- **It is exact for logged reservations and conservative across a hold.**
  Between an `UPDATE`'s departure record and its arrival's, the arrival is
  a hold and the departure is added back, so another transaction's
  admission in that window reads the group above what any decide leaves.
  A refusal there is false and never an admission.
- **Memory only, and nothing at mount.** The nets are kept by the registry
  (`AssertionEnforcer::lowered_`, `nets_`, `lowering_txns_`) under its
  directory latch; no record or page carries them. A mount gives every
  loser's reservations back before an admission is asked (§7), so no
  undecided reservation outlives a restart.
- **Cost.** An admission while no undecided transaction nets below zero on
  any group reads one emptiness flag; a reservation of a transaction that
  has lowered nothing reads one.

### 4.4 Error semantics (AS9)

A violation is a statement error with Status `AssertionViolation`, message
including the assertion name and the rendered group key:

```
AssertionViolation: assertion "user_product_purchase_limit"
  group (user_id=41, product_id=7): COUNT(*) would exceed bound 5
```

**The violation poisons, like every other write failure.** Inside an
explicit transaction the session enters failed-txn and the client must
`ROLLBACK` — uniform with `FK_VIOLATION` and per-transaction failure
atomicity (`docs/spec/txn.md` §6), and the only honest option once a
multi-row UPDATE can violate on row 3 of 10 with rows 1-2 already written;
"open and usable" would need statement-level rollback the engine does not
have. In autocommit the statement *is* its transaction and unwinds fully,
reservations included — which is the sense in which a violation is a
statement error. A refusal itself mutates nothing (§6.2 step 2).

---

## 5. Bound Cabin (Cabin class split)

This section is normative for `docs/spec/cabin.md` §12.

The Cabin structure splits into two classes with a shared page format and
shared lookup machinery but different lifecycle contracts:

| Property | Observational Cabin | **Bound Cabin** |
|---|---|---|
| Population | Lazy — observed values only | Eager — full coverage of the group-column combination, built at CREATE |
| Eviction | Allowed | **Forbidden (pinned)** |
| Coverage contract | Partial by design | 100% of live rows of the target relation |
| Durability | Non-authoritative; entries discardable; dangling entries dropped on read | **Logged, headered authority class** (V3/U5 tier); WAL-before-data; crash-consistent |
| Role | Advisory acceleration (hints) | Authoritative constraint substrate |
| Entry size | 24 B | **32 B** (adds inline aggregate value) |

### 5.1 Entry layout (32 B, fixed)

| Field | Width | Notes |
|---|---|---|
| tuple key | 52 bit | Keystone id, authoritative (K1 invariants: bound to one row at a time, a deleted key free, never changed - `DELETE` writes the departure and the row's retire writes none) |
| flags | 8 bit | includes `RESERVED` (bit 0), **set on every entry the reservation path wrote and never cleared on the live path since CK**: a committed entry carries it as an undecided one does, so no reader may trust it as "in flight" (CK-R4, `[quiet-wrong]`) - the one place it is read is replay's check of a record's own bytes - and `ORPHANED` (bit 3, `kEntryOrphaned`) for an entry whose reservation aborted (AS6b, §7) |
| reserved | 8 bit | alignment; the word is the Keystone word's layout (BK-R2) |
| location hint: page id / epoch / slot | 64 bit | advisory; shares Waystone validation rules; on hint failure fall back to tuple key descent and heal in place |
| aggregate value | 64 bit | the row's `SUM` column value, inline (int64). For COUNT-only assertions this field is written as 1. |
| `group_id` | 32 bit | **AS6a.** Which group of this cabin the entry belongs to. Authoritative, not advisory: it is what lets recovery rebuild the header→entry linkage by scanning the cabin's own pages. |
| padding | — | to 32 B |

The normative facts are: fixed 32 B, tuple key authoritative, hint advisory, value
inline, `group_id` authoritative. `group_id` is carried by the entry, by
`AssertEntryPayload`, and by the in-memory group header, and all three
writing sites stamp it. The replay fold **adopts** the id a record carries
rather than assigning one, because a fold starting from a checkpoint meets
groups in record order and an id assigned in that order would drift from
the ids the entries already on the pages carry — misattributing them at the
next recovery.

**An id and not a group-key hash**, and the difference is correctness
rather than taste: `HashGroupKey` is a mixing function whose collisions are
expected and are resolved by confirming the stored key (§5.2), and an entry
carries no key — so an entry holding only a hash could not be attributed
between two colliding groups. An id makes attribution exact and removes the
collision question from the recovery path.

Ids are **dense per cabin**, assigned at group creation, never reused while
the cabin lives; `DROP ASSERTION` releases the whole space with the cabin
(§8.3).

### 5.2 Group directory and running aggregate

The Bound Cabin group directory maps `group_key_hash → group header`. Each
group header maintains:

- `count` (int64) — committed + reserved cardinality;
- `sum` (int64, checked) — committed + reserved sum (SUM assertions);
- entry-list linkage into headered Bound Cabin pages, **while the cabin is
  being built or recovered only**: an enforced cabin keeps none
  (`BoundCabin::ReleaseEntryLinkage`, at adoption), so its memory is its
  groups' and not its writes', and an abort proves the entry it takes back
  on the entry's own page - group, sign, value, not yet orphaned - under the
  page's hold.

Admission checks read only the group header: **O(1)**, no entry iteration.
Entries exist for violation diagnostics and repair/verification
(re-summation); they are not on the check hot path.

The running aggregate is not a separate **authority** (AS5): it is a field of
the Cabin group header, recovered by WAL replay and verifiable against the
entry list. AS6a narrows AS5's original wording — the directory does acquire a
durable form, a per-checkpoint snapshot — but the narrowing is only of the
word "store": the entries remain the authority, the snapshot is a derived
cache, and `VerifyAgainstEntries` is what proves one against the other, over
a cabin rebuilt from its pages (an enforced one refuses it).

### 5.3 One Bound Cabin per assertion

Exactly one Bound Cabin instance is bound to each assertion; two assertions
with identical group-column lists have two.

---

## 6. Concurrency: one registry, reserved into from every core (AS4)

### 6.1 The registry

**All Bound Cabin state lives in one registry for the instance** (AT-S5d,
`workorder-at-m3-uniformity.md` AT-R15): every assertion's group directory,
the admissions' holds and each transaction's pending reservations.
`Expeditor` owns it and hands it to every core, `LockTable`'s idiom; a
dispatcher built without one builds its own, which is a fixture's shape and
a one-core instance's. A write runs where its session is, so a registry
that held directories for some relations only would admit a write on
another core unchecked (D1); the registry is therefore shared (AT-R15).

**What serializes it** (`rules.md` §3's row; `exec/assertion_check.hpp`):

- the **directory latch**, over every map, every directory, the holds and
  the pending reservations. It **never spans page work**; it **does** span
  the WAL append that describes a header change, and that pairing is the
  durability argument - a checkpoint's `ASSERT_SNAPSHOT` is taken and
  appended under the same latch (§7), so no `ASSERT_*` record can land
  between the headers a snapshot carries and its own LSN, and the snapshot
  stays equal to the fold of every record before it;
- one **chain latch** per assertion, across its cabin chain's appends,
  which are page work: the chain's tail and growth are one writer's state.

Both are null at `cores = 1`. The order is a relation's page latch (an
`UPDATE` or `DELETE` reserves from inside its walk), the chain latch, a
cabin page's latch, the directory latch, the WAL stream latch; it is
stated and not checked. Commit and abort take the directory latch, release
it, and only then touch a page.

**The wait AO-S6e-c added rides the lock family**, not this registry: a
refused admission may **wait** for the transaction whose reservation or
hold refused it, and the wait is an edge in the instance's wait-for graph,
because two transactions can each hold a reservation the other's admission
needs and a cycle of that shape is real. AR2 D8's `S`/`X` fence over the
group's slice is not built: the check and the reserve are two calls with
page work between them, and what closes that interleaving is the admission's **hold** under the directory latch (§6.2), not a lock
unit.

On a multi-core instance:

- **`CREATE ASSERTION` is built where its session is** and adopts into the
  instance's registry, before its row and with its base logged under the
  same hold (§8.1, AZ-S2). **The build holds the relation `X`** (§8.1, AT-S5e),
  across its yields between slices too, so no writer on any core runs
  beside it.
- **Core 0's mount resumes the registry, for every relation**, before any
  other core is built; any other core handed it resumes nothing. **Only core 0's
  checkpoints snapshot it** (§7): two cores' runs of the same assertions in
  the one stream could land back to back, and recovery would meet the
  second run's first group while the first run's base was still open. A
  mount's scan starts at or below core 0's own `CHECKPOINT_BEGIN`, so its
  snapshot is always in range.
- **An assertion the registry knows of and cannot enforce refuses the
  relation's writes, on every core.** Refusing is recoverable; admitting an
  unchecked write is not. What reaches "cannot enforce" is a revive that
  failed - the revive asks every question §3.1's create asks, so a stored
  declaration the create would now refuse, such as one over the tuple key,
  fails it - a mount whose scan holds no whole snapshot run for the
  assertion - none at all, or only runs cut short (§7, AY-S8) - and a
  recovery pass that fails outright (a Corruption, such as a snapshot with
  no chunk count), which reaches it for every assertion, and a core-0
  checkpoint that meets a cabin no snapshot run can carry (§7, AZ-S3). It
  lasts until `DROP` and `CREATE ASSERTION`.
- **Every core appends to every cabin chain** (AW-S1b): a cabin page is a
  *user* page and every core writes those.

`DROP ASSERTION` evicts from the instance's registry.

### 6.2 Protocol

On a checked write (per §4.2), executed inline in the writing statement:

1. Compute the group key from the row; hash into the group directory.
   **The key is built from each BY value coerced to its column's decoded
   kind** (`CoerceLiteralToColumn`), so an `INSERT`'s literal (a `date` or
   `timestamp` as a string, a `decimal` as text), a `SET` literal and a
   decoded row all key one stored value the same way; the build's backfill
   keys from decoded rows. **A value that does not coerce refuses the row
   before its assertion holds or reserves anything** (an `UPDATE`'s earlier
   assertions are unwound by the statement's abort). Group keys are logged as bytes
   and replay never recomputes one, so an assertion on a `date`,
   `timestamp`, `decimal` or `decimal128` column that reserved under the
   written form before this rule holds groups no later write reaches, and
   its bound would undercount. **A mount reads every recovered group's key
   kinds against its BY columns' stored kinds** (`CheckGroupKeyKinds`) and
   leaves an assertion with any such group that counts a row unenforcing (an
   empty one - a rolled-back insert's - holds nothing a bound could miss), refusing its
   relation's writes as §7 does for a directory it cannot base, until `DROP`
   and `CREATE ASSERTION` rebuild it. No other BY type is affected, and no
   format changed.
2. **Admission check:** would `count + Δcount` / `sum + Δsum`, with every
   held contribution to the group counted, exceed the bound? (Checked int64
   arithmetic; overflow ⇒ statement error, AG3.)
   - If yes ⇒ fail the statement with `AssertionViolation`. Nothing was
     mutated or held; no cleanup needed.
   - If no ⇒ the contribution is **held** (AT-S5d, §6.1): it counts in every
     later admission, and the statement gives it back on any exit that does
     not reach step 3.
3. **Reserve:** append a Bound Cabin entry with the `RESERVED` flag, then -
   one step under the registry's latch - check the apply, emit the WAL
   record (§7), apply the delta to the group header and release the hold.
   Proceed with the heap/index writes of the statement. **The apply is
   checked before the record since the audit's G26**: a departure's sum can
   underflow and its group can be missing, and no admission asks either
   (step 2 checks arrivals, and of a departure only whether it raises its
   group past the bound, §4.2), so a refused apply after its record left a
   record the mount's fold refused the same way, bringing every assertion
   of the instance up unenforcing. A refused check is AG3's statement error;
   it takes the entry back off the tail, still held and named by no record,
   so the next logged entry lands at the append point replay finds. A
   departure that finds no group is refused before its entry is placed. A
   log written before G26 with such a stray record is not repaired: its
   mount still leaves every assertion unenforcing, until `DROP` and
   `CREATE ASSERTION`.
4. **Commit:** the transaction's pending set is dropped, and nothing is
   written - no page, no record, no stamp (CK-R2). The aggregate was correct
   from admission, and `RESERVED` stays set on the entries (CK-R1), so the
   step cannot fail. (Before CK it cleared the bit and logged `ASSERT_COMMIT`.)
   **The set is dropped once the commit record is in the log, and before the
   commit is published** (CL-Q3 as resolved): appended for `group` and
   `relaxed`, synced for `strict`, staged for a deferred `strict` commit.
   Appended is enough: a checkpoint that no longer lists the set lies after
   the record in the one log, so a mount that reads that checkpoint reads the
   commit too. Until then a checkpoint lists it (§7). A commit refused before
   the record leaves the set to its caller's abort; a sync refused after the
   drop finds it gone. Either refusal stops the log (CL-S0), and the next
   mount decides by whether the record is durable.
5. **Abort:** via the undo chain, remove the transaction's reserved entries
   and subtract their deltas from the group headers. Emit the compensating
   WAL records. **An unwind refused part-way stops the log** (CL-Q7 (b)): the
   reservations not reached stay counted and nothing later names them, so no
   `TXN_ABORT` or later checkpoint may become durable; the next mount gives
   them back as a crash loser's.

Properties. AO-S6e-c (M2, `instructions/v3.0.0/workorder-ao-m2-lock-family.md`
census row 11) turned a refusal behind an undecided reservation from an
accepted outcome into a wait; the bullets below state the result.

- **No waiting inside the check; a wait after it.** Admission is a
  computation under the registry's directory latch, and contenders on two
  cores are serialized by that latch (AT-S5d; they were serialized by one
  core's event loop until then). **An admitted row's contribution is
  held** from its admission until its reservation's record is appended:
  a hold counts in every later admission to the group and in no snapshot,
  and a statement that fails, or parks and re-runs, between the two gives
  it back. An `UPDATE` holds its arrival's full contribution, whatever
  was checked, because its departure is applied first and a group lowered
  by it with nothing held would read low to another core in between. After
  a refusal whose aggregate includes a reservation of a transaction still
  in flight, the statement waits for that decide rather than failing - one
  whose rollback is giving its reservations back included, until the last.
- **Deterministic failure, no retry storm, no livelock.** The loser of a
  race against an undecided reservation waits for it rather than failing
  immediately; the failure it eventually gets is deterministic and
  truthful.
- **No false admissions.** Unchanged. Reservations are counted in the
  aggregate from the moment of admission - as a hold until their record is
  appended, since AT-S5d. A negative contribution is held as zero, so a
  hold never reads as room another core's admission could take, and a
  logged reservation that lowers its group is added back to every other
  transaction's admission until its transaction decides (§4.3).
- **A false rejection is a wait, not an outcome — under four conditions,
  and all four are ordinary.** A statement refused because of a reservation
  belonging to a transaction that later aborts waits for the decide and is
  admitted when the reservation goes; when the reservation **commits**, the
  refusal was true and is delivered then. A statement refused only by
  another transaction's undecided lowering (§4.3) waits the same way with
  the arms exchanged: that transaction's commit admits it, its abort makes
  the refusal true. A transaction whose net on the group is positive is
  waited for first.

  The conditions, stated here because this is the bullet that gets cited:
  the statement must be on a path that can **park** (the synchronous
  `Dispatch` and the KWP load path's `ExecuteInsert` still refuse at once);
  it must have **written nothing yet**, so a bulk `INSERT` past its first
  row and an `UPDATE` past its first written row are refused rather than
  waited — which is the common case for a bulk statement, not an edge; an
  `UPDATE` that has already **reserved** for an earlier assertion on the
  same relation is refused too, because its reservations are invisible to
  the re-runnability test and a re-run would count them twice; and the wait
  ends at the lock family's fault net like any other.

The wait is the lock family's, not a mechanism of this protocol's own: it
is recorded where every other wait in M2 is, so it is bounded by the same
fault net, refused where it would close a cycle in the same wait-for
graph, and offered only on a path that can park — the synchronous
`Dispatch` still answers the violation at once, which is what
`AssertionEnforceTest`'s own cell pins. The contended resource is a
**group** and not a row, so a refusal that names a waiter names the
assertion and never a key, on both arms: an `INSERT`'s id is not issued at
admission time (the admission runs first so that a refused row burns
nothing), and an `UPDATE`'s row is the one *being written* rather than the
one being waited for — the holder of a group reservation may never have
touched it.

**And reaching the fault net means something different here.** For a row it
is a defect report (AO-R8): a wait ends at the holder's decide, so the
clock ending it means a deadlock went undetected or a holder is stuck. A
group is held for a transaction's length and every writer touching one
account serialises on it, so the net is reached by ordinary contention. The
refusal says so rather than sending an operator after a stuck holder.
A group wait carries no bound of its own: one net per statement (AO-R8),
the operator's mark on AO-0 item 22
(`instructions/v3.0.0/raft-marks-2026-09-29.md` §10).

### 6.3 Interaction with MVCC

Reservations are orthogonal to tuple visibility: they constrain admission,
not reads. Undo integration (step 5) is mandatory for correctness. Row
locking (Keystone lock byte) is not used by this protocol — and since AO-R3
the byte is not used by anything: the lock family holds no persisted bit,
the tuple `X` being the header's `trx_id` stamp. What this protocol does
use since AO-S6e-c is the family's **wait**, and §6.1 and §6.2 say where.

---

## 7. Durability and recovery (AS6)

- Bound Cabin pages are headered, checksummed (S9), and cached through the
  standard buffer pool, which is the instance's one frame table since AM-S2 step 3 (`page.md` S7).
- WAL record types (extends `wal.md`):
  - `ASSERT_RESERVE` — entry append + group delta (statement time);
  - `ASSERT_COMMIT` — **no longer written since CK** (CK-R3); its number is
    never reused and replay still folds one in a log written before CK
    (CK-Q4), clearing a bit no reader trusts;
  - `ASSERT_ROLLBACK` — compensating removal + negative delta (abort path);
  - `ASSERT_BUILD` — bulk records emitted by the CREATE-time builder;
  - `ASSERT_SNAPSHOT` — AS6a's per-checkpoint group-header base;
  - `ASSERT_PENDING` (34, since superblock 35) — written by each checkpoint
    right after an assertion's `ASSERT_SNAPSHOT` run, one per reservation the
    registry holds for a transaction not yet decided - pending, or taken out
    by an abort and not yet given back - naming the transaction in the
    envelope, the entry by page and index, its key, delta and departure bit
    (`ASSERT_ROLLBACK`'s payload and flag). A page entry carries no
    transaction id, so for a reservation the base already counts this is the
    only durable statement of whose it is (CL-R1). Not a page change; redo
    passes it;
  - `ASSERT_DROP` — teardown.
- Ordering: WAL-before-data, consistent with the existing contract.
- Recovery: replay restores group headers and entries exactly. A
  reservation of an explicit `ROLLBACK` is compensated by `ASSERT_ROLLBACK`.
  **A reservation undecided at a crash is given back at the mount since CL**
  (`instructions/v3.4.0/workorder-cl-assertion-reservations-of-an-undecided-transaction.md`):
  the mount hands the assertion pass the analysis phase's non-winners - losers
  and aborted alike, less `kBootstrapXid`, which writes no `TXN_COMMIT` and is
  treated as committed (`known-gaps.md`) - and the pass keeps what each owes: the base
  checkpoint's `ASSERT_PENDING` list, plus every `ASSERT_RESERVE` after the
  base, less each `ASSERT_ROLLBACK`. What an undecided transaction still owes
  when the scan ends is given back as a replayed rollback is - the entry
  marked `kEntryOrphaned`, the delta unapplied - unlogged, and redone at every
  mount until a checkpoint's base carries it. **The decision is the commit
  record's, never the entry's bit** (CK-R4), and a transaction the analysis
  never saw is left counted. Analysis does not note a transaction from
  `ASSERT_PENDING` alone: a checkpoint may list one whose commit lies just
  below the scan start (`wal.md` §12). A transaction undecided at a restore's
  or a PITR's stop point is given back the same way.
  The constraint is enforceable
  immediately at restart — **no rebuild scan, no enforcement gap**. "No
  rebuild scan" means no re-scan of the *relation*, which is what AS7's
  CREATE-time build costs; AS6a's linkage rebuild reads the cabin's own
  pages, whose size is the assertion's entry count and not the table's.

  > **AS6a — where assertion replay starts.**
  >
  > **The rule.** A Bound Cabin's group directory is made durable by a
  > **per-checkpoint snapshot of its group headers** —
  > `{group_id, key, count, sum}`, O(groups) — and assertion replay folds
  > `ASSERT_*` records **from the last checkpoint forward**, never from the
  > cabin's birth. Every entry carries the `group_id` of its group (§5.1),
  > so the header→entry linkage is rebuilt by scanning the cabin's own
  > pages rather than persisted.
  >
  > **A snapshot is a base only if it equals the fold of every `ASSERT_*`
  > record before it.** One core's event loop gave that for free; with every
  > core reserving into one registry (§6.1, AT-S5d) it is the registry's
  > directory latch, held across both a header change and the record that
  > describes it, and across a snapshot and the records that carry it. A
  > hold is in no snapshot: it becomes header when its record is appended.
  >
  > **Recovery order.** Ordinary redo restores the entry pages' format and
  > links and leaves every `ASSERT_*` record to the assertion pass → a
  > record before its assertion's base has its page half applied and nothing
  > folded → the snapshot is loaded → the cabin's pages are scanned and
  > bucketed by `group_id`, rebuilding the linkage → `ASSERT_*` records are
  > folded, page and directory, from the snapshot forward → the linkage is
  > reconciled → what an undecided transaction still owes is given back
  > (the recovery paragraph above, since CL). A `CREATE
  > ASSERTION`'s build entries all precede its own base, so an entry its page
  > lost before write-back is restored by the second step or not at all. An
  > `ASSERT_DROP` is never folded: the assertions recovered are the catalog's
  > after undo, and the record precedes the row's retire, so an assertion
  > the catalog still lists was not dropped. Bounded by the cabin's own
  > pages: not by the relation, and not by the log.
  >
  > **A snapshot is a run, and a run is whole by its own count** (AY-S8).
  > A cabin whose headers outgrow one record's payload is written as
  > several `ASSERT_SNAPSHOT` records back to back, each carrying
  > `chunk_index` and `chunk_count` (`wal/payload.hpp`). Recovery holds a
  > run's groups until all `chunk_count` chunks have arrived in order, and
  > only then restores them and walks the pages; what follows a chunk says
  > nothing about whether the run is whole, because under one stream
  > another core's record can land between two chunks. A run that stops
  > short - the scan ends inside it (a crash), or a chunk 0 of the same
  > assertion opens another run first (a failed append) - is **discarded,
  > never a base**: its missing groups would restore as absent, and an
  > admission check on that directory admits what the assertion forbids
  > (AY-Q7). A whole run after it is the base; with none, the assertion is
  > unrecovered (below). A chunk whose run
  > began before the scan's start is skipped. `chunk_count` is at least 1;
  > a record with 0 is Corruption - the word a pre-AY-S8 writer left, on a
  > version-18 volume the superblock no longer mounts (AY-Q6).
  >
  > **A run's record is the largest split's** (AZ-S3 as amended by the
  > audit's G17, on the operator's word of 2026-11-14):
  > `WalManager::shared_record_payload_bytes()`, the smaller of a segment,
  > the ring and `kLargestSplitRecord`, less the record header - about
  > 272 KiB at every legal size. Cut against the segment alone, a cabin past one
  > ring of headers had its first chunk refused by the append; cut against
  > the ring, a chunk on the shared stream fit only an empty ring, and above
  > one core the append's drains ran out while other cores refilled it and
  > fail-stopped the log. A split-sized chunk leaves room beside other cores'
  > records, as a `BTREE_SPLIT` does - improbable to refuse, not impossible
  > (`wal.md` §4.1). Admission's budget is the same number, so a group
  > admitted is a group a checkpoint can write.
  >
  > **A cabin no run can carry is refused at admission, and failed closed
  > at a checkpoint** (AZ-S3, AZ-R3). A run cannot carry a group larger
  > than one record, or more than 65,535 chunks. The writer refuses both
  > `NotImplemented` before any chunk is appended (AZ-Q2: the bound is the
  > format's, and a later release can widen it). Two doors keep that
  > refusal from being where it is met:
  >
  > - **Admission** refuses the write that would open such a group, with
  >   `NOT_IMPLEMENTED` naming the assertion, before anything is placed.
  >   The key's limit is its largest record's - `ASSERT_RESERVE`, an entry
  >   and the key - and that record's `u16` key length, 65,535 bytes, which
  >   is the smaller at the defaults. The run's limit is conservative: the writer cuts greedily,
  >   so every chunk but the last closes holding more than the budget less
  >   the chunk's fixed part and the cabin's largest group, and headers
  >   within 65,534 of those cannot need 65,536 chunks. A group another
  >   statement is about to open counts, so two admissions cannot each take
  >   the last room. The registry learns the budget from every dispatcher
  >   with a log; one with none admits every group.
  > - **A checkpoint** that meets such a cabin anyway - one a volume built
  >   before AZ-S3 holds - evicts the assertion and marks it unenforceable
  >   inside its snapshot hold, then carries the rest and completes. The
  >   relation's writes are refused `CannotEnforce` until `DROP` and
  >   `CREATE` (§6.1) - **per row, not only per statement**, so a statement
  >   the eviction lands in writes nothing more past it. A mount whose scan
  >   starts at or after that checkpoint finds no base for it, so it comes up
  >   unrecovered; one that starts earlier revives it, and its own completion
  >   checkpoint fails it closed again. Either way the mount completes. Before AZ-S3 the refusal
  >   failed the checkpoint: no core-0 checkpoint completed while the
  >   assertion lived, and the next mount's completion checkpoint failed the
  >   mount.
  >
  > A `CREATE ASSERTION` over rows that already hold such a group is refused
  > by the log where its build or its base is logged, not at admission.
  >
  > **Two writers make a base, and their runs never cross.** Core 0's
  > checkpoints write a run for every assertion the registry enforces, and
  > `CREATE ASSERTION` writes one for its new cabin as it is adopted (§8.1).
  > Both append under the directory latch, the create's run and its
  > adoption under one hold (AZ-S2), so two runs of one id never
  > interleave, and every checkpoint after a create's run names the
  > assertion.
  >
  > **An unrecovered assertion stays unrecovered until it is dropped and
  > created again.** Its relation's writes are refused on every core
  > (§6.1). No checkpoint snapshots it - a checkpoint snapshots the
  > registry's enforced assertions only - so a later mount finds no base
  > either; `DROP ASSERTION` clears the refusal and `CREATE ASSERTION`
  > builds a new directory.
  >
  > **Why not from `ASSERT_BUILD`.** Starting replay at each cabin's build
  > record makes RTO a function of the assertion's lifetime, but the
  > disqualifier is not speed — it makes correctness depend on the WAL never
  > recycling the segment holding that record. `wal.md` §13 lists retention
  > as ordinary operational configuration, and a retention setting that
  > silently becomes a correctness setting is the wrong coupling.
  >
  > **Why the snapshot is headers-only, and why the entry carries the id.**
  > A header's entry-list is not O(groups): `BoundCabin::Apply` and
  > `ApplyDeparture` append one `(page_id, index)` pair per entry a build or
  > a fold applies, so the linkage is O(all writes, forever). A recovery
  > cannot do without it either — while it folds, `Unapply` answers
  > `NotFound` when the pair is absent, so a reservation
  > made before a checkpoint and rolled back after it would fail the mount.
  > Carrying `group_id` on the entry and on `AssertEntryPayload` is what
  > makes the linkage reconstructible instead, and reduces the snapshot to
  > the group count.
  >
  > **The chain is O(all writes, forever) too**, so its walks - the
  > mount's adoption of its tail and its re-link from the pages - are
  > bounded by a cycle check, not a length, since the audit's G25
  > (`storage::PageChainGuard`): a 2^20-page budget refused a long-lived
  > assertion's revival as `Corruption`. The chain grows only at its tail
  > and never frees a page, so no legal walk revisits one.
  >
  > **Unchanged:** the write amplification budgeted below, the admission
  > check, and its O(1) read.

  > **AS6b — an aborted entry is distinguishable on the page.**
  >
  > `AssertionEnforcer::AbortTxn` removes an aborted reservation's entry
  > from the group's list but leaves the bytes on the page by design — the
  > orphaned slot is the recorded leak that rides on purge. AS6a's linkage
  > scan must not attach those bytes as a live entry, and an abort *before*
  > the last checkpoint has its `ASSERT_ROLLBACK` outside the fold's range,
  > so folding cannot repair it. (The aggregate is right either way — it is
  > the snapshot plus the folded deltas, never a re-sum; what a mis-attached
  > entry breaks is §5.2's proof, `VerifyAgainstEntries`, which would report
  > `Corruption` for a directory that is right.)
  >
  > **The rule.** `flags` bit 3, `kEntryOrphaned`, is set on the entry when
  > its reservation aborts, by the live path and by `ASSERT_ROLLBACK` replay
  > alike, and the linkage scan skips a marked entry. Bit 3 reads 0 on every
  > entry written before the flag existed and "0" means "not aborted", which
  > is true of them.
  >
  > **The fold answers the other order.** A mark is durable as soon as the
  > checkpoint that flushed its page completes, so *reserved before the
  > checkpoint, rolled back after it, page on disk before the crash* has
  > the walk skipping an entry whose `ASSERT_ROLLBACK` is still inside the
  > fold's range. The compensation must happen anyway (the base snapshot was
  > taken while the reservation was live and counts its delta), so
  > `ReplayRollback` **restores a linkage the walk deliberately did not**
  > before calling `Unapply`. `Unapply`'s missing-pair `NotFound` stays a
  > name check for the live abort path, where the pair comes from the
  > transaction's own reservation list; a rebuild is entitled not to have
  > restored it.
  >
  > **Cost, stated (since CK).** A commit pays nothing at the page (CK-R2).
  > `AbortTxn` walks reservations one at a time and pays one page fetch, one
  > `Open`, one WAL record and one `StampPageLsn` per *reservation*, because
  > `ASSERT_ROLLBACK` carries one group key per record. Before CK a commit
  > paid those per `(assertion, page)` group, which cost about 40 to 70 ns
  > per reservation at the `COMMIT` statement (CK-S0, `bench/v3.4.6/results-ck-s0-settle-v3.4.6-12-gb66a0dbe.md`).
  > The abort's batching is out of CK's scope (CK-Q6 (a)).

- Verification: `VerifyAgainstEntries` re-sums entries against group headers.

Write amplification budget: one 32 B entry + one small group-delta WAL record
per checked write. Documented as an accepted product cost of enabling an
assertion on a relation.

---

## 8. Lifecycle and catalog (AS7, AS10)

### 8.1 CREATE

The build runs **inside the CREATE statement**, not in a background
scheduling group, and **yields its core between slices of relation leaves**
(A1 stage 2, `sched.md` §3), as the index backfill does:
`exec::AssertionBuild::Step` incorporates up to
`exec::SlicePolicy::pages_per_slice` (64) leaves at a time
(`exec::IncorporateLeaf`, walked by `exec::LeafCursor`). Where the
statement can park and holds the relation `X` (`DispatchAsync`), the walk
runs on after the head returns, handed on in `DispatchOutcome::build_run`
(`server::AssertionBuildRun`). A dispatcher with no lock table takes no `X`
and runs the walk whole inside the statement, as a statement that cannot
park does; it never yields, so on one cooperative core no write can
interleave with it, and §8.1a's membership protocol is met trivially. **On
more than one core the build holds the relation `X`** (AT-S5e, the
operator's mark on `workorder-at-m3-uniformity.md` AT-0 item 13), from
before its head to the end of its tail - after the publish and
`AwaitDdlDurability` - and across every yield between: every writer of the
relation holds its `IX` from before its admission until it decides, so the
build starts when none is mid-statement and every writer arriving during
it, on its own core in a gap between two slices or on another, parks
until the directory is adopted, then re-runs against it - however long the
build runs, since the build reports its progress to the waiters' fault net
(`txn.md` §5, `txn/holder_progress.hpp`). **On a relation
other relations reference, the `X` waits for every open child writer too**
(D9(a), AY-Q4; `foreign-keys.md` §2c): a child writer holds the parent
relation's `IS` until it decides, so a steady stream of child writers can
refuse the `CREATE` `TxnConflict` at the lock family's 1 s fault net, as
AO-0 item 25 accepts for `DROP TABLE`. The holder is a
transaction of the statement's own, rolled back at its end
(`ddl-transactional.md` §5f), and owned by the run (`DdlBuildLock`), so a
build handed on keeps it until its tail releases it. Without the `X` a
write on another core, or on the build's own core while it yields, could
land a row the scan had passed before the adoption, in neither the cabin
nor the scan; §8.1a's membership protocol, which would reconcile such a
write, is not built, and the `X` is why it need not be. **Each slice reads
under a check view minted for it** - latest settled state
(`CommandDispatcher::SettledView`) - since no view is held across a park;
under the `X` a later view can only see decided what an earlier one saw in
flight. A row written by a transaction still in
flight when the build reads it refuses the CREATE with `TxnConflict`,
retryably — counting it and losing the abort would overstate the group
forever, and skipping it and seeing the commit would understate it. **A
cancel is taken before the first slice and at each slice boundary**
(`protocol.md` §10): the build ends `CANCELLED` and is discarded as a
refused one is, and an open explicit transaction is left failed (the
operator's ruling of 2026-10-21, `ddl-transactional.md` §5f). A build run
whole takes no cancel; the session's next frame does.

The steps below are three parts of `exec::AssertionBuild` - `ForCreate`
(validation, the cheap refusals, the id and the chain's root), `Step` (the
build, a slice at a time) and `Finish` (the publish) - and all three run
where the session is (§6.1). **The build is adopted into the registry before the publish,
and AS6a's base is logged under the same hold of the directory latch**
(AZ-S2, `AssertionEnforcer::AdoptLogged`). A core-0 checkpoint snapshots
exactly the registry, so a create adopted after its row left a window in
which a checkpoint wrote a run without it; once the redo start passed the
create's own run, a mount found no base and the assertion came up
unenforcing. Adopted first but logged outside the hold, a checkpoint's run
of the same id could cross the create's chunk by chunk, and recovery
discards both (§7, AS6a). The adoption is safe before the row wherever the
dispatcher takes the relation `X`, which is held across all of it: no writer
meets the assertion before it is published. The dispatcher takes none with
no lock table. **The target is resolved once, under a settled view, and the
oid it names is the one locked and the one built**: a relation an open
transaction created - the session's own included - is refused `NotFound`
with its byte, as is a name dropped while the build waited for the `X`; a
name that resolves to another oid once the `X` is granted (dropped and
re-created meanwhile) is refused `TxnConflict`. Settled rather than the
session's view because the statement reads settled state, and because a
repeatable-read transaction's view would keep naming a relation dropped and
re-created since its `BEGIN`, refusing every retry. **The catalog memo is
made current right after the grant** (`Catalog::Revalidate`, in
`HandleAssertion`), before the name is resolved again and the head
resolves its columns: a `RENAME COLUMN` another core finished between the
statement's boundary and an uncontended grant would otherwise leave the
build resolving its columns against the schema before it, and publish a
canon naming a column that no longer exists (`alter.md` AL4a). **The
assertion's name is asked again at the publish**, before anything is
adopted: one taken while the build yielded is refused `AlreadyExists` with
the head's message (`InsertAssertion`'s guard under the root page's hold
still decides across cores, AT-S17).
**A publish that is then refused evicts the directory** before its
`ASSERT_DROP` (a row whose own log fails stays on its page:
`docs/inflight/bugs/an-assertion-row-whose-log-fails-stays-on-its-page.md`, closed: `git show d83bd502^:<path>`); a refused base adopts nothing and logs the `ASSERT_DROP`
too. **A build destroyed before its publish** - its statement's frame
destroyed at a suspension, a core torn down with the statement queued -
logs the `ASSERT_DROP` from its destructor, as this core, and releases the
`X`; its pages and id leak as a failed build's do. What remains is an
`ASSERT_SNAPSHOT` for an assertion whose publish failed — a base for a
cabin no catalog row names, which no mount folds, since a mount folds only
what `ListAssertions` returns.

1. Create-time validation (§3.1).
2. Full scan of the target relation where the session is, inside the
   statement, a slice of leaves at a time with a yield between (whole
   where the statement cannot park or holds no `X`).
3. Build Bound Cabin entries and group aggregates; emit `ASSERT_BUILD` WAL.
4. If any group violates the bound ⇒ CREATE fails with `AssertionViolation`
   naming the first violating group; the partial build is discarded with
   its `ASSERT_DROP`. A cancel at a slice boundary discards it the same way,
   with `CANCELLED`.
5. At success the Bound Cabin exactly reflects all admitted rows, and
   enforcement begins atomically at cutover (§8.1a).

### 8.1a Cutover: the membership-check protocol

**A row counts as incorporated if and only if its tuple key is present in the Bound
Cabin.** Not inferred from tuple key ordering, not from scan position, not from a
watermark. The Cabin is the sole source of truth about its own contents.

A tuple key watermark ("already scanned" ⇔ `tuple_key <= watermark`) is not used: it would
rest on every row written behind the scan carrying a tuple key above it, which
`docs/rules/keystoneid-invariant.md` K3 withholds: issued keys ascend in issue
order, not in placement order (at `cores > 1` an id issued before a higher
one that was placed first lands below it, BD-R2), and a named key carries
no order at all - a btree places one wherever it sorts, below keys the
scan has passed (BD-R7,
`instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`).

Membership removes the external assumption rather than repairing it.
Correctness reduces to **check-then-apply atomicity** — classify the row,
then apply its delta, with nothing in between. A build that never yields
provides it on one cooperative core, because both happen inside one
uninterruptible step. A build that yields between slices does not, and
neither does a second core; for both the build's relation `X`, held from
before its first leaf to after its publish and across every yield, makes
the question not arise (§8.1): no writer of the relation runs in a gap, on
the build's core or another. The protocol is not built.

*What follows from it.*

- **Builder scan order is correctness-irrelevant.** Plain page order is
  enough; the builder needs no ordering guarantee from the storage layer and
  imposes none.
- **Build-time write deltas apply at commit time**, which keeps undo
  integration out of the build phase entirely — the abort path during a build
  is the ordinary one, not a second protocol.
- **Membership lookups cost something, but only while building.** For a
  `COUNT` assertion the per-group entry set is bounded by the assertion's own
  bound, so the lookup is small by construction; for a `SUM` assertion it is
  not bounded.
- **Publish is the single commit point.** Final validation, the
  `sys.assertions` row and plan-cache invalidation happen in one step, so no
  crash timing can leave an assertion partially enforced: either it is
  published and enforcing, or it does not exist.

### 8.2 Catalog

`sys.assertions` (bootstrapped on its fixed page, `Catalog::BootstrapDeclarations`), in schema order:

| Column | Type | Notes |
|---|---|---|
| id | int64 | the row's own Keystone id, which is the assertion's id (issued by the engine, and no id is issued twice: `keystoneid-invariant.md` K1, K3) |
| target_oid | int32 | RESTRICT on relation drop |
| cabin_root | int64 | Bound Cabin anchor page id |
| flags | int32 | reserved (deferrable/not-valid bits), written 0 |
| name | varchar | unique |
| source_text | varchar | full declaration verbatim; the `GROUP BY` list is recovered by re-parsing it, so there is no column cap and no sibling relation |

**One of the two catalog relations in user tuple format**, with `sys.transitions` (`catalog/well_known.hpp`
`kSysAssertionsTable`): its text is var-heap spilled like any user cell, so
its readers live above `catalog/` (`exec/assertion_catalog.hpp`).

### 8.3 DROP

`DROP ASSERTION` removes the catalog row and tears down the Bound Cabin
(`ASSERT_DROP`). It touches no page: the Bound Cabin chain stays allocated,
and its frames resident, until a restart - a stated leak
(`drop-table.md` DT1's list; a dropped relation's reclaim never frees a
Bound Cabin page). `DROP TABLE` on a relation with
assertions fails with `Restrict`.

---

## 9. Observability (AS10)

ANALYZE gains an `Assertion` line per checked statement:

```
Assertion  checks=1  reserved=1  violations=0  group_dir_probes=1
```

Production counters (per assertion, in the stats system): admission checks,
violations, reservations rolled back by abort, hint-heal events. Dev-mode
profiling hooks follow the established dev/production split.

---

## 10. Product constraints and non-goals (v1)

Documented, truthful limits — all violations of these produce a refusal
(§2's code rule) or a create-time error, never silent degradation:

- Predicates: `COUNT(*)` and `SUM(int64 col)` upper bounds only (AS1, AS11).
- Single relation per assertion (AS8).
- Statement-time enforcement only; no deferred mode (AS3).
- Bounds are non-negative integer literals.
- No `HAVING`-style filtered groups, no `WHERE`-scoped (partial) assertions.
- `AVG`, `MIN`, `MAX` bounds: refused (MIN/MAX are not incrementally
  maintainable under deletion without extra structure).
- uint64 SUM: `Unsupported` (AG3 parity).
- Assertions on relations with Waystone/pattern features remain fully
  compatible: Bound Cabin is an independent instance and does not alter
  Observational Cabin, trail, or pattern behavior.
