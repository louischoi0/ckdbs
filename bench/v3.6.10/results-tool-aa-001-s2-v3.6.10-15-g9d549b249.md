# TOOL-AA-001-S2 - `kds-inspect` on the hosts the session reached, the facts the two profiles add, and the close

[measured] Taken 2026-12-04 at 17:14 UTC on `wf-tool-aa-001`, on the tree
committed next as `9d549b249` (`v3.6.10-15-g9d549b249`), work
order `instructions/v3.6.0/workorder-tool-aa-001-inspect-tools.md` §6 S2.
**Method: none of `bench/README.md`'s device methods applies.** Nothing here
times anything. The tool reads what the kernel reports, and no figure in this
file is a throughput or a latency.

**In one line**: of Q4's three hosts and this one, the session reached only
this one, an aarch64 Android device under PRoot. On it the tool read 111 host
facts, refused 24 and found 20 absent; under the working tree it read 8 device
facts, refused 19 and found 4 absent, and exited 2 every time. It also found
one defect, which this stage fixes: a mount line that is not the path's
`st_dev` was reported with no word. The process may run on CPUs 0-3, the four
cores of capacity 253 of 1024, while 10 are online. That is HOST-AA-001's H1,
seen on a real host.

## Stamp

| | |
|---|---|
| Method | none: reported facts only, no timing (order §7) |
| Version | `v3.6.10-15-g9d549b249`. The tool binary is the Debug `build/kds-inspect`, built from S2's tree plus the uncommitted Android shim (the shim touches no file of the tool); sha256 in `archive/.../stamp.txt` |
| Host | `localhost`: Linux `6.17.0-PRoot-Distro`, aarch64, ten CPUs (parts `0xd80` x4, `0xd81` x5, `0xd82` x1), f2fs on `dm-63`. Run as the session's user, unprivileged |
| Lock | Builds under `mlock build`: the test binary 16:24 to 17:01 UTC, the two rebuilds 17:05 to 17:08 and 17:11 to 17:14, the suite 17:14 to 18:13. No wait warning was printed. The tool runs take under a second and were not run under a lock: they write nothing and time nothing |
| Archive | `archive/tool-aa-001-s2-v3.6.10-15-g9d549b249/`: `host.{text,json}`, `host-nosetup.json`, `device-worktree.{text,json}`, `device-tmp.{text,json}`, `diff-setup.txt`, `rc.txt`, `stamp.txt` |

## 1. The hosts (Q4)

| Q4 host | reached | why not |
|---|---|---|
| this session's host (aarch64 Android, PRoot) | **yes** | - |
| the ukjin x86-64 host | no | the session runs on the Android device; `ssh ukjin` does not resolve, and the session holds no key for it |
| a container under podman's default profile | no | no `podman` or `docker` on this host |
| one VM the operator names | no | none named; no `qemu` or `virsh` on this host |

No host stands in for another (§5a Q4). The two synthetic fixtures of S1
(`x86-lvm-nvme-synthetic`, `container-cpuset-synthetic`) stay synthetic: S2
could not capture a replacement for either. The capture is one command
(`tests/fixtures/inspect/capture.py`) whenever a Q4 host is reached. The
first IO-AD-001 or HOST-AA-001 stage that runs on the ukjin host takes it.

## 2. What the tool read on this host

| command | read | refused | absent | not_applicable | exit |
|---|---|---|---|---|---|
| `host` | 111 | 24 | 20 | 0 | 2 |
| `host --no-setup` | 111 | 23 | 20 | 1 | 2 |
| `device <worktree>` | 8 | 19 | 4 | 0 | 2 |
| `device /tmp` | 8 | 19 | 4 | 0 | 2 |

Text and JSON were taken for each; `diff` of the two `host` records names
one change, `kernel.io_uring.setup` `refused ENOSYS -> not_applicable`, and
exits 1. Every fact named its source and its status (R3); none was left out.

What the rows say, read beside S0's census:

- **Every row reads as the census recorded it.** Per-device `queue/`,
  `slaves/`, `mq/` and `device/` are refused `EACCES` through F1, and each
  names the directory that refused its listing. `io_uring_setup` is refused
  `ENOSYS`. The cgroup v2 and v1 files, `/sys/devices/system/node`,
  `/sys/kernel/mm/hugepages` and the DMI and device-tree files are refused.
  The kernel's release reads from `uname(2)`, and the same fact from
  `/proc/sys/kernel/osrelease` is refused: one fact, two sources, printed
  twice (F3).
- **The CPUs this process may run on are the four slowest.** Affinity reads
  `0-3` from both `sched_getaffinity(2)` and `Cpus_allowed_list`, against
  `online` `0-9`. CPUs 0-3 are `cpu_capacity` 253 and part `0xd80`; 4-6 are
  653, 7-8 are 730 and 9 is 1024. The engine today sizes itself with
  `std::thread::hardware_concurrency()` (`src/server/expeditor.cpp`), which
  counts online CPUs: 10 here, where 4 are usable and all four are the
  efficiency cluster. This is the case HOST-AA-001's H1 names, and it is
  read from a host, not a fixture.
- **No direct-I/O or atomic-write facts.** The `statx` mask lacks both
  `STATX_DIOALIGN` and `STATX_WRITE_ATOMIC` on f2fs and on PRoot's `/tmp`:
  `absent`, not 0 (F6).
- `host.rlimit.memlock` is 65,536 bytes, soft and hard, and
  `host.thp.mode` is `always`.

## 3. A defect found and fixed: a mount line that is not the path's device

`device /tmp` read `device.fs.type = tmpfs` from `/proc/self/mountinfo`
(`/tmp`, `0:34`) and then a device chain from `stat(2)`'s `st_dev`,
`254:63`, the f2fs root's `dm-63`. PRoot binds `/tmp` to a directory of the
root file system, and the mount table it shows does not say so. The S1
reader took the mount line by longest prefix and never compared its
`major:minor` with `st_dev`. The result was two facts that disagree and no
word that they do.

The fix, on `9d549b249`: `ReadMount` takes `st_dev`. When the line's device is
not it, each of the five `device.fs.*` facts keeps its value as read and
carries the note `this line's device 0:34 is not stat(2)'s st_dev 254:63`.
The tool chooses neither: it reports, it does not judge (R3, R4). The new
cell `InspectLvmDevice.AMountLineThatIsNotTheStatDeviceSaysSo` reads the
case on the LVM fixture, and the manual's §2 says it. The kept outputs are
from the fixed binary.

## 4. The facts IO-AD-001 and HOST-AA-001 will add

Read against `fact_table.hpp`'s 99 rows at S1 and each order's §2. A row
added is not a rename, so the schema stays 1 (R5).

**IO-AD-001 (P-report)**

| fact | source | why it is not a row yet |
|---|---|---|
| `device.dm.target` (the mapping's kind: LVM linear, `dm-crypt`, ...) | `<node>/dm/uuid` prefix (`LVM-`, `CRYPT-`), readable unprivileged; the table itself (`dmsetup table`) needs root and is not read (R1) | §2 names "a device-mapper target such as `dm-crypt` or LVM's linear"; the table has only `dm/name` |
| `device.<layer>.trust` (`reported`, `reported-through-layer`) | derived from the chain, `driver`, and `host.hypervisor.*` / `host.container.*` | a judgement of how far a fact is believed, so it is the profile's (R4), computed over this library's facts, never read |

Everything else of the P-report is a row today: the file system and mount,
the chain, every `queue/` value, `statx` alignment and atomic unit, the NUMA
node, `mq/*/cpu_list`, the IRQs and their affinity, and the driver, model
and vendor. The P-probe and P-watch are probes, outside this library (§7).

**HOST-AA-001 (H-report)**

| fact | source | why it is not a row yet |
|---|---|---|
| `host.cpu.<n>.governor` | `cpu<n>/cpufreq/scaling_governor` | §2 names "the frequency governor of each CPU the server would use"; not in §3 at S0 |
| `host.cpu.<n>.node` | the `cpu<n>/node<k>` link | the order asks for each CPU's NUMA node; `host.numa.<n>.cpus` gives the same inverted, so the row is added only if a caller wants it per CPU |
| `host.cgroup.cpu.max.quota`, `.period` | `cpu.max`, split | today one string row, `host.cgroup.cpu.max`; the H1 warning reads the quota as a number |

Already rows: the online and allowed CPUs, siblings, core and package,
x86 `types/` and arm `cpu_capacity`/`part`, caches with size, line and
sharing, NUMA nodes with CPUs and memory, `memory.max`, page size, THP,
huge pages per size, `RLIMIT_MEMLOCK`, container and hypervisor markers.
The kick matrix, per-CPU speed and the pool's touch are H-probes, outside
this library.

## 5. R2 in `rules.md`

`docs/rules/rules.md` §4 gains the rule "One reader of the host and the
devices": a property of the host or a device from `/sys`, `/proc` or `statx`
is read only through `kds::platform::inspect`. A sweep of the C++ in
`src/`, `include/` and `tools/` on `9d549b249` found one other `/proc` read:
`stop_signal.cpp`'s `/proc/<pid>/comm`. That reads the name of the process
that sent the stop, which is not a property of the host or a device, so it
is outside the rule.

The review found three Python measurement scripts that read host or device
properties directly:
- `tools/bn_census.py` reads CPU topology;
- `tools/db_close.py` reads `cpufreq`;
- `tools/multicore_benchmark.py` reads the file system type from
  `/proc/mounts`.

A script cannot link a C++ library. So the rule binds the C++ code, and a
script outside the build reads through `kds-inspect --format=json` where it
can. CLA's proposal, adopted under auto gate (runner run 1796401375508); the
three scripts are not migrated by this order. Load readings
(`/proc/loadavg`, `/proc/pressure/io`) are not properties and are outside
the rule. `hardware_concurrency()` reads none of the three sources, and the
rule names it outside until the server links the library (R7).
HOST-AA-001's S2 replaces it with `ReadHostFacts()`.

## 6. The close: overhead

**Not measured: cut, with the reason.** The close A/B would compare the
opening commit `1ae3c4bb7` with the closing commit in `build-release`. From
one to the other, no source file of the `kds` library or of `kds_server`
changes, and no compile flag of either changes. The milestone's code is
`src/platform/inspect/`, `tools/kds-inspect/` and `tests/inspect_test.cpp`,
and the top-level `CMakeLists.txt` hunk only adds the `kds_inspect` and
`kds-inspect` targets (R7: the server does not link them). The two server
binaries would be built from identical inputs. On this host a release build
of both arms is about an hour (the Debug build alone took 86 min at S1),
which does not fit the 80-minute milestone budget that S1 has already spent
several times over. CLA's proposal, adopted under auto gate (runner run
1796401375508): the A/B is cut, and "no server input changed" stands in its
place as a source reading, not a measurement.

## 7. The suite

One run of `ctest -LE bs-nightly -j4` with `TMPDIR=/tmp`, under
`mlock build`, 17:14 to 18:13 UTC. It ran on `9d549b249`'s tree plus the
uncommitted Android shim (order §9 S1), and was **green in one run**:
- 5,917 passed;
- 10 skipped by their own declared skips: 6 `RingDiskQueueTest` and 1
  `DePageReadRigTest` (`io_uring` is `ENOSYS`), `Crc32cTest`'s hardware
  cell, and two `CatalogPageCeilingTest` cells;
- 3 disabled;
- 0 failed.

The three `DdlFence` `AWriterOnAPeer...` cells passed at `-j4`. The
committed tree has not been built on an x86-64 host.

## 8. Time

S2's building and testing: the test binary 37 min, two rebuilds after the fix and the review of about 3 min each,
and the full suite 59 min at `-j4` (17:14 to 18:13 UTC). That is past the 25-minute stage budget. The
build was needed because the tree had not been built since S1's last edits.
No lock wait was printed.
