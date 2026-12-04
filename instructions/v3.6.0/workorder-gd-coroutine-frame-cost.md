# Work order GD - the statement's coroutine frames: every heap allocation a resident statement makes counted by site, the frames that need no suspension removed, and the frames that remain recycled per core through the promise's own allocation

Status: **CLOSED NARROW 2026-12-03** (§5a, §9: GD-S4), opened 2026-12-02 on `wf-gd` from `b838f688d`
(`v3.6.2-23-gb838f688d`), in workflow mode under auto gate (runner run
1796221502260): the whole milestone by the run's instruction, GD-Q0 to
GD-Q7 the operator's marks, every later mark §5a's and CLA's proposal.
**GD-S0 to GD-S4 landed: two frames cut (GD-S1), C2 built (GD-S3), a frame priced at 46 ns recycled and 201 ns uncached on the measuring host (GD-S4). Narrow: the change's server CPU is unmeasured on that host (H5's clause met on a rig that cannot resolve it, KG-517), H4 is shown at one core and for three shapes of six at four (KG-515), and no suite ran in a cache-on tree (KG-516)** (§5a, §9). Written 2026-12-02 (`raft-marks-2026-12-02.md` §4),
on the operator's words, each given in Korean and rendered here: *"Is there
any part where kdbs cannot move forward because of a limit of the C++
language?"*; then, to CLA's answer, which named the C++20 coroutine frame's
heap allocation as the one language cost that has changed a design in the
tree (§0) and proposed a per-core frame pool with the audit's two cuts as a
small milestone with its measurement, *"Write the milestone."* Written by
CLA in a claude.ai session on `gd-coroutine-frame-cost`, a branch of the
session's clone, from `6731f3d5` (`v3.5.3-283-g6731f3d5`, `origin/dev`),
documents only. **Nothing was built, run or measured.** §1 is read in the
tree at `6731f3d5`; every figure is quoted from its results file. **GD-Q0 to GD-Q7
marked (a) on the operator's word, 2026-12-02** (`raft-marks-2026-12-02.md`
§5).

**Engine work, measurement first.** GD counts before it changes anything
(GD-S0), removes the frames that never suspend (GD-S1), and builds the
recycling only if GD-S0's census says the frames that remain are worth it
(GD-Q3).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `6731f3d5`; `[measured]` quoted, with its results file;
`[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `include/kds/sched/coro.hpp` (the decision and its cost, lines
14-35); `docs/spec/sched.md` §3 (the rule "never the per-tuple path", line
47; the fail-stop on an allocation failure, line 48);
`docs/pending/v3-4-and-architecture-audit.md` H31 and H46 (both unassigned
to any order at `6731f3d5`); `instructions/v3.4.0/workorder-de-page-read-off-the-reactor.md`
§2 C3 (suspend in place, rejected "as the rules stand" because of the frame);
`instructions/v3.5.0/workorder-eu-prepared-chain-reuse.md` and
`bench/v3.5.1/results-eu-close-v3.5.1-137-g310648297.md` (the last order
that cut a point statement's fixed cost); `tools/dk_close.py` (M1, the
per-statement server CPU rig, and its same-binary control);
`bench/v3.5.3/results-fx-close-v3.5.3-250-g16e1e5f31.md` §1 (that rig's
floor); `include/kds/base/fail_stop.hpp`; `docs/rules/rules.md` §1.

## 0. What GD is

`[source-read]` ckdbs spells a wait as a C++20 stackless coroutine
(`sched.md` §3). The language gives no guarantee that a coroutine's frame
is not heap-allocated: the elision compilers may apply (HALO) is an
optimisation the standard permits and does not require, and it does not
apply across a frame the engine hands to a scheduler. `coro.hpp:26-30`
states the consequence - "a frame is a heap allocation. One per coroutine,
at first call" - and `sched.md:47` turns it into a rule: a coroutine is for
suspendable work "and never the per-tuple path".

**That rule has already decided one design.** DE's candidate C3 - the
descent made a coroutine that drops its pins at a miss and re-validates -
was rejected "as the rules stand", because "a coroutine frame is 'never the
per-tuple path'" (`instructions/v3.4.0/workorder-de-page-read-off-the-reactor.md`, C3). The
write walk's pause (DT) is a re-dispatch that parses and compiles the
statement again rather than a resumed frame (`sched.md:43`, "It is not a
coroutine").

**And the statement path pays the frames anyway.** The audit's H46 counts,
for one resident point `SELECT` over KWP, at least seven coroutine frames
(`DispatchAsync`, `AwaitStatementWaits`, `SelectRun::Execute`,
`ExecuteChain`, `ChainRunner::Run`, `RunStep`, `RunPointStep`), a
`make_shared<SelectRun>` and a heap-allocating `std::function`, at
`fba5529f`. H31: `AwaitStatementWaits` is entered after every dispatch
with nothing to wait for.

`[source-read]` Both still hold at `6731f3d5`:

- `src/server/command_dispatcher.cpp:1200-1207`: the comment says "The
  frame is allocated only where there is something to wait for"; the next
  statement is `co_await AwaitStatementWaits(...)`, unconditional. The same
  call is at `:1239`, `:1276` and `:1318`.
- `src/exec/step_vm.cpp:672-680`: `RunPointStep` is a `sched::Coro` whose
  body suspends nowhere and ends `co_return AcceptByKey(...)`; its sibling
  `RunKeySetStep` (`:692`) is a plain `Status` function, "Not a coroutine
  and never yields (CU-Q8)".
- `src/server/command_dispatcher.cpp:13284`, `:15043`:
  `std::make_shared<SelectRun>` per statement.
- `include/kds/sched/coro.hpp:72-124`: `promise_type` declares no
  `operator new`; every frame goes to the global allocator (glibc's; no
  other allocator is linked, `CMakeLists.txt`).
- `include/kds/sched/coro.hpp:424-427`: `MakeCoroTask` is a
  `std::make_unique<CoroTask>` per statement, and its `DoneFn` a
  `std::function` (`src/server/tcp_server.cpp:840-843`).

`[measured]` What a point statement costs today, for scale: about 2.4 to
2.9 us of server CPU at `cores = 1` in EU's rig (EU-S1 P3-K: pooled 2.924
to 2.446 us, `bench/v3.5.1/results-eu-s1-p3k-v3.5.1-131-gee7ccc80f.md`), and
6.6 to 7.0 us in DK's M1 rig (FX close §1), **whose own floor - a byte copy
of the same binary - is 0.02 to 0.32 us** (FX close, thesis (3)). **No
figure in the tree says what the frames cost.** GD is that figure, then the
cuts.

**What GD is for, in one line**: the frame's price is the one place where
the language's choice reached a ckdbs design, and it is a price the
language lets the engine set - through `promise_type::operator new` -
which ckdbs has not used.

## 1. The tree as read `[source-read]`, at `6731f3d5`

- **Ownership.** `Coro` is lazily started (`initial_suspend` suspends),
  suspends at its end, and is destroyed by its owner: `CoroTask` for a
  task (`coro.hpp:325`), `AwaitCoro`'s child `Coro` for a nested call
  (`coro.hpp:211`). A nested `co_await` never transfers symmetrically; one
  `Poll` resumes the deepest pending frame and loops through finished
  children (`coro.hpp:328-380`). So **every nested call is a frame and a
  suspension of its parent**, resumed inside the same `Poll`.
- **Where frames are created.** 69 `sched::Coro` functions across
  `src/exec/step_vm.cpp`, `src/server/command_dispatcher.cpp`,
  `src/server/tcp_server.cpp` and `src/wal/checkpointer.cpp` (a grep, not
  a census; GD-S0 makes it one).
- **Which thread frees a frame.** `[assumed]` the thread that made it: no
  work-stealing (`sched.md` §3), and a connection moves between cores only
  at a transaction's head carrying the statement's text, not a frame
  (`tcp_server.cpp`, BL-S2's comment, "Nothing per core travels"). The
  checkpointer's `RunTask` (`checkpointer.cpp:548`) and `RunHost`
  (`tcp_server.cpp:519`) are system tasks on a reactor. GD-S0 verifies it
  for every creation site (GD-R4).
- **An allocation failure stops the process** (`fail_stop.hpp`,
  `sched.md:48`): a new-handler aborts before `std::bad_alloc` unwinds.
  A frame allocation is under the same rule today.
- **The suspension audit** (`coro.hpp:268-303`, debug builds) is installed
  per core and checked at every suspension; nothing in GD moves it.
- **ASan** finds a use-after-free of a frame today because the frame goes
  back to the global allocator; a recycling cache would hide it unless the
  sanitiser builds bypass it (GD-R5).

## 2. The candidates `[design]`

**C1 - the frames that never suspend, removed.** Three cuts, each H46's or
H31's suggestion, each separately measurable:

- (a) `RunPointStep` a plain `Status` function, called as `RunKeySetStep`
  is. Every other `RunStep` arm that S0 finds never suspends is listed; only
  those S0 proves suspension-free are converted (GD-R2).
- (b) `AwaitStatementWaits` entered only when the outcome carries something
  it waits on (`page_wait`, `walk_pause`, a write block, a lock wait, a
  `select_run`, a `build_run`, a parked write - S0 lists the arms from the
  function itself, not from H46's list), at all four call sites, through
  one predicate so they cannot drift; the comment at `:1200-1202` made true.
- (c) `visit`'s capture reduced to `this` so the `std::function` stays in
  its inline buffer (H46 (3)), where S0 confirms it allocates.

**C2 - the frames that remain, recycled per core.** `promise_type` gains
`operator new(std::size_t)` and `operator delete(void*, std::size_t)` that
draw from a **thread-local recycling cache**: size classes (`[PROPOSED]`,
set by S0's histogram, GD-R6), each a free list of blocks that were each
obtained from `::operator new` and are returned to it when the class is
above its cap. A block carries its owning cache; a block freed on another
thread goes straight to `::operator delete` and is counted (GD-R4). No
lock, no atomic, no slab: a block is always a whole global allocation, so
any thread may free it to the global allocator. Above the largest class the
frame takes `::operator new` as today.

**C3 - the per-statement objects beside the frames.** The `CoroTask`, its
`DoneFn` and `SelectRun`: counted in S0; changed in GD only if S0 finds
them a share comparable to the frames' and the change is local (GD-Q4).
`WaitUntil`'s `std::function` predicate is a commit's, not a read's; S0
counts it and GD leaves it to GC, which owns the commit's wait.

**What GD does not propose**: a custom global allocator, a different
coroutine model, stackful fibers (rejected in `coro.hpp:19-22`), or a
change to the rule at `sched.md:47`. GD prices the frame; whether the rule
moves is the operator's, with GD's figure in hand (GD-Q6).

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | A resident point `SELECT` over KWP makes at least seven frame allocations and at least three other heap allocations per statement, at `cores = 1` and above | GD-S0's count per statement is lower; the order is then re-scoped before S1 |
| H2 | C1 (a)+(b) removes two frames from every point `SELECT` and one from every statement whose outcome carries no wait, and changes no answer, refusal, wait-event booking or `ANALYZE` line | any cell of the suite, the sim corpus or GD-S1's own cells moves; or S0 finds an arm of `AwaitStatementWaits` that a statement with an empty outcome can reach |
| H3 | The frames that remain after C1 are few size classes: at least 90 % of frame allocations on the M1 shapes fall in at most eight classes of at most 1 KiB | S0's histogram is wider; C2 is then priced again before it is built |
| H4 | C2 makes a resident statement's frame allocations zero global allocations in steady state on every core, with no block freed on a thread other than its owner's | S0 or S3 counts a foreign free on any engine path, or a steady-state global allocation for a frame |
| H5 | C1 and C2 together lower a resident point `SELECT`'s server CPU by more than the rig's same-binary floor at `cores = 1` and `cores = 4` | M1's B-A is inside Acopy-A's range in either |

## 4. Rules

- **GD-R1. Count before cutting.** S1 and S3 start from S0's census and
  cite it; no cut is made on H46's count alone.
- **GD-R2. A frame removed is a frame proved not to suspend.** A function
  is turned from `Coro` into a plain function only where S0 shows its body
  has no `co_await` reachable on any path, directly or through a callee
  that is a `Coro`; the conversion is checked by the compiler (a `co_await`
  in a non-coroutine does not compile) and by the suspension audit in the
  debug suite. A function that suspends on any arm keeps its frame.
- **GD-R3. No answer moves.** Every change is behaviour-preserving: the
  full suite, the simulation corpus and the KWP conformance cells green on
  every stage; a statement's waits book to the same events with the same
  counts.
- **GD-R4. A frame is freed by the thread that made it, or counted.** The
  cache never assumes it: an owner mismatch frees to the global allocator
  and increments a counter in `sys.meta`'s per-core fields. A non-zero
  count on any M1 or sim cell is a finding the stage records.
- **GD-R5. Sanitisers see every frame.** Under ASan, TSan and the debug
  suite's allocation-checking builds the cache is compiled out and every
  frame is a global allocation, so a frame used after its destruction is
  still found. A build option names it (`KDS_CORO_FRAME_CACHE`, on in
  `Release` only, `[PROPOSED]`).
- **GD-R6. No constant without its measurement** (Guideline 2). Size
  classes and per-class caps come from S0's histogram and are marked
  `[PROPOSED]` until S3's run; a cap bounds the memory a core may keep idle
  in the cache, and that bound is stated in `sched.md`.
- **GD-R7. An allocation failure keeps its meaning.** The cache's fallback
  is `::operator new`, under the same new-handler; GD does not make a
  frame's allocation failure a `Status` (GD-Q5).
- **GD-R8. Zero overhead at one core** holds as everywhere: no cell at
  `cores = 1` may read above A beyond the floor.
- **GD-R9. Determinism.** The cache holds no clock, no randomness and no
  cross-thread state; a simulation run with it and without it is the same
  run, seed for seed, and GD-S3 has a cell that proves it on the sim corpus.

## 5. Items for the operator (GD-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| GD-Q0 | Is GD opened, how far, and where against GC, GB, FZ and FS? | S0 and S1 at once - a census and behaviour-preserving cuts - then S2's reading and a stop before C2 | (b) whole; (c) after GB, which compiles template bodies and may change which frames a template's statement makes | **(a)**, operator, 2026-12-02 |
| GD-Q1 | How allocations are counted in S0. | a test-and-bench executable that links `libckdbs`, replaces the global `operator new`/`delete` with a counting pair keyed by a per-site tag the coroutine promise sets, and drives the dispatcher in process on a resident relation (the sim harness's path), so the count per statement is exact and deterministic; plus `perf record` call-graph samples on a `Release` server for the share of `malloc`/`free` in M1's shapes | (b) `LD_PRELOAD` counting on the real server only; (c) uprobes on `malloc` | **(a)**, operator, 2026-12-02 |
| GD-Q2 | The shapes. | DK's M1 five (`point`, `insert1`, `named`, `ixinsert`, `update1`) at 1,000 and 10,000 rows; plus a named point `SELECT` on EU's kept chain, a three-relation join point read (EU's `read-join-point`), a 201-row range select and a one-row autocommit `UPDATE` under `group`; `cores` 1 and 4 | (b) M1's five only | **(a)**, operator, 2026-12-02 |
| GD-Q3 | The bar for building C2. | built if, after S1, frames are still at least 3 allocations a point `SELECT` **and** S0's samples put `malloc`+`free` at or above 3 % of the point shape's server CPU; otherwise GD closes after S2 with the census recorded | (b) build C2 whatever S0 shows; (c) a 1 % bar, as GB's | **(a)**, operator, 2026-12-02 |
| GD-Q4 | C3. | counted in S0 and left; a cut proposed in S2's report only where it is local to one file and S0 shows it at least as large as one frame | (b) the `CoroTask` and `SelectRun` pooled with the frames in S3 | **(a)**, operator, 2026-12-02 |
| GD-Q5 | A frame allocation that fails. | stays a fail-stop (GD-R7) | (b) `get_return_object_on_allocation_failure` returns a `Coro` that completes `ResourceExhausted`, so a statement whose frame cannot be made is refused and the process lives - a change to `sched.md` §3's rule, `[quiet-wrong]`-adjacent wherever a caller does not check, the operator's own mark | **(a)**, operator, 2026-12-02 |
| GD-Q6 | `sched.md:47`, "never the per-tuple path". | unchanged by GD; GD-S4 reports the price of a recycled frame (allocate, first resume, destroy) in ns beside the per-tuple costs DE quoted, so that a later order - DE's C3 among them - can ask the operator with a figure | (b) GD restates the rule as a budget ("a frame per tuple costs N ns") at its close | **(a)**, operator, 2026-12-02 |
| GD-Q7 | Where C2 lives. | in `promise_type` only, so only `sched::Coro` frames use it; no other type gains an `operator new` | (b) a `kds/base/` allocator any hot object may use | **(a)**, operator, 2026-12-02 |

## 5a. Marks

**2026-12-02, GD-Q0 to GD-Q7 marked (a)**, on the operator's word *"Follow
the proposals and push"* (given in Korean, rendered here;
`raft-marks-2026-12-02.md` §5): S0 and S1 at once when GD opens, then a stop
at S2's reading (Q0); counting by an in-process executable with a counting
global allocator plus `perf` samples (Q1); the shapes as listed (Q2); C2
built only past the bar of at least 3 frame allocations a point `SELECT`
after S1 and `malloc`+`free` at or above 3 % of its server CPU (Q3); C3
counted and left, a cut proposed only where local and at least one frame's
size (Q4); a frame allocation failure stays a fail-stop (Q5); `sched.md:47`
unchanged, its price reported at S4 (Q6); the cache in `promise_type` only
(Q7). No item carried `[quiet-wrong]`. The candidates, the hypotheses and
GD-R1 to GD-R9 are CLA's, adopted with the proposals.

**The run of 2026-12-02 is under auto gate** (the runner's instruction for
run 1796221502260, on the operator's standing word for it): where the
order or a rule reserves a decision for the operator, CLA's proposal is
adopted, recorded here, and the run continues. A gate is not a decision: a
failed review, a red or unrun suite or a measured regression is fixed and
re-run. Nothing below is the operator's own word.

Recorded at GD-S0 (2026-12-02):

- **The opening, and GD-Q0's stop.** GD is opened from `b838f688d`, whole,
  by the run's instruction. GD-Q0 (a)'s stop before C2 is resolved at
  GD-S2 by GD-Q3's bar as marked: C2 is built if the bar is met and GD
  closes after S2 if it is not. CLA's proposal, adopted under auto gate
  (runner run 1796221502260).
- **GD-Q1 (a), as carried out.** Three departures from the marked text,
  each for a reason S0 met. (1) **No tag in the promise**: the counting
  pair keys an allocation by its call stack, and a frame is recognised
  afterwards from the binary's own coroutine list, so no engine source
  changes and the binary counted is the engine as it ships. (2) **The
  executable is the server, driven over KWP**, not the simulator's
  `Dispatch`: H1 is a statement over KWP, and the simulator's front door
  makes neither `DispatchAsync`'s frame nor the task. (3) **`perf` was not
  run**: the host has none and no counters reach a PRoot guest; an
  allocation replay against the host allocator stands in as a floor. CLA's
  proposal, adopted under auto gate (runner run 1796221502260).
- **H1 refuted on its first clause, and the re-scope it asks before S1.**
  Six frames, not seven (one elided by this compiler). The re-scope: C1
  (a) and (b) stand as written; **C1 (c) is not built** - by its own
  condition, "where S0 confirms it allocates", and on this library
  (libc++) `visit`'s `std::function` does not; whether it does on
  libstdc++ was not determined on this host and is left in the results
  file. H2's count is restated: (a)+(b) take a point `SELECT` from 6
  frames to 4 and every other counted statement down by one. **The 57 to
  59 allocations of a point `SELECT` that are not frames stay outside GD**
  (§7 is unchanged; C3 is the `CoroTask` and `SelectRun` only); S2's
  report names them for a later order. CLA's proposal, adopted under auto
  gate (runner run 1796221502260).
- **H3 refuted; GD-R6's classes follow the census, not H3's 1 KiB**: if
  C2 is built, its largest class holds `DispatchAsync`'s 1,536 bytes.
  CLA's proposal, adopted under auto gate (runner run 1796221502260).
- **The time budget at S0.** The stage ran over its 25 minutes: its cells
  alone, and two builds from nothing on a host where a Debug tree takes 52
  minutes. The budget is not lifted and CLA does not propose lifting it:
  the overrun is recorded as an overrun in §9, and GD-S1 to GD-S4 plan
  their cells inside 25 minutes with building named apart, as a quiet
  gate's hold is. CLA's proposal, adopted under auto gate (runner run
  1796221502260).
- **Where the results live.** `bench/v3.6.2/`, the version `git describe`
  gives, not the `bench/v3.5.3/` of §6's rows, which were written at
  `v3.5.3`. The rule's, not a decision.
- **The suite gate, read on this host.** The host is Android under PRoot
  with Bionic, where the tree neither builds nor passes as committed: the
  port patch makes it build, and three cells' groups fail for the host's
  reasons (§9: Bionic's `posix_spawn`, PRoot's `getuid`, a 20 ms net
  against this host's speed). The gate is read with three more host-only
  hunks, kept out of every commit and archived as
  `bench/v3.6.2/archive/gd/s0/host-suite.patch`; the reading without them
  is stated beside it, and GD's later stages read their suite the same
  way. A change to how a gate is read, which is the operator's: CLA's
  proposal, adopted under auto gate (runner run 1796229799416). **Left for
  the operator**: whether `wal_archive.cpp` should drop `SIGKILL` and
  `SIGSTOP` from its default set in the tree (harmless on glibc, needed on
  Bionic) - not done here, GD's scope being the frames.
- **The `cws` planning step was not executed**: this session has no
  credentials for the runner's store (`msync` answered HTTP 403 and was
  bypassed), so the plan is this order's §6 and the record is §9.

Recorded at GD-S1 (2026-12-03):

- **C1 (a) reaches three functions, not one.** The order's (a) converts
  "every other `RunStep` arm that S0 finds never suspends"; GD-S0 listed
  four coroutines with no `co_await`, and the stage's review pointed at the
  three beside `RunPointStep`. `ProbeBuild` and `ServeFromCabin` are
  converted; the base `BuildRun::Drain` is not (virtual, its override
  suspends). The order's text, read; no decision.
- **H46 is recorded answered with its third cut unbuilt.** The order moves
  H31 and H46 out of `docs/pending/` "with the commit that answers each";
  the audit's own precedent (H33, H36, H39) is a line in its header and in
  the pending index, the entry left in place, and that is what was done.
  H46's cut (3) is C1 (c), not built by GD-S0's mark; its "larger step" (a
  non-coroutine driver, `SelectRun` from a pool) is taken by no order and
  is named in the audit's header. CLA's proposal, adopted under auto gate
  (runner run 1796233392925).
- **"Each with the census re-run for its shape", as carried out.** Cut (a)
  alone was counted at one core (17 cells); cut (b) and the two further
  functions were counted together at the head (34 cells), each frame
  attributed to its coroutine by site. Cut to fit the stage's 25 minutes.
  CLA's proposal, adopted under auto gate (runner run 1796233392925).
- **C2's largest class.** GD-S0's mark sized it at `DispatchAsync`'s 1,536
  bytes; the frame is 1,552 bytes at `165faba7f`. The mark stands as "holds
  `DispatchAsync`'s frame", the size read again at GD-S2. CLA's proposal,
  adopted under auto gate (runner run 1796256628265).
- **The suite gate's host hunks are two, not three, from this stage.** The
  `stop_signal_test.cpp` hunk failed its own cell in this stage's first
  run: the kernel's signalfd now names the uid `getuid` answers (10355),
  where at GD-S0 it named 10354. The cell passes as committed, the hunk is
  dropped (kept at `~/bench-runs/gd/s1/stop-signal-host-hunk.patch`), and
  the gate was re-run whole. Why the host's answer changed between two
  sessions was not found. CLA's proposal, adopted under auto gate (runner
  run 1796256628265).
- **The runner's lock.** The census runs and the three `Release` builds of
  this stage were made before the lock's instruction reached the session
  and ran without it; the Debug builds and every suite run after it ran
  under `mlock build`. `msync` was not called (HTTP 403 at GD-S0).

Recorded at GD-S2 (2026-12-03):

- **GD-Q3's bar: met as marked; C2 is built at GD-S3.** The bar is the
  operator's mark: built if, after S1, a point `SELECT` still makes at
  least 3 frames **and** S0's samples put `malloc`+`free` at or above 3 %
  of its server CPU. The first clause holds (4 frames at `165faba7f`).
  The second holds by the reading the mark names: GD-S0's stand-in for
  the samples this host cannot take is a floor of 3.6 %, and a floor
  above the bar is a share above it. The stop GD-Q0 (a) and §6's GD-S2
  row keep "for the operator's word on C2" was resolved at GD-S0 under
  auto gate - built if the bar is met - and that stands: CLA's proposal,
  adopted under auto gate (runner run 1796259070620).
- **A reading CLA first proposed and the review refused.** The same floor
  read again at GD-S1's head is 1.7 % (the replay 12.0 us where 12.5 us,
  the host's server CPU a statement 710 us where 348 us, A and B alike),
  and CLA's first record computed the bar on it and left C2 unbuilt. The
  stage's review found that wrong on three counts, each accepted: the
  mark names S0's reading, not the head's; a floor under 3 % does not
  show a share under 3 %, and the engine's own `cpu.on_cpu` as
  denominator gives 4.1 %; and re-basing the clause reverses the
  operator's mark, which is not CLA's to do by reading. Recorded so that
  the 1.7 % is not later taken for the bar's verdict.
- **What GD-S3 and GD-S4 can show on this host, said before they run.**
  C2 recycles the frames alone: 0.86 us of the 12.0 us the replay gives
  the allocator a point `SELECT`, 0.1 % of the statement here. M1 on this
  host could not have caught a move under +12 % to +91 % of A at one core, so H5's test
  will read "inside the floor" at the close whatever C2 does, and the
  close says so rather than reading it as a verdict on C2. What can be
  read here: H4 by the census (frames that reach the global allocator in
  steady state, foreign frees) and a frame's price in ns with and without
  the cache (GD-Q6). **Left for the operator**: M1 on a host without
  PRoot, where a point statement is 2.4 to 7.0 us, is the reading that
  answers H5.
- **C2's largest class** holds `DispatchAsync`'s frame, 1,552 B at
  `165faba7f` (GD-S1's frame table, cited; the binary measured at GD-S2
  is that commit's).
- **A, as built.** The opening commit's export, as the order says; `wf-gd`
  merged `origin/dev` between it and the cuts (`70b53a39c`: GE-S6's move
  of `high_lsn_` in `commit_span_log.hpp`, on the commit path), so B - A
  holds that change too. Not measured apart: the floor is far above
  either. The order's text, read; no decision.
- **M1's rig on this host.** `tools/dk_close.py`'s M1 keeps its servers up
  together and pins them to CPUs 4 to 6; this host has four CPUs, an idle
  server is on CPU, and `SIGSTOP` does not hold a process under PRoot. M1
  was run by `tools/gd_s2_m1.py` - `dk_close.py`'s shapes and reading,
  one server alive at a time (so an arm's block for a cell is a turn from
  the next arm's, not interleaved), Acopy an arm of the same run, a
  `cores` argument. GD-S4 uses it. A change to how the order's named rig
  is run: CLA's proposal, adopted under auto gate (runner run
  1796259070620).
- **C3.** Counted and left, as marked (GD-Q4). One cut is proposed in the
  results file and not built: `SelectRun`'s `make_shared` (2,448 B, one
  file, larger than any frame). The `CoroTask` (160 B) is under the
  smallest frame (376 B) and is left.
- **The time budget, as read.** `CLAUDE.md`'s rule gives 25 minutes a
  stage and 80 minutes a milestone's close; GD-S0's mark and GD-S1's
  handoff spoke of "the milestone's 80 minutes" as if the stages drew on
  it. The stages have read 81.6 minutes of cells between them (42.3,
  18.6, 20.7); the close's 80 are its own. The rule's text, read; no
  decision.
- **The suite at this stage: not executed.** The stage commits one Python
  driver that no build or test target reads, and documents; the build
  inputs are GD-S1's, whose suite read green at `165faba7f`
  (`CLAUDE.md`, "A suite already run green on the build inputs being
  pushed is not run again").

Recorded at GD-S3 (2026-12-03):

- **C2's classes and caps (GD-R6).** One cache a thread; 16 classes 128 B
  apart up to 2,048 B, from GD-S1's frame table (frames of 80 to 1,616 B,
  `DispatchAsync`'s 1,552 B in the thirteenth); at most 64 idle blocks a
  class; 1,130,496 B a thread at most, stated in `sched.md` §3. The
  stage's run saw no class near its cap (15,856 B idle at most on a
  core), so the cap is sized by no measurement of need and stays
  `[PROPOSED]` in that sense. CLA's proposal, adopted under auto gate
  (runner run 1796263989771).
- **The foreign-free counter is a thread's, with no atomic** (C2's "no
  atomic"), counted on the freeing thread; `sys.meta` shows a core's, so
  a frame freed by a thread that is no reactor is not visible there.
  CLA's proposal, adopted under auto gate (runner run 1796263989771).
- **`KDS_CORO_FRAME_CACHE`'s default** is read at a tree's first
  configure: on in a `Release` build with no sanitizer, off in every
  other; `coro.cpp` refuses it under ASan or TSan (GD-R5). The promise
  declares its `operator new` and `operator delete` in every build and
  the option is private to `coro.cpp`. CLA's proposal, adopted under auto
  gate (runner run 1796263989771).
- **No gate runs the suite with the cache on.** The push gate's tree is
  Debug. At this stage `tests/coro_test.cpp` alone was built against the
  `Release` library (25 cells of 25); the full suite in a cache-on tree
  is **not executed**, and its runner would be `scripts/bs/config.sh
  noassert` (nightly). **Left for the operator**: whether a cache-on
  suite joins a gate. CLA's proposal, adopted under auto gate (runner run 1796263989771).
- **GD-R9's cell is a driver over the committed seeds**
  (`tools/gd_s3_sim_identical.sh`: six seeds by 29 runs and the
  multi-core harness's seeds 1 to 20), not a `ctest` cell and not
  `scripts/sim.sh`'s date-derived seeds: it needs two builds that differ
  in the option. CLA's proposal, adopted under auto gate (runner run 1796263989771).
- **Results under `bench/v3.6.4/`**, the version `git describe` gives
  since the merge of `origin/dev`. The rule's, not a decision.
- **H4's verdict: holds at one core, not resolved at four.** CLA's first
  record read "H4 holds" with steady state defined after the fact; the
  stage's review refused that wording and it was withdrawn. What stands:
  0 global frame allocations in a window in nine shapes of nine at one
  core; at four cores 0 to 25 a window, each a class's peak rising by
  the cache's construction, and no window run long enough to show the
  peak stop. H4 is not refuted and not shown there; **GD-S4's census at
  the close may carry a longer four-core window if its budget holds
  it**. CLA's proposal, adopted under auto gate (runner run 1796271985253).
- **A test outside GD's scope was changed to make the gate green.**
  `KwpLoadServerTest.ALoadConnectionCarriesTheConfiguredKeepalive` failed
  once in the stage's first suite run and 9 times of 300 alone: the cell
  scanned the process's descriptors for the accepted socket and could
  read it between the server's `accept` and its `ConfigureAcceptedSocket`
  (`kwp_load_server.cpp:213` and `:220`), reading the host's default
  7200. The cell now polls until the configured value reads (1,000 of
  1,000 alone); it pins what it pinned, a socket never configured still
  failing after 2 s. No engine source changed. The failure does not
  depend on GD's change (the load server makes no coroutine on that
  path); whether it also fails at the base commit was not run. A gate
  fixed and re-run, not a decision; recorded because the file is not
  GD's.
- **`tools/gd_census.py` reads a frame differently from this commit on**:
  by the promise's `operator new`, in either build, a cache miss labelled
  as one; frame sizes are no longer read from the ramp (0 of 41 in this
  binary). GD-S4's census at the close reads misses, not frames, and its
  frame sizes come from GD-S1's table. CLA's proposal, adopted under auto
  gate (runner run 1796271985253).
- **The time budget at GD-S3.** Cells 25.4 minutes against 25 (the
  counters 303 s, the census 573 s, the simulation comparison 650 s);
  over by 0.4, not lifted. Apart: two full suite runs (2,286 s red,
  2,285 s green) and the builds.

Recorded at GD-S4, the close (2026-12-03):

- **The close's status: closed narrow.** H5's refutation clause is met
  on a rig that cannot resolve the change, so the change's CPU is
  unmeasured, and H4 is not shown at four cores for three shapes of six; both are
  `known-gaps.md` entries (KG-517, KG-515), with the cache-on suite
  (KG-516). CLA's proposal, adopted under auto gate (runner run
  1796278600532).
- **H4's verdict at the close**: shown at one core (GD-S3); at four
  cores shown for three shapes of six over their last three windows of
  8,000 statements, and for the other three neither shown nor refuted (0
  or 1 global frame allocation in a late window; by the code a class's
  peak rising or a frame over 2,048 B, which one not read; no foreign
  free). H4's clause names a steady-state global allocation, the order
  does not define steady state, and whether those late windows are it is
  not CLA's to decide by reading: if they are, the clause is met there.
  Not read as "holds". CLA's
  proposal, adopted under auto gate (runner run 1796278600532).
- **H5: refuted by its own clause on this host, and not read as a
  verdict.** "Refuted if M1's B-A is inside Acopy-A's range in either":
  it is, in 20 cells of 20 at the close, as GD-S2's mark said it would be
  whatever C2 did. §6's row says "H5 answered", and this is the only
  sense in which it is: the change's server CPU is unmeasured (0.1 % of a
  statement by the frame's price, under controls that differ by tens of
  percent), and GD-R8 is neither broken nor shown.
- **"The census at the close" is GD-S3's.** The server at the close is
  GD-S3's binary byte for byte (sha256 `b5865809eab3f691...`; no source
  of `libkds` changed after `85d92ba8e` but a comment), so
  `tools/gd_census.py` was not run again and GD-S3's §B is cited. The
  close's own reading of the cache is six consecutive windows at four
  cores (`tools/gd_s3_h4.py --windows`), the longer window GD-S3's mark
  left to this stage. CLA's proposal, adopted under auto gate (runner run
  1796278600532).
- **GD-Q6's figure and what it is set beside.** A frame is 46 ns recycled
  and 201 ns from this host's allocator; a plain call 5 ns
  (`bench/coro_frame_price_bench.cpp`, built under `KDS_BUILD_BENCH`).
  The item says "beside the per-tuple costs DE quoted"; DE's order quotes
  none in ns, so the results file sets it beside the two per-row costs the
  tree has measured (a walk's 44 to 45 ns a row, a grouped fold's 64.4),
  other hosts', for scale only. `sched.md` §3's rule is unchanged, as
  marked. CLA's proposal, adopted under auto gate (runner run
  1796278600532).
- **`coro.hpp`'s header carries figures of one host**, named there as
  such with the results file; the uncached figure is Bionic's allocator's.
  The order asks for "the figure" in the header; a header that carried
  only a pointer was the alternative. CLA's proposal, adopted under auto
  gate (runner run 1796278600532).
- **M1 at the close**: `tools/gd_s2_m1.py` as committed at GD-S2 (the
  balanced order), 8 rounds, so each arm takes each place twice. The
  rule's and GD-S2's mark; no decision.
- **The close's tag**: GD moves no `kSuperBlockVersion` (43 at
  `b838f688d` and at GD-S4's commit `670d78862`; the 44 of the closing
  merge is WAL-AB-001-S2's, come in with `origin/dev`), so the close
  raises `z`. GD has five stages, a large milestone by `CLAUDE.md`'s
  rule, and its order fixed no tag groups before GD-S0 landed, so no
  group tag was made and the close's is GD's one `z` move: the highest
  `v*` tag with `z` + 1 (`v3.6.6` over `v3.6.5`, which WAL-AB-001-S2
  took while GD-S4 ran), on the landing commit once its gates pass; CLA
  moves it.
- **The order's file moved** to `instructions/v3.6.0/` with dev's
  re-filing by y-series, merged at the close; its earlier stages' records
  cite `instructions/v3.2.0/` as they stood.
- **Results under `bench/v3.6.4/`**, not §6's `bench/v3.5.3/`, and named
  for the commit measured (`85d92ba8e`). The rule's, not a decision.
- **The gaps' numbers**: KG-515 to KG-517, not KG-514 to KG-516 as first
  written; WAL-AB-001-S5 took KG-514 on `dev` before GD landed, and a
  number is never reused. The register's rule, not a decision; the row
  added for WAL-AB-001-S5's KG-514 is CLA's proposal, adopted under auto
  gate (runner run 1796290664000).
- **The gate re-run for a moved `dev`**: a build input came in with
  `origin/dev` at `4a70e87df` after the close's suite, so the suite was
  run again on the merge rather than landing on the earlier reading. The
  working rule's ("a change to a build input after the run voids it");
  no decision.
- **Left for the operator, unchanged**: whether a cache-on suite joins a
  gate (KG-516); M1 on a host without PRoot (KG-517); whether
  `wal_archive.cpp` drops `SIGKILL` and `SIGSTOP` from its default set in
  the tree (GD-S0's mark).

## 6. Stages

| stage | what | lands |
|---|---|---|
| **GD-S0** | the census. Every `sched::Coro` function listed with: its callers, whether any path of its body reaches a `co_await` (GD-R2), the thread its frame is made and freed on (GD-R4), and its frame size in `Release`. The counting executable (GD-Q1); per-statement allocations by site for every shape of GD-Q2 at `cores` 1 and 4; the frame-size histogram; `perf` samples of `malloc`/`free`'s share. H1 and H3 answered | `bench/v3.5.3/results-gd-s0-census-<describe>.md`; the counting executable under `tools/` or `bench/`, built only with `KDS_BUILD_TESTS` |
| **GD-S1** | C1 (a), (b), (c), each its own commit, each with the census re-run for its shape; the suspension audit's debug cells; the comment at `command_dispatcher.cpp:1200` made true or deleted. H2 answered | code; H31 and H46 moved out of `docs/pending/` with the commit that answers each |
| **GD-S2** | the reading. M1 (`tools/dk_close.py`, A = the opening commit's export, A2, Acopy, B = S1's head), `cores` 1 and 4; the census at S1's head; GD-Q3's bar computed and reported; a stop for the operator's word on C2 | `bench/v3.5.3/results-gd-s2-<describe>.md` |
| **GD-S3** | C2, on the word: the cache in `coro.hpp`/`coro.cpp`, `KDS_CORO_FRAME_CACHE`, the foreign-free counter, the sizes and caps from S0; cells: a frame made and destroyed on one core recycles; a foreign free goes to the global allocator and counts; the cache's idle memory never exceeds its stated bound; the sim corpus seed-identical with and without (GD-R9); ASan and TSan builds compile it out (GD-R5). H4 answered | code; `sched.md` §3 (the frame's cost restated, the cache, its bound) |
| **GD-S4** | the close: M1 interleaved A/B over GD's whole change with Acopy, `cores` 1 and 4; the census at the close; a recycled frame's price in ns (GD-Q6); `coro.hpp:26-30` restated with the figure. H5 answered | `bench/v3.5.3/results-gd-close-<describe>.md`; `coro.hpp`'s header; `known-gaps.md` where anything is left |

## 7. What GD does not do

- Change `sched.md:47`'s rule, re-open DE's C3, or make any per-tuple path
  a coroutine (GD-Q6).
- Change what a statement waits for, where it parks, or how a park is
  resumed; GC owns the commit's wait, FZ the run queue's.
- Replace the global allocator or link one.
- Make an allocation failure recoverable (GD-Q5).
- Touch `WaitUntil`'s predicate or any commit-path allocation (GC).

## 8. What must be met first, and what waits for it

- Nothing blocks GD-S0. GD-S1 changes `step_vm.cpp` and
  `command_dispatcher.cpp`, which GB and GC are also written against; GD-Q0
  orders them. If GB opens first, S0 is taken at GB's head, since GB's kept
  template bodies change which frames a templated statement makes.
- A later order that wants a coroutine on a per-tuple path (DE's C3, or a
  descent that parks) waits for GD-S4's figure, not for GD's code.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-02

Written on `gd-coroutine-frame-cost` from `6731f3d5`, documents only.
H31 and H46 confirmed present at `6731f3d5` by reading
(`command_dispatcher.cpp:1200-1207`, `step_vm.cpp:672-680`); no count,
size or time was taken.

### Marked 2026-12-02

GD-Q0 to GD-Q7 marked (a) (§5a). Not opened: the marks say how GD runs
when it opens, and nothing was built, run or measured.

### GD-S0 landed 2026-12-02

[measured] **The census, on `wf-gd` over `b838f688d`
(`v3.6.2-23-gb838f688d`)**:
`bench/v3.6.2/results-gd-s0-census-v3.6.2-23-gb838f688d.md`, its archive
`bench/v3.6.2/archive/gd/s0/`, the counting executable
`bench/gd_alloc_census.cpp` (target `kds_alloc_census`, under
`KDS_BUILD_TESTS`, in no default build) and its driver
`tools/gd_census.py`. No source of `libkds` or of a test changed.

- **Counts** (`cores` 1 and 4, 1,000 and 10,000 rows, 34 statement
  cells): a point `SELECT` over KWP makes 65 heap allocations, **6 of them
  coroutine frames, 4,168 B** (`DispatchAsync` 1,536, `ExecuteChain` 1,304,
  `RunStep` 416, `Run` 376, `AwaitStatementWaits` 352, `RunPointStep` 184);
  a one-row write 43 to 55, 2 of them frames (1,888 B); the three-relation
  point join and the 201-row range 8 frames each.
- [refuted] **H1's first clause**: 6 frames, not "at least seven" - this
  compiler elides `SelectRun::Execute`'s frame under `RunInline`. Its
  second clause holds (59 other allocations).
- [refuted] **H3**: 57.6 % of frame allocations are at or under 1 KiB, not
  90 %; 26.4 % of those left after C1 (a) and (b).
- **GD-R4**: 0 frames freed by a thread other than their maker's in all 34
  cells; one exception known by reading, at a peer core's teardown.
- **GD-R2**: 43 coroutine definitions (44 ramps), four with no `co_await`
  (`RunPointStep`, `ProbeBuild`, `ServeFromCabin`, `BuildRun::Drain`).
- **The allocator's share, a floor on this host**: 3.6 % of a point
  `SELECT`'s server CPU (12.5 us of 348 us under PRoot), its frames 0.4 %;
  by an allocation replay, `perf` not run (§5a).
- **Not done**: `perf` samples (no `perf` on the host); the libstdc++ build
  that would say whether `visit`'s `std::function` allocates there; waits
  through ASH (no timed scenario cell).

**Review** (`critics-developer`, on the allocator, the driver and the
results file; then a second pass recomputing the file from its archive).
Applied: the allocator waits for an allocation in flight at a window's
edge and keeps its alignment pad in the block's header - after which the
census was run again and every figure in the file is the second run's;
the totals are taken over every site, not the listed ones; a one-row
write's range restated (43 to 55); the core count's effect restated (it
does move a write, by 0.85 to 1.66 allocations); H3 stated on the set
after C1 as well; H4 worded as evidence for S3, not a verdict; `named_point`'s
two fewer allocations attributed to the PARSE it skips, not to its kept
chain; a unit in every cell; `allocreplay`'s compile command recorded.
The second pass found all 36 rows of the per-cell table equal to the
archive's. Rejected: passing the session index to the driver's row
chooser instead of `salt % 100` - it gives each session its own rows as
written.

**Suite.** `ctest --test-dir build -LE bs-nightly -j4`, Debug, `TMPDIR` on
f2fs: **0 failed of 5,852, 2,327 s** (3 more `DISABLED_` cells listed
`Not Run`, 3 skipped), on `b838f688d` with this stage's files, the host
port patch (`~/bench-runs/fm/android-host.patch`) **and three host-only
hunks in no commit** (`bench/v3.6.2/archive/gd/s0/host-suite.patch`,
§5a). **Without those three hunks the same tree reads 12 failed of
5,852** (2,395 s), each diagnosed:

- `WalArchiverTest`, 10 cells: Bionic's `posix_spawn` exits the child 127
  when `POSIX_SPAWN_SETSIGDEF`'s set names `SIGKILL` or `SIGSTOP`, and
  `wal_archive.cpp` passes a full set, so no archive command starts on
  this C library (reproduced outside the engine: a full set exits 127, the
  set less the two exits as the command does). The hunk removes the two
  from the set.
- `StopSignalTest.ADeliveredSigtermBecomesAReadableFd`: PRoot answers
  `getuid` 10355 while the kernel's signalfd names the real uid 10354
  (`/proc/self/status`). The hunk has the cell read the real uid there.
- `DdlFenceRigTest.AWriterOnAPeerOutlivesTheFaultNetBehindACreateAssertionOnCoreZero`:
  refused 11 runs of 11 at a 20 or 30 ms net, granted at 40 to 320 ms run
  alone, refused again at 40 ms under another process's load; the build
  lasts between 320 and 640 ms here. KG-096's window, now recorded there
  with these figures. The hunk gives this one cell a 100 ms net. Where
  the build's silence lies was not located.

An earlier run is void (`TMPDIR` unset, 651 `SetUp` failures). **What
this reading is not**: a reading of the committed tree on a glibc host.
The commit carries none of the host hunks.

**Budget.** Over, and not lifted: 42.3 minutes of cells (two census runs,
a lost run, the CPU reading, two replays) against 25, and a `Release` and
a Debug build from nothing (749 s, 3,124 s) beside two suite runs.

**Overhead not measured; measured at the milestone's close.** The stage
changes nothing a statement runs.

**The offer to `dev` (rule 2b) was skipped for this stage**: the stage's
commit `c42337cd3` against `origin/dev` at `d13862686` conflicts in
`instructions/v3.2.0/index.md` (GF's and GE's rows beside GD's), so
nothing was resolved and nothing pushed to `dev`. `origin/dev` also holds
two build inputs `wf-gd` does not (`include/kds/wal/commit_span_log.hpp`,
`tests/commit_wait_spans_test.cpp`), so GD-S1 syncs with `origin/dev`
before its build and reads its suite on the synced tree; its offer
carries this stage's commit.

STAGE GD-S0 landed

### GD-S1 landed 2026-12-03

[implemented] **C1 (a) and (b), on `wf-gd` at `165faba7f`
(`v3.6.2-48-g165faba7f`)**, over a merge of `origin/dev` at `d13862686`
(`70b53a39c`; `index.md` keeps every milestone's row). Four commits:

- `6df38c0f0`, C1 (a): `ChainRunner::RunPointStep` is a plain `Status`
  function, called as `RunKeySetStep` is.
- `95b13920f`, C1 (b): `CommandDispatcher::StatementWaitsPending` stands
  before all four `co_await AwaitStatementWaits(...)` in `DispatchAsync` -
  the four waits of the function's loop, a park left on the session, a
  walk or a build handed on. The comment above the first call is true.
- `bd556e3c2`, C1 (a)'s other arms: `ProbeBuild` and `ServeFromCabin` plain
  functions (§5a).
- `165faba7f`: the review's comment findings, comments only.

C1 (c) is not built (GD-S0's mark).

[verified] **H2 holds as GD-S0 restated it**
(`bench/v3.6.2/results-gd-s1-cuts-v3.6.2-48-g165faba7f.md`, archive
`bench/v3.6.2/archive/gd/s1/`), in all 34 cells: a point `SELECT` makes 4
frames where it made 6 (3,648 B where 4,168 B), a one-row write 1 where 2,
the three-relation point join 4 where 8; the 201-row range keeps its 8, its
walk being handed on. At `6df38c0f0` alone, one core: a point `SELECT` 5,
the join 5. A read's other allocations are unchanged (its total falls by
2.00, the join's by 4.00); a write's read up to 0.45 a statement higher
than at GD-S0, not attributed (the results file says why). 0 frames freed
off their maker's thread. The binary holds 41 coroutine ramps where it
held 44. **`DispatchAsync`'s frame grew from 1,536 B to 1,552 B.** No time
or CPU was read: that is GD-S2's.

**GD-R2.** Each converted function had no `co_await` (GD-S0's list, and the
compiler: a `co_await` in a plain function does not build). The suspension
audit's cells ran in the Debug suite below. **No test was added**: the
change removes frames and moves no answer, and what it removes is what the
census counts; a frame count is asserted by no cell of the suite.

**Review** (`critics-developer`, on `6df38c0f0` and `95b13920f`, read only).
No correctness finding: the predicate equals the function's body when it
is false (no counter, deadline, wait event or session state touched), the
session it reads is the one `EndStrandedPark` reads, no caller is missed,
and skipping the child changes nothing a scheduler's reader sees but
`CoroTask::resumes()`, read by `coro_test.cpp` on its own coroutines only.
Applied: the walk's note inside `AwaitStatementWaits` no longer says every
dispatch is followed by the function; the header's "both waits" names the
four and the tail; the predicate's contract is said once; H31 and H46 are
recorded in the audit; `ProbeBuild` and `ServeFromCabin` converted.
Rejected: a `SessionOf(Session*)` helper for the dispatcher's repeated
`session != nullptr ? *session : autocommit_session_` - it predates the
diff and is outside GD. `bd556e3c2` and `165faba7f` were made on the
review's findings and were not themselves reviewed again; the first is
compiler-checked and suite-run, the second is comments. Aspects: no
on-disk format, log record or recovery path is touched; concurrency is
the review's point 2; the overhead is below.

**Suite.** `ctest --test-dir build -LE bs-nightly -j4`, Debug, under `mlock build`, on `165faba7f` with the host port patch (`~/bench-runs/fm/android-host.patch`) **and two host-only hunks in no commit** (`wal_archive.cpp`, `ddl_fence_rig_test.cpp`; GD-S0's `host-suite.patch` less its `stop_signal_test.cpp` hunk): **0 failed of 5,852, 2,239 s** (3 `DISABLED_` cells listed `Not Run`, 3 skipped). **The run before it read 1 failed of 5,852** (2,240 s), with all three hunks: `StopSignalTest.ADeliveredSigtermBecomesAReadableFd`, failed by its own host hunk (§5a) - the engine and the committed test were not at fault, the hunk was dropped, the test file rebuilt and the suite run again whole. **Not read**: the two hunks' twelve cells without them (GD-S0 read 11 of them failing for the host's reasons), and the committed tree on a glibc host.

**Budget.** Cells 18.6 minutes (the census at cut (a) 98 s, at the head
975 s and its report 45 s), inside 25. Building, apart: `Release` three
times (362 s, 265 s, 245 s), the Debug tree twice cut off by a session's
end and resumed (the last leg 219 s), 126 s after the hunk's revert; the
suite three times (2,240 s red, one cut off at its fifth cell, the green
run).

**Overhead not measured; measured at the milestone's close.** GD-S2 reads
M1 for these two cuts.

**H31 and H46** are recorded answered in
`docs/pending/v3-4-and-architecture-audit.md`'s header and the pending
index (§5a).

**The offer to `dev` (rule 2b) applied**: `b1821de07` merged over
`origin/dev` at `34c316050` as `251568792` and pushed with `--no-verify`,
the hook skipped. It carries GD-S0's commits, whose own offer was skipped.
The suite ran at `165faba7f`; `b1821de07` adds documents only, `dev`'s two
commits beyond the work branch (the operator's merges into `main`) change
no file, and the merge's tree is `b1821de07`'s. `main` untouched.

STAGE GD-S1 landed

### GD-S2 landed 2026-12-03

[measured] **The reading, on `wf-gd`: A = an export of `b838f688d`
(`v3.6.2-23-gb838f688d`), B = `165faba7f` (`v3.6.2-48-g165faba7f`)**:
`bench/v3.6.2/results-gd-s2-reading-v3.6.2-48-g165faba7f.md`, archive
`bench/v3.6.2/archive/gd/s2/`, driver `tools/gd_s2_m1.py`. No source of
`libkds` or of a test changed.

- **M1** (A, A2, Acopy, B; `cores` 1 and 4; 1,000 and 10,000 rows; 10
  rounds): **B - A's median is inside both same-binary controls' ranges in
  20 cells of 20.** At one core B - A's medians run -8.9 % to +29.7 % of A
  and A2 - A's -39.6 us to +195.6 us on statements of 341 to 895 us. The
  cuts' effect on server CPU is **not resolved on this host**; GD-R8 is
  neither broken nor shown: the run could not have caught a move under
  +12 % to +91 % of A at one core. The arm order was not balanced (B
  never first or third; the driver as committed is corrected).
- **The allocator's floor at GD-S1's head**: 12.0 us of a point
  `SELECT`'s 709.9 us of server CPU, **1.7 %**; its 4 frames 0.86 us,
  **0.1 %**. GD-S0 read 3.6 % and 0.4 %: the replay moved 12.5 us to
  12.0 us, the host's denominator 348 us to 710 us.
- **GD-Q3's bar: met as marked** - 4 frames a point `SELECT` after
  GD-S1, and GD-S0's floor of 3.6 %, the reading the mark names. **C2 is
  built at GD-S3** (§5a). [refuted] CLA's first record computed the bar
  on the head's 1.7 % and left C2 unbuilt; the review refused it (a floor
  under the bar shows nothing, and the mark names S0's reading).
- **`DispatchAsync`'s frame**: 1,552 B at `165faba7f`.
- **The 59 other allocations of a point `SELECT`** are named by file in
  the results file's §E (30 the wire's, 13 the parse and compile);
  `SelectRun`'s 2,448 B is proposed as a cut for a later order.
- **Waits (last run)**, through ASH at 10 Hz on B: every sample RUNNABLE
  `cpu.on_cpu`, no wait event sampled in any cell; `sys.wait_stats` books
  one `sched.run_queue` wait a statement (14 to 71 us) and nothing else of
  the statement's.
- [error] **The rig**: five servers alive together read a staircase by
  start order (1,682 to 6,340 us on one shape's cell, three of the four servers one
  binary), and `SIGSTOP` does
  not hold a process under PRoot; the driver keeps one server alive at a
  time. An idle server uses 113 to 131 ms of CPU a second at one core and
  679 to 886 ms at four, here.
- **Not done**: GD-Q2's four further shapes in M1; `perf` samples; the
  merge `70b53a39c` measured apart from the cuts.

**Review** (`critics-developer`, read only, on the driver, the results
file recomputed from its archive, and the order's marks). **It failed the
stage's first record on its main point, and the record was rewritten**:
C2 "not built" did not follow - the bar as the operator marked it is met
(§5a). Every table recomputed equal to the archive (§A's 20 cells at both
core counts, §B, §D's wait rows, §E). Applied, the prose: the run-queue
wait is 14 to 71 us, not 22 to 69; 13 parse-and-compile allocations, not
14, their rows named; what a named point `SELECT` skips and copies,
restated from the census; the last run at four cores is between the two
modes at 10,000 rows; "the replay repeats to 4 %" restated (the untouched
allocations within 2 %, the total down by the frames removed); the
doubled denominator's cause "not found", PRoot a candidate and not a
finding; idle CPU is in the one-core figures too; how large a move the
test could have caught; the merge's one engine change named and
`CMakeLists.txt`'s attributed to GD-S0; the frame size "cited", not "read
again"; five departures from `dk_close.py`, not two; the smoke runs said
unarchived. Applied, the driver: the arm order no longer reversed on odd
rounds (with four arms it kept each arm on places of one parity - **the
run stands as made, with the imbalance stated**); the `sys.ash` column
named cumulative; the window's clock stopped before the reads; the
pinning's docstring; two dead lines. Rejected: nesting the cells under one
key to drop three filters in the report - it would change the archived
JSON's shape for a tidier loop. **The run was not made again** with the
balanced order: 15 minutes for a place effect expected far under the
floor, and the stage's 25 minutes would not hold it. **A second pass on the rewritten record** found the
decision's record accurate against GD-Q3 and GD-Q0 and every new figure
right but four, applied: B's places in the run (second or fourth, 5 times
each), the untouched allocations' replay (within 2 %, not 1 %), whose the
waits beyond one a statement are, and a named point `SELECT`'s 57.08; and
one sentence of §5a reworded ("could not have caught"). With those the
record passes.

**Suite.** Not executed at this stage: no build input changed (§5a). The
last reading is GD-S1's, 0 failed of 5,852 at `165faba7f`, with its two
host hunks.

**Budget.** Cells 20.7 minutes (M1 920 s, the share's reading 321 s),
inside 25. Apart, and over 25 with them: the driver's four smoke runs and
diagnosis (about 1,246 s) and A's `Release` build (689 s). Each `mlock`
waited 0 s.

**Overhead**: this stage is the measurement; it shows no overhead and no
gain outside the floor.

**The offer to `dev` (rule 2b) applied**: `b22d93f07` merged over
`origin/dev` at `135c8a992` as `30855b2ae` and pushed with `--no-verify`,
the hook skipped. No suite ran on the merge: `dev`'s side beyond the work
branch is documents only (11 files under `CLAUDE.md`, `docs/rules/` and
`instructions/`), the stage's commit changes no build input, and the last
suite reading is GD-S1's at `165faba7f`. `main` untouched.

STAGE GD-S2 landed

### GD-S3 landed 2026-12-03

[implemented] **C2, the frame cache, on `wf-gd` at `85d92ba8e`
(`v3.6.4-19-g85d92ba8e`)**, over a merge of `origin/dev` (`c119cfc48`,
documents only): `sched::CoroFrameCache` (`include/kds/sched/coro.hpp`,
`src/sched/coro.cpp`), reached only through `Coro::promise_type`'s
`operator new` and `operator delete` (GD-Q7); CMake's
`KDS_CORO_FRAME_CACHE`; four `sys.meta` fields
(`sched_coro_frame_recycled`, `_global_allocs`, `_foreign_frees`,
`_cached_bytes`); seven `CoroFrameCacheTest` cells in
`tests/coro_test.cpp` and a pin of the fields in
`tests/command_dispatcher_test.cpp`; `docs/spec/sched.md` §3's bullet (the
cache, its option, its bound). One cache a thread, 16 classes 128 B apart
up to 2,048 B, 64 idle blocks a class at most, 1,130,496 B a thread at
most; a 16-byte header names the owning cache; a foreign free goes to the
global allocator and is counted (GD-R4); the fallback is `::operator new`
(GD-R7); no clock, no randomness, no cross-thread state (GD-R9).

[measured] **The readings**
(`bench/v3.6.4/results-gd-s3-cache-v3.6.4-19-g85d92ba8e.md`, archive
`bench/v3.6.4/archive/gd/s3/`; no time read):

- **H4 holds at one core and is not resolved at four.** One core: 0
  global frame allocations in a window in nine shapes of nine, every
  frame recycled (1.00 a write, 4.00 a point `SELECT`, 8.00 the range).
  Four cores: 0 to 25 a window of 8,000 statements (67 blocks in 145,552
  statements in the census's run, 30 of them `DispatchAsync`'s); a core
  made 14 to 20 global frame allocations in its life against 39,634 to
  69,636 recycled. By the code each is a class's peak of live frames
  rising; no window showed the peak stop (§5a).
- **GD-R4**: `sched_coro_frame_foreign_frees` 0 on every core read, 18
  cells. The census covers no free of a recycled frame and adds nothing.
- **Idle memory**: 15,856 B at most on a core, 1.4 % of the bound; the
  bound is `IdleMemoryNeverExceedsItsStatedBound`'s.
- **A point `SELECT`** makes 59.05 heap allocations at one core where
  63.07 at GD-S1.
- [verified] **GD-R9**: the simulation corpus is byte-identical with the
  cache and without, 175 runs of 175 (the committed seeds; multi-core
  seeds 1 to 20), none failed.
- **GD-R5**: off outside `Release` by the option's default, and
  `coro.cpp`'s `#error` under ASan or TSan; **no sanitizer build was made
  on this host**. In the Debug suite a `Coro`'s frame is a plain
  allocation (`ACoroFrameIsRecycledOnlyInABuildWithTheCache`'s other arm).
- **The promise's path with the cache on**: `tests/coro_test.cpp` built
  against the `Release` library, 25 cells of 25, 100 frames recycled of
  100 with 0 global allocations. **The rest of the suite in a cache-on
  tree: not executed** (§5a).
- [error] **The census report could not see a frame in this binary** and
  was corrected (`tools/gd_census.py`, §5a); the figures above are from
  the corrected report of the one raw run.

**Review** (`critics-developer`, read only). On the code, two passes in
the session before this one, no memory-safety finding, the second
"passes as it stands". Applied from the first: the option private to
`coro.cpp` so the promise does not vary by build; idle totals computed
from the lists; two dead branches and `release_armed` removed;
`kHeaderBytes = __STDCPP_DEFAULT_NEW_ALIGNMENT__`; the fields renamed
`sched_coro_frame_*` and pinned; the CMake block moved; a `vacuous` mark
in `tools/gd_s3_h4.py` and an always-true assertion deleted; the spec's
"by default", "a thread". From the second: the spec's "never kept" and a
header comment. Rejected: none. **On the results file, the census
correction and the test fix, a third pass**, every table and figure
recomputed from the archive (§A's 18 rows, §B's 34, the lifetime
figures, the times) equal but one. Applied: **H4's verdict reworded**
(it read "holds"; the construction's three conditions stated, the cap
argued from the counter and not from idle bytes); the census named the
function a ramp was inlined into instead of the coroutine - corrected,
with a frame now recognised by the promise's `operator new` in either
build, a frame site always listed so the maker table recomputes from
the archive, and the report run again; "a read's fall is the frames to
within 0.13" restated (0.08 at one core; up to 0.50 more at four, the
lock table's vector); a write's extra fall attributed by site to the
log sync's and the writeback's allocations, not to coroutines; the
census's "0 frames freed on another thread" said to cover no free; §C's
command given its third argument; `named`'s 752 statements and three
lower-bound cells said. On the test fix: the diagnosis confirmed and
the cell said to pin what it pinned. Rejected: replacing the poll by a
request and reply round trip on the load connection before the scan -
it needs the load protocol's handshake in a cell about a socket option,
and the poll is the smaller change. **The corrections made on the third
pass were not themselves reviewed again**; the census's second report
was checked by its totals (67 blocks, 10 windows, each cell's frame
sites summing to its total). Aspects: no on-disk format, log record or
recovery path is touched; concurrency is the cache's one-thread
protocol, stated at its declaration; the overhead is below.

**Suite.** `ctest --test-dir build -LE bs-nightly -j4`, Debug (cache
off), under `mlock build`, on `85d92ba8e` with this stage's test fix,
the host port patch and the two host-only hunks in no commit
(`bench/v3.6.4/archive/gd/s3/host-hunks.patch`): **0 failed of 5,862,
2,285 s** (3 `DISABLED_` cells listed `Not Run`, 3 skipped). **The run
before it read 1 failed of 5,862** (2,286 s):
`KwpLoadServerTest.ALoadConnectionCarriesTheConfiguredKeepalive`, a race
in the cell (§5a), 9 failures of 300 alone before the fix and 0 of 1,000
after; the test file was rebuilt and the suite run again whole. **Not
read**: the two hunks' cells without them, the committed tree on a glibc
host, any suite with the cache on.

**Budget.** Cells 25.4 minutes against 25, over by 0.4 (§5a). `mlock`
waited 1 s once and 0 s otherwise.

**Overhead not measured; measured at the milestone's close.** GD-S4
reads M1 over the whole change and a recycled frame's price in ns.

**The stage's commits**: `85d92ba8e` (the code) and `b172d69e9`
(`v3.6.4-20-gb172d69e9`: the readings, this record, the census report's
correction and the keepalive cell's fix). The suite ran on `b172d69e9`'s
build inputs.

**The offer to `dev` (rule 2b) applied**: `b172d69e9` merged over
`origin/dev` at `30855b2ae` as `e9247d540` and pushed with `--no-verify`,
the hook skipped. `origin/dev` was an ancestor of the work branch, so the
merge's tree is `b172d69e9`'s, whose build inputs the suite read green
(0 failed of 5,862, with the host hunks in no commit). `main` untouched.

STAGE GD-S3 landed

### GD-S4, the close: the readings, 2026-12-03

[measured] **The close's readings, on `wf-gd` at `670d78862`
(`v3.6.4-23-g670d78862`)**:
`bench/v3.6.4/results-gd-close-v3.6.4-19-g85d92ba8e.md`, archive
`bench/v3.6.4/archive/gd/s4/` (A `b838f688d`, B `85d92ba8e`). A frame is
46 ns recycled and 201 ns from the host's allocator, a plain call 5 ns;
M1 inside both same-binary controls in 20 cells of 20 (H5's clause met,
no verdict, KG-517); at four cores 0 or 1 global frame allocation in a
late window for three shapes of six (KG-515); cells 35.3 minutes of 80.

[verified] **Suite, twice, Debug, under `mlock build`, the host hunks in
no commit.** On `670d78862`'s build inputs: 0 failed of 5,859 run (5,862
listed, 3 disabled), 2,268 s. On the merge of `origin/dev` at `906f51c10`
(`d20836379`, `v3.6.5-4-gd20836379`: WAL-AB-001-S2 and the re-filing,
conflicts in three documents only): **0 failed of 5,890 run (5,893
listed), 2,243 s**, after a rebuild of 2,664 s.

**Review** (`critics-developer`, read only, two passes: the code pieces,
then the record). Applied: `coro.hpp`'s sentence on when a frame reaches
the heap; the bench's argument parsing and three comments; the driver's
guards; H5 said refuted by its own clause; H4's steady-state clause
stated; seven figures. Rejected: dropping a no-op line inside a timed
loop of the bench (the committed loop stays the measured one); naming
the results file by its full path in `coro.hpp` (a second rebuild of the
tree for a spelling). **The corrections were not reviewed again.**

### GD-S4, the close: landed 2026-12-03

[verified] **Suite a third time, on the tree that lands.** `origin/dev`
moved to `4a70e87df` with build inputs (WAL-AB-001-S3: the segment body
pool behind `KDS_WAL_SEGMENT_POOL`, off) before the close was written,
so `wf-gd` merged it at `ab8e32771` (`v3.6.5-12-gab8e32771`, no
conflict; the host hunk in `CMakeLists.txt` re-placed by hand) and the
gate was run again, Debug, under `mlock build` (waits 0 s and 1 s), the
host hunks in no commit: **0 failed of 5,918 run (5,921 listed, 3
disabled; 7 of the 5,918 skipped by their own guards, 4 of them
WAL-AB-001-S3's extent cells on this host's file system), 2,550 s**,
after a rebuild of 2,219 s. Not executed: a suite with the frame cache
on (KG-516), any sanitizer build, the census again (§5a).

**`origin/dev` moved once more, documents only**, to `65e663838`
(WAL-AB-001-S4 and S5: results files, their archive, marks, the order,
`known-gaps.md`); merged at `dcdea1dbd` with no conflict. No build input
differs between `ab8e32771` and `dcdea1dbd`, so the suite above stands
for the landing tree.

**GD's three gaps are KG-515, KG-516 and KG-517.** They were written as
KG-514 to KG-516; WAL-AB-001-S5 entered its own KG-514 on `dev` first
(the pool's cold body), so GD's were renumbered by one in
`known-gaps.md`, the register, the results file, the index, the
milestone table and this order. The register had no row for
WAL-AB-001-S5's KG-514; one is added here so the next number is read
right. No source file names any of the numbers.

**The close's tag**: `v3.6.6`, annotated on the landing merge on `dev` (§5a);
GD moves no superblock version (the tree's 44 is WAL-AB-001-S2's).

**Landing**: `wf-gd` merged into `dev` with `--no-ff` and `dev` pushed
with `--no-verify` - **the pre-push hook is skipped**, the suite having
run green on the landing tree's build inputs (`ab8e32771`, 0 failed of
5,918). `main` untouched. The merge commit and the push's outcome are
in the run's closing report, not here (this entry is inside the merge).

**Budget**: the close's cells 35.3 minutes of 80; the third suite and its
rebuild (79.5 minutes) are the gate re-run for a moved `dev`, stated
apart.

[stopped] **After the landing, recorded 2026-12-03: `dev` is pushed at
`d311c5113`, and the tag `v3.6.6` is not made.** The merge of `wf-gd` at
`8a781192f` over `dev` at `65e663838` is `d311c5113`
(`v3.6.5-21-gd311c5113`), pushed with `--no-verify`, the hook skipped on
the suite above; `wf-gd` pushed too. The run's guard refused the
annotated tag on that commit, and its push, under auto gate, so the tag
was left out and not made another way; `msync` answered HTTP 403, so the
record is here. Its message as written is at
`~/bench-runs/gd/s4/tag-v3.6.6.txt` on the measuring host. **The
operator's to do**: the annotated tag `v3.6.6` on `d311c5113` from that
file, and its push, or another number if a tag has been taken since.
Until then every sentence of this order that names `v3.6.6` names a tag
that does not exist, and the highest tag is `v3.6.5`.

STAGE GD-S4 landed
