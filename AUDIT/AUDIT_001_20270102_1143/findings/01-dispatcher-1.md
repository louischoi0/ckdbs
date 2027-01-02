# 01-dispatcher-1 - `src/server/command_dispatcher.cpp` lines 1-6600

Tree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). By reading only; nothing was built or run.
Unless another file is named, a bare `:line` is `src/server/command_dispatcher.cpp`.

## Coverage

- Read in full, in order: lines 1-6604 (the whole slice).
- Read outside the slice, in parts, to check claims: the same file at 7821-8200, 9190-9245,
  11090-11125, 11560-11960, 12017-12060, 14780-15120, 16100-16135, 16600-16695, 17553-17572,
  20440-20760, 21257-21640, 21800-22130, 22330-22760, 23393-23475, 24696-24712, 25700-25960;
  `src/exec/extension_catalog.cpp` whole; `src/exec/step_vm.cpp` 3540-3680;
  `src/server/kwp_session.cpp` 385-520, 925-1062; `src/server/tcp_server.cpp` 780-870, 927-975;
  `include/kds/sched/coro.hpp` 262-309; `src/exec/assertion_check.cpp` 673-1110;
  `src/txn/lock_table.cpp` 490-565; `docs/spec/template.md` 150-262; `docs/spec/protocol.md` §7.
- Not read in the slice: nothing. Not read at all: the rest of `command_dispatcher.cpp`, and the
  header beyond the members the slice uses (slice 05).

## Findings

### 01-1. A `CALL` whose body ends in a walked `SELECT` is refused and rolled back once the client's socket buffer fills, and its rows leave before its commit

Lens: risk (a correct statement refused; a spec contradiction)
Severity: high
Confidence: high (every link read in code; not reproduced)
Where: `:5508-5516` (`RunToEnd(HandleSelect(..., top_level=false))`), `:11793-11796`, `:11824-11837`,
`:17567-17571`; `src/server/kwp_session.cpp:1043-1048`, `:498-504`;
`src/server/tcp_server.cpp:814-822`, `:847`; `src/exec/step_vm.cpp:3577-3587`;
`include/kds/sched/coro.hpp:303-309`
Scenario: KWP, `C_EXECUTE` with `max_rows = 0`, of `CALL t(...)` where `t` is
`UPDATE ...; SELECT <cols> FROM big WHERE <residual>; END` (no `ORDER BY`, no aggregate).
1. `SubmitStatement` arms the stream on the portal's sink for every statement, a `CALL` included.
2. The body's `SELECT` carries nothing, so the session's sink stays that armed `WireResultSink`.
   `SelectRun::Execute` sees `ResumeWhen() != nullptr` and installs `at_boundary` and
   `resume_when` - whichever driver runs it.
3. `RunToEnd` drives it with `RunInline`. At each 64-page boundary with a 64 KiB batch sealed,
   `at_boundary` ships: `S_ROW_DESC` and rows leave, holding the call's own uncommitted values.
4. When `send()` answers `EAGAIN`, the outbox is non-empty with a write interest armed, so
   `resume_when` is false at the same boundary. The walk `co_await`s `WaitUntil`;
   `TryResumeDeepest` returns false, and no reactor turn can drain the socket inside this poll.
5. `RunInline` answers `InvalidArgument: a SELECT's walk parked on a wait under a synchronous
   dispatch`. `EndUnfinishedCall` rolls the whole call back, its writes included.
The client gets rows, then a non-retryable error that names an engine defect. Whether it happens
depends on reply size against the socket's send buffer and the client's reading speed, so the same
call passes with a small table and can fail as it grows; a retry meets the same condition.
`docs/spec/template.md` §4 says the opposite: the body's `SELECT` "is read whole before the commit,
on the call's own stack: its walk is not handed on and does not yield". `docs/spec/protocol.md` §7
names a plain `SELECT` as what streams and does not name a `CALL`.
Checked:
- The same mistake was found and fixed for the page-read park: `ParkAtReads` is armed only by
  `CompleteSelect`, "the one driver that can park" (`:11605-11612`; DE-S2's review). The streaming
  hooks were not moved with it.
- The other two `RunToEnd` callers are safe: `ScalarSubquerySink` (`:17668`) and the query layer's
  `LayerWalkSink` (`:17871`) inherit `ResumeWhen() == nullptr`, as does `CarrySink`.
- Not wrong rows for a client that keeps the protocol: rows followed by `S_ERROR` are no result
  (`protocol.md` §7), and after a batch has left the statement is not run again (`Streamed()`,
  `:923`, `:937`, `:1708`).
- Not reached by the text protocol, a capped portal, a sorted or aggregated body `SELECT`, a
  descent, or a walk under 64 pages.
- No cell: the KWP `CALL` cells read one row (`tests/kwp_session_test.cpp:2405-2434`), and
  `tests/ce_streaming_reply_test.cpp` calls no template. Not in `known-gaps.md` (KG-265..269,
  KG-483..489), `bugs/` or `docs/pending/` by grep.
Proposal: arm `at_boundary`/`resume_when` where `ParkAtReads` is armed - in `CompleteSelect`, not in
`Execute` - so an inline drive neither ships nor parks. Add a KWP cell: a `CALL` ending in a
many-slice `SELECT` against a client that does not read. Trade-off: the reply is then held whole in
server memory until the commit, which is what `template.md` states today, with no bound on an
uncapped portal; a byte cap like `kMaxPortalHeldBytes` would bound it at the cost of a refusal.

### 01-2. A `CALL` has one claim-first re-run for its whole body, where the spec gives each body statement the one a client's transaction statement has

Lens: risk (avoidable whole-transaction rollback under contention)
Severity: medium
Confidence: high for the mechanism, medium for how often it costs (unmeasured)
Where: `:22542-22562` (`claim_first_spent() != parking_statement_`), `:642-649`,
`include/kds/server/session.hpp:536-542`
Scenario: two hot rows at `READ COMMITTED`; the body is `UPDATE a ...; UPDATE b ...`. Statement 1
loses a committed-after-view race, and the call is re-dispatched claiming the row first, which
stores the `DispatchAsync` number as spent. Statement 2 then loses the same kind of race on `b`. It
runs under the same number, so its loss is the answer: `TxnConflict`, and both updates are rolled
back. The same two statements sent in a client's `BEGIN ... COMMIT` are two dispatches, and each
gets its own re-run.
Checked: `docs/spec/template.md` §4 says a body statement "is run again exactly as a statement of a
client's explicit transaction is", and its one stated exception is the shared fault net (KG-489).
Its commit-yield text also calls the re-run "that statement's one such re-run". Neither
`template.md` nor KG-483..489 states a per-call limit. The refusal is safe and retryable.
Proposal: clear the session's spent mark when `HandleCall` advances `run->next`, so the limit is per
body statement. The loop stays bounded by the body's length and the shared fault net. Trade-off: a
call can hold its earlier claims through more re-runs before it gives up.

### 01-3. `DROP EXTENSION` is not refused while a stored template's body calls one of its functions

Lens: risk (DDL leaves a dependent object that cannot run)
Severity: low
Confidence: high for the missing source; medium that such a body registers (not traced through the
whole of `CompileTemplateStatement`)
Where: `src/exec/extension_catalog.cpp:197-202`; `:4030-4037`
Scenario: `CREATE EXTENSION x; CREATE TEMPLATE t (...) AS DELETE FROM r WHERE x.f(c) = $a; ... END;
DROP EXTENSION x`. The drop scans `sys.plans`, `sys.cabin_exprs`, `sys.assertions`,
`sys.transitions` and the views - not `sys.templates` - and succeeds. Every later `CALL t` is
refused at that statement, after running and rolling back the ones before it.
Checked: a refusal, never a wrong answer, and `CREATE EXTENSION x` restores it. The handler's
comment claims "every stored text that names one of its functions"; `docs/spec/extension.md` §5
lists the same five sources, so spec and code agree and both omit templates (built later).
`template.md` does not mention extensions. KG-467 covers only the concurrent race.
Proposal: add `sys.templates` as a source, and to `extension.md` §5. Trade-off: one more declaration
scan per `DROP EXTENSION`, and a drop that succeeds today would be refused.

### 01-4. The column-less `CREATE TABLE <name>` form can only refuse, yet has its own handler and opens a write transaction to do so

Lens: dead
Severity: low
Confidence: high
Where: `:5823-5860`, its one caller `:2581`; `manual/sql/sql.md:3607`
Scenario: every arm of the handler is a reply, and its last line is an unconditional refusal. It
still goes through `InDdlStatement`, which opens and ends a write scope and installs the DDL undo
hook. Paid per such statement, which no working client sends.
Checked: the earlier audit's F20 (`docs/pending/whole-engine-audit-unverified-findings.md`) removed
the inner catalog call only; the handler and its scope remain. The comment gives one reason for the
scope: inside `BEGIN` the refusal must fail the transaction as any DDL's does.
Proposal: route the form to the SQL parser, which refuses a missing column list at its byte, and
delete the handler and the manual's paragraph. Trade-off: the refusal's text changes, and
`EXISTS` is no longer answered for this form.

### 01-5. `BACKUP` splits its words on space and tab only, so a newline between them is refused with a misleading message

Lens: risk
Severity: low
Confidence: high for the splitter; medium that a client sends it
Where: `:2773-2816`, routed at `:2736`
Scenario: over KWP a statement's text may hold newlines. `BACKUP\nSTATUS` routes to `HandleBackup`,
because the router's tokeniser takes any whitespace, but `SplitBackupWords` returns one word
`BACKUP\nSTATUS`, so the verb is empty and the command is refused. A newline after the verb glues
the verb to its argument the same way.
Checked: an admin surface, and it only refuses. No entry found by grep.
Proposal: use the whitespace test `SplitFirstToken` uses. Trade-off: none found.

## Recorded and still open

- KG-097: a cancel, a closing connection and `statement_ceiling_ms` are not observed in the lock,
  slot and purge waits (`:510-839`, `:1107-1258`, `:1485-1504`, `:1559-1589`). Added by this
  reading: a relation-lock wait restarts its deadline while the holder reports progress
  (`:1192-1203`), so behind a long relation-`X` build it cannot be cancelled for the build's length.
- KG-489: a call's lock waits share one fault net, and its last `SELECT` holds the core to its end.
- KG-130: `SYNC` (`:2902-2925`) runs the log sync and the whole store's writeback on the reactor.
- H79 (`docs/pending/v3-4-and-architecture-audit.md`): the lock-wait skeleton is hand-kept in three
  drivers; `AwaitAdvisoryLock` (`:1260-1339`) is now a fourth.
- `known-gaps.md` (DD): a long `PURGE INDEX` can hold another core's DDL to its fault net (`:6536`).
- In the code's own comment, no entry found: `CREATE INDEX` replies a literal `entries=0`, false
  over a populated relation (`:5864-5877`).

## Checked and sound

- Every wait drops or carries its wake and wait-for edge on every exit, deadlock and net included.
- The online build's drain re-arms its slot under the latch that read the holders: no lost wakeup.
- The per-statement members are set and harvested inside one synchronous window; `out` carries them on.
- No foreign structural-refusal note reaches a re-run: each resume clears it or has passed its deadline.
- A structural re-run does not double an assertion reservation today: post-reservation conflicts set no
  note. `EndWrite`'s structural arm could still ask `reservation_free`, as its pool arm does.
- A `CALL` never commits over a discarded page-miss run: `top_level=false` never arms the refusal.
- `BuildRun` tails re-stamp boundary and durability; the undo hook is off across every yield.
- The lifetime sweep skips a connection in flight, so no suspended build or wait loses its transaction.
- `ADVISE PLAN` writes no log, so its absence from the archive gate (`:2407`) is right.
- Linker-dropped names of this class are `...ForTest` seams and counters only tests read: no dead weight.
