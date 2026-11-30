# Work order FQ - templated transactions: a body registered once, called as one transaction, and kept compiled for the instance

Status: **OPEN 2026-11-30; FQ-S0 landed, FQ-S1 waits for FO-S1** (§9,
§10). Opened under the operator's auto gate (runner run 1796038180406) on
`wf-fq`; FQ-Q0, FQ-Q1, FQ-Q2 and FQ-Q4 are marked in §5. Written
2026-11-30 (`raft-marks-2026-11-30.md` §18),
on the operator's word (§0). Written by CLA in a Claude Code session on
`worktree-fq-fr-templates-agent-role` from `c6cb7e8c3`
(`v3.5.3-10-gc6cb7e8c3`), documents only. **Nothing was built, run or
measured.** **No item of §5 is marked.** FQ takes over FO's stages S5, S6
and S7 and FO's items FO-Q8, FO-Q9 and FO-Q10
(`workorder-fo-plan-clause-templated-transaction.md`, amended the same
day); FO is S0 to S4 from here on.

Tags: `[operator]`; `[source-read]` read by CLA at `c6cb7e8c3`, with
`path:line`; `[design]` CLA's, unbuilt; `[quiet-wrong]`. Nothing is
`[measured]`.

Related: `docs/conceptnotes/cn11-templated-transaction.md` (the concept,
O1 to O10), FO (the plan clause a body statement may carry),
`workorder-ea-prepared-statement-reuse.md`, `workorder-eu-prepared-chain-reuse.md`
(the kept parse, the kept chain), `workorder-cx-managed-plans.md` §8 CX-S6
(a compiled-chain cache measured and not built), `docs/spec/txn.md` §1, §5,
§6, `docs/spec/protocol.md` §5, `docs/spec/ddl-transactional.md`.

---

## 0. What FQ is, and why it is its own order

`[operator]` (2026-11-30, given in Korean, rendered here), quoting FO's
stages S3, S4 and S5 to S7 back: *"Write follow-up milestones for the above
too, if they are needed."*

`[design]` CLA's reading of "if needed", stage by stage:

- **FO-S3** (the stored plan reads the clause's items) **needs none**: it
  is the same production reaching its second surface, and splitting it
  from FO-S1 would split FO-R4's one vocabulary across two orders.
- **FO-S5 to FO-S7 need one, and this is it.** They wait on other marks
  than FO's (CN-11's ten), they add a catalog relation and a superblock
  version, their `[quiet-wrong]` risks are their own (a stale compiled
  body; a `CHECK` that passes and is false at commit), and their close
  measures a different thing (a transaction per round trip). Kept inside
  FO they would hold FO's close open on decisions FO does not own.
- **FO-S4** (the agent's loop) **needs one for the half it leaves out**:
  who an agent's session is allowed to be. That is FR
  (`workorder-fr-agent-role.md`).

FQ is the operator's second requirement of FO's word, whole: *"it must be
possible to register frequently used queries on the server as a
templated_transaction, and a templated_transaction registered this way
must be cached and optimized at the core engine level."*

### 0.1 Not in FQ

Control flow, variables, cursors, exception handlers, triggers, savepoints
(CN-11 §7). A general compiled-chain cache for statements that are not in
a template. Static lock ordering from a body's footprint (CN-11 §7). A
version, a tag or a push.

## 1. The tree as read at `c6cb7e8c3`

- `[source-read]` `docs/conceptnotes/cn11-templated-transaction.md:3-5`,
  `:329-344`. CN-11 is a concept; **no work starts until the operator rules
  on its §9**; O1 to O10 are unmarked.
- `[source-read]` `include/kds/exec/kept_chain.hpp:11-18`. A compiled chain
  is kept today only for **a named `SELECT` whose every step is a `kLookup`
  or `kProbe`** - no key set, range, index, Cabin, build, sub-chain,
  function or boolean residual, no outer-row key - over relations whose
  Keystone is issued.
- `[source-read]` `kept_chain.hpp:22-32`. It is **neither kept nor served**
  while an administrator's plan is enabled, under a minted view, while a
  view exists in the instance, or for `ANALYZE`; its key is the schema
  word, the core's catalog version, the session's namespace and the
  budgets.
- `[source-read]` `kept_chain.hpp:33-43`. A hole is rebound only where it
  is an integer bound to the tuple key or an `int64` column and the compile
  did not transform it; anything else compiles at that execution.
- `[source-read]` `kept_chain.hpp:44-52`. The slot belongs to **one named
  statement of one session**, with no lock and no atomic of its own; the
  borrow is declared before the schema word is read (EU-R2).
- `[source-read]` `workorder-cx-managed-plans.md` §8, "CX-S6 - done
  2026-11-18: measured, no cache built".

**So**: what the engine keeps compiled today is one narrow kind of read,
per session, and it stands aside whenever a plan or a view is present.
"Cached and optimized at the core engine level" for a template's writes,
index reads and planned joins is new work in every one of those respects.

## 2. Rules

- **FQ-R1 - one call, one transaction** `[operator]` (CN-11 §0). The call
  begins it, the body's end commits it, any failure aborts it whole. No
  transaction outlives a call.
- **FQ-R2 - a template is statements, not a second pattern model**
  `[design]` (CN-11 §3). Each body statement keeps its own fingerprint and
  is an ordinary statement to Waystone, access statistics and the Cabin
  controller. A template adds a name and a compiled form, nothing else.
- **FQ-R3 - the compiled form is a cache** `[design]` (FO-R9). The stored
  source is the authority. Discarding every compiled body costs compiles
  and changes no result; a mount rebuilds none eagerly.
- **FQ-R4 - a stale body is never run** `[quiet-wrong]`. A compiled body
  is served only where everything its compile read is unchanged: the
  schema word, the catalog version, every named relation's oid, the
  template's own row version. The borrows are declared before the word is
  read, as EU-R2 has it. A mismatch drops the body and the call compiles
  from source.
- **FQ-R5 - a template's plans are decided when it is registered**
  `[design]` (FQ-Q3). A body statement runs the plan its clause states
  (FO), else the plan the sources gave at registration, stored with the
  template as a clause. Statistics moving later move nothing; `ALTER
  TEMPLATE ... REPLAN` is the explicit act.
- **FQ-R6 - a call writes no catalog page and no template state**
  `[design]`. Registration is transactional DDL, logged, rolled back at a
  mount where its transaction lost (`ddl-transactional.md`). A call reads.
- **FQ-R7 - a statement outside any template pays nothing** `[design]`.
  The close measures it.
- **FQ-R8 - a call's refusals are the statements' own** `[design]`. A body
  statement refused inside a call is refused with its own code and its
  byte in the stored source, naming the template and the statement's
  ordinal; the call is then aborted whole.

## 3. Design - `[design]`

### 3.1 The surface (CN-11 §3, the spelling FQ-Q1's)

```sql
CREATE TEMPLATE transfer (src int64, dst int64, amt decimal(18,2)) AS
  UPDATE accounts SET balance = balance - $amt WHERE id = $src;
  UPDATE accounts SET balance = balance + $amt WHERE id = $dst
    PLAN (ACCESS accounts TUPLE_KEY (POINT));
  INSERT INTO transfers (src, dst, amt) VALUES ($src, $dst, $amt);
END;

CALL transfer(41, 7, 100.00);
ALTER TEMPLATE transfer REPLAN;     -- FQ-Q3
DROP TEMPLATE transfer;
SELECT name, statements, state, plan_fixed_at FROM sys.templates;
```

A `CALL` is one statement over KWP: parsed once, bound and executed per
call with typed parameters, no new frame (CN-11 §3).

### 3.2 What registration does

1. Parses each body statement with its parameters as typed holes.
2. Binds every name to an oid and records the dependencies (RESTRICT on
   `DROP` and `RENAME`, CN-11 O9).
3. Checks each statement's plan clause by FO's rules that do not depend on
   values.
4. Fixes each statement's plan (FQ-R5).
5. Writes one `sys.templates` row: the source, the parameter list, the
   fixed plans as clauses.

### 3.3 What the engine keeps

One table for the instance, on the administrator's plans' pattern
(`include/kds/exec/admin_plans.hpp:47-52`, `:66-74`): partitioned, a
latch held for one lookup, an immutable object handed out by shared
pointer and read with no latch held. Per template the object holds the
kept parses, the declared borrows, and for each statement the compiled
form it can keep:

| statement kind | kept today | FQ |
|---|---|---|
| `SELECT` of tuple key lookups and probes | yes, per session (`kept_chain.hpp`) | kept for the instance |
| `SELECT` through an index, a range, a key set, a Cabin, a join | no | FQ-S3, by FQ-Q4 |
| `UPDATE` / `DELETE` by a key or an index | no | FQ-S3: the compiled `WHERE` step and the write's arm |
| `INSERT ... VALUES` | no | FQ-S3: the row layout and the encoded constants |
| a statement holes cannot be patched into (a value the compile transforms) | - | compiled at each call, and counted |

A call copies what it must fill and compiles nothing where the table says
kept. **How much of a call's cost that removes is FQ-S0's measurement**;
CX-S6 found a general cache not worth building, and FQ does not assume the
answer is different for templates.

## 4. `CHECK` (FQ-S4)

CN-11 §4 whole: a positional `CHECK (predicate)`, the keys it reads held to
the decide, read under a view minted after the last hold. **Built only on
O10's mark** (FQ-Q2). A body without `CHECK` is complete without it.

## 5. Items for the operator (FQ-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FQ-Q0 | Is FQ opened, and when? | S0 at once (it measures and builds nothing); S1 after FO-S1 lands, since a body statement's clause is FO's | (b) after FO closes | (a), CLA's proposal, adopted under auto gate (runner run 1796038180406), 2026-11-30 |
| FQ-Q1 | The spelling (was FO-Q8). The operator's word is "templated_transaction"; CN-11 O1 proposes `CREATE TEMPLATE ... AS ... END` and `CALL`. | CN-11's; "templated transaction" the concept's name in prose | (b) `CREATE TEMPLATED TRANSACTION <name> ...` | (a), CLA's proposal, adopted under auto gate (runner run 1796038180406), 2026-11-30 |
| FQ-Q2 | CN-11's marks (was FO-Q9). | S1 opens on O2 (a `CALL` inside `BEGIN`), O3 (the sigil), O5 (values between statements), O7 (the reply), O8 (retry), O9 (the catalog); `CHECK` (O4, O6, O10) is S4 and may be left unbuilt | (b) every O marked before S1 | (a), CLA's proposal, adopted under auto gate (runner run 1796038180406), 2026-11-30 |
| FQ-Q3 | A template's plan when the statistics move (was FO-Q10). | fixed at registration, moved only by `REPLAN` (FQ-R5) | (b) it follows `join_order` as an unregistered statement does | - |
| FQ-Q4 | Which statement kinds are kept compiled. | S0's measurement decides, kind by kind: a kind is built only where compile is a share of its cost worth removing; the rest compile per call and say so in `sys.templates` | (b) all of §3.3's table, unmeasured | (a), applied per §6.1: FQ-S3 builds a kind only once an in-server measurement shows its compile at 5 % or more of its server CPU (the line on the server's CPU, CX-Q37 (c), for FQ only); S0 orders the kinds and rules none out; CLA's proposal, adopted under auto gate (runner run 1796038180406), 2026-11-30 |
| FQ-Q5 | A body statement against an administrator's plan for its shape. | the template's own fixed plan first: it is the statement's clause (FO-Q3 (a)) | (b) the administrator's plan first, and the body is not kept while one is enabled, as the kept chain is not | - |
| FQ-Q6 | Who may register and who may call. | `CREATE` / `ALTER` / `DROP TEMPLATE` admin; `CALL` by the rank the body's most demanding statement needs | (b) registration by `readwrite` | - |
| FQ-Q7 | Bounds. | at most 64 statements a body and 16 parameters; the instance's template count bounded by a setting; all `[design]`, provisional until S0 | - | - |
| FQ-Q8 | A view in a body. | admitted where the view absorbs (`view.md`); the kept chain's "no view in the instance" condition is re-derived per template, not carried | (b) refused in a body in FQ | - |

## 6. Stages

- **FQ-S0 - premise (no engine code).** In `build-release`: the share of
  server CPU that is parse, bind and compile for each statement kind of
  §3.3 on the scenarios' transactions; round trips per transaction now.
  The census of what each kind's compiled form must carry and what a hole
  may be patched into. Closes with FQ-Q1, FQ-Q2 and FQ-Q4's marks.
- **FQ-S1 - registered and called, compiled at every call.**
  `sys.templates` (a logged catalog relation, a superblock bump), the
  DDL, `CALL` over KWP, the transaction boundary, FQ-R8's refusals,
  dependencies. **Correct before fast**: no cache yet.
- **FQ-S2 - the instance's table.** Kept parses and borrows; FQ-R4's key
  and its drop; one test per DDL kind that must invalidate.
- **FQ-S3 - compiled forms, kind by kind** as FQ-Q4 marks.
- **FQ-S4 - `CHECK`.** On O10's mark.
- **Close.** The full suite; the measurement of §7.

### 6.1 FQ-S0's findings (2026-11-30, `wf-fq` at `92c3b296d`)

`[measured]` `bench/v3.5.3/results-fq-s0-template-premise-v3.5.3-21-g92c3b296d.md`,
`bench/template_premise_bench.cpp`: in-process at one core, `build-release`,
pinned. Of the server's whole autocommit statement:

| kind | parse % | compile % |
|---|---|---|
| point read | 28.8 | 12.4 |
| index read | 20.5 | 11.6 |
| a join on a key | 36.7 | 16.8 |
| keyed update | 30.0 | 8.2 |
| index update | 22.6 | 6.1 |
| keyed delete | 27.4 | 4.5 |
| `INSERT ... VALUES` | 29.8 | not separable |

Round trips now: scenario 0's trade 6 (`BEGIN`, 4, `COMMIT`), scenario 2's
booking 10 (`BEGIN`, 8, `COMMIT`, with client checks between statements 4
and 5 that only `CHECK` could move to the server).

**Hypothesis and its check.** Hypothesis: the compile proper is a share of
a body statement's server CPU worth removing (over a 5 % line) for each
kind of §3.3. Falsifier: a kind under 5 %. Verdict: **over the line for the
three reads (11.6 % to 16.8 %) and the keyed update (8.2 %); inside the
method's error for the index update (6.1 %) and the keyed delete (4.5 %);
unchecked for the `INSERT`.** The error: CX-S6 §8
(`bench/v3.4.12/results-cx-s6-compile-share-v3.4.12-112-g9712f5f0.md` §8)
found an in-process hot loop understates the in-server compile by 1.5x to
2x, and EU-S0 (`bench/v3.5.1/results-eu-s0-premise-v3.5.1-128-gfe3cc190f.md` §1, §2), measured
in-server on the six scenarios, puts `CompileWhere` at 2 % to 7 % of an
update's or delete's CPU, about 4 % to 5 % once its timers are taken off,
and `exec::Compile` at 15.0 % of a `SELECT`'s pooled (21.3 % in s5's point
reads, 1 % to 5 % where the mix is scans and joins). EU-S0's figures are
the scenario-based ones this stage was to give; they are cited, not re-run.
**Not measured here**: the bind apart from the compile (the name
resolution under a view; EU-S0's P2, under 2.1 % everywhere), and the cost
of materialising a kept parse (EU-S0: 3.4 % to 11.3 % of a write's CPU),
which a template call pays where a compile is skipped.

**The line** `[design]`, CLA's proposal, adopted under auto gate (runner run
1796038180406): FQ judges a kind against the server's CPU, not the client's
p50, because a call removes the wire per statement and its cost is one
round trip plus its statements' server time. This is CX-Q37's option (c),
which CX keeps open as the operator's; the mark applies to FQ's kinds only
and re-decides nothing of CX's cache.

**What it changes in the plan.** (1) The kept parse is no new lever against
named statements (EA keeps it), so §7's baseline already has it; FQ-S2's
kept parses matter against the unnamed statement only. The same holds for
the point read's compile: EU P3-K already keeps a named `SELECT` of tuple
key descents alone (`kept_chain.hpp:15-20`, `protocol.md` §5), so against
§7's baseline the point read's 12.4 % is removed already and a template
adds only its instance scope (§3.3's first row). (2) The round trip is the
larger lever: a trade's call removes 5 of 6. (3) FQ-S3 builds a kind only
after an in-server measurement (EU-S0's method, a counter around the
dispatcher's own compile call) on a template's body shows its compile at
5 % or more of its server CPU, net of the kept form's copy and patch. S0's
figures order the work: the join, the index read, the keyed update first;
the index update and keyed delete are measured before either is built or
declined; the `INSERT` likewise.

**The census of what each kind's compiled form must carry, and what a hole
may be patched into.** The point read's row is `[source-read]`
(`include/kds/exec/kept_chain.hpp:11-52`); a value list's `KeySet` and the
foreign-key constant are `[source-read]` (`include/kds/exec/step_compiler.hpp:155-175`,
`:286-300`); every other cell is `[design]`, unchecked against the compiler,
and FQ-S3 verifies each row against source with a test per kind before it
builds that kind (§8's second risk).

| kind | the form carries | a hole is patched into | a hole is never patched (compile at the call) |
|---|---|---|---|
| point read | the chain's steps (`kLookup`/`kProbe`), the select list | the key operand and residual literals it occurs in, every occurrence (EU-R1) | an embedded key's code, a value outside its slot's class |
| index read | the index step, its equality prefix, the residual | an equality prefix literal left as written `[design]` | a value list (sorted, deduplicated: `KeySet`); a range bound, until S3 shows how the compile writes it `[design]` |
| a join | the chosen order and every step, derived conjuncts `[design]` | the outer equality's literal and every copy equality propagation made of it (EU-R1's every-occurrence rule) | a literal the compile copied into a derived conjunct, until S3 shows it is found by its byte `[design]` |
| keyed update | the `WHERE` step, `WriteKeyOf`'s key, the compiled assignments (`CompiledAssignment`) | the `WHERE` key literal; an assignment's operand left as written `[design]` | a foreign-key column's folded `constant` (`CompiledAssignment::constant`) |
| index update | the `WHERE` step and the keys DU's index arm collects (`index.md` §9a) - collected per call, so only the compile is kept `[design]` | the index prefix literal `[design]` | as the keyed update |
| keyed delete | per call until measured in-server (FQ-Q4) | - | - |
| `INSERT ... VALUES` | per call until measured in-server | - | - |

## 7. Measurement

At the close, `build-release`, `bench/README.md`'s rules, inside the time
budget: a template's call against the same statements pipelined as named
statements in one explicit transaction - round trips, server CPU per
transaction, p50 and p99, at one core and above; FQ-R7's A/B on the point
read, the keyed update and the single-row insert with no template
registered. The CRUD weights (read 45, update 25, insert 20, delete 10)
give the direction.

## 8. `[quiet-wrong]` risks

- **A stale compiled body** (FQ-R4): wrong bytes read after a DDL.
- **A patched hole the compile had transformed**: a value folded into a
  bound, a key's code or a propagated equality, replaced in one place and
  not another. EU-R1's rule - rebind only what the compile left as
  written - is carried per kind, with a test per kind.
- **A `CHECK` true of a snapshot and false at commit** (CN-11 §4): the
  reason `CHECK` is gated on O10.
- **A plan fixed at registration that a later index drop makes unusable**:
  RESTRICT at the drop, as an enabled plan's pinned index has it
  (`admin_plans.hpp`, `EnabledPinningIndex`).

## 9. What must be met first, and what waits for it

- FQ-S1 waits for FO-S1 (the clause) and for CN-11's marks (FQ-Q2).
- FP-S5 (packages holding templates) waits for FQ-S1.
- FR's lever set names `CALL` and template DDL only once FQ-S1 has landed.

## 10. Stage log (CLA, appended as stages land)

- **FQ-S0 landed 2026-11-30** on `wf-fq` (the commit carrying this entry,
  from `92c3b296d`). Added `bench/template_premise_bench.cpp` and its
  `KDS_BUILD_BENCH` target, no engine code; the results file and §6.1 carry
  the measurement, the round-trip census and the hole census. FQ-Q0, FQ-Q1,
  FQ-Q2 and FQ-Q4 marked under the auto gate (§5). **FQ-S1 does not start
  in this run**: it waits for FO-S1 (§9), and FO's Stage log at `92c3b296d`
  records nothing landed; FO is another milestone, outside this run's scope.
  Committed as `b0af347a0`; suite 5,529 passed, 0 failed (Debug,
  `ctest -LE bs-nightly`). **Not offered to `dev`**: the push of `wf-fq`
  to `origin` was refused to the session, and a merge into the local `dev`
  (`5d5bcf100`, another run's unpushed EK merge) conflicts in
  `instructions/milestones.md`, so rule-dev-branch.md 2b's step is skipped
  for this stage.
- **FQ-S1 stopped 2026-11-30, not started**: its precondition (§9, FQ-Q0
  (a)) is FO-S1 landed. FO closed narrow on the local branch `wf-fo` at
  `d4b8af987`, which is on neither `origin/dev` nor the local `dev`;
  building on it would merge another milestone's unlanded branch into
  `wf-fq`. FQ-S1 resumes once FO is merged into `dev`, by syncing `wf-fq`
  with `dev`. CN-11's O2, O3, O5, O7, O8, O9 and FQ-Q3, FQ-Q5 to FQ-Q8 stay
  unmarked until then.
