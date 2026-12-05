# Work order TOOL-AA-001 - `kds-inspect`: a read-only tool set that shows what the host and the volume's devices report, behind one interface that IO-AD-001's and HOST-AA-001's profiles are later built on

Status: **CLOSED 2026-12-04 in workflow mode** at S2 (runner run
1796401375508, auto gate on). Opened by runner run 1796385736234 on
worktree `wf-tool-aa-001` from `1ae3c4bb7`. Q0 is (a) by the operator's run
word, and Q1 to Q5 are CLA's proposals adopted under auto gate (§5a). S2 ran
the tool on the session's host only: none of Q4's three hosts was reachable
(§9 S2). The close A/B was cut, because no server input changed. Stages
landed: see §9.

Written 2026-12-04 (UTC) (`raft-marks-2026-12-04.md`
§3), on the operator's word, given in Korean and rendered here: *"So write
a small milestone too for a set of look-up tools that only check all these
values - for a developer, a tuner or a DBA - made an interface, as a
function the later milestones link to."* Written by CLA in a claude.ai
session on a clone of `origin/dev` at `72b0610f` (`v3.6.7`), documents
only. **Nothing was built, run or measured.**

Named under `docs/rules/rule-document-ids.md`; category `TOOL`, new with
this order (its §4 row is added by the same commit). It follows no order.
Inside this file `S0`, `R1`, `Q1` are this order's.

**Small, and first of three.** IO-AD-001 (the device profile) and
HOST-AA-001 (the host profile), written the same day, each read a list of
facts; this order builds the reading and a tool that prints it, and
nothing else. It chooses nothing, changes no engine behaviour and writes
nothing anywhere.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree
at `72b0610f`; `[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `workorder-io-ad-001-device-profile.md` (§2's P-report, the facts
of storage); `workorder-host-aa-001-host-profile.md` (§2's H-report, the
facts of CPU and memory); `docs/rules/rules.md` §4 (the platform layer is
the only place that asks the hardware); `instructions/v3.6.0/io-aa-001-s0-census.md`
§2 (the kernel queue, already read).

## 0. Why `[operator]` `[design]`

- `[operator]` The values the two profiles read should first be visible
  to a person - a developer, a tuner, a DBA - as they are, before the
  engine uses any of them; and the reading should be an interface the
  later milestones call, not a script they throw away.
- `[source-read]` Today a person who wants them reads `/sys` and
  `/proc` by hand. The engine itself asks the hardware one thing at
  start, `std::thread::hardware_concurrency()`
  (`src/server/expeditor.cpp:863`), and learns the rest by refusal
  (`RWF_NOWAIT`, `fallocate`; IO-AD-001 §0).
- `[design]` If each profile writes its own reader, the CPU and storage
  halves read `/sys` in two places with two error conventions, and the
  tool a DBA runs and the view the server shows can disagree. One
  library, one fact type, two callers: the tool now, the server later.

## 1. The interface `[design]`

**`kds::platform::inspect`**, in the platform layer (`rules.md` §4), no
engine dependency.

- **A fact** is one record: `name` (dotted, stable, e.g.
  `device.queue.fua`, `host.cpu.smt_siblings`), `value` (typed: bool,
  integer with unit, string, CPU list), `source` (the path or the call it
  came from), `layer` (which device of a chain, or `host`), and `status`:
  `read` | `refused` (with errno) | `absent` (the kernel has no such
  file) | `not_applicable`. A fact the tool could not read is printed
  with its status, never left out and never defaulted.
- **Two readers**: `ReadDeviceFacts(path)` - the file system and every
  device under `path`, layer by layer; `ReadHostFacts()` - the CPUs this
  process may run on, their topology, the memory limits.
- **One source seam** `FactSource`: every file read and system call the
  readers make goes through it. The production source reads the host;
  a test source reads a directory tree laid out like `/sys` and `/proc`
  and answers calls from a table, so every reader is tested on fixtures
  of hosts the suite does not run on (a hybrid CPU, an LVM chain, a
  container's cpuset) - and the simulator's devices (`rules.md` §4) can
  supply facts its seed chooses.
- **The fact list is a table in one header**: name, unit, source, which
  reader. IO-AD-001 and HOST-AA-001 add rows; nothing else adds names.

What it does not have: a probe (anything that writes, times or loads the
machine), a judgement ("good", "slow", "recommended"), a cache, or a
setting.

## 2. The tool set `[design]`

One binary, `tools/kds-inspect`, built with the tree:

| command | prints | for |
|---|---|---|
| `kds-inspect host` | `ReadHostFacts()` | which CPUs, siblings, core types, caches, NUMA nodes, cgroup limits, page sizes, memlock |
| `kds-inspect device <path>` | `ReadDeviceFacts(path)` | the file system and device chain under a directory or file |
| `kds-inspect config <kds.conf>` | the two above for the paths and CPUs a server config names (`data_file`, `wal_dir`, `cores`, `reactor_cpus`), read-only, each config value beside the facts it touches | a DBA checking a config before a start |
| `kds-inspect diff <a.json> <b.json>` | the facts that differ between two saved runs | before and after a host change; two hosts |

Every command takes `--format=text|json`. JSON is the interface's record
as written, one schema version field; text is for a person. Exit status:
0 when every fact was read or is `absent`/`not_applicable`; 2 when any
was `refused`, so a script can tell "nothing to read" from "not allowed to
read".

## 3. The facts at the first landing `[design]`, `[assumed]` until S0

Only facts that are **reported** - read from the kernel, no probe. The
lists are the starting rows of the table; S0 confirms each path on the
host, as the server's user, before it is a row.

- **Device** (IO-AD-001 §2's P-report): file system type and mount
  options; the device chain (`/sys/block/*/slaves`, `dm/name`); per layer
  `queue/fua`, `queue/write_cache`, `logical_block_size`,
  `physical_block_size`, `minimum_io_size`, `optimal_io_size`,
  `rotational`, `nr_requests`, `discard_granularity`, `zoned`; direct-I/O
  alignment and atomic write unit from `statx`; the device's NUMA node;
  its hardware queues and each queue's CPU list (`mq/*/cpu_list`); the
  IRQs of its completion vectors and their affinity; driver and model
  strings (`virtio_blk`, `nvme`, vendor) as reported, no table of models.
- **Kernel interfaces**: whether an `io_uring` can be set up
  (`io_uring_disabled`, and a setup tried and closed at once - the probe
  of `io-aa-001-s0-census.md` §2, reading only), kernel release.
- **Host** (HOST-AA-001 §2's H-report): the CPUs this process may run on
  (affinity mask, cgroup `cpuset.cpus.effective`) against the CPUs
  online; SMT siblings; core type on a hybrid CPU; cache levels, sizes,
  line size and which CPUs share each; NUMA nodes and their CPUs and
  memory; cgroup `cpu.max` and `memory.max`; page size, transparent
  huge page mode, free huge pages; `RLIMIT_MEMLOCK`; whether the process
  runs under a container or a hypervisor, as reported.

The `io_uring` setup is the one call that is more than a read; it makes
a ring and closes it, writes nothing, and is listed so (Q3).

## 4. Rules

- **R1. Read-only.** No byte written to any file or device; no setting
  changed; no call that needs root (`rules.md` §4's platform layer, R7 of
  IO-AD-001).
- **R2. One reader.** After this order, nothing else in the tree reads
  `/sys`, `/proc` or `statx` for a property of the host or a device;
  the two profiles call this library.
- **R3. Every fact names its source and its status.** A value is never
  printed without where it came from; a fact not read is printed as not
  read.
- **R4. No judgement.** The tool reports; whether a value is good for
  the engine is the profiles' business and the operator's.
- **R5. Stable names and schema.** A fact's name and the JSON schema are
  an interface: renaming one is a schema version change, said in the
  results file of the order that does it.
- **R6. Deterministic tests.** Every reader runs in the suite on fixture
  trees through `FactSource`; nothing in the suite depends on the host's
  `/sys`.
- **R7. Nothing in the server yet.** The server does not link the
  readers in this order; `sys.devices` and `sys.host` are IO-AD-001's and
  HOST-AA-001's S2.

## 5. Items for the operator (TOOL-AA-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened? | yes, whole: S0 to S2, small | (b) after IO-AD-001's and HOST-AA-001's S0 | **(a)** `[operator]`, runner run 1796385736234 (§5a) |
| Q1 | The category. | `TOOL` - what an operator runs beside the server | (b) under `IO` as `IO-AE-001`, the host half then read across categories | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736234) (§5a) |
| Q2 | Where the library lives. | `src/platform/inspect/`, a new directory of the platform layer | (b) inside `src/base/` | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736234) (§5a) |
| Q3 | The `io_uring` setup (§3). | kept, listed as the one non-read call, off with `--no-setup` | (b) left to IO-AA-001's probe | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736234) (§5a) |
| Q4 | The hosts S2 runs it on. | the ukjin host; a container under podman's default profile; one VM the operator names | (b) the host only | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736234) (§5a) |
| Q5 | The order of the three. | this first; IO-AD-001's and HOST-AA-001's S0 read through its tool, their S2 build on its library | (b) the profiles first, this after | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796385736234) (§5a) |

## 5a. Marks

- **Q0 - (a), opened whole.** `[operator]` The runner run 1796385736234
  asks for the whole milestone, every stage in the order's written order.
- **Q1 - `TOOL`.** CLA's proposal, adopted under auto gate (runner run 1796385736234).
- **Q2 - `src/platform/inspect/`.** CLA's proposal, adopted under auto gate (runner run 1796385736234). S0 found no `src/platform/`
  directory in the tree (`tool-aa-001-s0-census.md` §0.9): the platform
  layer is a role today, and this order makes it a directory for the
  first time.
- **Q3 - the `io_uring` setup kept, off with `--no-setup`.** CLA's proposal, adopted under auto gate (runner run 1796385736234).
- **Q4 - the ukjin host, a container under podman's default profile, one
  VM.** CLA's proposal, adopted under auto gate (runner run 1796385736234). **Contradiction reported** `[measured]`: this run's session
  host is an aarch64 Android device under PRoot, not the ukjin x86-64
  host (census §0.1). S2 runs the tool on whichever of Q4's hosts the
  session reaches, plus this one, and names each host it did not reach.
  It does not substitute one host for another.
- **Q5 - (a), this order first.** CLA's proposal, adopted under auto gate (runner run 1796385736234).
- **S1's suite read as a composite on the session's host.** The suite
  ran on one build, S1's tree plus the uncommitted Android shim. It reads
  green as the union of a first run, a re-run of its failed cells with
  `TMPDIR` set, and `-j1` for the three fault-net timing cells (§9 S1).
  CLA's proposal, adopted under auto gate (runner run 1796398094684).
- **R2's reach is the C++ code.** S2's review found three Python measurement
  scripts in `tools/` reading CPU topology, `cpufreq` and `/proc/mounts`
  directly. A script cannot link the library, so `rules.md` §4's sentence
  binds the C++ in `src/`, `include/` and `tools/`. A script reads through
  `kds-inspect --format=json` where it can, and the three are not migrated
  by this order. `std::thread::hardware_concurrency()` is outside the rule
  until the server links the library (R7). CLA's proposal, adopted under
  auto gate (runner run 1796401375508).
- **The close overhead A/B is cut.** No source file or compile flag of `kds`
  or `kds_server` changes from `1ae3c4bb7` to the close. A release build of
  two arms on this host does not fit the milestone's budget. The results
  file states "no server input changed" as a source reading, not as a
  measurement. CLA's proposal, adopted under auto gate (runner run
  1796401375508).
- **No `z` tag from `dev`.** CLAUDE.md's Version Management tags `z` at a
  small milestone's close, while `rule-dev-branch.md` rule 6 allows no tag
  on `dev` except a superblock close's `y`. TOOL-AA-001 moves no superblock
  version and closes on `dev`, so it takes no tag. The `z` tag is left to
  the operator's merge into `main`, as `v3.6.10` and `v3.6.11` were. CLA's
  proposal, adopted under auto gate (runner run 1796413998877).

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census of paths: every source of §3 read on the host as the server's user, its value and status; the table of §3 fixed from what exists; fixture trees captured from the host (with nothing that identifies a person or a serial number) | `instructions/v3.6.0/tool-aa-001-s0-census.md`; fixtures under `tests/` |
| **S1** | the library and the tool: the fact type, `FactSource` and its test source, the two readers, `kds-inspect` with its four commands and both formats; unit tests on the fixtures, including a hybrid CPU, an LVM chain and a container's cpuset | code; `manual/server/` page for `kds-inspect` |
| **S2** | the close: the tool run on Q4's hosts, outputs kept; the list of facts the two profiles will add; `rules.md` §4 gains R2's sentence | `bench/<version>/results-tool-aa-001-s2-<describe>.md`; `rules.md` |

## 7. What TOOL-AA-001 does not do

- Probe, time or load anything: no sync, no write, no QD curve, no wake
  latency (IO-AD-001's P-probe, HOST-AA-001's H-probe).
- Choose, propose or default any engine value.
- Add a `sys` view, a server setting or a server code path.
- Keep a table of drive or CPU models.

## 8. What must be met first, and what waits for it

- Nothing blocks it.
- By Q5 (a), IO-AD-001's and HOST-AA-001's S2 build on its S1, and
  their S0 read through its tool.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-04

Written from `72b0610f`, documents only. §0's `path:line` were read at
`72b0610f`; §3's paths and calls were not read on any host and are
`[assumed]` until S0. Not opened.

### Opened 2026-12-04 in workflow mode; S0 landed

- [opened] On worktree `wf-tool-aa-001` from `1ae3c4bb7`
  (`v3.6.10-11-g1ae3c4bb7`). The runner run 1796385736234 has auto gate on.
  Q0 is (a) by the run's word. Q1 to Q5 are CLA's proposals adopted under
  auto gate (§5a). `msync` refused every record (HTTP 403, bypass on); this
  log is the record.
- [measured] S0, the census: 206 readings, one line each, taken on the session's host as
  its user. That host is an aarch64 Android device under PRoot, not the
  order's x86-64 NVMe host (§5a Q4). Per-device `queue/`, `slaves/` and
  `mq/` are refused `EACCES`. `io_uring_setup` is refused `ENOSYS`. The
  CPUs are hybrid: three `CPU part`s against four `cpu_capacity` classes.
  Record: `tool-aa-001-s0-census.md`. Fixture:
  `tests/fixtures/inspect/aarch64-hybrid-proot/` (85 files and a
  manifest), with its capture script `tests/fixtures/inspect/capture.py`.
- [hypothesis] F1: a file under a refused directory reads `ENOENT`, so
  `absent` is reported only when the parent lists; S1's readers keep it
  and its test reads it on the fixture (census §4).
- [verified] §3's rows stand; `host.tracer`, the per-CPU `part`,
  `capacity` and `cluster`, `device.fs.super_options` and the second
  sources are added; pid 1's environment is dropped as a source (census
  §4 F7). §0's `expeditor.cpp:863` is `:874` at `1ae3c4bb7`.
- No engine code changed, and the fixture is not a build input
  (`tests/CMakeLists.txt` globs none of it), so no suite applies. Overhead
  not measured; measured at the milestone's close.
- [verified] S0's `critics-developer` review re-ran the capture and
  matched every row's status. It fixed four defects in `capture.py`:
  - the manifest's dedup dropped three of the four `statx` fields;
  - the fixture lacked the refused ancestor directories, so F1 could not
    be reproduced from it (a `dir ... refused` row is now written for
    each);
  - the device name was taken from the mount source rather than the
    resolved `/sys/dev/block` node, which is wrong on LVM;
  - a `TracerPid` pid survived the scrub.

  It also corrected four census rows that contradicted F1
  (`host.numa.nodes`, the `hugepages` second source,
  `host.dmi.sys_vendor`, `device.numa_node`). It added F6's case of a set
  `STATX_DIOALIGN` bit with zero alignments ("direct I/O not supported").
  The fixture was recaptured at 12:14 UTC: 85 files, 226 manifest lines.
  Not applied: merging `rd`/`ls` and reading one sysfs base instead of
  three. The script is a capture tool, not the S1 library, and reading
  three bases shows the refusal is not one path's.

### S1 2026-12-04: the library and the tool; landed

- [implemented] On `wf-tool-aa-001`, from `88fa03190`: `kds::platform::inspect`
  in `src/platform/inspect/`, the platform layer's first directory (Q2). It
  holds:
  - the fact type (`fact.hpp`): name, layer, source, a status of read,
    refused with errno, absent or not_applicable, and a typed value;
  - the `FactSource` seam with `HostSource` and `FixtureSource`
    (`fact_source.hpp`). The fixture source reads S0's `root/` and
    `manifest.tsv`;
  - the fact table in one header (`fact_table.hpp`, 99 rows);
  - `ReadDeviceFacts(path)` and `ReadHostFacts()`, which keep census F1 to
    F6;
  - text and JSON records (schema 1), and the diff.

  The library includes no engine header. It is `kds_inspect`, a library of
  its own, and `kds_server` does not link it (R7). `tools/kds-inspect`
  provides `host`, `device`, `config` and `diff` with `--format=text|json`,
  `--no-setup` (Q3) and `--fixture=<dir>`. It exits 0, or 2 when any fact
  is refused; `diff` exits 0 or 1; a usage error exits 3. Manual:
  `manual/server/kds-inspect.md`.
- [verified] The tool reproduces census §1 to §3 row by row on the captured
  fixture: `dm-63`'s queue, slaves and mq refused `EACCES`; `io_uring_setup`
  refused `ENOSYS`; three `CPU part`s against four capacities; the `statx`
  bits absent; `/proc/sys/kernel/osrelease` refused beside `uname(2)`.
- [verified] F1 needs a second check: on this host `/proc/1` lists `ENOENT`
  but stats `EACCES` (procfs `hidepid`). The reader therefore resolves an
  ancestor that lists `ENOENT` before calling the fact absent. Run live on
  the session's host, `host.container.pid1_cgroup` now reads `refused
  EACCES`, as the census recorded.
- [implemented] Two hand-written fixtures, each marked `synthetic` in its
  manifest:
  - `tests/fixtures/inspect/x86-lvm-nvme-synthetic/`: LVM `dm-0` on
    partition `nvme0n1p3` on `nvme0n1`, read layer by layer. It also has x86
    hybrid `types/`, sysfs caches and the `hypervisor` flag;
  - `tests/fixtures/inspect/container-cpuset-synthetic/`: a cgroup v2 cpuset
    of 2-3, `cpu.max`, `memory.max` and `/run/.containerenv`, on overlayfs,
    with F6's set `STATX_DIOALIGN` and zero alignments.

  S2 replaces each with a capture where Q4's hosts give one.
  `tests/inspect_test.cpp` has 18 cells; the R6 cells read only fixtures,
  and the tool's own exit statuses are run on fixtures.
- [verified] The `critics-developer` review found and fixed three bugs:
  - `config` stored an `int` value untyped, so `cores = four` wrote JSON
    the tool's own `diff` refused. The typed setter moved into the library
    as `SetReadValue`;
  - a refused listing did not get the hidepid second check;
  - `ReadIrqs` could fall back past a refused `msi_irqs` to an absent one,
    and exit 0 where F1 and F2 require 2.

  Applied from its findings:
  - one errno-name parser and one CPU-list parser; the `std::stoi` that
    could throw in a no-throw tree is gone;
  - one shared `Trim`/`ParseInt64` (`text.hpp`);
  - one RAII directory walk;
  - the JSON literal reader written as two branches; `Config` returns `bool`;
  - a target that does not resolve prints its device facts
    `not_applicable`, instead of matching the root mount;
  - the 4 MiB read bound is named in a note when it refuses;
  - cgroup facts are `not_applicable` when the membership was not read;
  - an unparsable `possible` falls back to the `cpuN` listing;
  - the tests' temporary files take the pid.

  Rejected:
  - its cut 1, one transform-taking `Builder` helper for about 60 lines.
    The behaviour is the same, the stage was past its time budget, and
    IO-AD-001 and HOST-AA-001 add rows through the same `Builder`, so the
    helper is better shaped when they do;
  - its cut 5, a library `MakeFact` for the tool's `ConfigFact`: one caller.

  Recorded, not changed:
  - F1's refused directory is named in `note`, not in `source`, so the
    source stays the path the fact is about (R3). The census's wording "in
    `source`" is read as "beside the source";
  - a fixed `cpu_set_t` refuses `sched_getaffinity` above 1,024 CPUs
    (`EINVAL`), which shows as `refused`.
- [error] The session's host builds the tree only with an uncommitted
  Android/Bionic shim: `--target=...-android33`, a `RWF_NOWAIT` definition,
  no `strerrorname_np`, `android-execinfo`, and an `atomic_ref<const T>`
  workaround. It is carried by other worktrees on this host and marked
  "never committed". S1 built and tested with it applied and committed
  none of it. The suite figure below is on S1's tree plus that shim.
- [error] The first full run was red: `ctest -LE bs-nightly -j4` under
  `mlock build`, on the uncommitted S1 tree on `88fa03190` plus the shim,
  14:58 to 15:27 UTC. 720 of 5,926 cells failed and all 18 `Inspect*` cells
  passed.
- [verified] The cause was the run's environment, not code. Of the 720
  failed cells, 709 threw `filesystem error: in temp_directory_path: path
  "/data/local/tmp" is not a directory`. The run had no `TMPDIR`, and
  Bionic's libc++ falls back to `/data/local/tmp`, which PRoot does not
  provide (`build/Testing/Temporary/LastTest.log`). With `TMPDIR=/tmp`, the
  720 were re-run on the same build (`ctest --rerun-failed
  --output-on-failure -j4`, 15:29 UTC; the six cells that a 25-minute
  `timeout` cut off were re-run at 16:00). Result:
  - 713 passed, among them the 8 death tests;
  - 6 `RingDiskQueueTest` cells skip by their own declared skip, because
    `io_uring_setup` is `ENOSYS` on this host (census §2);
  - 1 failed twice: `DdlFenceRigTest.AWriterOnAPeerOutlivesTheFaultNetBehindAnAutocommitBuildOnCoreZero`.
    The writer was refused at the cell's 20 ms fault net because the build's
    tail was silent for longer than that under PRoot. The shim already
    widens the net to 100 ms for the sibling assertion cell, for the same
    reason. The shim now widens it for this cell too (host-only, never
    committed).

  At `-j4` the three `AWriterOnAPeer...` cells then failed by turns under
  contention. At `-j1`, run three times, all three passed. S1 changes no
  file these cells build from.

  **Suite reading, on S1's tree plus the shim:**
  - 5,920 of 5,926 cells passed: 5,206 in the first run, 713 in the
    re-run, and the `DdlFence` cell at `-j1`;
  - 6 skipped (`io_uring` absent);
  - 0 failed.

  It is a composite of runs on one build, not one green run. **The
  committed tree is not built or run on an x86-64 host;** S2 runs on
  whichever Q4 host the session reaches.
- [error] Time: about 3 h 50 min of building and testing against the
  25-minute stage budget. The base build was 12:26 to 13:52 UTC, S1's
  rebuild 13:52 to 14:58, the first run 14:58 to 15:27, and the re-runs
  15:29 to 16:20. The rebuild recompiled every `kds_tests` object because
  `KDS_INSPECT_BIN` is defined on the whole target. That is a one-time cost
  of adding the definition, so it is left as it is. Overhead was not
  measured; it is measured at the milestone's close.
- [verified] S1 landed on `wf-tool-aa-001` at `3ab3159ca`, without the host
  shim (re-applied in the worktree only). Runner run 1796398094684.

### S2 2026-12-04: the close; landed

- [measured] On `wf-tool-aa-001`, runner run 1796401375508. `kds-inspect
  host` and `device` (text and JSON) ran on the one host the session
  reached: the aarch64 Android host under PRoot. None of Q4's three hosts
  was reached:
  - the ukjin host: `ssh ukjin` does not resolve, and the session holds no
    key;
  - a podman container: no `podman` or `docker` on the host;
  - a VM: none was named, and there is no `qemu` or `virsh`.

  No host stands in for another. `host` read 111 facts, refused 24 and
  found 20 absent. `device` under the worktree read 8, refused 19 and found
  4 absent. Every command exited 2. Every row agrees with S0's census. The
  process may run on CPUs 0-3, the four capacity-253 cores of 10 online,
  where `hardware_concurrency()` counts 10 (HOST-AA-001 H1). Record:
  `bench/v3.6.10/results-tool-aa-001-s2-v3.6.10-15-g9d549b249.md`, with
  its outputs under `archive/`.
- [error] `device /tmp` read `device.fs.type = tmpfs` from a mount line
  on `0:34`, while `stat(2)` gave `254:63`, the f2fs root: PRoot binds
  `/tmp` without saying so. S1's `ReadMount` never compared the two.
- [implemented] The fix, at `9d549b249`: when the line's device is not
  `st_dev`, each `device.fs.*` fact keeps its value and notes the
  disagreement, and the tool chooses neither (R3, R4). New cell
  `InspectLvmDevice.AMountLineThatIsNotTheStatDeviceSaysSo`, 19 `Inspect*`
  cells in all; one paragraph in the manual.
- [implemented] `docs/rules/rules.md` §4 gains R2, scoped to the C++ code
  (§5a). The results file §4 lists the facts the profiles add:
  - IO-AD-001: `device.dm.target` (from the `dm/uuid` prefix) and the
    derived `trust` column;
  - HOST-AA-001: `host.cpu.<n>.governor`, `host.cpu.<n>.node`, and
    `cpu.max` split into quota and period.
- [verified] The `critics-developer` review found no bug in the fix. It
  raised R2's reach over three Python scripts, decided under auto gate
  (§5a). Its cut, a note overwrite in place of an append that can never
  run, was applied.
- [verified] The full suite was **green in one run**: `ctest -LE
  bs-nightly -j4`, `TMPDIR=/tmp`, under `mlock build`, 17:14 to 18:13 UTC,
  on `9d549b249`'s tree plus the uncommitted Android shim. 5,917 passed;
  10 skipped by their own skips (7 for `io_uring` `ENOSYS`); 3 disabled;
  0 failed. The committed tree has not been built on an x86-64 host.
- [discarded] The close overhead A/B was cut (§5a). No source file or flag
  of `kds` or `kds_server` changes from `1ae3c4bb7` to the close, so the
  two server binaries are built from the same inputs. That is a source
  reading, not a measurement.
- [error] Time: about 1 h 50 min of building and testing against the
  25-minute stage budget: the test binary 37 min (the first build since
  S1's last edits), two rebuilds of 3 min, and the suite 59 min. No lock
  wait was printed. The milestone is far past its 80 minutes.

### The close's merge into `dev` (runner run 1796413998877)

- [verified] `5f644224c` merged `origin/dev` at `2a6ec133b` into the work
  branch with no conflict, bringing in KEY-AA-001-S5 (98 build inputs), so
  the suite was run again on the merged tree (`rule-dev-branch.md`, the
  close's commands). `ctest -LE bs-nightly -j4`, `TMPDIR=/tmp`, under
  `mlock build`, with the uncommitted Android shim, 19:57 to 21:00 UTC:
  5,980 of 5,981 passed; 10 skipped by their own skips; 3 disabled; 1
  failed. The failure was
  `DdlFenceRigTest.AWriterOnAPeerOutlivesTheFaultNetBehindACreateAssertionOnCoreZero`,
  whose writer was refused at the shim's 100 ms net. Its three
  `AWriterOnAPeer` cells then passed 3 runs of 3 at `-j1` on the same
  build. The suite is read as composite, as S1's was (§5a), and the
  host's timing is added to KG-096. The build took 2 min (already built
  after the merge). No lock wait was printed.
- [discarded] No `critics-developer` review: this session changed
  documents only (§5a's tag mark, KG-096, this log).
- [verified] No `z` tag (§5a): the milestone closes on `dev`, and
  `rule-dev-branch.md` rule 6 allows no tag there.
