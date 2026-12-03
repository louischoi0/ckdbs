# Work order GD - the statement's coroutine frames: every heap allocation a resident statement makes counted by site, the frames that need no suspension removed, and the frames that remain recycled per core through the promise's own allocation

Status: **WRITTEN 2026-12-02, not opened** (`raft-marks-2026-12-02.md` §4),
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
