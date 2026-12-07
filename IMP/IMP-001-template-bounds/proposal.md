# IMP-001 — A template's 16 parameters and 8,144-byte row cannot hold a 15-line TPC-C NewOrder

Status: **proposed** (2026-12-02). Written against `a8d7e3979`
(`v3.5.3-291-ga8d7e3979`). Nothing decided.

## Observed

- `[source-read]` `include/kds/exec/template_catalog.hpp:86-91`: at most 64
  statements, 16 parameters and 32 carried names a body. FQ-Q7 marked the
  body and parameter bounds `[design]`, "provisional until S0"
  (`instructions/v3.2.0/workorder-fq-templated-transaction.md:198`).
- `[source-read]` `include/kds/storage/varheap.hpp:179`: one stored value is
  at most 8,144 bytes (`kMaxValueSize`); the template's row - head, stored
  plans and source - is one value (`docs/spec/template.md` §2, "a head and
  source longer than one var-heap value are refused `NotImplemented`").
- `[measured]` A NewOrder template whose body spelled each line's quantity,
  price and remote flag as `CAST(SUBSTRING($v, at, len) AS int64)` was
  refused at 9 lines: `template declaration of 8152 bytes exceeds the
  8144-byte limit on a single stored value`. Written short (`::int64`, the
  order key carried from the order's `INSERT ... RETURNING`, no spaces),
  14 lines register.

## Why it matters

TPC-C NewOrder has 5 to 15 order lines (2.4.1.3). The per-line writes
(stock UPDATE by key, order-line INSERT) need the stock key as a parameter
of its own (IMP-002), so a body is `district key + packed line data + one
stock key a line` = `n + 2` parameters: **15 lines need 17**. The driver
therefore runs 15-line orders explicit: `explicit_fallback` = 833 of the 8,750
NewOrders in the `mixed` functional run's window (9.5 %; 1/11 = 9.1 % expected).

Even within 16, the body fits only because the client packs every line's
quantity, price and remote flag into one `varchar` and the body unpacks
them with `SUBSTRING(...)::int64` - five times a line. That packing is the
work-around for the parameter bound, and its text is what reaches the
8,144-byte row bound: the row also holds one stored-plan line per keyed
UPDATE (`plans=<k>` lines, §2), 14 of them in the 14-line template.

## Proposal

Pick one of, in order of preference:

1. **Raise the parameter bound to 64** (one per statement at the statement
   bound) and **store the row's source across var-heap overflow** (or keep
   the head and plans in one value and the source in another), so the row
   bound is no longer the body's text. A 15-line NewOrder then needs 17
   parameters and no packing: each line's quantity, price and remote flag
   become typed parameters, and the body loses its `SUBSTRING` arithmetic.
2. **Array parameters**: `l int64[]` with `$l[i]` in a body. One parameter
   per column of lines instead of one per line. Larger change: a new type
   on the wire and in the bind.
3. **Leave the bounds** and document the 14-line ceiling in `template.md`
   §7 as a known shape the bounds exclude.

## Pros / cons

- (1) Pros: removes the packing (client code and the body's parsing cost
  of five casts a line); the bound becomes the statement bound. Cons: a
  `CALL` with 64 literal arguments is a longer text to re-parse at each call
  while CALL is bound by literal substitution (IMP-003); the row format of
  `sys.templates` changes if the source moves to overflow.
- (2) Pros: the shape TPC-C asks for. Cons: a new parameter type; the
  `$l[i]` subscript reaches the parser, the bind and the typing.
- (3) Pros: nothing changes. Cons: the commonest OLTP benchmark's main
  transaction cannot be one call in 1 case of 11.

## Consistency

- FQ-Q7's bounds are a marked decision (adopted under auto gate,
  2026-12-01, "provisional until S0"); a change reopens it and is the
  operator's.
- Moving the source to overflow touches `sys.templates`' row (superblock
  43); a format change needs its own superblock version or a reader that
  takes both rows. No other invariant is touched.

## How to verify

Register `oc_no_l15_d1` (17 parameters, no packing) and run db-perf-archive
`oltpc run --templates mixed` until `explicit_fallback` is 0; compare the
NewOrder call's server time (`sys.statement_stats`, kind `OTHER`) with the
packed 14-line form at equal lines.

## Evidence

`archive/run-{off,mixed,only}.json` (driver output, `templates.counts`),
`archive/check-*.json` (consistency conditions 1-4, all true),
`archive/oltpc-tmpl.rs` (the bodies as registered).
