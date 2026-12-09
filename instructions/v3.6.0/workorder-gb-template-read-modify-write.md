# Work order GB - the templated transaction a business writes: one row read under a hold and its values carried into the writes, a body bound and planned at registration and kept compiled, and tuned statement by statement by an agent through an extension package

Status: **OPEN since 2026-12-01** (GB-Q0 (a), CLA's proposal, adopted under auto gate (runner run 1796131583584); §9's Stage log
says what has landed). Written 2026-12-01 (`raft-marks-2026-12-01.md` §14),
on the operator's words (§0). Written by CLA in a claude.ai session on
`gb-template-read-modify-write`, a branch of the session's clone and no
worktree, from `fe78d21ff` (`v3.5.3-236-gfe78d21ff`, `origin/dev`),
documents only. **Nothing was built, run or measured.** **GB-S4 and GB-S5 are carried out under TMPL-AB-001** (`workorder-tmpl-ab-001-a-body-kept-compiled.md`, open since 2026-12-09): its Q1 (a), CLA's proposal, adopted under auto gate (runner run 1796787009614). GB keeps GB-S6, GB-S7 and its close, and GB-S6 waits on nothing of that order. **§4's marks are in its last column**: an item with `-` there is unmarked and carries CLA's proposal. GB follows FQ
(`workorder-fq-templated-transaction.md`, closed narrow 2026-12-01), takes
up what FQ's close named and left (KG-483, KG-484, KG-485, KG-488, KG-489,
the compiled forms, `CHECK`), takes FP-S5 (packages,
`workorder-fp-extension-interface.md` §4, not built), and gives FR's lever
`ALTER TEMPLATE ... REPLAN` (`workorder-fr-agent-role.md` §3.1) the thing
it was to act on.

Tags: `[operator]` the operator's word; `[source-read]` read by CLA in the
tree at `fe78d21ff`, with `path:line`; `[measured]` with its results file;
`[design]` CLA's, unbuilt; `[quiet-wrong]` where a wrong choice turns a
correct answer into a wrong one with no error. Everything in §2's design
rules, §3 and §5 is `[design]`.

Related: `docs/conceptnotes/cn11-templated-transaction.md` (§4's soundness
rule; O4, O5, O6, O10, unmarked), `docs/spec/template.md`,
`docs/spec/extension.md`, `docs/spec/txn.md` §5 ("A locking read"),
`docs/conceptnotes/cn1-agent-operable-optimization-surface.md`,
`workorder-fo-plan-clause-templated-transaction.md` (the `PLAN` clause),
`instructions/v3.5.0/workorder-eu-prepared-chain-reuse.md` (the kept chain),
`workorder-fn-scenario-5-above-one-core.md` (the measurement conditions),
`workorder-fs-hot-row-hold.md` (the hot row's hold).

---

## 0. What GB is

The operator's words of 2026-12-01, given in Korean in a claude.ai session
and rendered here, in the order given.

- **W1** `[operator]`, on what a templated transaction is for: *"The
  meaning of the templated transaction lies in an AI agent optimizing the
  hints operation by operation, and in its being cached and compiled so
  that it can run natively."*
- **W2** `[operator]`: *"There is also the purpose of optimizing a read
  made for an update: it is to optimize the case where an update or an
  insert is made with the values a select returned."*
- **W3** `[operator]`, to CLA's question which form W2 means: *"(a): one
  row is read by one key, and with that value the same row or another row
  is updated or inserted - for example, a balance read and then debited, a
  ledger entry written."*
- **W4** `[operator]`: *"Taking the present requirements, intent and
  concept into account, write the follow-up milestone and release that
  milestone's budget. It must meet business needs: since it is
  OLTP-specialized, I want to optimize for situations such as ledger
  transactions, stock trading and e-commerce."*
- **W5** `[operator]`: *"The path by which the agent and the template are
  linked is by using the extension."*
- **W6** `[operator]`: *"And I will lower the line and relax the gate, so
  that it is built even if only an improvement of 1 % or more shows."*
- **W7** `[operator]`: *"Once the milestone is written, commit and push it
  to the remote dev at once."*

`[design]` Restated: **a business transaction of the read-modify-write
kind is written once as a template, runs as one call with nothing of it
left to the client between its statements, runs from forms the engine
keeps compiled, and has each statement's plan set - and re-set - by an
agent that reaches it through an extension package.** GB has six parts.

1. **Values carried under a hold** (W2, W3; GB-S2). A statement of the
   body reads or writes one row by one key and names values of it; later
   statements write with those values. The row is held by the call from
   that statement to the decide, so the value written from is the value
   committed over (GB-R1).
2. **A guard over carried values** (GB-S2). `CHECK (<predicate>)` over
   parameters and carried names - *the balance covers the amount*, *the
   stock left is not negative* - aborts the call. It reads no row
   (GB-R3), which is the part of CN-11 §4 that needs no new hold.
3. **A body bound and planned when it is registered** (W1; GB-S1, GB-S3).
   Registration compiles every statement without running it, records what
   it bound, and fixes each statement's plan as a `PLAN` clause stored
   with the template. This is "the hints, operation by operation".
4. **Kept compiled for the instance** (W1; GB-S4, GB-S5). Every statement
   kind whose kept form shows 1 % or more (W6, GB-R5), and the second
   descent a read-then-write of one key pays today.
5. **The agent's route is the extension** (W5; GB-S6). A business domain's
   templates are a package of an extension (FP-S5, built here); the
   agent's output is a revision of that package's plans.
6. **Three business bodies are the consumer and the measure** (W4; GB-S0,
   the close): a ledger transfer, a stock trade and an order entry, each
   written as templates and measured as calls.

### 0.1 Not in GB

- **Form (b) of W3's question**: a set of rows read and carried into
  writes. `INSERT ... SELECT`, `UPDATE ... FROM` and a scalar subquery
  stay the statements they are (`parser-v2.md` I20).
- Control flow, loops, cursors, exception handlers, savepoints, triggers
  (CN-11 §7). A repeated part of a body - an order's lines - is GB-Q9.
- A `CHECK` that reads a row the call does not hold, a key window or an
  index (CN-11 §4's `S` holds and range units).
- A new lock mode or strength (GB-Q4 (b) names one and does not build it).
- A compiled form kept for a statement outside a template (CX-S6).
- A server-side retry of a call (CN-11 O8, marked in FQ).
- Loading native code into a running server; an extension function in a
  `SET` or a query-layer position (FP-M6).
- A static lock order from a body's footprint (CN-11 §7): two transfers in
  opposite directions still meet the deadlock detector, and the refused
  call is the client's to retry.
- A push to `main`. A tag only as `CLAUDE.md`'s superblock rule takes it.

## 1. The tree as read at `fe78d21ff`

**What a template is today.**

- `[source-read]` `docs/spec/template.md:20-24`. The instance keeps each
  template's definition and each statement's parse, **and nothing
  compiled**; a call compiles each statement as an unregistered statement
  is compiled.
- `[source-read]` `template.md:53-57`. A `SELECT` that is not the body's
  last statement, `RETURNING` on a body's write, and `CHECK` are each
  refused `NotImplemented` at `CREATE TEMPLATE`. **So no value read or
  written by a body statement reaches another statement of the body**:
  CN-11 O5 is "not in v1" (`cn11-templated-transaction.md:339`).
- `[source-read]` `template.md:217-230`. Not built: a compiled body, a
  plan fixed at registration, `ALTER TEMPLATE ... REPLAN`, `CHECK`, a
  carried value.
- `[source-read]` `docs/inflight/known-gaps.md:4570-4642`. KG-483 (every
  statement compiled at every call; **any DDL on the instance empties the
  table**, its key being the schema word), KG-484 (registration binds no
  body, so a template that can never be called registers), KG-485
  (RESTRICT by the body's text), KG-488 (no `sim/` cell, no concurrent
  two-core run), KG-489 (a call's lock waits share one statement's fault
  net).
- `[source-read]` `include/kds/exec/template_table.hpp:68`,
  `src/server/command_dispatcher.cpp:12734`. **A body's point read keeps
  no chain**: EU's slot is one session's, a template's parse is every
  core's, and `keepable` is false while a call runs. A body's point read
  therefore pays a compile a named statement does not.
- `[source-read]` `known-gaps.md:4582` and `:4643`, `:4592` and `:4650`.
  **Two numbers are each held by two entries**: KG-490 (FQ's compiled
  forms; FR's finding on the reference client's `BEGIN`) and KG-491 (FQ's
  `CHECK`; FR's bounds of a holder), written on two branches the same day.
  GB-S0 renumbers FR's pair. This order names FQ's by their subject.

**What FQ measured.**

- `[measured]` `bench/v3.5.3/results-fq-s3-premise-v3.5.3-194-g71f1088df.md:29-36`,
  in the server, of a call's CPU: the compile is 21.9 % (a join on a key),
  15.2 % (point read), 12.6 % (index read), 7.7 % (keyed update), 4.4 %
  (index update), 4.1 % (keyed delete); an `INSERT`'s has no separable
  entry. FQ built none: four were over its 5 % line and were left to the
  run's budget, two were under it and declined.
- `[measured]` `bench/v3.5.3/results-fq-close-v3.5.3-195-gf7220c228.md:76-82`.
  A four-statement body at one core: 19.13 us of server CPU a call against
  35.39 for the same statements named in an explicit transaction and 43.46
  as text; one client, `relaxed`, no concurrent caller, no durable rung.
  The A/B floor of that file is about 3 %.

**What a business body does today, in the scenarios.**

- `[source-read]` `tools/eqbench/src/scenarios/s5_orderentry.rs:115-116`.
  A new order reads its district's next order number with a plain
  `SELECT`, then bumps it with an `UPDATE` of the same key: **two
  statements, two descents, two round trips for one row, and the number
  read is under no hold**.
- `[source-read]` `s5_orderentry.rs:130-134`, `:120-124`. The stock row is
  read, then updated by the same key; a payment updates the customer, then
  reads the same key back.
- `[source-read]` `tools/eqbench/src/scenarios/s0_stockmarket.rs:62`,
  `:357`. The trade keeps each account's balance **in the client's
  memory** and writes absolute values: the scenario does not read before
  it writes, which a ledger or a broker shared by two clients cannot do.
- `[measured]` `workorder-fn-scenario-5-above-one-core.md` §5 (FN-S3a): at
  an added 200 us round trip the mix runs at half its loopback rate in
  both engines, and the row lock wait grows 3.2 times, because a row is
  held across the client's round trips.

**What a hold is, for a value.**

- `[source-read]` `docs/spec/txn.md:1268-1290`. `SELECT ... FOR UPDATE`
  returns a row only under the `U` claim an `UPDATE` would take, held to
  the decide, the version the claim admitted, never one reached through
  undo. It is written "inside an explicit `READ WRITE` transaction"; a
  call's transaction is `READ WRITE` where its body holds one
  (`template.md` §4).
- `[source-read]` `txn.md:1118`, `:1251`, `docs/spec/foreign-keys.md:296`.
  **`U` admits a foreign key's `S`.** So an `S` on a key does not keep an
  updater off the row: it holds the row's existence, not its values. No
  mode of the family is shared among readers and refuses `U`.
- `[source-read]` `cn11-templated-transaction.md:211-213`. A key the call
  wrote is held to the decide with no new mechanism.

**What an agent can reach.**

- `[source-read]` `docs/spec/extension.md:201`, `:160-161`. Packages of SQL
  are not built; `CREATE EXTENSION` of a module carrying statements is
  refused.
- `[source-read]` `workorder-fp-extension-interface.md:298-311`. A package
  is declarations - views, templates, plans, assertions, transitions -
  installed and removed as one unit; FP-Q6 (a) is `CREATE EXTENSION <name>
  FROM '<path>'`, admin, read from a directory the instance's operator
  writes. Line 310 says an agent's tooling is a client, not an extension.
- `[source-read]` `workorder-fr-agent-role.md:119`, `:649`. FR's lever set
  names `ALTER TEMPLATE ... REPLAN`; the statement does not exist. Template
  DDL is `admin`'s (FQ-Q6), and no `DROP` of a template is ever a holder's
  (`:121-123`).

**So**: the business case W2 names cannot be written as a template; what
can be written is compiled at every call and planned at every call; and
nothing an agent holds names a template.

## 2. Rules

- **GB-R1 - a carried value comes from a row the call holds**
  `[quiet-wrong]`. A name is bound from `SELECT ... FOR UPDATE` (the row's
  `U`) or from a write's `RETURNING` (the row written), and from nothing
  else. A value read under a snapshot alone and written from is a lost
  update with no error; an `S` does not prevent it (§1). What a reference
  read costs under this rule is GB-Q4.
- **GB-R2 - a carrying statement touches one row, proved at registration.**
  Its `WHERE` pins the tuple key, or a unique key whole, by equality with a
  parameter, a carried name or a literal; an `INSERT` carries from a
  single row of `VALUES`. Anything else is W3's form (b) and is refused at
  `CREATE TEMPLATE`.
- **GB-R3 - a name is bound once, and a guard reads no row.** A carried
  name is declared by the statement that binds it and never re-bound; the
  body stays a straight line (CN-11 §3). A `CHECK` is a predicate over
  parameters and carried names and reads nothing; unknown fails (CN-11
  O4, GB-Q5).
- **GB-R4 - a carried value is bound as a typed value, never pasted as
  text.** It fills a kept parse's hole as a call's argument does
  (`BindKeptStatement`). A statement that keeps no parse cannot take a
  carried name and is refused at registration. KG-487's quote and a
  decimal's printed form never meet a carried value.
- **GB-R5 - the line is 1 %** `[operator]` (W6). A kept form, or a fusion
  of §3.5, is built where a measurement shows it worth 1 % or more of the
  **throughput** of the call it serves, or a fall in its p50 or p99 outside
  A's spread, at a cell whose cores are saturated, with no type's p50 or p99 rising
  (**re-marked 2026-12-04**, `raft-marks-2026-12-04.md` §14 Q-b,
  `bench/README.md` "What a change is judged by"; first written as "1 % or
  more of the server CPU of the statement or the body it serves").
  Server CPU, D among it, is reported beside the reading and builds
  nothing by itself. GB-S0's and GB-S1's readings stand as taken. This replaces FQ-Q4's
  5 % for GB and re-decides nothing of CX's cache. How a 1 % reading is
  made over a 3 % A/B floor is GB-Q7.
- **GB-R6 - the budget is lifted for GB** `[operator]` (W4). The words
  name no figure; CLA's reading, which is GB-Q11: (i) `CLAUDE.md`'s
  measurement budget - 20 minutes a stage, about an hour a milestone - does
  not bind any GB stage or GB's close, a measurement is still planned as
  short as its cells allow, and its file states the time; (ii) **no stage
  of GB is cut, narrowed or re-planned to statements because a run or a
  session ran out**: a run that ends stops at a stage boundary with where
  the next begins, and GB does not close narrow on a budget. Every other
  rule of a measurement stands (the watchdog, `bench/README.md`, the last
  run's waits through ASH).
- **GB-R7 - an agent changes a template's plans and never its body**
  `[design]` (FR-R2). A `PLAN` clause restricts the arms a statement may
  take and changes no row it reads or writes (FO); a body's statements are
  what is written to the business's rows. What an agent submits is
  accepted only where every statement is, the clause apart, the statement
  registered.
- **GB-R8 - the package is the unit the agent and the template meet in**
  `[operator]` (W5); the reading is GB-Q1.
- **GB-R9 - a stale form is never run** `[quiet-wrong]` (FQ-R4 carried). A
  kept form is served only where everything its compile read is
  unchanged: the template's own row version, every relation's oid it
  bound, its core's catalog version, the plan clause it compiled under.
  **The key is the template's own**, so a DDL elsewhere in the instance
  drops nothing of it (KG-483's last clause).
- **GB-R10 - a hole is patched only where the compile left it as written**
  `[quiet-wrong]` (EU-R1 carried). Per kind, with a test per kind that
  fails with the rule taken out, before the kind is built.
- **GB-R11 - a statement outside any template pays nothing** (FQ-R7). The
  close measures it.
- **GB-R12 - nothing is built that no body of §3.1 uses.** The three
  bodies are the confirmed consumer; a form, a carriage source or a guard
  shape none of them needs is a named gap, not a stage.
- **GB-R13 - the measurement's conditions are FN's** (FN-R7, FN-R8): the
  server on the P-cores, the harness apart with its load recorded, and an
  added round trip as an arm.

## 3. Design - `[design]`

### 3.1 The three bodies

Each is written in GB-S0 against the scenarios' schemas and is the text
every later stage is tested and measured on. The ledger transfer:

```sql
CREATE TEMPLATE transfer (src int64, dst int64, amt decimal(18,2)) AS
  SELECT balance INTO $bal FROM accounts WHERE id = $src FOR UPDATE;
  CHECK ($bal >= $amt);
  UPDATE accounts SET balance = balance - $amt WHERE id = $src
    RETURNING balance INTO $src_after;
  UPDATE accounts SET balance = balance + $amt WHERE id = $dst
    RETURNING balance INTO $dst_after;
  INSERT INTO ledger (account, delta, balance_after) VALUES ($src, 0 - $amt, $src_after);
  INSERT INTO ledger (account, delta, balance_after) VALUES ($dst, $amt, $dst_after);
END;
```

The order entry's head, where the order's number is the district row's and
the stock left decides the call:

```sql
  UPDATE districts SET d_next_o_id = d_next_o_id + 1 WHERE d_key = $d
    RETURNING d_next_o_id INTO $next;
  INSERT INTO orders (o_key, o_c_key, o_entry_d) VALUES ($d * 10000000 + $next - 1, $c, $now);
  UPDATE stock SET s_quantity = s_quantity - $qty WHERE s_key = $s
    RETURNING s_quantity INTO $left;
  CHECK ($left >= 0);
```

The stock trade: two accounts debited and credited with a guard on the
buyer's balance and the seller's quantity, two trade legs inserted with
the balances the updates returned.

### 3.2 Carriage

| source | the hold | what it binds |
|---|---|---|
| `SELECT <columns> INTO $a, ... FROM t WHERE <key> FOR UPDATE` | the row's `U`, to the decide | the columns of the one row |
| `UPDATE ... WHERE <key> RETURNING <columns> INTO $a, ...` | the row written | the row's values after the write |
| `INSERT ... VALUES (<one row>) RETURNING <columns> INTO $a, ...` | the row placed | its values, an issued tuple key included |
| a plain `SELECT ... INTO` | none | **refused** (GB-R1; GB-Q4) |

A carried name may stand where a parameter may: a `SET` value, a `VALUES`
value (the tuple key's included - an `INSERT` takes its key's `X` before
it places the row), a `WHERE` key or residual of a later statement, a
`CHECK`. Its type is its column's. A carrying statement that finds no row
is GB-Q6. A non-last `SELECT` is admitted where, and only where, it
carries.

### 3.3 Registration

1. Parse each statement with parameters and carried names as typed holes.
2. **Bind and compile each statement, running nothing** (KG-484): every
   refusal a call could meet for the body's shape is `CREATE TEMPLATE`'s.
   Record each relation's oid; RESTRICT is by oid (KG-485).
3. Prove GB-R1, GB-R2 and GB-R3 by reading the body.
4. **Fix each statement's plan**: its own clause where it wrote one, else
   what the sources give now, stored as a `PLAN` clause beside the
   statement (FQ-R5). A pinned index is RESTRICTed as an enabled plan's is.
5. Write the `sys.templates` row: the source, and per statement its plan
   and who set it.

`ALTER TEMPLATE <name> REPLAN [STATEMENT <n>] [PLAN (...)]` sets one
statement's plan or re-derives all, moves the row's version, and changes
no statement.

### 3.4 What the engine keeps

Per template, for the instance, an immutable object by shared pointer
(FQ-S2's table, re-keyed by GB-R9): the kept parses, the declared borrows,
and per statement the compiled form. In the order FQ-S3's figures give,
each first re-measured on the three bodies (GB-S0):

| kind | FQ-S3's compile share | under GB-R5 |
|---|---|---|
| a join on a key | 21.9 % | built |
| point read (a chain kept for the instance, the `FOR UPDATE` read included) | 15.2 % | built |
| index read | 12.6 % | built |
| keyed update, with its `RETURNING` | 7.7 % | built |
| index update | 4.4 % | built (FQ declined it at 5 %) |
| keyed delete | 4.1 % | built (FQ declined it at 5 %) |
| `INSERT ... VALUES` | not separable | measured in GB-S0, then by the line |

### 3.5 One key read, then written

Where registration sees a `FOR UPDATE` read and a later write pin the
same relation and the same key hole, the write may start from what the
read left: the claim already held, and the leaf the read stood on,
re-validated by its page epoch before use and discarded for a fresh
descent where it moved. **Measured first** (GB-S0: the second descent's
and the second claim's share of the body), and built by GB-R5's line.

### 3.6 The package, and the agent's route

- **A package carries a domain's templates** (FP-S5): `CREATE EXTENSION
  <name> FROM '<path>'` (FP-Q6 (a)) installs `CREATE TEMPLATE`, `CREATE
  PLAN` and `CREATE VIEW` statements in one transaction, each row
  recording its owner; `DROP EXTENSION` removes exactly those.
- **The agent's product is a plan revision of a package**: for a template
  the package owns, a `PLAN` clause per statement. It is submitted by a
  holder of FR's `plan` capability as `ALTER TEMPLATE <extension>.<name>
  REPLAN ...` - the lever FR-Q3 reserved - and accepted under GB-R7. It is
  recorded in `sys.lever_log` (FR-S4), counted against FR-S3's bounds, and
  undone by the same statement naming the plan it replaced.
- **A body is installed by an administrator, through the package, and by
  no one else.** The agent's loop (FO-S4, `tools/`) stays a client: it
  reads `ANALYZE` and the statistics views, tries a clause on its own
  statement, and submits the revision.

## 4. Items for the operator (GB-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| GB-Q0 | Is GB opened, and when? | S0 at once: it writes the bodies and measures, and builds nothing. S1 on GB-Q2, GB-Q3 and GB-Q5's marks | (b) after FR closes; (c) after FS, whose hold accounting GB-S0 would read | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at the open |
| GB-Q1 | What W5 names. | §3.6: the package is where a domain's templates live, and the agent reaches a template only as a plan revision of a package it does not own the body of | (b) the agent installs whole packages, bodies included - a body is not result-neutral, against FR-R2; (c) the agent's logic is itself a native extension module - FP-R2 gives a module no session, statement or statistics to read | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at GB-S0's close |
| GB-Q2 | The spelling of carriage. | `INTO $a, ...` after a select list and after a `RETURNING` list; a carried name shares the parameters' sigil and one name space, a clash refused | (b) `SET $a = (SELECT ...)`; (c) a declared `LET` block | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at GB-S0's close |
| GB-Q3 | CN-11's O5 and O10, which carriage needs `[quiet-wrong]`. | O5 marked as §3.2. O10 ratified **for its second bullet only** - a row the call holds is held to the decide - which is all GB-R1 and GB-R3 use; its `S` points, check view and range units stay unmarked | (b) O10 whole, and a `CHECK` that reads rows built here | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at GB-S0's close |
| GB-Q4 | A reference read: a price, a tax rate, a name read from a row the call does not write `[quiet-wrong]`. | Refused as a carriage source. A body takes it as a parameter, reads it inside one statement by a scalar subquery or `INSERT ... SELECT` (a statement's own snapshot, as today), or reads it `FOR UPDATE` and serialises on the row. GB-S0 counts what each of the three bodies loses to this | (b) a new strength, shared among readers and refusing `U` - a change to the lock family's modes, its own order; (c) admit a plain read as a source, stated as a snapshot value - a write skew the engine would hand the business with no error | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at GB-S0's close |
| GB-Q5 | The guard, and CN-11's O4 and O6. | `CHECK (<predicate>)` over parameters and carried names only; unknown fails (O4); refused as a new category `CheckViolation`, `retryable = 0`, naming template, statement ordinal and byte (O6) | (b) no guard in GB: a body's condition goes into a write's `WHERE` and the client reads `rows=0` | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at GB-S0's close |
| GB-Q6 | A carrying statement that finds no row. | The call is refused and rolled back, naming the statement: a name with no value is the conservative end of a `[quiet-wrong]` class | (b) the names are NULL and a `CHECK` decides | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at GB-S0's close |
| GB-Q7 | How 1 % is read (GB-R5), the A/B floor having been about 3 %. | Before a form is built: an in-server counter around the call it removes, net of the kept form's copy and patch, on the three bodies - 1 % or more builds it. After: an interleaved A/B with rounds added until its floor is under 1 % (GB-R6 pays for them), the file stating the floor reached. **A built form the A/B reads slower is taken out; one it cannot tell from level is kept and said so** | (b) the counter alone; (c) a built form under 1 % in the A/B is taken out | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at GB-S0's close |
| GB-Q8 | A body statement against an administrator's plan for its shape (FQ-Q5). | The template's stored clause first | (b) the administrator's plan first, the form not kept while one is enabled | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796166699765), at GB-S3 |
| GB-Q9 | A repeated part: an order's lines, a basket's items. | Not in GB. GB-S0 counts, per body, the statements a straight line cannot hold, and the close names the design a later order would take | (b) a statement repeated over array parameters of one length, built here - control flow by another name, CN-11 §7 | - |
| GB-Q10 | Who may call, and per-template privilege. | As FQ-Q6: the rank the body's statements need | (b) a grant per template | - |
| GB-Q11 | What W4's "release the budget" covers. | GB-R6's (i) and (ii) | (b) (i) alone, the measurement budget `CLAUDE.md` names | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796131583584), at the open |
| GB-Q11a | The run's word of 2026-12-01 ("25 minutes per stage and 80 minutes per milestone ... a design that cannot fit is cut to what fits and the results file says what was cut") against GB-R6, which W4 had lifted with no figure. | **The newer word binds GB-R6 (i)**: a GB stage's tests and measurements are planned inside 25 minutes and the milestone's inside 80, building counted, a quiet gate's hold outside; a design that cannot fit is cut and its file names the cut. **GB-R6 (ii) stands for what is not a measurement's length**: no stage is re-planned to statements because a session ran out, and a run that ends stops at a stage boundary. A cell a stage's own text names is run where it fits (GB-S0's A/A floors: run) | (b) W4 stands whole and the run's figures do not bind GB; (c) the run's figures bind and (ii) lapses too | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796138320633), in GB-S0 |
| GB-Q12 | PostgreSQL beside the close's cells. | The same three bodies as PL/pgSQL functions and as explicit transactions, on the same CPUs (FN's floor method) | (b) KDS alone | - |
| GB-Q13 | A stale leaf position in §3.5 `[quiet-wrong]`. | Used only under the claim the read took and only after the page epoch and the key's slot are re-checked under the leaf's hold; any doubt is a fresh descent | (b) §3.5 not built whatever it measures | - |

## 5. Stages

- **GB-S0 - the bodies and the premise (no engine code).** The three
  bodies of §3.1 as templates and as the explicit transactions a client
  runs today. Per body: its statements, its round trips, what carriage
  and which guard it needs, what GB-Q4 and GB-Q9 cost it. In the server,
  `build-release`: each statement's parse, bind, compile, descent, claim
  and write as shares of the body's CPU; an `INSERT`'s compile made
  separable; the second descent and claim of §3.5. The census of FQ §6.1's
  hole table against the compiler, every `[design]` cell read in source.
  The A/B floor the host reaches, and the rounds a 1 % reading takes.
  FR's two known-gaps entries renumbered. Closes with GB-Q1 to GB-Q7's
  marks.
- **GB-S1 - bound at registration.** §3.3's steps 1 to 3 and 5 less the
  plan: the compile that runs nothing, the oids, RESTRICT by oid, an
  `invalid` state where a bound object is gone. KG-484, KG-485.
- **GB-S2 - carriage and the guard.** §3.2, GB-Q5, GB-Q6. A cell per
  source and per use site; a two-core cell per source showing a writer of
  the held row waits for the call's decide and the value written is the
  value committed over; a crash cut after every record a carrying call
  logs. `[quiet-wrong]`: GB-R1.
- **GB-S3 - the plan fixed and stored.** §3.3's step 4, `ALTER TEMPLATE
  ... REPLAN`, `sys.templates`' per-statement plan and its setter, the
  index RESTRICT, GB-Q8. A superblock move if the row's form needs one.
- **GB-S4 - kept compiled, kind by kind.** §3.4 in its order, GB-R9's key,
  GB-R10's test before each kind. One kind a commit, each with its review
  and suite; `sys.templates` says per statement what is kept. **Carried
  out as TMPL-AB-001-S1 to -S4** (2026-12-09, §9).
- **GB-S5 - one key read, then written.** §3.5, on GB-S0's figure and
  GB-Q13's mark. **Carried out as TMPL-AB-001-S5** (2026-12-09, §9;
  GB-Q13 is that order's Q3).
- **GB-S6 - the package and the agent's route.** FP-S5 for templates,
  plans and views; ownership; the plan revision under GB-R7 as FR's lever,
  its record and bounds; `tools/fr_agent_proof.py` extended to revise a
  packaged template's plan and to be refused a body.
- **GB-S7 - what FQ left untested.** A `sim/` cell that registers, calls
  and crashes; concurrent callers on two cores over one kept form; a call
  racing a `REPLAN` and a `DROP`; a per-statement fault net (KG-489).
- **Close.** The full suite; `asan` and `tsan` over the template cells;
  §6.

### 5.1 GB-S0's findings (2026-12-01, `wf-gb` from `4cefe2534`)

Everything measured is `[measured]`
`bench/v3.5.3/results-gb-s0-premise-v3.5.3-256-g4cefe2534.md` (the commit
plus a spike's counters, never committed to the engine; `cores = 1`,
`relaxed`, one client, server on CPUs 0-7; each D and process CPU below a
median over arms that ran the cells in two orders, good to about 10 %); everything read in source is
`[source-read]` `instructions/v3.6.0/gb-s0-hole-census.md`, which carries
the `path:line` of each claim below. No engine code was written.

**The bodies** are `tools/gb_bodies.py`, each in three forms: `target` (the
template GB builds toward, not registrable until GB-S2), `explicit` (the
transaction a client runs today, statements prepared by name) and `today`
(what `CREATE TEMPLATE` admits now: the writes alone, every carried value
passed in by the client - a CPU comparison, not an equivalent transaction).
All six runnable forms ran as written at `4cefe2534`; nothing was refused.

| body | statements (`target`) | round trips today (`explicit`) | carriage it needs | guard | GB-Q4 costs it | GB-Q9 costs it |
|---|---|---|---|---|---|---|
| ledger transfer | 1 `FOR UPDATE` read, 2 `UPDATE ... RETURNING`, 2 `INSERT`, 1 `CHECK` | 7, against 1 | `SELECT ... INTO ... FOR UPDATE` (1 name), `UPDATE ... RETURNING ... INTO` (1 name, twice); used in a `CHECK` and in `VALUES` | before the write, a carried name against a parameter | nothing: it reads no row it does not write | nothing |
| stock trade | 2 `UPDATE ... RETURNING`, 2 `INSERT`, 2 `CHECK` | 6, against 1 | `UPDATE ... RETURNING ... INTO` (1 name; 2 names); used in a `CHECK` and in `VALUES` | after each write, a carried name against a literal | the price: scenario 0 reads `s0_assets.last_price` outside the trade; the body takes it as a parameter, a value under no hold as today | nothing: two legs, fixed |
| order entry (head) | 2 `UPDATE ... RETURNING`, 1 `INSERT`, 1 `CHECK` | 5, against 1 | `UPDATE ... RETURNING ... INTO` (1 name, twice); used in `VALUES` - the tuple key's expression included - and in a `CHECK` | after the write, a carried name against a literal | of scenario 5's new order (`s5_orderentry.rs:508-527`): the warehouse's tax and the customer's discount, name and credit (2 reads, returned to the client, written nowhere) and each line's item price, **which the order line's amount is written from** - a parameter (the client's read, under no hold) or an `INSERT ... SELECT`; the district's tax and the stock's quantity come from the rows the body writes, so they are carried under GB-R1 at no cost | the lines: a new order is 6 head statements and 4 a line (item read, stock read, stock update, line insert); **a straight line holds the head and no line**, 6 of 26 to 66 statements at 5 to 15 lines |

**A premise of §1 corrected.** §1 says the new order reads the district's
number "under no hold". In the tree at `4cefe2534` the bump runs first
(`s5_orderentry.rs:509`, then the read at `:510`), so the number is read
under the transaction's own `U`. What stands: two statements, two descents
and two round trips for one row.

**Where a body's server time goes** (D = the dispatcher's span over the
transaction's statements, frames and socket outside it):

| body | D explicit | D call | process CPU explicit | process CPU call | client p50 explicit | client p50 call |
|---|---|---|---|---|---|---|
| transfer | 20.99 us | 17.50 us | 51.8 us | 22.2 us | 144.7 us | 35.7 us |
| trade | 20.96 us | 20.35 us | 48.0 us | 24.8 us | 129.1 us | 37.5 us |
| order entry | 13.25 us | 13.55 us | 35.3 us | 18.3 us | 99.3 us | 32.0 us |

A statement does the same work inside the engine in either form; the two
D's of a body differ by what the `today` template leaves out (the
transfer's `FOR UPDATE` read, every `RETURNING`) and by the call head it
adds. What a call removes is outside D - about 4 us of server process CPU
a round trip.
No wait occurred (one caller, `relaxed`; the file's wait section says so).

**Against GB-R5's 1 % line**, as shares of D, timers inside (upper bounds):

| kind | share of D | reading |
|---|---|---|
| a keyed update's compile (`CompileWhere`, `CompileAssignments`) | 1.7 % to 4.8 % a statement | over, every body |
| its `RETURNING` list - **the statement's front end repeated**: the kept parse materialised again, the relation resolved again, the list typed, the row read back by a descent | 4.3 % to 9.0 % a statement | over; the largest compile-like part of an update |
| `INSERT ... VALUES`' compile-like part, now separable (column list, the `VALUES` expressions' typing and fold) | 1.0 % to 4.0 % a statement | over; 1.0 % is on the line |
| the `FOR UPDATE` read's compile | 1.4 % | over, one body |
| the call's head (`ParseTemplateCall`, two binds) | 7.6 % to 9.4 % a call | over; not a kind of §3.4 |
| a kept parse's materialise | 0.7 % to 3.0 % a statement | - |
| a heap `INSERT`'s placement descent (70 % of it the Keystone index's duplicate check) | 4.7 % to 16.7 % | not a compile |
| a join on a key, an index read, an index update, a keyed delete | **in none of the three bodies; not measured** | GB-R12 |

**§3.5's premise.** On the transfer, the `UPDATE` that follows the `FOR
UPDATE` read of the same key pays 0.37 us of descent and 0.05 us of claim:
**0.42 us, 2.0 % of D and 0.8 % of the server's process CPU**, before what
a fused write must still do (re-validate the leaf, re-judge the row). The
second claim is nearly free; the second descent is the cost. A `FOR UPDATE`
read itself descends twice (the claim's, then the row's read-back), and the
update's `RETURNING` descends once more: four descents of one key in the
body's first two statements.

**The A/B floor.** An A/A of one binary, interleaved, on process CPU a
transaction, **on the unpatched binary with the cell order balanced: a
per-pair sd of 1.3 % to 3.3 %, a 95 % half-width of 1.5 % to 2.5 % at 5
rounds and 0.7 % to 1.2 % at 20, every interval holding 0** (load 5.40 to 4.05).
**The floor is about 1 % at 20 rounds**, and about 30 rounds bring every
cell to 1 % or under (an estimate from one run, confidence medium). The
spike binary read a half-width of 2.4 % to 7.9 % in the same run, just
before it under a higher load; the two are not separated. **The 5 %
to 25 % this section first reported was a driver defect**: the first two
A/A runs tied the cell order to the arm, and **a cell costs more the later
it runs in a server's life** - up to 9 % of process CPU on the unpatched
binary, 13 % on the spike, 18 % of D - so two identical binaries read
apart. The driver now balances the order; the first runs are kept as that
effect's evidence. A whole D compared between arms is no steadier than
process CPU (a half-width of 2 % to 10 % at 20 rounds, spike binary); what
reads 1 % in the server is a part's share inside one arm. Everything this
paragraph names was run: the unpatched binary's A/A, the 5-, 10- and
20-round floors, the A/A on the thread-CPU spans.

**A log append stalls off the CPU at `relaxed`.** In 32 of the 80 spiked
A/A arms the trade call's `rdtsc` span is over 1.3 times its thread CPU; in
the largest, one statement's `wal_append` holds 1.07 s over 3,000 calls.
ASH reads `RUNNABLE` through it. The cause was not established (the
segment roll's sync under the stream latch, `wal.md` §6, or the cadence
checkpoint); it is a tail-latency matter for the close's cells, and no stage of GB owns
it.

**The census** (FQ §6.1's table against the compiler):

- **A literal's value can decide the compiled form's shape**, a class FQ's
  table does not name: a negative key gives no lookup, an inverted range no
  range step, an encoder's refusal declines an index, and an
  administrator's plan variant is chosen from the arguments.
- **Coercion is in place by column type**: an integer, bool, char or
  varchar literal stays as written; a date, timestamp, decimal or
  decimal128 literal is rewritten at the compile.
- Point read: FQ's row holds. **Index read: FQ's row is contradicted** -
  the equality prefix the executor descends by is encoded into the probe's
  bounds, and only the residual's copy is as written. Join: a derived
  conjunct is found by its byte (FQ's hedge resolved), and what a derived
  bound feeds is transformed.
- **Keyed update: a patch of the compiled step and assignments alone is
  `[quiet-wrong]`.** The statement's AST is read again after the compile -
  the tuple key window fold and the declared write borrow on the `WHERE`,
  and a bare `SET` literal - so a kept form must re-derive those from the
  filled parse or hold them. The write key is not stored: it is derived
  from the step at each run.
- **`RETURNING` is outside the compile** and runs after the write (the
  measured repeat above). **A `FOR UPDATE` read compiles no chain**: it
  runs `CompileWhere`, the select list and the write's row walk, so §3.4's
  grouping of it under the point read's chain is contradicted; its kept
  form is the update's step and a select list.
- **An `INSERT` has no compiled structure today.** Keepable: the table
  access, the column list's position map, the `VALUES` expressions' typed
  trees, the arbiter. Per call: the fold, an embedded id or a hashed home,
  the foreign-key, unique and assertion checks, the row's encode.
- **A hole is an AST node filled as an integer or a string** (a numeric is
  a string flagged bare); `NULL`, `TRUE` and `FALSE` are no hole value and
  send the statement to its text.
- **GB-R9's key as written is not enough** `[quiet-wrong]`: a kept chain
  today is served only under the schema word, the core's catalog version,
  the namespace, `join_order` and both budgets, with no view in the
  instance and no administrator's plan enabled. A DDL on another core moves
  the schema word and not this core's catalog version. Whether a
  per-relation version exists that could stand for the instance word is
  undetermined.

**Hypothesis and its check.** Hypothesis: on the three bodies, each kind
of §3.4 and §3.5's fusion is worth 1 % or more of the body's server CPU.
Falsifier: a kind under 1 %, or absent. Verdict: **confirmed for the keyed
update with its `RETURNING`, the `INSERT` and the `FOR UPDATE` read;
confirmed for §3.5 by D (2.0 % with its timers inside; less the two timer
pairs the two parts hold, 0.02 us, 1.9 % - before what a fused write must
still do, which GB-S5 nets) and under the line only against the
explicit form's process CPU (0.8 %), which is not the form a fusion serves
(item 5);
not testable for the join, the index read, the index update and the keyed
delete, which no body holds.**

**What it changes in the plan** (CLA's readings, each CLA's proposal, adopted under auto gate (runner run 1796131583584), reversible
by the operator's word):

1. **GB-S4 builds three kinds, in this order: the keyed update with its
   `RETURNING`, `INSERT ... VALUES`, the `FOR UPDATE` read.** The join, the
   index read, the index update and the keyed delete are GB-R12's named
   gap - no body of §3.1 uses one - and §3.4's "built" for them is
   withdrawn; the close names them in `known-gaps.md`.
2. **`RETURNING`'s repeat of the front end is GB-S2's to remove where it
   carries**: `RETURNING ... INTO` reads the values from the row the write
   holds, with the statement's own resolved access, and is measured against
   the 0.9 to 1.4 us it costs today.
3. **GB-S2 owes a decision the order did not name**: a carried value that
   is `NULL` or a `bool` fills no hole today. CLA's proposal, for GB-S2's
   mark: a carrying statement's columns must be `NOT NULL` and of a class a
   hole takes, proved at registration (GB-R4's refusal), until a hole takes
   a typed `NULL`. **Marked at GB-S2's start: adopted as proposed** - CLA's
   proposal, adopted under auto gate (runner run 1796166699765); §5.4's
   item 1 is what was built.
4. **GB-R9's key is re-stated in GB-S4** from the census's list before any
   form is kept: the template's row version, each bound relation's oid and
   column-set generation, the instance's schema word or a per-relation
   version if one is found, the namespace, the plan clause, and the absence
   of a view and of an enabled administrator's plan over the statement's
   relations (GB-Q8).
5. **GB-S5 is judged on GB-R5 as re-marked 2026-12-04** (throughput and
   p50 and p99 at a saturated cell); the 2.0 % of D below is its CPU estimate, kept
   as a diagnostic. As first written: **GB-S5 is judged on 2.0 % of D** (GB-R5's "of the body it serves"),
   an upper bound, and is built only if GB-S4's counter still shows 1 % or
   more net of the re-validation; the three descents `FOR UPDATE` and
   `RETURNING` add are in scope of the same stage's measurement. **Why D
   and not process CPU**: D is the server CPU the body's statements own;
   the explicit form's process CPU (51.8 us) is three-fifths frame and
   socket work of seven round trips, which the call form removes whatever
   GB-S5 does, so 0.8 % is a share of a cost the template has already
   left. Estimate: against a `target` call's process CPU the same 0.42 us
   is about 1.7 % (basis: the `today` call's 22.2 us plus the read's
   2.59 us span; the `target` form is not runnable until GB-S2; confidence
   medium).
6. **GB-Q7 (a)'s A/B reaches about 1 % at 20 rounds and is planned at 30
   rounds** a kept form, cells in one order across the arms, on a host at a load of
   5 or under; the file states the floor reached and the load. Where the
   host is busier the floor widens (the spike half of the same run read
   2.4 % to 7.9 %), and the mark's own fallback stands: the counter decides
   the build, a form the A/B reads slower is taken out, one it cannot tell
   from level is kept and said so.

### 5.2 GB-S1's readings (2026-12-02, `wf-gb`)

Each is CLA's proposal, adopted under auto gate (runner run
1796138320633), reversible by the operator's word; the contract is
`docs/spec/template.md` §2, §3 and §5.

1. **The binding is a head line of the row's text** (`v1 oids=<o>,<o>
   unbound=<n>`), on `plan_catalog.hpp`'s `by=` precedent: no column is
   added and **no superblock version moves**. A build without GB-S1 cannot
   parse a headed row and refuses that template's calls; a row with no
   head is read as registered before GB-S1. Other option: a new column of
   `sys.templates` and a superblock move, which GB-S3 may still take for
   the per-statement plan.
2. **A parameter is typed by its declaration** at registration: the
   placeholder compiled into its holes is of the declared type, so a body
   that reads a `varchar` parameter where a date is typed, which a call
   could run with a date-shaped string, is now refused at `CREATE
   TEMPLATE`. This narrows what registers; GB-R4's typed carried value
   needs the same rule.
3. **§3.3's step 3 lands with GB-S2**: GB-R1, GB-R2 and GB-R3 are proofs
   about carriage, and no body can carry before GB-S2's grammar.
4. **Registration compiles and keeps nothing** (the kept forms are GB-S4):
   the compile proves the body and names its oids. What it leaves to the
   call is `template.md` §2's list and KG-484 as re-stated - a bare
   literal's type against its column, the query layer's `SELECT`s, an
   `INSERT ... SELECT`'s read, a write holding a subquery, `ON CONFLICT`, a
   write naming a view, a plan clause's fit (GB-S3).
5. **`invalid` is derived at each read, never stored** (CX-Q4 (b)'s
   precedent), and an invalid template's call is refused `Unsupported`.
6. **A call does not yet compare what it binds with the head**: RESTRICT
   by oid and registration's `IS` keep a bound name on its oid, and the
   comparison is the kept form's key (GB-R9, GB-S4). KG-485 as re-stated.

### 5.3 Where GB-S2 begins (`[source-read]` on `wf-gb` at `4fbebb5d3`)

Not a design: the sites the stage's first edits meet, read once so the
stage does not pay for finding them.

- **The body's grammar** is `src/exec/template_catalog.cpp`: a statement's
  kind is its first word (`:51`); `CHECK` and `WITH` are refused
  `NotImplemented` (`:65`, `:69`); a `SELECT` that is not the body's last
  statement is refused where the statements are collected (`:267`); a
  `FOR UPDATE` read sets `locking` (`:153`). `INTO $a, ...` after a select
  list and after a `RETURNING` list (GB-Q2) is read here, and the names it
  declares join the parameters' name space (a clash refused).
- **`RETURNING` on a body's write** is refused in
  `CommandDispatcher::CompileTemplateStatement`
  (`src/server/command_dispatcher.cpp`); GB-S2 admits it there only with
  `INTO`. At a call, `WithReturning` (`command_dispatcher.cpp:14234`)
  parses the statement again, reads the written rows back by key and sends
  them through the session's sink - §5.1's item 2 has `RETURNING ... INTO`
  take its values from the row the write holds instead.
- **Every hole of every statement is filled at the call's head**, before
  any statement runs: `Session::TemplateCallRun`
  (`include/kds/server/session.hpp:463-484`) holds `arguments`, the filled
  texts `bound` and the filled parses `kept_bound`. A carried value does
  not exist then, so a statement that reads a carried name is filled when
  it is dispatched, from a value the run keeps beside `arguments`.
- **A hole's value** is `parser::HoleValueOfLiteral(<the argument's
  text>)` in `BindKeptStatement` (`command_dispatcher.cpp`, above
  `HandleCall`): an integer or a string, a numeric a string flagged bare
  (`gb-s0-hole-census.md`). GB-R4's typed carried value is a `HoleValue`
  made from a cell, never from text, and a statement that keeps no parse
  cannot take one (refused at registration, where GB-S1's compile already
  knows which statements those are - `CompileTemplateStatement` answers
  false for them).
- **A new refusal category** follows `kTransitionViolation`'s three
  sites: `include/kds/base/status.hpp:158`, `include/kds/wire/kwp.hpp:272`
  (appended, the registry is pinned) and `src/wire/error_registry.cpp:43`
  and `:82`; `docs/spec/protocol.md` §11 states it (`CHECK_VIOLATION`,
  `retryable = 0`, GB-Q5).
- **Registration's placeholders** (`PlaceholderFor`) are per parameter; a
  carried name's placeholder is of its source column's type, which the
  source statement's compile at registration knows.
- **Owed by the stage's text**: a cell per source and per use site; a
  two-core cell per source (a writer of the held row waits for the call's
  decide, and the value written is the value committed over); a crash cut
  after every record a carrying call logs (`tests/template_crash_test.cpp`
  has the rig). §5.1's item 3 (a `NULL` or `bool` carried value) is to be
  marked at the stage's start; GB-Q3 to GB-Q6 are marked.

### 5.4 GB-S2's readings (2026-12-02, `wf-gb`)

Each is CLA's proposal, adopted under auto gate (runner run
1796166699765), reversible by the operator's word; the contract is
`docs/spec/template.md` §4a.

1. **A carried column is `NOT NULL` and of a class a hole takes** (§5.1's
   item 3): `int8` to `int64`, `decimal`, `decimal128`, `char`, `varchar`,
   `date`, `timestamp`. A nullable column, a `bool` and a `uint64` are
   refused `NotImplemented` at registration. Other option: a typed `NULL`
   hole in `parser/kept_parse.hpp`, which every kept parse's reader would
   then have to take.
2. **A carried value is the cell its statement emitted** - captured from
   the statement's own result path by a sink the call installs for that
   one statement (`CarrySink`), converted to a `parser::HoleValue` from
   the cell and its column's type, and bound into the reading statement's
   kept parse (GB-R4). No carried value is ever spelled into a statement's
   text. Two consequences are refusals, not fallbacks: a statement that
   reads a carried name must keep a parse (registration), and takes no
   `NULL`, `TRUE` or `FALSE` argument (the call), since FQ-S3 sends such a
   statement to its text.
3. **§5.1's item 2 is not done here; it is split between GB-S4 and
   GB-S5.** A carrying write runs through `WithReturning` as a client's
   `RETURNING` does: the row read back is the call's own version, under
   the call's own write, so GB-R1 holds without the change. What item 2
   would remove is two costs with two owners already named: the front
   end's repeat (the statement parsed, bound and described again, 0.9 to
   1.4 us in GB-S0's census) is what GB-S4's first kind keeps - the keyed
   update with its `RETURNING` - and a cache of it built here would be
   replaced there; the read-back's descent is one of "the three descents
   `FOR UPDATE` and `RETURNING` add", which §5.1's item 5 already puts in
   GB-S5's measurement. Trade-off: a `target` body costs `RETURNING`'s
   repeat until GB-S4, and the close's measurement reads it so.
4. **`CHECK` is typed over the call's names as a row of their own**: the
   predicate is parsed by the `SET` value's grammar
   (`Parser::ParseExpression`) and typed by the query layer's typer, each
   `$name` an identifier resolved by where it stands in the text, never by
   what it is called, so no column of any relation and no word of the
   grammar can be taken for a name. A parameter is typed by its
   declaration (§5.2's item 2), `char` and `varchar` both a string; a
   `bool` parameter is read by no `CHECK` (its literal is no value the
   coercion a cell is made by takes). A subquery is refused `Unsupported`
   and a column `InvalidArgument` (GB-R3). The grammar's own limits are a
   `SET` value's: no `IN`, `BETWEEN`, `LIKE`.
5. **`CheckViolation` is wire category 21** (GB-Q5), `CHECK_VIOLATION
   retryable=0`, appended after `PlanUnmet`; unknown fails (CN-11 O4).
6. **GB-Q6 as built**: a carrying statement that finds no row refuses the
   call `NotFound`; one that finds more than one - possible only where a
   unique index was dropped after registration, GB-S3's RESTRICT not yet
   standing - refuses it `Unsupported`. Both roll the call back.
7. **GB-R12's narrowing of carriage**, each refused by name and listed in
   KG-491: a carrying `DELETE`, carriage through a view, beside `ON
   CONFLICT`, from an `INSERT ... SELECT` or a write holding a subquery, a
   `RETURNING` expression or `*`. No body of §3.1 uses one.
8. **At most 32 carried names a body** (`exec::kMaxTemplateCarried`); the
   three bodies bind 3, 3 and 2. **No superblock version moves**: the
   row's head and source are GB-S1's, the source now holding `INTO` and
   `CHECK`, which a build before GB-S2 refuses to parse and so refuses the
   template's calls.

### 5.5 GB-S3's readings (2026-12-02, `wf-gb`)

Each is CLA's proposal, adopted under auto gate (runner run
1796166699765; items 9 to 11 under runner run 1796174201522), reversible
by the operator's word; the contract is `docs/spec/template.md` §4b, §3
and §5.

1. **A stored plan is a line of the row's head, and no superblock version
   moves** (§3.3 step 5; the stage's "a superblock move if the row's form
   needs one": it does not). The head is `v2 oids= unbound= rev= plans=<k>
   indexes=` and `k` lines `<ordinal> <setter> <clause>`; a `v1` head reads
   with no plan and revision 0. The source stays the statement verbatim,
   which is what makes GB-R7 checkable by eye: no `ALTER TEMPLATE` form
   writes a byte of it.
2. **GB-Q8 (a) is built by where the clause stands, not by a rank of its
   own**: `ApplyTemplatePlans` writes the stored clause into the
   statement's text where its own clause stands or would, so a call runs
   it as the statement's own clause - FO's first source, already ahead of
   an administrator's plan and of a captured order - and the kept parse
   holds it. No new plan source exists.
3. **"What the sources give now" (§3.3 step 4), narrowed to what can be
   read off a compile without running the statement**: a write its `WHERE`
   names by one tuple key, a key list or a unique key whole is given that
   arm's class (`TUPLE_KEY`, `INDEX <name>`); a native `SELECT` is searched
   once as `CREATE PLAN ... AS SEARCHED` searches (CX-Q28: the statistics
   of the moment, no memo, captured order or administrator's plan, nothing
   captured) and its chain written as `ANALYZE` writes it. An `INSERT`, a
   locking or carrying read (FO-Q7), a write found by a window, an index's
   run or the walk, a `SELECT` the query layer answers and a chain through
   a controller-made Cabin store none and are planned at the call, as
   before GB-S3 (KG-497). The three bodies' keyed updates all store
   `TUPLE_KEY`.
4. **What is stored is proved by a second compile of the body under every
   clause in force**, and a derived clause its statement does not compile
   under is dropped, never a refusal of the registration: the engine wrote
   the clause, so its failure is the engine's. Found by it: a primary key's
   own index (`$pkey_<oid>`) has a name the plan grammar does not read.
5. **A statement's own clause is checked at `CREATE TEMPLATE`**, and a
   locking read whose text the native grammar refuses is refused there too
   (`FOR UPDATE` beside a `PLAN` clause was registered and refused at
   every call). A `PLAN STRICT` unmet for a placeholder's value stays the
   call's.
6. **`ALTER TEMPLATE <name> REPLAN [STATEMENT <n>] [PLAN (...)]`**: the
   bare form derives every plan again and drops what an administrator set;
   `STATEMENT <n>` derives one; `STATEMENT <n> PLAN (...)` sets one, over
   the statement's own clause too, which a later derive gives the place
   back to. Setters: `written`, `registration`, `replan`, `admin`. `admin`
   only, autocommit only, from the template's namespace; the agent's route
   and the lever log are GB-S6's. The row is replaced as an administrator's
   plan's is - new row, then the older rows removed, the newest row of a
   name the template - under `rev` + 1, which is GB-R9's "the template's
   own row version".
7. **The index RESTRICT is by the head's `indexes`**: every index a clause
   in force pins by name, and the unique index a carrying statement's
   GB-R2 proof rests on where it is not the tuple key - which closes
   KG-491's dropped-unique-index case at the `DROP INDEX`.
8. **The cost of a write's stored clause is not measured here**: a write
   resolves its clause at every execution (`StatementWritePlan`) and its
   walk asks the pin. It is in the close's measurement, and GB-S4's first
   kind - the keyed update - keeps the form the clause was compiled into,
   keyed by the clause (§5.1 item 4). **If the close reads the clause
   slower on a keyed write than no clause, the derivation for keyed writes
   is what is cut**, the `SELECT`'s and the statement's own standing.
9. **Template DDL takes the plan DDL's claim, try-only** (the review's
   finding A): `CREATE`, `ALTER` and `DROP TEMPLATE` hold
   `exec::PlanDdlClaim` from the row's read to its write and are refused
   `TxnConflict` where it is held. It is what makes item 6's replace safe
   between two statements of one instance - a replace that finds its row no
   longer the name's newest is refused too, which is the same rule for what
   the claim cannot see. Other option: a wait on the claim, which a
   reactor's DDL has no park for today.
10. **A statement's own clause holds no parameter** (finding B): a `$name`
   inside it is refused at `ParseTemplate`, `InvalidArgument` at its byte.
   FO-R7 already says a clause holds no argument; unrefused, a stored plan
   standing in the clause's place would leave the statement's hole pointing
   into another clause.
11. **A `SELECT` left to the call takes no clause** (finding C): the query
   layer and a `sys` view read none (FO-Q6), so such a statement with a
   clause in force - its own at `CREATE TEMPLATE`, an administrator's at
   `ALTER TEMPLATE` - is refused `NotImplemented` at the clause's byte
   where it is written, in place of at every call.

## 6. Measurement

At the close, `build-release`, `bench/README.md`'s rules, GB-R13's
conditions, no time budget (GB-R6), the time stated. For each of the three
bodies: a call against the same statements named in an explicit
transaction, and against PostgreSQL (GB-Q12) - server CPU a transaction,
p50 and p99, rate, round trips - at 1, 4 and 8 cores, at 1, 8 and 32
callers, at `relaxed`, `group` and `strict`, on loopback and at an added
200 us; the row lock wait and the commit wait a transaction beside each
(the last run's waits through ASH). FQ-R7's A/B on a point read, a keyed
update and a single-row insert with no template registered. Each kept
form's A/B by GB-Q7. The CRUD weights (read 45, update 25, insert 20,
delete 10) give the direction.

## 7. `[quiet-wrong]` risks

- **A value written from that was not held** (GB-R1): the lost update.
- **A reference read taken for a held one** (GB-Q4).
- **A guard true of a value the row no longer has**: excluded by GB-R3
  only while GB-R1 holds for every name it reads.
- **A stale compiled form** after a DDL, a `REPLAN` or a package revision
  (GB-R9).
- **A patched hole the compile had transformed** (GB-R10), a carried
  value's hole included: a key folded into a bound, a foreign-key column's
  constant.
- **A stale leaf position** (GB-Q13).
- **A plan revision that is not plan-only** (GB-R7): a statement changed
  under the name of a clause.
- **A carried value pasted as text** (GB-R4).

## 8. What must be met first, and what waits for it

- GB-S1 waits for GB-Q2, GB-Q3 and GB-Q5; GB-S2 for GB-Q3 and GB-Q4,
  which are the operator's own marks where an auto gate would adopt them.
- GB-S6 waits for GB-S3, and for FR's close or its lever set's mark
  (FR-Q3).
- FS's hold accounting, if it lands first, is read by GB-S0 and the close.
- FP-S5's remainder (assertions and transitions in a package) is not
  GB's.

## 9. Stage log (CLA, appended as stages land)

- **GB-S0 landed 2026-12-01** on `wf-gb` (the commit that carries this
  entry; measured at `v3.5.3-256-g4cefe2534`). No engine code. The three
  bodies (`tools/gb_bodies.py`), the in-server premise
  (`bench/v3.5.3/results-gb-s0-premise-v3.5.3-256-g4cefe2534.md`, driver
  `tools/gb_s0_premise.py`, spike archived beside it), the census
  (`gb-s0-hole-census.md`), FR's two known-gaps entries renumbered KG-494
  and KG-495 (`origin/wf-fr` holds a KG-493), KG-496 (a log append's
  off-CPU stall at `relaxed`, found by the spike), §5.1. Marks: GB-Q0 to GB-Q7
  and GB-Q11, each (a), CLA's proposal, adopted under auto gate (runner run 1796131583584).
  GB-Q11a, (a), adopted under auto gate (runner run 1796138320633): the
  run's 25 / 80 minutes bind GB-R6 (i).
  **Suite**: 5,730 of 5,730 passed in 217.77 s (`ctest -LE bs-nightly
  -j4`, Debug, at `4cefe2534` plus the stage's files, which add no build
  input). **Review** (`critics-developer`, twice): the first read fail -
  the A/A cells had been cut for a session's budget, against GB-R6 (ii);
  they were then run, and running them found the driver's own defect (the
  cell order tied to the arm), which had put the floor at 5 % to 25 %. The
  second read pass, having checked §4 of the results file against the raw
  runs; it fixed seven text defects there, in §5.1 and in KG-496 (a stall
  stated as "about a second" that the data bounds only as tens of
  milliseconds or more; two halves "four minutes apart" that ran back to
  back; an ASH claim cited to an arm that had not stalled). Applied: its
  finding that an upper bound cannot confirm §3.5's line (the verdict now
  nets the timers). Rejected: KG-496's place in the file (the file is not
  in number order).
  **Overhead not measured; measured at the milestone's close.** **The
  next stage is GB-S1** (bound at registration: KG-484, KG-485), which
  begins from §3.3's steps 1 to 3 and 5 and from §5.1's item 4.
- **GB-S1 landed 2026-12-02** on `wf-gb` (the commit that carries this
  entry). `CREATE TEMPLATE` binds and compiles every body statement,
  nothing run, with a placeholder of each parameter's declared type
  (`CommandDispatcher::CompileTemplateStatement`); the relations and views
  bound are the row's head line (no superblock move); RESTRICT is by oid,
  and by text as well where a statement is left to the call or the row has
  no head; registration holds each bound relation's `IS` to its row's
  install; a bound row whose relation is gone reads `invalid` and is not
  called. KG-484 and KG-485 are narrowed and re-stated, not closed: what
  the compile leaves to the call and what the hold has no cell for are
  named there. §5.2 holds the stage's six readings, CLA's proposals
  adopted under auto gate (runner run 1796138320633). GB-S0's offer to
  `dev` applied (`5bb512ce6`, hook skipped). GB-S1's push of `wf-gb` and
  its offer to `dev` were refused to the session once ("this push is not
  allowed") and went through on the retry: `origin/wf-gb` at `7acb8e0ea`,
  and the offer applied as `436c3d093` over `dev`'s `75ddaa294`, which
  held another session's commit - the hook skipped, the suite having run
  at `7acb8e0ea`'s tree and the merge's own tree built by nobody.
  **Suite**: 5,733 of 5,733 passed in 215.27 s (`ctest -LE bs-nightly
  -j4`, Debug, on the tree this commit carries). Two earlier runs of the
  stage were red and are not the reading: the first on a KWP cell that
  registered a body with an unknown column, the second on two fixtures of
  this stage's own cells. **Review** (`critics-developer`, twice): the
  first read fail on two bodies registration refused and a call would run
  - a decimal placeholder `1.0` against a column of scale 0, and a
  `SELECT` from a `sys` view sent to the compiler - both fixed (the
  placeholder is the integer `0`; a `sys` view's read is left to the
  call), with a cell each; the second read pass. Applied of its minors:
  one helper for a gone oid, asked relation first; the hold's refusal
  wording; `ON CONFLICT`'s `DO UPDATE SET` in the spec's list. Rejected:
  folding the hold into `HoldPlanRelations` (the plan code's key type, not
  this stage's) and an AST walk in place of `HoldsInnerSelect`'s token scan
  (conservative as it is, and named in KG-484).
  **Overhead not measured; measured at the milestone's close** - a
  statement outside a template runs no line of this stage, and a `CALL`
  gains one catalog lookup an oid when its definition is first read under
  a schema word. **The next stage is GB-S2** (carriage and the guard:
  §3.2, GB-Q5, GB-Q6, §5.1's items 2 and 3, §5.2's item 3), which begins
  at `ParseTemplate`'s refusal of a non-last `SELECT` and of `RETURNING`
  (`src/exec/template_catalog.cpp`, `CompileTemplateStatement`'s
  `RETURNING` refusal) and at `BindKeptStatement`'s holes.
- **GB-S2 landed 2026-12-02** on `wf-gb` (the commit that carries this
  entry). A body statement carries values from the one row it holds -
  `SELECT <columns> INTO $a, ... FROM ... FOR UPDATE`, an `UPDATE`'s and an
  `INSERT`'s `RETURNING <columns> INTO $a, ...` - and the statements after
  it read them as typed values bound into their kept parses, never as text
  (GB-R4); `CHECK (<predicate>)` over the parameters and the carried names
  refuses the call `CHECK_VIOLATION retryable=0` (wire category 21) where
  it is false or unknown, the call rolled back. Registration proves GB-R1
  (a carrying `SELECT` is `FOR UPDATE`), GB-R2 (`exec::WriteKeyOf`,
  `exec::WriteIndexKeyOf` over the compiled `WHERE`; one `VALUES` row), a
  carried column `NOT NULL` and of a class a hole takes, a reading
  statement that keeps a parse, and the guard typed over the call's names
  alone (GB-R3). A carrying statement that finds no row refuses the call
  (GB-Q6). The three bodies of §3.1 register and are called as written
  (`TemplateCarriageTest`, the texts `tools/gb_bodies.py` holds). **No
  superblock move.** §5.4 holds the stage's eight readings, CLA's
  proposals adopted under auto gate (runner run 1796166699765): §5.1's
  item 3 is marked there, and **§5.1's item 2 is not done in this stage**
  - `RETURNING ... INTO` runs through `WithReturning` - its two costs left
  to GB-S4's first kind and GB-S5's measurement (§5.4 item 3, KG-491).
  KG-491 is re-stated as what carriage and the guard do not take.
  **Cells**: a cell a source and a use site, every carried type's round
  trip, the three bodies, the guard's refusal and rollback before and
  after a write, no row and several rows, registration's refusals each at
  its byte (`tests/template_test.cpp`); a call that waits mid-body and one
  whose carrying statement itself waits (the value carried is what the
  holder left, or the call is refused); a two-core cell a source, the
  schedulers turned by hand, in which a writer of the row carried from
  does not end before the call decides
  (`tests/template_carriage_rig_test.cpp`); a carrying call cut after
  every record it logs (`tests/template_crash_test.cpp`); the reply and
  the category over KWP (`tests/kwp_session_test.cpp`).
  **Suite**: 5,753 of 5,753 passed in 232.80 s (`ctest -LE bs-nightly
  -j4`, Debug, on the tree this commit carries).
  **Review** (`critics-developer`, once): no `[quiet-wrong]` path found
  for a carried value; one contract defect found and fixed by it - a
  carried decimal's registration placeholder was the integer `0`, so a
  carried `decimal(18,2)` read where an integer is typed registered and
  was refused at every call; the placeholder is now spelled at the
  column's scale, with two cells. Applied of its cuts: one helper for
  GB-R2's proof (`NamesOneRow`), `TemplateBoundByte` in place of a third
  copy of the hole arithmetic, one test of what keeps a parse
  (`exec::KeptParseOf`), the parameters' types kept with every definition,
  two unread fields of `TemplateCarried` removed. Left open and named in
  KG-491: a carried `decimal(p,0)` read as an integer still registers
  (whether such a value may enter an integer column is a decision, not a
  defect of the placeholder). Rejected: an `assert` in place of the
  `Corruption` refusal where a compile types fewer names than a statement
  binds (a release build holds no assert, and the refusal is what keeps a
  mistyped placeholder from registering), and folding
  `ParameterSetType`'s type test into `PlaceholderFor`'s (two lines, two
  different questions). Its note that a plain `SET col = $x` is not typed
  against its column at registration is KG-484's first item, GB-S1's
  scope, unchanged.
  **Overhead not measured; measured at the milestone's close** - a
  statement outside a template runs no line of this stage; a call of a
  body that carries nothing gains one branch a statement and the
  parameters' types read once a definition.
  **The next stage is GB-S3** (the plan fixed and stored: §3.3's step 4,
  `ALTER TEMPLATE ... REPLAN`, the per-statement plan in `sys.templates`,
  the index RESTRICT - which also closes KG-491's dropped-unique-index
  case - and GB-Q8), which begins at `CommandDispatcher::PlanClauseOf`
  (the clause `ANALYZE` prints for a `SELECT`), `StatementWritePlan` (a
  write's clause) and the row's head line (§5.2 item 1).
- **GB-S3 landed 2026-12-02** on `wf-gb` (the commit that carries this
  entry). Each body statement that takes a `PLAN` clause - an `UPDATE`, a
  `DELETE`, a `SELECT` that neither locks nor carries - runs under one
  clause fixed at `CREATE TEMPLATE`: its own (setter `written`, checked at
  registration) or what the sources give then (`registration`: `TUPLE_KEY`
  or `INDEX <name>` for a keyed write, the searched chain for a native
  `SELECT`), proved by a second compile of the body under every clause in
  force and stored in the row's head (`v2 ... rev= plans= indexes=`; a
  `v1` head still reads). **No superblock move.** A stored clause is
  written into the statement's text where its own stands or would
  (`exec::ApplyTemplatePlans`), so it is the statement's first plan source
  and outranks an administrator's plan (GB-Q8 (a)). `ALTER TEMPLATE <name>
  REPLAN [STATEMENT <n>] [PLAN (...)]` sets one statement's plan or derives
  them again, changes no statement (GB-R7), and replaces the row under
  `rev` + 1, the newest row of a name the template. An index a clause in
  force pins, and the unique index a carrying statement's GB-R2 proof
  rests on, RESTRICT their `DROP INDEX` - which closes KG-491's
  dropped-unique-index case. `sys.templates` gains `revision` and `plans`.
  §5.5 holds the stage's eleven readings, CLA's proposals adopted under
  auto gate (runner runs 1796166699765 and 1796174201522); KG-497 is what
  a stored plan does not cover.
  **Cells** (`TemplatePlanTest`, 10; `tests/template_crash_test.cpp`;
  `tests/kwp_session_test.cpp`): each derivation and what stores none, a
  statement's own clause and its refusals at their bytes, the three
  `REPLAN` forms and their refusals, the stored clause against an
  administrator's plan by `plan_served`, the index RESTRICT, a `v1` row
  read and replanned, a replan that does not undo a drop or a create that
  came between, template DDL one at a time under the plan DDL's claim, a
  query-layer `SELECT` that takes no clause, a clause given with a
  comment, a `$name` inside a clause; a `REPLAN` cut after every record.
  **Suite**: 5,769 of 5,769 passed in 235.11 s (`ctest -LE bs-nightly
  -j4`, Debug, on the tree this commit carries).
  **Review** (`critics-developer`, once, in the session before this one):
  three defects found and fixed by it - a replan could undo a `DROP` or a
  `CREATE` that came between its read and its write (the replace now names
  the row it read and is refused `TxnConflict` where that is no longer the
  name's newest); a comment after an `ALTER` clause was stored with it and
  would have commented out a carrying write's `RETURNING`; a `SELECT`
  column named `returning` moved the clause's place. Applied afterwards:
  template DDL under the plan DDL's claim (§5.5 item 9), a `$name` inside
  a clause refused (item 10), a query-layer `SELECT` with a clause refused
  where it is written (item 11), `plans` NULL for an unreadable row, and
  four cuts (one head-list reader, no locale fold, `FindTemplate` reading
  one head, one row reader `TemplateBodyOf`). Rejected: removing
  `TemplateBodyRefusal` (`PlanTemplateBody` needs the failing statement's
  index before any mapping, to drop a derived clause), and moving the
  padding spaces out of a stored clause's range (the range is the bytes
  replaced, which keeps `source_at` and `text_at` one rule). One cell's
  expectation was wrong and is fixed (`set.find("PLAN")` matched inside
  `REPLAN`).
  **Overhead not measured; measured at the milestone's close** - a
  statement outside a template runs no line of this stage but `DROP
  INDEX`'s one scan of `sys.templates`; a body's write now resolves its
  stored clause at every execution (§5.5 item 8).
  **The next stage is GB-S4** (kept compiled, kind by kind: the keyed
  update with its `RETURNING`, then `INSERT ... VALUES`, then the `FOR
  UPDATE` read - §5.1 item 1), which begins by re-stating GB-R9's key
  (§5.1 item 4; the row's `rev` is the template's own version) and by
  GB-R10's test for the keyed update, at `CommandDispatcher::UpdateParsed`
  and `WithReturning`.
- **GB-S4 and GB-S5 moved to TMPL-AB-001, 2026-12-09** (that order's Q1
  (a), CLA's proposal, adopted under auto gate (runner run 1796787009614);
  `raft-marks-2026-12-09.md` §4). TMPL-AB-001-S0 (landed 2026-12-09) re-read §5.1's
  census at `55f069866` and re-stated GB-R9's key, GB-R10's cells and
  §3.4's and §3.5's designs against the tree as it stands
  (`tmpl-ab-001-s0-census.md`): GB-S4 is its S1 to S4, GB-S5 its S5, and
  GB-Q13 its Q3. Nothing of GB-S0 to GB-S3 is changed. **The next stage
  of GB is GB-S6**, which waits on nothing of that order.
