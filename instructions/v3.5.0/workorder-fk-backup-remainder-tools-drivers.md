# Work order FK - backup's remainder, the tools and the scenario drivers

Status: **WRITTEN 2026-11-29, not opened** (`raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 15 of the seventeen written on that word;
`known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FK-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Testing", "Placement per
transaction (BL)", "Backup and restore (BR)", "The advisory optimizer, in
the background (CA)"; `instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FK is

Kind: operations and measurement tooling; no engine path.

What is outside the engine and still shapes what is claimed about it. ED
takes four of BR's unbuilt items and EJ explores the standby; an
object-storage target, a parallel copy, concurrent backups and a logical
dump are named by nobody. The archive's bound exists only where an operator
set it; the LVM reference script has never been run; the archive costs wide
inserts up to 29 % on a shared device. On the measurement side: the scenario
drivers' client is not equal to the PostgreSQL twin's in three parts,
scenario 2's `--verify` fails 8 % to 12 % of its I1 checks in every arm
including the base, the tools that pin a session measure the balancer
instead, and two drivers still describe the old heap.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

7 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-011 | 133 | Testing | A scenario driver's latency is the engine's plus a Python client's, and three parts of the client's are still not equal to the PostgreSQL twin's | fix | FK-S1 |
| KG-030 | 380 | Testing | Two drivers' text still describes the old heap | fix | FK-S1 |
| KG-102 | 1646 | Placement per transaction (BL) | Tools that pin a session by reconnecting until `SHOW META` names a core | fix | FK-S1 |
| KG-148 | 2069 | Backup and restore (BR) | The LVM reference script is not run here | fix | FK-S2 |
| KG-149 | 2071 | Backup and restore (BR) | A hung `archive_command` is bounded only where an operator set the bound | mark | FK-S2 |
| KG-151 | 2088 | Backup and restore (BR) | What BR costs when on | measure | FK-S2 |
| KG-188 | 2386 | The advisory optimizer, in the background (CA) | Scenario 2's `--verify` reports 8-12 % failed I1 checks in every arm, the base included | fix | FK-S1 |

## 2. Rules

- **FK-R1.** The tools stay on Python's standard library (DS-R5); the Rust
  harness is EO's.
- **FK-R2.** A driver's change moves no existing series under `bench/`
  without a new series name (`bench/README.md`).
- **FK-R3.** A verification that fails in the base arm is a defect of the
  verifier or of the engine, and is not left as noise.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FK-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FK-Q0 | Is FK opened, and with what scope? | the verifier and the drivers first (S1), since every other order's close reads them | (b) whole | - |
| FK-Q1 | Scenario 2's failing I1 checks (KG-188). | diagnosed before any other order of this set closes on scenario 2: if the engine admits what I1 forbids it is an EX entry and is moved there | - | - |
| FK-Q2 | A way to hold a session's core (KG-102). | a test-only connection option the balancer honours, refused on a server not started for benchmarks | (b) the tools rewritten to read placement; (c) a setting that turns the balancer off | - |
| FK-Q3 | `archive_command_timeout_s`'s default (KG-149). | the operator's: DS-R3 left it off | - | - |
| FK-Q4 | BR's four unowned unbuilt items (the rest of KG-142). | named in `backup.md` as not built; a logical dump proposed as the first if any is marked | - | - |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FK-S0** | the entries re-read; scenario 2's `--verify` run at the opening commit and at `v3.5.1` | all of §1 | the failing checks listed |
| **FK-S1** | the verifier and the drivers | KG-011, KG-030, KG-102, KG-188 | FK-Q1, FK-Q2 marked; the EF host's equal-client figures re-read |
| **FK-S2** | backup's operations | KG-148, KG-149, KG-151 | the LVM script run on a host that grants root, or stated as never run; FK-Q3 marked |
| **FK-S3** | the close | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FK does not do

- It builds nothing ED or EJ names.
- It writes no new scenario.

## 6. What must be met first, and what waits for it

**Before FK**: EW-S1. ED should be met before S2, so that the backup's
constants are measured once.

**FK before**: FM (a cost is located with drivers whose client is known) and
every close that reads scenario 2.

## 7. Stage log (CLA, appended as stages land)

Nothing has landed.
