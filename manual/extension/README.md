# Extensions: a supplier's guide

An extension adds scalar functions to the SQL surface. It is C++ built
against `include/kds/ext/extension.hpp`, linked into the server at build
time, and supplied by a supplier the operator trusts. `contrib/README.md`
holds the rules a module is written to and `docs/spec/extension.md` the
contract; this guide is the path from nothing to a delivered module.

## 1. Writing a module

Copy `contrib/bucket/` to `contrib/<id>/` and edit `extension.cpp`. It
includes `kds/ext/extension.hpp` and nothing of the engine's internals.

- **A function** is `Value f(std::span<const Value* const> args, const
  exec::StatementContext&)`. Declare it in an `ext::Function`: `name`
  (unqualified; SQL writes `<id>.<name>(...)`), `purity`, `arity`,
  `arg_type_val` (one type for every argument), `result_type_val`, `evaluate`
  and, for a one-argument integer-valued function, an optional `cover`.
  Read only a value's `type`, `int_val`, `str_val` and decimal fields.
- **The registration** is `KDS_EXTENSION(<id>)`, returning an `ext::Extension`
  with `name` (the SQL name; an identifier, no dot), `version`, `supplier` and
  the `functions`. Leave `interface_version` at its default.
- **Purity is a declaration the engine cannot check.** Leave it out and the
  function is `kVolatileRow`: a statement calling it is never recorded by a
  Waystone trail and no Cabin is keyed by it. Declare `kImmutable` only if the
  result is a function of the arguments alone, forever. **A false
  `kImmutable` on a function that keys a Cabin is a `[quiet-wrong]` risk**:
  the Cabin keeps serving rows its predicate no longer selects, with no error.
  `kStable` and `kVolatileStatement` may not key a Cabin.
- **NULL.** A NULL argument makes the call NULL before your function runs, so
  `evaluate` never sees one.
- **A function is reactor code (FP-R4).** No exception leaves it; it blocks on
  nothing; it reads no clock or random source but `StatementContext`; its work
  is bounded by its arguments' size. Treat every input as possible, `INT64_MIN`
  and a 4 KiB string included: overflow and division by zero are yours to
  handle, and the sanitizer builds run your module.
- **`version`** is your word; the engine does not check it. Bump it whenever
  behaviour changes: a stored view or plan means what the linked module does.

## 2. Building

`cmake -DKDS_EXTENSIONS="bucket;<id>"`. Each id must be an identifier (it names
the registration function) with a `contrib/<id>/extension.cpp`; the default is
`bucket`. `kds_server --version` lists each linked module, its version and
its supplier. A module breaking the interface contract is kept out and shown
`invalid` in `sys.extensions` with the reason; the server still starts.

An administrator then runs `CREATE EXTENSION <id>`; `SELECT ... WHERE
<id>.<function>(<column>) = <value>` runs it, `CREATE CABIN ON t
(<id>.<function>(<column>))` keys a Cabin by an immutable one, and
`sys.extensions` and `sys.functions` show what is linked and created.
`DROP EXTENSION <id>` is refused while a stored view, plan, Cabin key,
assertion or Transition names it.

## 3. Testing

Nothing to register: `tests/extension_contract_test.cpp` is instantiated over
every function of every linked module, so building your module adds its
cells. They pin no call throws and the result type is the declared one (over
extreme inputs), a `kImmutable` function is deterministic, `cover` bounds
every result in its interval, NULL gives NULL, and purity is honoured by the
statement and the Cabin. Run `./build/tests/kds_tests
--gtest_filter='*ExtensionContract*'`, and the sanitizer builds
(`scripts/bs/`) over it. A module's own cells (its values, its refusals) go in
`contrib/<id>/tests/*.cpp`; every such file of a module in `KDS_EXTENSIONS` is
compiled into `kds_tests`. A module arrives with its cells or it is not built
by default (FP-R8).

## 4. Delivering

1. `contrib/<id>/extension.cpp` and its tests.
2. `contrib/<id>/README.md` naming the supplier and its owner, and what each
   function means.
3. `SUPPLIERS.md` records the admitted supplier. It is the operator's to write:
   a module is in a build because the operator admitted its supplier
   (FP-R10), and the engine takes code from nowhere else.

## 5. What a module may never do (FP-R2)

Hold a page, pin, latch or lock; append a log record; read or write a tuple, a
catalog row or a file; start a thread; or see a session, a transaction or
another statement. It is handed values and returns a value. A server never
loads a module at run time: no statement, file or connection adds native code
to a running one.

What is not built yet: a package of SQL (`install_sql`, FP-S5).
