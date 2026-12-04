# TOOL-AA-001-S0 - the census of paths: every source of the order's §3 read as the server's user, its value and its status

[measured] Run 2026-12-04 12:06 UTC on worktree `wf-tool-aa-001` at
`1ae3c4bb7` (`v3.6.10-11-g1ae3c4bb7`), as the session's user, the user a
server started from this worktree would run as. The capture script is
`tests/fixtures/inspect/capture.py` (Python, raw system calls through
`ctypes`, no package). It reads each source once, writes nothing outside
its output directory, and makes one `io_uring` and closes it at once. The
target path was the worktree, so the device read is the device a data file
placed there would sit on. Raw output, unfiltered:
`build-tool-aa-001-s0/census.txt` in the worktree, 206 lines (an ignored
`build*` directory, outside the tree). The fixture is
`tests/fixtures/inspect/aarch64-hybrid-proot/` (§6), re-captured at
12:14 UTC by the script as corrected at the stage's review; that run's 206
lines carry the same status on every row as the first run's.

No engine code was changed, built or run. No measure lock was taken: the
census times nothing and loads nothing.

Tags: `[measured]` read on this host by the script; `[source-read]` read
in the tree at `1ae3c4bb7`; `[derived]` follows from the two; `[assumed]`
unverified.

## 0. What S0 found

1. **The host this session runs on is not the host the order and
   CLAUDE.md describe** `[measured]`. The order's "the host" and
   CLAUDE.md's ukjin host are an x86-64 Fedora machine with an NVMe drive
   under XFS. This session runs on an **aarch64 Android device under
   PRoot**, a `ptrace` emulation layer of the Termux app. `uname -r` reads
   `6.17.0-PRoot-Distro`, the session's uid is an Android app uid, and `/`
   is f2fs on `/dev/block/dm-63`. CPUs 0-9 are online, and this process
   may run on 0-3. **This census is therefore a census of one restricted
   host, not of the order's host.** What it confirms on the order's host
   is only that each source has a status. The x86/NVMe readings are S2's,
   on Q4's hosts (§5).
2. **Most device facts are `refused` here, and a file under a refused
   directory reads `ENOENT`, not `EACCES`** `[measured]`.
   `/sys/dev/block/254:63` resolves to `/sys/devices/virtual/block/dm-63`,
   and the directory itself stats. But `queue/`, `slaves/`, `mq/`, `dev`
   and `size` are refused `EACCES`, and `queue/fua` under it is refused
   `ENOENT`. pid 1's `/proc` directory is refused `EACCES` (procfs
   `hidepid=invisible`), and its `cgroup` file reads `ENOENT`. **So
   `absent` cannot be read from a file's own `ENOENT`**: a reader that
   reports `absent` must first see the parent directory readable.
   Otherwise it reports `refused` with the parent's errno. This is a rule
   S1's readers keep (§4, F1).
3. **The kernel release is the emulation layer's, as reported**
   `[measured]`. `uname(2)` and `/proc/version` return PRoot's synthetic
   strings, and `/proc/sys/kernel/osrelease` is refused. The fact is printed as
   read, with its source. A tool that reports and does not judge (R4)
   cannot say the string is not the kernel's. Only `TracerPid` non-zero in
   `/proc/self/status` tells a reader that it runs under a tracer (F3).
4. **`io_uring_setup` is refused `ENOSYS`** `[measured]`, as in a
   container under podman's default seccomp profile
   (`io-aa-001-s0-census.md` §2). `io_uring_disabled` and `io_uring_group`
   are `absent`.
5. **The CPUs are hybrid, and the two sources of "core type" disagree**
   `[measured]`. `/proc/cpuinfo`'s `CPU part` gives three types: `0xd80` on
   0-3, `0xd81` on 4-8 and `0xd82` on 9. `cpu_capacity` gives four classes:
   253 on 0-3, 653 on 4-6, 730 on 7-8 and 1024 on 9. `cluster_cpus_list`
   gives the same four clusters as the capacities. `/sys/devices/system/cpu/types`
   (the x86 hybrid source) is `absent`. **A core type is therefore three
   facts with their sources, never one merged value** (F4).
6. **Caches are reported nowhere a reader may look** `[measured]`.
   `cpuN/cache` is `absent` on every CPU. `getconf` reports 0 for every
   cache size and 64 for the L1 line sizes only. A 0 from `sysconf` is
   "unknown" and must be printed `absent`, not as a size of 0 (F5).
   Python's `os.sysconf` has no cache names, so the script recorded the
   sizes `absent` without calling; the reading above is `getconf`'s. The
   S1 reader calls `sysconf` itself.
7. **The cgroup limits are refused; the membership is read**
   `[measured]`. `/proc/self/cgroup` reads v1 controllers and a v2 path
   (`4:cpuset:/moderate`, `0::/apps/uid_10354/pid_<n>`). But
   `/sys/fs/cgroup` and `/dev/cpuset` are refused `EACCES`, and
   `/dev/cpuset/moderate/*` reads `ENOENT` under the refused root (F1). So
   the cpuset that limits this process to 0-3 is visible only as the
   affinity mask and `Cpus_allowed_list`, never as the cgroup's own file.
   That is a host with a cpuset, but not the order's "container's cpuset"
   fixture (§5).
8. **`statx` reports no direct-I/O alignment and no atomic write unit on
   f2fs here** `[measured]`. `stx_mask` read `0x17ff`, with neither
   `STATX_DIOALIGN` (`0x2000`) nor `STATX_WRITE_ATOMIC` (`0x10000`) set.
   Both facts are `absent`: the call succeeded and did not return the
   field. They are not `refused` (F6).
9. **One host reader exists in the engine today, eleven lines from where
   the order cites it** `[source-read]`. `std::thread::hardware_concurrency()`
   is at `src/server/expeditor.cpp:874`, not `:863`. The tree has two other
   `/proc` or ring calls. `src/server/stop_signal.cpp:77` reads a
   signalling process's `/proc/<pid>/comm`, a name and not a property of
   the host. `src/storage/ring_disk_queue.cpp:136` sets up the disk queue's
   own ring. Neither is a fact read, so R2 does not reach them (§5).
   **There is no `src/platform/` directory**: "the platform layer" of
   `rules.md` §4 is a role carried by files in `src/server/` and
   `include/kds/base/file_descriptor.hpp`, not a directory. Q2 (a) creates
   the directory.

## 1. Device: the file system and the chain under the worktree

`[measured]` `fact` is the row the order's §3 proposes. `status` is the
status the script recorded.

| fact | source | status | value |
|---|---|---|---|
| `device.fs.type` | `/proc/self/mountinfo` | read | `f2fs` |
| `device.fs.source` | same | read | `/dev/block/dm-63` (`254:63`) |
| `device.fs.mount_options` | same, per-mount field | read | `rw,nosuid,nodev,noatime` |
| `device.fs.super_options` | same, super options | read | `rw,lazytime,...,fsync_mode=nobarrier,compress_algorithm=lz4,...` |
| `device.st_dev` | `stat(2)` | read | `254:63` |
| `device.dio.mem_align`, `.offset_align` | `statx(2)` `STATX_DIOALIGN` | absent | the mask lacks the bit |
| `device.atomic_write.unit_min`, `.unit_max` | `statx(2)` `STATX_WRITE_ATOMIC` | absent | same |
| the chain's node | `/sys/dev/block/254:63` (symlink) | read | `/sys/devices/virtual/block/dm-63` |
| `device.chain` (`slaves/`) | `<node>/slaves` | refused `EACCES` | - |
| `device.dm.name` | `<node>/dm/name` | refused, reads `ENOENT` under a refused `dm/` | - |
| `device.queue.{fua, write_cache, logical_block_size, physical_block_size, minimum_io_size, optimal_io_size, rotational, nr_requests, discard_granularity, zoned}` | `<node>/queue/<file>` | refused, reads `ENOENT` under the refused `queue/` | - |
| `device.numa_node` | `<node>/device/numa_node` | refused, reads `ENOENT` under the refused `<node>/device` (whether `dm-63` has a `device/` is not readable here) | - |
| `device.mq.<n>.cpu_list` | `<node>/mq/<n>/cpu_list` | refused `EACCES` on `mq/` | - |
| `device.model`, `.vendor`, `.driver` | the lowest layer's `device/` | not reached: the chain is unreadable | - |
| `device.irq.<n>.affinity` | `/proc/interrupts`, `/proc/irq/<n>/smp_affinity_list` | refused `EACCES` (`/proc/irq` lists) | - |
| `/sys/block`, `/sys/class/block`, `/sys/dev/block` (listings) | - | refused `EACCES` | - |

`[derived]` On this host a reader learns the file system, its options and
the device number, and nothing below the file system. The
`fsync_mode=nobarrier` super option is the one fact here that bears on
durability; what it means is IO-AD-001's business (R4).

## 2. Kernel interfaces

| fact | source | status | value |
|---|---|---|---|
| `kernel.release` | `uname(2)` | read | `6.17.0-PRoot-Distro` (the emulation's, §0.3) |
| same, second source | `/proc/sys/kernel/osrelease` | refused `EACCES` | - |
| `kernel.version` | `/proc/version` | read | PRoot's string |
| `kernel.io_uring.disabled`, `.group` | `/proc/sys/kernel/io_uring_{disabled,group}` | absent | - |
| `kernel.io_uring.setup` | `io_uring_setup(2)`, 8 entries, closed at once | refused `ENOSYS` | - |

## 3. Host

| fact | source | status | value |
|---|---|---|---|
| `host.cpu.affinity` | `sched_getaffinity(2)` | read | `0-3` |
| same, second source | `/proc/self/status` `Cpus_allowed_list` | read | `0-3` |
| `host.cpu.{online, possible, present}` | `/sys/devices/system/cpu/<file>` | read | `0-9` |
| `host.cpu.{offline, isolated}` | same | read | empty |
| `host.cpu.smt.control`, `.active` | `.../cpu/smt/` | read | `notimplemented`, `0` |
| `host.cpu.<n>.smt_siblings` | `cpuN/topology/thread_siblings_list` | read, 10 of 10 | each CPU alone |
| `host.cpu.<n>.cluster` | `cpuN/topology/cluster_cpus_list` | read | `0-3`, `4-6`, `7-8`, `9` |
| `host.cpu.<n>.capacity` | `cpuN/cpu_capacity` | read | 253, 653, 730, 1024 by cluster |
| `host.cpu.<n>.part` | `/proc/cpuinfo` `CPU implementer`, `CPU part` | read | `0x41`; `0xd80`, `0xd81`, `0xd82` |
| `host.cpu.types` | `/sys/devices/system/cpu/types` | absent | (the x86 hybrid source) |
| `host.cpu.<n>.of_node.compatible` | `cpuN/of_node/compatible` | refused `EACCES` | - |
| `host.cache.*` | `cpuN/cache/index*/` | absent, 10 of 10 | - |
| same, second source | `sysconf(_SC_LEVEL*_CACHE_SIZE)` | 0 by `getconf`, printed absent (F5) | - |
| `host.numa.nodes` | `/sys/devices/system/node` | refused, reads `ENOENT` under the refused `/sys/devices/system` | (`Mems_allowed_list` `0`) |
| `host.cgroup.path` | `/proc/self/cgroup` | read | v1 `cpuset:/moderate`, `blkio:/low`; v2 `/apps/uid_10354/pid_<n>` |
| `host.cgroup.{cpuset.cpus.effective, cpu.max, memory.max}` | `/sys/fs/cgroup/...` | refused `EACCES` | - |
| `host.cgroup.v1.cpuset.cpus` | `/dev/cpuset/<path>/cpus` | refused, reads `ENOENT` under the refused `/dev/cpuset` | - |
| `host.page_size` | `sysconf(_SC_PAGESIZE)` | read | 4096 |
| `host.thp.mode` | `/sys/kernel/mm/transparent_hugepage/enabled` | read | `always` |
| `host.hugepages.free` | `/proc/meminfo` `HugePages_Free` | absent (the file reads, the line is not in it) | `meminfo` carries Android's `HugepagePool` instead |
| same, second source | `/sys/kernel/mm/hugepages` | refused, reads `ENOENT` under the refused `/sys/kernel/mm` | - |
| `host.memory.total` | `/proc/meminfo` `MemTotal` | read | 11,472,020 kB |
| `host.rlimit.memlock` | `getrlimit(RLIMIT_MEMLOCK)` | read | 65,536 / 65,536 bytes |
| `host.container.marker` | `/.dockerenv`, `/run/.containerenv` | absent | - |
| `host.container.pid1_cgroup` | pid 1's `cgroup` file | refused (hidepid; reads `ENOENT`) | - |
| `host.tracer` | `/proc/self/status` `TracerPid` | read | non-zero (PRoot) |
| `host.hypervisor.type` | `/sys/hypervisor/type` | refused `EACCES` on `/sys/hypervisor` | - |
| `host.dmi.sys_vendor` | `/sys/class/dmi/id/sys_vendor` | refused, reads `ENOENT` under the refused `/sys/class` | - |
| `host.devicetree.compatible` | `/sys/firmware/devicetree/base/compatible` | refused `EACCES` | - |

**Not read, by choice**: pid 1's environment file. It is another
process's environment and may hold credentials. The session's own guard
refused the script while it named that file. It is not a source the
library reads. The container signal is the markers, pid 1's `cgroup` file
and `TracerPid`, each printed as read.

## 4. What S1's readers keep from this census `[derived]`

- **F1 - `absent` needs a readable parent.** A file that reads `ENOENT`
  is `absent` only when its parent directory lists. Otherwise the reader
  walks up to the first refused ancestor and reports `refused` with that
  ancestor's errno and path in `source`. Without this, a host that refuses
  `/sys/block` prints a device with no write cache, and the tool exits 0
  where it must exit 2 (order §2).
- **F2 - a listing is a source.** Device layers, `mq/<n>`, IRQs and
  cache indices are found by listing a directory. A refused listing is one
  refused fact for the whole set, printed by the set's name. It is not
  zero facts.
- **F3 - a fact with two sources is printed with both.** Examples are
  `kernel.release` (`uname` and `osrelease`), the affinity
  (`sched_getaffinity` and `Cpus_allowed_list`) and the cache sizes
  (`sysfs` and `sysconf`). Each source is a row of its own, and they are
  never merged (R4: which source wins is the profiles' choice).
  `host.tracer` is printed as read, with no judgement that the host is
  emulated.
- **F4 - core type is three facts**: `CPU part` (Arm), `cpu_capacity`,
  and `types/` (x86). Each is `absent` where its architecture lacks it.
- **F5 - a 0 that means unknown is `absent`.** `sysconf` cache sizes are
  0 here. `sysconf` returning -1 with no errno is also `absent`.
- **F6 - a call that succeeds without a field is `absent`**:
  `statx`'s `stx_mask` decides, field by field. A field returned as 0 is
  a value of its own, not a size: `statx(2)` documents a set
  `STATX_DIOALIGN` with both alignments 0 as "direct I/O not supported on
  this file", and an atomic unit of 0 likewise; the reader prints that
  status, never an alignment or unit of 0. Not seen on this host (the
  bits were unset).
- **F7 - the fact table's rows.** All of §3's rows stand. Each source is a
  stable Linux interface, and this host refusing one is a status, not a
  reason to drop it. Added by this census: `host.tracer`, `host.cpu.<n>.part`,
  `host.cpu.<n>.capacity`, `host.cpu.<n>.cluster`, `device.fs.super_options`,
  and the second sources of F3. Dropped: pid 1's environment (§3).

## 5. What this census does not cover, and where it is covered

- **The order's host.** The x86-64 Fedora host's NVMe chain, its
  `queue/*`, `mq/*/cpu_list`, MSI-X vectors, caches and `io_uring` were not
  read: this session cannot reach that host. They stay `[assumed]` until S2
  runs the tool on Q4's hosts. `io-aa-001-s0-census.md` §2 already read
  that host's `io_uring` (`ok`, `io_uring_disabled=0`) and the podman
  refusals.
- **An LVM chain and a container's cpuset** (S1's named fixtures). The
  first is unreadable here (§1). The second is refused here (§0.7), and
  this host has no podman. S1 writes these two fixtures by hand from the
  kernel's documented layout, each marked `synthetic` in its
  `manifest.tsv`, and S2 replaces each with a capture where Q4's hosts
  give one.
- **R2 in the tree** `[source-read]`. Today the only host-property read
  is `hardware_concurrency()` (`src/server/expeditor.cpp:874`). It stays
  as it is in this order (R7: nothing in the server). HOST-AA-001's S2 is
  where the server's read moves to the library. R2's sentence in
  `rules.md` lands at S2 (order §6) and names it as the one standing
  exception until then.

## 6. The fixture `[measured]`

`tests/fixtures/inspect/aarch64-hybrid-proot/` was written by
`capture.py <target> --fixture <dir>` in the same run:

- `root/` - each file the census read, at its own path (`root/sys/...`,
  `root/proc/...`), as read. There are 85 files.
- `manifest.tsv` - one line per source:
  `kind` (`file`, `dir`, `call`), `source`, `status`, and a value (a
  call's result; a listing's entries). A `refused` or `absent` file has a
  manifest line and no file. A test source answers a refused path with its
  errno from here, an absent one with `ENOENT`, and a call from the call
  rows.
  A manifest status is what the call itself returned: a file under a
  refused directory is recorded `absent` (`ENOENT`), as this host gave
  it, and every ancestor of an absent path that refused its listing (or,
  for `/proc/1`, its `stat`) has a `dir` row of its own with its errno, so
  a reader on the fixture meets F1's case as on the host. Each `statx`
  field is a call row of its own (`statx(2) stx_dio_mem_align`, ...); the
  `device.fs.*` facts are parsed from the kept `mountinfo` file and have
  no row.
- **Scrubbed**: `/proc/self/status` is cut to `Cpus_allowed*`,
  `Mems_allowed*` and `TracerPid`, and a non-zero `TracerPid` (the
  tracer's pid) is replaced by `1`. The pid in `/proc/self/cgroup` is
  replaced by `pid_0`. `mountinfo` is cut to the target's one mount line.
  The fixture holds no user name, home path or serial number (checked by
  grep before the commit). It holds the Android app uid in the cgroup path,
  which identifies an app slot, not a person.

The fixture is data. `tests/CMakeLists.txt` globs no file under
`tests/fixtures/` (its one `GLOB` is `contrib/<id>/tests/*.cpp`), so this
stage changes no build input.
