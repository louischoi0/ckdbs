# IMP — improvement proposals from workload runs

A register of **numbered improvement proposals** (`IMP-nnn`): a limit or a
cost the engine showed when an outside workload was written against it, with
the evidence, the change proposed and its trade-off. Nothing here is built
and nothing here is decided: a proposal opens no stage and licenses no code.
When the operator takes one up, a work order under `instructions/<version>/`
cites it and becomes the authority, and the entry's status says so.

## How it differs from the two neighbours

| | `CIP/` (`OPT-nnn`) | `docs/conceptnotes/` (`CN-nn`) | `IMP/` (`IMP-nnn`) |
|---|---|---|---|
| starts from | a hot path a profile measured | an idea | a workload that hit a limit or a cost |
| the change | local, provable, no new surface; **built** on its own branch and measured A/B by the role that cut it | a concept with its boundaries and open decisions | a change to a surface or a bound, possibly touching a decided rule; **not built** |
| decides | nothing beyond its own branch | nothing | nothing |
| evidence | the A/B result in the entry's directory | reasoning | the workload's run, the probe, the source lines |

A proposal here may later yield a CIP entry (when the change turns out to
be local) or a concept note (when it opens a design question larger than
the limit that exposed it).

## What an entry carries

1. **Number and title** — `IMP-nnn`, one line naming the limit or the cost.
2. **Observed** — what the workload did and what the engine answered, each
   claim tagged (`[source-read]` with `path:line`, `[measured]` with the
   file, `[assumed]`), and the commit it was true of.
3. **Why it matters** — the statement shape or transaction the workload
   serves that the limit blocks or makes cost, with the workaround the
   client was driven to.
4. **Proposal** — the change, with the alternatives considered.
5. **Pros / cons.**
6. **Consistency** — which hard invariant, spec rule or marked decision the
   change touches; where it reopens a marked decision, the decision is
   named and the proposal does not pick it.
7. **How to verify** — the measurement or test that would show the change
   did what it says.
8. **Status** — `proposed`, `taken up (<work order>)`, `declined (<ruling>)`.

## Status

| # | Title | Source | State |
|---|---|---|---|
| [IMP-001](IMP-001-template-bounds/proposal.md) | A template's 16 parameters and 8,144-byte row cannot hold a 15-line TPC-C NewOrder | db-perf-archive OLTP-C, 2026-12-02 | proposed |
| [IMP-002](IMP-002-dml-where-expression-key/proposal.md) | An UPDATE's or DELETE's WHERE takes no expression, so every key is its own parameter | db-perf-archive OLTP-C, 2026-12-02 | proposed |
| [IMP-003](IMP-003-call-over-kwp/proposal.md) | A CALL over KWP is a literal re-parse, and a session holds 64 named statements | db-perf-archive OLTP-C, 2026-12-02 | proposed |
| [IMP-004](IMP-004-body-reads-unlocked-rows/proposal.md) | A body cannot read a row it does not lock, so the client reads it before the call | db-perf-archive OLTP-C, 2026-12-02 | proposed |
| [IMP-005](IMP-005-computed-key-bounds/proposal.md) | A key bound computed from a scalar subquery or a cast parameter is not used as a key bound | db-perf-archive OLTP-C, 2026-12-02 | proposed |
| [IMP-006](IMP-006-commit-wait-beside-data/proposal.md) | A commit released by a log sync beside a data-file sync is not counted, so the data file's share of `commit.wal_flush` can only be estimated | db-perf-archive OLTP-C C02, 2026-12-07 | proposed |

## The workload behind IMP-001..005

db-perf-archive's OLTP-C driver (TPC-C transaction behaviour, unaudited)
gained `--templates off|only|mixed` on 2026-12-02: each transaction type is
sent as client statements inside BEGIN/COMMIT or as one `CALL` of a
registered template. Writing the five TPC-C transactions as templates
against `a8d7e3979` (`v3.5.3-291-ga8d7e3979`, Release, `KDS_BUILD_SIM=OFF`)
is what exposed the five limits. The driver's template module as run is
`IMP-001-template-bounds/archive/oltpc-tmpl.rs` (a copy; its home is
db-perf-archive `harness/oltpc/src/tmpl.rs`, uncommitted when this was
written), and the functional runs' driver output is beside it.

**Those runs are functional tests, not measurements**: 2 warehouses, 4
terminals, 30 s, server on E cores 20-23 with `cores = 1`, one run a mode,
on a host shared with other sessions. They show each mode completes with
the consistency conditions holding; no throughput figure from them is a
result under `bench/README.md`.
