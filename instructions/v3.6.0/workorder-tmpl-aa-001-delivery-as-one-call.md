# Work order TMPL-AA-001 - Delivery as one `CALL`: the four things a body cannot say today, built so the perf archive's Delivery is one templated transaction over its ten districts

Status: **OPENED 2026-12-09** on the operator's invocation of the standing go-ahead (go-ahead-achieving-milestone, `raft-marks-2026-12-09.md` §1); Q0 to Q7 adopted on that go-ahead, CLA's proposals, not the operator's per-item marks; S0 landed (`tmpl-aa-001-s0-census.md`). **WRITTEN 2026-12-07.** Written by CLA in a claude.ai
session in a clone's checkout on `dev` at `91d6d77b`
(`v3.6.22-5-g91d6d77b`), documents only, on the operator's words of
2026-12-07, given in Korean and rendered here: *"And write a milestone that
implements C02's delivery transaction so that it too is supported as a
templated transaction"* (`raft-marks-2026-12-07.md` §10). **Nothing was
built, run or measured.** Inside this file `S0`, `R1`, `Q1` are
`TMPL-AA-001-S0`, `-R1`, `-Q1`.

**Follows GB** (`workorder-gb-template-read-modify-write.md`, open): GB
built carriage from one row the call holds and the guard, and
`docs/spec/template.md` §7 and KG-491 name what that leaves out. This
order takes the part of it one business transaction needs - a new id at
`001` in a new category, `TMPL` (`docs/rules/rule-document-ids.md` §3, §4);
it changes none of GB's stages.

**Sources**: `docs/spec/template.md` and `docs/spec/parser-v2.md` I11a at
`91d6d77b`; the perf archive's driver, `louischoi0/df-perf-archive` at
`2cf427e` (`harness/oltpc/src/tmpl.rs`, `oltpc.rs`), and its proposals
IMP-001, IMP-002, IMP-004 and IMP-005 (`kdbs-imp/`, each "proposed, nothing
decided"); TXN-AA-002's close (`txn-aa-002-s4-close.md`).

Tags: `[source-read]` at the commit named beside the file; `[design]`
CLA's reading, unverified; `[measured]` another file's figure, cited.

## 0. What TMPL-AA-001 is

`[source-read]` (`df-perf-archive` `2cf427e`, `tmpl.rs:6-10`, `:63-64`):
in the driver's mode `mixed` - the mode the ceiling target is read in
(`CLAUDE.md`, Working Rules) - NewOrder and Payment are a `CALL` each and
**Delivery stays explicit**: ten districts, each a read of the oldest
undelivered order, a `DELETE`, a read of the order's customer, two
`UPDATE`s and a `SUM`, about sixty client round trips inside one
`BEGIN`/`COMMIT`, every row it claimed held across each. Mode `only` has a
Delivery template (`oc_dl`, `tmpl.rs:125-132`), but it is **one `CALL` a
district with three values read by the client before the call, outside the
transaction** (`oltpc.rs:986-1042`): ten transactions, not one, and a lost
race is a refused call the client reads again.

`[measured]` C02 is where Delivery falls behind
(`txn-aa-002-s4-close.md`: Delivery p50 9.23 s, p90 75.28 s over a 600 s
window, completions falling from 130.2 to 67.0 a second), and C02 carries
the largest weight with C04 (0.3).

The order builds what a body lacks so that one template is the whole
Delivery - one `CALL`, one transaction, ten districts, no client pre-read -
and then gives the driver that template.

## 1. What a body cannot say today `[source-read]` at `91d6d77b`

One district of Delivery, written as a body would have to write it, and
what refuses each line:

| | the step | what refuses it |
|---|---|---|
| G1 | **Find and claim the oldest undelivered order**: `SELECT no_key INTO $ok FROM oc_new_order WHERE no_key >= <lo> AND no_key <= <hi> ORDER BY no_key LIMIT 1 FOR UPDATE` | A carrying `SELECT` must pin the tuple key or a unique index whole by equality (GB-R2, `template.md` §4a); `FOR UPDATE` refuses `ORDER BY` and `LIMIT` at the byte of `FOR` (`parser-v2.md` I11a, DC-Q5 (a)) |
| G2 | **A district with no undelivered order is skipped**, the other nine delivered | "No row refuses the call" (GB-Q6, `template.md` §4a): `NotFound`, the whole call rolled back. "No control flow" (`template.md` §7) |
| G3 | **The order's lines by a window computed from the carried key**: `UPDATE oc_order_line ... WHERE ol_key >= f($ok) AND ol_key <= g($ok)` | An `UPDATE`'s or `DELETE`'s `WHERE` takes no expression (`Parser::DeclineDmlWhereExpression`, `src/parser/parser.cpp:3926`; IMP-002); a carried expression is refused (KG-491). The district's own window `<lo>`, `<hi>` of G1 is the same gap from a parameter: ten districts' bounds as parameters are 20, and a body takes 16 (`include/kds/exec/template_catalog.hpp:87`; IMP-001) |
| G4 | **The lines' sum carried into the customer's balance**: `SUM(ol_amount) INTO $amt` over the rows the call has just written | A carried item is a column of one row, never an aggregate or an expression (`template.md` §4a); `FOR UPDATE` refuses an aggregate (I11a) |

What already holds: the `DELETE` by a carried key, `UPDATE oc_orders ...
RETURNING o_c_key INTO $c`, and the customer's `UPDATE` from `$c` and
`$amt`. The bounds otherwise fit: ten districts of six statements are 60
of 64 statements, and three carried names a district are 30 of 32
(`template_catalog.hpp:86`, `:91`) - with G3's window computed and not
carried.

## 2. The hypotheses `[design]`

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | Each of G1 to G4 can be given a form whose safety is proved at `CREATE TEMPLATE` as GB-R1 and GB-R2 are, with no general control flow and no value read from a row the call does not hold | S0's design section, reviewed; each stage's rig cell on two cores | a form that needs a branch on a run-time value other than "the name is unbound" (G2), or a value read under a snapshot alone |
| H2 | Under G1's claim a lost race does not exist inside the engine: a second Delivery waits for the first's decide and its re-read finds the next order, or none | a two-core rig: two calls of one district; no `NotFound`, no double delivery, each order delivered once | a refused call, or one order delivered twice |
| H3 | Delivery as one `CALL` raises C02's and C01's completed Delivery a queued one and lowers its p50 and p99, NewOrder's and Payment's throughput not falling | the close's A/B in the perf archive, mode `mixed` with Delivery explicit against Delivery as the template, method the operator's (Q6) | Delivery's p50 and p99 inside the explicit arm's spread, or NewOrder's throughput lower past it |
| H4 | The one `CALL` holds its rows no longer than the explicit form does | `sys.lock_stats` hold time by transaction type at C02, both arms; `call_yields_to_durable_commit`'s yields counted | a longer hold a Delivery (sixty statements in one poll with no round trip may still starve the core: SCHED-AA-001's REACT-HOL-1) |

## 3. Rules

- **R1. `[quiet-wrong]`: GB-R1 stands.** Every value a body carries is of
  a row the call holds - claimed by a locking read or written by the call.
  G1's row is claimed; G4's rows are the call's own versions. No stage
  admits a snapshot read's value into a write (IMP-004 is not taken up
  here).
- **R2. `[quiet-wrong]`: an unbound name writes nothing.** Whatever G2's
  form is (Q2), a statement that reads a name its district did not bind is
  not run - never run with a default, a zero or a `NULL` - and what was
  skipped is provable at registration: the set of statements a name's
  absence skips is fixed by the body's text.
- **R3. No general control flow.** No `IF` over a predicate, no loop, no
  jump. What G2 needs is the one condition "this name was bound"; Q2
  offers nothing wider, and `template.md` §7's sentence is restated, not
  dropped.
- **R4. A form built here is the statement's own grammar where it can
  be**, so an unregistered statement gains it too (G1's `ORDER BY <key>
  LIMIT 1 FOR UPDATE`, G3's expression bound) and the template inherits
  it; only what is the template's alone (`INTO`, G2) lives in the
  template's grammar.
- **R5. Each form lands with its two-core rig cell** beside
  `tests/template_carriage_rig_test.cpp`, and its sentences in
  `template.md`, `parser-v2.md`, `manual/sql/sql.md` and KG-491.
- **R6. The driver's change is the perf archive's**: the template and
  the mode table are written there, in its own commit, after S5; this
  order's tree carries the same body as a suite cell over the archive's
  schema.
- **R7. Landing** is `docs/rules/rule-dev-branch.md`'s; overhead measured
  once at the close; the method is the operator's (`CLAUDE.md`).

## 4. Items for the operator (TMPL-AA-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only; (b) through the close | (a) first: Q1 to Q4 are grammar and each is the operator's | (a), then through the close: adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone) |
| Q1 | G1's form | (a) the native grammar admits `ORDER BY <tuple key> [ASC] LIMIT 1 FOR UPDATE` over a key window, and carriage takes it as a one-row source; (b) a template-only source, `FIRST` | (a): R4; the row is found by the window's descent and claimed with an `UPDATE`'s `U` as I11a's rows are | (a), adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone) |
| Q2 | G2's form | (a) **optional carriage**: `INTO $ok OPTIONAL` binds nothing where no row is found, and every later statement that reads an unbound name, directly or through a name it would have bound, is skipped; (b) a guarded block, `WHEN BOUND($ok) ... END`; (c) no form: a district with no order refuses the call and the driver stays at one `CALL` a district | (a): no block syntax, the skipped set is the read-set's closure and is fixed at registration (R2); `CHECK` over an unbound name is skipped as a statement is | (a), adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone) |
| Q3 | G3's form | (a) a write's `WHERE` reads an expression over parameters, carried names and literals as a key bound, typed at compile as a `SET` value is (`types.md` §3.2b), no column in it; (b) a body statement that binds a name from an expression, `LET $lo = ...` | (a): it is IMP-002's and removes G1's twenty parameters too; (b) adds a statement kind | (a) with integer operands (census §3.3), adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone) |
| Q4 | G4's form | (a) `UPDATE ... RETURNING SUM(<column>) INTO $amt`: an aggregate over the rows the statement wrote, one value, zero rows giving the type's zero; (b) `SELECT SUM(...) INTO ... FOR UPDATE` over the window, claiming every row; (c) the sum kept on the order's row by NewOrder and carried by the form that exists (`RETURNING o_c_key, o_total INTO`) | (a): the rows are the call's own versions (R1) and are walked once; (c) needs no engine work and is a schema change of the benchmark's, which the archive must not make to one engine alone | (a), adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone) |
| Q5 | The body's shape over ten districts | (a) written ten times in the text (60 statements, within today's bounds once Q3 (a) stands); (b) a repetition construct | (a): no construct, no bound moved; (b) is control flow (R3) | (a), adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone) |
| Q6 | The close's measurement | (a) C02 and C01, `mixed` with Delivery explicit against Delivery as the template, method and reps the operator's; (b) the suite and rigs only | (a) | (a), its method asked at the close; adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone) |
| Q7 | Whether mode `mixed` itself takes Delivery as a `CALL` once the close reads H3 holding - the mode the ceiling target is read in, compared against `PGS-0004`, whose Delivery is explicit | (a) `mixed` takes it; (b) a new mode, `mixed` unchanged | (b) until the operator says: it moves what the target's figure means | (b), adopted on the operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone) |

## 5. Stages

Six stages: a large milestone. Tag groups, fixed here: **S1 and S2**, then
**S3 and S4**; the close (S5) tags.

| stage | what | gate |
|---|---|---|
| **S0** | The census: each of G1 to G4 registered at `dev` and its refusal recorded with its byte; the native paths each form would reuse (a window's first row under a claim, a write's key bound, the rows an `UPDATE` wrote); the design of each form under Q1 to Q4 with its registration proof; H2's argument on paper | documents only; review; Q1 to Q4 marked before S1 |
| **S1** | G1: the window's first row claimed and carried | review; full suite; rig cell (H2) |
| **S2** | G2: the unbound name and what it skips | review; full suite; rig cell (R2) |
| **S3** | G3: a write's key bound from an expression over the call's values | review; full suite |
| **S4** | G4: the written rows' aggregate carried | review; full suite; rig cell (R1) |
| **S5** | The close: the whole Delivery as one template in a suite cell over the archive's schema, each order delivered once on two cores; `template.md` §4a and §7, KG-491, IMP-001's and IMP-002's rows; the archive's template handed over (R6); H3 and H4 by Q6; overhead A/B | the close's suite |

## 6. What TMPL-AA-001 does not do

- It does not compile a body (KG-483, GB-S4's), raise a bound of
  `template_catalog.hpp`, or admit a 15-line NewOrder (IMP-001).
- It does not let a body read a row it does not hold (IMP-004), and it
  templates neither OrderStatus nor StockLevel in `mixed`.
- It does not change Delivery's cost inside the engine: the emptied leaves
  its walk crosses are BTREE-AB-001's, its row waits TXN-AA-001's and
  TXN-AB-001's.
- It moves no hard invariant and no superblock version; a template row's
  head may gain a field, read as GB-S3's `v2` reads `v1`.

## 7. What must be met first

- The operator opens the order (Q0) and marks Q1 to Q4 after S0.
- GB's open stages do not precede it: S1 to S4 touch registration's
  carriage proof (GB-S2, landed) and no stage GB has not built. A merge
  with GB-S4, if it opens first, is in `CompileTemplateStatement`.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-07, not opened

Written from `template.md`, `parser-v2.md` I11a and the perf archive's
driver as read at the commits above. Not built, the suite not executed,
nothing measured. New category `TMPL`, letters `AA`.

### S0 - the census and the forms' design, 2026-12-09

On `tmpl-aa-001-delivery-as-one-call` at `61a0993ec`, documents only:
`tmpl-aa-001-s0-census.md`. Each of G1 to G4 registered and its refusal
recorded with its byte (census §1); the native paths each form reuses
(§2); the forms under Q1 to Q4 and the body under Q5 (§3); H2's argument
(§4). Q0 to Q7 adopted on the operator's standing go-ahead of 2026-12-09
(go-ahead-achieving-milestone), CLA's proposals (`raft-marks-2026-12-09.md`
§1); Q3 narrowed to integer operands. Nothing built; the suite not
executed for a documents-only stage; overhead not measured; measured at the
milestone's close.

### S1 - the window's first row claimed and carried, 2026-12-09

On `tmpl-aa-001-delivery-as-one-call` over `3d06aa346`. `SELECT ... FROM
<btree> WHERE ... ORDER BY <tuple key> [ASC] LIMIT <n> FOR UPDATE`: the
walk inside the tuple key's bound, stopped at the `n`th claim, each row
under its own unit and no window declared; a body's carrying `LIMIT 1` is
GB-R2's one row; registration asks a locking read's pagination
(`parser-v2.md` I11a, `txn.md` §5, `template.md` §4a, the manual). Cells:
`LockingReadFirstRowsTest` (six), `TemplateCarriageTest.
AWindowsFirstRowIsClaimedAndCarried` and three registration cases, and the
rig cell `TemplateCarriageRigTest.TwoCallsOfOneWindowDeliverEachOfItsRowsOnce`
(H2, two cores). Review (critics-developer): no correctness bug; applied -
the held-past-a-re-run clause in the three docs, the view refusal and the
refusal byte folded into `LockingReadFirstRowsOn`, one walk block, the
many-leaf and the parked-second-row cells. Not taken: a `REPEATABLE READ`
cell for H2's refusal, which is `txn.md` §5's unchanged rule. Suite: 6,151
of 6,152 passed; the one red cell is
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`,
open in `docs/inflight/bugs/` and red at every run since `f1ccec2d3`, so
the close is narrow on it. Overhead not measured; measured at the
milestone's close.

### S2, S3 and S4 - the unbound name, the computed key, the carried sum, 2026-12-09

On `tmpl-aa-001-delivery-as-one-call` over `947cddab6`, one commit for
the three (their code shares the call loop and the carriage cells).
**S2**: `INTO ... OPTIONAL` on a locking read or an `UPDATE` binds
nothing on no row; each later statement reading an unbound name is
skipped, counted 0, and the reply ends ` skipped=<k>`; registration
refuses a `CHECK` and an answering last `SELECT` over such a name, and
`OPTIONAL` on an `INSERT` (R2: the skipped set is the text's).
**S3**: a compared value of a `WHERE` (and of a `CREATE CABIN` predicate)
is integer arithmetic over literals, holes and names, folded once - at
the parse, or at a kept parse's bind - checked `int64`, the literal at its
operator's byte (`parser-v2.md` I10a); registration defers a fold refusal
to the call. **S4**: `UPDATE ... RETURNING SUM(<integer column>) INTO
$x`, the `int64` sum of the call's own versions (R1), no GB-R2 proof;
zero rows is no row. Cells: `TemplateCarriageTest` (`AnOptional*`,
`OptionalIs*`, `AWhereKey*`, `AnUpdatesSum*`), `ParserTest.
AComparedValuesIntegerArithmeticIsFoldedAtTheParse`, `KeptParseTest`
(the arithmetic statements in the EA-R1 set, `AValuesArithmetic*`). The
R1 and R2 rig cells are S5's whole Delivery on two cores, which reads
both. Review (critics-developer): fixed by the reviewer - a fold refusal
raised at a KWP bind (the text path answers it; `kwp_session.cpp`
`BindKept`), and a carried column named `sum` read as the aggregate;
applied - the hole count in place of a tree scan, the unread
`bare_numeric` flag, the nesting cap at 32 as the spec says; written to
the docs - the `CREATE CABIN` predicate (N2) and, in KG-491, the
registration's deferral of every fold refusal (N1) and a decimal
parameter's text path (N3). Not taken: folding inside `HoleWalk` (about
90 lines fewer) - behaviour-preserving, left for a follow-up so the
close's suite reads the code the review read. Overhead not measured;
measured at the milestone's close.

### S5 - the whole Delivery as one call, 2026-12-09

`TemplateCarriageRigTest.TheWholeDeliveryDeliversEachOrderOnceOnTwoCores`:
the archive's schema and keys, ten districts of five statements and three
names; two calls on two cores deliver each of the twenty orders once
(each customer one delivery, the lines' sums landed whole), and a third
call skips all forty writes (` skipped=40`); 20 of 20 repeats. H2 holds
there and in S1's rig cell. The archive's template is handed over in
`tmpl-aa-001-archive-handover.md` (R6); H3 and H4 wait on its commit
(`raft-marks-2026-12-09.md` §2). Docs: `template.md` §4a and §7, KG-491,
the manual, `CLAUDE.md`'s row.

### The close - overhead A/B, 2026-12-09

`61a0993ec` (`v3.6.24-7-g61a0993ec`) against `76921a8c9`
(`v3.6.24-10-g76921a8c9`), `build-release`, **`DEV-TMPFS`** (adopted,
`raft-marks-2026-12-09.md` §2), the archive's C01 and C02 in `templates
mixed` at archive `01a29ad`, arms interleaved AB BA AB, 3 reps of 30 s +
90 s (cut from the archive's 120 s + 600 s to the budget):
`bench/v3.6.24/results-tmpl-aa-001-close-v3.6.24-10-g76921a8c9.md`. **No
resolvable loss in throughput, p50 or p99**: C02 NOPM B/A 0.991, 1.006,
0.992 inside the arms' 2.7 to 2.9 % spread, server CPU/tx B/A 0.993 to
1.006, row-lock waits equal (70 to 71 % of ASH samples in both); C01 B/A
1.029, 1.047, 0.947 under a 12 to 24 % spread, which resolves nothing
below about 12 %. What the workload reaches of the change is the compared
value's parse alone: its `FOR UPDATE` is a keyed point read and its
Delivery is no template in `mixed`, so the first-rows walk, `OPTIONAL` and
`SUM` are unmeasured there; H3 and H4 wait on the archive's whole-Delivery
mode (R6). **The milestone closes narrow** on
`DropTableReclaimTest.FiveCreateFillDropRoundsGrowTheVolumeByLessThanOneRound`
(open in `docs/inflight/bugs/`, red before this order) and on H3/H4 not
read.

