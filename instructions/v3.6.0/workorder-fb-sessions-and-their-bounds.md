# Work order FB - sessions: a cancel that is taken, a placement that knows core 0, and bounds that hold

Status: **CLOSED NARROW 2026-11-30** on `wf-fb` (opened from `6371fb3fb`,
workflow mode, auto gate, runner run 1796067270935; §7 is the record):
KG-103 and KG-272 retired; KG-042, KG-098, KG-265, KG-267, KG-270 and
KG-375 narrowed; KG-097, KG-376 stated; the rest stand. Written 2026-11-29 (`instructions/v3.5.0/raft-marks-2026-11-29.md` §10),
on the operator's word *"Sort out the items of the known gaps that no
milestone has dealt with, and write milestones so that all of them are
covered. It need not be one to one: work out what must come before what,
number them, then commit and push all of it."* (given in Korean, rendered
here). Order 6 of the seventeen written on that word;
`instructions/v3.5.0/known-gaps-coverage.md` holds the whole sequence and the entry-by-entry
map. Written by CLA in a claude.ai session in the main checkout on `main` at
`41da315bf`, documents only, no worktree; the clone is shallow and holds no
tag, so no `git describe` is given. **Nothing was built, run or measured.**
Every entry of §1 is taken from `docs/inflight/known-gaps.md` at `41da315bf`
and carries that entry's own verification commit; **none was re-verified in
the session that wrote this order**, and §1's "reading" column is CLA's
first reading of the entry's text, not of the tree. **No item of §3 is
marked**: each carries CLA's proposal, and FB-S0 waits for the operator's
word.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` with its results file; `[design]` CLA's,
unbuilt; `[quiet-wrong]` where a wrong choice turns a correct answer into a
wrong one with no error. Everything below §1 is `[design]`.

Related: `docs/inflight/known-gaps.md`: "Multi-core state", "Statement
scheduling", "Placement per transaction (BL)", "Streamed replies (CE)",
"`READ ONLY` transactions (CS)", "Locking reads (DC)", "Connections and
sessions (DJ)"; `instructions/v3.5.0/known-gaps-coverage.md`.

## 0. What FB is

Kind: sessions, connections, the balancer, streamed replies.

What a client and an operator can rely on about a session is narrower than
the settings read. The lifetime ceiling bounds explicit transactions only
and defers to a running statement; a cancel is observed only at a yield or
the next frame; an uncapped portal's reply is unbounded; the balancer does
not know core 0 runs the group-commit drain; a declared partition does not
always bring a reader inside its bar; `max_connections` bounds sessions and
not sockets; and the three connection keys are boot keys. These are the
entries CN-10's "unbounded sessions, bounded transactions" would rest on.

## 1. The entries, as read in `known-gaps.md` at `41da315bf`

21 entries. `KG-<n>` is the entry's position in the file at `41da315bf`,
counted over its top-level entries, the number `instructions/v3.5.0/known-gaps-coverage.md` uses
and EW-S1 would write into the file; `line` is the entry's first line there.
Reading: `fix` - a change to the engine or a tool; `prove` - a cell or a rig
that reaches the window, the entry being unverified; `cell` - coverage only;
`measure` - a figure to take or attribute; `mark` - the operator's decision
before anything is built; `state` - moved to the owning spec as a fact;
`strike` - closed or superseded in the tree.

| KG | line | section of `known-gaps.md` | entry | reading | stage |
|---|---|---|---|---|---|
| KG-042 | 598 | Multi-core state | The transaction lifetime ceiling bounds explicit transactions only, and defers to a statement that is running | fix | FB-S1 |
| KG-097 | 1557 | Statement scheduling | A cancel is observed only where a walk - a `SELECT`'s or a write's - or a build run (a relation-`X` build, `GATHER STATISTICS`, `PURGE INDEX`) yields, or at the next frame | fix | FB-S2 |
| KG-098 | 1566 | Statement scheduling | A core holds at most 256 suspended walks | fix | FB-S1 |
| KG-101 | 1634 | Placement per transaction (BL) | BL-S3's balancer places readers on core 0 under a bulk writer | fix | FB-S3 |
| KG-103 | 1654 | Placement per transaction (BL) | The staleness test assumes an idle reactor publishes often | fix | FB-S3 |
| KG-104 | 1658 | Placement per transaction (BL) | BL-R5 is built only in part | mark | FB-S3 |
| KG-106 | 1669 | Placement per transaction (BL) | BL-R7's remainder: a declared partition does not bring a `transactional` reader inside 2x its isolated p99 | fix | FB-S3 |
| KG-265 | 2911 | Streamed replies (CE) | A parked walk is bounded by the lifetime ceiling's value, 60 s by default | fix | FB-S1 |
| KG-266 | 2928 | Streamed replies (CE) | Only a walk longer than one slice streams | fix | FB-S2 |
| KG-267 | 2937 | Streamed replies (CE) | A cancel of a parked walk is read on its core's next poll | fix | FB-S2 |
| KG-270 | 2957 | `READ ONLY` transactions (CS) | A `READ ONLY` transaction holds a reader-lease slot for its whole life | fix | FB-S1 |
| KG-271 | 2963 | `READ ONLY` transactions (CS) | Only the declared form is cheap | mark | FB-S5 |
| KG-272 | 2968 | `READ ONLY` transactions (CS) | KWP has no access byte | fix | FB-S4 |
| KG-352 | 3693 | Locking reads (DC) | Nothing bounds the reply of an uncapped portal | fix | FB-S1 |
| KG-370 | 3799 | Connections and sessions (DJ) | `max_connections` bounds sessions, not sockets | fix | FB-S4 |
| KG-371 | 3807 | Connections and sessions (DJ) | A refused session has paid for its handshake | fix | FB-S4 |
| KG-372 | 3810 | Connections and sessions (DJ) | The idle close tells best effort | fix | FB-S4 |
| KG-373 | 3815 | Connections and sessions (DJ) | The idle timeout is loose by a quarter | fix | FB-S4 |
| KG-374 | 3818 | Connections and sessions (DJ) | A debug text session is closed by the timeout and counted nowhere | fix | FB-S4 |
| KG-375 | 3820 | Connections and sessions (DJ) | The three keys are boot keys | fix | FB-S4 |
| KG-376 | 3823 | Connections and sessions (DJ) | No per-role, per-user or per-address limit | fix | FB-S4 |

## 2. Rules

- **FB-R1.** A bound a setting names is the bound that holds, or the
  setting's text says what it does not reach (`CLAUDE.md`: never accept a
  spelling and enforce something else).
- **FB-R2.** No session-wide state is added that a statement's path reads
  under a latch.
- **FB-R3.** The balancer's inputs stay words a core publishes; no core
  reads another's structures.
- The standing rules: `CLAUDE.md`'s Session Workflow and hard invariants,
  `docs/rules/rules.md`, `bench/README.md`, and the measurement budget.

## 3. Items for the operator (FB-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| FB-Q0 | Is FB opened, and with what scope? | the entries of §1; S0 first | (b) the cancel and the bounds only (S1, S2) | (a) - CLA's proposal, adopted under auto gate (runner run 1796067270935) |
| FB-Q1 | An autocommit statement and the lifetime ceiling (KG-042). | a statement ceiling of its own, off by default, taken at a slice boundary as a cancel is | (b) the transaction ceiling extended to autocommit; (c) stated only | (a) - CLA's proposal, adopted under auto gate (runner run 1796067270935) |
| FB-Q2 | A cancel of a statement that never yields (KG-097). | follows FA-S1: wherever a statement gains a yield it gains the cancel; what still does not yield is listed in `protocol.md` | (b) a write's cancel undone after the fact | (a) - CLA's proposal, adopted under auto gate (runner run 1796067270935) |
| FB-Q3 | The balancer and core 0 (KG-101, KG-104, KG-106). | core 0's drain is published as a load word the placer reads; re-measured in BL's cells after DY | (b) core 0 always a batch core; (c) left until DY closes | (a) - CLA's proposal, adopted under auto gate (runner run 1796067270935); DY is abandoned, so the re-measurement has no roll fix to wait for |
| FB-Q4 | Lazy id assignment for an undeclared read-only `BEGIN` (KG-271). | the operator's: the census is `docs/pending/lazy-id-assignment-census.md` | - | not built in FB: lazy id assignment stays the census's (`docs/pending/lazy-id-assignment-census.md`) and KG-271 stands - CLA's proposal, adopted under auto gate (runner run 1796067270935) |
| FB-Q5 | Per-role, per-user and per-address limits; the keys as run-time settings (KG-375, KG-376). | the keys become `SET`table by an admin; the per-role limits are named and not built | (b) both built; (c) neither | (a) - CLA's proposal, adopted under auto gate (runner run 1796067270935) |

## 4. Stages

| stage | what | entries | ends in |
|---|---|---|---|
| **FB-S0** | the census: each entry re-read; BL's mixed cells re-run at the opening commit | all of §1 | the cells' figures; what CZ and BL-S4 already moved |
| **FB-S1** | the bounds: the ceiling, the suspended walks, the reader-lease slot, an uncapped portal | KG-042, KG-098, KG-265, KG-270, KG-352 | FB-Q1 marked; each bound has a cell at its edge |
| **FB-S2** | the cancel and the streamed reply | KG-097, KG-266, KG-267 | a cancel over the wire against a parked walk and a write's pause |
| **FB-S3** | placement | KG-101, KG-103, KG-104, KG-106 | BL's bar (v) read in every mixed cell, not one |
| **FB-S4** | connections and the access byte | KG-272, KG-370, KG-371, KG-372, KG-373, KG-374, KG-375, KG-376 | FB-Q5 marked |
| **FB-S5** | the transaction's cost where nothing is written | KG-271 | FB-Q4 marked |
| **FB-S6** | the close | - | the operator's word on landing |

Each stage lands carrying "overhead not measured; measured at the
milestone's close", and the close updates `known-gaps.md`, the owning specs,
this order's row in `index.md` and in `instructions/milestones.md`.

## 5. What FB does not do

- It builds no session scheduler inside `foreground` (BL's rung 3, not
  opened).
- It takes up no concept note; CN-10 is cited, not opened.

## 6. What must be met first, and what waits for it

**Before FB**: EW-S1, EZ and FA-S1. DY must be met before S3's
re-measurement means anything: the stall it measures is the roll's.

**FB before**: FL.

## 7. Stage log (CLA, appended as stages land)

**FB-S0, the census - landed narrow, 2026-11-30, on `wf-fb` over
`6371fb3fb`, documents only.** `[source-read]` Every one of §1's 21 entries
still stands in `docs/inflight/known-gaps.md` at `6371fb3fb`, under the
number §1 gives it, at a line moved by EW and EZ's edits (KG-042 at 638,
KG-097 at 1647, KG-101 at 1724, KG-265 at 2974, KG-352 at 3743, KG-370 at
3856). Read against the tree: KG-098 and KG-270 are one bound,
`txn::kMaxRegisteredReaders` (256, `include/kds/txn/manager.hpp:214`);
KG-042's first two bullets and KG-265's first are one missing bound, a
statement's own; KG-097 and KG-267 stand as written (FA-S1 gave more
statements a yield, and each took the cancel with it, `protocol.md` §10).
**What S0 did not do, cut to fit the run's budget**: BL's mixed cells were
not re-run, so no figure of KG-101 or KG-106 is taken at the opening
commit; and DY, which S3's re-measurement was to wait for, is abandoned
(`instructions/milestones.md`), so the roll stall KG-106 attributes stands
unmoved. FB-Q0..Q5 are marked in §3 as CLA's proposals adopted under the
auto gate. No code changed, so no review and no suite ran for this stage.

**FB-S1, the bounds - landed narrow, 2026-11-30, on `wf-fb` over
`a58eb6bde`.** Built:

- **KG-042, KG-265, narrowed: a statement ceiling** (FB-Q1 (a)).
  `statement_ceiling_ms`, a boot key, `0` (off) by default: every
  listener's sweep (`TcpServer::CancelOverdueStatements`, a period of
  `max(ceiling / 8, 1 ms)`) sets the session's cancel flag of a statement
  that has run for the ceiling, autocommit or not, so the statement ends
  `CANCELLED` where a cancel is taken (`protocol.md` §10). No clock is read
  on a statement's path: a per-connection count is bumped at submission
  where the key is set, and a statement's start is the sweep's first sight
  of it. A statement that reaches no cancel point runs to its end and the
  ask lapses with it (`OnStatementComplete` takes the flag), so it refuses
  no next frame; a `C_CANCEL` landing in that statement lapses too (the
  review's spec fix). The client is told `CANCELLED`, not why (stated, as
  KG-265's park). Cell:
  `StreamingReplyTest.AStatementPastTheStatementCeilingIsCancelledThoughItsClientReads`,
  mutation-checked (the `RequestCancel` removed, it fails).
- **KG-098, KG-270, narrowed: the reader-lease bound is 4,096 a core**
  (256 before), with two summary words over the bitmap so a register finds
  a free word in one `countr_one` and a bound visits only held words; the
  edge cells (`TxnManagerTest.SlotExhaustionIsOutOfSpaceAndAReleaseReopensIt`,
  `ReadOnlyTxnTest.TheLeaseRegistryIsTheOnlyCapAndItsRefusalNamesTheHolders`,
  `MidWalkWaitTest.AWriteRefusedAtItsSnapshotLeavesNoTransactionBehind`)
  follow the constant to its new edge. The entries stand at the new number.
- **KG-352 not built**: an uncapped portal's reply stays unbounded; a bound
  there refuses a result that is answered today, a contract change no
  setting names (FB-R1 is met by the entry's text and `protocol.md`).

Review (`critics-developer`): no correctness bug; applied - the
`protocol.md` sentence on a `C_CANCEL` lapsing with the ceiling's ask (the
reviewer's edit), the bound stated as the ceiling plus two sweep periods,
a test-local declaration; rejected - none. Suite: `ctest -LE bs-nightly`
on the S1 tree, 5,603 of 5,604 passed (5 disabled or skipped); the one
failure, `DdlFenceRigTest.AWriterOnAPeerOutlivesTheFaultNetBehindACreateTransitionOnCoreZero`
(EZ-S4's cell), failed its non-vacuity check - the transition build ended
inside the 50 ms net - in 1 of 10 runs alone as well; its net is now 20 ms
and the three cells of its family passed 30 of 30. The review's and that
fix's tree is covered by the S2 suite. Overhead not measured; measured at
the milestone's close.


**FB-S2, the cancel and the streamed reply - landed narrow, 2026-11-30, on
`wf-fb` over `71b0535e6`.** Built:

- **KG-267, narrowed: a cancel kicks.** A hit in the instance's
  `CancelRegistry` stores the session's flag and then kicks every core
  through the instance's wake registry (`CancelRegistry::AttachWakers`,
  wired in `Expeditor::Start` beside each waker table), so a walk parked on
  its socket reads the flag at a poll its core's idle block does not hold
  back. Every core, not the session's: a session moves at a transaction's
  head and the entry does not follow it, and a cancel is rare. Cells:
  `StreamingReplyTest.ACancelOverTheWireEndsAParkedWalk`
  (`C_CANCEL` over the wire against a parked walk: it lets go of its
  relation and ends `CANCELLED`) and
  `CancelRegistryTest.AHitKicksEveryCoreAfterItsFlagAndAMissKicksNone`,
  mutation-checked (the kick removed, it fails; the wire cell alone did not
  kill that mutant - the rig's other traffic moves its kick count - so its
  kick assertion was dropped for the registry cell).
- **KG-097, stated** (FB-Q2 (a)): a statement gains the cancel where it
  gains a yield, `protocol.md` §10 lists what does not yield, and no
  write's cancel is undone after the fact. No cell drives a write's pause
  cancel over the wire; S2's "a write's pause" is not met.
- **KG-266 not built**: a reply whose walk ends inside its first slice is
  sent at completion; streaming it earlier is a send at a point the walk
  does not stop at, and CE-S0 bounded what it could hide at 5-12 %.

Review (`critics-developer`): no production bug; applied - a data race in
the wire cell (the registry's wakers attached after the rig's threads
started; now attached in `OpenWith` before `Start`, the reviewer's fix),
`tcp_server.cpp`'s park comment that said a cancel kicks nothing, and the
wire cell's name (it asserts no kick); rejected - none. Suite: `ctest -LE
bs-nightly` on the S2 tree before the review's fixes, 5,606 of 5,606
passed (5 disabled or skipped); after them the 29 cells of
`StreamingReplyTest`, `CancelRegistryTest` and `ConnectionLimitsTest`
passed, and the S3 suite covers the rest. Overhead not measured; measured
at the milestone's close.

**FB-S3, placement - landed narrow, 2026-11-30, on `wf-fb` over
`7db110667`.** Built:

- **KG-103, retired.** The staleness test's premise - an idle block under
  three load windows - is asserted by the build of the block a server runs
  (`SchedulerConfig`'s default, 10 ms; no key sets it), in
  `src/server/load_placer.cpp`; `sched.md` §5 states it.
- **KG-101, KG-104, KG-106 not built.** FB-Q3 (a) is marked, but the
  drain word it proposes rests on a premise - that readers placed on core 0
  are what BL's bar (v) misses by - that S0 did not re-measure (BL's mixed
  cells cut for budget), and DY, whose roll fix the re-measurement was to
  follow, is abandoned; CLAUDE.md's "re-measure a premise before building
  the fix" holds the build back. The three entries stand; S3's "BL's bar
  (v) read in every mixed cell" is not met.

Review (`critics-developer`): correct; applied - the two conjuncts merged
into one tied to `kStaleNs`, and `load_placer.hpp`'s comment no longer
calls the block a key; rejected - none. Suite: `ctest -LE bs-nightly` on
the S3 tree before the review's edits, 5,606 of 5,606 passed (5 disabled
or skipped); the edits are a compile-time assertion and a comment, the
build passed and the placer cells passed after them. Overhead not
measured; measured at the milestone's close.

**FB-S4, connections and the access byte - landed narrow, 2026-11-30, on
`wf-fb` over `68a7e1bbb`.** Built:

- **KG-272, retired: the access byte.** `C_TXN_BEGIN {durability u8,
  [access u8]}` - `0` the session default (and absent), `1` `READ WRITE`,
  `2` `READ ONLY`, else refused malformed with nothing opened - offered
  under `TXN_ACCESS` (capability bit 5); the transaction is the one `BEGIN
  ... READ WRITE | READ ONLY` opens, refusals included (`protocol.md` §9).
  `tools/kwp.py`'s `begin(access=)`. Cell:
  `KwpSessionTest.TheAccessByteOpensReadOnlyOrReadWriteAndAnUnknownOneIsRefused`.
- **KG-375, narrowed: `SET MAX_CONNECTIONS [=] <n>`** (FB-Q5 (a), admin):
  writes the instance's one cap, now an atomic, read by every core's next
  handshake; a session already seated keeps its seat; a restart reads the
  key again. `reserved_admin_connections` and `idle_session_timeout_s`
  stay boot keys (CLA's narrowing of FB-Q5 (a), adopted under auto gate
  (runner run 1796067270935): the reserve is defined beside a boot cap and
  the idle sweep's timer is registered at attach). Cells:
  `ConnectionLimitsTest.AnAdminRaisesTheCapOfAFullServerWithoutARestart`,
  mutation-checked (the store removed, it fails), and
  `ConnectionLimitsRoleTest.SetMaxConnectionsIsAnAdminStatement`.
- **KG-376, stated**: named and not built, as FB-Q5 (a) proposes.
- **KG-370, KG-371, KG-372, KG-373, KG-374 not built**: each stands as
  written; none is a bound a setting names that the code does not keep
  (FB-R1) - a pre-handshake socket cap, a cheaper refusal, a guaranteed
  goodbye, a tighter sweep and a text-port count are each a new behaviour
  this run did not take on.

Review (`critics-developer`): no correctness bug; applied - the
1,000,000 ceiling made one constant (`kMaxConnectionsCeiling`,
`connection_limits.hpp`), `kwp.py`'s comment (the tool offers no
capability bits), `OnTxn`'s comment; rejected - refusing bytes after the
access byte (a behaviour change for clients that send them today, outside
KG-272). Suite: `ctest -LE bs-nightly` on the S4 tree before the review's
edits, 5,609 of 5,609 passed (5 disabled or skipped); after them the build
passed and the 91 cells of `ConnectionLimits*`, `KwpSession*` and
`CancelRegistry*` passed. Overhead not measured; measured at the
milestone's close.

**FB-S5, the transaction's cost where nothing is written - landed narrow,
2026-11-30, on `wf-fb` over `37f10ee7f`, documents only.** FB-Q4 is marked
"not built in FB" (CLA's proposal, adopted under auto gate (runner run
1796067270935)): lazy id assignment changes when a transaction draws its
id and logs `TXN_BEGIN`, which the census in
`docs/pending/lazy-id-assignment-census.md` holds for the operator, and
the cheap form already exists - `BEGIN READ ONLY`, askable over KWP since
FB-S4's access byte. KG-271 stands, its text pointing at both. No code
changed, so no review and no suite ran for this stage.

**FB-S6, the close - 2026-11-30, on `wf-fb` at `8a471bcc9`.** The close
A/B (`ck-tester`, `bench/v3.5.3/results-fb-close-v3.5.3-91-g8a471bcc9.md`):
`v3.5.3-91-g8a471bcc9` against `6371fb3fb`, Release, interleaved, 10
rounds, three cells - `select-1c-1000` +2.1 % (CPU 0.979 of OLD),
`upd-1c-1000` -1.5 % (CPU 1.016), `insert-4c-1000` -8.1 % (CPU 1.089)
inside rate spreads of 18-35 %, 20-31 % and 26-88 %: **no cell slower
outside its spread.** Priced: the reader-lease registry's summary words on
every bound publish and the ceiling's branch at submission. Not priced: a
full registry, a non-zero statement ceiling, the cancel kick, the access
byte, `SET MAX_CONNECTIONS`. Cut for the budget: the 200- and 10,000-row
sizes, `upd-4c`, the hot and `strict` cells, PostgreSQL. **Closed narrow**:
S0 re-ran no BL cell; S2 drives no write's pause cancel over the wire; S3
built nothing for KG-101, KG-104 or KG-106; S4 left KG-370..374 and S5
KG-271 standing. Every stage's suite ran green on its tree (S1: 5,603 of
5,604 with one non-vacuity failure fixed in its cell and re-run 30 of 30).
Merged into `dev` at the close; the push of `dev` was refused for approval
during the run, so `dev` is merged locally and the push is owed.

