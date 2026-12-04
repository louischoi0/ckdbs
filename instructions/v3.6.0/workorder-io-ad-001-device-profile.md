# Work order IO-AD-001 - a device profile: what the volume's devices report and what a bounded probe reads of them, in one place, for every mode another order builds - and trusted for nothing a wrong report would turn into a wrong page

Status: **WRITTEN 2026-12-04 (UTC), not opened** (`raft-marks-2026-12-04.md`
§3), on the operator's words, each given in Korean and rendered here: *"A
database engine optimised to the form of its device, that behaves like a
kernel - how is that as a concept?"*; to CLA's answer (the engine already
holds its own scheduler and pool; the four direct-I/O orders each carry a
probe of their own; start from one profile read at mount and a few proved
modes), *"Write the device profiling milestone for now."*; then, on CLA's
list of what the profile detects and what else is worth exploring, *"Add
the recommended ones to the milestone as you recommended, and write the
widening option as a separate milestone."* Written by CLA in a claude.ai
session on a clone of `origin/dev` at `72b0610f` (`v3.6.7`), documents
only. **Nothing was built, run or measured.**

A first draft was written on 2026-12-03 from `14213060` in another session
and never reached `dev` (its push was refused); this file replaces it and
adds the operator's second word: the device's NUMA node, queues and IRQs
(§2, H8), the sync latency against bytes written (H9), the queue-depth
curve (H10) and the virtualised or layered stack (H11). The CPU and memory
side - the "widening option" - is `workorder-host-aa-001-host-profile.md`.

Named under `docs/rules/rule-document-ids.md`; category `IO`, new letters.
It follows no order. Inside this file `S0`, `R1`, `Q1`, `H1` are this
order's.

**Exploratory first.** A census (S0) and a standalone probe (S1) come
before any engine code, and the profile is built only past S1's bar (Q6).
Its reported facts are read through TOOL-AA-001's library (R2).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `72b0610f`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified; `[quiet-wrong]` where a
wrong choice turns a correct answer into a wrong one with no error.

Related: `workorder-tool-aa-001-inspect-tools.md` (the reader and the
tool); `workorder-host-aa-001-host-profile.md` (CPU and memory; R11);
`workorder-wal-aa-001-log-written-direct.md` (H1, Q3, Q4, Q7);
`workorder-io-aa-001-completion-queue.md` (Q3, R4) and
`io-aa-001-s0-census.md`; `workorder-io-ab-001-data-file-direct.md` (Q1,
R3, S0); `workorder-io-ac-001-page-written-whole.md` (H1, H5, Q2);
`workorder-wal-ab-002-pool-read-on-a-fixed-device.md` §2 and
`workorder-wal-ab-003-dev-fixed-levels.md` §0 (the methods; the rig);
`workorder-gg-commit-delay.md` (branch `gg-commit-delay`, not on `dev`);
`CLAUDE.md` (the ukjin host's NVMe; a measurement names its method);
`docs/rules/rules.md` §4; `docs/spec/sys-views.md`.

## 0. What IO-AD-001 is

`[source-read]` The engine learns about its device one refusal at a time,
each in the file that met it: the data file's no-wait read falls back
once the kernel or the file system has refused `RWF_NOWAIT`
(`include/kds/storage/file_page_device.hpp`,
`src/storage/file_page_device.cpp`); the log's and the data file's
reservation each test for a file system that refuses it
(`src/wal/file_log_device.cpp`, `src/storage/file_page_device.cpp`).
Nothing reads what the device *is*, and no view reports it.

Four orders written on 2026-12-03 each add a reading of their own:

| order | what it reads of the device | where | state at `72b0610f` |
|---|---|---|---|
| WAL-AA-001 | whether the stack takes a write-through write with no cache flush (`queue/fua`), the block sizes, whether direct I/O is refused | H1, Q3, Q4, Q7 | written |
| IO-AA-001 | whether a kernel queue can be made, and what it reports | Q3, R4 | **open; S0 to S3 landed** - `io_uring` set up on the host (Fedora 45, kernel `7.3.6`), refused by seccomp under podman's and Docker's default profiles (`io-aa-001-s0-census.md` §2); S3 (`97403285`) probes `IORING_OP_READ` at start, boot key `disk_queue = thread \| ring`, a refused ring falling to the thread backend at `info`, the backend named in `sys.meta` - a device-side probe of its own, which S4 here re-points |
| IO-AB-001 | the direct-I/O alignment, whether the file system refuses the mode | S0, Q1, R3 | written |
| IO-AC-001 | whether an atomic write unit covers a page | H1, H5, Q2 | written |

Built as written, that is four probes in four files, four fall-backs and
four places an operator looks.

`[measured]` And what a device reports is not all it is: the ukjin host's
NVMe reads 81,480 syncs in 6 s rested and 55 to 66 % of that after 3 to 5
cells of about 6 GB run back to back, its write time going from 76 µs to
5.2 to 6.3 ms, and returns in 67 s of idle (`CLAUDE.md`). No attribute it
reports says so. In GE's reading, 83 to 90 % of commit waiting was spent
behind syncs of 8.2 ms or more, 1.9 to 2.9 % of all syncs: what matters is
the rare long sync, which a mean does not show.

`[design]` Two kinds of fact, kept apart from the first line:

- **reported** - what the kernel says of the file, the file system and
  every device under it;
- **read** - what a bounded probe measures.

And two kinds of use:

- **a choice that costs time if wrong** (a queue's depth, a backend, how
  many requests are in flight, which CPU takes a completion);
- **a choice that costs a page if wrong** (a flush not asked for, an image
  not logged) `[quiet-wrong]`.

**What IO-AD-001 is for, in one line**: one profile of the volume's
devices, read once at mount behind one seam, reported in a `sys` view with
the reason for every mode in force, from which the other orders' modes
read their facts - and from which no choice of the second kind is ever
taken on a report alone (R1).

**What it is not**: an optimiser. It chooses no mode, builds none, tunes
nothing while the server runs, and adds no kernel interface the engine
does not already use from userspace.

## 1. The tree as read `[source-read]`, at `72b0610f`

- The two fall-backs of §0, each private to its device class.
- `O_DIRECT` is built nowhere (`include/kds/sched/io_backend.hpp`,
  `include/kds/storage/file_page_device.hpp`).
- The reactor's backend is `epoll` (`src/sched/epoll_io_backend.cpp:88`);
  IO-AA-001 is open on a completion queue behind the same seam.
- The engine asks the hardware one thing at start,
  `std::thread::hardware_concurrency()` (`src/server/expeditor.cpp:863`),
  and pins reactors to `reactor_cpus` or to CPU k by default
  (`include/kds/server/expeditor.hpp:567-577`,
  `src/server/expeditor.cpp:1696-1711`). Nothing places a reactor, the
  WAL writer or a completion by where the device's interrupts land.
- The simulator replaces devices, not system calls (`rules.md` §4): a
  profile must be a thing a simulated device supplies.
- `sys.volume_census` and `sys.checkpoints` are the nearest views
  (`docs/spec/sys-views.md` §6.4, §6.4a); none names a device.
- `[measured]` The `DEV-FIXED` rig (`null_blk` with XFS, levels `L0`,
  `L100`, `L1000`) is installed on the host and was run by WAL-AB-003
  (its §0).
- `[assumed]`, not read in this session: what `statx` returns for direct
  I/O alignment and an atomic write unit at the host's kernel; what
  `/sys/block/<dev>/` holds through the host's volume manager; whether an
  unprivileged server can read all of it. TOOL-AA-001's S0 reads each.

## 2. The candidates `[design]`

**P-report.** The reported facts, per file (`wal_dir`, the data file),
read by TOOL-AA-001's `ReadDeviceFacts` at mount, once:

- the file system; the chain of devices under it; per layer `fua`,
  `write_cache`, the block sizes, `minimum_io_size`, `optimal_io_size`,
  `rotational`, `nr_requests`; direct-I/O alignment; the atomic write
  unit, if any;
- **added 2026-12-04 (§0's second word):**
  - **where the device sits** - its NUMA node; its hardware queues and the
    CPUs each serves (`mq/*/cpu_list`); its completion interrupts and their
    affinity (H8);
  - **what kind of stack it is** - the driver (`virtio_blk`, `nvme`, a
    device-mapper target such as `dm-crypt` or LVM's linear), whether the
    process runs under a hypervisor or a container, and, for each fact a
    layer may misstate, a `trust` column: `reported` on a bare device,
    `reported-through-layer` where a virtual or mapped layer stands between
    the file system and the drive (H11). The column lowers trust; it never
    raises it (R1).

**P-probe.** The read facts, bounded in time and in bytes written, run by
a tool under `tools/` (Q2):

- a lone syncer's latency, as a distribution and not a mean (GF's
  `s1_probe.sh` is the form); an 8 KiB read's; a write-through write's
  time and whether the device counted a flush for it;
- **added 2026-12-04:**
  - **sync latency against bytes written** - sustained sequential writes
    with a sync each fixed step, the latency recorded against the
    cumulative bytes: the bytes to the knee, the latency past it, the idle
    time to return (H9). This is the drift `CLAUDE.md` records, read on
    purpose instead of met in a cell. It writes gigabytes, so its bound is
    Q9's;
  - **the queue-depth curve** - reads and writes at depths 1, 2, 4, 8, 16
    and 32, each depth's throughput and its p50, p99 and p99.9 latency
    (H10).

**P-watch.** The device's state while the server runs, from counters the
engine already keeps (a flush's time, a write's), with no probe: whether
the drift can be seen from inside. Priced in S1, built by a follow-up if
at all (Q5).

**The seam.** One value, the profile, produced by the device class
(`FilePageDevice`, `FileLogDevice`, the simulator's) through TOOL-AA-001's
library and read by whoever chooses a mode.

**What each fact would feed** (no mode is chosen here, R4):

| fact | the choice it informs | whose | kind |
|---|---|---|---|
| `fua`, `write_cache` | the log written through or synced | WAL-AA-001 | page |
| block sizes, DIO alignment | buffer alignment, head block rewrite, `O_DIRECT` | WAL-AA-001, IO-AB-001 | time / error |
| atomic write unit | whether a page image could be spared | IO-AC-001 | page |
| `io_uring` set-up | backend | IO-AA-001 | time |
| QD curve, `nr_requests` | requests in flight per core | IO-AA-001 | time |
| NUMA node, queue CPUs, IRQ affinity | which core submits, where the WAL writer runs, where a completion is reaped | IO-AA-001, HOST-AA-001 | time |
| sync latency distribution | 1-core direct sync against the writer thread (today 5 ms) | follow-up | time |
| bytes to the knee, return time | segment reuse (WAL-AB), checkpoint cadence (WAL-AD-001), a conditional commit delay (GG) | those orders | time |
| `trust` | lowers every page-kind fact to "not met" | all | page |

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | Every reported fact of §2 can be read by the server as it runs today - no root, no new capability - through the host's volume manager down to the drive | TOOL-AA-001's S0 finds one that needs privilege, or a layer that hides the device under it; that fact is then the operator's to state (Q3) or is left out |
| H2 `[quiet-wrong]` | **A report and the behaviour can differ**, and a probe can tell: on at least one stack S1 reads, a reported property is contradicted or left undecided by what the device then does | every stack S1 reads behaves as it reports; R1 stands all the same |
| H3 | P-probe is a reading: on a rested device, repeated runs agree within a width S1 states, in a time short enough for where Q2 puts it | the width is as large as the difference between two stacks, or the time is not |
| H4 | The profile separates stacks that would run under different modes: at least two of S1's stacks differ in a fact one of the four orders' choices reads | all read alike; the profile is then a report for the operator and no order's input, and Q6 closes the order after S1 |
| H5 | Reading the profile costs a mount nothing outside the floor, and a running server nothing at all | S3 reads the mount or any cell above A |
| H6 | The drift is visible in the engine's own counters, without a probe, early enough to be worth a line in a view | S1's replay of WAL-AB-001's archives shows no counter that moves before the rate does |
| H7 | Each of the four orders' device readings is expressible as a read of the profile | S0's table finds one that is not; it is named and stays with its order |
| H8 | **Where completions land matters**: on the ukjin host, the NVMe's queue-to-CPU map and IRQ affinity are readable unprivileged, and a sync's or a read's latency differs by more than S1's width between a submitter on the CPU that takes the interrupt (or its node) and one that does not | the map is unreadable, or the latencies agree within the width - the fact is then reported and feeds nothing |
| H9 | **The knee is a property of the device**: bytes to the knee and the return time repeat within a width on a rested drive, and the knee's position agrees with `CLAUDE.md`'s back-to-back cells (6 GB a cell) | the knee moves run to run more than its own size, or no knee appears within Q9's bound |
| H10 | **The QD curve has a knee inside IO-AA-001's range**: throughput stops rising, or p99 rises past a stated factor, at a depth S1 can name - a measured bound for requests in flight | the curve is flat or monotone to 32; IO-AA-001 then needs no such constant from here |
| H11 `[quiet-wrong]` | **A layered or virtual stack is recognisable from what it reports**: on a VM or through `dm-crypt`, the driver or chain says so, and S1 finds at least one page-kind fact (`fua`, `write_cache`, atomic unit) the layer reports differently from the drive beneath, or cannot pass down | no stack S1 reads is layered; `trust` is built all the same, its rows stated as untested |

## 4. Rules

- **R1. A report is not a guarantee** `[quiet-wrong]`. No choice that
  costs a page if wrong - a flush not issued, an image not logged, a sync
  skipped - is taken because a device, a file system or this profile says
  it may be. Such a choice is its own order's, on its own proof, the
  operator's own mark, and a test under the power-loss cells; the profile
  can only say that its conditions are *not* met.
- **R2. One reader.** A device's reported properties are read through
  TOOL-AA-001's library, from the device class, and nowhere else.
- **R3. Read at mount, fixed for the run.** A mode chosen from the
  profile is chosen once, said at `info` with its reason, shown in the
  view, and never changed while the server runs (IO-AA-001's R4, kept).
- **R4. Few modes, each another order's.** The profile adds no mode; the
  count of modes a volume can run under is stated at this order's close.
- **R5. Determinism** (`rules.md` §4). The simulator's devices supply a
  profile its seed can choose; no engine path depends on a profile the
  simulator cannot produce.
- **R6. Nothing on the volume.** The profile is memory only.
- **R7. Userspace, unprivileged.** No kernel module, no call that needs
  root. A fact that needs root is the operator's (Q3).
- **R8. A probe writes only what it made**: a file of its own in the
  directory it probes, bounded, removed; never a byte of the log or the
  data file. The knee probe's bound is Q9's.
- **R9. A probe's figure names its method** (`CLAUDE.md`), and the knee
  probe states the device's state before it (rested, and how long).
- **R10. No constant without its measurement, and no second name.**
- **R11. The CPU side is HOST-AA-001's.** This order reads the device's
  node, queues and IRQs; which CPUs exist, their siblings, types and
  nodes are HOST-AA-001's facts. A placement choice that needs both reads
  both profiles; neither reads the other's sources.

## 5. Items for the operator (IO-AD-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1 - a census and a standalone probe, no engine code - then a stop | (b) whole, past Q6 | |
| Q1 | Its order among the four. | S0 here stands in for the device part of WAL-AA-001's, IO-AB-001's and IO-AC-001's S0; IO-AA-001's S0, landed, is taken as read; the profile's build (S2) lands before any of their builds reads a device | (b) each order keeps its own census | |
| Q2 | Where P-probe runs. | a tool under `tools/`, run by the operator, its output a file the server can be pointed at; mount runs P-report only | (b) at mount, inside a time S1 states | |
| Q3 | A fact the server cannot read (H1). | left out, and said so in the view; no setting | (b) a boot key by which the operator states it, which R1 treats as a report | |
| Q4 | The stacks S1 reads. | the ukjin host's NVMe (`DEV-GATED` before each run); `DEV-FIXED` at `L0`, `L100`, `L1000`; `DEV-TMPFS`; one virtual stack the operator names (a VM's disk); and, if the operator allows one on a scratch device, a `dm-crypt` layer | (b) the host only | |
| Q5 | P-watch. | priced in S1 (H6), built by `IO-AD-002` if the operator asks | (b) built here | |
| Q6 | The bar for the build (S2). | built if H4 stands and H7 leaves at most one reading outside the profile; otherwise the order closes after S1 with the census and the probe | (b) built whatever S1 shows | |
| Q7 | The view. | `sys.devices`: one row a device of each file's chain, the reported facts with their `trust`, and for each mode in force its name and reason | (b) fields added to an existing view | |
| Q8 | The concept the operator named. | recorded as a note under `docs/conceptnotes/` at this order's close, with what S0 and S1 read; this order licenses none of it | (b) no note | |
| Q9 | The knee probe's bound (H9). | at most 3 runs of at most 24 GB each on the ukjin NVMe in S1, run by the operator's tool, never at mount; the drive's wear stated from its SMART counter before and after where readable | (b) not run; H9 read from `CLAUDE.md`'s cells only | |
| Q10 | The QD curve's place (H10). | in S1 here, its knee handed to IO-AA-001 as a measured figure | (b) in IO-AA-001's own S1 | |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census, no engine code. Every line of the tree that reads, assumes or falls back on a property of a device or a file system. Every device reading in the four orders, as a table: the fact, reported or read, time or page, who would choose from it. On the host, through TOOL-AA-001's tool: the facts of §2's P-report for `wal_dir` and the data file, layer by layer, as the server's user, including the queue map and IRQ affinity. H1, H7 answered; H8's readability answered | `instructions/v3.6.0/io-ad-001-s0-census.md` |
| **S1** | the probe, standalone: P-probe on Q4's stacks, each run repeated; a write-through write's flush count beside what the stack reports; the knee probe under Q9; the QD curve; the submitter-placement cells of H8; WAL-AB-001's archived samples replayed for H6. H2, H3, H4, H6, H8, H9, H10, H11 answered; a stop for Q6 | `bench/<version>/results-io-ad-001-s1-<describe>.md`; the probe under `tools/` |
| **S2** | the profile behind the seam: P-report in `FilePageDevice` and `FileLogDevice` through TOOL-AA-001's library, the simulator's profile (R5), `sys.devices` with `trust`, the `info` line; the two fall-backs of §1 reported through it with **no behaviour changed**; the suite and the sim corpus | code; `sys-views.md`; `page.md` §9; `wal.md` §2 |
| **S3** | the mount and the floor: opening commit against closing, `cores` 1 and 4, under the method the operator names. H5 answered | `bench/<version>/results-io-ad-001-s3-<describe>.md` |
| **S4** | the close: the four orders' probe items re-pointed at the profile (documents); H9's and H10's figures handed to WAL-AB, WAL-AD-001, GG and IO-AA-001 as measured inputs; the count of modes (R4); Q8's note; the manual's page | specs, the orders, `docs/conceptnotes/`, `manual/server/` |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1},
{S2, S3}, the close.

## 7. What IO-AD-001 does not do

- Choose, build or default any mode: direct I/O, a kernel queue, an
  atomic write, a body pool, a commit delay, a placement.
- Drop a flush, a sync or an image on any device (R1).
- Tune while the server runs, or change a mode after mount.
- Keep a table of drive models, or behave differently for a name.
- Bypass the kernel's block layer or file system; change an IRQ's
  affinity (that is root's, R7).
- Read the CPU side (R11).

## 8. What must be met first, and what waits for it

- TOOL-AA-001's S1 comes before this order's S0 by its Q5 (a); without
  it, S0 reads by hand and S2 waits for the library.
- S1's `DEV-FIXED` stack no longer waits: the rig is installed
  (WAL-AB-003 §0).
- By Q1 (a), the builds of WAL-AA-001 (S3), IO-AB-001 (S4) and IO-AC-001
  (S2) read the profile and so follow this order's S2; IO-AA-001, open
  and built to S3 (its ring probed at start, `disk_queue`), is not held -
  its probe is re-pointed at the profile once S2 lands.
- H8's placement cells and HOST-AA-001's H-probe share the host's CPUs;
  they are run in separate cells.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04

Written from `72b0610f`, rebased onto `97403285` (IO-AA-001-S3 landed;
§0's row and §8 updated), documents only, replacing the unpushed draft of
2026-12-03 (from `14213060`). §1's `path:line` were read at `72b0610f`;
the kernel's and the host's interfaces are `[assumed]`. Not opened.
