# IMP-005 — A key bound computed from a scalar subquery or a cast parameter is not used as a key bound

Status: **proposed** (2026-12-02). Written against `a8d7e3979`
(`v3.5.3-291-ga8d7e3979`). Nothing decided. **The cause is unverified**:
the figures below are timings, not plans.

## Observed

On 1 warehouse (oc_order_line ≈ 300,000 rows, oc_stock 100,000), server
alone on E cores 20-23, `cores = 1`, timed through a one-shot client
process (process start included in every figure):

| statement | time |
|---|---|
| TPC-C StockLevel join, `ol_key` bounds as literals | 0.00 s ×2 |
| the same join with `ol_key >= ((SELECT d_next_o_id FROM oc_district WHERE d_key = 101) - 20 + 1010000000) * 100` and its upper twin, as a template body (`CALL oc_sl`) | 0.41, 0.31, 0.31 s |
| OrderStatus as one SELECT over customer, orders, order_line with `o_key = (SELECT MAX(o_key) ...)` and `ol_key` bounds from the same subquery × 100 | 1.73, 1.14, 1.49 s |

- `[measured]` In the OLTP-C functional run, a NewOrder body whose last
  statement was `SELECT ... FROM oc_warehouse, oc_district, oc_customer
  WHERE w_id = CAST(SUBSTRING($v, 14, 6) AS int64) AND d_key = $dk AND
  c_key = CAST(SUBSTRING($v, 1, 12) AS int64)` ran the CALLs at **286 ms
  a call** of server time on average (`sys.statement_stats`, kind `OTHER`,
  612 calls, 2 warehouses, 4 terminals on one reactor; a call's time is
  timed whole, so it includes parks behind other calls). With that SELECT
  removed, the later 19,067 calls averaged about 5 ms (derived: the row's
  cumulative 271.4 s over 19,679 calls less the first 612 calls' 174.9 s;
  `sys.statement_stats` was not reset between runs).
- `[source-read]` `docs/spec/template.md` §4b: a `SELECT` the query layer
  answers stores no plan and is planned at each call.

`[assumed]`: in each case the bound or key is an expression the access-path
choice does not fold to a value, so the relation is walked (or the join's
inner side scanned per outer row) instead of descended. Checking this needs
`ANALYZE <statement>` on each form; `ANALYZE` of the OrderStatus form was
refused at parse ("unexpected token ','" at byte 156, the comma-join list),
so it was not read.

## Why it matters

A key bound computed from another row - the district's next order id for
StockLevel, the customer's latest order for OrderStatus - is how a
single-statement form of a multi-statement read is written. Today the
client must read the bound first and send it as a literal, which is a
second round trip (and in a template, a pre-read outside the call:
IMP-004). The 286 ms case shows the same pattern for a key computed from a
parameter, where nothing but a cast stands between the parameter and the
key.

## Proposal

Before choosing a relation's access path, **fold every bound that reads no
column of the statement's own relations** - a parameter, a carried name, a
cast or arithmetic over them, an uncorrelated scalar subquery - to a value,
once per execution, and choose the path with the folded values as with
literals. An uncorrelated scalar subquery is run once (BJ's rule for SET
values: "run once, before the first row").

## Pros / cons

- Pros: StockLevel and OrderStatus become one statement each with a key
  range; a template body can compute its keys (with IMP-002 for writes).
- Cons: the path is chosen after a subquery runs, so a stored plan (§4b)
  can no longer be fully derived at registration for such a statement; the
  plan cache keys on shape, and a folded bound must not leak into a cached
  plan as a constant.

## Consistency

No hard invariant touched. The planner's caching rules (CX, FO's `PLAN`
clause) must treat a folded bound as a value of this execution only.

## How to verify

First, the cause: `ANALYZE` each form (the StockLevel template body, the
OrderStatus single SELECT written with `JOIN ... ON`, the NewOrder cast-key
SELECT) on the 1-warehouse probe and read the access path. Then, with the
fold built: the three forms within 2× of their literal-bound twins, timed
in-server (`sys.statement_stats`, reset before each form).
