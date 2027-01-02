# Brief for every reader of AUDIT_001

Tree: `/home/ukjin/workspaces/ckdbs/.claude/worktrees/audit-whole-engine`, commit `08b0c1efe`
(`v3.7.12`). KDS, a userspace OLTP storage engine in C++20 (coroutines,
thread-per-core reactors, one shared buffer pool, one WAL stream).
`CLAUDE.md` is the map; `docs/spec/` is the contract.

## Task

Read EVERY line of your slice (`slices/<slice>.txt`, `path:first-last` per
row), in order, in chunks (`sed -n` or Read with offset/limit). Do not sample
and do not stop at a grep. Then reason about it, following callers and callees
outside the slice as far as a claim needs. Report through five lenses:

1. **dead** - unreachable paths; functions, members, settings, enumerators,
   record kinds or counters with no production caller (a caller only under
   `tests/`, `sim/`, `tools/` or `fuzz/` is "test-only": say so); and
   features that work but cost more than they earn and would be better removed
   (state the cost carried and what is lost).
2. **quiet-wrong** - any path that returns a wrong result, loses or duplicates
   a row, breaks durability or isolation, or accepts what it does not
   enforce, WITHOUT raising an error. The most valuable lens: spend the most
   reasoning here. Look for: state read before a suspension point and used
   after it; a latch or pin dropped and a fact kept; integer overflow and
   narrowing; NULL three-valued logic; a cache not invalidated; an error
   swallowed; an early return that skips cleanup; ordering against the WAL;
   atomics with too weak an order; two sites that must agree and do not.
3. **perf** - work on a hot path that can be removed or made cheaper
   (allocations, copies, repeated lookups, clock reads, latches, O(n^2)).
   The weights are read 45, update 25, insert 20, delete 10.
4. **scaling** - what stops throughput rising with cores: instance-wide
   latches and atomics written per statement, shared cache lines, false
   sharing, work pinned to core 0, loops over every core or every live
   transaction, skewed placement.
5. **risk** - crashes, UB, data races, leaks, unbounded memory, a hang or a
   stall, a DoS, a misleading error, an operational hazard, a spec the code
   contradicts, or a concrete design improvement to the engine.

## Rules of evidence

- Read-only. Do not edit, build, run, commit or start a server. Write only
  your findings file. No sub-agents.
- Every claim carries `path:line` you actually read, and a concrete failure
  scenario: initial state, steps or interleaving, wrong outcome. For perf and
  scaling, say per what (statement, row, commit) the cost is paid. Never
  invent a measured figure.
- Before writing a finding, TRY TO REFUTE IT: look for the guard upstream, the
  comment that explains it, the spec sentence that admits it. Drop it if
  refuted. State what you checked. Give confidence high/medium/low, where high
  means every link of the scenario was read in code.
- Check whether it is already recorded: grep `docs/inflight/known-gaps.md`,
  `docs/inflight/bugs/`, `docs/pending/` (earlier audits F1-F32, G1-G66,
  H1-H117) and `docs/spec/`. A recorded item still true in the tree may be
  reported in one line under "Recorded and still open" with its id; do not
  write it up as new.
- No minimum and no quota: zero findings in a lens is a valid result. Style,
  naming and missing comments are not findings.
- Code comments and documents are evidence of intent, not proof of behaviour.

## Output

Write `findings/<slice>.md`, in English:

- `## Coverage` - the ranges read in full, and any not read, honestly.
- `## Findings` - most severe first, each:
  `### <slice number>-<n>. <one-sentence claim>` then lines `Lens:`,
  `Severity:` (critical/high/medium/low), `Confidence:`, `Where:`,
  `Scenario:`, `Checked:`, `Proposal:` (fix, and its trade-off).
- `## Recorded and still open` - one line each.
- `## Checked and sound` - at most ten lines: the risky things you tested and
  found correct.

Save the file part-way (append as you go) so an interruption loses little.
Your final message: at most 25 lines - one line per finding (number, lens,
severity, confidence, claim), then the coverage in one line. Do not repeat
the file's contents.

## Mechanical dead-code candidates

`mechanical-dead-candidates.md` lists functions the linker drops from
`kds_server`. Use it for the dead lens in your slice: say which are only test
seams (fine, skip them) and which are real dead weight.
