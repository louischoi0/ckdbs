# Work order TOOL-AA-001 - `kds-inspect`: a read-only tool set that shows what the host and the volume's devices report, behind one interface that IO-AD-001's and HOST-AA-001's profiles are later built on

Status: **OPENED 2026-12-04 in workflow mode** (runner run 1796385736234,
auto gate on) on worktree `wf-tool-aa-001` from `1ae3c4bb7`; Q0 is (a) by
the operator's run word, Q1 to Q5 are CLA's proposals adopted under auto
gate (§5a). Stages landed: see §9.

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
