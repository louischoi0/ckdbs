# Work order FP - extension: an interface a user builds against, one function catalog under it, and packages of SQL

Status: **CLOSED NARROW 2026-11-30** in workflow mode (§10's close entry):
S0 to S4 and S6 landed, **S5 not built - it waits for FQ-S1**. Opened
2026-11-30 on `wf-fp` from `92c3b296d`
(`v3.5.3-21-g92c3b296d`, `origin/dev`), every FP-Q item marked under auto gate (§5,
§5a). Was: **WRITTEN 2026-11-30, not opened** (`instructions/v3.5.0/raft-marks-2026-11-30.md` §13),
on the operator's word (§0). Written by CLA in a Claude Code session on
`worktree-fp-contrib-extension-interface` from `619d9f90a`
(`v3.5.3-5-g619d9f90a`), documents only. **Nothing was built, run or
measured.** **No item of §5 is marked**: each carries CLA's proposal, and
FP-S0 waits for the operator's word. **Renamed 2026-11-30 on the operator's
word** (`instructions/v3.5.0/raft-marks-2026-11-30.md` §15): the feature is the **extension**;
contrib stays the concept (§0.2). FP is the order after FO
(`workorder-fo-plan-clause-templated-transaction.md`) and rests on it in
one place only: FP-S5's packages hold FQ-S1's templates.

Tags: `[operator]` the operator's word; `[source-read]` read by CLA in the
tree at `619d9f90a`, with `path:line`; `[design]` CLA's, unbuilt;
`[quiet-wrong]` where a wrong choice turns a correct answer into a wrong one
with no error. Nothing is `[measured]`.

Related: `instructions/v3.0.0/ar1-architecture-revision-cabin-function.md`
§2, §3 and `instructions/v3.0.0/workorder-ap-function-catalog-fetch-id.md` (the function
catalog and purity), `instructions/v3.3.0/workorder-aq-expression-cabins.md`
(a function as a Cabin's key), `instructions/v3.0.0/workorder-bj-expression-update.md`
(the value expressions' functions), `docs/spec/types.md` §3.2a, §3.2b,
`docs/spec/cabin.md`, `docs/conceptnotes/cn1-agent-operable-optimization-surface.md`,
`CLAUDE.md` ("What This Project Is", Hard Invariants).

---

## 0. What FP is

`[operator]` (2026-11-30, given in Korean, rendered here): *"And write the
milestone that follows. It would be good if it now also included an
extension integration interface, through which a user can contribute and
extend the features."*

`[design]` Restated: **a way for someone outside the engine's own work to
add a feature, build it against a stated interface, and have the engine
run it under the engine's rules.** FP has three parts.

1. **One function catalog** (FP-S1). The engine has two today (§1.1), and
   an extension point with two homes is two interfaces.
2. **The native extension interface** (FP-S2 to FP-S4). An extension module
   is C++ under `contrib/<name>/`, built against one header, linked into
   the binary, and inactive until an administrator creates it. What it may
   add is a closed list (§3.2); what it may never touch is §2's FP-R2.
3. **Packages of SQL** (FP-S5). An extension may carry statements - views,
   templates, plans, assertions, transitions - installed and removed as
   one unit. A package needs no native code at all.

`CLAUDE.md`'s scope rule stands: *"do not add general-purpose DBMS features
unasked."* FP is asked for. It widens **who may add** a function or a
package; it does not widen what the engine is, and FP-R2 is how.

### 0.1 Not in FP

- An extension that adds a type, a page kind, a log record, an access arm,
  a lock mode, a statement verb or a wire frame. Each is a persisted or
  proved format (Hard Invariants 1 to 14; `wal/record.hpp`'s frozen
  `RecordType`; `wire/kwp.hpp`'s append-only registry).
- Loading code into a running server (FP-Q2).
- A model, a script interpreter or a procedural language in the engine
  (FO-R5, CN-11 §7).
- Triggers, hooks on another statement's write, background workers.
- A version, a tag or a push.

### 0.2 Names

`[operator]` (2026-11-30, given in Korean, rendered here): *"Keep the
concept of contrib as it is, but change only the name of the feature that
lets an extension be connected to extension."*

- **The feature is the extension**: the extension interface
  (`kds/ext/extension.hpp`), an extension module, `CREATE EXTENSION`,
  `sys.extensions`, the build's `KDS_EXTENSIONS`, `manual/extension/`. No
  statement, setting, view or manual chapter is named contrib.
- **Contrib is the concept and nothing else**: that a user contributes an
  extension, and `contrib/`, the tree where contributed extensions live -
  CLA's reading of "keep the concept"; FP-Q7 is where the operator may
  place them elsewhere.

### 0.3 Who supplies an extension

`[operator]` (2026-11-30, given in Korean, rendered here): *"And because
the code is published but is not open source, only trusted suppliers will
add extensions."*

- **An extension comes from a supplier the operator trusts, and from no
  one else** (FP-R10). The interface is published with the code and is not
  an open invitation: "a user contributes" in §0's word reads, from here
  on, "a trusted supplier supplies".
- **FP writes no licence and no terms.** Who is a trusted supplier, and
  under what agreement, is the operator's; FP records only where the
  engine and the build show it (FP-Q7).

## 1. The tree as read at `619d9f90a`

### 1.1 Two function catalogs

- `[source-read]` `include/kds/exec/functions.hpp:11-18`, `:98-124`. **The
  function catalog**: `FunctionEntry` - name, arity (at most
  `kMaxFunctionArgs` = 4, `:96`), `Purity`, one argument type for every
  argument, a result type, `evaluate`, and an optional `cover`. *"Every
  scalar function the grammar admits is an entry here, and no function
  exists without one."* Two entries ship: `DATE(timestamp)` (`kImmutable`)
  and `NOW()` (`kStable`) (`:22-23`).
- `[source-read]` `functions.hpp:35-43`. **An entry that declares nothing
  is `kVolatileRow`**, by the struct's own initializer, ratified as AR1 D2
  and marked `[quiet-wrong]`.
- `[source-read]` `include/kds/exec/set_expr.hpp:67-76`. **A second
  catalog**: `enum class SetFunction` - `ABS`, `SIGN`, `CEIL`, `FLOOR`,
  `ROUND`, `TRUNC`, `UPPER`, `LOWER`, `LENGTH`, `SUBSTRING`, `TRIM`,
  `LTRIM`, `RTRIM`, `POSITION`, `REPLACE`, `LPAD`, `RPAD`, `CONCAT`, `NOW`,
  `CURRENT_DATE`, `DATE` - for value expressions, with the note *"No
  purity is declared in `functions.hpp`'s catalog"* for them.
- `[source-read]` `src/exec/step_compiler.cpp:278-279`. The compiler asks
  the first (`FindFunction`), then the second (`IsScalarFunctionName`), to
  word its refusal: a function may be known to one and not the other.
  `FindFunction`'s other callers: `src/exec/cabin_expr.cpp:174`, `:336`,
  `src/exec/query_layer.cpp:306-307`,
  `src/server/command_dispatcher.cpp:17393`.

**So**: `UPPER(x)` is a function in a `SET` value and not a function in a
`WHERE` comparison; `DATE` and `NOW` live in both. A contributed function
would have to be written twice, or be usable in half the grammar.

### 1.2 What a function already reaches

- `[source-read]` `functions.hpp:24-31`, `:117-123`. A catalog function is
  a `WHERE` residual, never a key, bound, index, join or build reader -
  **except through a Cabin**: an expression Cabin's probe serves `f(x) = v`
  and its `cover` serves a range of `x`. A Cabin is authoritative for the
  values it observed (`cabin.md` C1).
- `[source-read]` `functions.hpp:52-59`. A statement's determinism class is
  the most volatile purity among its predicates' functions, and decides
  whether a Waystone trail may be recorded.
- **So a function's declared purity is load-bearing twice**: a function
  declared `kImmutable` that is not makes a Cabin serve rows its predicate
  no longer selects - a wrong answer with no error.

### 1.3 Registration today

- `[source-read]` `functions.hpp:130-140`. The catalog *"is compiled into
  the binary"*; the one way to add an entry at run time is
  `ScopedTestFunction`, **tests only**, with the warning that nothing may
  hold one across a statement another thread runs.
- `[source-read]` `include/kds/catalog/sys_object_registry.hpp:8-14`. The
  registry of well-known sys objects (namespaces, scalar types) is
  *"registered at bootstrap and never afterwards"*.
- `[source-read]` `CMakeLists.txt:47`, `:263`. One library, `kds`, and one
  server executable; the options are build facts (`KDS_WITH_TLS`,
  `KDS_BUILD_SIM`, ...). No tree named `contrib/` exists, and no source or
  spec file names a plugin, `dlopen` or an extension interface (a search
  of `src`, `include`, `docs` and the CMake files at this commit).

### 1.4 What is persisted that names a function

`[source-read]` `include/kds/catalog/rows.hpp:941`: an expression Cabin's
inputs are named by its `sys.cabin_exprs` text. A view's body (`sys.views`),
a stored plan's statement (`sys.plans`) and, after FQ-S1, a template's
source hold statement text too. **A function named in any of them must
mean the same thing after a restart**, or the object must say it does not.

## 2. Rules

- **FP-R1 - an instance with no extension created behaves as it does
  today, and pays nothing** `[design]`. Lookup stays one catalog probe at
  compile; no per-row path gains a branch. The close measures it (§7).
- **FP-R2 - the engine's proofs are not extension points** `[design]`. An
  extension holds no page, pin, latch or lock; appends no log record;
  reads or writes no tuple, catalog row or file; starts no thread; and
  sees no session, transaction or other statement. It is handed values and
  returns a value. Everything in §0.1's first bullet follows from this.
- **FP-R3 - purity is declared, and the default is the conservative end**
  `[quiet-wrong]`. AR1 D2 carried: an entry that declares nothing is
  `kVolatileRow`. **A contributed function's `kImmutable` is a claim the
  engine cannot check**; where that claim would make a structure
  authoritative (a Cabin's key, §1.2) it is honoured only as FP-Q4 marks.
- **FP-R4 - an extension function is reactor code** `[design]`. No
  exception leaves it (`sched.md` §3: an escaped exception stops the
  process), it blocks on nothing, it reads no clock and no random source
  but `StatementContext`, and its work is bounded by its arguments' size.
  A NULL argument yields NULL before it is called, as today.
- **FP-R5 - a name says where it came from** `[design]`. A contributed
  function is always written qualified, `<extension>.<function>(...)`. No
  unqualified name is ever given to an extension, so no built-in added
  later can collide with one, and a reader of a statement sees what is not
  the engine's own (FP-Q3).
- **FP-R6 - present in the binary is not active** `[design]`. A linked
  module adds nothing to any statement until `CREATE EXTENSION <name>`, an
  admin statement, transactional and logged, records it in
  `sys.extensions` with its version and its interface version. `DROP
  EXTENSION` is RESTRICTed by every stored object that names it.
- **FP-R7 - a stored object never silently changes meaning** `[quiet-wrong]`.
  At a mount, an extension recorded in `sys.extensions` and missing from
  the binary, or present at another interface version, is `unavailable`:
  every statement naming it is refused by name, a view, plan or template
  naming it reads `invalid`, and **a Cabin keyed by one of its functions is
  not served and refuses its relation's writes** as an unenforceable
  assertion does (`assertion.md` §7), until the module is back or the
  Cabin is dropped. Nothing is evaluated by a different function of the
  same name.
- **FP-R8 - an extension runs where the engine is tested** `[design]`. An
  extension module is linked into `kds`, so the simulation harness, the
  sanitizer builds and the fuzz targets run it. A module arrives with
  cells in the extension contract suite (FP-S6) or it is not built by
  default.
- **FP-R10 - trusted suppliers only** `[operator]` (§0.3). A module is in
  a build because the operator admitted its supplier; the engine takes
  code from nowhere else. Trust is established **where the binary is
  built** - the modules `KDS_EXTENSIONS` names, each declaring its supplier
  - and shown where it runs (`sys.extensions.supplier`, `kds_server
  --version`). No statement, file or connection adds native code to a
  running server. **Trust in a supplier is not a proof of its code**:
  FP-R3, FP-R4 and FP-R8 bind a trusted supplier's module as they would
  anyone's.
- **FP-R9 - one catalog** `[design]`. After FP-S1 every scalar function,
  built in or contributed, in a `WHERE`, a `SET` value, a query-layer
  expression or a Cabin's key, is one `FunctionEntry` found by one lookup.

## 3. The interface (FP-S2) - `[design]`

### 3.1 The shape

```
contrib/
  README.md                 the contract: FP-R2 to FP-R8, FP-R10, and what a supplier delivers
  <name>/
    extension.cpp           the module: one registration, its entries
    install.sql             optional: the package's statements (FP-S5)
    tests/                  its cells for the extension contract suite
    CMakeLists.txt
include/kds/ext/extension.hpp   the one header a module includes
```

```cpp
// include/kds/ext/extension.hpp - a sketch, not a signature of record.
namespace kds::ext {
inline constexpr std::uint32_t kInterfaceVersion = 1;

struct Function {
    std::string_view name;                 // unqualified; the engine qualifies it
    Purity purity = Purity::kVolatileRow;  // FP-R3
    std::span<const TypeVal> arg_types;    // one per argument (widened in FP-S1)
    TypeVal result_type;
    Value (*evaluate)(std::span<const Value* const> args, const StatementContext&);
    void (*cover)(std::int64_t low, std::int64_t high,
                  std::int64_t& first, std::int64_t& last) = nullptr;
};

struct Extension {
    std::string_view name, version;
    std::uint32_t interface_version = kInterfaceVersion;
    std::span<const Function> functions;
    std::string_view install_sql;          // FP-S5; empty for none
};
}  // namespace kds::ext

KDS_EXTENSION(my_ext) { return kds::ext::Extension{ ... }; }
```

- **Linked, not loaded.** `-DKDS_EXTENSIONS="a;b"` names the modules a build
  links; `kds_server --version` lists them with their versions. The set is
  a build fact, as `KDS_WITH_TLS` is.
- **`Value` is the engine's own value type behind a stable alias**
  (`parser::AstValue` today, `functions.hpp:114`); whether the alias is
  enough or a narrower struct is owed is FP-S0's.

### 3.2 What an extension may add - a closed list

| point | what it is | where it is reached | stage |
|---|---|---|---|
| E1 scalar function | `ext.f(args)` as a value | a `WHERE` residual, a `SET` value, a query-layer expression, a template's `CHECK` (FQ-S4) | FP-S2 |
| E2 Cabin key function | an `kImmutable` E1, with or without `cover` | `CREATE CABIN ... ON t (ext.f(col))` | FP-S4, by FP-Q4 |
| E3 package | statements installed with the extension | `CREATE EXTENSION` | FP-S5 |
| E4 aggregate | a fold with an initial state, a step and a result | `GROUP BY` | FP-Q5; not built unless marked |

Everything else is §0.1.

### 3.3 The statements

```sql
CREATE EXTENSION geo;                      -- admin; activates the linked module, runs its package
SELECT * FROM shops WHERE geo.cell(lat, lon) = 8841;
CREATE CABIN shops_cell ON shops (geo.cell(lat, lon));     -- E2, by FP-Q4
SELECT name, version, interface_version, state FROM sys.extensions;
SELECT extension, name, purity, arg_types, result_type FROM sys.functions;
DROP EXTENSION geo;                        -- RESTRICT: refused while shops_cell stands
```

A function of an extension that is linked and not created is refused
`Unsupported`, naming `CREATE EXTENSION`; an unknown extension or function
is `InvalidArgument`; each at the name's byte.

## 4. Packages (FP-S5) - `[design]`

- A package is the statements an extension installs: `CREATE VIEW`,
  `CREATE TEMPLATE` (FQ-S1), `CREATE PLAN`, `CREATE ASSERTION`, `CREATE
  TRANSITION` - declarations only, no table, no data, no `DROP`.
- `CREATE EXTENSION` runs them in one transaction, in the extension's own
  namespace (a namespace named for it, `namespace.md`), each object's row
  recording its owner. A statement that fails rolls the whole creation
  back. `DROP EXTENSION` removes exactly the objects it owns.
- **A package with no native code** is the smallest contribution there is:
  a directory holding `install.sql`. Whether such a package may also be
  created from a client, with no rebuild, is FP-Q6.
- An agent's own tooling (CN-1, FO-S4) is a client, not an extension, and
  lives under `tools/` as it does today.

## 5. Items for the operator (FP-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FP-Q0 | Is FP opened, with what scope, and against FO in what order? | S0 and S1 at once - one catalog is owed whether or not anything is contributed; S2 to S4 on the marks below; S5 after FQ-S1 | (b) after FO closes; (c) S1 alone | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q1 | The extension points. | §3.2's E1, E2, E3 | (b) E1 and E3 only; (c) E4 too | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q2 | How native code reaches the server. | **linked at build** (§3.1): the simulator, the sanitizers and one address space's rules all hold, and FP-R10's trust is settled by whoever builds the binary, with nothing to verify at run time | (b) `dlopen` of a shared object against a C ABI: no rebuild, but a crash in it is the server's, the simulator does not see it, and FP-R10 then needs a supplier's signature checked at load; (c) a sandbox (WebAssembly): isolation FP-R10 makes less necessary, at a per-call cost and a runtime the engine would carry | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q3 | Names. | always qualified, `<extension>.<function>` (FP-R5) | (b) unqualified, a collision with a built-in refused at `CREATE EXTENSION` | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q4 | A supplied `kImmutable` function as a Cabin's key - the one place a false claim returns wrong rows. | admitted for every module of a build: under FP-R10 each is a trusted supplier's, reviewed and under the contract suite; the Cabin's `sys.cabins` row says `key_origin = extension` and names the supplier | (b) never: supplied functions are residuals only; (c) per module, on a flag its admission sets | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q5 | Aggregates (E4). | not in FP; a consumer first | (b) built, on `aggregate.md`'s fold rules | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q6 | A package created with no rebuild. A package is declarations, not code, so FP-R10's concern is who may install one. | `CREATE EXTENSION <name> FROM '<path>'`, admin, the file read on the server from a configured directory only the instance's operator writes, declarations only | (b) only what is linked; (c) the statements sent inline by the client | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q7 | Where supplied extensions live, and how a supplier is named. **Who may supply is settled** `[operator]` (§0.3): trusted suppliers only. | in this tree under `contrib/`, each module's `README.md` naming its supplier and owner, and `contrib/SUPPLIERS.md` listing the suppliers the operator admitted - the list is the operator's to write; the licence and the terms are the operator's and are not FP's | (b) out of tree, in each supplier's own repository, built against installed headers | **partly: suppliers are trusted ones only** (operator, 2026-11-30, `instructions/v3.5.0/raft-marks-2026-11-30.md` §16); the rest: **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q8 | An extension whose module is missing at a mount, for a Cabin keyed by it (FP-R7). | the relation's writes are refused until the module returns or the Cabin is dropped | (b) the Cabin is discarded at the mount and rebuilt by traffic when the module returns | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |
| FP-Q9 | The first reference module. | the string functions a `WHERE` lacks today are **not** it - FP-S1 gives the built-ins to every position; a small pure one chosen at S0 to exercise `cover` | (b) none: the test module only | **CLA's proposal (a), adopted under auto gate (runner run 1796039381524)** |

### 5a. Marks

Every FP-Q item above is **CLA's proposal, adopted under auto gate (runner
run 1796039381524)**, on 2026-11-30: no operator word was asked, by the
operator's standing auto-gate instruction for this run. Each is reversible
by the operator's word. FP-Q7's first half (trusted suppliers only) stays
the operator's own mark. What the adoption commits FP to:

- FP-Q0 (a): S0 and S1 at once; S2 to S4 on these marks; **S5 after FQ-S1**
  - a dependency, not a mark, so S5 is not built while FQ-S1 has not landed.
- FP-Q1 (a): E1, E2, E3; FP-Q5 (a): no aggregate.
- FP-Q2 (a): linked at build; FP-Q3 (a): always qualified.
- FP-Q4 (a): a supplied `kImmutable` function may key a Cabin, its row
  saying `key_origin = extension`. `[quiet-wrong]`, adopted as proposed.
- FP-Q6 (a), FP-Q8 (a), FP-Q9 (a), FP-Q7 (a)'s remainder.

**Marks CLA added while working, under the same auto gate** (the order does
not decide them):

- **FP-M1 - FP-S1 changes no position's admission** `[quiet-wrong]`. The
  value-expression functions (§1.1's second catalog) enter the one catalog
  as entries that declare a purity and a value form, and **declare no
  per-row evaluator over `AstValue`**; a native `WHERE` function conjunct
  and a Cabin's key take only an entry that has one (`DATE`, a test entry).
  So `UPPER(x) = 'A'` in an `UPDATE`'s `WHERE` is still refused
  `NotImplemented`, and a `SELECT` still reaches the query layer for it, as
  before. Reason: a native evaluator for `UPPER` over a `char(N)` cell is a
  second implementation of a value the query layer already answers, and
  two implementations of one function are the drift a `[quiet-wrong]`
  class names; FP-Q9 (a)'s "built-ins to every position" is therefore
  narrowed to *one lookup for every position*, and a position's admission
  is the entry's evaluator. Passed over: (b) a native evaluator per string
  function, now.
- **FP-M2 - `CURRENT_DATE` and `MOD` are not catalog entries.** `CURRENT_DATE`
  is a keyword value, never written as a call (`parser.cpp`'s keyword
  arm), and `MOD(a, b)` is the parser's spelling of `a % b`
  (`parser.cpp:931-943`). Neither is looked up by name, so neither is an
  entry; `CURRENT_DATE`'s purity (`kStable`) is the typer's, as `NOW`'s
  constant-ness is (`IsConstantSetExpression`).

- **FP-M3 - `sys.extensions` is a declaration relation, and its DDL is
  autocommit.** The fifth of `declaration_relation.hpp`'s shape (oid 169,
  root page 20, superblock 42), whose writes commit at their statement, so
  `CREATE`/`DROP EXTENSION` inside `BEGIN` is refused `NotImplemented`, as
  `DROP PLAN` is. FP-R6's "transactional" reads "atomic at its statement".
  Passed over: a typed row under the DDL's transaction (`sys.views`' form),
  about three times the code for a statement an administrator runs once.
- **FP-M4 - `ext::Value` is `parser::AstValue` behind an alias**, the
  header naming the fields a module may read (§9a); a narrower struct is
  owed before a second interface version, not before the first.
- **FP-M5 - one argument type for every argument**, as `FunctionEntry`
  has; §3.1's per-argument span is not built.
- **FP-M6 - E1 is a native WHERE comparison only at FP-S2.** A `SET` value
  and a query-layer expression refuse an extension call `NotImplemented`;
  admitting one needs a value-form arm over a row form in the typer, which
  FP-M1 left out on purpose. `known-gaps.md` (Extensions).
- **FP-M7 - FP-Q9's reference module is `bucket`**: `bucket.thousand(int64)
  -> int64`, `floor(x / 1000)`, `kImmutable`, with a cover - small, pure,
  and the cover's exercise FP-S4 needs.

- **FP-M8 - `key_origin` and `supplier` are read, not stored.** FP-Q4 (a)
  says the Cabin's `sys.cabins` row names its origin and supplier; both are
  columns of the `sys.cabins` view, derived at read from the Cabin's
  expression text and the registry, so no catalog format moves.
- **FP-M9 - the write refusal is per relation.** While an extension keying
  one of its Cabins is unavailable, every `INSERT`, `UPDATE` and `DELETE` on
  the relation is refused, a `DELETE` too though it witnesses nothing - the
  shape of an unenforceable assertion's refusal (`assertion.md` §7), and
  the conservative end of a `[quiet-wrong]` class.

## 6. Stages

- **FP-S0 - inventory (no engine code).** Every site that resolves a
  function name, and which catalog it asks. Every persisted text that can
  name one (§1.4). Whether `a.b(` parses as a call today and what it is
  refused as. What `AstValue` exposes that an outside module must not
  depend on. The premise of FP-R1: the compile's cost of the lookup, in
  `build-release`. Closes with the operator's marks on FP-Q1 to FP-Q4.
- **FP-S1 - one function catalog.** `SetFunction`'s entries become
  `FunctionEntry`s with declared purity and per-argument types; `WHERE`,
  `SET` and the query layer ask one lookup. **Behaviour changes are listed
  one by one in the stage log** - a function newly admitted in a position
  is a grammar change, with its refusals' tests moved, and each new
  position's determinism class follows from the entry's purity (`UPPER` in
  a `WHERE` is `kImmutable`, so the statement stays D0).
- **FP-S2 - the interface.** `kds/ext/extension.hpp`, `KDS_EXTENSION`, the
  `contrib/` tree and `KDS_EXTENSIONS`, qualified names in the grammar,
  `CREATE EXTENSION` / `DROP EXTENSION`, `sys.extensions` (a logged
  catalog relation, a superblock bump) and `sys.functions`.
- **FP-S3 - persistence and the mount.** FP-R7: the `unavailable` state,
  `invalid` objects, the refusals; a restart, a crash and a restore each
  with the module present, absent and at another interface version.
- **FP-S4 - a contributed function as a Cabin's key.** On FP-Q4's mark.
- **FP-S5 - packages.** After FQ-S1.
- **FP-S6 - the contract suite and the guide.** One suite a module's cells
  join: purity honoured (a `kVolatileRow` entry records no trail and keys
  no Cabin), NULL handling, FP-R4's bounds under the sanitizer builds, the
  simulator's crash profiles with an extension created. `manual/extension/`:
  how a supplier writes, builds, tests and delivers a module.
- **Close.** The full suite; the A/B overhead measurement over FP's whole
  change (§7).

## 7. Measurement

At the close, in `build-release`, by `bench/README.md`'s rules, inside the
time budget:

- **FP-R1**: per-statement server CPU of the point read, the keyed update
  and the single-row insert, interleaved A/B against the commit FP opened
  from, with no extension created; then with one created and unused.
- **FP-S1**: a `SET` value calling a built-in function, before and after
  the catalogs are one - the dispatch moved from an enum's `switch` to an
  entry's pointer.
- A contributed function's per-row cost against the same function written
  as a built-in.

## 8. `[quiet-wrong]` risks

- **A false `kImmutable`** on a Cabin's key: FP-R3, FP-Q4.
- **A module swapped under a stored object**: the same name and version,
  another behaviour, after a rebuild. FP-R7 catches an absent module and a
  moved interface, **not this**; a module's version is its author's word.
  Stated in `contrib/README.md` and in `known-gaps.md` when FP-S3 lands.
- **FP-S1 changing an existing statement's class**: a function moved into
  the catalog with the wrong purity changes whether a trail is recorded
  (cost) or a Cabin may be keyed by it (answers). One test per entry pins
  its purity.
- **An extension function that throws or blocks**: the process stops, or a
  core stalls. FP-R4 is a contract the engine cannot enforce on linked
  code; FP-R10's admission of the supplier, the sanitizer cells and the
  review of `contrib/` are what stand
  behind it, which is FP-Q2's reason for (a).

## 9. What must be met first, and what waits for it

- Nothing gates FP-S0 and FP-S1.
- FP-S5 waits for FQ-S1 (templates), and FQ-S1 for FO-S1 and CN-11's marks.
- E1's use in a template's `CHECK` waits for FQ-S4.

## 9a. FP-S0's inventory (at `92c3b296d`, `wf-fp`)

**Sites that resolve a function name** `[source-read]`:

| site | asks | for |
|---|---|---|
| `src/exec/step_compiler.cpp:277-297` `ResolveCall` | `FindFunction`, then `IsScalarFunctionName` to word its refusal | a native `WHERE` function conjunct (`kCompareFunction`) |
| `src/exec/set_expr.cpp:732-751` `Typer::Function` | its own `kSpecs` table (`:299-317`) | a `SET` value and every query-layer expression (the same `Typer`, `ExprScope` constructor) |
| `src/exec/set_expr.cpp:2013` `IsScalarFunctionName` | `kSpecs` | `ResolveCall`'s refusal only |
| `src/exec/query_layer.cpp:305-307` `CallsNative` | `FindFunction` | whether a conjunct rides a native walk |
| `src/exec/cabin_expr.cpp:174`, `:336` | `FindFunction` | `CREATE CABIN`'s key, and a `sys.cabin_exprs` text read back |
| `src/server/command_dispatcher.cpp:17393` | `FindFunction` | `WAYSTONE ON`'s D2 refusal byte |
| `src/parser/parser.cpp:931-943` | the literal `MOD` | `MOD(a, b)` rewritten to `a % b` |
| `src/parser/parser.cpp:1020-1027` | `CAST`, `NaryOf` (`COALESCE`, `NULLIF`, `GREATEST`, `LEAST`), aggregates | operator forms, not catalog functions |

**Persisted text that can name a function** `[source-read]`: an expression
Cabin's canonical text (`sys.cabin_exprs`, `catalog/well_known.hpp:252-258`,
read back by `cabin_expr.cpp:328`'s `ReadTerm`); a view's body (`sys.views`,
`catalog/rows.hpp:1113-1198`, `ViewDef::text`); a stored plan's statement
(`sys.plans`, `PlanRow::statement`, `exec/plan_catalog.hpp:141`); an
assertion's and a Transition's declaration (`source_text`,
`exec/declaration_relation.hpp:70`, `exec/transition_catalog.hpp:38`, each
re-parsed at a mount; `sys.cabin_exprs` and `sys.plans` are the same shape's
other two). `sys.patterns` holds a hash, not a text
(`catalog/rows.hpp:624-631`). FP-R7 reaches all five.

**`a.b(` today** `[source-read]`: in a native `WHERE`, `StartsFunctionCall`
requires an unqualified head (`parser.cpp:1428-1432`), so `geo.cell(x)` is a
qualified column followed by `(` and is refused as a malformed comparison;
in a `SET` value it is refused `NotImplemented` "a qualified column in a SET
value" at the qualifier's byte (`parser.cpp:1029-1033`); in a query-layer
expression it is a qualified column and the `(` is a syntax refusal. No
position parses it as a call. FP-S2 owns the grammar.

**What `AstValue` exposes** (`include/kds/parser/ast.hpp:68-110`): the
type tag, `byte_offset`, `int_val`, `str_val` (shared by `kParam`'s name),
`raw_int_text` (a uint64 literal's digits) and the decimal fields. An
outside module must not depend on `byte_offset`, `raw_int_text` or the
`kParam` reuse of `str_val`: they are the parser's, not a value's. FP-S2
owes a narrower value view (§3.1's open point), not the alias.

**FP-R1's premise** `[source-read]`: a point read, a keyed `UPDATE` and a
single-row `INSERT` that name no function reach none of the sites above -
`ResolveCall` runs only for a `kCompareFunction` condition, the `Typer`'s
`Function` only for a `kCall` node, `CallsNative` only where `lhs_fn` or
`rhs_fn` is set, and the dispatcher's scan only for a D2 `WAYSTONE ON`. So
the three shapes' per-statement cost is untouched by the size of the
catalog; the lookup's own cost is measured at FP-S1 (one table of 21
entries replacing two of 2 and 21, `date` and `now` in both) and FP-R1's A/B at the close.
`[measured]` is owed there, not here: nothing was measured at S0.

## 10. Stage log (CLA, appended as stages land)

- **FP-S0** (inventory, documents only) - landed on `wf-fp` (commit in
  this entry's own commit). §9a holds the inventory; §5a the marks adopted
  under auto gate. No engine code; the suite not run for a documents-only
  stage (no build input changed).
- **FP-S1** (one function catalog) - landed on `wf-fp` (this entry's
  commit). `SetFunction` moved to `exec/functions.hpp`; `kSpecs` and
  `IsScalarFunctionName` deleted; the 21 names (19 value-form entries,
  `ceiling` an alias of `ceil`, and `date`/`now` with both forms) are one
  `kBuiltins` table, each declaring its purity (`kImmutable` but `now`,
  `kStable`); `FunctionEntry` gained `value_form` and `max_arity` after
  `cover`, so positional initializers keep their meaning. The SET typer and
  the query layer (one `Typer`), the native `WHERE` compile, `CallsNative`,
  `CREATE CABIN` and `ReadTerm` ask `FindFunction`; a position admits an
  entry by its form (FP-M1). **Behaviour changes, one by one**: (1)
  `CREATE CABIN ON t (UPPER(x))` (any value-form-only entry) was
  `InvalidArgument` "unknown function", is `NotImplemented` "cannot key a
  cabin: it has no row form"; (2) a stored `sys.cabin_exprs` text naming a
  value-form-only entry reads back as unreadable, as an unknown name did -
  none can exist, (1) refused it before and after; nothing else - no
  position newly admits a function, no statement's determinism class moves
  (every new entry is `kImmutable`, D0; the `WAYSTONE ON` D2 scan finds no
  new D2 entry). Tests: `FunctionCatalogTest.EveryBuiltinEntryIsPinned`
  (purity, form, arity per entry - FP §8's pin), `FunctionConjunctTest.
  APositionAdmitsAnEntryByItsForm`. Spec: `types.md` §3.2a.
  **Measured** (lookup cost, a standalone `-O3 -DNDEBUG` build of
  `functions.cpp` against its `744bf2f29` form, pinned to one CPU, 3 runs,
  2 M lookups each, at `v3.5.3-22-g744bf2f29` + this diff. Suite 5531/5531 (Debug, `-LE bs-nightly`) on this commit's tree; **not**
  `build-release`, and the old SET path's `kSpecs` loop not timed): a hit
  on `date` 9.1 ns (was 9.2), `now` 4.2 (was 7.5), `concat`, the last entry,
  21.5, a miss 10.7 (was 1.2 over two entries). The lookup runs once per
  call node at compile, and none of the three shapes FP-R1 names reaches it
  (§9a), so the per-statement figure is FP-R1's A/B at the close. Review
  (`critics-developer`): no correctness finding; two cosmetic edits applied
  (a blank line, a long line); one merge of the entry helpers declined -
  the two row-form entries set fields `ValueEntry` does not, and one
  helper would take every field as a parameter. Overhead not measured
  here; measured at the milestone's close.
- **FP-S2** (the interface) - landed on `wf-fp` (this entry's commit).
  Built: `include/kds/ext/extension.hpp` (`kInterfaceVersion` 1,
  `ext::Function`, `ext::Extension`, `KDS_EXTENSION`), the linked-module
  registry (`include/kds/ext/registry.hpp`, `src/ext/registry.cpp`) built
  once from a CMake-generated list (`cmake/ext_modules.cpp.in`; no
  static-initializer registration, which a static library would drop), a
  module breaking the contract kept out with its `problem`, never an abort;
  `KDS_EXTENSIONS` (default `bucket`, an id checked as an identifier at
  configure); `contrib/README.md`, `contrib/SUPPLIERS.md`, `contrib/bucket/`
  (FP-M7); `kds_server --version` listing each module, its version and its
  supplier; a qualified call `ext.fn(col, ...)` in a native WHERE
  comparison, resolved only for a statement naming one (FP-R1): not linked
  `InvalidArgument` "unknown extension", absent function `InvalidArgument`
  "unknown function", linked and not created `Unsupported` naming
  `CREATE EXTENSION`, each at the name's byte; `CREATE`/`DROP EXTENSION`
  (admin, autocommit, FP-M3), `DROP` RESTRICTed by a stored view, plan,
  Cabin expression, assertion or Transition text naming the extension;
  `sys.extensions` (oid 169, page 20, superblock 42) and the views
  `sys.extensions` and `sys.functions`. Specs: `docs/spec/extension.md`
  (new, owning), `sys-views.md`; `manual/sql/sql.md`,
  `manual/extension/README.md`. Re-pinned: the golden log CRC and two
  `DmlFormsTest` page ids (the new var-heap root shifts every later user
  page by one, as `sys.plans` did). **Review** (`critics-developer`): (1) no
  claim around extension DDL - **declined with evidence**: a duplicate
  `CREATE` is refused `AlreadyExists` by `InsertDeclaration`'s name check
  under the root's exclusive hold; the `DROP` racing a `CREATE VIEW` that
  leaves is a refusal at use, never a wrong answer, entered in
  `known-gaps.md` (Extensions); (2) a duplicated `IEquals` merged - applied;
  (3) a `KDS_EXTENSIONS` id checked at configure - applied. Implemented by a
  delegated agent to this design; CLA reviewed the dispatcher's
  `HandleExtension` against the finding. Marks FP-M3 to FP-M7 (§5a).
  Not built here: SET and query-layer positions (FP-M6), FP-S3's
  `unavailable` refusals, FP-S4, FP-S5. Suite 5543/5543 (Debug, `-LE
  bs-nightly`) on this commit's tree, after the re-pin. Overhead not
  measured; measured at the milestone's close.
- **FP-S3** (persistence and the mount) - landed on `wf-fp` (this entry's
  commit). An extension's state is computed, never persisted (no format
  moved): a `sys.extensions` row is `created` where a valid linked module
  has its name at the recorded interface version, else `unavailable`, with
  its reason in the view's `problem` column. A qualified call checks the
  row first, so a call naming an unavailable extension is refused
  `Unsupported` "extension 'x' is unavailable: <reason>" at the name's
  byte, before any module or function lookup - nothing is evaluated by
  another function of the name (FP-R7). A stored plan whose statement names
  one reads `invalid` and restricts nothing (`PlanRowCanMatch`, DI's rule);
  `sys.views` has no validity column and none was added - reading such a
  view is refused at its compile. `CREATE EXTENSION` over an unavailable
  row is `AlreadyExists`; `DROP EXTENSION` removes it, RESTRICT standing.
  FP-Q8's Cabin write refusal is vacuous until FP-S4 (no Cabin can be keyed
  by an extension function) and is not built. Test seam
  `ext::ScopedLinkedOverrideForTest` (`Hide`, `Declare`; tests only, one
  thread). Cells: restart with the module present, an unclean crash image
  after an acknowledged `CREATE EXTENSION` (`reclaim_census::CrashImage`),
  restart with the module hidden and at another interface version, the
  module back, an invalid plan restricting nothing, and a backup restore
  with the extension created (`backup_restore_test.cpp`). Not covered: a
  restore into a build missing the module. **Review**
  (`critics-developer`): (1) `PlanRowCanMatch` scanned `sys.extensions` for
  every plan whose text held a `.` - **fixed**: a lexical test for a
  qualified call shape gates the scan (its callers are the `sys.plans` view
  and a drop's RESTRICT check, neither a statement's compile, so FP-R1
  holds); (2) the seam's global stack is unsynchronised - **declined**,
  tests only and documented in its header; (3) the crash cell confirmed
  unclean. Suite 5549/5549 (Debug, `-LE bs-nightly`) on this commit's
  tree. Overhead not measured; measured at the milestone's close.
- **FP-S4** (a contributed function as a Cabin's key, FP-Q4 (a), FP-Q8
  (a)) - landed on `wf-fp` (this entry's commit). `CREATE CABIN ON t
  (ext.f(col))` parses, and the call resolves through the one
  `ResolveExtensionCall` the WHERE uses, then the Cabin rules (`kImmutable`,
  types, arity); a module's `cover` serves a two-sided range as `DATE`'s
  does. The stored text carries the qualified name and reads back through
  the same resolution. A Cabin whose extension is unavailable at a mount
  is loaded with no compiled key (`ExprCabinRef::blocked_by`): every probe
  arm requires a key, so it is never served, and `CheckWriteAdmission`
  refuses every write to its relation `Unsupported` naming the extension
  until the module returns or `DROP CABIN` (FP-M9). `sys.cabins` gains
  `key_origin` and `supplier` (FP-M8). **Review** (`critics-developer`,
  aimed at the `[quiet-wrong]` paths): no finding. Writes traced to the gate
  in `ExecuteInsert` (plain, `INSERT ... SELECT`, `ON CONFLICT`, the KWP
  load), `UpdateParsed` (`DO UPDATE`, `UPDATE ... FROM`, a DT-resumed
  write) and the `DELETE` path; `NoteCabinWrite`'s two callers sit behind
  it; `PURGE` and undo witness nothing. Reads: every probe arm requires a
  compiled key. Not traced end to end: an administrator's `ACCESS ...
  CABIN` pin. CLA's reading is that a pin restricts the ladder and never
  forces an arm (CX-S3a), so a blocked Cabin offers no arm to pin. Not
  covered: a supplied non-`kImmutable` function as a key (the seam cannot
  add a module; the refusal is the built-ins' code). Suite 5557/5557
  (Debug, `-LE bs-nightly`) on this commit's tree. Overhead not measured;
  measured at the milestone's close.
- **FP-S5** (packages) - **not built: waits for FQ-S1** (§9, FP-Q0 (a)).
  At `origin/dev` `92c3b296d`, FQ's order reads "WRITTEN 2026-11-30, not
  opened", its stage log "Nothing has landed", and no `CREATE TEMPLATE`
  exists in `src/`. A dependency, not an operator item, so the auto gate
  does not open it; `CREATE EXTENSION` keeps refusing a module whose
  `install_sql` is non-empty `NotImplemented` (FP-S2).
- **FP-S6** (the contract suite and the guide) - landed on `wf-fp` (this
  entry's commit). `tests/extension_contract_test.cpp`: a value-parameterized
  suite instantiated over every function of every linked module, so a
  module joins it by being linked (FP-R8); five cells a function - the
  interface contract, no throw with the declared result type and
  `kImmutable` determinism over extreme samples (`INT64_MIN`/`MAX`,
  pre-epoch instants, empty and 300-byte strings: what the BS sanitizer
  builds run), the cover's bound, NULL in gives NULL out, and purity
  honoured by the statement class (`WAYSTONE ON`) and by `CREATE CABIN`; a
  rejected module fails a cell naming its problem, and an empty module list
  is a visible skip. `contrib/<id>/tests/*.cpp` compile into `kds_tests`.
  `manual/extension/README.md` is the supplier's guide; `extension.md` §7
  names the suite; `CLAUDE.md`'s contract-suite rule names it. Cells today:
  `bucket.thousand`'s five; the `kVolatileRow` and `kStable` branches were
  exercised by flipping the module's purity in a scratch build, then
  restored. **Not covered**: a simulator crash profile with an extension
  created - it needs a workload op and an oracle model of the function, and
  would move the committed seeds' op streams (`tests/testdata/sim_seeds.txt`);
  the sanitizer builds were not run in this stage (they are `bs-nightly`).
  **Review** (`critics-developer`): three vacuous passes closed (an empty
  parameter list, a NULL cell comparing two possibly-`ERR` replies, an
  unchecked baseline) and one guide overstatement corrected - all applied.
  Suite 5563/5563 (Debug, `-LE bs-nightly`) on this commit's tree.
  Overhead not measured; measured at the milestone's close.
- **Close** (narrow) - on `wf-fp` at `f8eeb0d84` (`v3.5.3-27-gf8eeb0d84`).
  **Narrow because FP-S5 (packages) is not built**: it waits for FQ-S1
  (§9). Also narrower than written: an extension function is a native
  WHERE comparison and a Cabin's key only (FP-M6); no simulator profile
  creates an extension (FP-S6). Suites: every stage's full suite green on
  its own commit (S1 5531, S2 5543, S3 5549, S4 5557, S6 5563; Debug,
  `-LE bs-nightly`); the sanitizer and `bs-nightly` cells not run.
  **Measured** (`bench/v3.5.3/results-fp-close-v3.5.3-27-gf8eeb0d84.md`,
  `tools/fp_close.py`; `build-release`, `cores = 1`, server CPU 2, driver
  CPU 4, 18 interleaved rounds of A = `92c3b296d`, B, B with `bucket`
  created and unused, and A2 a second A; host load 1.8 to 3.6): median
  server CPU per statement B/A - point read 1.000, keyed `UPDATE` 0.995,
  `SET w = ABS(w)` 0.991, `INSERT` 1.007, a 60,000-row walk under
  `DATE(ts) = ...` 1.010; B+ext/A 1.010, 0.997, 0.999, 1.005, 1.009;
  control A2/A per-round spread 0.975 to 1.053. **No shape moved beyond the
  control's band** (FP-R1 holds as measured); the walk's +1.0 % (15 of 18
  rounds above 1) and B+ext's point read +1.0 % (14 of 18) sit inside it,
  unattributed. A contributed function's walk (`bucket.thousand(k) = 5`)
  took 2,802 us against 2,624 us for the `DATE(ts)` walk, not like for
  like (1,165 rows against 2,000 returned). Cut: the size sweep,
  `cores > 1`, `strict`/`group` durability. Landing: §10's dev offers
  were skipped at every stage (the harness refused the push; the local
  `dev` conflicts with `wf-fp` in `instructions/milestones.md`). **The
  close's land**: the publish of `dev` to `origin` was refused by the
  harness; `wf-fp` merged `--no-ff` into the **local** `dev` at
  `1464c8ed9`, over EK's unpublished close, the one conflict the register's
  rows (both sides kept); suite 5583/5583 (Debug, `-LE bs-nightly`) on that
  merged tree. `origin`'s `dev` does not hold FP; publishing it is owed and
  retried later.
