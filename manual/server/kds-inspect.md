# kds-inspect - what the host and a volume's devices report

`kds-inspect` prints the facts the kernel reports about the host's CPUs and
memory and about the file system and block devices under a path. It does
not test or measure anything, and it does not judge whether a value is good
for the engine. It is for a developer, a tuner or a DBA who wants these
values before the engine uses any of them. It is built with the tree
(`build/kds-inspect`) and is not part of the server: `kds_server` does not
link its library (`instructions/v3.6.0/workorder-tool-aa-001-inspect-tools.md`,
R7).

Verified against `tools/kds-inspect/main.cpp`, `src/platform/inspect/` and
`include/kds/platform/inspect/fact_table.hpp` at TOOL-AA-001-S1.

## 1. Commands

| command | prints |
|---|---|
| `kds-inspect host [--no-setup]` | the CPUs this process may run on and those online; SMT siblings, clusters, core type (Arm `CPU part`, `cpu_capacity`, x86 `types/`), caches; NUMA nodes; cgroup membership, `cpuset`, `cpu.max`, `memory.max`; page size, transparent huge pages, huge pages, `RLIMIT_MEMLOCK`; the kernel release and its `io_uring` settings; container markers, tracer and hypervisor as reported |
| `kds-inspect device <path>` | the file system `<path>` is on (type, mount point, mount and super options, `statx` direct-I/O alignment and atomic write unit), then each block device under it, layer by layer: an LVM volume, its partition, and the disk, with its queue (`fua`, `write_cache`, block and I/O sizes, `rotational`, `nr_requests`, `discard_granularity`, `zoned`), NUMA node, model, driver, hardware queues and each queue's CPUs, and its IRQs and their affinity |
| `kds-inspect config <kds.conf> [--no-setup]` | `data_file`, `wal_dir` (or `<data_file>.wal` when unset), `cores` and `reactor_cpus` from the file. Each path is followed by its `device` facts and the CPU settings are followed by the `host` facts. A path that does not exist yet is read through its directory. A relative path is read against the tool's working directory, but the server resolves it against its own |
| `kds-inspect diff <a.json> <b.json>` | the facts that differ between two saved `--format=json` records: `-` only in a, `+` only in b, `~` in both with a different status, errno or value |

Options:
- `--format=text|json` applies to every command.
- `--no-setup` skips the one call that does more than read. Without it, the
  tool creates an 8-entry `io_uring` and closes it at once. With it,
  `kernel.io_uring.setup` is printed `not_applicable`.
- `--fixture=<dir>` reads a fixture tree (below) instead of this host.

## 2. A fact

Each fact has the same fields in text and in JSON:

| field | meaning |
|---|---|
| `name` | dotted and stable, e.g. `device.queue.fua`, `host.cpu.4.capacity`; every name is a row of `fact_table.hpp` |
| `layer` | `host`; `fs` for the file system; or the block device's name (`dm-0`, `nvme0n1`). Under `config`, the layer is prefixed with the key (`data_file/nvme0n1`) |
| `source` | the file, listing or call the value came from |
| `status` | `read`, `refused` (with its errno), `absent` (the kernel has no such file, or a call answered without the value), or `not_applicable` (a partition's queue; `--no-setup`) |
| `value`, `kind`, `unit` | the value as read: `bool`, `int`, `string`, or `cpu_list` in the kernel's range form (`0-3,8`). A value that does not parse as its row's kind is kept as text, with a note |
| `note` | why a status is what it is, when the source alone does not say |

A fact that could not be read is printed with its status. It is never left
out and never given a default. Three rules decide a status:
- **An `ENOENT` is `absent` only when the directory above it lists.** A file
  under a directory that refused its listing (as `/sys/block/*/queue` is
  refused in some sandboxes) is printed `refused`, with that directory's
  errno and a note naming it.
- **A set found by listing a directory** (a device's slaves, its hardware
  queues, its IRQs, a CPU's caches) is printed as one fact when the listing
  is refused.
- **A fact with two sources is printed once per source**, never merged:
  `kernel.release` from `uname(2)` and from `/proc/sys/kernel/osrelease`;
  `host.cpu.affinity` from `sched_getaffinity(2)` and from
  `Cpus_allowed_list`.

A `sysconf` cache size of 0 means the C library does not know: it is printed
`absent`. A `statx` direct-I/O bit that is set with both alignments 0
means direct I/O is not supported on the file: it is printed
`not_applicable` with that note, never as an alignment of 0.

The file system facts come from the mount line with the longest mount point
above the path; the device chain starts from the path's `st_dev`. When the
line's `major:minor` is not that `st_dev` (a bind the mount table does not
show, as `/tmp` under PRoot), both are printed as read, and each
`device.fs.*` fact carries the note `this line's device <a> is not
stat(2)'s st_dev <b>`: the tool does not choose between them.

## 3. Output and exit status

Text prints one line per fact:

```
device.queue.fua [nvme0n1] = true  <- /sys/devices/.../nvme0n1/queue/fua
device.queue.fua [dm-63] refused EACCES  <- /sys/devices/virtual/block/dm-63/queue/fua  (ENOENT under /sys/devices/virtual/block/dm-63/queue, which refused its listing)
```

JSON is `{"schema": 1, "command": "<command>", "facts": [ {fact}, ... ]}`,
with every field of §2 in each fact. The schema number moves when a name or
a field is renamed.

| exit | meaning |
|---|---|
| 0 | every fact was read, `absent` or `not_applicable`; `diff`: the records agree |
| 1 | `diff`: the records differ |
| 2 | at least one fact was `refused`: the tool was not allowed to read something |
| 3 | a usage error, an unreadable config or JSON record, or a fixture without a manifest |

## 4. Fixtures

`--fixture=<dir>` reads `<dir>/root/` as if it were `/`, and
`<dir>/manifest.tsv` as each path's status and each call's answer. The
manifest format is `kind<TAB>source<TAB>status<TAB>value`, as written by
`tests/fixtures/inspect/capture.py`. A fixture holds one target, so a
`device` command reads that target's chain whatever path it is given. The
suite reads three fixtures:

| fixture | what |
|---|---|
| `tests/fixtures/inspect/aarch64-hybrid-proot/` | captured on an aarch64 Android host under PRoot (`instructions/v3.6.0/tool-aa-001-s0-census.md`): a hybrid CPU, with everything below the file system refused |
| `tests/fixtures/inspect/x86-lvm-nvme-synthetic/` | written by hand: an LVM volume on an NVMe partition, on an x86 hybrid CPU |
| `tests/fixtures/inspect/container-cpuset-synthetic/` | written by hand: a container limited to two CPUs by a cgroup v2 cpuset, on overlayfs |

## 5. What it does not do

- It writes no file or device, changes no setting and needs no root. The
  `io_uring` setup, which `--no-setup` turns off, is its one call that does
  more than read.
- It does not time, load or probe a device or a CPU.
- It keeps no table of drive or CPU models, and it does not say whether a
  value is good.
- It reads no other process's environment. It reads pid 1's `cgroup` file
  only.
