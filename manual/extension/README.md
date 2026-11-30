# Extensions: a supplier's guide

An extension adds scalar functions to the SQL surface. It is C++ built
against `include/kds/ext/extension.hpp`, linked into the server at build
time, and supplied by a supplier the operator trusts. `contrib/README.md`
holds the rules a module is written to and `docs/spec/extension.md` the
contract; this guide is the short path.

1. Copy `contrib/bucket/` to `contrib/<id>/`. In `extension.cpp`, write each
   function as `Value f(std::span<const Value* const> args, const
   exec::StatementContext&)`, declare its purity (leave it out and it is
   `kVolatileRow`), its arity and its argument and result types, and
   register them with `KDS_EXTENSION(<id>)`.
2. Build with `cmake -DKDS_EXTENSIONS="bucket;<id>"`. `kds_server --version`
   lists each linked module, its version and its supplier.
3. An administrator runs `CREATE EXTENSION <id>`. Then
   `SELECT ... WHERE <id>.<function>(<column>) = <value>` runs it.
   `sys.extensions` and `sys.functions` show what is linked and created.
4. `DROP EXTENSION <id>` is refused while a stored view, plan, Cabin key,
   assertion or Transition names it.

A function sees values only; it holds no lock, writes nothing and never
throws. Bump `version` whenever behaviour changes: the engine does not check
it, and a stored view means what the linked module does.

What is not built yet: a function as a Cabin's key (FP-S4), a package of
SQL (FP-S5) and the contract suite a module's tests join (FP-S6).
