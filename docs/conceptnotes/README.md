# `docs/conceptnotes/`

**Concept notes.** Opened 2026-09-08 on the operator's word, with CN-1, as
`docs/blueprint/`; renamed `docs/conceptnotes/` on 2026-09-26 on the
operator's word.

A concept note is what a plan is not and what a spec is not: an idea recorded
with its reasoning, its boundaries and the decisions it leaves open,
before anything is built and possibly before anything ever is. It opens no
stage, gates nothing, and licenses no code.

One rule, and it is the reason this bucket is separate from the other three
buckets under `docs/`:

- **`docs/spec/`** states what is built. **`docs/rules/`** states what
  holds everywhere. **`docs/inflight/`** states what is missing from what
  is built. **`docs/conceptnotes/`** states what has not been decided to
  build at all. A reader who cannot tell which of the four they are in
  will read a concept as a contract.

So every file here carries, in its own header: a **status line** saying it
is a concept, the **claim tags** its sentences run under (`[operator]`,
`[source-read]` with `path:line`, `[design]`, `[measured]` — a concept
note usually has none of the last), the **commit** it was written against,
and a section listing **what it does not license**. A note whose claims
are not separable into those tags is not ready to be filed.

**A note is not amended into truth.** When the tree moves past it, the
note stays as written and its header's commit is what makes that legible;
what changes is a marked answer beside the open item, the way CN-1 §8
carries the operator's choice of this directory. When a note is taken up,
the work order cites it and the note says so — the work order is then the
authority and the note is history.

| note | subject | status |
|---|---|---|
| `cn1-agent-operable-optimization-surface.md` | An external agent as an ordinary SQL client, and the levers a database would have to expose for a machine operator to drive it safely | CONCEPT; three operator decisions open and one answered by CLA's proposal alone (§8); a measurement gate, not discharged, before the rest is built; its `WARM` row was taken up by IO-AE-001, built, measured and withdrawn (§7) |
| `cn2-loose-foreign-keys-and-tuple-completeness.md` | Loose foreign keys, and a completeness verdict over a tuple's references | CONCEPT; four operator answers recorded (§4), the rest open in §8 |
| `cn3-supersede-and-chain-id-succession.md` | Retiring a tuple and chaining a successor to it, over issue-once ids | CONCEPT; operator decision record in §11, seven decisions open in §10; ordered after CN-2 |
| `cn4-transition-constraints.md` | A column's allowed state changes — initial states, `old => new` edges, deletable states — as a row-local constraint | **[open]** and built (`docs/spec/transition.md`): taken up by `instructions/v3.2.0/workorder-bv-transition-constraints.md` (BV), which marks §8; re-read in §9: `PURGE` triggered T11 |
| `cn5-commit-outcome-and-idempotency.md` | A client-chosen token the commit record carries, answering both "did it commit?" and "run this at most once" | CONCEPT; ten operator decisions open |
| `cn6-in-engine-cache-relations.md` | A typed, unlogged, TTL-bearing relation under the ordinary MVCC, read by `GET` inside SQL | CONCEPT; eleven operator decisions open (§8) |
| `cn7-delta-verbs.md` | `INC` / `DEC` as SQL on every numeric column, with the value returned; revised for BJ's `SET` expressions | CONCEPT; O1-O9 open (§8) |
| `cn8-enforcement-mode.md` | `ENFORCE \| OBSERVE` on every declared invariant, the assertion arm first | CONCEPT; nine operator decisions open (§8) |
| `cn9-dedicated-mirrored-wal-device.md` | `wal_dir` on its own pair of PLP NVMe drives in md RAID1, for a KDS appliance, and the five properties of the WAL as built that bound it | CONCEPT; five operator decisions open (§9); O3 answered, C1–C5 recorded under `docs/inflight/` |
| `cn10-unbounded-sessions-bounded-transactions.md` | Logical connections bounded only by the OS, open transactions admitted by a per-core queue, sessions moved between cores at a transaction boundary — Oracle's shared server and active session pool on a thread-per-core engine | CONCEPT; nine operator decisions open (§9); the portal-idle defect it found is fixed |
| `cn11-templated-transaction.md` | One call is one transaction: a declared, parameterised straight-line body invoked by `CALL`, with a positional `CHECK` whose failure aborts the call, and the hold rule that keeps a passed `CHECK` true at commit | CONCEPT; ten operator decisions open (§9), O10 the one it cannot proceed without |
| `cn12-read-resumed-by-key.md` | A read resumed by key - "after tuple key `k`, `n` rows" - under a snapshot the client carries, and the `SnapshotTooOld` contract it would have to change | CONCEPT; four operator decisions open (§7); asked for by DJ-Q11 (a) |

The status cells with their dates: `git show 005c4a04:docs/conceptnotes/README.md`.
