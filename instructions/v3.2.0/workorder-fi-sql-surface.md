# Work order FI - the SQL surface: refusals with no byte, forms refused by name, and where the dialect differs

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 13 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FI-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Expressions in `UPDATE ... SET`
(BJ)", "Transitions (BV)", "Column slots and `ADD`/`DROP COLUMN` (BW)",
"Unique indexes (BX)", "The query layer and the DML forms (BU)", "The `sys`
views and the statistics stores (BO)", "`READ ONLY` transactions (CS)",
"Locking reads (DC)", "The audit's logic defects (G27-G42)", "The heap as
data pages (DN)", "Views (DP)", "A primary key over the Keystone (DR)";
`instructions/v3.2.0/known-gaps-coverage.md`.

## 0. What FI is

Kind: parser and dispatcher; no storage change.

`CLAUDE.md`'s rule is that every refusal carries the byte of the offending
token and that `Unsupported` and `NotImplemented` are told apart. These
entries are where the surface falls short of that rule or of a client's
expectation: six refusals over a view and an `UPDATE`'s bare literal name no
byte; the query grammar's refusals by name reach no client; a statement
opening with `(` reaches neither grammar; `ON CONFLICT` reacts to one
arbiter; forms of `UPDATE ... SET`, of the locking clause and of Transitions
are refused by name and unbuilt; a lone `NULL` is `varchar`. Each is a
refusal or a naming, never an answer.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

20 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-108 | 1722 | Expressions in `UPDATE ... SET` (BJ) | Refused by name at their byte, never parsed and dropped | fix | FI-S3 |
| KG-153 | 2105 | Transitions (BV) | Not built | mark | FI-S3 |
| KG-157 | 2137 | Transitions (BV) | `CREATE`/`DROP TRANSITION` inside an explicit transaction commit at the statement | fix | FI-S4 |
| KG-159 | 2158 | Column slots and `ADD`/`DROP COLUMN` (BW) | An `UPDATE`'s bare literal is refused by the encoder with no byte | fix | FI-S1 |
| KG-170 | 2237 | Unique indexes (BX) | `ON CONFLICT` reacts to one arbiter | mark | FI-S3 |
| KG-172 | 2250 | Unique indexes (BX) | Under READ COMMITTED inside an explicit transaction, `ON CONFLICT DO UPDATE`'s arm reads at the statement's view | fix | FI-S4 |
| KG-177 | 2309 | The query layer and the DML forms (BU) | The query grammar's refusals by name reach no client | fix | FI-S1 |
| KG-178 | 2314 | The query layer and the DML forms (BU) | A statement opening with `(` | fix | FI-S1 |
| KG-179 | 2316 | The query layer and the DML forms (BU) | An aggregate reading an enclosing query's column inside a subquery | fix | FI-S2 |
| KG-180 | 2319 | The query layer and the DML forms (BU) | A lone `NULL` is `varchar` | fix | FI-S2 |
| KG-181 | 2323 | The query layer and the DML forms (BU) | `UPDATE ... FROM` reads its `FROM` row only in its WHERE | fix | FI-S3 |
| KG-210 | 2617 | The `sys` views and the statistics stores (BO) | Six refusals over a view name no byte | fix | FI-S1 |
| KG-273 | 2971 | `READ ONLY` transactions (CS) | The refusal is on the routing token, not the parse | fix | FI-S1 |
| KG-354 | 3704 | Locking reads (DC) | Not built, refused by name | mark | FI-S3 |
| KG-389 | 3958 | The audit's logic defects (G27-G42) | A `CREATE TABLE` of tens of thousands of columns is refused late | fix | FI-S1 |
| KG-399 | 4023 | The heap as data pages (DN) | The query layer refuses `keyidentity` | fix | FI-S2 |
| KG-429 | 4195 | Views (DP) | A body's refusal at `CREATE VIEW` carries the body's own byte | fix | FI-S1 |
| KG-431 | 4201 | Views (DP) | A view's column dependencies are by name, a superset | fix | FI-S2 |
| KG-439 | 4271 | A primary key over the Keystone (DR) | `ON CONFLICT DO NOTHING` on the tuple key skips a row whose key is held before the row's own refusals are asked | fix | FI-S1 |
| KG-451 | 4343 | A primary key over the Keystone (DR) | `PURGE` on an embedded key names a live key by its id | fix | FI-S1 |

## 2. Rules

- **FI-R1.** DS-R2's form: no statement that was answered is refused, and a
  refusal that gains its byte changes nothing else.
- **FI-R2.** Feature scope stays narrow (`CLAUDE.md`): a form is built only
  on the operator's mark; S1 only makes refusals truthful.
- **FI-R3.** Nothing new is reserved: keywords hash as identifiers, and
  `kFingerprintVersion` moves only by its bump rule.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FI-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FI-Q0 | Is FI opened, and with what scope? | S1 (truthful refusals) on the standing go-ahead's kind of work; S2..S4 only for the forms the operator marks | (b) S1 only | - |
| FI-Q1 | Which unbuilt forms are built (KG-108, KG-153, KG-170, KG-181, KG-354). | the operator's, form by form; CLA proposes `ON CONFLICT` on any one unique index's columns as target (EB built the arbitration) and boolean literals, and names the rest | - | - |
| FI-Q2 | A lone `NULL` and a bare integer's type (KG-180). | an untyped literal takes its context's type where exactly one type fits, typed at compile, no implicit conversion otherwise | (b) left: `CAST` is the spelling | - |
| FI-Q3 | `CREATE`/`DROP TRANSITION` inside an explicit transaction (KG-157). | refused there by name rather than committed at the statement | (b) made transactional | - |
| FI-Q4 | `ON CONFLICT DO UPDATE`'s arm under `READ COMMITTED` (KG-172). | follows CR's verdict | - | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FI-S0** | the entries re-read; every refusal site without a byte found by a sweep, not only the listed ones | all of §1 | the list of sites |
| **FI-S1** | truthful refusals: the byte, the code, the grammar that answers | KG-159, KG-177, KG-178, KG-210, KG-273, KG-389, KG-429, KG-439, KG-451 | a cell per site |
| **FI-S2** | typing and names | KG-179, KG-180, KG-399, KG-431 | FI-Q2 marked |
| **FI-S3** | the forms the operator marks | KG-108, KG-153, KG-170, KG-181, KG-354 | FI-Q1 marked; each form with its contract cells and its manual section |
| **FI-S4** | statements whose transaction is not the one written | KG-157, KG-172 | FI-Q3, FI-Q4 marked |
| **FI-S5** | the close: `manual/sql/sql.md` verified against the code again | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FI does not do

- It adds no general-purpose DBMS feature unasked.
- It does not state the deliberate dialect differences (KG-110, EW's).

## 6. What must be met first, and what waits for it

**Before FI**: EW-S1. FI-Q4 waits for CR. Otherwise independent, and its S1
may run at any time.

**FI before**: FL.

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
