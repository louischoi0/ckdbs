# Work order HOST-AA-001 - a host profile: the CPUs and memory the server may use, as the kernel reports them and as a short probe reads them, in one place - so a reactor's placement, the WAL writer's and the pool's memory stop being guessed

Status: **WRITTEN 2026-12-04 (UTC), not opened** (`raft-marks-2026-12-04.md`
§3), on the operator's word, given in Korean and rendered here: *"Add the
recommended ones to the milestone as you recommended, and write the
widening option as a separate milestone."* The widening option, as CLA
had put it: if "the device" is taken past storage, the CPU topology
(performance and efficiency cores, the L2 and L3 caches) and the memory
(huge pages, NUMA) become facts to profile too, feeding a reactor's
placement, the pool's memory and a hash's size; and, being outside `IO`,
it belongs in an order of its own. Written by CLA in a claude.ai session
on a clone of `origin/dev` at `72b0610f` (`v3.6.7`), documents only.
**Nothing was built, run or measured.**

Named under `docs/rules/rule-document-ids.md`; category `HOST`, new with
this order (its §4 row is added by the same commit). It follows no order.
Inside this file `S0`, `R1`, `Q1`, `H1` are this order's.

**Exploratory first**, as IO-AD-001: a census (S0) and a standalone probe
(S1) before any engine code, and a bar before the build (Q6). Its reported
facts are read through TOOL-AA-001's library.

Tags: `[operator]`; `[source-read]` with `path:line` at `72b0610f`;
`[measured]` quoted, with its file; `[design]` CLA's, unbuilt;
`[assumed]` unverified.

Related: `workorder-tool-aa-001-inspect-tools.md` (the reader and the
tool); `workorder-io-ad-001-device-profile.md` (the storage side; its
R11); `workorder-ba-parallelism.md` (BA-S2, `reactor_cpus`);
`workorder-fn-scenario-5-above-one-core.md` (FN-R7, FN-R8: the harness on
E-cores, the server on P-cores); `workorder-dq-cabin-miss-build.md` (the Cabin-linked
join's hash); `workorder-io-aa-001-completion-queue.md` (registered buffers);
`workorder-gd-coroutine-frame-cost.md` (the coroutine
frame cache); `docs/rules/rules.md` §3,
§4; `docs/spec/sched.md`.

## 0. What HOST-AA-001 is

`[source-read]` What the engine knows of its host at `72b0610f`:

- **One number.** `std::thread::hardware_concurrency()` at start, and
  `cores` is refused above it (`src/server/expeditor.cpp:863-872`).
  `[assumed]`: libstdc++ answers with the CPUs online, not the CPUs this
  process may run on, so a server in a cgroup or under `taskset` limited
  to 4 CPUs of 24 accepts `cores = 8` and runs two reactors on one CPU -
  the serialisation the check exists to refuse. S0 reads it.
- **A placement by number.** Reactor k is pinned to `reactor_cpus[k]`, or
  by default to CPU k with core 0 unpinned, which "puts reactors 0 and 1
  on one physical core's SMT siblings on a host that numbers siblings
  adjacently" (`include/kds/server/expeditor.hpp:567-577`). On a hybrid
  CPU, CPU k may be an efficiency core; nothing says which.
- **Pinning is best effort** and a refusal is a warning
  (`src/server/expeditor.cpp:1696-1711`).
- **The pool's frames** come from `make_unique` chunks
  (`src/storage/device_page_store.cpp:387`): no huge pages, no node.
- **`kMaxCores` is 64** (`include/kds/server/superblock.hpp:487`).
- The WAL writer thread is placed by nothing.
- `[measured]` The measurement rules already place by hand what this
  order would read: FN-R7 and FN-R8 put the server on P-cores 0 to N-1
  and the harness on E-cores 16 to 23, and record the governor.

`[design]` What that costs: a performance choice made per host by the
operator, from knowledge outside the engine, unchecked by it. Every
choice here costs **time, not a page** - an unpinned or doubled-up
reactor is slower, never wrong - except where a mistake silently
serialises reactors (the cgroup case above), which reads as a slow server
with nothing in the log.

**What HOST-AA-001 is for, in one line**: one profile of the CPUs and
memory this server may use, read at start behind the platform layer,
reported in `sys.host`, checked against `cores` and `reactor_cpus`, and
offered to the orders that place threads or size memory - which choose
for themselves.

**What it is not**: an auto-tuner. It changes no default in this order
(Q2), moves no thread after start, and sets nothing on the host.

## 1. The tree as read `[source-read]`

§0's list. In addition:

- `rules.md` §4: direct system calls are allowed only in the platform
  layer; the profile lives there.
- `rules.md` §3: reactors never block; the cross-core primitive is the
  eventfd kick, so the cost of a kick between two CPUs is a property of
  the host the engine pays on every cross-core wake.
- The reactor's idle is `epoll_wait` (`src/sched/epoll_io_backend.cpp:88`);
  a cgroup `cpu.max` quota throttles a busy reactor by the period, a
  stall the engine does not see as anything but latency `[assumed]`.

## 2. The candidates `[design]`

**H-report.** The reported facts, through TOOL-AA-001's
`ReadHostFacts()`, once at start:

- the CPUs online, and the CPUs this process may run on (affinity mask,
  cgroup `cpuset.cpus.effective`);
- per CPU: its core and package, its SMT siblings, its type on a hybrid
  CPU (performance or efficiency), its NUMA node;
- caches: each level's size, line size, and the CPUs that share it;
- NUMA nodes: their CPUs, their memory;
- cgroup `cpu.max` (quota and period), `memory.max`;
- memory: page size, transparent huge page mode, free huge pages of each
  size, `RLIMIT_MEMLOCK`;
- the frequency governor of each CPU the server would use;
- whether the process runs under a container or a hypervisor, as
  reported.

**H-probe.** Read facts, bounded, run by the operator's tool (Q3):

- **the kick matrix**: an eventfd kick's wake latency between each pair
  of CPUs the server may use (p50, p99), the engine's own cross-core
  primitive measured where it would run; siblings, same L3, other L3,
  other node;
- **per-CPU speed**: one fixed loop's time on each CPU, so a P-core and an
  E-core read as what they are, not what they are named;
- **the pool's touch**: the time to fault in the configured pool with and
  without huge pages, on the node of the reactors and off it.

**The seam.** One value, the host profile, produced in the platform layer
and read by the start-up checks and by whoever places a thread or sizes
memory. The simulator supplies a profile its seed chooses (R5).

**What each fact would feed** (no choice is made here but Q2's):

| fact | the choice it informs | whose | today |
|---|---|---|---|
| allowed CPUs | refusing `cores` above them (H1) | this order's S2, Q2 | `hardware_concurrency()` |
| siblings, types, kick matrix | a default `reactor_cpus`: one reactor a physical core, performance cores first, CPUs that kick each other cheaply | Q2 | CPU k |
| device node and IRQ CPUs (IO-AD-001) with CPU nodes | where the WAL writer and the completing reactor run | IO-AA-001, a follow-up | unplaced |
| L2 / L3 size and sharing | a hash's partition size (the Cabin-linked join), a sort's run size | DQ, follow-ups | constants |
| line size | the padding of per-core counters | follow-up | `alignas` constants |
| huge pages, pool touch, node | the pool's memory: huge pages, bound to the reactors' node | follow-up (Q4) | `make_unique` |
| `RLIMIT_MEMLOCK` | registered buffers for a kernel queue | IO-AA-001 | not read |
| `cpu.max` quota | a warning that busy reactors will be throttled | this order's S2 | not read |
| governor | stated in `info` and beside every measurement | FN-R8 | by hand |

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | **The start-up check counts the wrong CPUs**: under a cpuset or `taskset` narrower than the host, `hardware_concurrency()` reports more CPUs than the process may use, and `cores` above the allowed count starts | S0 finds libstdc++ already answers with the affinity mask |
| H2 | Every fact of H-report is readable unprivileged on the host, in a podman container and in a VM | one needs privilege; it is then left out and said so (Q5) |
| H3 | **The default placement costs**: on the ukjin host, reactors on CPU k (siblings adjacent, if they are) read slower than one reactor a physical core on performance cores, by more than the width, at `cores` 2 and 4 | S1's cells agree within the width; Q2's default then stays |
| H4 | **The kick matrix has structure**: wake latency differs between siblings, same-L3 and other-L3 pairs by more than its own spread | the matrix is flat; it is then reported and feeds nothing |
| H5 | **Huge pages or node binding move the pool**: the touch time, and a read-heavy cell's tps, differ with huge pages on against off by more than the width | they agree; Q4's follow-up is not written |
| H6 | The probe is a reading: the kick matrix and per-CPU speed repeat within a width S1 states, in a time short enough for where Q3 puts them | they do not |
| H7 | Reading H-report costs start nothing outside the floor | S3 reads it |

## 4. Rules

- **R1. A performance choice only.** Nothing in this order touches
  durability or an answer; a fact read wrong costs time, and the order
  says so where it might cost more than a little (a doubled reactor).
- **R2. One reader.** Through TOOL-AA-001's library, in the platform
  layer; `hardware_concurrency()` is replaced, not joined.
- **R3. Read at start, fixed for the run.** No thread moves after start;
  no profile re-read.
- **R4. The operator's word wins.** `cores` and `reactor_cpus`, when set,
  are kept as set; the profile can refuse a value that names a CPU the
  process may not use, and otherwise only reports what it would have
  chosen.
- **R5. Determinism.** The simulator supplies a host profile its seed
  chooses; no engine path depends on a profile it cannot produce.
- **R6. Nothing on the volume.** A volume moved to another host starts
  with that host's profile; nothing on disk names a CPU (as AT-S9 left
  nothing that names a core).
- **R7. Userspace, unprivileged.** The order sets no governor, no IRQ
  affinity, no huge page pool, no sysctl. What the host should be set to
  is stated in the manual, for the operator to do.
- **R8. A probe's figure names its method** and the governor.
- **R9. No constant without its measurement, and no second name.**
- **R10. The storage side is IO-AD-001's** (its R11): the device's node,
  queues and IRQs are read there; a placement that needs both reads both.

## 5. Items for the operator (HOST-AA-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1, then a stop | (b) whole | |
| Q1 | The category. | `HOST` - the machine the server runs on, outside its devices | (b) under `IO` | |
| Q2 | The default `reactor_cpus`. | in this order, unchanged: the profile reports in `info` and `sys.host` what it would choose and why; a changed default is a follow-up on H3's figures and the operator's mark | (b) changed here past S1's bar | |
| Q3 | Where H-probe runs. | a tool under `tools/`, run by the operator; start runs H-report only | (b) at start, inside a time S1 states | |
| Q4 | Huge pages and node binding for the pool. | priced in S1 (H5), built by a follow-up `HOST-AB-001` if the operator asks | (b) built here | |
| Q5 | `cores` above the allowed CPUs (H1). | refused at start, as above the host's count is today, with the allowed count named | (b) a warning only | |
| Q6 | The bar for the build (S2). | built if H1 stands, or if any of H3, H4, H5 stands; otherwise the order closes after S1 with the census and the tool | (b) built whatever S1 shows | |
| Q7 | The view. | `sys.host`: one row a CPU the process may use, its facts, and the reactor pinned there; one row of memory facts | (b) `info` only | |
| Q8 | The hosts S1 reads. | the ukjin host; a podman container with a narrowed cpuset; one VM the operator names | (b) the host only | |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census, no engine code: every line of the tree that assumes a CPU count, a placement, a line size, a page size or a cache size; on Q8's hosts, H-report through TOOL-AA-001's tool. H1, H2 answered | `instructions/v3.6.0/host-aa-001-s0-census.md` |
| **S1** | the probe, standalone: the kick matrix, per-CPU speed, the pool's touch; the placement cells of H3 at `cores` 2 and 4 under the method the operator names; each repeated. H3 to H6 answered; a stop for Q6 | `bench/<version>/results-host-aa-001-s1-<describe>.md`; the probe under `tools/` |
| **S2** | the profile behind the platform layer: the start-up check on allowed CPUs (Q5), the `cpu.max` warning, `sys.host`, the `info` line with the placement it would choose; the simulator's profile; no default changed (Q2) | code; `sys-views.md`; `sched.md` |
| **S3** | start's floor with and without the profile. H7 answered | `bench/<version>/results-host-aa-001-s3-<describe>.md` |
| **S4** | the close: the facts handed to their orders (DQ, IO-AA-001, GD, a placement follow-up, `HOST-AB-001` if asked); the manual's page on what to set on a host | specs, the orders, `manual/server/` |

`[PROPOSED]` tag groups: {S0, S1}, {S2, S3}, the close.

## 7. What HOST-AA-001 does not do

- Change the default `reactor_cpus`, move a thread after start, or pin
  the WAL writer (Q2; follow-ups).
- Allocate the pool from huge pages or a node (Q4).
- Set anything on the host (R7).
- Keep a table of CPU models.
- Read the storage side (R10).

## 8. What must be met first, and what waits for it

- TOOL-AA-001's S1 comes before this order's S0 by its Q5 (a).
- S1's placement cells and IO-AD-001's H8 cells share the host; they run
  in separate cells.
- S2 touches `src/server/expeditor.cpp`'s start-up checks; nothing open
  is on them at `72b0610f` `[source-read]`, by the register.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04

Written from `72b0610f`, documents only. §0's `path:line` were read at
`72b0610f`; libstdc++'s answer and every host interface are `[assumed]`.
Not opened.
