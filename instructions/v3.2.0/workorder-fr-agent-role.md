# Work order FR - the agent's session: a lever set that holds the plan surface and nothing that destroys, with ownership, budgets and a record

Status: **WRITTEN 2026-11-30, not opened** (`raft-marks-2026-11-30.md` §18),
on the operator's word (§0). Written by CLA in a Claude Code session on
`worktree-fq-fr-templates-agent-role` from `c6cb7e8c3`
(`v3.5.3-10-gc6cb7e8c3`), documents only. **Nothing was built, run or
measured.** **No item of §4 is marked.** FR follows FO-S4
(`workorder-fo-plan-clause-templated-transaction.md` §4.4), which builds
the agent's loop and leaves open who the agent's session may be.

Tags: `[operator]`; `[source-read]` read by CLA at `c6cb7e8c3`, with
`path:line`; `[design]` CLA's, unbuilt; `[quiet-wrong]`. Nothing is
`[measured]`.

Related: `docs/conceptnotes/cn1-agent-operable-optimization-surface.md`
(B1-B3, R1-R6, §4's classes D-A to D-G), FO, `workorder-cx-managed-plans.md`
(CX-R5, CX-R9), `docs/spec/protocol.md` §14 (roles),
`include/kds/server/role.hpp`.

---

## 0. What FR is, and why it is needed

`[operator]` (2026-11-30, rendered here): *"Write follow-up milestones for
the above too, if they are needed."* - of FO's S3, S4 and S5 to S7. CLA's
reading of the three is in `workorder-fq-templated-transaction.md` §0; FR
is the answer for **S4**.

`[design]` FO-S4 gives an AI's session everything it needs to *find* a
better plan: statistics per plan, `ANALYZE`'s clause, `ADVISE PLAN`, and
the clause itself, which any role may write on its own statement. What it
cannot do without help is **adopt** one for other callers: `CREATE PLAN`,
`ALTER PLAN` and `DROP PLAN` are admin statements
(`[source-read]` `manual/sql/sql.md:1627`), and the role model is
three ranks ordered by inclusion, where admin is *"everything, including
DDL, STOP, SYNC and server-wide SET"* (`[source-read]`
`include/kds/server/role.hpp:8-13`).

**So today an agent that may fix one plan may also drop every table and
stop the server.** CN-1 names that outcome as the failure the concept
exists to avoid: *"give a model a superuser connection"* (CN-1 §4). FR
closes it: a session that holds the plan levers and nothing that destroys.

### 0.1 Not in FR

- Any model in the engine, or any behaviour conditioned on the author
  being an agent (CN-1 B3): FR's lever set is a grant, held by whoever is
  given it.
- CN-1's other levers - residency, `WARM`, Cabins created ahead of an
  access. CN-1 §7 gates those on a diagnostic counter that has not been
  measured; FR builds none of them.
- Per-relation grants (`protocol.md` §14's later refinement).
- A version, a tag or a push.

## 1. The tree as read at `c6cb7e8c3`

- `[source-read]` `include/kds/server/role.hpp:6-24`. Three roles,
  `readonly < readwrite < admin`, *"ranks, not grant sets, on purpose"*: one
  comparison per statement (`RoleCovers`, `:41-43`), a word in the users
  file. Per-relation grants are named as a refinement that slots in under
  the rank check. With `auth = off` every session is admin.
- `[source-read]` `src/server/command_dispatcher.cpp:1878`, `:1978`.
  `RequiredRole(cmd, rest)` classifies a statement by its leading words;
  the dispatcher refuses where the session's role does not cover it.
- `[source-read]` `include/kds/exec/plan_catalog.hpp:18-26`. A `sys.plans`
  row has one of two origins, captured or administrator's, at most one of
  each a shape, the administrator's outranking the captured. **No row
  records who created it.**
- `[source-read]` `include/kds/exec/admin_plans.hpp:75-78`. One plan DDL at
  a time for the instance; a second is refused `TxnConflict`.
- `[source-read]` `command_dispatcher.cpp:1603-1612`. `LogStatement` writes
  a statement to the server's log at Debug, a failed one at Warn. Whether
  any `sys` view answers "what did this user run" is FR-S0's to read; none
  is named in the manual's plan section.

## 2. Rules

- **FR-R1 - the agent has no path a user does not have** `[operator]`
  (CN-1 §1). Every lever is a statement; the lever set is a grant.
- **FR-R2 - the lever set is closed, and every lever is result-neutral and
  reversible** `[design]` (CN-1 R1, R2, R6-1). A statement enters it only
  if it can change no other statement's rows and has an inverse. §3.1 is
  the list; nothing outside it is reachable through the grant.
- **FR-R3 - the holder changes only what it made** `[design]` (CN-1 §4,
  D-B). A plan carries its creator; a holder of the lever set may alter or
  drop its own and no one else's.
- **FR-R4 - an administrator's word stands over a holder's** `[design]`.
  A shape with an administrator's plan takes none from a lever holder, and
  an administrator may disable or drop any holder's plan. CX-R9 is not
  amended: a holder's plan is a third origin, ranked below the
  administrator's and above the captured.
- **FR-R5 - a holder cannot hold the instance by silence or by noise**
  `[design]` (CN-1 R3, D-G). The plans a holder owns and the plan DDL it
  issues per interval are bounded; past the bound the DDL is refused
  `ResourceExhausted`, and an administrator may lapse all of a holder's
  plans in one statement. Every bound is provisional until measured.
- **FR-R6 - what a holder did is readable by SQL** `[design]` (CN-1 §2).
  Each lever statement a holder ran - when, who, the statement, its
  outcome - is in a view, and each plan in force names its creator.
- **FR-R7 - a holder's own grant is closed under its actions** `[design]`
  (CN-1 D-F). No lever creates a user, changes a role or widens a lever
  set.
- **FR-R8 - a session with no lever set pays nothing** `[design]`. The
  check is the one the dispatcher already makes per statement.

## 3. Design - `[design]`

### 3.1 The lever set

| lever | inverse | in FR |
|---|---|---|
| a `PLAN` clause on its own statement (FO) | - (it leaves nothing) | already any role's (FO-Q5) |
| `ANALYZE <select>`, `ADVISE PLAN FOR ...` | - | already `readonly`'s |
| `CREATE PLAN`, `ALTER PLAN` of its own | `DROP PLAN` of its own | **yes** |
| `WAYSTONE ON` / `OFF <select>` | each other | FR-Q3 |
| `GATHER` / `PUBLISH` / `RESTORE STATISTICS` | `RESTORE`, `DISCARD PENDING` | FR-Q3 |
| `CREATE CABIN` (observational), `DROP CABIN` of its own | each other | FR-Q3 |
| `ALTER TEMPLATE ... REPLAN` (FQ) | `REPLAN` | FR-Q3, after FQ-S1 |

Never in it: any `DROP` of a table, index, view, assertion, transition or
template; `ALTER TABLE`; `PURGE`; `STOP`, `SYNC`, `BACKUP`; a server-wide
`SET` (`JOIN_ORDER`, `CABIN_OPTIMIZER`); user and role management; and
`ANALYZE UPDATE` / `ANALYZE DELETE`, which run the write.

### 3.2 How the grant is held (FR-Q1)

The role model is a total order, and an agent fits no point of it: it
needs more than `readonly` (plan DDL) and, by CN-1 R4, should not need
`readwrite` (it writes no row). Two shapes keep `role.hpp`'s one-comparison
check:

- **(a) a capability beside the rank**: a user's line holds a rank and,
  optionally, `plan`. `RequiredRole` answers a rank or "the plan
  capability"; the dispatcher's check stays one comparison and one bit
  test. An agent is `readonly + plan`.
- **(b) a fourth rank**, `tuner`, between `readwrite` and `admin`: one
  comparison, but every holder may also write every row.

### 3.3 Ownership and the third origin

`sys.plans` gains `creator` and a third `origin`, `holder`. A compile's
sources become: the statement's clause, the administrator's plan, a
holder's plan, the captured plan, the search (FO §4.1 with one row
inserted). One shape holds at most one plan of each origin.

### 3.4 The record

`sys.lever_log`: memory-resident, per-core parts merged when read, as the
statistics views are (`sys-views.md`), bounded, emptied by a restart - a
record for operation, not an audit trail that survives a crash (FR-Q4).

## 4. Items for the operator (FR-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FR-Q0 | Is FR opened, and when? | S0 at once; S1 after FO-S3, since the plan a holder adopts is written in FO's items | (b) after FO closes | - |
| FR-Q1 | How the grant is held (§3.2). | a `plan` capability beside the rank | (b) a fourth rank, `tuner` | - |
| FR-Q2 | A holder's plan against an administrator's (FR-R4). | a third origin below the administrator's; the shape's administrator's plan wins and the holder's `CREATE PLAN` for that shape is refused, naming it | (b) one plan a shape, first come, the administrator able to replace | - |
| FR-Q3 | The levers beyond plan DDL (§3.1). | plan DDL only in FR; each other row is added by the order that owns it, once its inverse and its bound are stated | (b) all rows at once | - |
| FR-Q4 | The record's durability. | memory-resident (`sys.lever_log`), with every lever statement also in the server log at Info, where the operator's log retention keeps it | (b) a logged catalog relation, at a write per lever statement | - |
| FR-Q5 | The bounds (FR-R5). | a count of owned plans and a plan-DDL rate per holder, both settings, both `[design]` and provisional | (b) none until a holder misbehaves | - |
| FR-Q6 | `auth = off`. | unchanged: every session is admin, so no lever set exists to restrict; the manual says an agent must not be run against such an instance | (b) refuse plan DDL from a second session there | - |
| FR-Q7 | The name. CN-1 says "agent role"; nothing in the engine may know an agent (B3). | the capability is named for what it holds, `plan`; "agent" appears in the manual only | (b) `agent` | - |

## 5. Stages

- **FR-S0 - inventory (no engine code).** `RequiredRole`'s whole table:
  every statement class and the rank it asks. What the users file holds
  and how a line is parsed. What `LogStatement` and the `sys` views record
  of who ran what. Each lever of §3.1 with its inverse and what bounds it
  today. Closes with FR-Q1 to FR-Q3's marks.
- **FR-S1 - the grant.** The capability (or rank) in the users file, the
  session and `RequiredRole`; refusals name the capability; `--add-user`.
- **FR-S2 - ownership and the third origin.** `sys.plans`' `creator` and
  `origin = holder` (a superblock bump if the row changes); FR-R3 and
  FR-R4's refusals; `DROP PLAN` and `ALTER PLAN` by a holder on its own.
- **FR-S3 - bounds and the lapse.** FR-R5; `DROP PLANS OF <user>` for an
  administrator.
- **FR-S4 - the record.** `sys.lever_log`; `sys.plans.creator`.
- **FR-S5 - the proof.** FO-S4's scripted client run as `readonly + plan`:
  it finds a shape, tries clauses, adopts one, and every statement outside
  §3.1 it attempts is refused. No model is used.
- **Close.** The full suite; FR-R8's A/B on the point read, the keyed
  update and the single-row insert, in `build-release`.

## 6. `[quiet-wrong]` risks

None in the rows a statement returns: every lever is result-neutral by
FO-R2 and CX-R2, which FR does not touch. The risks are of authority, and
each fails loudly or not at all:

- **A statement misclassified by `RequiredRole`** reaches a holder that
  should not have it. One test per statement class, both sides of the
  capability; a class added later must be judged (no `default`).
- **A holder altering a plan it does not own** through a path that skips
  the creator check (`ALTER PLAN ... REPLACE VARIANT`, a `DROP` by name).
  One test per plan DDL verb.

## 7. What must be met first, and what waits for it

- FR-S1 waits for FO-S3; FR-S5 for FO-S4.
- `ALTER TEMPLATE ... REPLAN` as a lever waits for FQ-S1.
- FP's extensions are no lever: `CREATE EXTENSION` stays admin (FP-R6).

## 8. Stage log (CLA, appended as stages land)

Nothing has landed.
