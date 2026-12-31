# Work order IO-AF-002 - the window named by a plan: how far a step reads ahead said per statement shape and per range of its values, in a variant and in a statement's own `PLAN` clause, bounded by the instance

Status: **WRITTEN 2026-12-29, not opened. Gated on IO-AF-001's close**
(Q0 (a), marked under auto gate, §5a; the gate read unmet 2026-12-31, §8). Follows IO-AF-001 (`workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md`),
which builds the window behind one instance setting and leaves to this
order who else may say its width (rule 2.4: its S4 puts "whether
IO-AF-002 is opened" to the operator, on H5). Drafted as `IO-AE-002` and
re-lettered with IO-AF-001 before the first commit: IO-AE-001 (`WARM`)
keeps `IO-AE-002` for its own follow-up.

Written by CLA in a claude.ai session on `io-ae-read-ahead` from `f878c328`
(`origin/dev` as it then was; committed on `7c4d4df7`), documents only, on the operator's words of 2026-12-29 (KST),
given in Korean and rendered in `raft-marks-2026-12-29.md` §6. **Nothing was
built for this order, no suite was run, nothing was measured and no
`critics-developer` review was made of it.** Inside this file `S0`, `R1`,
`Q1` are `IO-AF-002-S0`, `-R1`, `-Q1`.

Tags: `[source-read]` at `f878c328`, with `path:line`; `[design]` CLA's
proposal, unbuilt; `[assumed]` unverified; `[operator]` the operator's
word; `[quiet-wrong]`. Nothing is `[measured]`.

Related: IO-AF-001; `docs/spec/parser-v2.md` I12; `manual/sql/sql.md`
(CREATE PLAN, the `PLAN` clause); `instructions/v3.4.0/workorder-cx-managed-plans.md`;
`instructions/v3.6.0/workorder-fo-plan-clause-templated-transaction.md`;
`instructions/v3.6.0/workorder-fr-agent-role.md`;
`docs/conceptnotes/cn1-agent-operable-optimization-surface.md` R1 to R6.

## 0. What IO-AF-002 is

`[operator]` *"How about letting an agent (a client), when it reads pages,
set block I/O, prefetch and the like by range or by query?"*

`[design]` The engine already has the object that carries "by query" and
"by range": a plan belongs to a statement's shape, its variants are chosen
by rules over the statement's values, a session with the `plan` capability
may write one, and what it wrote is on record. This order adds one item to
that object and builds no second way to say it. **It is worth building
only if one width does not serve every shape**; IO-AF-001's H5 is that
question and this order does not re-argue it.

## 1. Survey `[source-read]`

- **A plan's variant and a statement's `PLAN` clause speak the same
  items** (`include/kds/parser/plan_clause.hpp:91-103`, `ParsePlanItems`):
  `ORDER`, `ACCESS`, `BUILD`, and one item that is no access at all,
  `TRAIL ON | OFF` (`manual/sql/sql.md:2040-2042`). A clause governs one
  execution and touches no shared object (`sql.md:2028-2030`).
- **A variant is chosen by its `WHEN` rule over `ARG(k)`**, comparisons
  and integer sums joined by `AND`, first match, `ELSE` last
  (`sql.md:1818-1832`). So "by range" is already a variant.
- **A pin never changes the rows** and one nothing can satisfy is declined
  for that statement and counted (`sql.md:1848-1851`, `plan_declined`).
- **A holder** - a session admitted by the `plan` capability - may own 64
  plans and issue 60 plan statements a minute by default, and each
  statement it ran is a row of `sys.lever_log` (`sql.md:1789-1800`).
- **A template's statement takes a clause** by `ALTER TEMPLATE ... REPLAN
  STATEMENT n PLAN (...)` (`sql.md:1050`).
- **`sys.statement_stats` keeps one row a clause** (`plan_id`,
  `sql.md:2049-2050`), which is what lets a loop compare two clauses.
- **A plan's row is text** in a declaration relation, logged
  (`include/kds/exec/plan_catalog.hpp:19-60`). Whether a new item moves a
  format word is S0's to read; none is assumed.

## 2. The surface `[design]`

One item, in a variant after `ACCESS` and `BUILD`, and in a `PLAN` clause:

```
CREATE PLAN p_statement FOR
  SELECT * FROM ledger WHERE account = 7 AND day BETWEEN 100 AND 164
VARIANT narrow WHEN ARG(3) - ARG(2) <= 7 ORDER (ledger)
VARIANT wide ELSE ORDER (ledger) READ ledger AHEAD 16;

SELECT * FROM ledger WHERE account = 7 AND day BETWEEN 100 AND 164
PLAN (READ ledger AHEAD 16);
```

- `READ <relation> AHEAD <n>`: for the steps that read `<relation>` under
  this variant, the window IO-AF-001 built is at most `n` pages. `AHEAD 0`
  is none. A relation the item does not name reads under the instance
  setting, as does a statement with no plan.
- The words are CLA's and provisional (Q2).

## 3. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | A shape IO-AF-001 found badly served by the instance's one width is served by its own: under a plan naming it, the shape's p50 and p99 reach the best cell of IO-AF-001's sweep | the planned shape is outside the spread of that cell |
| H2 | An item on one shape moves no other: with the plan in force, shapes that name no width are inside the spread of the opening commit | a neighbour outside its spread in each of 3 interleaved pairs |
| H3 | A wrong width costs a bounded amount and nothing else: the largest width the instance admits, on a shape it does not suit, leaves every reply equal and other sessions' p99 inside R3's bound | a reply differs `[quiet-wrong]`, or a neighbour's p99 passes the bound |

## 4. Rules

- **R1 `[quiet-wrong]` The item changes no row.** It inherits IO-AF-001's
  R1 whole: a hand-on is a warm read. A statement's reply with the item,
  without it and with any width is the same byte for byte, and the cells
  say so for each form the item may be written in.
- **R2 A ceiling, never an order.** The step may hand on fewer pages than
  the item says - a full queue, a resident page, a step near its end - and
  never more. An item is therefore never "unmet": it declines no plan,
  raises no `PLAN_UNMET` under `STRICT`, and moves no `plan_declined`.
- **R3 The instance bounds every item.** One setting is the largest width
  any item may carry; `CREATE PLAN` and a clause naming more are refused
  at the number's byte with the setting's name. Its default is read from
  IO-AF-001's sweep and H3's cell, and is no wider than a backend holds in
  flight (IO-AF-001-R3).
- **R4 The lever is a holder's.** `READ` is an item of the plan
  statements, so the `plan` capability admits it, the holder's bounds
  count it and `sys.lever_log` records it, with no new grant
  (CN-1 R4, R5). It has an inverse - the plan dropped, the item left out -
  and it expires with nothing (CN-1 R2); it holds no resource while no
  statement of its shape runs (CN-1 R3).
- **R5 What ran is printed.** `ANALYZE`'s `plan_clause=` line carries the
  item as it would be pasted back; the step's line says the width in
  force, whose it was (plan, clause, setting) and IO-AF-001-R8's counts.
- **R6 Off is free.** A statement with no item compiles to what it
  compiled to before this order; an instance with the window off refuses
  no item and hands nothing on (the item is a ceiling over zero).
- **R7 One quantity, one name.** The width is said by `AHEAD` wherever it
  is said; the instance setting and the bound keep IO-AF-001's names.

## 5. Items (IO-AF-002-Q), CLA's proposals

Every item but Q0 is unmarked (§5a).

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | The gate | (a) opened only after IO-AF-001 closes with H5 refuted - a shape whose best width beats every single width by 15 % or more; (b) opened at that close whatever H5 reads, the surface being the product; (c) not opened | (a). (b) is the operator's to choose: CN-1 holds that the surface is the product, and a lever nobody can show a use for is still a lever to keep right |
| Q1 | **What "by range" means** | (a) a range of the statement's values - a variant's `WHEN`; (b) a span of a session - a setting that holds from one statement to another; (c) a range of a relation's keys, declared on the relation | (a), and it is CLA's reading of one word. (b) is a fifth session setting a pooled connection can leave behind (`docs/spec/protocol.md` §10's `RESET SESSION` exists because of the other four); (c) is a property of data, not of a statement, and belongs with a relation's storage options |
| Q2 | The words | (a) `READ <relation> AHEAD <n>`; (b) `AHEAD <n>` inside `ACCESS`'s pin; (c) the operator's | (a): the item is no access and should not read as one, as `TRAIL` does not |
| Q3 | Whether a width is part of a plan's identity in `sys.statement_stats` | (a) yes: a clause with another width is another `plan_id`, so a loop can compare widths; (b) no: one row whatever the width | (a), with the row count it costs stated in the manual |
| Q4 | "Block I/O" - several adjacent pages asked as one request | (a) not here: nothing merges reads, and under the buffered file the kernel does; reopened with IO-AB-001's build; (b) a second number in the item now, reserved and inert | (a). A word that does nothing is a word to explain |
| Q5 | Whether `ADVISE PLAN` proposes a width | (a) no; it prints the widths the sweep would try and prices none; (b) it proposes one from `sys.ash`'s `io.page_read` for the shape | (a) here; (b) needs a cost model for a device and is PLAN's |
| Q6 | The item on a write | (a) where IO-AF-001 built C4, an `UPDATE`'s or `DELETE`'s plan and clause take it as a `SELECT`'s do; otherwise refused by name; (b) refused on every write | (a) |
| Q7 | A template's statements | (a) by the clause, through `REPLAN STATEMENT`, with no template word of its own; (b) a template-wide default | (a) |
| Q8 | Category | (a) `IO-AF-002`: the build an exploratory order decides on (rule 2.3); (b) new letters in `PLAN` | (a), noted because the code it touches is PLAN's |

## 5a. Marks

| | mark | by |
|---|---|---|
| Q0 | (a): opened only after IO-AF-001 closes with H5 refuted | CLA's proposal, adopted under auto gate (runner run 1798757585884) |

The mark fixes the condition; it does not meet it. (b) needs that close as
well, so neither opens the order today. Q1 to Q8 stay unmarked: each is
S0's or later to need.

## 6. Stages

| | stage | lands |
|---|---|---|
| S0 | Census, no code: every site that reads `PlanItems` and every place a variant's text is written, read back and compared; whether a row's text gains a field without a format event; what a clause's `plan_id` is made of; IO-AF-001's close read for the shapes H1 names. The item's grammar proposed against the census | `io-af-002-s0-census.md` |
| S1 | The item parsed, checked and stored: a clause and a variant, R3's refusal, the row's text, `ANALYZE`'s line. No step reads it yet. Cells: refused forms at their byte, a plan written before this order still loads, a restart keeps the item | code, `tests/`, the suite |
| S2 | The step reads it: the compile hands each step its ceiling, R2, R6. Cells for R1 in every written form, under the simulator's deferred queue | code, `tests/`, the suite |
| S3 | The holder: the capability admits it, the bounds count it, `sys.lever_log` shows it; `tools/fo_plan_loop.py` sweeps a width as it sweeps a clause | code, `tests/`, the tool |
| S4 | H1 to H3 on IO-AF-001's cells, the last run with ASH; `parser-v2.md` I12, `sys-views.md`, `manual/sql/sql.md`, `manual/server/server.md`; the close | `bench/<version>/results-io-af-002-s4-<describe>.md`, the specs, `milestones.md` |

## 7. What IO-AF-002 does not do

- **No session setting and no wire field.** A width travels in a
  statement's text or in a plan; nothing is left on a connection (Q1).
- **No engine choice of a width.** The engine applies the ceiling it is
  given and never raises one of its own accord; a controller that does is
  another order and would write plans a person can read, as the Cabin
  controller's are read.
- **No verb that warms keys ahead of a statement** - that is IO-AE-001's
  `WARM` - and no residency priority. They are levers of the same agent
  and neither is an item of a plan.
- **No read merged, no page read ahead of a walk** (Q4; IO-AF-001 §7).
- It adds no grant, no role and no extension hook.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-29

Documents only, from `f878c328`. Nothing built or measured; the suite not
executed; no review. §1 was read from the manual and two headers in the
writing session; the plan DDL's and the clause's sources were not read
past their declarations, and CX, FO and FR were not re-read.

### The gate read, 2026-12-31: S0 not begun

- [stopped] Q0's gate is not met, so S0 was not begun. IO-AF-001 is open: S0 to S2 are on `dev` at `7919c0ccd`, and its S3 is
  not on `dev` yet, in progress on `wf-io-af-001` at `e05fda645`. H5, which decides this order, is read at its S4.

What is recorded so far leans against opening: IO-AF-001's S2 log has "H5 stands so far", 32 pages being the best of the four widths or
within 4 % of it at p50 in every shape; 32 is also the ceiling, so a wider one is unread. That is a reading of the index step alone, and no verdict.

Nothing was built or measured, the suite was not executed and no review was made. What resumes the order: IO-AF-001 closed. With H5 refuted,
merge `origin/dev` into `wf-io-af-002` (cut from `7919c0ccd`, before S3 and S4) and begin S0. With H5 standing, Q0 (a) leaves the order
unopened, and only the operator's choice of (b) opens it.
