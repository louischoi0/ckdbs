# Work order IO-AA-001 - a completion queue in the reactor: a disk request submitted from a core and completed on it, behind one seam with a backend that needs no kernel interface the host may lack

Status: **CLOSED 2026-12-04 (KST)** at S5 on `wf-io-aa-001`, runner run
1796349889751 (auto gate); opened 2026-12-04 (KST) at `4377c407e`,
runner run 1796341217451 (auto gate), Q0 (c). Written 2026-12-03
(`raft-marks-2026-12-03.md` §2),
on the operator's words, each given in Korean and rendered here: *"What
direction should kdbs take?"*; then, to CLA's answer, which proposed four
steps - the log written direct, a completion queue in the reactor, the data
file opened direct, the device's atomic write - *"Write the milestones for
steps 1 to 4, one milestone each."* This is step 2. Written by CLA in a
claude.ai session on `direct-io-orders-and-document-ids`, a branch of the
session's clone, from `34c31605` (`origin/dev`), documents only. **Nothing
was built, run or measured.** §1 is read in the tree at `34c31605`.

Named under `docs/rules/rule-document-ids.md`. Inside this file `S0`, `R1`,
`Q1` are `IO-AA-001-S0`, `-R1`, `-Q1`.

**Exploratory first.** A census (S0) and a standalone spike (S1) come
before the seam is built, and the queue's kernel backend is built only past
S1's bar (Q6).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `34c31605`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `instructions/v3.4.0/workorder-de-page-read-off-the-reactor.md`
§2 (M1, M2), DE-Q4, DE-Q5, DE-Q9; `include/kds/sched/io_backend.hpp:8-16`;
`include/kds/storage/page_reader.hpp`; `docs/spec/page.md` §12;
`docs/spec/sched.md` §1, §9; `docs/inflight/known-gaps.md` ("Statement
scheduling", the page reader's entries);
`instructions/v3.5.0/workorder-fa-what-still-stops-a-core.md`;
`docs/rules/rules.md` §4 (injectable I/O).

## 0. What IO-AA-001 is

`[source-read]` DE asked how a page read leaves a reactor and was marked
M1, a fixed number of threads, over M2, "a completion queue (`io_uring`)
drained in the reactor's I/O phase", "a new dependency on a kernel
interface" (DE-Q5). What stands today:

- `io_backend.hpp:8-16`: the reactor's backend is "level-triggered
  readiness, not a completion queue"; "`O_DIRECT` and a completion queue
  for the data file are not built".
- `page_reader.hpp:60`: `kPageReadThreads = 4`, `[provisional]` in
  `known-gaps.md` - "no cell has priced another number".
- `page_reader.hpp` (its header, DE-Q9 `[quiet-wrong]`): a thread "touches
  no frame"; what its read leaves is the page in the operating system's
  cache, and the statement's next fetch copies it from there.
- `page.md` §12: three callers' misses leave the reactor so; "every other
  reader blocks its core for the device's time".
- `src/sched/scheduler.cpp:507-509`: phase 5, "submit pending I/O", is a
  comment - "batched submission is Phase 2+ (e.g. a real io_uring
  submission queue)".

**Why now.** IO-AB-001 opens the data file direct. Then DE's path has
nothing to stand on: "with it a read off the reactor would leave nothing
behind for the fetch that follows" (`page.md` §12). A direct read must
land in memory the engine owns and be handed to the statement by its own
core. A request that completes **on the core that submitted it** gives that
without a thread touching a frame. IO-AA-001 builds that transport and
moves one consumer onto it; it does not change where a page's bytes land
(Q5) - that is IO-AB-001's.

**What IO-AA-001 is for, in one line**: one seam for disk requests, with
a deterministic backend for the simulator, a thread backend that runs
everywhere, and a kernel-queue backend where the host has one and the
measurement earns it.

## 1. The tree as read `[source-read]`, at `34c31605`

- **The reactor's phases** are `sched.md`'s; phase 1 drains readiness
  through `IoBackend` (`include/kds/sched/io_backend.hpp`), whose handles are sockets.
- **Disk reads on a reactor** are `pread` (`src/storage/file_page_device.cpp`,
  `ReadAt`), a foreground one booked `io.page_read` as "a blocking `pread`
  on the reactor" (`src/storage/device_page_store.cpp:1225`).
- **The probe**: `ReadPageNoWait` is `preadv2` with `RWF_NOWAIT`
  (`file_page_device.cpp:169-170`), and falls back to a plain read where
  the file system refuses the flag.
- **Threads that are not a core's** (`sched.md` §9, invariant 1): the WAL
  writer, the data file's sync thread, the page reader's four - all
  started at startup.
- **The build links no kernel-queue library**: `CMakeLists.txt` finds
  OpenSSL (`:271`) and nothing for `io_uring`; the image is `ubuntu:24.04`
  (`Dockerfile:5`, `:14`).
- **The simulator** replaces devices, not syscalls (`rules.md` §4): a
  request's order of completion must be the simulator's to choose.

## 2. The candidates `[design]`

**The seam.** One interface for a disk request - a read or a write of a
caller-owned buffer at an offset, or a sync - with a token the submitter
polls or is woken by. Three backends:

- **B-sim**, a queue the simulator drains in an order its seed chooses.
- **B-thread**, the page reader's threads generalised: a thread makes the
  call and marks the token; the submitter's core is kicked through the
  one cross-core primitive there is.
- **B-ring**, one kernel queue (`io_uring`) per core: submissions leave at
  phase 5, completions are drained at phase 1, the queue's descriptor
  registered with the reactor's readiness set so an idle core wakes for
  it. No submission thread, no registered buffers, no shared ring (Q7).

**The first consumer**: the miss DE moved off the reactor - the same three
callers, the same park, the same re-run from the statement's head - with
the read made through the seam instead of `PageReader`'s own queue.
`PageReader` becomes B-thread's first client or is replaced by it (S2
decides, with no behaviour changed).

**What it does not propose**: moving the log onto the queue, converting a
reader that blocks its core today, read-ahead, or any change to what a
miss leaves behind.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | B-ring is not available in every deployment the project supports: at least one of the image, a container's default policy or a supported kernel refuses it | S0 finds it available in all of them; B-thread is then a test backend only |
| H2 | 8 KiB reads at queue depth above 4 complete faster through one ring than through four threads on the measuring host's device | S1's spike reads no difference outside the spread at depths 8, 16 and 32 |
| H3 | A miss through B-ring costs its core less CPU than a miss through a thread and a kick | S4's per-miss server CPU, on DE's close rig, is inside the spread |
| H4 | A reactor with nothing submitted makes no call for the queue: `cores = 1`, and a resident workload at any core count, read inside the floor | any such cell reads above A |
| H5 | The simulation corpus is seed-identical before and after S2 with B-sim standing where `PageReader`'s in-place service stood | any seed's run differs |
| H6 | The moved consumer changes no answer, refusal, wait-event count or park | the suite, the sim corpus or DE's cells move |

## 4. Rules

- **R1. The engine names the seam, never the kernel interface.** No file
  outside the backend includes a kernel-queue header or calls it.
- **R2. A request completes on the core that submitted it.** No backend
  hands a completion to another core's reactor; B-thread's kick wakes the
  submitter and nothing else.
- **R3. The buffer is the submitter's and outlives the request.** A
  submitter that is cancelled or timed out does not free or reuse the
  buffer until the request's completion is drained; the design states this
  for every consumer before its code.
- **R4. A backend always exists.** B-thread is built and tested wherever
  B-ring is; the backend is chosen once at start, said at `info` and in a
  `sys` view, and never changed while the server runs.
- **R5. Determinism** (`rules.md` §4). Every consumer runs under B-sim in
  the simulator; no engine path depends on a completion order B-sim cannot
  produce.
- **R6. No dependency is taken silently.** A library, a minimum kernel
  and a container policy are the operator's (Q2, Q3); `CLAUDE.md`'s
  "proposed, never decided, by CLA" holds.
- **R7. No constant without its measurement**: a queue's depth and
  B-thread's thread count are `[PROPOSED]` from S1 and stated with the
  cell that set them. `kPageReadThreads` stays `[provisional]` until
  then.
- **R8. Zero overhead at one core and at rest** (H4).
- **R9. Wait events keep their names and counts** (DE-R9): one
  `io.page_read` a read.
- **R10. DE-Q9 is not re-opened here.** Under this order a read still
  leaves no image of a page outside the device but the operating
  system's and the pool's (Q5).

## 5. Items for the operator (IO-AA-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1 - a census and a standalone spike, no engine code - then a stop | (b) through S2, the seam with no kernel backend; (c) whole | **(c)** `[operator]`, the runner's prompt of run 1796341217451 (2026-12-04 (KST)): "the whole milestone, every stage ... in the order's written order"; Q6 is unmarked, so S3 waits on whatever Q6 is marked when S1 lands |
| Q1 | The seam's place. | a disk-request interface of its own beside `IoBackend`, polled in the reactor's I/O phase | (b) `IoBackend` widened to carry requests | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796343331853), at S2's opening: `sched::DiskQueue` (`include/kds/sched/disk_queue.hpp`); its two S2 backends complete off the reactor or at the driver's word, so neither polls in phase 1 - the I/O-phase drain is B-ring's (S3) |
| Q2 | B-ring's dependency. | `liburing` as an optional system package: found, B-ring is built; absent, the build has B-thread only and says so | (b) raw system calls, no library; (c) the library vendored | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796344620209), at S3's opening, in place of the written (a): `liburing` is absent from the host (`pkg-config`, `/usr/include`) and from the image (S0), so (a) builds no B-ring on either and leaves S3 and S4 untested; `<linux/io_uring.h>` is present on both, and S1's spike and S0's probe already run on raw calls. No dependency is taken: B-ring is three system calls in `src/storage/ring_disk_queue.cpp` (R1, R6) |
| Q3 | The kernel B-ring needs. | probed at start by what the queue reports it supports, falling to B-thread; no version is assumed and the platform's floor is not set by this order | (b) this order sets the floor | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796344620209), at S3's opening: `RingDiskQueue::Create` sets each core's queue up and asks `IORING_REGISTER_PROBE` for `IORING_OP_READ`; any refusal is said at `info` and B-thread is built |
| Q4 | The first consumer. | DE's three callers' miss, and nothing else | (b) also the write-out's reads; (c) also the checkpoint's write-out | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796343331853), at S2's opening |
| Q5 `[quiet-wrong]` | Where a read's bytes land under this order. | unchanged from DE: read and dropped, the operating system's cache keeping the page. Landing in a frame is IO-AB-001's item, on its own proof | (b) decided here | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796343331853), at S2's opening: the seam's one request is a page's warm read, its bytes dropped in a buffer the backend owns |
| Q6 | The bar for B-ring (S3). | built if S1 shows H2 standing at depth 8 or above; otherwise the order closes after S2 with the seam, B-sim and B-thread, and B-ring left to a follow-up (`IO-AA-002`) | (b) built whatever S1 shows; (c) the order closes after S1 with nothing built | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796342147896), at S1's landing: the bar is met - H2 stands at depth 8, 16 and 32 by 1.74x to 3.85x (`bench/v3.6.5/results-io-aa-001-s1-v3.6.5-44-gecd79c56b.md`), so S3 is built |
| Q7 | The queue's options. | one queue a core; no kernel submission thread, no registered buffers or files | (b) each priced in S1 | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796342147896), at S1's opening: the spike's ring has none of the three |
| Q8 | S1's measurement method (`bench/README.md`, "A measurement names its method"). | `DEV-GATED`: H2 is about the host's device, which `DEV-FIXED`'s `null_blk` is not, and `DEV-FIXED` is not yet a method (`workorder-wal-ab-002-pool-read-on-a-fixed-device.md`'s H1 unrun) | (b) `DEV-ASIS` | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796342147896), at S1's opening; the gate is read once, after the file's fill and a 90 s rest - a cell writes nothing; a departure from `bench/README.md`'s per-cell gate |

**S4's method** (`bench/README.md`, "A measurement names its method"):
`DEV-GATED`, as Q8 was - `DEV-FIXED` is still not a method (its H1 unrun,
`bench/README.md`); CLA's proposal, adopted under auto gate (runner run
1796347487162), at S4's opening. The gate is read once, after the load and a
90 s rest, as at S1 (a cell writes 32 to 36 KiB a window). **Departure, recorded at S4's landing**: only
rounds 0 and 1 ran `DEV-GATED` (gate 74,315, 91 %); rounds 2 and 3 and
the cell-i re-run ran `DEV-ASIS` - the second runner's gate read 56,263
(69 %) and the runner did not stop on it - and are compared only with
each other. H3's verdict rests on those rounds (`schedstat`, nanoseconds);
no `DEV-GATED` round carries a nanosecond counter.

**The close's method**: the overhead A/B is `DEV-TMPFS` (GE's cell, as at
WAL-AB-002's close), and B-thread's re-priced rest cell is resident, with no
device in its path; CLA's proposal, adopted under auto gate (runner run
1796349889751), at S5's opening. `DEV-FIXED` is still not a method, and
`DEV-GATED`'s 90 s rest per cell does not fit the close's budget.

**Whether B-ring becomes the default backend**: not decided here. The
default stays `thread` (S3's decision). S4's figures - a park 34 to 44 %
shorter, 8 to 12 µs more CPU a miss on the asking core - are the operator's
to weigh, together with H1 (the kernel refuses the queue in a container's
default policy). Recorded as an open question, not a mark. **Marked
2026-12-04, (b)** `[operator]` (`raft-marks-2026-12-04.md` §10): `ring` is
to be the default where the start probe creates the queue, `thread` where
it is refused. No code moved under this mark; the flip is an order not yet
written (`IO-AA-002`), which reads S4's CPU a miss and B-ring at rest first.

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census, no engine code. Every call that reaches the data file or the log, its thread and what it holds (FA's census, re-read at the opening commit). Whether the kernel queue can be created: on the measuring host, in the project's image, under a container's default policy, and what each reports as supported. `liburing`'s presence in the image and the host. H1 answered | `instructions/v3.6.0/io-aa-001-s0-census.md` (named `v3.2.0/` before the 2026-12-03 re-filing) |
| **S1** | the spike, standalone: 8 KiB reads of a file larger than memory on the data file's device, at queue depths 1, 4, 8, 16, 32, through four threads and through one ring, buffered-cold and direct. H2 answered; a stop | `bench/<version>/results-io-aa-001-s1-<describe>.md`; the spike under `bench/` |
| **S2** | the seam, B-sim and B-thread; `PageReader`'s service moved behind it with no behaviour changed; the suite and the sim corpus. H5, H6 answered | code; `sched.md` (the I/O phase), `io_backend.hpp:8-16` restated |
| **S3** | B-ring, past Q6's bar: the queue per core, its descriptor in the readiness set, submission at phase 5, the probe and the fall to B-thread; cells: a cancelled asker's buffer outlives its request (R3); a queue that cannot be created falls back and says so; a full queue | code; `sched.md` |
| **S4** | DE's close rig and DX's pool-pressure cell, B-thread against B-ring against the opening commit, `cores` 1 and 4, the last run with ASH. H3, H4 answered | `bench/<version>/results-io-aa-001-s4-<describe>.md` |
| **S5** | the close: `page.md` §12, `known-gaps.md`'s page-reader entries, the manual's note on the backend in force | specs, `known-gaps.md`, `manual/server/` |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1},
{S2, S3}, the close.

## 7. What IO-AA-001 does not do

- Open any file direct (WAL-AA-001, IO-AB-001).
- Move the log's writes or syncs, or the data file's sync thread, onto
  the queue.
- Make any reader that blocks its core today stop blocking it.
- Add read-ahead, coalesce reads, or change a slice's size.

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1. S2 touches `device_page_store.cpp` and
  `scheduler.cpp`; Q0 orders it against what is open there.
- **IO-AB-001's build waits for this order's S2** (the seam), not for
  B-ring.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-03

Written on `direct-io-orders-and-document-ids` from `34c31605`, documents
only. §1 read at `34c31605`; no host, kernel or timing was read.

### IO-AA-001-S0 - the census (landed 2026-12-04 (KST))

[verified] H1 stands. On `wf-io-aa-001` from `4377c407e`, runner run
1796341217451 (auto gate), opened under Q0 (c). `io_uring_setup` succeeds
on the host (kernel `7.3.6-300.fc45`, 65 operations, an 8 KiB read
completed through the queue buffered and `O_DIRECT`, the `O_DIRECT` one
waking a `poll()` blocked on the queue's descriptor - the buffered one was
posted before `poll()` was called); the project's image refuses it under
podman's default policy (`ENOSYS`, seccomp), under seccomp lifted
(`EACCES`, inferred to be SELinux's container label, no AVC read) and
under Docker's default seccomp profile run by podman (`EPERM`; no Docker
daemon tried). `liburing` is absent from the image and the build; the
probe needs none. The census of calls reaching the data file and the log
names the page reader's `WarmPage` as the one read a thread makes for a
core, and finds a reactor blocked by a segment roll's syncs, creation and
renames and by a wait on the data file's sync thread.
Record: `io-aa-001-s0-census.md`; probe: `bench/io_aa_001_uring_probe.cpp`.

- **Review** (`critics-developer`, two passes): first pass fixed three
  probe bugs - one `user_data` for both reads (a late completion read as
  the other's, its buffer freed in flight), `res > 0` passing a short
  read, a build comment claiming libc alone - and two census overclaims
  (a Docker daemon implied, the build line); applied its recommendations:
  `pre_poll_ready` recorded (it showed only the `O_DIRECT` read woke a
  blocked `poll()`), every cell re-run raw (results unchanged), errno names
  by `strerrorname_np`, a stop after a refused submit, `-fno-exceptions`,
  the SELinux attribution marked inferred, the order's Q0 mark, §6 path and
  index row corrected. Second pass fixed three census errors - the segment
  roll and the wait on the data file's sync thread, both blocking a core,
  were missing from §4.2; backup, archive and restore reach the log's
  files by path outside the two device classes - and the WAL writer's
  reclaim, the preparer's unlinks and `NameAdopted`'s unreachable path;
  its two notes (`FlushPages`' callers, `DeviceHoldsNoPage`'s read)
  applied. Rejected: none. Aspects: no on-disk format, recovery,
  concurrency or overhead aspect is touched - no engine code.
- **Suite**: not re-run - no build input changed: `4377c407e` differs from
  `7c5b194c4` only under `docs/`, `bench/`, `instructions/`, and S0 adds a
  probe outside `CMakeLists.txt`; the full suite read 5924/5924 at
  `7c5b194c4` (WAL-AB-002-S2).
- **Time**: about 20 minutes of probing and reading, no measurement lock
  needed (no timing taken); the build lock held for the probe's compile.
- **Not done**: Docker's daemon itself (not installed), a kernel with
  `io_uring_disabled` set (root), an AVC record for the `EACCES` (root),
  the callers of `Flush` and `PersistPage` (§4.2).
- Overhead not measured; measured at the milestone's close.

### IO-AA-001-S1 - the spike (landed 2026-12-04 (KST))

[verified] H2 stands. On `wf-io-aa-001` from `ecd79c56b`, runner run
1796342147896 (auto gate), under `DEV-GATED` (Q8). One ring against four
threads, 8 KiB random reads of a 40 GiB file on `nvme0n1` (XFS on `/`), 3
reps of 4 s a cell: direct 54,046 against 31,035 reads/s at depth 8,
81,455 against 31,126 at 16, 117,026 against 31,296 at 32 (medians), the
ring's lowest run above the threads' highest in every cell; buffered-cold
alike (1.75x, 2.62x, 3.85x). The four threads plateau near 31,000 reads/s
from depth 8 on - four reads on the device at once; the ring also wins at
depth 1 and 4 by 10 % to 41 % (the hop), and costs 1.76x to 6.31x less
CPU a read. Q7 (a) and Q6 (a) marked under auto gate; S3 will be built.
Record: `bench/v3.6.5/results-io-aa-001-s1-v3.6.5-44-gecd79c56b.md`;
spike: `bench/io_aa_001_s1_spike.cpp`; raw:
`bench/v3.6.5/archive/io-aa-001-s1/`.

- **Review** (`critics-developer`): no bug in the spike (ring ordering,
  loop termination, eventfd coalescing, the cold-cache premise checked;
  tables recomputed from `cells.jsonl` exactly). Fixed in the results file:
  H2's claim narrowed to depths 8-32, the CPU ratio (1.76x-6.31x, not
  2.5-10x), the peak 1-minute load (2.07, not 1.66), a spread (11.1 %), an
  io-wq inference withdrawn, §5 no longer deciding Q6, the shared offset
  stream stated, the once-read gate named as a departure from per-cell
  `DEV-GATED`; in the order, Q8's bare "H1" cited by file. Applied:
  the scheduler archived (read after the run). Rejected: a re-run with
  per-rep seeds (the margin at depth 8+ is 1.7x to 3.9x against a spread
  of at most 28 %, so device noise cannot close it; the next grid varies
  the seed); the spike tidy-ups (they would change the measured source's
  hash with no result changed). Deferred to S3: whether io-wq workers
  serve buffered ring reads.
- **Suite**: not re-run - no build input changed: S1 adds a standalone
  spike outside `CMakeLists.txt`, a results file and its archive, and order
  marks; the full suite read 5924/5924 at `7c5b194c4`, whose build inputs
  `ecd79c56b` keeps.
- **Time**: measurement 10 min (fill 260 s, rest 90 s, gate 6 s, 60 cells
  240 s) under `mlock measure`, no wait for the lock; build under `mlock
  build`. Within the 25-minute stage budget.
- Overhead not measured; measured at the milestone's close.

### IO-AA-001-S2 - the seam, B-sim, B-thread (landed 2026-12-04 (KST))

[implemented] The seam and its two backends, no behaviour changed. On
`wf-io-aa-001` from `b8d7998dd`, runner run 1796343331853 (auto gate);
Q1 (a), Q4 (a), Q5 (a) marked at the opening. `sched::DiskQueue`
(`include/kds/sched/disk_queue.hpp`) carries one request, a page's warm read
whose bytes are dropped (Q5 (a)), and a ticket its core polls. **S2 decides
`PageReader` is replaced**: it is B-thread, `storage::ThreadDiskQueue`
(`storage/thread_disk_queue.hpp`, the files moved), unchanged but for the
seam's names - `threaded()` is `completes_later()`, `Submit` is
`SubmitWarm`. B-sim, `storage::SimDiskQueue` (`storage/sim_disk_queue.hpp`):
inline, the read made at the request (the single-core simulator's shape), or
deferred, completed by the driver in an order a splitmix64 draw of the seed
chooses, each completion waking the submitter's core. The dispatcher's three
DE call sites, the expeditor and `sim/instance` hold the seam; the expeditor
says the backend at `info` (R4's half). `sched.md` §2 restates the I/O
phases (neither backend uses phase 1 or 5; B-ring's drain is S3's),
`io_backend.hpp:8-16`, `page.md` §12, `rules.md` §3's lock table (a B-sim
row added) and `known-gaps.md` restated.

- **H5 stands**: 180 of 180 `ckdbs-sim` runs byte-identical, the base
  binary (`b8d7998dd`) against S2's - 10 seeds (the 6 committed and 101,
  202, 303, 404), modes `clean`/`sync-crash`/`crash`, toggles seeded,
  `offreactor` and `on`, faults `io` (rate 40) and `none`, 1,500 ops, 2
  iterations. Scripts and per-run output hashes:
  `bench/v3.6.5/archive/io-aa-001-s2/`. Not run: `ckdbs-sim-mc`, which
  wires no disk queue before or after S2.
- **H6 stands** for the suite: 5927/5927 (the 5924 before S2 and three new
  cells); DE's cells were not re-measured (S4's).
- **R5**: the new rig cell
  `DePageReadRigTest.UnderBSimAParkEndsOnlyWhenTheDriverCompletesItsRead`
  runs both cores' DE parks (point reads and a walk) under a deferred B-sim
  driven from the test thread; `SimDiskQueueTest` pins the seed's order.
- **Review** (`critics-developer`): one bug fixed - an inline B-sim queued
  its request before draining, so a driver on another thread could take it
  and leave the submitter a done ticket before the read (now made at the
  request, unqueued); a determinism comment corrected. Applied: the stale
  `page_reader.hpp` references in `rules.md`, `sched.md`, `page.md`,
  `known-gaps.md`; a B-sim lock row; the seam's "abandoned at a backend's
  stop" narrowed to B-thread's; `<atomic>` restored; a test's index guarded;
  an unexplained teardown `Drain` removed. Rejected: an inline-only
  constructor for B-sim (cosmetic; `sim/instance` passes seed 0, which an
  inline queue never draws).
- **Not done**: R4's `sys` view of the backend in force - left to S3, where
  a second server backend exists to name; a seed for `sim/instance`'s queue
  (inline draws nothing).
- **Suite**: 5927/5927 under `mlock build`, `-j4`, 295 s, Debug.
- **Time**: building and suite about 10 minutes, the H5 grid 2 minutes; no
  wait for the lock. Within the 25-minute stage budget.
- **Carried from S1**: S1 was merged into `dev` as `bd715dc8b` and pushed;
  its group tag `v3.6.6` was refused under auto gate and is not made.
- Overhead not measured; measured at the milestone's close.

### IO-AA-001-S3 - B-ring (landed 2026-12-04 (KST))

[implemented] B-ring, one kernel completion queue a core, behind the seam.
On `wf-io-aa-001` from `8988eabcf`, runner run 1796344620209 (auto gate);
Q2 (b) and Q3 (a) marked at the opening (§5). `storage::RingDiskQueue`
(`storage/ring_disk_queue.hpp`, `src/storage/ring_disk_queue.cpp`, the one
file naming `<linux/io_uring.h>`, R1) sets up one `io_uring` a core by raw
system calls, no submission thread, no registered buffers or files (Q7 (a)),
and probes `IORING_OP_READ` (Q3 (a)). A request is queued at the ask on the
asking core, handed to the kernel at **phase 5** (`Scheduler::SetSubmitHook`,
new: one call an iteration after the post-task hook; its `true` - entries the
kernel did not take - keeps the next iteration from blocking) and marked done
at **phase 1** by the io handler of the queue's descriptor, registered in the
core's readiness set: no thread and no kick (R2). Each core has 32 slots of a
page in one page-aligned block (`kRingDepth`, `[PROPOSED]` from S1's deepest
cell, R7); a slot is free only once its completion is drained (R3); a full
queue makes the read at the ask (`full`); `Stop` submits what was queued and
waits for every slot in flight before the buffers go. The submission queue is
the pending list (entries between the kernel's head and the tail).
`PageDevice::WarmTarget` (new, the file device's descriptor and offset) is
what B-ring reads; a device naming none is read at the ask.

**S3's own decision** (CLA's proposal, adopted under auto gate, runner run
1796344620209): the backend is the boot key **`disk_queue`**, `thread` (the
default) or `ring`; `ring` falls to B-thread where `Create` is refused, said
at `info` ("disk queue: ring refused (...); falling back to the thread
backend"). The default stays `thread` until S4 prices H3 and H4 - S3 changes
no running server that does not ask. R4's `sys` view: `sys.meta`'s new
`disk_queue` section (`disk_queue`, `_submitted`, `_completed`, `_full`); the
seam gains `backend()` and `full()`. Restated: `sched.md` §2 (the I/O
phases), `rules.md` §3 (a B-ring row: no lock, core-confined),
`sys-views.md` (the section), `page.md` §12, `io_backend.hpp`,
`manual/server/server.md` (the key), `known-gaps.md` (the page-reader entry).

- **Cells** (§6's three and the wiring): `tests/io_ring_disk_queue_test.cpp`
  - a request done only once its own core drains it, and a real reactor's
  phase 5 and phase 1 completing it; R3: a dropped ticket's slot stays in
  flight until its completion is drained, and `Stop` waits for one handed
  on and one still queued, and for reads whose submitting thread had exited;
  a full queue; a page with no descriptor; a queue the kernel refuses
  (`depth` past `IORING_MAX_ENTRIES`: `Unsupported`, "io_uring: setup
  refused: EINVAL"). `ExpeditorTest.TheDiskQueueInForceIsChosenAtStartAndNamedInSysMeta`:
  `thread`, `ring` and a refused ring, at 1 and 2 cores, `SHOW META`'s
  `disk_queue` naming each. `DePageReadRigTest.UnderBRingAParkEndsWhenItsCoreDrainsTheKernelsCompletion`:
  a file-backed two-core rig, its file dropped from the operating system's
  cache (`POSIX_FADV_DONTNEED`), point reads and a walk on both cores park,
  every answer right, `submitted > 0` and every request completed at the
  stop. That cell runs in the suite's working directory (the build tree,
  XFS): a tmpfs file cannot be dropped from the cache. A cell whose kernel
  refuses the queue skips and says why.
- **Review** (`critics-developer`): one bug fixed - `SubmitWarm` took its slot
  and published its entry before its allocations, so a throw could strand a
  slot (`Stop` waiting forever) or leave an entry the pending list did not
  name (a buffer freed under the kernel); a ticket comment corrected
  ("abandoned at a backend's stop"). Applied: the `pending` deque removed -
  the submission queue's head to tail is the pending list (the class of bug
  above gone, no steady-state allocation); one typed `Enter` for the three
  `io_uring_enter` calls; one aligned block for a core's buffers; an errno
  with no name printed by number; `SubmitPending` inert after `Stop`; a cell
  for a submitter thread that exited before `Stop` (the review's unverified
  risk, now read). Rejected: one `AttachTo(Scheduler&)` for the wiring
  written in the expeditor and two cells (it would make `storage` include
  `sched/scheduler.hpp`, a layering edge the tree does not have); a
  `disk_queue_in_force_` pointer for `ActiveDiskQueue`'s `const_cast`
  (cosmetic); dropping `disk_queue_ring_depth` (the refused-fallback cell
  needs it). Not changed: the seam's "written once" for `done` - B-ring
  writes `true` twice after a refused submission, harmless; restated at S5.
- **Not done**: whether io-wq workers serve B-ring's buffered reads (S1's
  deferral) - left to S4, which reads the server's threads under load.
  H3 and H4 are S4's.
- **H6** for the suite: 5936/5936 (S2's 5927 and the nine new cells, each
  passed, none skipped) under `mlock build`, `-j4`, 287 s, Debug; no wait for
  the lock. `ckdbs-sim` not re-run: S3 changes no path the simulator takes
  (it holds B-sim, and phase 5's hook is unset there).
- **R8**: every reactor's iteration now tests an unset `std::function` at
  phase 5; unmeasured, S4's H4 cell reads it.
- **Time**: building and suites about 20 minutes, of which a suite run voided
  by the review's edits about 8; within the 25-minute stage budget once the
  voided run's build, which the second run reused, is counted once.
- Overhead not measured; measured at the milestone's close.

### IO-AA-001-S4 - H3 and H4 measured (landed 2026-12-04 (KST))

[refuted] H3 is refuted. [verified] H4 stands, narrow. The work was done on
`wf-io-aa-001` at `765451c59` (`v3.6.5-47-g765451c59`) against the opening
commit `4377c407e`, runner run 1796347487162, auto gate. The method mark is
§5's "S4's method", together with its departure.

The rig is DE's close rig (`tools/de_premise.py`, extended: `--conf`,
`--ash`, the cell `i4`, the server's CPU by thread and by `schedstat`). The
cells were i, iii, i4 and iii4, in 10 s windows. There were three arms:
- O, the opening commit;
- T, S3's commit with `disk_queue = thread`;
- R, S3's commit with `ring`.

The arms were interleaved and their order reversed every round. The last
run of each grid was taken under ASH. Record:
`bench/v3.6.5/results-io-aa-001-s4-v3.6.5-47-g765451c59.md`; raw:
`bench/v3.6.5/archive/io-aa-001-s4/`.

- **H3 refuted**:
  - B-ring moves the read onto the asking core. Core 0's own CPU (`schedstat`)
    in cell iii is 382.7 to 397.8 ms over 10 s under R, against 340.9 and
    343.2 ms under O. That is 8.0 to 11.5 µs more per miss, outside O's
    2.3 ms spread.
  - R against T reads +0.4 to +13.4 µs per miss, inside T's own spread.
  - The whole process costs the same or less under R: 383.0 to 398.1 ms,
    against T's 398.1 to 454.4 ms.
  - Rounds 2 and 3 are `DEV-ASIS`.
- **What B-ring buys is the park.** `io.page_read` is 76.2 to 92.7 µs per
  miss under R, against 127.1 to 154.7 µs under T and 125.2 to 152.8 µs
  under O, in rounds 0 and 1 (`DEV-GATED`). That is 34 % to 44 % less than T.
  - The cold p99 is 472.8 to 502.6 µs under R against 571.3 to 601.8 µs
    under T at `cores = 1`.
  - At `cores = 4` it is 664.2 to 692.8 µs against 843.3 to 859.5 µs.
  - The never-miss sessions do not separate the arms at this window.
- **H4 stands, narrow**:
  - R at rest reads inside O's floor at cores 1 and 4 in rounds 0 and 1
    (ticks), and in rounds 3 to 5 at core 0 (432.8 to 437.6 ms, against O's
    412.3 to 471.2 ms).
  - Round 2 read R 23 % above O, and the re-run in round 2's order did not
    repeat it.
- **Carried to S5, not a pass: B-thread at S3's commit, at rest, above the
  opening commit.**
  - T's core 0 in resident cell i reads 528.4, 542.1 and 524.7 ms against
    O's 449.1, 471.2 and 412.3 (rounds 2, 4 and 5; +15 % to +27 %). Its
    hot p50 is 437.5 to 482.3 µs against O's 277.5 to 371.9.
  - It reads level with O in round 3, and under O in rounds 0 and 1
    (`DEV-GATED`, ticks).
  - R is the same binary and reads inside O's spread.
  - The cause is unverified. S5's close A/B prices T against O at
    `cores = 1`, resident, on `schedstat`, and a confirmed regression gates
    the close.
- **R9**: one `io.page_read` per read, which device bytes per counted read
  check independently (7,898 to 8,450 B in every cold cell);
  `disk_queue_full` 0. **S1's deferral**: no `iou-wrk-*` thread exists in
  any R server at a window's end. That is a census, not a trace.
- **Cut** for the 25-minute budget:
  - DX's pool-pressure cell, which prices a full pool waiting on its
    writeback, a path no backend changes;
  - cells ii, iv, v and vscan;
  - 20 s windows (10 s run instead).

  No `cores = 4` nanosecond reading was taken.
- **Review** (`critics-developer`):
  - **No driver bug.** Main thread = core 0's reactor confirmed
    (`src/server/expeditor.cpp:2731-2750`). The empty ASH ring is handled.
  - **Results file corrected by the review:**
    - four ranges (Finding 1's park ranges pooled a `DEV-ASIS` figure and
      O's minimum as T's);
    - H3 rested on R-against-T, which is inside T's spread; it now rests on
      R against O;
    - R9's evidence was circular, and device bytes per read replaced it;
    - §5's round-3 ASH shape; the stamp's times and thread counts;
    - "writes nothing" (32 to 36 KiB a window);
    - round 2's "something was writing" withdrawn, as unsupported.
  - **Applied:** the method's departure recorded in §5.
  - **Rejected:**
    - three driver changes - the CPU total from `/proc/<pid>/stat` so that a
      thread that exits keeps its time, an upper bound on the ASH window,
      and one dict per kind in `thread_cpu`. They would change the tool
      after it measured, and no figure here moves: R's threads other than
      core 0 read about 0.3 ms. They are for S5's runs to take.
    - `run3.sh`'s stale gate line, which section 6 states.
- **Suite**: not re-run, because no build input changed. S4 changes
  `tools/de_premise.py` (no test or target runs it), a results file, its
  archive and this order. The suite read 5936/5936 at `765451c59`.
- **Time**: about 39 min wall-clock from 01:24 UTC, of which 15 min 59 s
  was spent waiting for the measure lock behind another session's
  measurement (10 % counted). That puts about 25 min against the 25-minute
  budget, builds included (1 min 21 s).
- Overhead not measured; measured at the milestone's close.

### IO-AA-001-S5 - the close (landed 2026-12-04 (KST))

[verified] The close, no overhead read. On `wf-io-aa-001` from `8b97db594`,
runner run 1796349889751 (auto gate); the close's method marked in §5.
Record: `bench/v3.6.5/results-io-aa-001-close-v3.6.5-48-g8b97db594.md`;
raw: `bench/v3.6.5/archive/io-aa-001-close/`.

- **Overhead A/B** (`DEV-TMPFS`, GE's cell, scenario 5, 4 cores, the
  opening commit `4377c407e` against the closing build inputs, B-thread the
  default, ten cells interleaved O C O C C O then C O O C): server CPU an
  operation 345 to 350 µs at the opening against 345 to 352 at the close;
  8,911 to 9,110 tps against 8,863 to 9,122. No move. The data file's sync
  read 461 to 470 µs in the first three opening cells and 1.2 to 1.4 ms in
  the closing ones; the turned-order cells read the opening at 1.24 to
  1.26 ms too, and nothing in the diff touches the data file's writes:
  read as device state, unverified.
- **S4's carried reading, B-thread at rest, is not the arm's**: 20 paired
  rounds of cell i at `cores = 1` put T - O at -14.0 ms over 10 s, 95 %
  interval -46.7 to +18.7 ms (-10.7 % to +4.3 % of O's median); S4's +15 to
  +27 % lies outside it. The first six rounds alone (+34.8 ms, -8 % to
  +25 %) were inconclusive; the review said so, and the fourteen more were
  run. **R8 at rest stands for the default backend within 4.3 %; for
  `ring` it is open** (six rounds, -8 % to +28 %).
- **Documents**: `page.md` §12 (the boot key chooses the backend once,
  `SHOW META` names it); `known-gaps.md`'s page-reader entries
  (`kPageReadThreads` stays `[provisional]` with S1's spike cited, R7;
  B-ring's S4 reading; B-thread at rest); `manual/server/server.md`'s
  `disk_queue` row (what `ring` buys and costs); the seam's `done` wording
  (`disk_queue.hpp`: stored only `true`, more than once under B-ring);
  `CLAUDE.md`'s buffer-pool row; `instructions/milestones.md`'s row.
- **Review** (`critics-developer`): Part B's "not reproduced as an arm
  effect" over-read six rounds (interval -8 % to +25 %) - corrected, and
  the fourteen rounds run; "close2 settles it" for the data file's syncs
  narrowed to device state read from the diff and close2, unverified;
  the manual's "about 40 %" and "about 10 µs" corrected to S4's figures
  against `thread` ("about a third", "up to about 13 µs"); the `done`
  comment named one of B-ring's three repeated stores - restated;
  `page.md`'s measured sentence moved out (docs state the contract,
  figures live in `bench/` and `known-gaps.md`). Rejected: none. Not
  changed: `known-gaps.md` keeps S1's figures beside `kPageReadThreads`
  (R7 asks for the constant with the cell that set it).
- **Suite**: 5936/5936 (3 disabled and 2 skipped cells, as at S3) under
  `mlock build`, `-j4`, 283 s, Debug, on the final build inputs (the
  review's `disk_queue.hpp` comment in); a first run, 5936/5936, was voided
  by that edit. No wait for the build lock.
- **Time**: measurement about 24 min (rest 5 min, A/B 9 min, rest re-run
  10 min, of which 58 s waiting for the lock, 6 s counted), suites about
  13 min (two runs; the first voided by the review's header edit); within
  the 80-minute close budget.
- **Open for the operator** (no mark; the first item marked (b) on
  2026-12-04, `raft-marks-2026-12-04.md` §10, `ring` the default where the
  probe creates it, not yet built): whether B-ring becomes the default
  (S4: a park 31 to 44 % shorter, up to about 13 µs more CPU a miss on the
  asking core, and the queue refused in a container's default policy, H1);
  the group tags for {S0, S1} and {S2, S3}, refused under this runner and
  not made.
