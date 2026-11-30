# Work order EI - atomic commit across services: whether this engine is a two-phase participant, explored before anything is built

Status: **CLOSED ON PAPER 2026-11-29 on the operator's word, the verdict
not taken** (`raft-marks-2026-11-29.md` §17): the soft delete N rests on
for its one unserved shape is held - "a PostgreSQL-style dead tuple and
vacuum structure is hard to accept" - and the question is
`docs/pending/two-non-compensable-deletes-and-the-soft-delete.md`. EI-S1
and EI-S2 do not run; nothing is built and `txn.md` §9 records no
decision. Opened 2026-11-29 for EI-S0 only, on the operator's standing
go-ahead (go-ahead-achieving-milestone), named with EL
(`raft-marks-2026-11-29.md` §15), on worktree
`ei-atomic-commit-across-services` from `41da315bf`
(`v3.5.1-147-g41da315bf`). EI-Q0 to EI-Q5 are CLA's proposals adopted on
that go-ahead, none the operator's own mark. **EI-S0 ran on paper; its
verdict is N, CLA's proposal**, with one shape beside it that meets EI-Q2
(a)'s letter (§7), and under EI-Q0 (a) the verdict is put to the
operator: EI-S1 does not open, and EI-S2 - `txn.md` §9 stating N as a
decision - waits for the operator's word on the verdict. Written
2026-11-28 on worktree `service-txn-orders` (branch
`worktree-service-txn-orders`) from `72580aa04` (`v3.5.1-6-g72580aa04`) on
the operator's word of 2026-11-28 (`raft-marks-2026-11-28.md` §6, §7). A
`[source-read]` claim with a `path:line` in §0-§6 was read at `72580aa04`;
§7's at `41da315bf`.

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `docs/spec/txn.md` §1, §5, §6, §8; `docs/spec/wal.md` §3, §5.2,
§12; `instructions/v3.0.0/workorder-bp-per-core-residue.md` (BP-R4);
`instructions/v3.0.0/ar0-architecture-revision.md`;
`docs/conceptnotes/cn5-commit-outcome-and-idempotency.md` (CN-5); EJ, EK
and EL, written the same day.

## 0. What EI is

`[operator]` The operator's premise of 2026-11-28: *"kdbs is a DB optimized
for modern software in a microservice environment"*, and from CLA's survey
of the transaction under that premise, *"write milestones for C1, C2, C3
and C8; depending on the case, write them as exploratory or
proof-of-concept milestones"*. C1 is the survey's first constraint: **no
distributed transaction - no two-phase commit, no XA**.

`[source-read]` The premise is the operator's of that day and is in no
document of the tree: `CLAUDE.md` ("What This Project Is") states the
purpose as OLTP for financial systems, settled as CF-Q6 (b), and no file
under `docs/`, `manual/` or `CLAUDE.md` carries the word "microservice"
(`grep -rni microservice`, 0 lines, at `72580aa04`). **It entered the
tree the same day by another session**: `origin/main` at `3aa8a141e`,
merged into this branch at `843484413`, carries a working rule in
`CLAUDE.md` - "a feature is built and improved for the concept KDS is: a
high-performance OLTP engine that guarantees consistency, optimized for
modern software environments such as a microservice architecture", with
"'What This Project Is' bounds the scope". EI rests on the word and that
rule, and moves no purpose statement (EI-Q5).

`[design]` A service that owns its data and must change it together with
another service's has three shapes in the field: a coordinator's two-phase
commit over participants that can **prepare**; a saga of local commits
with compensations; and a local commit that carries a message out with it
(an outbox). The second and third need from a database only what EL (a
commit whose outcome a client can learn, run at most once) and EJ (a feed
of committed changes) explore. **EI asks the one question those two do not
answer: should a transaction of this engine be able to stop between
"cannot fail any more" and "decided", and survive a restart there.** EI's
null hypothesis is **no** (§2, candidate N), and S0 is written to be able
to refute it.

## 1. The tree as read `[source-read]`

- **A prepare existed here and was retired.** `TXN_PREPARE` (27) was "a
  two-phase participant's prepare" of the per-core engine; no build that
  writes superblock 22 appends it, analysis refuses a log carrying one
  `Corruption`, and its number stays assigned so no later kind reuses it
  (`include/kds/wal/record.hpp:164-167`, `:273-278`;
  `src/wal/analysis.cpp:77-82`; `docs/spec/wal.md:51`, `:98`, `:210`;
  BP-R4, `instructions/v3.0.0/workorder-bp-per-core-residue.md:469-478`).
  It was a protocol among the cores of one instance, never a client's:
  AR0 calls its knob `in_doubt_ceiling_ms` (200 ms) "dead once 2PC goes"
  (`instructions/v3.0.0/ar0-architecture-revision.md:273`), and `txn.md`
  §1 records "Prepared contexts - gone at AT-S6 with the protocol that
  prepared one" (`docs/spec/txn.md:87`).
- **Recovery knows three outcomes and no fourth.** Analysis classifies a
  transaction `kWinner`, `kAborted` or `kLoser`
  (`include/kds/wal/analysis.hpp:62-68`), and every loser is rolled back at
  mount before the database is served (`docs/spec/txn.md:1426-1434`).
- **Visibility rests on that undo.** Below the read view's floor an id
  answers "committed" with no lookup, "*only* because an aborted
  transaction's page changes are physically undone ... and, across a
  crash, by recovery's undo phase ... which rolls back every loser before
  the database is served. That is the load-bearing assumption of the
  whole design"; the floor is an id below which every transaction is
  resolved and no id will be issued again (`docs/spec/txn.md:500`,
  `:514-523`).
- **No lock outlives a crash.** "The lock family holds no bit on the page
  (AO-R3: no persisted lock bit, no page bit, no superblock field; a crash
  releases every lock because the loser is rolled back at mount)"
  (`docs/spec/txn.md:825-827`).
- **A transaction is short by scope, and bounded by a sweep with no
  off-switch.** "A transaction completes within 10 seconds; one that
  exceeds 60 seconds may be aborted", the scope from which "every
  retention-sized quantity is derived" (`docs/spec/txn.md:11-18`); the
  sweep rolls back an explicit transaction at `txn_lifetime_ceiling_ms`
  and `0` is refused at startup (`docs/spec/txn.md:20-25`).
- **A transaction is one core's and one instance's.** "No transaction
  touches more than one core" (`docs/spec/txn.md:3`).
- **A commit that fails aborts**, and `TXN_ABORT` is appended with no
  durability wait (`docs/spec/txn.md:1377-1402`); the same passage states
  the one place the engine does not know an outcome it reports (EL's).

## 2. The candidates `[design]`

None is designed past what S0 needs to judge it.

- **N - no prepared state.** A transaction of this engine is decided where
  it commits, as now. Atomicity across services is the client's saga or
  outbox, and the engine's part is EL's token and EJ's feed. Costs
  nothing; leaves a coordinator-based client (XA, a transaction manager)
  unserved.
- **P - a prepared state a client names.** `PREPARE` makes the
  transaction's writes and its promise to commit durable, ends the
  session's hold on it, and leaves it **in doubt** until a `COMMIT
  PREPARED` or `ROLLBACK PREPARED` naming it arrives on any session, across
  a restart. What it would have to add, each an item of S0's census:
  1. a fourth recovery outcome, **in doubt**: neither undone nor a winner,
     its undo kept, its id still in flight after the mount. **It
     contradicts the assumption §1 quotes**: an id in doubt after a mount
     is one whose changes were not undone, and nothing a row's header
     carries says "undecided" - so either the floor is held below that id
     for as long as it stays in doubt, with the window and its
     reclamation behind it, or every reader sees its rows (EI-R1);
  2. **its claims rebuilt at mount**, which follows only from item 1.
     With its id in flight again, a row it wrote is claimed by its
     header, and a unique index's check finds that row busy - the key
     unit itself is given back at the append
     (`docs/spec/index.md:1049-1053`). An assertion's reservation is
     logged (`ASSERT_RESERVE`, `docs/spec/wal.md:182`) and today given
     back at the mount for a loser; for a transaction in doubt the mount
     must keep it. What the lock table alone held, and nothing rebuilds:
     a declared range, a foreign key's `S` on a parent row, the relation
     `IX` a DDL must meet;
  3. **the read horizon held with no session behind it**, so a prepared
     transaction nobody decides stops the purges for the instance;
  4. **a rule against the lifetime ceiling**: a prepared transaction may
     not be rolled back by the sweep (it promised), and may not be exempt
     without bound (item 3). The two sentences of `txn.md` §1 it meets are
     "the 60 seconds are the mechanism" and "a ceiling has no off-switch";
  5. a new record kind under a new number, a superblock version, and a
     name space for prepared transactions that outlives sessions.
- **B - a bounded prepare.** P with a **presumed abort at a bound**: a
  prepared transaction undecided past the bound is rolled back by the
  engine and the coordinator's later `COMMIT PREPARED` is refused by name.
  It keeps the ceiling's meaning and breaks two-phase commit's (a
  coordinator that decided "commit" and is late finds a participant that
  aborted), so it is a protocol of its own and no XA participant.
  `[quiet-wrong]` if spelled as P.

## 3. Rules

- **EI-R1. A transaction in doubt is never undone and never visible**
  `[quiet-wrong]`: a mount that rolls one back, or a reader that sees its
  rows, answers a state no coordinator decided.
- **EI-R2. A claim a prepared transaction held is held after the mount, or
  the prepare is refused** `[quiet-wrong]`: a unit the lock table alone
  carried and the mount did not rebuild lets a second writer insert into
  a window the prepared transaction declared, delete the parent its child
  row names, or drop its relation - and a reservation the mount gave back
  lets one take the assertion's room - so the later `COMMIT PREPARED`
  commits a state the engine's own invariants refuse.
- **EI-R3. The lifetime ceiling keeps its sentence or the spec changes it
  in words**: no path makes a transaction outlive the sweep without the
  operator's mark on EI-Q3.
- **EI-R4. The retired kind stays retired** (BP-R4): `TXN_PREPARE` (27) is
  refused as now; a new prepare is a new kind and a superblock version.
- **EI-R5. Nothing of §2 is spelled before it is built**: no stage
  accepts `PREPARE TRANSACTION` or a sibling until the state behind it
  exists, and no frame, bit, keyword or code is reserved by this order.
  What the engine answers such a statement today was not read.
- The standing rules, as DT's order lists them.

## 4. Items for the operator (EI-Q), CLA's proposals

| | item | options | CLA proposes |
|---|---|---|---|
| EI-Q0 | Is EI opened, and how far? | (a) S0 only, on paper, its verdict put to the operator; (b) S0 and S1; (c) not opened: N recorded in `txn.md` §9 as a decision and the order abandoned | (a) |
| EI-Q1 | What S0 judges the candidates by | (a) the engine's stated scope - a 10 s transaction, a 60 s ceiling, invariants enforced on every write - so a candidate that needs an exception to any of them carries the exception's cost on its row; (b) compatibility with XA clients first | (a) |
| EI-Q2 | The null hypothesis | (a) N stands unless S0 names a service shape that neither a saga over EL's token nor an outbox over EJ's feed can make atomic; (b) P is the target and S0 only sizes it | (a) |
| EI-Q3 | A prepared transaction against the lifetime ceiling, if P or B is ever taken | (a) not decided by this order: S0 lays out exempt, bounded and refused with what each breaks; (b) decided now | (a) |
| EI-Q4 | The proof of concept S1, if S0's verdict admits one | (a) in the simulation harness only: one in-doubt transaction carried across a crash, EI-R1 and EI-R2 as its oracle, no client surface; (b) with a KWP surface | (a) |
| EI-Q5 | The operator's premise and the purpose statement | (a) as `CLAUDE.md` stands at `3aa8a141e`: the concept is a working rule, "What This Project Is" bounds the scope and is not touched; (b) the purpose statement itself gains the service environment, in the operator's wording | (a) |

### Marks

Every row is **CLA's proposal, adopted on the operator's standing go-ahead
of 2026-11-29 (go-ahead-achieving-milestone)**; none is the operator's own
per-item mark (`raft-marks-2026-11-29.md` §15).

| | mark | note |
|---|---|---|
| EI-Q0 | (a) | S0 only, on paper; the verdict is put to the operator |
| EI-Q1 | (a) | judged by the stated scope |
| EI-Q2 | (a) | S0 names one shape that meets its letter, two non-compensable deletes with RESTRICT kept declared (§7); whether a soft delete answers it, so N stands, is the operator's |
| EI-Q3 | (a) | laid out in §7, not decided |
| EI-Q4 | (a) | moot: S1 does not open |
| EI-Q5 | (a) | `CLAUDE.md`'s purpose statement untouched |

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **EI-S0** | The census, on paper: for P and B, every item of §2's list read against the tree with a `path:line` - which claims the page already carries and which only the lock table does, what the mount would have to rebuild, what the horizon and the ceiling say; and for N, the service shapes named in EI-Q2 worked through over EL's and EJ's mechanisms as written | a verdict among N, P and B with the cost of each beside it; the operator's word |
| **EI-S1** | (gated on S0 and EI-Q4) A proof of concept in `sim/`: an in-doubt outcome in analysis, the claims of EI-R2 rebuilt, a crash at every op of a prepared transaction's life | the sim corpus and the suite; a list of what the proof did not carry |
| **EI-S2** | The close: `txn.md` §9 states the verdict as a decision; `known-gaps.md` if anything was built and left partial | the operator's word on landing |

## 6. What EI does not do

- No coordinator role: this engine never drives another's commit.
- No transaction over two instances of this engine, and no change to "a
  transaction is one core's".
- No XA wire surface, no JTA or driver work.
- Nothing of EL's token or EJ's feed; EI reads both as written.
- No reuse of record kind 27.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-11-28

On `service-txn-orders` from `72580aa04`, on the operator's word. No stage
is opened and no code is written. The survey the order answers was given
in conversation and is in no file; its item C1 is §0's first paragraph.

**The opening review** (`critics-developer`, the same day, at `5d8dd1ddf`)
found §2's P wrong in two places, each corrected above: the first writing
said a prepared transaction's rows keep their first-updater verdict "by
itself", where the read view's floor answers every old id as committed
(`txn.md:500`, `:514-523`), so item 1 now names the assumption P
contradicts; and it listed a unique index's key unit and an assertion's
reservation as the lock table's alone, where the first is released at the
append and the second is logged. EI-R5 claimed a refusal by name that was
not read; reworded.

### EI-S0 (2026-11-29): the census, on paper - verdict N

On `ei-atomic-commit-across-services` from `41da315bf`; nothing built and
no cell run. Every `path:line` below was read at `41da315bf`; several of
§1's moved since `72580aa04` (among them the floor's paragraph, now
`txn.md:573-580`, and AO-R3, now `:883` and `:1387`).

#### P, item by item, against the tree `[source-read]`

| item | what the tree says | what P would have to add |
|---|---|---|
| 1. an outcome in doubt | analysis knows `kWinner`, `kAborted`, `kLoser` and nothing else (`include/kds/wal/analysis.hpp:60-69`); every loser is undone before the database is served, and that is "the load-bearing assumption of the whole design": below the floor an id answers committed with no lookup (`docs/spec/txn.md:574-580`) | a fourth outcome **and** either a floor held below every id in doubt for as long as it stays in doubt - the window's entries and their reclamation held with it, instance-wide - or a row header that says "undecided": the header is fixed at 20 bytes by invariant 12 (`docs/spec/heap-and-tuple.md:392`), its `flags` carry no such bit today, and every reader's visibility test would have to ask it. EI-R1 is unreachable without one of the two |
| 2. its claims after the mount | **on the page**: a row's latest writer, so a unique check finds the row busy (`docs/spec/index.md:1036-1045`); **logged**: an assertion's reservation (`ASSERT_RESERVE`, `docs/spec/wal.md:182`), which the mount today gives back for every non-winner (`docs/spec/assertion.md:514-518`); **the lock table alone, never persisted** (AO-R3, `docs/spec/txn.md:883`, `:1387`): a declared range (`:885-888`), a `FOR UPDATE`'s `U` on rows it returned and did not write, held to the decide with nothing written or logged (`:1177-1183`), a foreign key's `S` on the parent row, held to the decide (`docs/spec/foreign-keys.md:234`), and the relation `IX` a DDL must meet, which every write holds to the decide (`txn.md:229`); not the key unit, given back at the append (`docs/spec/index.md:1050-1053`), so nothing of it is held at a prepare | a persisted lock state for exactly the units AO-R3 keeps off disk, and a mount that rebuilds them before the listener - or a prepare refused for any transaction holding one (EI-R2), which, since every write holds its relation's `IX`, is every transaction that wrote: that refusal is N |
| 3. the read horizon | the horizon is the instance's oldest live snapshot (`docs/spec/txn.md:689-694`), which a prepared transaction need not hold; what it holds is the floor, below which every id is resolved (`:579-580`): a window entry is dropped only because the floor rose past it (`:584`), and the undo purge settles a page against the floor alone (`:714-716`) | a transaction nobody decides holds the window's reclamation and every undo page's for the instance, with no session to end it and no client to be told; the index and catalog purges, judged per writer (`:710-714`), are not held |
| 4. the lifetime ceiling | "the 60 seconds are the mechanism", the listener's sweep (`docs/spec/txn.md:21`), and "a ceiling has no off-switch" (`:25`) | either sentence broken: rolled back at the ceiling, the prepare promised nothing; exempt, items 1 and 3 have no bound (EI-Q3, below) |
| 5. a record kind and a name space | `TXN_PREPARE` (27) is assigned and refused `Corruption` wherever a log is replayed (`include/kds/wal/record.hpp:167`, `:273-278`; `src/wal/analysis.cpp:77-81`) | a new kind, a superblock version, and a name space for prepared transactions that outlives sessions and restarts |

**What the engine answers today** (EI-R5's unread clause, now read):
`PREPARE TRANSACTION ...` reaches no handler and is answered `ERR unknown
command` (`src/server/command_dispatcher.cpp:2281`), without a byte
position; `COMMIT PREPARED ...` and `ROLLBACK PREPARED ...` are refused at
the word, `COMMIT takes no 'PREPARED'`, a `ROLLBACK` inside a transaction
also failing it (`RefuseTxnEndTail`, `:222-241`). Nothing is accepted and
enforced as something else. The missing byte on the first is the
dispatcher's general unknown-word refusal, not EI's.

#### B, a bounded prepare

B keeps item 4's sentences by presuming abort at a bound and refusing a
late `COMMIT PREPARED` by name. It still costs items 1, 2, 3 and 5 whole,
held to a bound instead of forever. And it is no two-phase participant: a
coordinator that decided commit, then reached the participant late, finds
it aborted - the heuristic outcome XA reports as a failure, here made the
normal path. **Spelled as P, it is `[quiet-wrong]`**: a coordinator would
log "committed" for a branch that rolled back.

#### EI-Q3 laid out: a prepared transaction against the ceiling

| option | breaks |
|---|---|
| exempt | `txn.md:21` and `:25`; items 1 and 3 unbounded |
| bounded (B) | two-phase commit's meaning; no XA participant |
| refused (no prepare) | nothing; it is N |

#### N, the service shapes worked through `[design]`

Over EL's recipe as built (`client-manual.md` §3, on the EL branch) and
EJ's feed as written (`workorder-ej-change-feed-and-standby.md`, unbuilt):

| shape | how N serves it | what it costs |
|---|---|---|
| a transfer between two services' accounts | a saga: the debit and the credit are each one local transaction carrying EL's token, the compensation a third; each step at most once, the whole eventually all or nothing | the intermediate state is visible between steps; the saga's log is the client's |
| a local write that must announce itself | an outbox: the message is a row in the same transaction; a relay publishes it, and the consumer applies it under EL's token | without EJ the relay polls. **A relay that resumes from the highest tuple key it has seen can skip a row** - EJ's own F0 defect (EJ §1.3): issued keys follow issue order, not commit order, so key 10 can commit after key 11 (`docs/spec/heap-and-tuple.md:166`, §4.1a), and a hashed or embedded key is not drawn from the cursor at all. It must claim rows by state, not by a key mark, until EJ's feed gives commit order. Reasoned, not cell-tested |
| a step that must not be visibly reversed (a debit no one may see then see undone) | a reservation, try-confirm-cancel: `try` commits a row in state `reserved`, `confirm` and `cancel` move it, each at most once under EL's token; `CREATE TRANSITION ... ON INSERT ('reserved') ON UPDATE ('reserved' => 'confirmed', 'reserved' => 'cancelled')` makes both ends terminal, so a confirm after a cancel is refused (`docs/spec/transition.md:13-22`; a repeat of either is a self-loop and passes, T2, so at most once is EL's token's); a reader counts `reserved` as held, never as spent. A reservation is a saga whose first step reserves, so it is inside EI-Q2 (a)'s "saga" | the client owns the reservation's expiry; the held amount is visible as held; **the confirm must not fail**, which holds only where nothing the engine enforces can refuse it (next row) |
| two steps that can be neither undone nor reserved: each of two services hard-deletes a foreign-key parent whose key is its identity (a declared `int64` or embedded key) on a relation a Transition governs | **not served by declaration**. A saga cannot compensate the delete: the re-insert under the old key is `AlreadyExists` until a `PURGE` frees it (`docs/spec/heap-and-tuple.md:201`, a heap's `:78`), and `PURGE` is refused on a governed relation (`docs/spec/transition.md:169`). A reservation cannot make the confirm infallible: nothing declared keeps a child out of a parent in state `deleting` - a Transition is row-local, an assertion is a count or sum upper bound over one relation (`docs/spec/assertion.md:24-26`), and even `FOR UPDATE`'s `U` admits a child's share (`docs/spec/txn.md:1195-1200`) - so a child inserted after the `try` makes the confirming `DELETE` refused RESTRICT. One such step is a saga's pivot; two cannot both be. A participant's prepare would hold both delete-marks undecided, and a child's forward check meets an in-flight delete-mark and waits (`docs/spec/foreign-keys.md:186-187`) | served only by a soft delete (a state column for "deleted"), which takes "no child names a deleted parent" out of the engine's declared RESTRICT and into every writer's convention - the exception EI-Q1 (a) charges to the candidate that needs it, here N |
| an XA or JTA coordinator driving this engine as a branch | **not served** | by EI-Q1 (a) outside the engine's stated scope |

**One shape meets EI-Q2 (a)'s letter**, the two pivots above: with
its RESTRICT and its Transition kept declared, no saga, outbox or
reservation over the engine as built makes it atomic, and a participant's
prepare would. Served by a soft delete, it is atomic at the cost of a
declared invariant. In EI-Q2 (a)'s letter it refutes N; CLA's proposal is
N with the soft delete as that shape's answer, and taking it is the
operator's. Every other shape found is made atomic in the sense a service
needs - all of it or none of it, with no step run twice - by a saga, an
outbox or a reservation. Two-phase commit does not give its other promise,
no intermediate state visible across participants, either: participants
commit one after another, so a reader of two of them can see one side
committed.

#### Verdict

**N**, `[design]`, CLA's proposal, put to the operator under EI-Q0 (a)
with the one shape that meets EI-Q2 (a)'s letter beside it (two
non-compensable deletes, served by a soft delete). P costs items 1-5,
of which item 1 is a change to the assumption `txn.md` calls the whole
design's and item 2 a persisted lock state AO-R3 rules out; B costs the
same and is no XA participant. If the operator takes N, EI-S2 writes it
into `txn.md` §9 as a decision. If the operator wants a participant, EI
is re-scoped, since P and B both reopen a ruled design (AO-R3) and an
invariant's neighbourhood.

The outbox relay's key mark (EJ's §1.3, F0): `known-gaps.md`, "Transactions".

**The review** (`critics-developer`, by reading). Applied: one shape meets
EI-Q2 (a)'s letter - two non-compensable deletes of a governed
foreign-key parent - and is now in the N table and the verdict, which
stays CLA's proposal and the operator's to take; P's item 2 understated
the refusal (every write holds its relation's `IX` to the decide, so
"refuse a prepare holding a lock-table unit" refuses every writer, which
is N), and gained `FOR UPDATE`'s `U`; item 3 named the horizon where the
floor is what an undecided id holds; B's "keeps" read backwards; the
relay finding is EJ's and now credits it, with a hashed or embedded key
named as worse; the TCC row spells what a Transition enforces; three
citations. Cut: the outbox paragraph, now the pointer above. **Rejected**:
folding B's paragraph and EI-Q3's table into P's rows - EI-Q3 (a) asks
S0 to lay the three options out side by side, and the table is that.

### Closed on paper (2026-11-29), the verdict not taken

On the operator's word to the report of the soft delete
(`raft-marks-2026-11-29.md` §17): *"a PostgreSQL-style dead tuple and
vacuum structure is hard to accept; hold it for now and close the
milestone."* The soft delete - rows kept under a state column, excluded by
every reader and reclaimed later, if at all - is the one answer EI-S0 gave
for the shape that meets EI-Q2 (a)'s letter, so **N is not taken**: it
stands as CLA's proposal, unratified. EI-S1 and EI-S2 do not run, and
`txn.md` §9 records no decision. The open question - what answers two
non-compensable deletes, if not a prepare and not a soft delete - is
`docs/pending/two-non-compensable-deletes-and-the-soft-delete.md`.
On `ei-close-soft-delete-held` from `173690e01`, documents only.
