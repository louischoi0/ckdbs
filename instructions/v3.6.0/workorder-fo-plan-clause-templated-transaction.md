# Work order FO - the plan written in the statement: a `PLAN` clause that is SQL, finer pins, and templated transactions the engine keeps compiled

Status: **CLOSED 2026-11-30 in workflow mode** (S0 to S4; S5 to S7 are
FQ's). **Opened 2026-11-30 in workflow mode** on branch `wf-fo` (runner run
1796033558619, auto gate on; §5's marks below are CLA's proposals adopted
under it). Written
(`instructions/v3.5.0/raft-marks-2026-11-30.md` §11), on the operator's word (§0), by CLA in a Claude Code session on
`worktree-fo-plan-clause-templated-transaction` from `b43c374d3`
(`v3.5.2-8-gb43c374d3`), documents only. **Nothing was built, run or
measured.** **No item of §5 is marked**: each carries CLA's proposal, and
FO-S0 waits for the operator's word. **FO-S1's grammar (§3) is the part the
operator asked for first**; everything after it is ordered behind it.

**Amended 2026-11-30 on the operator's word** (`instructions/v3.5.0/raft-marks-2026-11-30.md`
§18: follow-up milestones for S3, S4 and S5 to S7 "if they are needed").
**FO is S0 to S4.** S5, S6 and S7, with FO-Q8, FO-Q9 and FO-Q10, are
`workorder-fq-templated-transaction.md`'s; §4.5 below stays as the design
FQ starts from and is no longer a stage of this order. Who an agent's
session may be - the half of S4 this order leaves open - is
`workorder-fr-agent-role.md`'s. S3 stays here: it is the same production
reaching its second surface (FO-R4).

Tags: `[operator]` the operator's word; `[source-read]` read by CLA in the
tree at `b43c374d3`, with `path:line`; `[reported]` read at `b43c374d3` by a
sub-agent of the writing session and **not re-read line by line by CLA** -
FO-S0 re-reads each before a stage rests on it; `[design]` CLA's, unbuilt;
`[quiet-wrong]` where a wrong choice turns a correct answer into a wrong one
with no error. Nothing is `[measured]`.

Related: `instructions/v3.4.0/workorder-cx-managed-plans.md` (the plan as a managed object:
CX-R1 to CX-R11, the vocabulary FO reuses), `docs/conceptnotes/cn1-agent-operable-optimization-surface.md`
(the agent as a session, B1-B3, R1-R6), `docs/conceptnotes/cn11-templated-transaction.md`
(the template, and its ten unmarked decisions O1-O10),
`instructions/v3.5.0/workorder-ea-prepared-statement-reuse.md` and
`instructions/v3.5.0/workorder-eu-prepared-chain-reuse.md` (the kept parse and the kept chain),
`docs/spec/parser-v2.md` I11, I11a, I12, `docs/spec/plan-stats.md`,
`manual/sql/sql.md` (`CREATE PLAN`, under SELECT).

---

## 0. What FO is

`[operator]` (2026-11-30, given in Korean, rendered here): *"I am going to
write a new milestone now. Working together with an AI, it must be possible
to set, for each SQL statement, an optimized plan that fits its situation.
It is a feature like Oracle's hints. First: a hint is not treated as meta
information in an Oracle-style comment - KDBS has the concept that the hint
itself is SQL. And it must be possible to register frequently used queries
on the server as a templated_transaction, and a templated_transaction
registered this way must be cached and optimized at the core engine level.
First of all, an interface that handles the execution plan in fine detail,
as an explicit syntactic structure, must be written first."*

`[design]` Restated in this tree's terms, FO has three parts and one order
among them:

1. **The plan clause** (§3, FO-S1 to FO-S3). A statement states its own
   plan in a clause of the grammar: `PLAN ( ... )`. It is lexed, parsed,
   bound, fingerprinted and refused as any other clause is. No comment
   carries meaning - the lexer discards `--` comments
   (`[source-read]` `src/parser/lexer.cpp:80`) and FO does not change that.
2. **The agent's loop** (§4.4, FO-S4). An AI is a session (CN-1 B1-B3): it
   observes through `sys` views and `ANALYZE`, asks through `ADVISE PLAN`,
   and acts by writing a clause, a stored plan or a template. The engine
   links, calls and consults no model.
3. **Templated transactions** (§4.5, FO-S5 to FO-S7). A named,
   parameterised body of statements registered in the catalog (CN-11),
   whose parse, bindings and compiled chains the engine keeps for the
   instance, and whose plans are decided when it is registered.

**The order**: the grammar first (the operator's last sentence). FO-S1
ships the clause over the vocabulary `CREATE PLAN` already has; FO-S2 adds
the finer units; the template stages wait for CN-11's marks (FO-Q9).

### 0.1 Not in FO

- A hint in a comment, in any spelling.
- Any model, heuristic service or network call inside the engine (CN-1 §1).
- A new join method, a new access structure, parallel execution, or a
  rewrite of a statement into another. FO chooses among what the ladder
  already has (`[source-read]` `src/exec/step_compiler.cpp`, section 4,
  from `:3723`).
- Control flow, variables, cursors or triggers in a template (CN-11 §7).
- A version number, a tag or a push.

## 1. The tree as read at `b43c374d3`

### 1.1 A plan can be set today, but only beside the statement

- `[source-read]` `include/kds/exec/admin_plans.hpp:19-47`. `CREATE PLAN
  <name> FOR <statement> VARIANT ...` attaches a plan to a statement
  **shape**. A variant is a join order (`CapturedOrder`), a rule over the
  statement's arguments (`PlanRule`), and per relation at most one
  `ArmPin`.
- `[source-read]` `admin_plans.hpp:121-151`. `ArmPin` holds an arm class
  (`kLadder`, `kTupleKey`, `kIndex`, `kCabin`, `kScan`), `forbid`, a name
  (an index, or a Cabin's column) and a build pin (`kOn`, `kOff`).
  `Admits()` is how the ladder asks it.
- `[source-read]` `admin_plans.hpp:163-175`. Eight access kinds fold into
  four classes (`ArmClassOf`): a pin cannot tell a point lookup from a key
  set or a range, nor an index probe from an index range.
- `[source-read]` `src/exec/plan_ddl.cpp:56-232`. The variant's text is
  read by `ParseVariant` over the statement lexer: `VARIANT`, `WHEN`/`ELSE`,
  `ORDER (...)`, `ACCESS ...` (`:101`), `BUILD ...` (`:179`). This is a
  second parser beside `src/parser/parser.cpp`, asked by the plan DDL only.
- `[source-read]` `include/kds/exec/join_order.hpp:94-141`. A compile takes
  its plan sources through `PlanOptions`: `admin`, `captured`, `memo`,
  `statistics`, `search`. **No field carries a plan the statement itself
  wrote.**
- `[source-read]` `manual/sql/sql.md:1463-1627`. The stored plan is an
  admin statement, outside a transaction, one plan a shape, matched by
  fetch id and every relation oid (CX-R3). A statement with a subquery in
  its `WHERE` takes none.

**So**: a plan is an object an administrator manages out of band, keyed by
shape. A statement cannot say how *this* execution should run, an
application cannot ship a plan with its SQL, and an agent that wants to try
two plans for one shape must replace a shared object between runs.

### 1.2 The ladder's rungs

`[source-read]` `src/exec/step_compiler.cpp`, section 4: the four `Admits`
gates (`kTupleKey`, `kIndex`, `kCabin`, `kScan`) and the assignments of
`kLookup`, `kProbe`, `kRange`, `kIndexProbe`, `kIndexRange`, `kCabinProbe`,
`kFilterScan` and the driving step's `emit_order`.

`[reported]` The rungs in rank order (`step_compiler.cpp:3723-4026`): tuple
key equality (literal `kLookup`, earlier or outer column `kProbe`); tuple
key `IN` (a key set); embedded primary key probe, two-sided tuple key range
(`kRange`), embedded-key window; a literal secondary index, with the hashed
primary key's home; a correlated index probe; the Cabin arms (column,
expression, predicate, correlated with the build's fallback, cover, key
set); the filter scan; the statement-local build annotation; an open or
strict tuple key range, then a strict index window; and, for the driving
step only, an ordered index walk that elides `ORDER BY`.

`[reported]` Every arm sits over a residual that still holds the whole
predicate, the key equality included (`include/kds/exec/step_chain.hpp`), so
any step taken down to a walk returns the same rows. **This is what makes a
plan clause result-neutral** (FO-R2), and FO adds no arm that lacks it.

### 1.3 Identity

`[reported]` `src/parser/lexer.cpp:111-128`, `src/parser/fingerprint.cpp`.
The lexer folds every token once into the fingerprint: `pattern_id` (the
shape, literals as one marker), `arg_hash` (the literals), and `fetch_id`
(the shape with the leading `SELECT`'s select list left out, the window
closing at the top-level `FROM`). `fetch_id` keys Waystone opt-ins and
trails, captured and administrator's plans, and statement statistics.
`[source-read]` `include/kds/parser/fingerprint.hpp:100-109`, `:203`:
`pattern_id` is persisted, a change to the algorithm is a format change, and
`kFingerprintVersion` is 2.

### 1.4 What is kept between executions today

- `[reported]` `include/kds/parser/kept_parse.hpp`. A named statement's
  parse is kept with `?` as typed holes (EA).
- `[reported]` `include/kds/exec/kept_chain.hpp`. A named `SELECT` whose
  chain is tuple key lookups and probes alone keeps its compiled chain and
  patches its `int64` holes (EU P3-K); every other shape compiles at every
  execution.
- `[source-read]` `instructions/v3.4.0/workorder-cx-managed-plans.md` §8, "CX-S6 - done
  2026-11-18: measured, no cache built". A general compiled-chain cache was
  measured and not built. **FO-S0 re-measures that premise before FO-S6
  builds one for templates** (CLAUDE.md, Working Rules: re-measure a premise
  before building the fix).
- Both are **per session** (a session holds at most 64 named statements,
  CN-11 §2). Nothing compiled is shared by the instance.

### 1.5 The template is a concept note with ten open decisions

`[source-read]` `docs/conceptnotes/cn11-templated-transaction.md:3-5`, `:329-344`.
CN-11 (`CREATE TEMPLATE ... AS ... END`, `CALL`, a positional `CHECK`) is a
concept, and *"no work starts on this note until the operator rules on
§9"*. O1 to O10 are unmarked. FO takes the note up; it does not mark them
(FO-Q9).

## 2. Rules

- **FO-R1 - the plan clause is SQL** `[operator]`. It is a production of
  the statement grammar, read by the statement parser into the statement's
  AST. Nothing outside the grammar - a comment, a session flag keyed to a
  text pattern, a magic string - carries a plan.
- **FO-R2 - a clause never changes a result** `[quiet-wrong]`. CX-R2
  carried whole: an item selects only among arms the ladder could legally
  take for that step, legality is checked at every compile, located rows
  are re-checked against the whole residual, and nothing forces an arm. A
  join order is any permutation of an inner-join block, which returns the
  same rows; without `ORDER BY`, emission order stays no contract
  (`parser-v2.md` I12).
- **FO-R3 - a written clause is never silently dropped** `[design]`. This
  is what separates it from a comment hint. A clause that is wrong on its
  face - an unknown binding, an index that does not exist, a pin no
  execution of the statement can meet, an item written twice for one
  relation - is refused at the offending token's byte, by the three codes'
  rule (`include/kds/base/status.hpp`): `InvalidArgument` simply wrong,
  `NotImplemented` not built, `Unsupported` not admitted. A clause that is
  right on its face and that one binding's values leave nothing for is
  FO-Q2's: whichever arm is marked, the statement's reply says which
  happened.
- **FO-R4 - one vocabulary, one parser, one form, one printer** `[design]`.
  The items of a clause and the body of a stored plan's variant are the
  same production (`plan_items`, §3.2). `plan_ddl.cpp`'s variant reader
  becomes that production's reader, in the statement parser; both surfaces
  build the same `PlanVariant` and `ArmPin`; and `ANALYZE` prints a
  statement's plan **as a clause the parser reads back** (§4.2). No second
  spelling names a pin (CLAUDE.md: never a second name for one quantity).
- **FO-R5 - no model in the engine** `[operator]` (CN-1 §1, restated). An
  agent has no path a user does not have. FO adds statements and views,
  never a hook.
- **FO-R6 - a statement without a clause pays nothing** `[design]`. The
  clause is found by the parse the statement already runs. The point path
  leaves the compile where it leaves today (CX-R6). The close measures it
  (§7).
- **FO-R7 - a clause holds no value** `[design]`. No literal and no `?`
  appears in a clause. `ARG(k)` numbering, `arg_hash`, `literal_count` and
  a kept parse's holes are those of the statement without it.
- **FO-R8 - a clause governs its own block** `[design]`. It names only the
  bindings of the query block it closes, by alias, or by table name where
  there is no alias, as a variant does today. A subquery's block takes its
  own clause inside its own parentheses. A view's inner relation is named
  by its path (`v.o`), as a stored plan names it (DP-Q7).
- **FO-R9 - a template is statements, and its compiled form is droppable**
  `[design]`. Each body statement keeps its own fingerprint (CN-11 §3) and
  may carry its own clause. What the engine keeps for a template is a
  cache: discarding it costs a compile and changes no result, as with
  every structure the engine learns.

## 3. The grammar (FO-S1, FO-S2) - the first deliverable

Everything here is `[design]`. The words are matched as identifiers by
text, as `CHECK` and `GROUP` are; **nothing is reserved** (CLAUDE.md,
Working Rules).

### 3.1 Where the clause stands

```
select_block  := SELECT ... FROM ... [WHERE ...] [GROUP BY ...] [ORDER BY ...]
                 [LIMIT n] [OFFSET n] [plan_clause]
update_stmt   := UPDATE ... SET ... [FROM ...] [WHERE ...] [plan_clause] [RETURNING ...]
delete_stmt   := DELETE FROM ... [USING ...] [WHERE ...] [plan_clause] [RETURNING ...]
plan_clause   := PLAN [STRICT] '(' plan_items ')'
```

- The clause is the last clause of its block: after the pagination tail of
  a `SELECT`, after the `WHERE` of a write and before its `RETURNING`.
- **`PLAN` begins a clause only where a `(` follows it.** `FROM t plan`
  keeps naming an alias, and a column named `plan` stays a column. S0
  confirms that `PLAN (` in that position is a parse refusal today, so no
  statement that runs now changes meaning.
- A subquery carries its own clause inside its parentheses:
  `WHERE EXISTS (SELECT 1 FROM l WHERE l.user_id = u.id PLAN (ACCESS l INDEX loans_user_idx))`.
- `FOR UPDATE` with a clause, an `INSERT ... SELECT`'s `SELECT` with a
  clause, and a statement the query layer answers (`parser-v2.md` I19) are
  FO-Q6 and FO-Q7.

### 3.2 The items

```
plan_items  := plan_item { plan_item }           -- each kind at most once
plan_item   := order_item | access_item | build_item | trail_item

order_item  := ORDER '(' binding { ',' binding } [ ',' '*' ] ')'
access_item := ACCESS access_pin { ',' access_pin }
access_pin  := binding [ NOT ] arm
build_item  := BUILD build_pin { ',' build_pin }
build_pin   := binding ( ON | OFF )
trail_item  := TRAIL ( ON | OFF )

arm         := TUPLE_KEY [ '(' key_form ')' ]
             | INDEX [ index_name ] [ '(' index_form ')' ]
             | CABIN [ '(' column ')' ]
             | SCAN
key_form    := POINT | SET | RANGE | HOME
index_form  := PROBE | RANGE | ORDERED
```

**Level 1 - the vocabulary that exists (FO-S1).** `ORDER (...)` complete,
`ACCESS <binding> [NOT] TUPLE_KEY | INDEX [<name>] | CABIN [(<column>)] |
SCAN`, `BUILD <binding> ON | OFF`. Their meaning is the stored variant's,
word for word (`manual/sql/sql.md:1479-1539`): an order names each relation
of the block once; a pin restricts the ladder and never forces it; `NOT
SCAN` is refused; `BUILD ON` beside a keyed pin is refused; a write takes
`ACCESS` alone.

**Level 2 - the finer units (FO-S2).** Each is a restriction inside a class
the ladder already ranks, so FO-R2 holds by the same argument. FO-S0's
inventory confirms, per unit, that the rung is separable in the compiler
as it stands; a unit that is not is cut and named in the stage log.

| item | what it pins | the rung it restricts |
|---|---|---|
| `ORDER (a, b, *)` | a leading prefix; the engine orders the rest by its own sources (CX-R1) | the join search, entered with the prefix fixed |
| `TUPLE_KEY (POINT)` | one descent per row: a literal lookup or a probe | `kLookup`, `kProbe` |
| `TUPLE_KEY (SET)` | a key set, one descent per distinct value | `kLookup` with `key_set` |
| `TUPLE_KEY (RANGE)` | a range of the key, two-sided or open | `kRange` |
| `TUPLE_KEY (HOME)` | a hashed primary key's home descent | the hashed-key shortcut (`exec/hashed_key.hpp`) |
| `INDEX <name> (PROBE)` | an equality prefix | `kIndexProbe` |
| `INDEX <name> (RANGE)` | a window after the prefix | `kIndexRange` |
| `INDEX <name> (ORDERED)` | the ordered index walk that answers `ORDER BY ... LIMIT` with no sort; the driving step only | `emit_order` (`parser-v2.md` I11, `index.md` IX8c) |
| `TRAIL OFF` | this statement reads and records no Waystone trail, whatever its shape's opt-in | the replay gate (`waystone_replay`'s per-statement half) |
| `TRAIL ON` | refused `Unsupported` unless the shape is opted in: an opt-in is a logged act of its own (`WAYSTONE ON`) | - |

**What is deliberately not an item.** Hoisting an uncorrelated subquery is
not a choice (`step_chain.hpp`: its answer is the same for every outer
row). Filter scan against bare scan differ in statistics only. `sort_max_rows`,
`join_build_max_rows` and durability are settings with their own names. A
join method other than the nested loop and the statement-local build does
not exist.

### 3.3 Examples

```sql
-- The order, an index by name, and no build: every word is checked.
SELECT u.name, l.amount
FROM users u JOIN loans l ON l.user_id = u.id
WHERE u.id BETWEEN 100 AND 164
PLAN (ORDER (u, l) ACCESS u TUPLE_KEY (RANGE), l INDEX loans_user_idx (PROBE) BUILD l OFF);

-- Only the driver is fixed; the engine orders the rest.
SELECT ... FROM orders o JOIN lines n ON ... JOIN items i ON ...
PLAN (ORDER (o, *));

-- A write finds its rows by the walk, and says a miss is an error.
UPDATE orders SET status = 'closed' WHERE batch = 7
PLAN STRICT (ACCESS orders SCAN);

-- A typo is a refusal, not a silently ignored hint.
SELECT * FROM orders WHERE state = 'open' PLAN (ACCESS orders INDEX no_such_idx);
-- ERR InvalidArgument retryable=0 PLAN: relation 'orders' has no index 'no_such_idx' (byte 68)
```

### 3.4 What a clause is checked against, and when

| check | when | outcome |
|---|---|---|
| the production; an item kind written twice; a relation pinned twice | parse | `InvalidArgument` at the byte |
| every binding names a relation of this block; an `ORDER` names each once (or a prefix before `*`) | bind | `InvalidArgument` at the byte |
| a named index or Cabin exists on that relation | bind | `InvalidArgument` at the byte |
| the block may be reordered at all (an inner-join block with no subquery predicate, I12) | compile | `Unsupported` at `ORDER`'s byte |
| a pin's class can be met by this statement's text under some values | compile | `InvalidArgument` at the pin's byte |
| the pin is met under **these** values; an order adds no sort its `LIMIT` does not bound (CC-Q10) | compile, every execution | FO-Q2 |

The first five do not depend on values, so a kept parse and a template
check them once. The last is asked at every compile, as a stored variant's
is (`admin_plans.hpp:41-46`).

## 4. Semantics beyond the grammar

### 4.1 The sources of a plan (amends CX-R1)

`[design]`, FO-Q3. First match wins:

0. **the statement's own clause**;
1. the chosen variant of an enabled administrator's plan (CX-R9);
2. under `fixed`, the shape's captured plan;
3. the search, or the written order, by `join_order`.

A clause that states part of a plan - an `ACCESS` with no `ORDER`, or a
prefix before `*` - fixes that part, and the rest comes from sources 1 to 3
with the stated part held. A statement with a clause is never captured, and
its search's answer is not installed for the shape.

### 4.2 `ANALYZE` prints a clause

`ANALYZE <statement>` already names each step's arm and marks a pinned step
`arm=plan`. FO adds one line, `plan_clause=`, holding the plan the
statement ran **as `PLAN (...)` text at Level 2's precision**, whatever its
source. Pasting that line onto the statement reproduces the plan. This
round trip is the unit test of FO-R4 and the agent's simplest act: run,
read, keep.

### 4.3 Identity (FO-Q4)

- The fingerprint's skip window gains a second span: the top-level clause.
  `pattern_id` and `fetch_id` are those of the statement without it, so a
  Waystone opt-in, a Cabin signal and access statistics keep following the
  shape, and no statement that runs today moves its hash.
- A third hash, `plan_id`, is the clause's tokens folded as the shape is (0
  where there is none). `sys.statement_stats`' row key takes it, so one
  shape under two clauses is two rows: calls, cost, refusals and
  `plan_declined` side by side.
- Whether `kFingerprintVersion` moves is decided by `fingerprint.hpp`'s
  bump rule and the golden corpus at FO-S1, not here.

### 4.4 The agent's loop (FO-S4)

`[design]` CN-1's observe-by-SQL, act-by-SQL, with what exists and what FO
adds:

| step | statement | state |
|---|---|---|
| find a shape that costs | `SELECT ... FROM sys.statement_stats` (`plan_source`, cost columns) | exists; FO adds `plan_id`, `plan_clause` |
| read its plan | `ANALYZE <statement>` | exists; FO adds `plan_clause=` |
| ask for a proposal, running nothing | `ADVISE PLAN FOR <statement>` | exists; FO lets the statement carry a clause, which is then the plan priced against the one in force, and answers single-relation statements with their arm |
| try a plan on one execution | the statement with `PLAN (...)` | FO-S1 |
| compare | `sys.statement_stats` by `(fetch_id, plan_id)` | FO-S3 |
| adopt for every caller | `CREATE PLAN ... VARIANT ... <plan_items>` | exists; FO-S3 widens the variant to Level 2 |
| adopt for one operation | the clause inside a template's statement | FO-S5 |

Trying a plan through a clause touches no shared object, needs no admin
role (FO-Q5) and leaves nothing behind: CN-1's R2 and R6 by construction.

### 4.5 Templated transactions (FO-S5 to FO-S7)

`[design]`, on CN-11 and waiting for its marks (FO-Q9).

- **Registration.** `CREATE TEMPLATE <name> (<param> <type>, ...) AS
  <statements> END`, `DROP TEMPLATE`, `CALL <name>(<arg>, ...)`: CN-11 §3,
  the spelling FO-Q8's. One call is one transaction. A body statement is
  any statement the grammar reads there, **its `PLAN` clause included**.
- **What `CREATE TEMPLATE` decides once.** Each body statement is parsed
  with its parameters as typed holes (the kept parse's mechanism), bound to
  oids, checked by §3.4's first five rows, and its plan fixed: its clause
  where it wrote one, else the plan sources' answer at that moment, stored
  with the template as a clause. **A template's plan does not move with the
  statistics**; `ALTER TEMPLATE ... REPLAN` (or drop and create) is the
  explicit act, as `DROP PLAN` re-arms a capture.
- **What the engine keeps (FO-S6).** One table for the instance, as
  `AdminPlans` is (`admin_plans.hpp:47-52`): per template an immutable
  object - the parses, the bound relations, the compiled chains with their
  holes, the write statements' compiled `WHERE` steps - handed out by
  shared pointer and read with no latch held. A call fills holes and
  compiles nothing. It is invalid when the instance's schema word or a
  named relation's catalog version has moved, and is then rebuilt from the
  stored text at the next call; a relation a template names is RESTRICTed
  from `DROP` and `RENAME` (CN-11 O9).
- **What the kept chain must grow.** EU P3-K rebinds `int64` holes of
  lookups and probes only. A template's statements need the other kinds and
  the other types, and a write's row walk. FO-S0 lists what each needs;
  this is the largest unknown of FO.
- **`CHECK`** (CN-11 §4) is FO-S7, and only on O10's mark.

## 5. Items for the operator (FO-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FO-Q0 | Is FO opened, and with what scope? | S0, then S1 to S4 (the clause and the agent's loop); S5 to S7 once FO-Q9 is marked | (b) S0 to S2 only, the grammar alone | (a), as amended (§18): S0 to S4 here, S5 to S7 FQ's; CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q1 | The clause's word and place. | `PLAN ( ... )` as the block's last clause, recognised only before `(` | (b) `USING PLAN ( ... )`; (c) right after `SELECT`, where Oracle's comment stands | (a); CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q2 | A clause right on its face that one binding's values leave nothing for (a pin unmet under these values; an added sort `LIMIT` no longer bounds). | **declined for that execution, said in the reply** (an `S_NOTICE` naming the item and its byte, `plan_declined` counted per `plan_id`), the statement running by sources 1 to 3; **`PLAN STRICT` refuses it instead**, with a code of its own (`PlanUnmet`, `retryable=0`) | (b) always refused, no `STRICT` word; (c) always declined, no `STRICT` word | (a); its `S_NOTICE` half is carried, not built: `wire::FrameKind::kNotice` is declared (`include/kds/wire/kwp.hpp:148`) and nothing emits it, so S1 says a decline in `ANALYZE` and `sys.statement_stats` alone (`known-gaps.md`); CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q3 | A clause against an administrator's plan for the same shape. CX-R9 `[operator]` says the administrator's plan outranks every value of `join_order`; a clause is not such a value. | **the clause first** (§4.1): it is the statement; an administrator who must stop a clause shipped in an application refuses it by FO-Q5's role | (b) the administrator's plan first, the clause declined and said so; (c) an instance setting choosing between them | (a); CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q4 | Identity. | §4.3: `fetch_id` without the clause, `plan_id` beside it, statistics keyed by both | (b) the clause inside `fetch_id`: a planned statement is another shape, with its own opt-ins and trails | (a); CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q5 | Who may write a clause. | any role that may run the statement: it changes that execution alone | (b) a role bit, `plan`, held by `admin` and granted to an agent's role | (a); CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q6 | Statements the query layer answers (outer joins, set operations, derived tables). | a clause there is refused `NotImplemented` at its byte in FO; `ACCESS` per walked relation is a later order | (b) `ACCESS` admitted for each native walk | (a); CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q7 | `FOR UPDATE`, and an `INSERT ... SELECT`'s `SELECT`. | `FOR UPDATE` takes `ACCESS` as the `UPDATE` it mirrors does (`txn.md` §5), no `ORDER`, no `BUILD`; `INSERT ... SELECT` takes the `SELECT`'s clause whole | (b) both refused `NotImplemented` in FO | **(b)**, CLA's changed proposal: `FOR UPDATE` finds its rows by an `UPDATE`'s arms "less a plan's pin" (CLAUDE.md, Transactions), so no stored variant pins it either, and a clause reaching where a variant does not breaks FO-R4's one vocabulary; an `INSERT ... SELECT`'s source is a query-layer query (`src/parser/parser.cpp`, the tail of `ParseQuery`), which FO-Q6 already refuses; CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q8 | The template's spelling. The operator's word is "templated_transaction"; CN-11 O1 proposes `CREATE TEMPLATE ... AS ... END` and `CALL`. | CN-11's, "templated transaction" the concept's name in prose | (b) `CREATE TEMPLATED TRANSACTION <name> ...`, `CALL` | **moved to FQ-Q1** (§18) |
| FO-Q9 | CN-11's O2 to O10 (a `CALL` inside `BEGIN`, the sigil, the reply, retry, the catalog, the `CHECK`'s soundness rule). | FO-S5 opens only on the operator's marks of O2, O3, O5, O7, O8 and O9; `CHECK` (O4, O6, O10) is FO-S7 and may be left out of FO | (b) the template without `CHECK` only, O4, O6 and O10 left to a later order | **moved to FQ-Q2** (§18) |
| FO-Q10 | A template's plan when the statistics move. | fixed at `CREATE TEMPLATE`, moved only by an explicit `REPLAN` (§4.5) | (b) it follows `join_order` as an unregistered statement does | **moved to FQ-Q3** (§18) |
| FO-Q11 | Whether FO builds an agent. | no: FO builds the surface and proves the loop with a scripted client in `tools/` that uses no model | (b) a reference agent outside the engine's tree | (a); CLA's proposal, adopted under auto gate (runner run 1796033558619) |
| FO-Q12 | Level 2's units (§3.2). | all ten rows, each cut if S0 finds its rung not separable | (b) `ORDER (..., *)` and the `INDEX` forms only | (a), each unit cut at S2 where its rung is not separable; CLA's proposal, adopted under auto gate (runner run 1796033558619) |

## 6. Stages

- **FO-S0 - premise and inventory (no engine code).** Confirm `PLAN (` is
  a refusal today in every position §3.1 names. Re-read every `[reported]`
  line of §1. List, per Level 2 unit, the compiler site that would ask it.
  Measure in `build-release` the share of a statement's server CPU that is
  parse, bind and compile on scenario statements of each kind, **the
  premise of FO-S6** (CX-S6's reading re-taken). List what a kept chain
  lacks for each statement kind a template may hold. Closes with the
  operator's marks on FO-Q1 to FO-Q7.
- **FO-S1 - the clause, Level 1.** `plan_items` in the statement parser;
  the AST node; `plan_ddl.cpp`'s variant reader replaced by it; the
  fingerprint window and `plan_id`; `PlanOptions` carrying the statement's
  variant as source 0; §3.4's checks; FO-Q2's arm; `ANALYZE`'s
  `plan_clause=` and the round-trip test. Contract suites extended: every
  clause's rows compared byte for byte with the unclaused statement's
  (waystone, index, cabin, inner-build).
- **FO-S2 - Level 2.** The finer units FO-Q12 leaves standing, `ArmPin`
  widened once for both surfaces.
- **FO-S3 - the stored plan reads the same items.** `CREATE PLAN` and
  `ALTER PLAN` variants at Level 2; `sys.plans`' row format (a superblock
  bump if the row changes); `sys.statement_stats` by `(fetch_id, plan_id)`.
- **FO-S4 - the agent's loop.** `ADVISE PLAN` over a statement with a
  clause and over one relation; the scripted client of FO-Q11; the manual.
- **FO-S5 - moved to FQ** (FQ-S1, FQ-S2).
- **FO-S6 - moved to FQ** (FQ-S2, FQ-S3).
- **FO-S7 - moved to FQ** (FQ-S4).
- **Close.** The full suite; the interleaved A/B overhead measurement over
  FO's whole change (§7).

## 7. Measurement

At the close, in `build-release`, by `bench/README.md`'s rules, inside the
time budget (CLAUDE.md, Working Rules):

- **FO-R6**: per-statement server CPU of the point read, the keyed update
  and the single-row insert, interleaved A/B against the commit FO opened
  from - no clause written. The CRUD weights (read 45, update 25, insert 20,
  delete 10) give the direction; nothing passes or fails on a weighted
  figure.
- A clause's own cost: the same statements with a clause that restates the
  plan they already run.
- FO-S6: a template's call against the same statements pipelined as named
  statements in one explicit transaction - round trips, server CPU per
  transaction, p50 and p99.

## 8. `[quiet-wrong]` risks

- **A pin that forces.** Any path where a clause's arm is taken without the
  ladder's own legality check, or where located rows skip the residual,
  returns wrong rows with no error. FO-R2; the byte-for-byte suites are the
  gate.
- **A clause applied to another block.** A binding resolved outside its own
  block (a subquery's alias shadowing an outer one) pins the wrong relation.
  FO-R8; refused at bind, with a test per nesting depth.
- **A stale template.** A cached chain run after a DDL moved a column, an
  index or a relation's oid reads the wrong bytes. §4.5's invalidation is
  on the schema word and the catalog version, the kept chain's own
  conditions (`protocol.md` §5); a test per DDL kind.
- **`plan_id` collisions** merge two clauses' statistics rows. That is a
  wrong number in a view, never a wrong plan: nothing is matched by
  `plan_id` alone.

## 9. What must be met first, and what waits for it

- Nothing gates FO-S0.
- FO-S5 to FO-S7 wait for CN-11's marks (FO-Q9).
- FJ-Q3 (`ADVISE PLAN` proposing a controller-made Cabin's pin) and FO-S4
  touch the same statement; whichever opens second reads the other's stage
  log first.

## 10. Stage log (CLA, appended as stages land)

### FO-S0 - landed 2026-11-30 (documents only)

On `wf-fo` at `92c3b296d` (`v3.5.3-21-g92c3b296d`), no engine code.

- **`PLAN (` is a refusal today in every position §3.1 names**
  `[measured]`: a probe linked against that commit's `libkds.a` and its
  headers (`$HOME/bench-runs/fo/probe.cpp`) parsed eight statements; every
  one was refused - `unexpected token 'PLAN' after end of statement` after a
  `WHERE`, after a pagination tail, after an `UPDATE`'s and a `DELETE`'s
  `WHERE`, for `PLAN STRICT (`, and for `FROM t plan (`; a subquery's clause
  is refused earlier, at its select list. `FROM t plan WHERE ...` is refused
  too: `plan` is no alias today, so the clause takes no statement's meaning.
- **§1's `[reported]` lines re-read** `[source-read]`: the lexer feeds every
  token to the fingerprint once, in `Lexer::ReadToken`
  (`src/parser/lexer.cpp:110-129`); the four `Admits` gates are at
  `src/exec/step_compiler.cpp:3727-3744` and the rungs' assignments from
  `:3786` to `:4023`, as §1.2 lists them; the kept parse and kept chain are
  `include/kds/parser/kept_parse.hpp` and `exec::kept_chain::CompileOrServe`
  (`src/server/command_dispatcher.cpp:11722`), served only with no
  administrator's plan enabled.
- **Level 2's compiler sites** `[source-read]`, the unit's restriction to be
  asked at each: `TUPLE_KEY (POINT)` the `kLookup`/`kProbe` assignments
  (`step_compiler.cpp:3786`, `:3795`, `:3809`, `:3846`, `:3856`); `(SET)`
  the key set (`key_set`, CU, inside the same rung); `(RANGE)` `kRange`
  (`:3849`, `:3859`, `:3995`, `:4004`); `(HOME)` the hashed key's home
  (`:3876`); `INDEX (PROBE)`/`(RANGE)` `kIndexProbe` (`:3900`) and the index
  window rung; `(ORDERED)` the driving step's `emit_order` (`:4023`);
  `TRAIL OFF` the replay gate in the dispatcher. S2 re-reads each before it
  cuts or builds a unit.
- **Cut from S0, carried to FQ**: the `build-release` share of parse, bind
  and compile in a statement's server CPU, and what a kept chain lacks per
  statement kind, are FO-S6's premise and S5's inventory (§6); both stages
  moved to `workorder-fq-templated-transaction.md` (§18), so FQ-S0 takes
  them. Nothing in S1 to S4 rests on either.
- **The suite** on this tree: `ctest -j4 -LE bs-nightly` in `build` (Debug),
  5,529 of 5,529 passed, 197.5 s.
- **Review**: no code changed; the stage's record is this entry and the marks
  in §5.
- **Marks**: §5's FO-Q0 to FO-Q7, FO-Q11 and FO-Q12, CLA's proposals adopted
  under auto gate (runner run 1796033558619); FO-Q2 and FO-Q7 as stated
  there.

### FO-S1 - landed 2026-11-30

On `wf-fo` from `c3ad62f04`; the commit is the one this entry lands in.

- **Built** `[source-read]`: `PLAN [STRICT] ( <plan_items> )`, one
  production (`include/kds/parser/plan_clause.hpp`,
  `src/parser/plan_clause.cpp`) read by the statement parser at a native
  `SELECT`'s tail and an `UPDATE`'s or `DELETE`'s before `RETURNING`, and by
  `CREATE PLAN`/`ALTER PLAN`'s variant reader (`plan_ddl.cpp`'s
  `ParseVariant` keeps only its head, FO-R4); the arm words moved to the
  parser, `exec::ArmName` reading them. The clause is `PlanOptions::clause`,
  source 0 in `CompileBlock` (section 1a0): resolved against the block's
  bindings, checked by §3.4's rows, compiled through `compile_order` as an
  administrator's variant is; with no `ORDER` the other sources are asked
  by a second `CompileBlock` with `capture` off (no capture, no memo store),
  and an administrator's pins stand for relations the clause leaves
  unpinned. A write's clause is a one-variant plan
  (`StatementWritePlan`), refused by `WritePinAdmitted`'s rules. Declined,
  the other sources run and `ANALYZE`'s `planned` line says
  `clause_declined=1` with the reason; `PLAN STRICT` is refused
  `PLAN_UNMET retryable=0` (`StatusCode::kPlanUnmet`, wire category 20,
  before a write's first row). `ANALYZE` prints `plan_clause=PLAN (...)`;
  the round trip is `PlanClauseTest.AnalyzePrintsTheClauseThatReproducesThePlan`.
  The fingerprint's window folds a top-level clause into `plan_id` alone;
  `kFingerprintVersion` did not move (no hash of a statement that runs
  moved: `PlanClauseFingerprintTest`).
- **Cut and named** (`known-gaps.md`, "The plan clause (FO)"): the
  `S_NOTICE` of FO-Q2 (nothing emits `kNotice`); a subquery's own clause and
  a clause beside a subquery predicate (`NotImplemented`: such a block
  compiles once and has nothing to decline to); clauses on `FOR UPDATE`
  (FO-Q7 (b)), a `sys` view, a view's body, a `CREATE PLAN` or `ADVISE PLAN`
  example, and a query-layer statement (refused, never dropped: FO-R3). A
  statement with a clause reads and records no Waystone trail. The four
  contract suites carry no clause cell; `tests/plan_clause_test.cpp`
  compares eight clauses' rows with the unclaused statement's under each
  `join_order`. `plan_id` reaches no view yet (S3).
- **Review** (`critics-developer`): two defects found and fixed by the
  reviewer - `INSERT INTO plan (a) ...` had its table name and column list
  dropped from every hash (the window now never opens on an `INSERT`), and
  a view body's clause was stored and never applied (now refused). Applied
  from its findings: a clause in a `CREATE PLAN`/`ADVISE PLAN` example is
  refused; a clause's statement takes no trail; `AtPlanClause` looks ahead
  on a lexer copy, so a comment between `PLAN` and `(` reads as the
  fingerprint reads it; the index/Cabin name check is one function
  (`exec::CheckPinNames`). Not applied: the second compile of a no-`ORDER`
  join clause - its cost falls on a clause's statement only, which FO-R6
  does not cover; the close measures a clause's own cost (§7).
- **Overhead**: not measured; measured at the milestone's close.

### FO-S2 - landed 2026-11-30

On `wf-fo` from `3802d8ec2`; the commit is the one this entry lands in.

- **Built**: `TUPLE_KEY (POINT | SET | RANGE)`, `INDEX [<name>] (PROBE |
  RANGE | ORDERED)`, `ORDER (a, ..., *)` and `TRAIL ON | OFF` in the one
  production; `ArmPin::Form`, and `exec::FormOf(step)` - the one mapping
  from a step's kind, key set and emit order to its form, read by the
  compile's met test and by `ANALYZE`'s `plan_clause=`, which now prints
  each arm's form.
- **FO-Q12's cut rule applied** `[source-read]`, each named in
  `known-gaps.md`: (1) **a form is a met test, not a rank** - the ladder's
  rungs inside a class are assigned in one cascade (`step_compiler.cpp`,
  section 4) with no per-rung gate, so a form restricts by declining a step
  whose chosen arm is another form; it never steers to a lower rung of the
  class. (2) **`TUPLE_KEY (HOME)` cut**: the hashed key's home is tried by an
  `kIndexProbe` (DR-S3f), an index-class arm, so no tuple key pin can be met
  by it; refused `NotImplemented`. (3) **`ORDER (a, *)`'s rest** is the other
  sources' order with the prefix moved ahead, unpriced; the join search is
  not entered with the prefix fixed. (4) `TRAIL ON` admits an opted shape's
  trail and is refused `Unsupported` where none can serve; `TRAIL OFF` is
  the clause's default since S1.
- **Not yet on the stored plan**: every Level 2 word in a `CREATE PLAN` or
  `ALTER PLAN` variant is refused `NotImplemented` until S3 widens the row;
  a form or `TRAIL` on a write's clause is refused `NotImplemented` (a
  write's ladder has its own arms).
- **Review** (`critics-developer`, read-only while the suite ran): one
  defect fixed by the reviewer - a write's `PLAN (TRAIL ON)` was accepted
  and ignored (now refused). Applied: one `FormOf` for the met test and the
  printer (two switches that could drift); all seven `Form` values
  `static_assert`ed against the parser's; an `ORDER (x, *)` naming no binding
  is refused at its byte before the other sources compile; known-gaps
  lines for the ordered walk outranking `INDEX (PROBE)` and the item words
  an index pin cannot name. Tests added for the write `TRAIL`, the prefix
  refusal and a one-relation `PLAN STRICT (... TUPLE_KEY (POINT))`.
- **Overhead**: not measured; measured at the milestone's close.

### FO-S3 - landed 2026-11-30

On `wf-fo` from `f8197b475`; the commit is the one this entry lands in.

- **Built**: a stored variant reads Level 2's forms through the one
  production; `sys.plans`' row text writes a pin's form as `~<FORM>` after
  its arm word (`plan_catalog.cpp`, `EncodeAccess`/`DecodeAccess`), only
  where the pin has one; `PlanAccessText` prints it.
  `sys.statement_stats` is keyed `(fetch_id, plan_id, kind, binding)`, with
  `plan_id` its last column, carried from the fingerprint (or the kept
  parse's) through `DispatchOutcome::plan_id` to `StatementStats::Record`.
- **Decisions, CLA's proposals adopted under auto gate (runner run
  1796033558619)**: (1) **no superblock bump** - §6 asks for one "if the row
  changes"; a row with no form is byte for byte what it was, and a row with
  one is read by an older build as a text that breaks a rule, which
  `PlanRowIsValid` leaves unserved (`AdminPlanTextTest.ATextThatBreaksARuleOfThePlanIsCorruptionAndLeavesTheRow`):
  a refusal to serve, not a wrong plan or a wrong row. (2) a variant's
  `ORDER (..., *)` and `TRAIL` stay refused `NotImplemented`: a variant's
  order is a whole `CapturedOrder`, and an administrator's plan carries no
  trail choice. (3) the `plan_clause` column §4.4 names is not added: the
  row's `shape_text` is the first statement seen, its clause included.
- **Review** (`critics-developer`, read-only while the suite ran): one
  defect fixed by the reviewer - `DecodeAccess` read `INDEX~` (a tilde with
  no form) as a plain pin, a spelling `EncodeAccess` never writes; now
  refused. Applied: `sys.statement_histogram` gains `plan_id` too, else one
  shape under two clauses printed two indistinguishable rows. Confirmed by
  the reviewer: an older build reading a row with a form refuses the row's
  load (`DecodeAccess` false), never serves it altered.
- **Overhead**: not measured; measured at the milestone's close.

### FO-S4 - landed 2026-11-30

On `wf-fo` from `2cdc9df8a`; the commit is the one this entry lands in.

- **Built**: `ADVISE PLAN FOR <select> PLAN (...)` - the clause is resolved
  against the statement's bindings and is the plan in force the search's
  answer is priced against (`in_force=clause`, FO-Q3 (a)'s source 0); the
  proposal's `CREATE PLAN` names the statement without its clause, so the
  engine takes it. `tools/fo_plan_loop.py` (FO-Q11 (a)): the loop of §4.4
  over KWP with no model - `ANALYZE`'s `plan_clause=`, `ADVISE PLAN`, each
  candidate clause run, `sys.statement_stats` read by `plan_id`; it adopts
  nothing. The manual's paragraph on the loop.
- **Found by the loop's smoke and fixed** `[measured]`: a statement's
  `plan_id` reached `sys.statement_stats` as 0 - the re-staged outcome kept
  `fetch_id` across a re-run and dropped `plan_id`
  (`command_dispatcher.cpp`, the `fetch_id` kept from the first run). S3's
  test checked the rows' sources and not their ids; it now checks the id.
  Smoke: `tools/fo_plan_loop.py --start-server build/kds_server` (Debug,
  `$HOME/bench-runs/fo/loop`), three clauses, three `plan_id` rows of 5
  calls each; Debug timings, no claim on them.
- **Cut, CLA's proposal adopted under auto gate (runner run
  1796033558619)**: `ADVISE PLAN` over one relation still refuses (CX-Q33
  (a)) - answering a one-relation statement with its arm is §4.4's second
  half and is not built; `ADVISE PLAN` over a clause's `ORDER (..., *)` is
  refused `NotImplemented`. FR owns who an agent's session may be (§0's
  amendment).
- **Review** (`critics-developer`, read-only while the suite ran): two
  defects fixed by the reviewer - `ADVISE PLAN` over a clause whose search
  left no note (a chain of tuple key descents) reported `in_force=written`
  where the clause was in force; `fo_plan_loop.py` failed on an `ANALYZE`
  refusal instead of printing it. Nothing rejected.
- **Overhead**: not measured; measured at the milestone's close.

### Close - 2026-11-30

On `wf-fo` at `0d1a6cb1b` (`v3.5.3-27-g0d1a6cb1b`).

- **Suite**: 5,544 of 5,544 (`ctest -j4 -LE bs-nightly`, Debug) at
  `0d1a6cb1b`.
- **Measurement** (`bench/v3.5.3/results-fo-close-v3.5.3-27-g0d1a6cb1b.md`):
  no clause, B against `92c3b296d` - read +1.3 %, update +0.5 %, insert
  +1.7 %, each inside both arms' round spread. A first run at `6a6788a5d`
  read +3.0 % to +7.8 %; the clause section moved out of line in
  `CompileBlock` (`0d1a6cb1b`, reviewed: no finding) and the read returned to
  the noise. A clause restating the plan costs +2.7 us a point read and
  +0.8 us a keyed update.
- **What closes narrow** (each in `known-gaps.md`, "The plan clause (FO)"):
  no `S_NOTICE` for a declined clause; no clause in a subquery, beside a
  subquery predicate, on `FOR UPDATE` or on a query-layer statement;
  Level 2's forms are met tests, not ranks, and `TUPLE_KEY (HOME)` is cut;
  `ORDER (..., *)` is unpriced and not storable; `ADVISE PLAN` over one
  relation is not built; the four contract suites carry no clause cell.
- **Landing**: `wf-fo` merged into `dev` with `--no-ff`; the push's outcome
  is in the run's msync record.
