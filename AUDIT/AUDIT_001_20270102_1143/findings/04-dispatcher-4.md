# 04-dispatcher-4: `src/server/command_dispatcher.cpp:19802-26150`

Worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Read-only: nothing
was built, run or measured. `cd` below is `src/server/command_dispatcher.cpp`.

## Coverage

- **Read in full**: `cd:19802-26150` - `UpdateParsed`, `RunLockingRead`,
  `BEGIN`/`COMMIT`/`ROLLBACK`, `USE`/`RESET`/`SET`, `BeginWrite`/`EndWrite`,
  the borrow and wait recorders, the unique-key checks, `CompileTemplateStatement`,
  the plan DDL and `ADVISE PLAN`, both `PURGE` statements, `ALTER COLUMN TYPE`'s
  conversion run, `DeleteMarkClaimed`, `DeleteInner`.
- **Followed outside the slice, in part**: `WriteWalk` (`cd:18632-19800`), the
  index-arm key collection (`cd:16820-17010`), `RunWalkWrite`, `AwaitWriteBlock`,
  `AwaitWalkPause`, `EndStrandedPark`, the template `CALL` loop
  (`cd:5380-5616`), `InsertOneRow`; `src/exec/assertion_check.cpp` (admission,
  reserve, commit, abort), `src/exec/kept_write.cpp`, `src/exec/clean_dropped.cpp`,
  `src/txn/manager.cpp` (commit, abort, horizon), `src/txn/lock_table.cpp`
  (acquire and the two overlap scans), `src/wal/manager.cpp` `Commit`.
- **Not read**: the parser and step compiler behind the plan and template DDL,
  the query layer, the KWP side of commit reporting, `txn.md` and `template.md`
  end to end (read by section, where a claim needed one).
- No quiet-wrong finding in this slice.

## Findings

### 04-1. Every writing commit on every core takes the one instance-wide assertion latch, also where no assertion is declared

Lens: scaling
Severity: medium
Confidence: high (that the latch is taken); the size of its cost is not measured
Where: `src/exec/assertion_check.cpp:1058-1074` (`CommitTxn`), `:1076-1079`
(`HasPending`), `:1081-1095` (`AbortTxn`); callers `cd:21515-21518`, `cd:22739-22745`,
`cd:21492`, `cd:22651`, `cd:21639`, `cd:22778`; armed at
`src/server/expeditor.cpp:1609` (`cores > 1`); the rule it departs from
`include/kds/exec/assertion_check.hpp`, the comment over `NothingDeclared`.
Scenario: `cores = 8`, no `CREATE ASSERTION` ever run. Eight cores run
autocommit single-row `UPDATE`s on eight unrelated relations. Each commit calls
`CommitTxn`, which locks `latch_` and erases from an empty `pending_` map: one
atomic read-modify-write on one cache line shared by every core, per commit,
inside the commit while the row locks are still held (the callback runs at
`src/txn/manager.cpp` `if (after_logged) after_logged()`, before the
publish and the borrow release). Every abort pays it in `AbortTxn`, which
includes the `kWaitAbort` of an autocommit statement that gave up to wait.
Once one assertion exists anywhere, a commit on an unrelated relation also
queues behind whatever holds the latch, and a checkpoint holds it across the
`ASSERT_SNAPSHOT`/`ASSERT_PENDING` appends, with any segment-roll sync they
incur (KG-382 names admissions and reservations as the waiters, not every
commit).
Paid: per writing commit and per abort.
Checked: the row path is gated by `NothingDeclared()` and its comment gives the
reason - "a latch every core takes for a relation that carries no assertion is
a cost with nothing behind it"; the commit path has no such gate.
`docs/spec/assertion.md` §6.1 states that commit and abort take the latch, but
not that they do so with nothing reserved. Not found in `known-gaps.md` or the
`docs/pending/` audits. One core is unaffected (null latch).
Proposal: skip the call unless this transaction reserved something: a
`bool reserved` on the `Transaction`, set by the two reserve paths, read by
`CommitTxn`/`AbortTxn`/`HasPending`'s callers. The transaction is one core's,
so the flag needs no atomic. `NothingDeclared()` alone is **not** a correct
gate: a transaction can hold reservations of an assertion dropped since, whose
`pending_` and `lowering_txns_` entries must still go. Trade-off: one field,
and a rule that every path that adds to `pending_` sets it.

### 04-2. One assertion on any relation makes every updated or deleted row of every other relation take the instance latch

Lens: scaling
Severity: low
Confidence: high
Where: `cd:20462` (`UPDATE`, per row), `cd:25822` (`DELETE`, per row), `cd:11346`
(`CannotEnforce`, per statement); `src/exec/assertion_check.cpp:186-196`.
Scenario: an instance with an assertion on a small `limits` relation.
`UPDATE ledger SET x = x + 1 WHERE id BETWEEN 1 AND 100000` on a relation with
no assertion asks `enforcer_->AnyOn(ledger)` 100,000 times, each a lock of the
directory latch and a hash lookup, under the leaf's exclusive hold; a second
core doing the same on another relation contends on the same line.
`NothingDeclared()` is a count for the whole instance, so its shortcut is lost
for all relations at the first `CREATE ASSERTION`.
Paid: per updated row, per deleted row.
Checked: the per-row ask is deliberate in its *position* (`cd:20455-20461`:
after the row's claim took the relation's `IX`, because a build adopts under
`X`). It need not be repeated: once this transaction holds the `IX`, no build
can take the `X` until it decides, so the first answer after the grant stands.
Proposal: cache the answer for the statement after the first row's claim (an
`std::optional<bool>` in the walk, cleared on a resume). Trade-off: it relies
on `CREATE ASSERTION` always adopting under the relation `X`, which should then
be asserted at `AdoptLocked`'s caller. A drop seen late costs only an empty
lookup.

### 04-3. A refused `CALL` commit whose outcome is unknown tells the client "the call is rolled back"

Lens: risk (misleading commit outcome)
Severity: low
Confidence: high for the message; the trigger is a failed device sync
Where: `cd:5542-5551` (outside the slice, the caller of `HandleCommit`);
`src/wal/manager.cpp` `Commit`, `kStrict` arm; `cd:21520-21556`;
`docs/spec/txn.md` §6, `docs/spec/template.md` §4 ("A refusal").
Scenario: `cores = 1` (or any dispatch where `DefersCommit` is false),
`durability = strict`. `CALL transfer(...)` runs its body; `WalManager::Commit`
appends `TXN_COMMIT` and the sync fails. The status is `UNKNOWN_OUTCOME`, "...
was appended and its sync failed, so it may be durable". `HandleCall`
appends "; template 'transfer' at its commit; the call is rolled back"
whatever the code is. One reply now says both "may be durable" and "is rolled
back". A client that reads the words repeats the transfer; the next mount may
replay the first one as a winner.
Checked: the code `UNKNOWN_OUTCOME retryable=0` is kept, so a client that reads
the code is told right; the text is what contradicts it. Above one core a
deferred commit takes `CommitDurabilityRefusal`'s answer instead, which adds no
such words - and names no template, where `template.md` says a refused commit
does. No test reads this arm with `kUnknownOutcome` (`tests/template_test.cpp`,
`tests/call_commit_yield_rig_test.cpp` grepped).
Proposal: append "; the call is rolled back" only where the code is not
`kUnknownOutcome`. Trade-off: none found.

### 04-4. An `UPDATE` of a relation with a hook allocates and copies its row several times per row

Lens: perf
Severity: low
Confidence: high for the copies; the share of an `UPDATE`'s time is not measured
Where: `cd:20548-20554` (`previous = row`), `cd:20702` and `cd:20732`
(`update_record`), `cd:20633` (`log_spill`), `cd:20750`
(`NoteOverwrite`) with `src/txn/manager.cpp:259-273` (`entry.image.assign`).
Scenario: a relation with one secondary index, 20 columns, and an `UPDATE` of
one unindexed column. Per row: a new `std::vector<AstValue>` of 20 elements,
each with two `std::string` members (`include/kds/parser/ast.hpp:89-145`),
copy-constructed and destroyed; a new `std::function` for the spill log, whose
five captured words exceed the usual small-buffer size, built also where the
relation has no variable-width column; a new byte vector for the record; and a
further copy of the before-image into the transaction's trail, which is already
in the undo record. The trail copy lives to the decide, so a bulk `UPDATE` of N
rows holds N whole row images in memory besides the undo pages.
Paid: per updated row (weight 25).
Checked: `UniqueKeysOf` was suspected too and is not a cost where no unique
index exists (an empty vector allocates nothing). `log_index` captures two
words and is not counted. The row decode itself is already reduced
(`set_read_mask`). Not found recorded.
Proposal: make `previous`, `update_record` and the spill closure the
statement's, beside `payload_copy`, and build the spill closure only where the
layout has a variable-width column; copy only the columns a hook reads into
`previous`. Separately, let the trail keep the undo pointer and read the image
back at rollback. Trade-off: the first part is local; the second makes a
rollback read undo pages, so it needs them fetchable under pressure
(`DrainOnPressure` already covers the abort), and is worth doing only if trail
memory is shown to matter.

### 04-5. `BEGIN` accepts a clause written twice or against itself, and the last one silently wins

Lens: risk
Severity: low
Confidence: high
Where: `cd:21286-21347`.
Scenario: `BEGIN READ ONLY READ WRITE` opens a writing transaction;
`BEGIN DURABILITY STRICT DURABILITY RELAXED` opens a relaxed one;
`BEGIN ISOLATION LEVEL REPEATABLE READ ISOLATION LEVEL READ COMMITTED` opens
the weaker level. Each loop arm assigns over the earlier value with no test.
A driver or proxy that appends its own default clause after the
application's changes the application's durability with no refusal. The reply
does echo the level, class and access that were taken.
Checked: `txn.md` §1 gives each clause once ("order-free") and is silent on a
repeat; `CLAUDE.md`'s rule is "Never accept a spelling and enforce something
other than what was written". Not found recorded, and no test found that relies
on a repeat.
Proposal: refuse the second of any clause `InvalidArgument` at its byte; three
local flags. Trade-off: a client that sends a duplicate today is refused.

### 04-6. `heap-and-tuple.md` §3.1b still says `PURGE` retires a delete-marked row

Lens: risk (spec contradicts itself and the code)
Severity: low
Confidence: high
Where: `docs/spec/heap-and-tuple.md:261` ("retired by the engine once no reader
can see the row it deleted (§4.1e) and by `PURGE` (§4.1c)") against
`docs/spec/heap-and-tuple.md:349` ("No statement retires a deleted row ...
`PURGE FROM` is no statement") and `cd:25071-25088` (`HandlePurge` admits
`PURGE INDEX` and `PURGE DROPPED COLUMNS` only).
Scenario: a reader of the authoritative spec looks for, or rebuilds, a
statement that was withdrawn with its horizon gate.
Checked: `CLAUDE.md` in this tree already states the current rule.
Proposal: delete "and by `PURGE` (§4.1c)". Trade-off: none.

## Recorded and still open

- `DELETE` re-reads its slot, copies the payload into a fresh vector and writes
  it back whole only to restamp the header (`cd:25856-25867`): F24,
  `docs/pending/whole-engine-audit-unverified-findings.md:248`, "not applied".
- The point / key-set / collect / walk ladder stands in `UPDATE`, `DELETE` and
  the locking read (`UpdateParsed`, `DeleteInner`, `RunLockingRead`): H81,
  `docs/pending/v3-4-and-architecture-audit.md:1372`.
- The arms with no transaction manager (`cd:22612-22622`, `cd:20703`, `cd:25833`)
  write under `kBootstrapXid`; both servers construct their dispatcher with a
  manager (`expeditor.cpp:1589-1596`, `core_runtime.cpp:279-286`), so only other
  construction sites reach them: KG-381 records the id's consequence.
- A checkpoint writes its pending-reservation list under the directory latch:
  KG-382 (04-1 adds who else waits for it).

## Checked and sound

- Re-visits: index arms collect, sort and dedupe every key before the first write (`cd:16868-16870`, `cd:16993-17002`); a resume never re-enters a key loop from a walk's cursor.
- Park and pause: transaction, view, trail mark, context and counts are restored from `Session::ParkedWrite`; a park nothing resumes is ended by `EndStrandedPark`.
- A borrow refused with no holder named would read as granted (`BorrowOrWait`, `cd:22348`): all three refusal exits of `AcquireInner` name a transaction.
- Re-run tests: a structural or pool re-run needs an unmoved trail; the structural arm omits `reservation_free`, and no noting descent was found after a reservation.
- Key `UPDATE`: every wait and refusal comes before the delete-mark; the slot is re-located and its header compared before it is marked.
- Commit failure: reservations drop only after the record is appended; a failed commit aborts, and a failed unwind stops the log and leaves the id in flight.
- `PURGE DROPPED COLUMNS` and the type conversion ask `ResolvedForEveryReader` for each row's writer before the write that needs it; the lookup is read before the bound.
- Template `CALL`: a refusal at any statement leaves the call in flight for `EndUnfinishedCall`, which rolls the transaction back whole and logs a rollback that fails.
- `KeptWrite` slots are held per run and rebind every hole, so two statements interleaving on a core do not share bound values.
- Unique-key units are released after the index entry and before the overwrite: the leaf is still held exclusive, so a second checker meets the undecided header.
