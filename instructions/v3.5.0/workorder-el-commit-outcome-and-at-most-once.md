# Work order EL - a retry that cannot run twice: CN-5's token proved first as a row the client writes, and the engine told the truth where it does not know an outcome

Status: **CLOSED 2026-11-29 on the work branch, every stage that can run
landed (EL-S0, EL-S1 at `4a7a25c20`; EL-S3 the close), EL-S2 not opened**;
landing on `main` waits for the operator's word. Opened 2026-11-29 on the
operator's standing go-ahead (go-ahead-achieving-milestone), named with EI (`raft-marks-2026-11-29.md`
§14), on worktree `el-commit-outcome-and-at-most-once` from `41da315bf`
(`v3.5.1-147-g41da315bf`). Every EL-Q item is CLA's proposal adopted on
that go-ahead, none the operator's own mark; EL-Q1 was revised against the
tree before adoption (§4, "Marks"). **EL-S0 and EL-S1 landed on the work
branch; EL-S2 does not open** - EL-Q2 (a)'s condition is not met and
EL-Q7 (a) builds no stage - and EL-S3 is the close (§7). Written
2026-11-28 on worktree `service-txn-orders` (branch
`worktree-service-txn-orders`) from `72580aa04` (`v3.5.1-6-g72580aa04`) on
the operator's word of 2026-11-28 (`raft-marks-2026-11-28.md` §6, §7). A
`[source-read]` claim with a `path:line` in §0-§6 was read at `72580aa04`;
§7's at `41da315bf`.

Tags: `[operator]`, `[source-read]`, `[measured]`, `[design]`,
`[quiet-wrong]`, as in DT's order.

Related: `docs/conceptnotes/cn5-commit-outcome-and-idempotency.md` (CN-5,
written against `7f35688`); `docs/spec/txn.md` §4.1, §6;
`docs/spec/protocol.md` §7, §10, §11; `docs/spec/client-manual.md`;
`docs/spec/index.md` §10.2; `docs/spec/heap-and-tuple.md` §4.1;
`docs/spec/parser-v2.md` I20; `docs/spec/wal.md` §1, §6;
`tests/bs/history.hpp`; EI, EJ and EK, written the same day.

## 0. What EL is

`[operator]` The operator's premise of 2026-11-28 and the word that asked
for this order are EI's §0. C8 is the survey's eighth constraint: **a
write runs to completion whatever happens to its connection, nothing in
the engine produces `UNKNOWN_OUTCOME`, and the engine issues tuple keys -
so a client that retries after a timeout can insert a second row.** The
first clause is wider than the tree: §1.1 narrows it.

`[design]` A service calls another over a network that loses replies, and
its only safe reaction to a lost reply is to send the request again. That
makes "this work, at most once, and tell me what happened the first time"
the one guarantee every writer in such a system asks of its database on
every request. CN-5 designed an engine mechanism for it in September -
a client token claimed on arrival and carried by the commit record - with
ten decisions open.

`[source-read]` **Since CN-5 was written the engine has gained parts its
mechanism was to supply** (§1.2): a unique index whose check waits for an
undecided writer of the same value, a named tuple key that waits
likewise, `ON CONFLICT`, a bound on a transaction's life, and a cancel.
EL's hypothesis is that **a token row the client writes in the
transaction that does the work already gives CN-5's answers for a
durable commit**, and that what is left for the engine is narrower than
the note: one wait the recipe cannot supply (§2.2 item 1), the row's
retention, the round trips, and the places the engine reports an outcome
it does not know.

## 1. The tree as read `[source-read]`

### 1.1 Where an outcome is unknown today

- **To the client, after a drop.** "A connection that drops mid-statement
  may find the statement applied. That is the contract, not an edge
  case": a write already running runs to completion
  (`docs/spec/client-manual.md:322-326`). **`protocol.md` says less**: a
  closing connection sets its session's cancel flag, a walked `UPDATE` or
  `DELETE` (and one driven by a key list) ends at its next pause with an
  autocommit statement's rows undone, and a disconnect rolls back an open
  transaction (`docs/spec/protocol.md:138`, `:140`). What runs to
  completion is a write that does not pause - an `INSERT`, a write by one
  key - and a `COMMIT` already dispatched. The two documents disagree;
  EL-S3 names the manual's sentence to its owner.
- **`UNKNOWN_OUTCOME`** "means the statement may have run, and must not
  be retried", and "nothing in this engine produces it"; "this engine
  issues tuple keys, so a retry would insert a second row"
  (`docs/spec/client-manual.md:315-321`). The code is declared, mapped
  and decoded (`include/kds/base/status.hpp:123`, `:233-234`, `:276`;
  `src/server/command_dispatcher.cpp:292`); its comment says its only
  producer, statement shipping, retired at AT-S6
  (`include/kds/base/status.hpp:104-107`).
- **To the engine, where a sync fails under a commit.** "The truthful
  code for a strict commit whose sync failed is `UnknownOutcome` rather
  than the device's own error, and it is not what the engine returns": a
  crash inside the unwind can replay as a winner a transaction whose
  client was told it had failed (`docs/spec/txn.md:1391-1402`). A `group`
  commit parked on its durability "is answered with the refusal" when the
  log fail-stops (`docs/spec/wal.md:121`), and after a fail-stop no abort
  record can be appended either.
- **A commit is visible before it is durable**, at `group` and
  `relaxed`: "a reader sees a commit as soon as the record is appended,
  which under `group` is before the platter has it"; only a `strict`
  commit above one core publishes once durable
  (`docs/spec/txn.md:532-541`). A session waits for its **own** last
  commit and no other's (`docs/spec/txn.md:560-568`). So a second session
  can read, and be refused by, a commit a crash then withdraws.
- **The retry bit is the contract**: "`retryable` is authoritative client
  guidance ... financial client libraries build retry loops on this bit"
  (`docs/spec/protocol.md:155`). A reply that never arrived carries no
  bit.

### 1.2 CN-5 §2 re-read at `72580aa04`

| CN-5 §2 or §7, at `7f35688` | at `72580aa04` |
|---|---|
| "There is no cancellation in this engine", `C_CANCEL` has no handler | `C_CANCEL` is answered where a listener has an identity source, and ends a walking `SELECT` or a walked write at its pause (`docs/spec/protocol.md:138`); a write by one key still runs to completion |
| "There is no idle-session timeout"; the lifetime ceiling "is not enforced today", so a dead socket holds a token indefinitely | `idle_session_timeout_s` closes an idle session where set (`docs/spec/protocol.md:140`), and an explicit transaction is rolled back between 1x and 1.25x `txn_lifetime_ceiling_ms` whatever its socket does (`docs/spec/txn.md:20-39`) |
| The lock family's units are "relation, range, slice and tuple" | the slice unit is deleted and `kIndexKey` names one value of one unique index (`docs/spec/txn.md:830-837`) |
| A named tuple key already in use "is refused as a duplicate" | and one meeting an **undecided** insert of the same key waits for its decide, placed if that rolls back (`docs/spec/heap-and-tuple.md:212`); an `INSERT` waits so at `REPEATABLE READ` too (`docs/spec/txn.md:1063-1072`) |
| (not in the note) | a unique index's check finds a row whose latest writer is undecided **busy**, and "a statement that has written nothing waits for the holder's decide and runs again"; row 2 onward of a multi-row `INSERT` is refused `TxnConflict` instead (`docs/spec/index.md:1042-1044`, `:1062-1065`). A delete-marked row holds no unique key (`docs/spec/index.md:1041-1042`) |
| (not in the note) | `ON CONFLICT ... DO NOTHING` and `DO UPDATE` arbitrate by the tuple key or a unique index's columns (`docs/spec/parser-v2.md:259-260`; `CLAUDE.md`, Primary keys) |
| The read view cannot answer "did trx N commit?" | unchanged (`docs/spec/txn.md:514-521`) |

## 2. The mechanism `[design]`

### 2.1 The recipe S0 proves or refutes

One relation the client owns, `tokens(token <unique>, state, result)`,
and three statements:

- **The work.** `BEGIN`; `INSERT INTO tokens` the request's token, **one
  row, the transaction's first statement** (§1.2: only a statement that
  has written nothing waits and runs again); the request's writes;
  `COMMIT`. The token row commits with the work or not at all (one
  transaction, `txn.md` §6).
- **The resend**, same token. Its `INSERT` of the token meets the unique
  check: the first attempt **committed** - a duplicate, refused, and the
  client reads the stored result; **undecided** - busy, so it waits for
  the decide and runs again (§1.2); **rolled back** - no row, the resend
  runs. That is CN-5 §3's table for an arrival, as far as its first three
  rows. A refusal inside an explicit transaction fails it, so the client
  pays a `ROLLBACK` before it reads the result; the `ON CONFLICT DO
  NOTHING` spelling of the token insert, which refuses nothing, is the
  second form S0 runs.
- **The lookup that fences**, CN-5's burn: an autocommit `INSERT` of the
  token with state `burned`, **at `group` or `strict`, never `relaxed`**
  (EL-R2). Committed first attempt - refused, the answer is `COMMITTED`;
  undecided - waits; absent - **the burn commits, and the late original's
  own token insert is then the duplicate**, so `NOT_COMMITTED` is final.

**What S0 must show, and what would refute it**: zero double
applications and zero lost ones over histories in which the reply to
`COMMIT` is dropped, the original is still in flight when the resend or
the burn arrives, and the instance crashes at every op - **the op
between a commit's publish and its sync among them** - on one core and
two. A resend refused `TxnConflict` at the fault net, where CN-5 asks it
to wait, is a finding and not a refutation; a resend that runs beside a
committed original is a refutation, and so is a `COMMITTED` answered of
work a crash then withdrew.

### 2.2 What the recipe does not give, as read before S0

1. **A `COMMITTED` that is durable** `[quiet-wrong]`. The resend's
   duplicate refusal and the burn's both read latest state, and at
   `group` or `relaxed` the original's commit is visible before it is
   durable (§1.1). The history: the original's `COMMIT` is appended and
   published; the resend is refused and the client reads `COMMITTED`; a
   crash lands before the sync; the mount rolls the original back. The
   work is gone and the client was told it committed. The client's own
   remedy is a commit of its own at `group` or `strict` after the
   refusal - one log stream, so its sync covers the original's record -
   or `strict` above one core for the original; `SYNC` is `admin`'s
   (`docs/spec/protocol.md:144`). S0 shows the hole, then the remedy.
2. **Autocommit.** A single statement has no second statement to carry
   its token, so the client pays `BEGIN` and `COMMIT` round trips it did
   not pay before. S0 measures them.
3. **Retention, which differs by the token's form** `[quiet-wrong]`.
   Under a unique index - a `char(16)` primary key is one, beside a hidden
   Keystone - a deleted token row "holds nothing" (§1.2): the token is
   free at once and a late resend runs the work again. As a named `int64`
   tuple key a deleted row's key stays bound until a `PURGE`
   (`heap-and-tuple.md` §4.1c). Either way CN-5's "expired is never
   mistaken for never seen" is the client's to keep, by the timestamp in
   its token and by never deleting inside its own retry horizon.
4. **The fingerprint.** Nothing compares the resend's request with the
   original's unless the client stores one in the row.
5. **Scope.** CN-5 O2 scopes a token to the authenticated user; the
   recipe's scope is whoever can write the relation.
6. **The engine's own unknowns** (§1.1's third item): no client recipe
   makes a reply truthful.

### 2.3 What the engine would gain, each behind S0

- **E1 - the truthful code.** A commit that a failed sync answers -
  `strict` inline, `strict` or `group` parked - answers
  `UNKNOWN_OUTCOME`, as `txn.md` §6 says of `strict`; the code gets the
  one producer that is true. Whether `group`'s case differs is S1's first
  reading.
- **E2 - a refusal that waits for durability.** A duplicate refusal, or a
  busy wait's re-run, that names a holder whose commit is published and
  not yet durable waits for that commit's durability before it answers.
  It closes §2.2 item 1 in the engine, for every reader of a refusal and
  not only a token's.
- **E3 - CN-5's token in the engine**: the claim map, the token on
  `TXN_COMMIT`, the lookup frame. Opened only if S0 shows the recipe
  wrong beyond what E2 mends, or its cost (item 2) or its gaps (3 to 5)
  above what the operator accepts.
- **E4 - the recipe as a documented contract**: a section of the manual,
  with the cells of S0 as the contract's tests.

## 3. Rules

- **EL-R1. A token names at most one committed run of its work**
  `[quiet-wrong]`: a resend that runs beside a committed original is
  money moved twice.
- **EL-R2. An answer about a token is final and durable**
  `[quiet-wrong]`: `COMMITTED` is answered only of a commit a crash
  cannot withdraw, and `NOT_COMMITTED` only once the burn behind it is
  durable, whatever the session's class (CN-5 §5). A lookup that can
  promise neither answers "still in flight".
- **EL-R3. The token and the work are one transaction's**: neither is
  durable without the other. No stage stores a token outside the
  transaction it names, in memory or in a second transaction.
- **EL-R4. `UNKNOWN_OUTCOME` is produced only where the engine does not
  know, and never where it does**: a reply that says "may have run" for
  work that plainly did not is the lie the fault net's comment already
  refuses (`src/server/command_dispatcher.cpp:621-625`), and it is never
  `retryable = 1`.
- **EL-R5. Nothing waits on a token longer than the lock family lets a
  writer wait**: the fault net and the lifetime ceiling bound it, as they
  bound a row.
- **EL-R6. No frame, capability bit, status code or record field is
  added before EL-Q2 is marked**, and CN-5's ten items are the
  operator's, not this order's.
- The standing rules, as DT's order lists them.

## 4. Items for the operator (EL-Q), CLA's proposals

| | item | options | CLA proposes |
|---|---|---|---|
| EL-Q0 | Is EL opened, and how far? | (a) S0 and S1, S2 behind EL-Q2; CN-5 marked as taken up; (b) S0 alone; (c) not opened | (a) |
| EL-Q1 | Where S0's cells live | (a) the simulation harness for the crash and drop histories, with the history checker's indeterminate outcome as the oracle's input, and the two-core rig for the in-flight waits; (b) the rig alone | (a) |
| EL-Q2 | When does the engine's token (E3) open? | (a) only if S0 refutes the recipe beyond §2.2 item 1, or the recipe's write costs more than the plain autocommit write by more than the larger of the two cells' run-to-run spreads **and** the operator names that cost unacceptable; otherwise EL closes with E1, E4 and what EL-Q7 marks. (b) regardless: CN-5's mechanism is the target and the recipe its interim | (a) |
| EL-Q3 | The truthful code (E1) | (a) built in S1 for every commit a failed sync answers; (b) for `strict` only, as `txn.md` §6 words it; (c) left, and `known-gaps.md` carries the paragraph by name | (a) |
| EL-Q4 | The token's column in the recipe | (a) the client's choice, and S0 runs two: a `char(16)` primary key (a unique index beside a hidden Keystone; a deleted token is free at once) and a named `int64` tuple key (48 bits; a deleted token stays bound until `PURGE`; a token at or above the mark moves `sys.tables.next_id`, a persisted write S0's cost cell counts); (b) one fixed form | (a) |
| EL-Q5 | A resend that meets the fault net | (a) left as the lock family's refusal, `TxnConflict` retryable, and documented: the resend is sent again; (b) a longer wait for a token than for a row | (a) |
| EL-Q6 | The client library | (a) `tools/`' reference client gains nothing in EL: the recipe is three statements; (b) a helper that wraps a call in the recipe | (a) |
| EL-Q7 | §2.2 item 1, a `COMMITTED` read off a commit not yet durable | (a) S0 shows it and the client's remedy, and E2 is put to the operator with S0's numbers, built by no stage until marked; (b) E2 built in S1; (c) the recipe requires `strict` for the work and says so | (a) |

### Marks

Every row is **CLA's proposal, adopted on the operator's standing go-ahead
of 2026-11-29 (go-ahead-achieving-milestone)**; none is the operator's own
per-item mark (`raft-marks-2026-11-29.md` §14).

| | mark | note |
|---|---|---|
| EL-Q0 | (a) | S0 and S1 run; S2 behind EL-Q2; CN-5 marked taken up |
| EL-Q1 | **(b'), revised from (a)** | the premise of (a) does not hold: the simulation harness drives one session (`sim/instance.hpp:11`, "CommandDispatcher + one Session"), so no history in it has a resend or a burn beside an undecided original. The cells live on the two-core rig, the crash at every op being the log cut after every record of the original's transaction and mounted by production's mount (`tests/file_rig_crash.hpp`, `CutEverywhere`), and the cut before a held sync for §2.2 item 1. The history checker is not used |
| EL-Q2 | (a) | read in §7: E3 does not open |
| EL-Q3 | (a) | built in S1 |
| EL-Q4 | (a) | both forms run every cell |
| EL-Q5 | (a) | documented, `client-manual.md` §3 |
| EL-Q6 | (a) | nothing in `tools/` |
| EL-Q7 | (a) | shown in S0; E2 put to the operator, unbuilt |

## 5. Stages

| stage | what | ends in |
|---|---|---|
| **EL-S0** | The proof: §2.1's three statements as cells - the reply to `COMMIT` dropped, the connection dropped during a walked write, the resend and the burn each arriving before, during and after the original's decide, a crash at every op including the one between publish and sync - on both token forms of EL-Q4 and both spellings of the token insert; EL-R1 and EL-R2 as the oracle. Beside it, measured in `build-release` inside the stage budget: an autocommit write against the same write inside the recipe, one client, `group` | the recipe proved or refuted, `[measured]`; §2.2's list confirmed or corrected; EL-Q2 and EL-Q7 read |
| **EL-S1** | E1 (EL-Q3): the failed-sync commit's code, with a cell under an injected sync failure on each commit path it covers | the suite; `txn.md` §6, `client-manual.md` |
| **EL-S2** | (gated on EL-Q2 or EL-Q7) E2 or E3, the operator's items marked first | its own stage plan, written when it opens |
| **EL-S3** | The close: the manual's section (E4) with S0's cells named as its tests; `client-manual.md`'s "runs to completion" sentence put to its owner (§1.1); `known-gaps.md`; CN-5's header says what EL took and what it left; the overhead measurement if S1 or S2 changed a statement's path | the operator's word on landing |

## 6. What EL does not do

- No retry inside the server, and no retry policy for a client.
- No lookup by transaction id (CN-5 O6).
- Nothing across instances: a token names work on this instance. A saga
  step's at-most-once is EL's; the saga is the client's (EI).
- Nothing beyond what `relaxed` gives a `relaxed` commit: the recipe's
  row is lost with its work inside the loss window, the next resend runs
  it once, and a `COMMITTED` the client already read was withdrawn
  (CN-5 §5, which proposes refusing a token there; O5).
- No change to the K1 rule for a deleted token's key.

## 7. Stage log (CLA, appended as stages land)

### Written 2026-11-28

On `service-txn-orders` from `72580aa04`, on the operator's word. No stage
is opened and no code is written. §2.1's recipe is `[design]`: it is read
off `index.md` §10.2 and `heap-and-tuple.md` §4.1 and has not been run.

**The opening review** (`critics-developer`, the same day, at `5d8dd1ddf`)
found a hole the first writing did not have: a commit is visible before it
is durable at `group` and `relaxed`, so the recipe can answer `COMMITTED`
of work a crash withdraws (§2.2 item 1, E2, EL-Q7, the crash op added to
S0). It also found the burn written at the session's rung where CN-5 §5
requires it durable (EL-R2); retention stated for one token form only
(§2.2 item 3, EL-Q4); the manual's "runs to completion" at odds with
`protocol.md` (§1.1); E1 scoped to `strict` where a parked `group` commit
meets the same failure (EL-Q3); EL-Q2's exit condition not testable as
written; the single-row and first-statement constraints and the
`ROLLBACK` a refusal costs unstated (§2.1); and CN-5 O2 unlisted. All
taken. One clause was cut: S1's "stale comments corrected", which the
tree had already done. Not checked by the review or by CLA: CN-5 §3's
table beyond its first three rows against §2.1, and the busy wait for a
token insert that is not its transaction's first statement.

### EL-S0 (2026-11-29): the recipe proved, the hole shown, the cost measured

On `el-commit-outcome-and-at-most-once` from `41da315bf`; no engine code.
`tests/el_token_recipe_rig_test.cpp`'s `TokenRecipeRigTest`, 9 cells x 2
token forms = 18, on the two-core rig (EL-Q1 (b')):

| cell | what it shows |
|---|---|
| a resend after a committed original, both spellings | refused (`already present` / `already held`, or `rows=0`), the stored result read, the work once |
| a resend meeting an undecided original, at its commit / its rollback, both spellings | parks on the decide; refused at the commit, placed and run at the rollback (a dropped connection's rollback is the same `ROLLBACK`, `DispatchInternal`) |
| a burn meeting an undecided original, at its commit / its rollback | parks; refused = `COMMITTED`; placed = `NOT_COMMITTED`, and the late original's own token insert is then refused |
| a burn before the original | placed; the original refused |
| a crash at every record of the original's transaction | the log cut after each of its records and mounted; whatever the cut, the work stands once after the resend |
| at `group`, the original's sync held | the resend and the burn are both answered `COMMITTED` at once; a cut at the original's commit record mounts with no token row and `bal = 0`; a `READ ONLY` transaction's `COMMIT` after the read parks until the sync lands |
| at `strict` above one core, the sync held | the resend parks until the original's sync lands |

**The recipe holds for a durable commit**: EL-R1 held in every cell, and
no resend ran beside a committed original. **§2.2 item 1 is confirmed and
wider than written**: the burn, not only the resend, is answered off a
commit a power cut takes back, at `group` (and so `relaxed`). The client's
remedy needs no write of its own: EQ's `READ ONLY` `COMMIT` waits for the
durable point its view saw. §2.2's other items stand as written.

**The cost** (`bench/v3.5.1/results-el-s0-recipe-cost-v3.5.1-147-g41da315bf.md`,
`ck-tester`, build-release, `cores = 1`, `group`, one client, 5
interleaved rounds of 30,000 calls): in the undisturbed rounds the recipe
is +36 us (int64 token) and +40 us (char(16) token) at p50 over the plain
write's 138 us, +26 % and +29 %; pipelined, +8 us. About 78 % of it is the
three extra round trips, and the server's own statement CPU is a few us
(`BEGIN` 0.5, `COMMIT` 0.7, the token insert 2.9 or 7.2). Over all 5
rounds the delta is inside the run-to-run spread, because 8 of 20 cell
runs carried multi-ms stalls the file leaves unexplained; the undisturbed
subset was chosen after the fact. **EL-Q2 (a) read**: S0 refuted nothing
beyond §2.2 item 1, and whether the cost counts against E3 waits on the
operator naming it unacceptable, which has not happened - so **E3 does not
open**. EL-Q7 (a): E2 is put to the operator with these numbers, unbuilt.

Review: below, with S1's.

### EL-S1 (2026-11-29): `UNKNOWN_OUTCOME` for a commit whose sync failed

On `el-commit-outcome-and-at-most-once` from `41da315bf`. E1 (EL-Q3 (a)):

- `WalManager::Commit`'s inline `strict` sync, failing after the record
  was appended, returns `UnknownOutcome` (`src/wal/manager.cpp`);
  `TransactionManager::Commit` passes it up, the commit is aborted for the
  run and the client is answered with it. A parked `group` commit was
  published at its append and stands for the run; only its answer changes.
- `CommandDispatcher::CommitDurabilityRefusal` answers a staged record's
  refused durability - a parked `group` commit, a deferred `strict` one,
  on `DispatchAsync`'s park and `Dispatch`'s inline wait alike -
  `UnknownOutcome`, unless the wait staged nothing of its own: EQ's wait
  for a transaction that wrote nothing keeps the device's error
  (`DispatchOutcome::pending_wrote_nothing`, set where EQ sets the wait
  and where a Waystone opt-in answers `unchanged`, its wait being an
  earlier statement's record).
- Cells: `CommitOutcomeRigTest`, 4 - a parked `group` commit beside a
  parked `READ ONLY` `COMMIT` (unknown, and the device's error), a
  deferred `strict` autocommit, an inline `strict` commit of a
  synchronous caller, and a `strict` DDL. Each fails with E1 reverted, and
  the first fails with the wrote-nothing exception removed.
- **What the code cannot tell**: the engine does not record whether a
  failed flush reached the device, so a record that never left the ring
  is answered unknown too. That is true of the engine's knowledge, which
  is what EL-R4 asks.

Documents: `txn.md` §6, `wal.md` §6 step 5, `client-manual.md` §2
(`UNKNOWN_OUTCOME`, the drop paragraph corrected against `protocol.md`
§10) and §3 (E4, the recipe with S0's cells as its tests), `known-gaps.md`
("Transactions"), CN-5's header, `status.hpp`'s and the error table's
comments.

Overhead not measured; measured at the milestone's close.

**The review of S0 and S1** (`critics-developer`, by reading, no build).
Applied: a Waystone `unchanged` answer waited on an earlier statement's
record and would have answered `UNKNOWN_OUTCOME` for a statement that wrote
nothing (EL-R4) - flagged wrote-nothing; the test fixture destroyed its
scripts before the rig that runs their coroutines - members reordered, as
`index_unique_rig_test.cpp` orders them; `txn.md` §6 said every covered
commit is aborted, where a `group` one stands for the run; three existing
cells pinned `IoError` after a failed commit sync and were moved to the new
contract (`wal_manager_test.cpp`, `lock_family_test.cpp` x2, each still
checking the device's message); the test's `Form` enum, `TokenRow` and a
static `CoreOf` cut; a manual sentence that pointed at cells "below".
**Rejected**: moving the scripted-session helper into a shared test header -
the same copy stands in at least four other rig tests, and folding them is a
change to other milestones' cells, not EL's; and answering a written
Waystone opt-in's refused durability with the device's error, as its
sibling refusal does - its record was appended and its survival is unknown,
which is what `UNKNOWN_OUTCOME` says.

### EL-S3 (2026-11-29): the close

On `el-commit-outcome-and-at-most-once` at `4a7a25c20`, documents only
after it. E4 is `client-manual.md` §3, its tests EL-S0's cells; the
manual's drop paragraph is corrected against `protocol.md` §10; CN-5's
header says what EL took and left; `known-gaps.md` carries the refusal off
a non-durable commit (E2, the operator's). **EL-S2 does not open**: E3's
condition (EL-Q2 (a)) is unmet and E2 is built by no stage until the
operator marks it (EL-Q7 (a)).

**The suite**: 5498/5498 at `4a7a25c20`'s build inputs
(`ctest -j4 -LE bs-nightly`).

**The close measurement** (`bench/v3.5.1/results-el-close-v3.5.1-148-g4a7a25c20.md`,
`ck-tester`, build-release, `41da315bf` against `4a7a25c20`, one client,
`cores = 1`, `group`, 6 interleaved rounds, 120 runs): **no cell's A to B
delta exceeds its run-to-run spread** - point `SELECT` server CPU 2.62 to
2.72 us in both arms (-2.1 % to +0.2 % on spreads of 3.2 % to 6.3 %), the
writes 2.8 to 4.4 us (-2.9 % to +3.5 % on 3.3 % to 11.8 %), their client
p50 about 137 us of which about 83 % is the group-commit wait. The
comparison uses the undisturbed runs (p99 < 300 us), a post-hoc subset:
36 of 84 write runs, both arms alike, carried multi-ms stalls whose cause
is not isolated, and three cells had fewer than three undisturbed runs a
side (`INSERT` at 200 and 1K rows, `UPDATE` at 10K), so they read "no
difference seen". No same-source control separates the build floor.
