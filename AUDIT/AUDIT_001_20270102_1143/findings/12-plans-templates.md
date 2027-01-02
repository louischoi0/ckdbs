# 12-plans-templates

Read at `08b0c1efe` (`v3.7.12`), worktree `audit-whole-engine`. Every claim is `[source-read]` unless tagged otherwise. Nothing was built or run; no scenario below was executed.

## Coverage

Read in full: every range of `slices/12-plans-templates.txt` (14 headers and 13 sources under `include/kds/exec/` and `src/exec/`), `docs/spec/plan-stats.md`, `docs/spec/template.md`.
`docs/spec/parser-v2.md`: lines 180-262 (I11a to the rewrite inventory) only; the rest by grep.
Outside the slice, in part, to refute or confirm: `src/parser/lexer.cpp`, `src/parser/fingerprint.cpp`, `src/parser/kept_parse.cpp` 300-462, `src/parser/parser.cpp` 3335-3500, `src/exec/step_compiler.cpp` 4300-5010, `src/stats/plan_stats.cpp` 180-320 and 560-620, `src/server/command_dispatcher.cpp` 4545-5090, 5270-5480 and 16015-16410, `src/server/sys_views.cpp` 1228-1300. Gap entries and earlier audits by grep.

## Findings

### 12-1. A plan's `WHEN ARG(k)` reads another value than the one it was written for, when the statement computes a distance in its select list
Lens: quiet-wrong (the wrong variant, not wrong rows)
Severity: medium
Confidence: high (every link read in code; not executed)
Where: `src/parser/parser.cpp:3358-3371` (a select-list distance takes a constant), `src/parser/fingerprint.cpp:376-421` (the select list is left out of `fetch_id`), `src/parser/lexer.cpp:92-108`, `:129`, `:340-349` and `src/parser/kept_parse.cpp:331`, `:387-407` (every literal is an argument, the select list's included), `src/exec/step_compiler.cpp:4389-4403` and `:4578-4581` (the plan is found by `fetch_id`, the variant chosen by the arguments); the premise that no longer holds: `include/kds/parser/fingerprint.hpp:146`
Scenario: an administrator runs `CREATE PLAN p FOR SELECT d.id FROM docs AS d JOIN tags AS t ON t.doc = d.id WHERE d.tenant = 5 AND t.kind = 3 VARIANT big WHEN ARG(1) = 5 ORDER (t, d) VARIANT rest ELSE ORDER (d, t)`. The application also sends `SELECT d.id, l2_distance(d.v, '[0.1, 0.2]') FROM ...` with the same `FROM` and `WHERE`. Both have one `fetch_id`, so `p` governs both. In the second, `ARG(1)` is the vector's text, `ARG(2)` the tenant and `ARG(3)` the kind. `ARG(1) = 5` never holds and tenant 5 runs `rest`. A rule on `ARG(2)` meant for `kind` tests the tenant instead and can pick the wrong variant for any tenant. The reply carries no error, `plan_declined` does not move, and `ANALYZE` names the variant as the plan's own. Made from the distance form, the plan misreads the plain form the same way; a rule of `ADVISE PLAN` (`WHEN ARG(k) = <value>`, `plan-stats.md` §12) has the same exposure.
Checked: rows are the same under every variant, since an order and a pin never change a result. The Waystone key `(fetch_id, arg_hash)` only misses more often: `arg_hash` holds the vector too. The one-relation distance statement reaches the same probe. No gate on `SelectStmt::distances` stands before the plan table: the gates found refuse it over a `sys` view (`command_dispatcher.cpp:15446`), leave it out of view absorption (`:18186`) and choose the query layer after a refused compile (`:16389`). `manual/sql/sql.md:2150` says `ARG(k)` counts every literal as written, so the count follows the manual and the shape key does not. Not found in `known-gaps.md`, `bugs/`, `docs/pending/` or the specs.
Proposal: leave the leading `SELECT`'s list out of the arguments, using the window `fetch_id` already uses, and correct `fingerprint.hpp:146` and the manual's sentence. Both collectors share `AppendArgument`, but the window is the accumulator's, so the lexer has to ask it. Trade-off: `ARG(k)` moves by one or more for a plan already made from a distance statement; its stored `args=` count does not tell it apart, so such rows need naming in the release note. Folding the list into `fetch_id` instead would bump `kFingerprintVersion` and retire every stored plan.

### 12-2. Under the default `join_order = fixed`, a join first run on empty or nearly empty tables is captured for good, and nothing later says so
Lens: risk
Severity: medium
Confidence: high on the mechanism, medium on how often it costs
Where: `src/exec/step_compiler.cpp:4740-4760` (`every_prior`), `:4880-4915` (the capture); `src/stats/plan_stats.cpp:184-187` and `:239-246` (a one-leaf tree answers its live slots, band 0 for none), `:617` (an empty relation publishes the prior 1)
Scenario: a service is deployed, its migrations run, and a smoke test issues each join before data is loaded. Within the steward's next steps every relation has a prior, of 1 row. The next compile of the shape finds `every_prior` true, prices orders that differ by almost nothing, keeps the written order (no order beats it by the margin) and captures it. The capture goes to `sys.plans` and outlives restarts. After the load, one relation holds 10 million rows and the shape still runs the order chosen at 1 row against 1 row. `join_order = fixed` is then `written` for every shape the smoke test touched.
Checked: one capture a shape, never re-examined, is the operator's decision (CX-R7, CX-Q13), and PS38 and KG-277 record that the first binding's facts stay in force. Neither they nor the manual (`manual/sql/sql.md:1918-1933`, `manual/server/server.md:203`) names the empty-table case. CX's work order plans to measure a capture from an empty *snapshot*, which CX-Q19 as built never makes; an empty *table* has a snapshot and does capture. `SHOW PLANS` shows no size at capture. The exits are `DROP PLAN` one plan at a time, or dropping a table.
Proposal: (a) keep each relation's band at capture in the `sys.plans` row's head and show in `sys.plans` the plans whose relation has since moved by some number of bands; no plan moves on its own, so CX-R7 stands. (b) Or defer a capture while every relation's prior is below a floor, such as one leaf of rows. Trade-off: (a) adds a field to the row head; (b) leaves joins over truly small tables uncaptured, searched at each compile (KG-300's cost). Which one is the operator's decision. Until then, one sentence in the manual: drop the captured plans after the first load.

### 12-3. Every `CALL` takes an exclusive latch and writes at least three cache lines that all cores share, to read a definition that has not changed
Lens: scaling
Severity: medium
Confidence: high on the shared writes, low on their weight (not measured)
Where: `include/kds/exec/template_table.hpp:143-158` (`Find`: latch, `hits_`, the returned `shared_ptr`), `:215-218` (`Partition` with no alignment), `:231-233` (`hits_` beside the partitions); `src/server/command_dispatcher.cpp:5304-5306` (asked at each call's head), `:5040` (each statement's bind copies a `shared_ptr` to that statement's shared parse)
Scenario: a payment service runs one hot template from every core. Each call builds a folded `std::string`, locks the same partition mutex, increments one instance-wide `hits_`, and increments the control block of one `KeptTemplate`, decremented at the call's end. Each statement bound from its kept parse adds an increment and a decrement on that parse's control block. All of these lines move between cores at every call, so the cost a call grows with the core count, on the path `template.md` §6 built to be cheap. With one hot template the 16 partitions spread nothing. With several, two partitions can share a line.
Checked: the statement's compiled forms are already a slot a core (`kept_parse.hpp:178`), so the definition itself is the shared part. KG-483 and KG-490 record the compiles, not this. The same pattern in `CapturedPlans::Find` is KG-280 and was not carried in `docs/pending/v3-4-and-architecture-audit.md:1785`. `hits()` and `fills()` are read by `tests/` alone (`template_test.cpp`, `template_crash_test.cpp:352`), so the hot path pays for a figure no view shows.
Proposal: a small cache a dispatcher, name to `shared_ptr<const KeptTemplate>`, served while its `schema_word` equals the word just read, which is the test `Find` makes; the instance's table answers a miss. The call then holds a plain pointer, kept alive by the dispatcher's entry, with a replaced entry freed only once no call of that core runs over it. Count hits a core, or drop the counter. Trade-off: a definition can outlive its `DROP TEMPLATE` in each core's cache until that name is asked again or evicted, which is memory and not staleness. Measure first: an interleaved A/B of a one-statement template at 1 core and at 8.

### 12-4. Each dispatcher allocates and zeroes the whole `planned` order memo, which the default `join_order` never reads
Lens: dead
Severity: low
Confidence: high
Where: `include/kds/exec/plan_memo.hpp:49-50`, `:71`; `include/kds/server/command_dispatcher.hpp:4120`; `src/server/command_dispatcher.cpp:16323` (handed to the compile only under `kPlanned`)
Scenario: 1,024 entries of 112 bytes by the field sizes (arithmetic, not compiler output), about 112 KiB a core, are allocated and zeroed at construction. Under `fixed` and `written` no compile touches them. The memo also serves no block of more than four relations and no statement whose literals vary (`plan-stats.md` PS6), so under `planned` it helps only a statement repeated with the same literals.
Checked: it is live code under `SET JOIN_ORDER planned`, so it is not dead. Nothing reads `plan_memo_` but that path and `SHOW META` (`command_dispatcher.cpp:3028`).
Proposal: allocate the table at the first `Store`. Removing the memo is a separate question for the operator: it would remove two files and a key whose completeness has to be kept right, and `planned` would then search a repeated statement each time, as it does now for one whose literals vary. Trade-off of the lazy form: one branch in `Find`.

### 12-5. `ALTER TEMPLATE ... REPLAN STATEMENT n PLAN (...)` refuses a clause that holds a `--` comment, naming a syntax error the statement does not have
Lens: risk
Severity: low
Confidence: high (not executed)
Where: `src/exec/template_catalog.cpp:253-259` (`OneLine`), `:1130-1148` (the clause is parsed, then stored through it)
Scenario: a clause written over several lines with a comment inside, `PLAN (ORDER (a, b) -- small one first`, then on the next line `ACCESS b SCAN)`. `ParsePlanClause` reads it. `OneLine` then turns the newline into a space, so the comment runs to the end of the text and takes the closing `)` with it. The proof compile refuses an unclosed clause at a byte of valid text.
Checked: the closing `)` always follows the comment, so the spliced clause is always unclosed and always refused; no wrong plan is stored. The comment in the code covers a comment *after* the clause, not one inside it. A clause the engine derives holds none.
Proposal: rebuild the stored clause from its tokens, one space between two, or refuse a comment inside the clause by name. Trade-off: with the first, `sys.templates` shows the clause in normalized spacing.

## Recorded and still open

- KG-280: a compile of a captured shape can wait for the captured table's latch; `served_` beside it is one atomic for the instance (`captured_plans.hpp:187`, `:208`).
- KG-281 (a capture lost at a crash), KG-282 (no state on a captured plan), KG-283 (an administrator's plan is checked once), KG-284 (a declined variant marks nothing), KG-285 (plan DDL does not queue), KG-286 (`ALTER PLAN` leaves its old text in the var-heap).
- KG-287 and KG-292: while a plan is enabled, a top-level join's compile, and a one-relation one while a one-relation plan is, takes the plan table's latch; a multi-variant write is lexed twice.
- KG-288: a block run in another order than its written one compiles twice (`step_compiler.cpp:4381`, `:4702`).
- KG-294 and KG-295: pins are by name, and a renamed plan reads `invalid` only where the rename is read off its row.
- KG-300: a shape with no prior for a relation, or first compiled while a DDL is open, is searched at every compile. The entry says up to 24 compiles; that is the bound to four relations. Above it the greedy search makes n(n+1)/2 + 1 after the written one, 137 at 16 relations (`step_compiler.cpp:4840-4865`), with no yield. Under `planned` a block of more than four relations pays that at every run, since the memo holds four at most.
- KG-302: a capture made by a compile the statement then discards; no row changes.
- KG-297, KG-298, KG-299, KG-483, KG-484, KG-485, KG-490, KG-491, KG-497, KG-526 and KG-548 were met and not re-verified one by one.
- H23: `ReplaceAdminPlan` can answer an error for a change that is in force (`plan_catalog.cpp:962-968`).
- Near H99: `parser-v2.md` I12 says both `enabled` and `invalid` of a renamed plan.

## Checked and sound

- Dead lens: no function of this slice is on the linker's list. Test-only members found: `TemplateTable::Holds`, `hits`, `fills` (12-3). `PlanAdvices`, the lever log and the holder's plans each have a live view or statement; removing one removes a documented feature.
- A template after DDL: a bound relation's drop and renames are RESTRICTed, a pinned or proof index's drop too, and the schema word is read before the row (`command_dispatcher.cpp:5304`) and moved after its write, so a stale definition is not served.
- Registration holds every bound relation's `IS` from its compile to the row's install, and asks for gone relations under that hold.
- The captured and administrator's key holds oids in written order: a drop and re-create, or a swap of two tables' names, misses.
- Cost arithmetic: rows are doubles clamped at 1, `LIMIT + OFFSET` is summed as a double, `BandOf` answers 0 at or below 1, and the posterior mask fits its 16 entries.
- `AverageWindow`'s sort meets no NaN: `AdmitFloat64` is the one door and refuses it (`type_literals.cpp:642`).
- `STATISTICS` export and import round-trip a `bool`: `FormatValue` writes the integer `ReadValue` reads.
- `sys.plans`' `by=`: `--add-user` admits no space or newline in a user's name, and the users file splits at the first space.
- `ARG(k)` and `NULL`: `NULL` is no argument, but it is shape, so it cannot shift the count within one shape.
- `ApplyTemplatePlans`' byte maps and hole shifts, `ColumnGather`'s page release on every path, and `CapturedPlans`' queue against `ForgetRelation`.
