# contrib/ - extension modules

`contrib/<id>/` holds one **extension module**: C++ built against
`include/kds/ext/extension.hpp`, linked into the `kds` library by the build's
`KDS_EXTENSIONS` (default `bucket`), and inactive until an administrator runs
`CREATE EXTENSION <name>`. The contract is `docs/spec/extension.md`; the
work order is `instructions/v3.6.0/workorder-fp-extension-interface.md`.

## Who supplies a module (FP-R10)

Only a **trusted supplier**. A module is in a build because the operator
admitted its supplier (`SUPPLIERS.md`); the engine takes code from nowhere
else, and no statement, file or connection adds native code to a running
server. Trust is established where the binary is built and shown where it
runs (`sys.extensions.supplier`, `kds_server --version`). Trust in a supplier
is not a proof of its code: the rules below bind a trusted supplier's module
as they would anyone's. This tree writes no licence and no terms.

## The rules a module is written to

- **FP-R2 - the engine's proofs are not extension points.** A function holds
  no page, pin, latch or lock; appends no log record; reads or writes no
  tuple, catalog row or file; starts no thread; and sees no session,
  transaction or other statement. It is handed values and returns a value.
- **FP-R3 - purity is declared, and the default is the conservative end.** A
  function that declares nothing is `kVolatileRow`. `kImmutable` is a claim
  the engine cannot check: a Cabin keyed by a function that is not
  immutable serves rows its predicate no longer selects, with no error.
- **FP-R4 - a function is reactor code.** No exception leaves it, it blocks
  on nothing, it reads no clock and no random source but `StatementContext`,
  and its work is bounded by its arguments' size. A NULL argument yields
  NULL before it is called, so it never sees one.
- **FP-R5 - a name says where it came from.** A function is written
  `<extension>.<function>(...)`, always qualified.
- **FP-R6 - present in the binary is not active.** `CREATE EXTENSION` records
  the module in `sys.extensions`; `DROP EXTENSION` is RESTRICTed by every
  stored text that names it.
- **FP-R7 - a stored object never silently changes meaning.** The module's
  `version` is its author's word and is not checked: a module rebuilt with
  the same name and version and another behaviour changes what a stored
  view or plan means. Bump the version when behaviour changes.
- **FP-R8 - an extension runs where the engine is tested.** The module is
  linked into `kds`, so the simulation harness, the sanitizer builds and the
  fuzz targets run it; it arrives with tests or it is not built by default.
- **FP-R10 - trusted suppliers only**, above.

A module that breaks the interface contract (`interface_version` other than
`kInterfaceVersion`, an empty or dotted name, a function with no `evaluate`,
more than `exec::kMaxFunctionArgs` arguments, a duplicate function or
extension name) is kept out of the engine's catalog and shown `invalid` in
`sys.extensions` with the reason; the server still starts.

## What a supplier delivers

1. `contrib/<id>/extension.cpp`, defining `KDS_EXTENSION(<id>)` and
   returning its `ext::Extension` (name, version, supplier, functions).
2. Tests: the extension contract suite (`tests/extension_contract_test.cpp`) covers each linked function by itself; the module's own cells go in `contrib/<id>/tests/*.cpp`, covering each
   function's values, NULL handling, purity and `cover`.
3. `contrib/<id>/README.md` naming the supplier and its owner, and what each
   function means.
4. An entry in `SUPPLIERS.md`, which is the operator's to write.

Build it in with `cmake -DKDS_EXTENSIONS="bucket;<id>"`.
