# IMP-003 — A CALL over KWP is a literal re-parse, and a session holds 64 named statements

Status: **proposed** (2026-12-02). Written against `a8d7e3979`
(`v3.5.3-291-ga8d7e3979`). Nothing decided.

## Observed

- `[source-read]` `include/kds/server/kwp_session.hpp:106`
  (`kMaxSessionStatements = 64`) and `src/server/kwp_session.cpp:655-662`:
  a 65th named statement is refused `ResourceExhausted`, "this session
  already holds 64 named statements; close one before parsing another".
- `[source-read]` `docs/spec/template.md:173`: a `CALL` over KWP "is parsed,
  bound and executed as any statement is; a bound value reaches the server
  as the literal the bind substitutes". GB's measurement priced the call's
  head (`ParseTemplateCall`, two binds) at 7.6 % to 9.4 % of the
  dispatcher's span a call
  (`instructions/v3.2.0/workorder-gb-template-read-modify-write.md`, table
  "Against GB-R5's 1 % line").
- `[measured]` The OLTP-C driver prepared one `CALL` per template on each
  connection. NewOrder has one template per (line count, district): 10 × 10
  = 100, because the stock's `s_dist_<d>` column differs by district and a
  body cannot choose a column by value. Beside the transactions' own
  37 named statements, the 27th CALL (`oc_no_l7_d7`) was refused at the
  64-statement bound. The driver now sends
  each NewOrder CALL unnamed (parse + bind + execute in one round trip).

## Why it matters

A template is the engine's answer to "a known OLTP transaction, registered
once" (CN-11), yet calling it by a prepared name buys nothing on the server
- the bound values are spelled back into text and re-parsed - and a
workload with more than about 27 template shapes beside its own
statements cannot keep its calls named at all. A client that pre-registers one template per shape is the pattern the
feature invites.

## Proposal

1. **Bind a CALL's arguments as typed values** into the call's own kept
   parse, as a body statement's holes are (FQ-S3, `parser/kept_parse.hpp`):
   a prepared `CALL name(?, ...)` keeps its parse, each execution binds the
   values, no text is rebuilt. This removes the head's re-parse share GB
   measured.
2. **Make `kMaxSessionStatements` a server setting** (default 64), or count
   a prepared CALL - which holds no compiled form - against a separate,
   larger bound.

## Pros / cons

- (1) Pros: the call head's 7.6-9.4 % share goes toward a bind's cost; a
  prepared CALL becomes worth preparing. Cons: the call's argument checks
  (§4 step 4, "the class is lexical") move from the literal's lexeme to the
  bound value's wire type; `NULL`, `TRUE`, `FALSE` arguments need the same
  treatment as a body statement's (§6 sends those to text).
- (2) Pros: a client with 100+ shapes keeps them named. Cons: per-session
  memory; the 64 bound guards against a client leaking statements, and a
  setting moves that guard to the operator.

## Consistency

- `template.md` §4's refusal order and `[quiet-wrong]` "a literal is placed
  between two spaces" rule exist because of literal substitution; with
  typed binds the latter no longer applies to the call's own arguments,
  and §4's step 4 must be restated for typed values.
- KWP framing is unchanged (C_PARSE/C_BIND as today).

## How to verify

`bench/template_premise_bench.cpp`-style A/B: the same body called through
a prepared CALL with typed binds vs today's substitution; the call head's
share of the dispatcher span, interleaved, Release. For (2), a session that
prepares 150 statements under the setting.
