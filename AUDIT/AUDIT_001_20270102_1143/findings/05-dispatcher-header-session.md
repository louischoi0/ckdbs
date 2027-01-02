# 05 - dispatcher header and session

Worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Every claim is `[source-read]` unless tagged; nothing was built or run.
`cd.cpp` is `src/server/command_dispatcher.cpp`.

## Coverage

Every line of the slice was read: `command_dispatcher.hpp`, `session.hpp`, `statement_epoch.hpp`, `transaction_placement.hpp`, `load_placer.hpp/.cpp`, `priority.hpp/.cpp`, `read_borrow.hpp`, `role.hpp`, `config_file.hpp/.cpp`, `main.cpp`.
Read beside it: all of `Config::ApplyFile` (`src/server/expeditor.cpp:223-1055`), `sched/core_load.hpp`, the move and adopt code in `src/server/tcp_server.cpp`, `connection_handoff.cpp`, and in `cd.cpp` the waits, `StageStatement`'s callers, `EndWrite`, `RunWalkWrite`, `HandleReset`. `cd.cpp` was not read whole; each per-statement member was followed to its use sites.

## Findings

### 05-1. A short session that shares a core with one long statement can never leave it, because the placer's session count misses a statement that began in an earlier window

Lens: perf
Severity: medium
Confidence: high (each link read); the size of the effect is not measured
Where: `src/server/tcp_server.cpp:748-756`; `src/sched/scheduler.cpp:572-574`; `src/server/load_placer.cpp:52-55`
Scenario: `cores = 4`. Session A (`normal`) runs one aggregate scan that lasts 10 s on core 1. Session B sends autocommit point reads, also on core 1; the other cores are idle. `active_now` is raised only when a statement is dispatched, and is zeroed at each 50 ms window. From the second window on, only B counts, so `active_sessions = 1`. `Decide` then computes `share = busy / 1 = 1,000,000` and `gap = 1,000,000 - 0`, and `share < gap` is false. B stays on core 1 until A ends, each of its reads queueing behind A's slices (up to 64 pages or 2 ms), with three cores idle. With A counted, `share` is 500,000 and B moves at its next head.
Checked: `active_now` has one increment (grep over `src`, `include`). A long statement's own head cannot move it, so B is the only session that could go. The rule's text calls the excluded case "a lone session, whose share is its core's whole busy" (`load_placer.hpp:25-27`); B is not alone. KG-106 reads no harm to readers beside a `normal` walker, but not whether that walker's single statement outlived a window. `tests/load_placer_test.cpp` sets `active_sessions` by hand, so it does not exercise the count. A session that declares `analytic` avoids it through the partition.
Proposal: count the sessions with a statement in flight at the window's end as active too - `max(active_sessions, queued_foreground)` uses a word already in the slot. Trade-off: parked lock and commit waiters are in `queued_foreground`, so `share` reads low on a wait-heavy core and moves get easier; a separate in-flight count is exact and costs one more word.

### 05-2. When the first batch-level session appears, every interactive session on the batch cores moves to one and the same core, and between CPU-saturated cores the imbalance is never corrected

Lens: scaling
Severity: medium
Confidence: high for the common target and for the missing correction; medium for how often an instance is that saturated
Where: `src/server/load_placer.cpp:30-43` (partition move), `:45` (the guard it skips), `:55` (the margin); `include/kds/server/load_placer.hpp:30-31`, `:41-43`
Scenario: `cores = 8`, 200 busy interactive sessions, 25 a core. One session runs `SET PRIORITY analytic`. Cores 0 and 7 become batch cores, and each of their 50 sessions moves at its next head to the least busy interactive core. That word is republished at most once per 50 ms window, so sessions whose heads fall in one window read the same words and pick the same core, which can end with 75 sessions beside cores with 25. Rebalancing needs `busy[h] - busy[l] > 200,000`. Where both cores are CPU-bound both read about 1,000,000, the gap is about 0, and nothing moves while the load lasts. Where they are not saturated, one session leaves per window, after a 500 ms dwell.
Checked: the header states the hazard for load moves ("every head in one window reads the same words and would leave for the same core", `:30-31`) and then exempts partition moves from the guard. `known-gaps.md` KG-100 to KG-107 do not record it, nor does `sched.md` §5. The load-move path has a smaller form of it: the guard is per source core, so several cores can each send one session to one target in a window.
Proposal: spread partition moves over the side (for example rank the side's cores by load and index by a hash of the session id), and let `Decide` compare sessions a core when both cores read saturated. Trade-off: a spread move may choose a core that is not the least busy; the session tie-break needs 05-1's count to be right.

### 05-3. A `readonly` session can take a quarter of the cores (half at two cores) from every other session with `SET PRIORITY`, where the permission rule's stated reason is that it cannot

Lens: risk
Severity: low
Confidence: high for the behaviour; the level's openness to anyone is a recorded design choice
Where: `src/server/command_dispatcher.cpp:2298-2305` (role floor and its reason), `:21814-21819`; `src/server/load_placer.cpp:60-70`; `src/server/connection_handoff.cpp:31-35`
Scenario: `auth = scram`, `cores = 2`. A `readonly` user sends `SET PRIORITY background` and then stays idle. `BatchSessions` is 1 for as long as that connection lives, so every other session is moved off core 0 and none may return: the instance serves its whole interactive load on one core. Repeating `SET PRIORITY` between two levels also triggers 05-2's move each time. The code admits `readonly` because "the one level that could take from others, `transactional`, is checked against the admin role"; `transactional` is placed exactly like `normal`, and the two open levels are the ones that take.
Checked: the order records that `analytic` and `background` are for anyone and that an idle batch core is "the cost of the partition" (`instructions/v3.4.0/workorder-bl-session-balancer-priority-affinity.md:396-397`, `:421`), so the cost is accepted; the access consequence is not stated there or in `manual/sql/sql.md:3183`. `idle_session_timeout_s` bounds an idle one, and is off by default.
Proposal: activate the partition by batch sessions that ran a statement recently rather than by declared ones, or require `readwrite` for the two levels. Trade-off: the first makes the partition flap with bursty batch work unless it has a hold time; the second changes a user-visible permission and is the operator's to mark.

### 05-4. `--add-user` glues the new user onto the last line of a users file that has no final newline, reports success, and leaves a file the server refuses

Lens: risk
Severity: low
Confidence: high
Where: `src/server/main.cpp:201-208`; `src/server/auth.cpp:36-84`; `src/server/scram.cpp:253-258`
Scenario: an operator edits `users_file` in an editor that writes no trailing newline, then runs `--add-user bob`. `FileCredentialStore::Parse` accepts the file first, since it reads a last line without `\n`. The append writes `bob readonly SCRAM...` directly after the previous verifier, and the tool prints that bob was added. At the next start the last line's server key runs on into `bob readonly ...`, which is not one SHA-256 sized base64 value, so the file is refused and no user of it can log in until it is repaired by hand.
Checked: no code between the parse and the append looks at the last byte. The duplicate check holds the whole text in `buf`, so the information is at hand.
Proposal: write a `\n` first when the existing text is non-empty and does not end in one. Trade-off: none found.

### 05-5. Some command-line flags accept text that is not their value, and `--add-user` beside `--restore-from` leaves a restore laid out but not recovered

Lens: risk
Severity: low
Confidence: high
Where: `src/server/main.cpp:368-372`, `:395-396`, `:413`, `:428`, `:483`, `:595-623`
Scenario: (a) `--port 5432abc` listens on 5432, as `atoi` stops at the letter; `--debug-text-port` is the same. (b) `--config` as the last argument with no value is skipped, and the start is then refused for a missing `buffer_pool_frames`, which does not name the cause. (c) `--restore-target -5` passes `strtoull` and becomes a target near 2^64. (d) `--restore-from X --add-user bob` lays the backup out over the data path, prints "recovering", adds the user and exits, with no recovery run.
Checked: the config file's own numbers go through `from_chars` with a whole-string test (`config_file.cpp:133-134`), so only flags are affected. For (b), `Expeditor::CheckMachine` is what refuses (`expeditor.cpp:1073`). For (d), the next plain start recovers the laid-out files, but it does not run `CheckTornPagesHealed`, which only a start with `--restore-from` runs (`main.cpp:655`).
Proposal: parse flag numbers with the config file's routine, refuse a valueless `--config` by name, and refuse `--add-user` beside a restore as `--role` without `--add-user` is refused. Trade-off: a script that relies on the lax forms stops working.

### 05-6. `claim_first_spent` compares a per-core statement number after a session has moved cores, so one claim-first re-run can be withheld

Lens: risk
Severity: low
Confidence: high for the mechanism; the coincidence it needs is rare
Where: `include/kds/server/session.hpp:536-542`; `src/server/command_dispatcher.cpp:1391`, `:645`, `:22546`
Scenario: a session spends its claim-first re-run in statement N of core 1, leaving N on the session. It moves to core 2, whose dispatcher numbers its own statements, and its statement there is also number N. If that statement loses to a later commit, `claim_first_spent() != parking_statement_` is false and the client is given a retryable `TxnConflict` the engine would have answered itself. No row is wrong.
Checked: the comment's premise, "a statement's id is never reissued", holds for one dispatcher only: `last_statement_` is a member, one per core. The value is cleared only when a pre-claim is refused (`cd.cpp:21933`), and `MoveConnection` does not touch it.
Proposal: zero it at each statement's start in `DispatchAsync`, beside `set_miss_refusals(0)` (`cd.cpp:1398`). Trade-off: one store a statement.

### 05-7. The dispatcher's synchronous `Dispatch` and its fallback `own_*` stores exist for test fixtures, and the server carries them on every core

Lens: dead
Severity: low
Confidence: high for `Dispatch` (the linker drops it and no caller exists in `src`, `include`, `tools`, `contrib`); medium for the stores, whose production wiring was not checked one by one
Where: `src/server/command_dispatcher.cpp:2051-2057`; `include/kds/server/command_dispatcher.hpp:4050-4098`, `:4218-4220`, `:4476`, `:4537`
Scenario: none; this is weight. Thirteen `own_*` members are default targets of pointers that an instance replaces with its shared objects, so each core also holds an unused plan table, template table, access statistics and so on. `cd.cpp` tests `txn_` against null on 37 lines and `locks_` on 39.
Checked: `DispatchInternal` is not dead: the KWP load server, the lifetime sweep's `ROLLBACK` and `EndUnfinishedCall` use the synchronous path. 02-7 and 06-8 report neighbouring parts of the same thing.
Proposal: have a fixture own one bundle of these objects and make the dispatcher take references, so that the null tests can go. Trade-off: a large change to test fixtures (`Dispatch` has over 2,000 uses in tests) for no change in behaviour.

## Recorded and still open

- H57 (`docs/pending/v3-4-and-architecture-audit.md:1042`): every transaction head reads each core's load slot on a line its owner writes every iteration. Still so (`core_load.hpp:50-83`, `load_placer.cpp:58-64`).
- H32 (same file, `:720`): at one core `tcp_server.cpp:748` still tests `wake_armed()`, so a one-core instance with the page reader's wake table bumps load words nobody reads.
- KG-101, KG-104, KG-105 and KG-106 (placement on core 0, round-robin hand-off, level not observable, FIFO inside `foreground`).

## Checked and sound

- Per-statement members: `StageStatement` clears them at its head and moves them onto the outcome before it returns, with no suspension inside. `written_row_` is cleared at `BeginWrite` and at a resume. `write_slice_clock_`, `write_vector_pages_`, `write_examined_`, `statement_trail_mark_`, `statement_binding_` and the boundary flag are saved in and restored from `ParkedWrite` or restarted.
- The thread-local structural note: every refusal exit after a park either follows a re-dispatch with no suspension between, or is past the deadline `RerunAdmitted` tests, so another statement's note cannot re-run a deadlock victim.
- `effective_durability_` is read at the commit wait with no suspension since the commit that set it.
- `ExecuteInsert` (KWP load) skips `StageStatement` but sets its own head instant and boundary; what it leaves behind is cleared by the next statement's head.
- Statement epochs: `Enter`'s store and sequentially consistent fence against the reclaimer's fence and acquire loads leave no order in which both miss each other.
- `RESET SESSION` restores all four settings and drops statements and portals; advisory locks end with the transaction. Role, commit bound and statistics stay by design.
- A moved connection carries no pointer to the source core: `KwpSession` holds instance objects only, its stream closures are re-armed at submission, and kept chains and typed writes are keyed by core or catalog fill.
- Settings: every known key is parsed and reaches a reader; intervals, widths and counts are range-checked (`IntervalNs`, `std::in_range`), and the half-life cooldown saturates.
