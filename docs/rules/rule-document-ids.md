# Document ids — `<CATEGORY>-<LL>-<NNN>`

**Operator decision, 2026-12-03**, verbal, given in Korean and recorded in
English: *"The document management scheme changes. `$Category`, a two-letter
code, a version. Example: `WAL-AA-001`. `001`, `002` state that an order is
a follow-up milestone to the same milestone."*; then *"Leave this in
Claude's development rules."* (`instructions/v3.6.0/raft-marks-2026-12-03.md`
§1.)

Written by CLA in a claude.ai session on `direct-io-orders-and-document-ids`,
a branch of the session's clone, from `34c31605` (`origin/dev`), documents
only.

Tags: `[operator]` the operator's word; `[design]` CLA's reading of it,
adopted with this file unless the operator says otherwise (§5 lists each).

## 1. The id `[operator]`

A milestone work order written from 2026-12-03 on is named

    <CATEGORY>-<LL>-<NNN>        e.g. WAL-AA-001

- **`CATEGORY`** - what the milestone is about.
- **`LL`** - two capital letters: which milestone of that category.
- **`NNN`** - three digits: `001` is the milestone's first order; `002`,
  `003`, ... are **follow-up orders to the same milestone**, and the number
  is how a reader knows it.

## 2. How each part is given `[design]`

1. **A category is a subsystem's short name in capitals, 2 to 5 letters**,
   one per row of §4's table. A category is added by the commit that first
   uses it, with its row; an order is never filed under a category that
   has no row.
2. **Letters run `AA`, `AB`, ... `AZ`, `BA`, ... inside one category**, in
   the order the milestones are written, and are never reused: an
   abandoned milestone keeps its letters.
3. **A new piece of work takes new letters at `001`.** `NNN` rises only
   for an order that continues one milestone - what its close left open,
   its next step on the same hypothesis, its exploratory order's build. An
   order that depends on another, or comes after it, is not thereby its
   follow-up.
4. **A follow-up's status header names the order it follows** and says in
   one sentence what that order left to it. `001` names none.
5. **The file is `workorder-<category>-<ll>-<nnn>-<slug>.md`**, lower
   case, in the version directory work orders are written in
   (`instructions/README.md`). A census, a proof or a results file an
   order produces carries the id the same way (`wal-aa-001-s0-census.md`,
   `results-wal-aa-001-s1-<describe>.md`).
6. **An order's items carry its id**: stage `WAL-AA-001-S0`, rule
   `WAL-AA-001-R1`, operator item `WAL-AA-001-Q1`. **Inside its own order
   an item may be written by its suffix alone** (`S0`, `R1`, `Q1`);
   everywhere else - another order, a spec, a results file, a commit
   message, a source comment - it is written whole. Hypotheses (`H1`) are
   an order's own and are cited as `WAL-AA-001`'s `H1`.

## 3. What does not change `[design]`

- **Nothing is renamed.** Every order written before 2026-12-03 - AL
  through GF - keeps its two-letter id, its file and every citation of it;
  the rule "nothing is back-filled" (`CLAUDE.md`, Version Management)
  holds for names as for numbers.
- **A follow-up to a two-letter order is a new id at `001`** in its
  category, and its header names the old order (rule 2.4's sentence). The
  old order gains no number.
- **The register** (`instructions/milestones.md`) keeps one table: a new
  id goes in the `id` column as written, and the file's queries say how
  each form is matched.
- Raft marks keep their date names; specs, rules and `docs/inflight/`
  files keep theirs.
- A new id never collides with an old one: an old id is two letters alone,
  a new one always carries its category and its number.

## 4. Categories

| category | covers | first used |
|---|---|---|
| `WAL` | the log: its device, its flush, its sync, its segments, recovery's reading of it (`docs/spec/wal.md`) | `WAL-AA-001`, 2026-12-03 |
| `IO` | how the engine reaches a device: the reactor's I/O backend, the data file's open mode, its reads and write-out as I/O (`docs/spec/sched.md`, `docs/spec/page.md` §4, §9, §12, §13) | `IO-AA-001`, 2026-12-03 |
| `BTREE` | the clustered B+ tree and the index trees: descent, placement, a leaf's division and append, a split's record (`docs/spec/heap-and-tuple.md` §4.1, §5, `docs/spec/index.md`) | `BTREE-AA-001`, 2026-12-04 |
| `HOST` | the machine the server runs on, outside its devices: the CPUs it may use, their topology, its memory and the limits set on it (`docs/spec/sched.md`) | `HOST-AA-001`, 2026-12-04 |
| `TOOL` | tools an operator, a tuner or a DBA runs beside the server, and the platform-layer interfaces they share with it (`tools/`, `manual/server/`) | `TOOL-AA-001`, 2026-12-04 |
| `TXN` | a transaction among others: the lock family and its waits and wakes, the visibility window, the latches a statement takes while it holds a row, and what a hot row's hold is made of (`docs/spec/txn.md`, `docs/rules/rules.md` §3) | `TXN-AA-001`, 2026-12-04 |
| `KEY` | what a tuple key is: the Keystone's binding to a row, its release and its update (K1, K2), the delete-marked row and what retires it (`docs/rules/keystoneid-invariant.md`, `docs/spec/heap-and-tuple.md` §3.1b, §3.1c, §4.1, §4.1c) | `KEY-AA-001`, 2026-12-04 |
| `SCHED` | the reactor: its loop, what a round polls and in what order, a task's poll and where it pauses, the idle block, and the kicks and wakes that end it (`docs/spec/sched.md` §2 to §4, §7; a lock's or a latch's own wake stays `TXN`'s, the host's CPUs `HOST`'s) | `SCHED-AA-001`, 2026-12-05 |
| `TMPL` | templated transactions: what a body may say, what registration proves of it, carriage and the guard, a call's run (`docs/spec/template.md`; a `CALL`'s locks and waits among other transactions stay `TXN`'s) | `TMPL-AA-001`, 2026-12-07 |
| `PLAN` | how a statement's read is chosen: the step compiler's ladder and its access arms, the orders a structure already holds and the sorts dropped onto them, the join planner's order and price, plans and pins (`docs/spec/parser-v2.md` I11 to I12, `docs/spec/index.md` IX8 to IX9, `docs/spec/plan-stats.md`; an index tree's own descent and placement stay `BTREE`'s) | `PLAN-AA-001`, 2026-12-08 |
| `HA` | a second copy of the instance and its taking over: a standby's replay of the primary's log, what bounds the loss between them, promotion and the lineage it draws, and later the log's tail shipped, a commit that waits for a copy, and failover (`docs/spec/backup.md` §3 to §5, `docs/spec/wal.md` §12, §13; a backup, the archive and a restore stay `backup.md`'s own orders', recovery at mount `WAL`'s) | `HA-AA-001`, 2026-12-26 |
| `TYPE` | what a column's type is: the types a column may be declared with, each one's width, gate, comparison and key encoding, the value past one var-heap page, and a declared column's change from one type to another (`docs/spec/types.md`, `docs/rules/rule-fixed-length-tuple.md`, `docs/spec/alter.md` AL1's type forms; `ADD`/`DROP COLUMN` and renames stay `alter.md`'s own orders') | `TYPE-AA-001`, 2026-12-26 |
| `VHEAP` | the var-heap: a spilled value's lifetime, what releases it and when, and the use of its page again (`docs/spec/heap-and-tuple.md` §3.4, `docs/rules/rule-fixed-length-tuple.md` §5, §8b; which types spill and a value past one page stay `TYPE`'s, the log's records `WAL`'s) | `VHEAP-AA-001`, 2026-12-30 |

## 5. What the operator has not said `[design]`

Each is CLA's reading above and is the operator's to change:

- whether letters run per category (rule 2.2) or in one sequence across
  categories;
- the category list, and whether it is closed;
- whether old orders are ever renamed (§3 says never);
- whether a follow-up to a two-letter order may instead be numbered under
  the old id;
- whether the scheme reaches documents other than work orders and the
  files they produce.
