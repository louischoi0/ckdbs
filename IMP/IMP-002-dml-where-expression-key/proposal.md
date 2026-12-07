# IMP-002 — An UPDATE's or DELETE's WHERE takes no expression, so every key is its own parameter

Status: **proposed** (2026-12-02). Written against `a8d7e3979`
(`v3.5.3-291-ga8d7e3979`). Nothing decided.

## Observed

- `[source-read]` `src/parser/parser.cpp:3935-3951`
  (`Parser::DeclineDmlWhereExpression`): a WHERE of an UPDATE or DELETE that
  compares a column with an expression is refused `NotImplemented`: "an
  expression in an UPDATE's or DELETE's WHERE is not supported - only a
  SELECT's WHERE reads one". `manual/sql/sql.md` says the same ("no layer
  stands behind an UPDATE's WHERE").
- `[measured]` In a template body, `UPDATE oc_district ... WHERE d_key =
  $h / 1000000` was refused at registration with that message (KDS 15).

## Why it matters

In a template, every key a write finds its row by must be a parameter or a
carried name spelled bare. TPC-C's keys are arithmetic over the
transaction's inputs - `s_key = w × 10^6 + i`, `d_key = w × 100 + d` in the
driver's schema - and the client cannot pass `w` and `i` and let the body
compose the key. So a NewOrder spends one of its 16 parameters per stock key
(IMP-001), and everything else about a line has to be packed into text.

The same holds outside templates: a client cannot write `UPDATE t SET ...
WHERE id = ? + 1`, and a statement whose key is `$a * 100 + $b` must be
computed client-side.

## Proposal

Admit, in an UPDATE's and a DELETE's WHERE, **a key compared with an
expression that reads no column**: parameters, carried names, literals,
arithmetic and casts. Fold it once per execution (it reads no row), then
choose the access path with the folded value exactly as for a literal - the
`exec::WriteKeyOf` / `exec::WriteIndexKeyOf` test sees a value. An
expression that reads a column stays refused.

Alternative: the same rule only inside template bodies (where the
registration compile already types each statement with placeholder
values), leaving client statements as they are.

## Pros / cons

- Pros: a body takes `w`, `d`, `i` as parameters and composes keys; per
  line the stock key stops costing a parameter of its own. With IMP-001 (1)
  a 15-line NewOrder becomes `w, d, c + 3 a line` without packing. A
  template's stored plan (§4b) still applies: the access path is chosen
  from the folded value, so `PLAN (ACCESS ... TUPLE_KEY)` stays derivable.
- Cons: the parser's DML WHERE grammar grows; a folded expression that
  overflows or divides by zero must refuse at execution with its byte, as
  a SET value's does. GB-R2's "names one row" proof at registration must
  accept "the tuple key equals an expression of parameters" as one row.

## Consistency

- GB-R2 (a carrying statement names one row) - the proof extends, the rule
  stands.
- No storage or WAL change; the write path receives a key value as today.

## How to verify

A unit test per form (key = parameter arithmetic, key = carried name
arithmetic, key = column expression still refused); then register a
NewOrder body taking `w`, `d`, and `(i, supply_w, qty)` per line and compare
its parameter count and server time with the packed form.
