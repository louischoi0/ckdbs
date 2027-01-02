# Extensions

Current contract only (`CLAUDE.md`). The work order is
`instructions/v3.6.0/workorder-fp-extension-interface.md`; a supplier's rules
are `contrib/README.md`; the SQL is `manual/sql/sql.md`.

## 1. What an extension is

An extension is a **module**: C++ under `contrib/<id>/`, built against
`include/kds/ext/extension.hpp`, **linked** into the `kds` library by the
build's `KDS_EXTENSIONS` (a cache variable, default `bucket`), and supplied
by a supplier the operator trusts (FP-R10). It adds scalar functions and
nothing else. No code is loaded into a running server; the set of modules is a
build fact, listed by `kds_server --version` with each module's version and
supplier.

A linked module is **inactive until created** (FP-R6): `CREATE EXTENSION
<name>` records it in `sys.extensions`, and only then does a statement
resolve its functions.

## 2. The interface

`kds::ext::Extension` carries `name`, `version`, `supplier`,
`interface_version` (`kInterfaceVersion`, 1), `functions` and `install_sql`
(a package, empty - FP-S5). `kds::ext::Function` carries an unqualified
`name`, `purity` (default `kVolatileRow`, FP-R3), `arity` (at most
`exec::kMaxFunctionArgs`), one `arg_type_val` for every argument, a
`result_type_val`, `evaluate` and an optional `cover` (`FunctionEntry::cover`'s
meaning). A module registers with `KDS_EXTENSION(<id>)`, which defines
`KdsExtension_<id>()`.

`Value` is `parser::AstValue` behind an alias; a module reads only `type`,
`int_val`, `str_val` and the decimal fields. A NULL argument yields NULL
before `evaluate` is called. The module's rules - no engine state, no
exception, no blocking, no clock but `StatementContext` - are FP-R2 to FP-R4
in `include/kds/ext/extension.hpp` and `contrib/README.md`.

## 3. The registry

`ext::LinkedExtensions()` is built once from the list the build generates
(`cmake/ext_modules.cpp.in`), not by static initializers. Each module is
checked (`ext::LinkExtension`): `interface_version` equal to this build's,
identifier names with no dot, an `evaluate` and at most
`exec::kMaxFunctionArgs` arguments per function, an argument and a result type
that are column types, a `cover` on a function of one argument only, no
duplicate function name,
no second module of one name. **A module that fails is kept out and reported**
(`LinkedExtension::problem`, `sys.extensions.state = 'invalid'`), never
aborted on. Each function of an accepted module is an owned
`exec::FunctionEntry` named `<extension>.<function>` with a row form only
(`value_form` none): it never answers an unqualified name (FP-R5).

## 4. Calls and their refusals

A native `WHERE` comparison of a function conjunct (`step_chain.hpp`'s
`FunctionPredicate`; a `SELECT`, `UPDATE` or `DELETE`) takes a qualified call
on either side: `WHERE bucket.thousand(v) = 1`. The call's name is
`<extension>.<function>` as written, its byte the qualifier's. Resolution
(`step_compiler.cpp`'s `ResolveQualified`), each refusal at that byte:

| case | refusal |
|---|---|
| no linked module has the name | `InvalidArgument` "unknown extension" |
| linked, function absent | `InvalidArgument` "unknown function 'x.f'" |
| module kept out of the registry | `Unsupported`, with the problem |
| linked, not created | `Unsupported` "extension 'x' is not created; CREATE EXTENSION x" |
| a row, and the extension is unavailable (§4a) | `Unsupported` "extension 'x' is unavailable: <reason>" |

A row is read first, so an unavailable extension is refused by name for
any function written after it, whether or not the module has it.
**Only a statement naming a qualified call reads `sys.extensions`** (FP-R1):
the check runs in the compile of that conjunct, never for any other
statement. The function's purity folds into the statement's determinism
class as a built-in's does.

**Not built**: a qualified call in a `SET` value or any query-layer value
expression (including the query layer's `WHERE`, which it reads as a value
expression) is `NotImplemented` "an extension function is admitted in a WHERE
comparison only (FP-S2)" at the qualifier's byte, so a statement only the
query layer answers is refused whole; a package (FP-S5).

## 4a. Availability (FP-S3)

A row's state is **computed, never stored** (no superblock change): an
extension with a row is **created** where a valid linked module has its name
and declares the interface version the row recorded, and **unavailable**
otherwise - no linked module has the name, the module is invalid, or it
declares another interface version than the row recorded (a mount at a build
with other modules, or a restored volume). `exec::AvailabilityOf` is the one
test; its `reason` is `sys.extensions.problem`.

- A statement naming a qualified call of an unavailable extension is
  refused `Unsupported` "extension 'x' is unavailable: <reason>" at the
  name's byte (FP-R7): nothing answers it by another function of that name.
  A view whose body names one is refused when read, by the same
  resolution; `sys.views` has no validity column and gains none.
- A plan whose statement names one reads `invalid` in `sys.plans`
  (`PlanRowCanMatch`) and, as every plan that can match nothing, restricts
  no `DROP TABLE` or `DROP VIEW` (`EnabledPlanNaming`). It comes back `enabled`
  when the module does (the plan row is untouched).
- `DROP EXTENSION` of an unavailable extension is allowed, RESTRICT still
  applying (a plan, view, assertion, Transition or template naming it holds it);
  `CREATE EXTENSION` over its row is `AlreadyExists` - drop it first.
- A Cabin keyed by an unavailable extension's function is unserved and
  its relation takes no write (§4b).
- The row survives a clean stop, a crash and a restore with the volume
  (`ExtensionMountTest`, `BackupControlTest.ARestoreKeepsACreatedExtension`).

**A result is a value its declared `result_type` could store** `[quiet-wrong]`:
a `WHERE` replaces `NOT` of a comparison by the opposite one (`parser-v2.md`
I10), which keeps the same rows only where every value stands in the type's
one order. A module that returns another kind or another decimal scale is held
by nothing and answers wrong rows.

## 4b. A function as a Cabin's key (FP-S4)

`CREATE CABIN [ON] t (ext.f(col, ...))` (also a predicate Cabin's conjunct)
resolves the call exactly as a WHERE's does (`exec::ResolveExtensionCall`:
the §3 refusals and §4a's, each at the call's byte), then binds it as a
built-in's: a row form, `kImmutable` only (a `kStable` or `kVolatileRow`
function is `InvalidArgument`), the declared arity and argument types
(FP-R3: the declared purity is honoured here and nowhere is it checked, so
a false `kImmutable` returns wrong rows - FP-Q4 (a) admits every created
module on that account). The canonical text in `sys.cabin_exprs` carries
the qualified lower-case name (`bucket.thousand($1)`) and is read back
through the same resolution, never `FindFunction`. A `cover` the module
declares serves a two-sided range as `DATE`'s does (`cabin.md` §4d).

`sys.cabins` gains `key_origin` (`extension` where the key names an
extension function, else `engine`) and `supplier` (the module's, from the
registry, else the `sys.extensions` row's; NULL for `engine`). Both are
derived at read; no format moved.

**An unavailable extension (FP-Q8, FP-R7, `[quiet-wrong]`).** At the load of
a relation's memo, a key text whose extension has no created row, an
unavailable module (§4a), or a function no longer immutable, of the arity
or the argument type the text recorded, is not `Corruption`: the Cabin
is held with no compiled key (`ExprCabinRef::blocked_by`), so

- nothing serves it and nothing witnesses it;
- **every `INSERT` (`ON CONFLICT` and the KWP load included), `UPDATE` and
  `DELETE` of its relation is refused `Unsupported` "relation 't' has cabin
  <id> keyed by unavailable extension 'x'; restore the module or DROP
  CABIN"** before it writes, at `CommandDispatcher::CheckWriteAdmission`
  beside an assertion's `CannotEnforce`. A write that skipped the key
  would leave an authoritative set missing the row it placed;
- a read that does not name the function answers, and `DROP CABIN ON t
  (ext.f(col))`, or `(ext.f(col) = <literal> AND ...)` for a predicate
  Cabin, finds the Cabin by its stored text and succeeds, after which the
  relation takes writes;
- the module back at the next load, the Cabin is served again - with no
  write in between, because each was refused. The memo is read at a mount,
  not on a module's return in one process (a process cannot change its
  linked modules), so a test releasing its seam reloads the memo.

A tombstone's retire, `ALTER TABLE ... DROP COLUMN` (refused while any Cabin text cannot
be read) and a rollback witness nothing and are not gated. `DROP EXTENSION`
stays RESTRICTed by the key's text (§5).

## 5. Statements

`CREATE EXTENSION <name>` and `DROP EXTENSION <name>` are admin statements
and **autocommit only** (`NotImplemented` inside a transaction): a
declaration relation's write commits at its statement, as `CREATE PLAN`'s
does.

- `CREATE EXTENSION`: not linked is `InvalidArgument`; kept out by the
  registry, `Unsupported` naming the problem; already created,
  `AlreadyExists`; a module carrying `install_sql`, `NotImplemented`
  ("packages are FP-S5"); else one row is written.
- `DROP EXTENSION`: not created is `InvalidArgument`; **RESTRICT**: refused
  `InvalidArgument` while a view body (`sys.views`), a plan's statement
  (`sys.plans`), a Cabin's key text (`sys.cabin_exprs`), an assertion's or a
  Transition's declaration or a template's body (`sys.templates`) holds a
  token equal to the extension's name
  (case-insensitively) followed by `.`, an identifier and `(`; else the row
  is removed.

## 6. `sys.extensions` and the views

`sys.extensions` is the fifth declaration relation (oid 169, columns
170..175, root page 20, superblock 42, **logged**, `exec/extension_catalog.hpp`):
a row's `name` is the extension's, `aux` (`interface_version`) the module's
declared interface version, `source_text` `version=<v>;supplier=<s>`.

The views `sys.extensions` (`name`, `version`, `interface_version`,
`supplier`, `state`, `problem`) and `sys.functions` (`extension`, `name`,
`purity`, `arity`, `arg_type`, `result_type`) are in `sys-views.md` §5.
`state`: `created`, `linked`, `invalid`, `unavailable`; `problem` is NULL for
`created` and `linked`, else why (§3, §4a). `interface_version` is the
module's where it is linked, the row's where it is not.

## 7. The contract suite

`tests/extension_contract_test.cpp` is instantiated over every function of
every module `ext::LinkedExtensions()` returns, so a module joins it by being
linked (FP-R8); a module the registry kept out is a cell that fails naming
its `problem`. Per function it pins what the engine cannot check: no call
throws and the result is of the declared type, over extreme inputs (the
sanitizer builds, `scripts/bs/`, run them); a `kImmutable` function is
deterministic; a declared `cover` bounds every result in its interval; a NULL
argument makes the call NULL; and purity is honoured - a `kVolatileRow`
function makes its statement D2 and keys no Cabin, a `kImmutable` one may key
a Cabin, a `kStable` or `kVolatileStatement` one keys none. A module's own
cells are `contrib/<id>/tests/*.cpp`, compiled into `kds_tests` when the
module is in `KDS_EXTENSIONS`. The simulation harness (`sim/`) runs no
extension: no crash profile creates one.

## 8. Not stated here because not built

Packages of SQL (FP-S5). A module's
`version` is its author's word and is not checked: a rebuilt module of the
same name and version with other behaviour changes what a stored view means.
