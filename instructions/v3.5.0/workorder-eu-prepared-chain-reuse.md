# Work order EU - a prepared statement's compile, paid once where nothing can answer differently: explored first, built in the order the CRUD weights give

Status: **CLOSED 2026-11-29 on the work branch, narrowed**, on the
operator's standing go-ahead (go-ahead-achieving-milestone,
`raft-marks-2026-11-29.md` §5, §6, §7). **Built: P3-K** - a named `SELECT`
of tuple key descents alone keeps its chain and rebinds its `int64` holes
(`exec/kept_chain.hpp`, `protocol.md` §5): server CPU a point select -13.1 %
(`cores = 1`) and -9.6 % (`cores = 4`) against the opening commit, -14.3 %
and -12.2 % against its rebuild, every run below every OLD run
(`bench/v3.5.1/results-eu-close-v3.5.1-137-g310648297.md`). **Dropped**:
P1 (its obligation), P2 (its bar), P4 (EU-Q4). **Narrowed**: the general
rebind (EU-Q10 (a)); W measured 2.9 % to 3.3 % against the rebuild, a third
of S0's estimate; S2c measured by a probe only, the budget spent (§10).
OPENED 2026-11-29 from `9951721b6`; EU-Q0, EU-Q2 to EU-Q11 are CLA's
proposals adopted on the go-ahead, EU-Q1 (a) CLA's proposal taken on the
operator's renewed go-ahead "both and no verify push" (§6 of the same
file).
**WRITTEN 2026-11-29** (`raft-marks-2026-11-29.md`
§4), on the operator's word *"write an exploratory milestone for the plan
cache, and write it as a performance-improvement milestone that takes the
performance weights into account"* (given in Korean, rendered here). It
answers CLA's report that, on the key paths, compile is 36 % to 48 % of
KDS's server CPU, while PostgreSQL and Oracle book none. Written by CLA on
worktree `plan-cache-exploration-workorder` (branch
`worktree-plan-cache-exploration-workorder`) from `23e092f1b`
(`v3.5.1-124-g23e092f1b`). Documents only. Nothing was built.

**Every `[source-read]` claim with a `path:line` was read by CLA at
`23e092f1b`.** The `[measured]` figures of §0.1 come from a probe CLA ran
the same day. It used a release `kds_server` built at `4ca8ec4ea`, whose
`src/`, `include/` and `CMakeLists.txt` equal `23e092f1b`'s
(`git diff 4ca8ec4ea 23e092f1b -- src include CMakeLists.txt` is empty).
The probe ran at `cores = 1`, loaded through `eqbench` (scenario 1 at
10,080 bars, scenario 2 at its defaults, scenario 3 at 10,000 loans,
indexed). `sys.statement_stats` was read at the end of each run. The data
file was deleted, and nothing of the probe is archived. S0 re-measures
every one of these figures before G0 judges anything (EU-R4).

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]` and
`[quiet-wrong]`, as in DT's order.

Related:
- `instructions/v3.4.0/workorder-cx-managed-plans.md` §CX-S6 (`:508-519`,
  `:1394-1403`): the cache that was weighed and not built, and why.
- `bench/v3.4.12/results-cx-s6-compile-share-v3.4.12-112-g9712f5f0.md`
  §7 and §8.
- `instructions/v3.5.0/workorder-ea-prepared-statement-reuse.md`: the
  kept parse.
- `instructions/v3.5.0/workorder-em-front-end-reuse-without-quiet-wrong.md`:
  C3 and C4 built, C1 refused.
- `docs/spec/catalog.md` CT1 and CT2 (the schema version word).
- `docs/spec/plan-stats.md` (the statistics generation).
- `docs/spec/parser-v2.md` I12 (captured and administrator's plans).
- `docs/inflight/known-gaps.md:3113` (a reordered block compiles twice).

## 0. What EU is

### 0.1 The premise as measured

`[measured]`, probe, unarchived (C2): the probe's `sys.statement_stats`, per call, at `cores = 1`. No results file holds it, so it is a premise for S0 to re-measure and archive, never a baseline:

| statement (driver) | `compile_us` | `cpu_us` | compile share |
|---|---|---|---|
| s1 `SELECT * FROM s1_daily_bars WHERE id = ?` | 0.85 | 2.38 | 36 % |
| s2 `SELECT org_id ...` (a point by key) | 1.83 | 4.19 | 44 % |
| s2 `SELECT credit_limit ...` (a point by key) | 1.16 | 2.67 | 43 % |
| s1 three-relation join by key (`read-join-point`) | 1.86 | 4.17 | 45 % |
| s3 `join-loan-user` (a range and an index probe) | 3.81 | 7.90 | 48 % |
| s1 cross-join (10,080 heap rows walked) | 3.48 | 114 | 3 % |

`[measured]` (quoted) EO's breakdown
(`bench/private/tables-eo-three-engines-v3.5.1-63-g9543cf720.md`, at
`9543cf720`) books `parse_optimise` at 0.00 µs for PostgreSQL and Oracle
on every read statement. KDS books 0.9 µs to 16.9 µs. PostgreSQL reuses a
prepared statement's generic plan and Oracle a shared cursor. KDS compiles
every execution. On scenario 3's point read (`pk-user`) the execution
after the compile is 1.4 µs to 1.6 µs against PostgreSQL's 0.9 µs to
4.3 µs across the six loan cells (1.6 µs against 0.9 µs at
`loans10000-indexed`, the one cell where PostgreSQL's is the lower by
that much), and KDS then adds the compile, 1.0 µs to 1.1 µs.

`[source-read]` What `compile_us` holds. It is the span from the
statement's head (`command_dispatcher.cpp:1497`) to
`NoteStatementCompiled` (`command_dispatcher.hpp:1071-1074`). That covers
the dispatch, the kept parse's materialisation and substituted text
(`protocol.md:84`), the fingerprint, the bind's borrow, name resolution,
the plan table's lookup and the variant's choice, and `exec::Compile`.

CX-S6 timed the `exec::Compile` part alone, in-server, at 1.12 µs of a
point read's `compile_us` of 3.53 µs and 4.42 µs of a three-relation
join's 10.31 µs (results §8, `cores = 1`). The rest, 54 % to 68 %, was the front end. EA
has since removed the lex and the parse for a named statement, and EM
removed the namespace scan (C4) and a plan's second lex (C3). **The two
figures do not yet agree**: the probe's point read books a whole
`compile_us` of 0.85 µs, below CX-S6's `exec::Compile` alone (1.12 µs).
The shapes, the harnesses and the binaries differ (A7). So whether the
removable share has grown is unverified, and S0 reconciles the two on one
shape and one binary before any share is stated.

### 0.2 Why this is reopened, and what CX-S6 left open

`[source-read]` CX-S6 built no compiled-chain cache (CX-Q37 (a), revised;
`instructions/v3.4.0/workorder-cx-managed-plans.md:1401`). That decision rested on three
things that have moved since:

1. **The line was the client's p50, with a Python client** (33 µs to
   36 µs of every p50, `:1403`). The equal-client harness is now Rust
   (`tools/eqbench`), so every share against a client p50 moves up.
2. **The front end was the larger half.** EA's kept parse and EM's C3 and
   C4 have taken much of it out, so what a cache could remove is a larger
   part of what is left.
What has **not** moved: the line against server time, CX-Q37 (c), is
still the operator's (`:1401`). EU-Q1 asks it.

`[source-read]` CX-S6 also named the risk: *"a chain bound again per
statement is this order's one structure that could answer wrongly"*.
That is EU-R1.

### 0.3 What EU does

`[design]` EU explores before it builds, in three steps:
- it re-measures and splits the compile on the four CRUD kinds and the
  join shapes (S0);
- it admits only the cuts whose removable share clears a bar (G0);
- it proves each admitted cut by a spike with an equality harness (G1).

Each cut that survives is built in the order the CRUD weights give (§2),
smallest proof obligation first among equals.

## 1. The tree as read `[source-read]`

- **A kept parse holds no catalog state.** Names resolve at every compile,
  under the relation `IS` the bind declares, so the parse never goes stale
  (`protocol.md:84`).
- **A variant is chosen per execution from the bindings and never cached
  across bindings** (`instructions/v3.4.0/workorder-cx-managed-plans.md:518`).
- **A reordered block compiles twice.** `CompileBlock` compiles the
  written order first (its refusal is the statement's, and it is the
  decline's fallback), then the order in force: 5.3 µs against 2.5 µs for
  a three-relation join in-process (`known-gaps.md:3113-3121`). The probe
  saw it on scenario 2's `customer-statement` (`reordered=1`,
  `planned order=captured`).
- **The schema version word is a fast path, never the argument.** It
  "saves a re-parse and nothing else", and the relation lock is what
  keeps a stale parse from executing (`catalog.md:30-47`, CT1, CT2). A
  cache keyed on the word keeps the lock. The word does become the
  argument for the *kept* state's freshness up to the lock's grant, which
  CT1 does not cover by itself (A6). The precedent EU would rest on is
  EM's C4: a qualified name's namespace is read from the memo only while
  the memo is the instance word's (`catalog.md` CT3). §4's Q-c states the
  order that keeps the lock the argument from the grant on.
- **The statistics are versioned by one 64-bit generation**, which a
  compile reads with one load (`plan-stats.md:164`, `:186-188`). Under
  `join_order = planned` the order a compile chooses depends on it. Under
  `fixed` the captured map decides it (CX-S0).
- **A one-relation plan puts every one-relation `SELECT` through the plan
  table** while one is enabled. A governed statement compiles twice,
  unpinned and pinned (`known-gaps.md:3153-3161`).

## 2. The weights, applied `[operator]` `[design]`

`[operator]` "Performance weights on the four CRUD axes: read 45, update
25, insert 20, delete 10 ... figures that give a tendency or a direction
rather than something explicit" (`CLAUDE.md`, Working Rules, 2026-11-28).

`[design]` EU applies them as follows. They order the work and never set a
bar (EU-R7):

- **Per kind k ∈ {read, update, insert, delete}**, S0 measures the
  removable compile `r_k` (µs a call) and the server CPU `c_k` (µs a call)
  of each cut's shapes.
- **Each cut's weighted share** is `W = Σ_k w_k · r_k / c_k`, with
  `w = (0.45, 0.25, 0.20, 0.10)`. The shapes of a kind are pooled by their
  call counts in the scenario drivers' mixes (scenarios 0, 2 and 5 for the
  writes, 1, 3 and 4 for the reads).
- **Stages are ordered by W**, largest first. A cut whose proof
  obligation is smaller goes first only where two W are inside each
  other's floor.
- **The close reports W measured beside W estimated**, and every kind's
  share on its own, so a cut that helps reads and costs writes is visible
  as such.

`[design]` Estimate, before S0: reads carry most of W. The point read's
compile share is 36 % to 45 % and its weight is 45. A point `UPDATE` by
key and a point `DELETE` compile their `WHERE` through `CompileWhere`,
not `exec::Compile` (which takes a `parser::SelectStmt` only,
`include/kds/exec/step_compiler.hpp:98`), so they gain from P3 only if P3
covers that second target (A4, EU-Q3). They gain from P1 and P2 either
way. An `INSERT` has no chain (its `VALUES` are folded per row,
`parser-v2.md` I20), so insert (20) gains from P2 at most. Delete's share
rests on one shape, scenario 5's `DELETE FROM s5_new_orders WHERE
no_key = ?` (C1) (basis: §0.1; confidence: low, and the write kinds were
not measured).

## 3. Candidate cuts `[design]`

Smallest proof obligation first. None is admitted until G0.

| cut | what it removes | serves | proof obligation, in short |
|---|---|---|---|
| **P1 the written order compiled only where it is needed** | the second compile of a reordered block: the order in force is compiled first, and the written order only when that compile declines or a refusal must be the written order's | captured and administrator's orders that are not the written one; the two-variant plan | the statement's refusal (its code and its byte) is the written order's in every case it was before. A refusal the order in force raises and the written order would not must still fall back |
| **P2 resolution kept on the prepared statement** | name resolution of a kept parse's relations, columns and views, kept with the parse and revalidated by the schema version word | every prepared kind | equal to a fresh resolution under every interleaving of DDL across two cores (EM C4's harness, widened to columns and views). The word is the fast path and the `IS` the argument (CT1), so the borrow is still declared every execution |
| **P3 the compiled chain kept on the prepared statement** | `exec::Compile` and the plan's lookup, for a binding whose key matches, its literals rebound into the kept chain | a prepared `SELECT` (`exec::Compile`); a prepared `UPDATE` or `DELETE` only if `CompileWhere` is a second target (EU-Q3); never an `INSERT`, which has no chain | §4 entire: every input of a compile is in the key or is re-checked, and a rebound chain answers what a fresh one answers, for every corpus statement `[quiet-wrong]` |
| **P4 the chain shared across sessions or cores** | P3's compile for the second session to run a shape | every kind | P3's, plus memory ownership and cross-core lifetime. **Excluded** (§9) unless S0 shows a session's prepared statements repeat too little for P3 to pay |

P1 is not a cache. It is the cut `known-gaps.md:3127-3128` records as
not built and not free ("the written order's refusal is the
statement's"), and it covers recommendation 2 of CLA's report of
2026-11-29 (`raft-marks-2026-11-29.md` §4).

## 4. The proof owed before P3 is spiked `[quiet-wrong]`

S0 writes each item below with `path:line` at the opening commit. A gap
in any one of them stops P3 at G0.

- **Q-a Every input of `exec::Compile`** (and of `CompileWhere` where
  EU-Q3 (b) is taken), enumerated from its signature
  (`step_compiler.hpp:98`) and every global or session state it reads.
  The census covers:
  - **the `ReadView`**, under which the catalog is MVCC (CT1). The word
    alone is not a sufficient key: a `REPEATABLE READ` transaction whose
    view predates an `ALTER TABLE ... ADD COLUMN` compiles the old schema
    while the word already reads the new value, and a chain it filled
    would be reused after its `COMMIT` with the word unchanged (A2). The
    key carries the catalog state seen under the view, or the cache never
    fills from a view older than the word's last bump. *(Corrected at S0,
    §10: the example is false - the schema is read under no view - and the
    rule a cache needs is to fill and serve only with no minted view.)*;
  - **the `StatementContext`** (`include/kds/exec/functions.hpp:74-77`:
    `now_us`, `default_namespace`), which `LowerFunctionConjunct` copies
    into the chain (`src/exec/step_compiler.cpp:319`), so `NOW()` would
    answer with the first execution's clock (A1);
  - the catalog and the memo; the plan table (captured and administrator's) and
  the variant; the statistics generation; `join_order`;
  `join_build_max_rows`; the session's namespace; and every
  `PlanOptions` field. It also covers Cabin readiness (an unservable set,
  a set dropped by the controller), an index's `kIndexFlagBuilding`, the
  instance's priority level and anything else the ladder reads. Each input
  is either a key of the cache or re-checked at every execution.
- **Q-b What a literal decides at compile.** List the places a bound
  value becomes structure rather than argument:
  - a key or a bound folded into an arm;
  - an `IN` list's distinct count;
  - a range that is empty or inverted;
  - a NULL, which EA already treats as shape (`protocol.md:84`);
  - a variant rule's `ARG(k)`;
  - a value that selects a hashed key's home;
  - a `DATE()` fold;
  - `NOW()`, whose value is the statement's clock and not a bound value,
    so the chain re-binds it per execution or the statement is ineligible
    (A1).

  A literal on that list either joins the key, or it makes the binding
  ineligible.
- **Q-c What a rebound chain must re-run, and in what order.** The `IS`
  declarations (the borrow, which a `DROP TABLE` waits for), which today
  the compiler declares between name and schema (AT-R1, `PositionSink`,
  `step_compiler.hpp:60-64`). A skipped compile needs its own declaration
  path, and it **takes the `IS` before it reads the word or any kept
  state**, so no DDL can commit between the validity check and the
  borrow (A5). The statement epoch. The read view. Every run-time guard the ladder relies on: the lazy build's
  cap (`join-inner-build.md` §7), the location-hint verify (BD-R3 E3) and
  the stale-descent restart.
- **Q-d What invalidates.** The schema version word (CT2). The
  statistics generation where the order is searched. A `sys.plans` write
  (a capture, `CREATE`, `ALTER`, `DROP PLAN`). `SET JOIN_ORDER`. A Cabin's
  build or drop. An online index build's flag flip. `ALTER TABLE ... ADD`
  and `DROP COLUMN`. `RESET SESSION`. `USE`. Every invalidation is
  checked by a load the cache's lookup pays, and that load is priced
  in S1.
- **Q-e What a cached chain must not carry across executions**: its
  Waystone recording state, its build map, its cursors and portals, its
  `sys.statement_stats` attribution and its trace. A chain is code plus
  bound structure, never state.
- **Q-g Catalog-derived values baked into the chain.** A page id such as
  `IndexProbe::root_page_id`, copied off `TableAccess`
  (`include/kds/exec/step_chain.hpp:348-354`), is safe today because a
  chain lives one statement and a page is freed only once no statement
  that could have bound it still runs (`drop-table.md` DT1). A kept chain
  is outside that gate, and `parser-v2.md` §7 forbids holding a
  `TableAccess` across a catalog bump. Every such value is re-read at
  execution or proven covered by the word and the `IS` (A3). *(Corrected
  at S0, §10: the page id is read by nothing on the execute path; the VM
  re-binds by oid.)*
- **Q-f The text path and the unnamed statement are untouched** (EA-R4).
  A statement not prepared runs nothing it did not run before.

## 5. Rules

- **EU-R1** `[quiet-wrong]` A reused compile answers what a fresh compile
  answers: the same rows, the same refusal code and byte, the same
  `ANALYZE` text bar the counters, and the same Waystone, Cabin and plan
  side effects. No stage lands a cut without its equality harness green
  over `parser_golden_test`'s and `kept_parse_test`'s corpora, every
  `tests/*plan*` statement and the contract suites. The harness then
  becomes a test.
- **EU-R2** The borrow and the relation `IS` are declared at every
  execution, cached or not, and before the word or any kept state is read
  (Q-c; CT1: the lock is the argument where it reaches).
- **EU-R3** A variant is chosen per execution from that execution's
  bindings (CX-S6). A cache may key on the chosen variant. It never
  chooses one.
- **EU-R4** Re-measure the premise before building (`CLAUDE.md`). Every
  figure is taken in `build-release`, from the engine's own counters
  (`compile_us`, `cpu_us`) and spike counters around each part that are
  never committed, through `eqbench`. Each cell is an interleaved A/B with
  the server pinned to P-cores 0 to 7 (the host's hybrid CPU) and the
  harness on 16 to 23. Results go under `bench/v3.5.1/` by
  `bench/README.md`'s rules.
- **EU-R5** At most one kept chain per prepared statement, so the 64
  statements a session holds bound the memory (`protocol.md` §5). A chain
  is freed with its statement and at `RESET SESSION`.
- **EU-R6** No new configuration key without an off-switch no existing
  setting expresses (`CLAUDE.md`, Working Rules).
- **EU-R7** The weights order the work and never pass or fail it (§2).
  No cut is refused or admitted on W alone. G0's bar is EU-Q2's.
- **EU-R8** `CLAUDE.md`'s measurement time budget applies.

## 6. Gates

| gate | when | passes if | else |
|---|---|---|---|
| **G0 - admission** | S0 | the cut's proof obligation (§3, §4) holds as read at S0's commit, **and** its removable share reaches EU-Q2's bar on at least one kind | dropped, with the reason in §10 |
| **G1 - proof of concept** | S1 | the spike's equality harness passes with no difference, the suite runs green on the spike, and the measured saving (net of the cut's own lookup and invalidation loads) is resolved outside the A/B floor and reaches the bar | not implemented, and the figure goes in §10 |
| **G2 - implementation** | each S2 stage | the full suite and the contract suites are green, and the standard point cells (`bench/README.md`) sit inside their floor on every kind the cut does not serve | the stage does not land |

## 7. Items for the operator (EU-Q), CLA's proposals

| item | question | proposal |
|---|---|---|
| EU-Q0 | Is EU opened, and with what scope? | **(a)** S0, then S1 for every cut G0 admits, then one implementation stage per cut G1 passes, in W's order. (b) S0 alone |
| EU-Q1 | The line a share is read against: CX-Q37 (c), left to the operator at CX-S6 | **(a)** the server's own CPU a call (`cpu_us`), the bound CX-S6 named. (b) the Rust client's p50. **The operator's own mark**: it settles an item CX-S6 left open |
| EU-Q2 | The bar for G0 and G1 | **(a)** 5 % of the server's CPU a call on at least one kind's shape, net of the cut's own costs at G1: CX-Q10's figure, moved to EU-Q1's line |
| EU-Q3 | P3's scope | **(a)** prepared `SELECT`s only (`exec::Compile`), one chain each, per session (EU-R5). (b) also `CompileWhere` for a prepared `UPDATE` and `DELETE`, which adds update's and delete's weight and a second Q-a census. (c) also the unnamed statement's last text. `[quiet-wrong]` exposure grows with (b) and more with (c) |
| EU-Q4 | P4 | **(a)** excluded, revisited only if S0's repeat census shows a session's prepared statements run fewer than about 10 times on average in the scenario mixes |
| EU-Q5 | How the weights apply | **(a)** §2 as written: stage order by W, every kind's share reported, nothing passed or failed on W |
| EU-Q6 | P1 apart from the cache | **(a)** P1 may land as its own stage whatever P3's verdict. It is a known gap's remedy and is admitted by G0 like the others |
| EU-Q7 | The core counts | **(a)** S0 and the close at `cores = 1` and `cores = 4`, since CX-S6 found the per-call compile 1.5x to 1.8x dearer at two cores and did not explain it. That cause is S0's question (i) |
| EU-Q8 | Order with ES and EN | **(a)** independent. EU touches the compile, not the placer, the wake or the log. S0 may run beside them on a quiet host |
| EU-Q9 | (written at S0) The kept parse's `Materialize`, 4.4 % to 11.3 % of a call's server CPU by kind in s5 at one core (§10, EU-S0), is not among §3's cuts | **(a)** recorded, not cut in EU: it is the kept parse's own per-execution copy, which §9 keeps out of EU (no parse cached beyond EA's), and a cut there is EA's structure; a `known-gaps.md` entry names it with S0's figures for a later order. (b) admitted as P5 and taken through G0 and G1 here. **Reason for (a)**: P5's proof obligation is EA-R1's (`[quiet-wrong]`, a kept parse answers what its text answers), which S0 did not census, and EU's gates admit nothing whose obligation was not read |
| EU-Q10 | (written at S0) P3's first form. S0's census found a bound value becomes chain structure at 17 sites (§10), most of them in encoded bytes (index bounds, key-set items, Cabin text) with no hole identity, so a general rebind has no sound slot map | **(a) P3-K**: P3 only for a chain whose every step is a tuple key `kLookup` or `kProbe` with no key set, range, index, Cabin, build, sub-chain, function or boolean residual; each hole an integer bound to an `int64` column, found in the chain by its `?` byte (`AstValue::byte_offset`, EA-R3) in the step's key operand or its residual, and nowhere else; filled and served only with no minted view and no administrator's plan enabled (`AdminPlans::any()`); a one-relation block returns before either plan table (`step_compiler.cpp:3086-3089`, `:3226`), and for a join the descent skip (`step_compiler.cpp:3233-3238`) does, so such a chain reads neither plan table nor the statistics. A value outside the slot's class (negative, past 2^48 - 1 on a tuple key, not an integer) compiles fresh. **Tightened at S0's review**: every `kLookup` key literal must carry a byte (a hole's or the text's), since an embedded key's `lo == hi` lookup builds its key literal with byte 0 (`step_compiler.cpp:3851-3857`) and a rebind would descend by the stale id; a `kProbe` keyed `from_row` is refused; one hole may appear in several steps by equality propagation (`:948-951`), and every occurrence is a slot; the key also holds the session's default namespace (`USE` moves no word), `join_order`, `join_build_max_rows`, `sort_max_rows` and the schema word read after the borrow is declared. (b) a general rebind with a slot map for every site: no sound map exists today. **`[quiet-wrong]`** |
| EU-Q11 | (written at EU-S2c) A statement whose shape the cache declines four times in a row is skipped under that catalog state; four sentinel values (a tuple key at or below 0 compiles a walk) or a statistics-driven order would then hold a keepable statement off the cache until a DDL | (a) the count left alone when any bound value is outside a tuple key's class; **(b)** the skip lapses one execution in 64, which checks the shape again, and covers the statistics too. **Reason for (b)**: it bounds every cause of a stale skip, at under 0.01 µs a call amortized; (a) leaves a statistics-driven decline skipped |

### Marks

| item | mark | whose |
|---|---|---|
| EU-Q0 | **(a)** | CLA's proposal, adopted on the operator's standing go-ahead of 2026-11-29 (go-ahead-achieving-milestone; `raft-marks-2026-11-29.md` §5) |
| EU-Q1 | **(a)**: the server's own CPU a call | CLA's proposal, taken on the operator's renewed go-ahead *"both and no verify push"* of 2026-11-29, which answered the G0 stop CLA reported and named no option (`raft-marks-2026-11-29.md` §6) |
| EU-Q2 | **(a)**, its line EU-Q1's | as EU-Q0 |
| EU-Q3 | **(a)** `[quiet-wrong]`: its premise re-read at `9951721b6`, `exec::Compile` takes a `parser::SelectStmt` only (`include/kds/exec/step_compiler.hpp:98`) and holds | as EU-Q0 |
| EU-Q4 | **(a)** | as EU-Q0 |
| EU-Q5 | **(a)** | as EU-Q0 |
| EU-Q6 | **(a)** | as EU-Q0 |
| EU-Q7 | **(a)** | as EU-Q0 |
| EU-Q8 | **(a)** | as EU-Q0 |
| EU-Q9 | **(a)** | written at S0, CLA's proposal adopted on the standing go-ahead of 2026-11-29 (go-ahead-achieving-milestone) |
| EU-Q11 | **(b)** | written at S2c, CLA's proposal adopted on the standing go-ahead of 2026-11-29 (go-ahead-achieving-milestone) |
| EU-Q10 | **(a)** `[quiet-wrong]`: its premise re-read at S0 - the descent skip returns before the captured table and the statistics (`step_compiler.cpp:3233-3238`), the administrator's plan is asked before it only while `any()` (`:3172`), and the VM re-binds each step's table access by oid at every run (`step_vm.cpp:313`) | as EU-Q9 |

## 8. Stages

- **EU-S0 the census, the proof and the premise** (no engine code):
  - (i) every input of `exec::Compile` (Q-a) and every literal that
    becomes structure (Q-b), with `path:line`; why a compile at two cores
    costs more per call (EU-Q7);
  - (ii) the invalidation list (Q-d) and the re-run list (Q-c);
  - (iii) uncommitted spike counters around the dispatch, the
    materialisation, the fingerprint, the borrow, resolution, the plan
    lookup and variant, `exec::Compile`, and the second compile of a
    reordered block. They run over `eqbench` scenarios 0, 2 and 5 (point
    `UPDATE`, `INSERT`, `DELETE` and `SELECT` by key), 1, 3 and 4 (joins,
    ranges, the board) and a two-variant plan cell, at `cores = 1` and `4`. That
    gives each kind's `r_k` and `c_k` for every cut;
  - (iv) a repeat census by `(fetch_id, binding)` over the same runs, for
    EU-Q4;
  - (v) W for each cut. G0's verdicts follow.

  A `critics-developer` review reads the census and the proof.
- **EU-S1 the spikes**: one per admitted cut, each with its equality
  harness (EU-R1). The saving is measured net, as G1 requires.
- **EU-S2a.. implementation**: one cut a stage, in W's order (EU-Q5). Each
  stage's harness becomes a test. `parser-v2.md` I12 (P1), `protocol.md`
  §5 (P2, P3) and `known-gaps.md`'s two compile entries are revised in the
  stage that changes them.
- **EU-Sz the close**: an interleaved A/B over the milestone's whole code
  change, from the commit it opened from to the closing commit. It runs
  the S0 cells again plus scenario 5's mix and scenario 1's `join-conn-*`
  at `cores = 1` and `4`, with PostgreSQL 18.7 in the same window for the
  ratio. Each kind's share and W are reported measured against estimated.
  Results go to `bench/v3.5.1/results-eu-close-<describe>.md`.

## 9. What EU does not do

- It does not cache a parse beyond EA's kept parse, on which P2 and P3
  build. EM's C1 (one lex kept for the unnamed text statement) cost more
  than it saved at EM-S1, and C5 (a parse cache by identical literals) was
  dropped at G0 (`workorder-em-front-end-reuse-without-quiet-wrong.md`
  §8).
- It does not share a chain across sessions or cores (P4, EU-Q4).
- It does not change how a variant, a captured order or an administrator's
  plan is chosen. It only stops compiling the same choice again.
- It does not change the text path or the unnamed statement (Q-f, EA-R4).
- It does not remove the borrow or the relation `IS` from any execution
  (EU-R2).
- It does not touch the executor's per-row costs (the aggregation and
  heap-walk gaps of the same 2026-11-29 report). Those are not the
  compile.

## 10. Stage log (CLA, appended as stages land)

### Written 2026-11-29

As the header says; the `critics-developer` review's findings (A1 to A7,
C1 to C4, D1, D3) are applied in the same branch.

### Opened 2026-11-29

On the operator's standing go-ahead (`raft-marks-2026-11-29.md` §5), from
`9951721b6`; EU-Q1 taken on the operator's word of §6.

### EU-S0 - census, proof, premise; G0 (2026-11-29)

**Census** (i, ii), read-only at `fe3cc190f`, kept with the results at
`bench/v3.5.1/archive/eu-s0-premise-v3.5.1-128-gfe3cc190f/census.md`.
Two of §4's statements are corrected by it, and a third fact is added (§4 named the invalidations, not which of them move the word):

- **A2's example is false.** `InitTableAccess` takes no view
  (`src/catalog/catalog.cpp:2843`) and its column scan reads a null view
  (`:2787`); `ADD`/`DROP COLUMN` readers are not isolated (`alter.md:360`).
  The `ReadView` filters name resolution only (relations, namespaces,
  views), and a view is minted only while a DDL is open somewhere
  (`command_dispatcher.cpp:10362`). **The rule a cache needs is to fill and
  serve only with no minted view.**
- **Q-g does not bite today.** `IndexProbe::root_page_id` is written
  (`step_compiler.cpp:1362`) and read by nothing on the execute path: the
  VM re-binds every step's table access by oid at every run
  (`step_vm.cpp:313`), finds an index by oid and checks its width
  (`:1927-1940`), and walks where it is gone (`:1564-1565`). A chain holds
  no `TableAccess` pointer.
- **A `sys.plans` write moves no word** - nor does a statistics
  publication, `SET JOIN_ORDER`, `USE` or `RESET SESSION` (which clears
  every statement, `kwp_session.cpp:934-938`). Every catalog DDL does,
  `ADD`/`DROP COLUMN`, an index's building-to-ready flip and a Cabin's
  create or drop included (`catalog.cpp:2193`, `:2263`, `:4769`, `:3849`,
  `:3879`). A P3 over a shape a plan table can serve would need a plans
  version word, which does not exist.

Q-b found 17 sites where a bound value becomes structure (coercion
refusals; a negative tuple key turning a lookup into a scan; empty,
inverted and strict ranges; an `IN` list's NULL drop and dedupe; an index
declining a value that does not encode; an embedded key's `lo == hi`; the
hashed home; a predicate Cabin matched by text with the literal; `DATE()`'s
cover; a variant's `ARG(k)`; `NOW()`). `LIMIT` and `OFFSET` take an
integer literal only, never `?`. The borrow is declared at
`step_compiler.cpp:3042-3050`, after the name (`:3028`) and before the
schema (`:3051`). P1's written chain feeds the refusal, `written_sorted`,
both decline fallbacks, the descent skip and every `PlanSource`
(`:3121-3300`).

**Premise** (iii to v), `ck-tester` at `fe3cc190f`
(`v3.5.1-128-gfe3cc190f`), spike counters never committed:
`bench/v3.5.1/results-eu-s0-premise-v3.5.1-128-gfe3cc190f.md` (`60b26b324`).
Six scenarios at `cores = 1` and `4`, 16 cells, every check passed, 7
minutes of the 20-minute budget. On EU-Q1's line (a), server CPU a call:

| cut | removable, µs a call (s5, 1 core) | share | reaches EU-Q2's 5 % |
|---|---|---|---|
| P1 | 0.000 (select); 1.2 to 1.9 a counted call in s1 to s3 (3.9 to 4.0 in s5), 4 to 280 such calls a cell, a search's compiles included | 0.0 % by kind; at most 0.4 % on any kind | no, by kind (per shape: G0 below) |
| P2 | 0.074 (select); writes' resolution not counted (it is the dispatcher's, outside the counter) | 2.0 % at most, selects only | no, on selects |
| P3 `exec::Compile` (select) | 0.809 | 21.3 % (19.5 % less the spike's own 0.09 µs); pooled 15.0 % at 1 core, 14.6 % at 4 | **yes**, s5's point selects |
| P3 `CompileWhere` (update, delete) | 0.19, 0.19 | 3.2 %, 5.7 %; about 2 % and 4 % less the spike's cost | inside the instrument's error; not taken (EU-Q3 (a)) |
| `Materialize` | 0.17 to 0.66 | 4.4 % to 11.3 % | yes, but not a §3 cut (EU-Q9) |

W (EU §2, s5, 1 core): P1 0.0 %, P2 0.9 %, P3 (select) 9.6 %, P3 with
`CompileWhere` 11.0 %, `Materialize` 6.6 %; the pooled and driver-mix
figures and every cell are in the results file. The repeat census's median
calls a shape is 52 to 26,455 (EU-Q4: P4 stays excluded). The probe's
0.85 µs and CX-S6's 1.12 µs are reconciled to this tree: `exec::Compile`
of the point read is 0.66 µs net of the spike, `compile_us` 0.95 µs. At
`cores = 4` the compile a call is 0.97x to 1.17x the one-core figure:
CX-S6's 1.5x to 1.8x is not reproduced, and s5's 1.47x to 1.65x growth of
CPU a call is outside the compile.

**G0.**

| cut | obligation | bar | G0 |
|---|---|---|---|
| P1 | **does not hold as read** (decided after the review): the written chain feeds the descent skip (`step_compiler.cpp:3233-3238`), which runs before the captured table is asked and reads the bound values, and `written_sorted`, which every decline test reads (census); the administrator's path reuses it too (`:3186`). P1 as specified would have to derive both without the written compile, which no code does and S0 did not prove, and the refusal's order-independence is read, not tested | 0.4 % at most by kind. *(Corrected at review: the estimate first written here - every reordered shape walk-bound, 114 µs and up, so under 2 % of it - is contradicted by the archive's table I: s2's two reordered joins are walk-bound (188 and 295 µs), but s3's `FROM s3_loans JOIN s3_users ... WHERE s3_users.id = 156` books 4.00 µs of `compile_us` on 8.05 µs of CPU, 220 calls against 241 counted, and s1's `r JOIN m ... WHERE r.model_id = 1` 4.07 on 18.42. Estimate: P1 is about 16 % of s3's shape and 9 % of s1's (basis: the counts and the doubled `compile_us`; confidence medium; per-shape `r` unmeasured).)* | **dropped on its obligation**, whatever the per-shape reading of EU-Q2 gives (about 16 % of s3's shape would meet it); the figures go to `known-gaps.md`'s second-compile entry at the close, for an order that proves the descent skip and `written_sorted` from the order in force |
| P2 | holds (EM C4's precedent) | 2.0 % at most, on selects; writes not counted | **dropped** on selects; the writes' share unmeasured |
| P3 | holds for **P3-K** (EU-Q10 (a)) only; no sound slot map for the general form | 19.5 % to 21.3 % on s5's selects | **admitted, as P3-K** |
| P4 | - | EU-Q4: no scenario near 10 calls a shape | **excluded** |

The stage order (EU-Q5) is therefore P3-K alone. P1's and P2's figures
stand here for the record; `known-gaps.md`'s entry on the second compile
keeps its text, with S0's figure added at the close.

### EU-S1 - the P3-K spike; G1 (2026-11-29)

**The spike**, never merged: a `git archive` of `9ae4dd8c7` under
`~/bench-runs/eu-s1/src` with `include/kds/exec/key_chain_cache.hpp` and a
patch to the kept parse (each hole's byte recorded by the probe walk) and
to the dispatcher's compile site; both are archived with the results. Its
first build kept nothing: the residual check compared a column's
`type_val` against the type **oid** `kTypeInt64` (12), not the type
value `kTypeValInt64` (4), so every chain was ineligible and the first
equality runs compared the compile with itself. Found by a fill
diagnostic, fixed, and every equality run below is after the fix.

**Equality harness** (EU-R1), `~/bench-runs/eu-s1/harness.py`, 16
statements (key points, a two-hole key-and-column read, two joins by key,
an `int32` column, a scan, `OR`, `IN`, `ORDER BY ... LIMIT`, `COUNT`, a
range, a hashed key, a heap's `keyidentity`, a literal beside a hole, a
repeated hole, a hole on the left), values in and out of every slot's
class (negative, 0, past 2^48 - 1, `INT64_MAX`, a string), and a DDL or
session change every 25 executions from a second session (`ADD` and
`DROP COLUMN`, `CREATE` and `DROP INDEX`, `USE` across two namespaces
holding `t1`, `SET JOIN_ORDER`, `DROP` and re-`CREATE TABLE t2` with
another column order, writes):

- prepared (kept chain live) against the same statement's text on the
  unnamed statement, refusals by code: 4 seeds x 2,000 at `cores = 2`,
  **0 mismatches**;
- the same binary with the cache on against off, every frame and every
  refusal's text whole: 3 seeds x 1,500, **identical**.

**G1's saving**, `ck-tester`,
`bench/v3.5.1/results-eu-s1-p3k-v3.5.1-131-gee7ccc80f.md` (`fd24d57c2`):
27 cells, interleaved OLD / NEW / NEW with the cache off, every check
passed. Server CPU a point select falls **16.4 % at `cores = 1` and
14.5 % at `cores = 4`** (s5's six point shapes, 9.9 % to 19.1 % each,
every NEW run below every OLD run; OLD's floor 2.3 % and 0.7 %); s1's
point and join-by-key shapes 16.4 % and 21.7 %, resolved by range. The
point selects' `compile_us` falls 38.6 % and 39.9 %. UPDATE, INSERT and
DELETE do not move (inside their 0.5 % to 3.3 % spreads). The wrapper
alone (cache off) costs 0.04 to 0.06 µs of compile. Throughput and the
client's p50 are not resolved (no claim). Not measured: the hit rate, an
invalidation inside a cell.

**G1.** The equality harness passed with no difference and the saving is
outside the floor and above EU-Q2's 5 % on every point shape.
**The suite on the spike was not run**; G1's suite clause is taken by the
full suite on S2's implementation, which is the spike's logic in its
owning files (a recorded deviation, not a pass of the spike's suite).
**P3-K passes G1.**

### EU-S2a - P3-K built (2026-11-29)

`include/kds/exec/kept_chain.hpp`, `src/exec/kept_chain.cpp`; the kept
parse records each hole's byte and carries an opaque `kept_chain` slot
(`parser::KeptExtension`); the dispatcher's `SELECT` compile site serves
or keeps (`command_dispatcher.cpp`, "A named statement's key-descent chain
is kept and rebound"); `CommandDispatcher::kept_chains_served()`.
`protocol.md` §5 states the contract, `known-gaps.md` the second compile's
new figures and the materialisation (EU-Q9), `CLAUDE.md`'s wire row the
one line. Overhead not measured here; measured at the milestone's close.

**Found while building, against the spike**: the catalog's state is two
counters, not one. A catalog with no instance words wired (a one-dispatcher
fixture) moves only its own `catalog_version()` on a DDL
(`Catalog::BumpVersion`, `catalog.cpp:1115-1127`), so a key on the schema
word alone served `SELECT *` over the old columns after `ADD COLUMN` - the
first run of the new test caught it `[quiet-wrong]`. The key holds both
(`ReadCatalogState`); a session that moved cores meets another core's
version and compiles.

**Tests** (`tests/kwp_session_test.cpp`):
`AKeptChainAnswersAsItsTextAcrossValuesAndSchemaChanges` (four held
statements, 13 values in and out of class, after ten changes - `ADD` and
`DROP COLUMN`, `USE` across two namespaces, `DROP` and re-`CREATE TABLE`
in another column order, `SET JOIN_ORDER`, `CREATE INDEX` - every
execution's frames, bind's and execute's, against the text's, and the
served count above a quarter: 208 of 520 when written);
`AChainOutsideTheKeyDescentShapeIsNeverKept` (a list, a range, an `int32`
column, an embedded key, a scan: none served);
`AKeptChainRefusesAWrappedValueAsItsTextDoes` (the review's).

**Review** (`critics-developer`, on the uncommitted tree):
- **B1, fixed by the review `[quiet-wrong]`**: a `uint64` parameter above
  `INT64_MAX` is spelled as digits and wraps in `HoleValueOfLiteral`; a
  compile refuses it `OutOfRange` against an `int64` column, a kept chain
  compared the wrapped value and answered a row. `Fits` now refuses a
  wrapped literal (`parser::IntLiteralWrapped`), which then compiles and
  refuses as the text does; the third test above pins it.
- **Applied**: the recorder and the catalog-state reads only where the
  chain may be kept (every other `SELECT` declares straight into the
  borrow, as before); `Serve`'s `declared` out-parameter dropped (the
  binding is reset on every decline, empty where nothing was declared);
  `SlotsOf`'s value-count check dropped (`Bind` guarantees it).
- **Rejected**: replacing `KeptExtension` by `shared_ptr<const void>` -
  a named base keeps the cast to one documented type; cutting `Key`'s
  `join_order` and budget fields - nothing proves no compile of such a
  chain reads them, and they cost a compare.
- Checked and holding: DDL rollback moves the word at the scope's end;
  a session's own open DDL mints a view; equality propagation copies a
  hole's byte across identical descriptors only, every copy a slot; a
  served execution declares the compile's `Position` sequence, so the
  binding and `sys.statement_stats`' identity are the compile's;
  `NoteStatementCompiled` still runs, so a served call's `compile_us` is
  the serve's time.

### EU-S2b - the close's regression, removed (2026-11-29)

EU-Sz's first close (`bench/v3.5.1/results-eu-close-v3.5.1-135-g5945eb9d8.md`, removed from the tree by the second run under `bench/README.md` rule 1a and read with `git show d0fa57c19:<path>`,
`d0fa57c19`) found two read shapes slower on NEW outside every floor and
against a rebuild of the opening source: the 201-row range read +28 % to
+31 % and the 1,260-row scan +9 % to +13 % of server CPU, with no compile
change - the cost was the walk's, a shape the cache never serves. A probe
(`~/bench-runs/eu-close/rangeab.sh`) found it on the **unnamed text path
too** (42.4 to 46.5 µs a call), which runs none of P3-K's logic: the
sequence inlined in the `SELECT` compile lambda changed the enclosing
`SelectBody`'s code. **Remedy**: the whole serve / compile / keep sequence
moved out of line into `exec::kept_chain::CompileOrServe`
(`src/exec/kept_chain.cpp`, no LTO in the build), the dispatcher's site one
call; the probe then read the range at 40.6 and 38.5 µs against OLD's 43.0
and 39.8, and the point read's saving held. Review (`critics-developer`):
behaviour identical to the inline version; the four helpers made internal
(only `Key` and `CompileOrServe` exported); two header comments corrected.
Full suite 5475/5475 on this tree. Measured again at the close.

### EU-S2c - the declined shape's per-execution check, removed (2026-11-29)

EU-Sz's second run (`bench/v3.5.1/results-eu-close-v3.5.1-137-g310648297.md`,
`bcc48f387`) found the range regression gone - the 201-row range read
8.5 % to 12.1 % **below** both OLD and its rebuild - and one code cost
left: a shape the cache declines (a range, an `ORDER BY` read) paid the
recorder, the shape check and a slot reset at every execution, +0.4 µs of
compile (23 % to 29 %, 4.6 % of scenario 5's SELECTs). **Remedy**
(`src/exec/kept_chain.cpp`): `SlotsOf` says why it declined; a value out
of its slot's class is no decline and evicts no kept chain (before, it
did); four shape declines in a row under one catalog state mark the
statement, which then compiles as any statement does, one execution in
64 checking again (EU-Q11 (b)), a moved catalog lifting the mark. A
release probe (`~/bench-runs/eu-close/rangeab.sh`) read the declined named
range's compile at 3.42 and 3.32 µs against OLD's 3.75 and 4.13 and the
previous NEW's 4.27 and 3.78. Test `ADeclinedShapeIsSkippedUntilTheCatalogMoves`.
Review (`critics-developer`): no correctness issue (a value decline keeps
only a chain its own compile validated; a marker is never served or
declares); one comment corrected; the no-op slot reset in the skip block
dropped; the sentinel case raised and settled as EU-Q11. Full suite
5476/5476.

**Not measured again at the close**: the milestone's measurement budget
(about an hour, `CLAUDE.md`) was spent by the two close runs (about 50 and
35 minutes); S2c's effect is the probe's above, and the close's figures
are `310648297`'s.

### EU-Sz - the close (2026-11-29)

Two runs by `ck-tester`, OLD the opening commit's engine (`9951721b6`,
equal in `src/`, `include/` and CMake to `4ca8ec4ea`'s binary), a rebuild
of that source as the build control (OLDR), NEW the closing build:

1. at `5945eb9d8` (`d0fa57c19`'s file, now in git only): the point
   selects -16 % to -17 % at one core, but the 201-row range read +28 %
   to +31 % and a 1,260-row scan +9 % to +13 % against OLD and OLDR - a
   stop; the cause and its remedy are S2b;
2. at `310648297` (`v3.5.1-137-g310648297`,
   `bench/v3.5.1/results-eu-close-v3.5.1-137-g310648297.md`, `bcc48f387`),
   60 cells, every check passed: point selects -13.1 % / -9.6 % against
   OLD and -14.3 % / -12.2 % against OLDR, `compile_us` 1.16 to 0.72 µs;
   s1's point and join-by-key reads -10 % to -26 %; the range read -8.6 %
   to -12.1 %; W +1.2 % / +0.1 % against OLD and +3.3 % / +2.9 % against
   OLDR (estimated 9.6 %). **Left, read against the build floor** (two
   builds of one source differ by up to 9 % on writes, results §8): the
   1,260-row scan +3.3 % / +3.9 % at `cores = 4` only (inside its floor at
   one core, its client p50 unmoved), scenario 5's `UPDATE` +2.6 % against
   OLDR at one core (inside the floor at four), s4's scans +2 % to +4.5 %;
   the declined shapes' +0.4 µs of compile, which S2c removed. Throughput
   and most client p50s are not resolved (no claim).

**The close is narrow**: S2c's change is not in the close's runs (the
budget was spent, §10's S2c entry), and the residuals above are named,
not cleared. The full suite read 5476/5476 at `5365e4d0c`.
