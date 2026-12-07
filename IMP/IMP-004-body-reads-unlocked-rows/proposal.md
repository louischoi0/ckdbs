# IMP-004 — A body cannot read a row it does not lock, so the client reads it before the call

Status: **proposed** (2026-12-02). Written against `a8d7e3979`
(`v3.5.3-291-ga8d7e3979`). Nothing decided; it reopens a marked rule
(GB-R1) and leaves the choice to the operator.

## Observed

Four rules together leave a body no way to read a value from a row it does
not write:

- `[source-read]` `docs/spec/template.md` §4a GB-R1: `SELECT ... INTO`
  without `FOR UPDATE` is refused `Unsupported` (`[quiet-wrong]`: a value
  read under a snapshot may be written over before the call writes from
  it).
- `[source-read]` §2: a `SELECT` that carries nothing must be the body's
  last statement.
- `[source-read]` `src/exec/set_expr.cpp:1156`: a subquery in a `VALUES`
  value is refused, "a subquery in a SET value needs a statement to run it".
- `[source-read]` `src/server/command_dispatcher.cpp:4030-4045`: a carried
  name read by a statement that keeps no parse (a join `SELECT`, an `UPDATE`
  whose `SET` holds a subquery) is refused at registration.
- `[measured]` Each refusal hit while writing TPC-C as templates: an
  order-line amount from the item's price (`VALUES (... $q * (SELECT i_price
  ...))`), the NewOrder terminal output joined over warehouse, district and
  customer reading `$dtax`, and a Delivery customer update keyed by a carried
  `$ck` with a `SUM` subquery in its `SET`.

## Why it matters

What the driver does instead is read those values **before** the call, as
autocommit statements outside the transaction: the items' prices (ITEM is
never written), W_TAX and the customer's discount, last name and credit
(never written), the customer found by last name (names are never
written), and for Delivery the oldest undelivered order, its customer and
its lines' sum (guarded inside the body by `FOR UPDATE` on the NEW-ORDER row
and a `CHECK` that the order's customer is the one read).

In the `mixed` functional run that is **96,034 pre-reads for 16,195
calls**, about 6 round trips a call; a NewOrder is `lines + 2` reads and one
call. The round trips a template exists to remove come back as reads. The
values are safe only because TPC-C's schema makes those columns immutable -
knowledge the client has and the engine cannot check.

## Proposal

Options, none picked:

1. **A non-locking carried read whose name only reaches the call's
   output or a `CHECK`**: `SELECT ... INTO $x FROM ... ` (no `FOR UPDATE`)
   admitted when no write of the body reads `$x`. GB-R1's hazard is "the
   call writes from a value another transaction overwrote"; a value that
   is only returned or checked has no write to corrupt. Covers W_TAX and the
   customer output, not the item price.
2. **A scalar subquery in `VALUES`**, run once before the row is placed as
   in `SET` (BJ's rule): `VALUES (..., $q * (SELECT i_price FROM oc_item
   WHERE i_id = $i), ...)`. Covers the item price: the value is read in the
   statement that writes from it, at the statement's snapshot, which is
   what an explicit transaction's INSERT ... SELECT does today.
3. **Carried names in forms that keep no parse**, by binding the carried
   value into the query layer's bound text as a typed literal with GB-R4's
   guarantees (never text that re-lexes differently). Covers the Delivery
   customer update.
4. **A declared read-only column or relation** (`oc_item` is never
   written): a carried read from it needs no lock. A new catalog property;
   the largest change.

## Pros / cons

- (1) Pros: smallest; GB-R1's reason does not apply to a value no write
  reads. Cons: "no write reads `$x`" is a dataflow check over the body at
  registration.
- (2) Pros: the TPC-C item price, the common "price at order time" shape.
  Cons: the INSERT's compile grows a subquery runner (BJ has one for SET).
- (3) Pros: removes a class of registration refusals. Cons: the
  `[quiet-wrong]` GB-R4 guarantee must be re-proved for the query layer.
- (4) Pros: the most general. Cons: a new invariant to enforce on every
  write path.

## Consistency

GB-R1 and GB-R4 are marked decisions (GB, 2026-12-01). (1) and (2) keep
GB-R1's guarantee - no body write consumes an unlocked read - but reopen its
wording; (3) and (4) reopen it outright. The operator rules.

## How to verify

For each option admitted: the db-perf-archive driver's `pre_reads` count per
call in `--templates mixed` (today ~6), and a test that a concurrent writer
of the unlocked row cannot change what the body writes (option 2: the
INSERT's snapshot; option 1: no write consumes the value).
