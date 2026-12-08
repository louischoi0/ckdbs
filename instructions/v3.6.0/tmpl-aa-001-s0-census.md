# TMPL-AA-001-S0 - the census and the forms' design

Written by CLA in a Claude Code session on worktree
`tmpl-aa-001-delivery-as-one-call` at `61a0993ec` (`origin/dev`), on the
operator's standing go-ahead of 2026-12-09 (go-ahead-achieving-milestone,
`raft-marks-2026-12-09.md` §1). Documents only. The order is
`workorder-tmpl-aa-001-delivery-as-one-call.md`; inside this file `G1`, `Q1`
are the order's.

Tags as the order's: `[source-read]` at `61a0993ec` with `path:line`,
`[measured]` run at `61a0993ec` (a probe cell, not kept, over the
dispatcher of `tests/lock_family_fixture.hpp`), `[design]` CLA's.

## 1. Each gap registered at `61a0993ec`, and its refusal `[measured]`

Over `oc_new_order (no_key int64 PRIMARY KEY, no_d_key int64, no_o_id
int64) BTREE` and `oc_order_line (ol_key int64 PRIMARY KEY, ol_amount
int64, ol_delivery_d int64) BTREE`:

| | registered | refusal |
|---|---|---|
| G1 | `SELECT no_key INTO $ok FROM oc_new_order WHERE no_key >= $lo AND no_key <= $hi ORDER BY no_key LIMIT 1 FOR UPDATE` | `UNSUPPORTED` "a carrying statement names one row ..." at byte 57 (the `INTO`): GB-R2's proof (`NamesOneRow`). Unregistered, the same statement is refused `NotImplemented` "FOR UPDATE with ORDER BY is not supported" at the byte of `FOR` (`CommandDispatcher::HandleLockingRead`, DC-Q5 (a)) |
| G2 | `SELECT no_key INTO $ok ... WHERE no_key = $k FOR UPDATE` called with no such row | `ERR the statement found no row, and the names it binds ($ok) have no value (byte 32 ...)`, the call rolled back (`BindCarried`, GB-Q6) |
| G3 | `UPDATE oc_order_line SET ... WHERE ol_key >= $ok * 100 AND ol_key <= $ok * 100 + 99` | at registration `NOT_IMPLEMENTED` "reads the carried name '$ok' in a form that keeps no parse" at byte 162; unregistered (`... WHERE ol_key >= 5 * 100`) `NOT_IMPLEMENTED` "an expression in an UPDATE's or DELETE's WHERE is not supported" carrying byte 61, the `*` (`Parser::DeclineDmlWhereExpression`) |
| G4 | `UPDATE oc_order_line ... WHERE ol_key >= $lo AND ol_key <= $hi RETURNING SUM(ol_amount) INTO $amt` | `UNSUPPORTED` "a carrying statement names one row" at byte 124; the `SELECT SUM(...) INTO ... FOR UPDATE` form is refused `INTO binds 1 names and the select list has 0 columns` (byte 66) |

A detail the census found `[measured]`: a template's locking read is
compiled at registration by its `WHERE` and select list alone
(`CompileTemplateStatement`, the "A locking read compiles no chain" arm),
so a locking read with `ORDER BY` that carries nothing is registered and
refused at every call by `HandleLockingRead`. S1 makes that arm ask the
locking read's shape, so the refusal is registration's.

## 2. The native paths each form reuses `[source-read]`

- **G1**: `RunLockingRead` (`src/server/command_dispatcher.cpp`) claims
  every qualifying row first, then emits; its arms are the `UPDATE`'s - a
  point key, `WriteByKeys`, the collection pass for a `WHERE` with a
  subquery, and the walk inside the tuple key window `FoldTupleKeyWindow`
  folds (`WriteWalk::BoundBy`, `Visit`). On a btree the bounded walk meets
  rows ascending by tuple key (invariant 4); a heap's walk is in no key
  order, and the key arms meet rows in their own orders.
- **G2**: the body loop of `HandleCall` and `BindCarried`; a carried name
  is `Session::TemplateCallRun::Carried::bound`.
- **G3**: a native `WHERE` value is one `AstValue` (`Parser::ParseValue`);
  a hole is a `kParam` value the kept parse fills (`KeptParse::Fill`). The
  query grammar's expression (`Parser::ParseExprOr`) is a `SELECT`'s, and
  only the query layer reads it.
- **G4**: a write's `RETURNING` re-reads each written row by key and emits
  it (`WithReturning`); a carrying statement's emit lands in `CarrySink`,
  which keeps the first row and counts the rest.

## 3. The forms `[design]`

### 3.1 G1 - the window's first row claimed (Q1 (a))

**The native grammar admits `SELECT ... FROM <btree relation> WHERE ...
ORDER BY <tuple key> [ASC] LIMIT <n> FOR UPDATE`** (R4): the rows claimed
are the first `n` qualifying rows in ascending tuple key order, and only
those are claimed. The run takes the point key where the `WHERE` pins one,
else the walk inside the window's bound, stopping at the `n`th claim; it
takes no key arm (`WriteByKeys`) - those meet rows in key order too, but one
arm keeps the stop in one place - so a `WHERE` an index could serve walks
the window, and one with no tuple key bound walks the relation. **It
declares no window**: a declared window's `U` stands for a unit on every
key of the window (`txn.md` §5), which would hold off every row past the
first `n` and every insert into the window - NewOrder's, for a whole
Delivery - and, being a declared unit, would take the claim-first re-run
(EN-S2) from the row it parks on. Each claimed row takes its own row unit
in `U`. "Tuple key" is the column at position 0: a declared `int64` key,
or `keyidentity` where the key is hidden (an order the engine assigned,
total all the same). Refused, at the byte of
`FOR` as today: `DESC`, `OFFSET`, an `ORDER BY` of anything but the tuple
key alone, `LIMIT` without that `ORDER BY`, a heap, a `WHERE` holding a
subquery, a view. `ORDER BY` with no `LIMIT` stays refused (it would be a
spelling of today's order, which nothing promises on a heap).

**In a body**, a carrying locking read of that form with `LIMIT 1` names
at most one row, and GB-R2 admits it as it admits an equality on the key.
`LIMIT` above 1 with `INTO` is refused `Unsupported` (GB-R2). Registration
asks the locking read's shape of every locking read (§1's detail).

### 3.2 G2 - optional carriage (Q2 (a))

`INTO $a [, ...] OPTIONAL`: the word stands after the last name and is
blanked out of the text with the clause. **A statement that found no row
binds nothing** and the call goes on; **a statement that reads a name that
is not bound is not run** - never with a default, a zero or a `NULL`
(R2) - and binds nothing of its own. So the skipped set is the closure of
the read-set over the names an `OPTIONAL` statement binds, fixed by the
body's text (R2); the run asks the one condition "this name is bound" and
nothing wider (R3). A `CHECK` over an unbound name is skipped as a
statement is - **but a `CHECK` that reads a name an `OPTIONAL` may leave
unbound is refused at registration**, since a skipped guard would let the
writes after it that read no such name run unguarded where today's call is
refused; and so is a body's answering last `SELECT` reading one, whose
skip would leave a reply with no description. Writes after a miss that
read no unbound name run: that is the form. Admitted on a locking read and
an `UPDATE ... RETURNING`; on
an `INSERT ... RETURNING`, which always writes its row, `OPTIONAL` is
refused `InvalidArgument`. More than one row is refused as today. The
reply gains ` skipped=<k>` where `k > 0` statements were not run; a
skipped statement's count is 0.

### 3.3 G3 - a key bound from an expression (Q3 (a), integer operands)

**A native `WHERE`'s compared value - a comparison's right side and a
`BETWEEN`'s two bounds, of a `SELECT`, an `UPDATE` or a `DELETE` - may be
integer arithmetic**: `+ - * / %`, a unary minus and parentheses over
integer literals, `?` holes and (in a body) `$name`s, with no column in it.
**It is folded to one integer literal before any reader sees the
condition** - at the parse where every leaf is a literal, and at the bind
of a kept parse (`KeptParse` `Bind`) where a leaf is a hole - so every
reader of `Condition::val`, the window's fold and the key descents among
them, reads a literal and nothing downstream changes. The value is
`int64`, overflow and a division by zero refused `OutOfRange` and
`InvalidArgument` at the operator's byte; a leaf that is not an integer
(a string, a numeric, `NULL`) is refused `NotImplemented` at its byte.
Typed against the column then as a written integer literal is. `/`
truncates toward zero and `%` takes the dividend's sign; `INT64_MIN / -1`
is `OutOfRange` and `INT64_MIN % -1` is 0, neither computed by the
machine's division. **The folded literal stands at the root operator's
byte, never a hole's**: a kept chain rebinds a literal at a hole's byte
that equals the hole's value (`exec/kept_chain.cpp`), so `? % 1000` bound
5 would be rebound to the next execution's raw value; at the operator's
byte the expression's holes are found in no key operand and no chain is
kept. A signed literal after an operand is a minus and its magnitude
(BJ-Q9). `ARG(k)` of a plan's rule counts the expression's literals as
written, not its value. **At registration** a body statement is compiled
with placeholders (`1` for an integer name, `0` for a decimal): a fold the
placeholders overflow or divide by zero is not refused there, the
statement being left to the call; a decimal name inside arithmetic is
refused at the call (`known-gaps.md`). This is
(a) with its operands integers: the decimal and date arithmetic of a `SET`
value is not taken up, and nothing in Delivery needs it.

EA-R1 `[quiet-wrong]`: a kept parse's bind and its bound text's parse
fold the same tree with one evaluator, so they answer one value or one
refusal.

### 3.4 G4 - the written rows' sum carried (Q4 (a))

`UPDATE ... RETURNING SUM(<column>) INTO $amt`: the body's parse blanks
`SUM(` and `)` out of the statement's text byte for byte, as it blanks
`INTO`, so the statement run is `RETURNING <column>` and its every written
row reaches `CarrySink`; the sink sums the column over the rows. **Zero
rows are no row** (GB-Q6): the engine's `SUM` of no rows is `NULL`
(`aggregate.md`), and a carried name is never `NULL`, so the call is
refused `NotFound` - or, under `OPTIONAL`, the name is left unbound. The
column is an integer column (`int8` to `int64`), `NOT NULL`; the carried
name is `int64` whatever the column's width, at registration and at the
call, and an overflow is refused `OutOfRange`. One item, the
`SUM`, and only on an `UPDATE`; GB-R2's one-row proof is not asked of it,
since a sum is one value over any number of rows. R1: the rows summed are
the call's own versions, read back after the write. A decimal column and
any other aggregate are refused `NotImplemented`.

### 3.5 The body (Q5 (a))

Per district `d` of warehouse `$w` (five statements, three names; ten
districts 50 statements and 30 names, inside 64 and 32):

```sql
SELECT no_key INTO $ok1 OPTIONAL FROM oc_new_order
  WHERE no_key >= ($w * 100 + 1) * 10000000 AND no_key <= ($w * 100 + 1) * 10000000 + 9999999
  ORDER BY no_key LIMIT 1 FOR UPDATE;
DELETE FROM oc_new_order WHERE no_key = $ok1;
UPDATE oc_orders SET o_carrier_id = $car WHERE o_key = $ok1 RETURNING o_c_key INTO $c1;
UPDATE oc_order_line SET ol_delivery_d = 3000000
  WHERE ol_key >= $ok1 * 100 AND ol_key <= $ok1 * 100 + 99 RETURNING SUM(ol_amount) INTO $amt1;
UPDATE oc_customer SET c_balance = c_balance + $amt1, c_delivery_cnt = c_delivery_cnt + 1
  WHERE c_key = $c1;
```

## 4. H2 on paper `[design]`

Two calls of one district on two cores, A first. A's locking read claims
the window's first row `r` (`U`) and deletes it. B's walk meets `r`: its
version on the page is A's undecided delete, so `Qualify` parks B on A
(`walk.parked_on_row`) before B claims anything; B's statement is re-run
whole at A's decide (`DispatchAsync`, `txn.md` §5). A commits: B's re-run
reads `r` deleted and not qualifying, walks on, and claims the next order,
or none and binds nothing (G2). A rolls back: B's re-run claims `r`. In
neither case is B refused for this race, and `r` is delivered once.
**What is left is `txn.md` §5's residue**: a row committed between B's
view and B's claim takes B's one claim-first re-run (EN-S2), and a second
such loss in the same statement is `TxnConflict`, which rolls the whole
call back - a retryable refusal, never a double delivery. Under
`REPEATABLE READ` B's re-run meets a row written after its view and is
refused `TxnConflict` as any writer's would be; the driver runs `READ
COMMITTED`. The rig cell of S1 pins the commit case.

## 4a. The S0 review (critics-developer), applied

C1 the no-window rule and C2 H2's residue (§3.1, §4); C3 the folded
literal's byte, C4 the division rules and the signed literal, C5 the
placeholders at registration (§3.3); C6 zero rows are no row and C7 the
`int64` type (§3.4); C8 a `CHECK` and C9 the last `SELECT` over an
unbound name refused at registration (§3.2). The review's reading that
the key arms do meet rows in key order corrected §3.1's reason. Rejected:
dropping the ` skipped=<k>` reply token - the driver counts skipped
districts (TPC-C 2.7.4.2) from it. Not taken: a static closure at
registration beyond the two refusals above - the call's "is it bound"
test is the closure (the review's own reading).

## 5. What S0 leaves to the stages

- S1: §3.1 and the rig cell (H2).
- S2: §3.2 and a cell of the skipped set (R2).
- S3: §3.3.
- S4: §3.4 and its cell (R1).
- S5: §3.5 as a suite cell, each order delivered once on two cores.
