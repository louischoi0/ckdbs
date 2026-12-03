# IO-AA-001-S0 - the census: every call that reaches the data file or the log, and whether the kernel queue can be created

Stage S0 of `workorder-io-aa-001-completion-queue.md` (§6). Written on
`wf-io-aa-001` at `4377c407e` (`v3.6.5-43-g4377c407e`) under runner run
1796341217451 (auto gate). No engine code. The file sits beside its order
in `v3.6.0/` (the order's §6 named `v3.2.0/` before the 2026-12-03
re-filing; corrected there).

Tags as in the order: `[source-read]` with `path:line` at `4377c407e`,
`[measured]` with the command and its raw output file.

## 1. H1 answered: it stands

**H1** (B-ring is not available in every deployment the project supports)
**stands.** The project's own image, run under podman's default policy or
under Docker's default seccomp profile (run by podman, not by a Docker
daemon), refuses to create the queue; on the host the queue is
created and an 8 KiB read completes through it. `[design]` B-thread is
therefore not a test backend only: under R4's fall-back it would be the
backend a default container runs (nothing falls back yet).

## 2. The kernel queue, where it was tried `[measured]`

The probe is `bench/io_aa_001_uring_probe.cpp`: raw system calls through
`<linux/io_uring.h>`, no `liburing`, one binary for the host and the
images. It creates an 8-entry queue, reads the supported-operation table
(`IORING_REGISTER_PROBE`), then reads 8 KiB at offset 0 of its own file
through the queue, buffered and with `O_DIRECT`, submitting with
`io_uring_enter(to_submit=1, min_complete=0)` and waiting with `poll()` on
the queue's descriptor - B-ring's premise that the descriptor sits in the
reactor's readiness set (order §2). It records `pre_poll_ready`, whether
the completion was posted before `poll()` was called: only a 0 there shows
`poll()` blocking and being woken by the queue. Built with
`g++ -std=c++20 -O2 -fno-exceptions -Wl,--as-needed` (libc alone,
`GLIBC_2.34` at most). Raw output, unfiltered:
`~/bench-runs/io-aa-001/s0/{host,containers}.txt`, outside the tree, run
2026-12-04 08:48 (KST) after the review's fixes; the first run, 08:40 to
08:45 (KST), read the same refusals and successes
(`*-run1.txt`, its last three container cells filtered).

| where | policy | `io_uring_setup` | read through the queue |
|---|---|---|---|
| host, Fedora 45, kernel `7.3.6-300.fc45.x86_64`, `io_uring_disabled=0`, `io_uring_group=-1` | none | ok; `features=0x3ffff`, 65 operations supported, `READ`, `WRITE`, `READV`, `WRITEV`, `FSYNC`, `READ_FIXED`, `WRITE_FIXED`, `POLL_ADD` all 1 | buffered ok, `pre_poll_ready=1` (the probe's own file, cached: posted inline, so `poll()` only reported it); `O_DIRECT` ok, `pre_poll_ready=0`, `poll()` 1 with `POLLIN` - **the queue woke a blocked `poll()`** (XFS on `/`) |
| `docker.io/library/ubuntu:24.04` under rootless podman 6.2.0 | default (containers-common 0.70.0 `seccomp.json`, SELinux `container_t`) | **refused `ENOSYS`** | - |
| same | `seccomp=unconfined` | **refused `EACCES`** | - |
| `localhost/kds:local` (the project's image, Ubuntu 24.04.5 LTS, built 2026-11-27 23:01 (KST)) | default | **refused `ENOSYS`** | - |
| same | `seccomp=unconfined` | **refused `EACCES`** | - |
| same | `label=disable` | **refused `ENOSYS`** | - |
| same | `label=disable`, `seccomp=unconfined` | ok; the host's figures | the host's: buffered `pre_poll_ready=1`, `O_DIRECT` `pre_poll_ready=0` and woken |
| same | `label=disable`, Docker's default profile (`moby/profiles` `9ee3204f0d0c`, committed 2026-11-11 06:43 (KST)) | **refused `EPERM`** | - |

What the table reads:

- **Two gates, each enough.** On this host a default container is
  refused by seccomp (podman's profile names no `io_uring` call: 0 matches
  in `/usr/share/containers/seccomp.json`, and an unlisted call returns
  `ENOSYS`; its `defaultErrnoRet` is 38) and, independently, by SELinux's
  container label (`EACCES` with seccomp lifted, gone with
  `label=disable`; `getenforce` reads `Enforcing`). The SELinux
  attribution is inferred from that pair: no AVC record was read (root
  needed). The queue works only with both lifted.
- **Docker's default profile refuses it too**: it names no `io_uring`
  call and its default action is `SCMP_ACT_ERRNO` with `defaultErrnoRet`
  1, read as `EPERM` in the probe. Docker itself is not installed on the
  host; its profile was run under podman. Whether a Docker daemon's own
  AppArmor or SELinux layer refuses as well is unverified (method: the
  probe under `docker run` on a host with Docker).
- **The kernel was not the limit anywhere tried**: one kernel only. The
  project states no kernel floor (`README.md`, `manual/`, `docs/spec/`:
  no match), so "a supported kernel" is not a set S0 can enumerate. A
  kernel with `io_uring_disabled=2`, or `=1` with the server outside
  `io_uring_group`, refuses creation by sysctl; not tried (root needed to
  set it).

## 3. The library `[measured]`

| where | `liburing` |
|---|---|
| host | `liburing-2.13-3.fc45` (runtime only); `liburing-devel` not installed, no `/usr/include/liburing.h` |
| the project's image | absent (no `dpkg` entry, no library under `/usr/lib/x86_64-linux-gnu/`) |
| Ubuntu 24.04's archive | `liburing-dev (2.5-1build1)` (`packages.ubuntu.com/noble/liburing-dev`, read 2026-12-04 (KST)) |
| the build | `CMakeLists.txt` finds OpenSSL and nothing for `io_uring` (no match for `uring` in it) `[source-read]` |

The probe shows a backend needs no library: setup, the operation table,
the ring maps, submission and completion are about 120 lines over the UAPI
header the toolchain already ships. Q2 keeps its options; S0 does not
decide it.

## 4. The census `[source-read]`, at `4377c407e`

Every engine-path system call that reaches the data file or the log is
made in one of two device classes, `FilePageDevice`
(`src/storage/file_page_device.cpp`) and `FileLogDevice`
(`src/wal/file_log_device.cpp`); the simulator replaces both
(`MemoryPageDevice`, `include/kds/storage/memory_page_device.hpp`, whose
`WarmPage` and no-wait modes stand in for the page reader's read and the
probe, `:139-151`), never the calls. Outside the two classes, and on no
statement's path: the backup reads the data file through
`FilePageDevice::ReadPageRunFenced` (`backup.cpp:205`) but opens the live
log's segments by path to copy them (`CopyFileDurably`, `backup.cpp:443`
-> `backup_manifest.cpp:168`); the WAL archive copies a segment by path
the same way (`wal_archive.cpp:195`), compares one with `std::ifstream`
(`:38`), or hands its path to `archive_command`, a `/bin/sh` child
(`posix_spawn`, `:224`) that reads it outside the engine; restore, before
the server mounts, writes and renames a data file of its own
(`restore.cpp:99`, `:687`) and copies segments (`:647`, `:728`). FA's census (`bench/v3.5.2/results-fa-s0-census-v3.5.2-6-geec5268ae.md`)
measured holds; this one names calls and threads.

### 4.1 Threads that are not a core's

| thread | started at | what it calls |
|---|---|---|
| the page reader's, `kPageReadThreads = 4` (`page_reader.hpp:60`) | `page_reader.cpp:13`, from `expeditor.cpp:2103` (`cores = 1`) and `:2140` | `FilePageDevice::WarmPage` (`file_page_device.cpp:189-193`): a `pread` of one page into a stack buffer, the bytes dropped (DE-Q9) |
| the data file's sync | `data_syncer.cpp:12` | `FilePageDevice::Sync`, `fsync` (`file_page_device.cpp:284`), one at a time under `sync_mu_` (`data_syncer.hpp:51-54`). Its callers through `SyncNow` wait for it on a condition variable (`data_syncer.cpp:65-73`) - see §4.2 |
| the data file's writer (DZ-S2) | `data_syncer.cpp:13` | a checkpoint's staged runs, `WriteStagedRuns` (`device_page_store.cpp:2449-2450` -> `:2470-2479`), `pwrite`; with no thread running, `Post` runs the job on its caller (`data_syncer.cpp:104-116`) |
| the WAL writer | `wal/writer.cpp:15` | the stream's `SyncDevice`: `FileLogDevice::SyncTimed`, `fdatasync` per segment written since its sync (`file_log_device.cpp:999`), under the stream's `sync_mutex_` (`wal/writer.hpp:42-47`); then `NameAdopted`'s `renameat2` and directory `fsync` (`:1013` -> `:818-845`), reached only after an `AdoptPrepared`, which nothing in `src/` calls at `4377c407e`. **The reclaim** (`writer.cpp:199` -> `ReclaimDetached`, `file_log_device.cpp:1068-1168`): `unlink` of each detached segment (`:1127`), or with the pool on its `open`, `FS_IOC_FIEMAP` (`:1048`, `:104`) and `renameat2` to a pool name (`:1116`), then one directory `fsync` (`:1144` -> `:1190`); asked by core 0's checkpoint recycle (`expeditor.cpp:1441` -> `manager.cpp:153-172`, `RequestReclaim`), whose `DetachBelow` makes no I/O (`file_log_device.cpp:1029-1030`). With no writer the reclaim runs on the recycling caller (`manager.cpp:171`); the server always starts one (`expeditor.cpp:1044`) |
| the WAL preparer | `file_log_device.cpp:456`, at the first `PrepareSegment` | the next segment's body: a leftover's `unlink` (`:522`), `posix_fallocate`, `ftruncate`, header `pwrite`, `fdatasync`, zero `pwrite`s, `fsync` (`:162-222`), a pool take's `renameat2` and `unlinkat` (`:502-512`) and read-back `pread` (`ReadWhole`, `:627`) |
| backup copy and finish | `backup.cpp:187`, `:399` | copies of the data file and segments |
| the WAL archive | `wal_archive.cpp:107` | segment copies |

### 4.2 Calls a core's reactor makes

| call | where | file | blocks the core |
|---|---|---|---|
| `pread` of a missed page | `DevicePageStore::FaultIn`, `device_page_store.cpp:1248` (booked `io.page_read`, `:1225`) | data | yes, for the device's time - every miss but DE's three callers' (`page.md` §12) |
| `preadv2(RWF_NOWAIT)` probe | `FaultIn`, `:1234` -> `file_page_device.cpp:169-170` | data | no when the page is cached; "would wait" hands the page to the page reader for the three callers (`command_dispatcher.cpp:867` `AwaitPageRead`, `:1899`, `:9769`). On XFS - the host's data file system (`/`, `df -T`) - the flag can answer "would wait" for the inode lock, not the device (`known-gaps.md:2067-2069`) |
| map pages read and written | `LoadRegionIfPresent` `:181`, `:195`; `EnsureRegionResident` `:333`; `MarkHeaderlessBeforeInsert` `:505`; `StageMapsLocked` `:631`; `WriteStagedFreeMapsLocked` `:655` | data | yes |
| file growth | `EnsureCapacity` (`:251`, `:313`, `:809`) -> `posix_fallocate`/`ftruncate` (`file_page_device.cpp:262`, `:272`) | data | yes |
| a dirty victim's write | `DrainDirtyEvictionQueue` `:2547` -> `WriteBack` `:2373` | data | yes |
| `Flush`, `PersistPage`, `FlushPages`, `WriteBackPages` | `:2604`, `:2795`, `:2802`; `Expeditor::StageTrxIdCeiling` (`expeditor.cpp:1650`). `FlushPages`' callers: the checkpointer (`wal/checkpointer.cpp:366`), inside a checkpoint, a yielding system task on the cores (Estimate: on a reactor; basis: `sched.md` §4's checkpoint task, the scheduling path not traced; confidence: medium), and mount recovery (`mount_recovery.cpp:365`), before the cores serve. `Flush`'s and `PersistPage`'s callers unverified (method: their call sites) | data | yes where on a reactor |
| the log's `pwrite` | `WalStream::FlushAttempt` `stream.cpp:655`, `FlushLocked` `:696`, `SealLocked` `:482` -> `FileLogDevice::WriteAt` (`file_log_device.cpp:863`) | log | yes, into the page cache (`wal/writer.hpp:61-62`) |
| the log's sync on the reactor | `WalStream`'s own sync (`writer.hpp:44`), `EnsureDurable` (`:40-41`) | log | yes, "the one call whose whole purpose is to block" |
| **a segment roll** | the appending core, under the stream latch (`AppendLocked`, `stream.cpp:540-559` -> `Roll` `:326-334`): `SyncDevice` `:179` (every written segment's `fdatasync`), then `CreateSegmentTimed` `:209` -> `file_log_device.cpp:677-793`: a wait on the preparer's `prepare_mutex_` (`:709-714`) or, with no body built ahead, the body built inline (`BuildBody` `:758`: `unlink`, `open(O_EXCL)`, `posix_fallocate`, a whole segment of zero `pwrite`s, `fsync`), the header's `pwrite` and `fdatasync` (`:765`), `renameat2` (`:770` -> `:803`) and a directory `fsync` (`:777`) | log | yes, with every appender behind the latch |
| a device read inside an insert's map mark | `DeviceHoldsNoPage` from `MarkHeaderlessBeforeInsert` (`device_page_store.cpp:503` -> `:1429`) | data | yes |
| a data-file sync waited on | `DataSyncer::SyncNow` (`data_syncer.cpp:65-73`) from `MarkHeaderlessBeforeInsert` (`device_page_store.cpp:510`), `FlushMaps` `:702`, `PersistMaps` `:774`, `Sync` `:2626`, `PersistPage` `:2796`, `FlushPages` `:2829`; `Sync`'s callers include a client `SYNC` (`command_dispatcher.cpp:2598`) and the checkpoint anchor (`superblock_checkpoint_anchor.cpp:162`) | data | yes: the `fsync` runs on the sync thread, the caller waits on a condition variable for it |
| mount: recovery's scan and reads | `log_scanner.cpp:130`, `:148`; `WalStream::Open` `stream.cpp:94`, `ScrubTail` `:289`, `:318`; `FileLogDevice::Open`'s removal of pooled bodies and directory `fsync` (`file_log_device.cpp:438-446`) | log | before the cores serve |

### 4.3 What the census reads for this order

- **One consumer moves under S2, and it is the only read a thread makes
  for a core.** The page reader's `WarmPage` is the whole of DE's path; the
  three callers park on its ticket. Q4 (a)'s scope is that one site.
- **Every other reactor read and write of the data file blocks its
  core**, as `page.md` §12 states; §7 keeps them out of this order.
- **The log's and the data file's syncs leave the reactor by thread only
  in part** (WAL writer, data syncer, preparer): a segment roll syncs,
  creates and renames on the appending core under the stream latch, and a
  `SyncNow` caller waits on its core for the sync thread's `fsync` (§4.2).
  §7 keeps all of them out of this order.
- **Phase 5 is still a comment** (`scheduler.cpp:507-509`) and phase 1
  drains socket readiness only (`io_backend.hpp:8-16`); the order's §1
  anchors all hold at `4377c407e`.

## 5. What S0 leaves for the next stages

- `[design]` H1 stands, so under Q3 (a)'s fall-back R4's B-thread would
  be the backend a default container runs, not a test backend; B-ring, if
  built (Q6), runs where a host or a container policy allows
  `io_uring_setup`, and Q3's probe at start is what finds that out. The
  three refusal codes S0 read (`ENOSYS`, `EPERM` from seccomp; `EACCES`,
  inferred to be SELinux's) are what that probe meets.
- S1's spike runs on the host only: the container gates refuse the ring.
- No engine code, no build input, no `kSuperBlockVersion` move.
