# FQ-S0 - what a templated transaction's kept form could remove

Measured 2026-11-30 at `v3.5.3-21-g92c3b296d` on `wf-fq`, the bench added in
the same stage (`bench/template_premise_bench.cpp`). Work order:
`instructions/v3.2.0/workorder-fq-templated-transaction.md` §6, FQ-S0.

## The cell

- **Build**: `build-release` (`CMAKE_BUILD_TYPE=Release`, `KDS_BUILD_BENCH=ON`)
  at the measured commit plus the stage's uncommitted bench file. Run from a
  copy, `$HOME/bench-runs/fq-s0/kds_template_premise_bench` (sha256
  `42df523751a1f17e...`). Rule 3 met. The review's two simplifications (a function
  pointer for `std::function`, a `void` compile helper) came after the run
  and change no timed code path.
- **In-process, one core**: `CommandDispatcher::Dispatch` over an
  `InMemoryPageStore`, no log, no clock, no wire, `durability = relaxed`.
  Rule 2 (a data file) and rule 5 (a port) do not apply: there is neither.
- **Pinned** to CPU 2 (`taskset -c 2`, a P-core on this hybrid host).
- **Host load** (`/proc/loadavg`) 2.33 1.99 2.31 before and after the
  recorded run (rule 4). Three earlier runs from `build-release` itself, at a
  load of 3.13, agree with it to within 4 % per cell (`$HOME/bench-runs/fq-s0/run1-3.md`).
- **Shape**: median of 5 runs of 10,000 statements each, ns per statement,
  the minimum beside it. Relations: `fq_acct` (2,000 rows, btree, an index on
  `sym`, one row a value), `fq_owner` (200 rows), `fq_gone` (the rows the
  delete consumes), `fq_log` (the insert's target).
- **Time spent**: the release build (not timed, inside the 20-minute
  stage budget) and four runs of under 1 min each. No hold.

## Results

`parse`: `parser::Parser::Parse` (lex, parse, fingerprint). `compile`: the
compile proper on a parsed statement (`exec::Compile`; for an `UPDATE`,
`CompileAssignments` + `CompileWhere`; for a `DELETE`, `CompileWhere`).
`dispatch`: the whole autocommit statement through the dispatcher - parse,
bind, compile, execute, begin, commit. Shares are of `dispatch`.

| kind | statement | parse ns | compile ns | dispatch ns | parse % | compile % | parse+compile % |
|---|---|---|---|---|---|---|---|
| point read | `SELECT * FROM fq_acct WHERE id = k` | 600 (min 595) | 260 (min 258) | 2087 (min 2080) | 28.8 | 12.4 | 41.2 |
| index read | `... WHERE sym = k` | 600 (min 597) | 339 (min 339) | 2929 (min 2913) | 20.5 | 11.6 | 32.1 |
| key join | `fq_owner JOIN fq_acct ON a.id = o.acct WHERE o.id = k` | 1295 (min 1293) | 592 (min 589) | 3531 (min 3523) | 36.7 | 16.8 | 53.4 |
| keyed update | `UPDATE ... SET bal = bal + 1 WHERE id = k` | 730 (min 729) | 198 (min 196) | 2433 (min 2423) | 30.0 | 8.2 | 38.2 |
| index update | `UPDATE ... SET bal = bal - 1 WHERE sym = k` | 733 (min 732) | 197 (min 197) | 3241 (min 3238) | 22.6 | 6.1 | 28.7 |
| keyed delete | `DELETE FROM fq_gone WHERE id = k` | 473 (min 471) | 77 (min 76) | 1727 (min 1725) | 27.4 | 4.5 | 31.8 |
| insert values | `INSERT INTO fq_log VALUES (...)` | 443 (min 440) | not separable | 1485 (min 1478) | 29.8 | - | - |

## Round trips per transaction now (census of the scenario drivers)

- `tools/scenario0_stockmarket.py` with `--txn` (`:654-690`): a trade is
  `BEGIN`, four statements, `COMMIT` - **6 round trips**.
- `tools/scenario2_freight.py` (`:615-640`, `:807-934`): a booking is
  `BEGIN`, eight statements, `COMMIT` - **10 round trips** - with two checks
  made by the client between statements 4 and 5. Those checks are what
  `CHECK` (FQ-S4, CN-11 O10) would move to the server; without it a template
  can hold statements 5 to 8 and the commit, not the whole booking.
- `scenario1`, `scenario3` and `scenario4` group a load or an arm in
  `BEGIN`/`COMMIT` and have no business transaction a template would
  replace.

## What this says about the engine

1. **The parse is the larger share and it is already removable**: 20 % to
   37 % of the in-process statement. EA keeps a named statement's parse
   (`protocol.md` §5), so against named statements pipelined in one
   transaction - §7's baseline - a template's kept parse removes nothing
   new. What it does remove is the parse of the unnamed statement.
2. **The compile proper is 4.5 % to 16.8 % of the server's statement**, the
   reads the larger: a join 16.8 %, a point read 12.4 %, an index read
   11.6 %, the writes 8.2 % (keyed update), 6.1 % (index update) and 4.5 %
   (keyed delete). This is what FQ-S3's compiled forms could remove at most,
   before the cost of copying and patching a kept form. **Against named
   statements the point read's share is gone already**: EU P3-K keeps a
   named `SELECT` of tuple key descents alone and serves a copy with its
   holes patched (`include/kds/exec/kept_chain.hpp:15-20`, `protocol.md`
   §5), so, as with the parse, a template adds nothing there over §7's
   baseline but the kept form's instance scope.
3. **Against a client's latency the compile is small, against the server's
   CPU it is not.** CX-S6 set its line (5 %) against the client's p50, where
   a Python client's 33 to 36 µs dwarfs a 2 to 4 µs statement, and built
   nothing. A template call removes the wire per statement, so its cost is
   one round trip plus the statements' server time; on a saturated core the
   server's CPU is the throughput and the compile is that share of it.
4. **The round trip is the larger lever**: a call removes 5 of 6 round
   trips for scenario 0's trade, at a cost per round trip (tens of µs) an
   order above any compile here.

5. **The method understates the compile, so the borderline kinds are not
   decided here.** CX-S6 §8
   (`bench/v3.4.12/results-cx-s6-compile-share-v3.4.12-112-g9712f5f0.md`)
   found an in-process hot loop understates the in-server compile by 1.5x
   to 2x. The index update (6.1 %) and the keyed delete (4.5 %) are inside
   that error; EU-S0's in-server, scenario-based figures
   (`bench/v3.5.1/results-eu-s0-premise-v3.5.1-128-gfe3cc190f.md` §1, §2:
   `CompileWhere` 2 % to 7 % of a write's CPU, `exec::Compile` 15.0 % of a
   `SELECT`'s pooled) agree in order and are the scenario figures this
   stage cites rather than re-runs. These figures order FQ-S3's kinds; an
   in-server measurement decides each one (the order's §6.1).

## Not measured

The wire and the frame; the log's append and sync; the name resolution's
read view (the compile here passes none); cold caches (each loop runs back
to back); more than one core; an `INSERT`'s compile, which is not separable
from its dispatch without an instrumented probe (FQ-S3 measures it before
building its kind); the cost of copying and patching a kept form, which is
FQ-S3's to measure against the compile it replaces; the bind apart from
the compile (EU-S0's P2, under 2.1 %); a kept parse's materialisation
(EU-S0: 3.4 % to 11.3 % of a write's CPU). `dispatch` also renders the
newline protocol's text reply, which a KWP row batch does not, so every
share here is slightly low.
