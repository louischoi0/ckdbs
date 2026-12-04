# IO-AC-001-S0 - the census: the kernel's atomic write at the host's version, the data file's stack, the images' share of the log, and every reader of an image

Work order `instructions/v3.6.0/workorder-io-ac-001-page-written-whole.md`
§6 S0. Written by CLA on `wf-io-ac-001` at `324066468`
(`v3.6.9-6-g324066468`), 2026-12-04 UTC. **No engine code.** The one file
added beside this census is a standalone probe
(`bench/io_ac_001_atomic_probe.cpp`, not in `CMakeLists.txt`, linked into
nothing); its output is archived at
`bench/v3.6.9/archive/io-ac-001-s0-v3.6.9-6-g324066468/`.

Tags: `[source-read]` read in the tree at `324066468` or in the kernel at
the host's version, with `path:line`; `[measured]` run on this host, with
its file; `[design]` CLA's; `[assumed]` unverified.

**In one line**: on this host the *file* reports an atomic write unit that
covers a page and the *device* reports none. XFS, with reflink on, completes
an atomic write by writing out of place and remapping the range in its own
log; `statx` reads `atomic_write_unit_min` 4,096 and `_max` 4,194,304 on the
data file's file system, `_max_opt` (the hardware limit) 0, and the NVMe
drive and its device-mapper volume report 0 in every atomic limit. **H1
holds by its letter and is refuted for the device.** The images are 7.5 to
19 % of the log on scenario 5 and 96 % of it in DH's pool-pressure cell
(verbatim): **H2 holds** against its 5 % bar; whether those bytes move the
commit's sync is a separate reading, and on scenario 5 at the default
interval removing them moved throughput at most 4 % past an A/A pair that is
itself 32 % apart, on one run: not readable.

## 1. Corrections to the order

- **The order names the census `instructions/v3.2.0/io-ac-001-s0-census.md`**
  (§6 S0) and the paper `instructions/v3.2.0/io-ac-001-s1-paper.md`. The
  order and every sibling census are under `instructions/v3.6.0/`; this file
  is there, and §6 is corrected to match.
- **§0's premise is wrong in one respect** `[source-read]` `[measured]`:
  "it exists only for direct I/O ... and only on devices that report the
  unit". On XFS with reflink the file system reports a unit with no device
  support at all (§2.3), by a copy-on-write it performs itself. The order's
  C1 condition "the unit read from the file at mount covers `kPageSize`"
  (§2) is therefore met on this host by a guarantee that is the file
  system's journal, not the device's write. S1 has to say which the
  engine would accept (§6 below).

## 2. The kernel at the host's version `[source-read]`

Host kernel `7.3.6-300.fc45.x86_64` (`uname -r`). Read from the stable tree
at tag `v7.3.6` (git.kernel.org, `plain/<path>?h=v7.3.6`, fetched
2026-12-04 into a scratch directory, not into this tree) and from the
installed headers `/usr/src/kernels/7.3.6-300.fc45.x86_64/include/linux/blkdev.h`.
Fedora's patches on top of `v7.3.6` were not read `[assumed]` not to touch
these paths.

### 2.1 The system call

- `fs/read_write.c:1806-1823`, `generic_atomic_write_valid`: an atomic write
  is refused `EINVAL` unless the iterator is a single user buffer
  (`iter_is_ubuf` - one `iovec`), its length is a power of two and its
  offset is aligned to its length; and `EOPNOTSUPP` unless the descriptor
  is direct (`IOCB_DIRECT`). **A buffered atomic write does not exist** at
  this version.
- The engine places page `p` at byte `p * kPageSize`
  (`src/storage/file_page_device.cpp:39-41`), so **every page is naturally
  aligned for an 8 KiB atomic write**. A coalesced run of `n` pages
  (`file_page_device.cpp:137-147`, one `pwrite`) is an atomic write only
  where `n` is a power of two and the run starts at a multiple of
  `n * 8 KiB`; C1's "a run split so that no write exceeds the unit" must
  also split by alignment and by power of two, or write page by page.

### 2.2 The block layer and the NVMe driver

- `block/blk-settings.c:276-340`, `blk_validate_atomic_write_limits`: a
  queue advertises atomic writes only with `BLK_FEAT_ATOMIC_WRITES` set and
  a non-zero hardware maximum; every other case sets the four exposed
  limits (`atomic_write_unit_min/max`, `_max_sectors`, `_boundary`) to 0.
  `blk_atomic_writes_update_limits` (`:237-253`) caps the unit by the
  largest bio the queue guarantees.
- `drivers/nvme/host/core.c:2043-2074`, `nvme_configure_atomic_write`: the
  unit is `(1 + NAWUPF) * LBA` where the namespace reports `NSFEAT` atomics
  and a non-zero `NAWUPF`; else one LBA. **A controller-wide `AWUPF` is
  ignored** (`:2062-2064`, "AWUPF ignored, only NAWUPF accepted"). A
  namespace reporting a non-zero `NABO` (boundary offset) returns before
  the feature bit is set (`:2051-2052`), so the queue reports 0.
- `core.c:2133-2139`: the physical block size is capped at the atomic unit,
  "Linux filesystems assume writing a single physical block is an atomic
  operation".
- `core.c:985-1010`: "NVMe does not support a dedicated command to issue an
  atomic write. A write which does adhere to the device atomic limits will
  silently be executed non-atomically" - the driver only refuses a request
  outside the limits; **the guarantee is the device's report of NAWUPF, not
  anything the kernel checks on the medium.** That is the order's case "a
  device that reports what it does not do" (§2), and the kernel offers no
  defence against it.
- `block/blk-settings.c:663-763`: a stacked device (device-mapper) carries
  the bottom device's limits through `blk_stack_atomic_writes_*`; a bottom
  device with none gives the stack none.

### 2.3 XFS

- `fs/xfs/xfs_mount.h:487-490`: `xfs_can_sw_atomic_write` is
  `xfs_has_reflink(mp)`. `fs/xfs/xfs_inode.h:363-377`: an inode can write
  atomically in hardware when its buffer target's `bt_awu_max > 0` (the
  device's unit), in software when the file system has reflink; neither on
  DAX.
- `fs/xfs/xfs_iops.c:601-678`: `statx` reports `unit_min` = the block size
  (4,096) where either path exists; `unit_max` = the software path's limit
  (`m_groups[AG].awu_max`, `xfs_mount.c:709-724`: the smallest of the
  log's per-transaction limit, the reflink's per-ioend limit and the
  allocation group) where reflink is on, else the block size where the
  device covers it, else 0; `unit_max_opt` = the hardware limit, reported
  only above one block.
- `fs/xfs/xfs_file.c:796-866`, `xfs_file_dio_write_atomic`: a write no
  larger than the device's unit goes as `REQ_ATOMIC` to the device; a
  larger one, or one the device path refuses `ENOPROTOOPT` (spanning
  extents, misaligned blocks), **goes through the copy-on-write path**:
  the data is written to newly allocated blocks (the CoW fork) and the
  file's mapping is switched to them in one log transaction
  (`xfs_reflink_end_atomic_cow`, `xfs_file.c:657`). A crash before that
  transaction is durable leaves the old blocks mapped, after it the new:
  whole or not at all, provided the device honours the flush and FUA that
  XFS's log relies on - the same premise the engine's own log already
  rests on. `xfs_file.c:1168-1176`: an atomic write outside `[unit_min,
  unit_max]` is refused `EINVAL` before `generic_atomic_write_valid`.
- `xfs_file.c:1779-1780`: a file is opened able to write atomically
  (`FMODE_CAN_ATOMIC_WRITE`) whenever `unit_min > 0`.

## 3. The host's data-file stack `[measured]`

Read 2026-12-04 04:00-04:07 UTC. The engine's data file in every bench
method but `DEV-FIXED` lives on this stack (`CLAUDE.md`, the drive note).

| layer | what it reports | source |
|---|---|---|
| drive | `nvme0n1`, Sandisk Optimus 5100 500GB, firmware `3530M0WD`; LBA 512 B, physical 512 B, `max_hw_sectors_kb` 512 | `/sys/class/nvme/nvme0/{model,firmware_rev}`, `/sys/block/nvme0n1/queue/*` |
| drive's atomic limits | `atomic_write_unit_min_bytes` 0, `_unit_max_bytes` 0, `_max_bytes` 0, `_boundary_bytes` 0 | `/sys/block/nvme0n1/queue/atomic_write_*` |
| why 0 | **unverified**: `NSFEAT`, `NAWUPF`, `NABO` and `AWUPF` need `nvme id-ns`/`id-ctrl` on `/dev/nvme0`, which is root's (`crw------- root`); the session has no root (a privileged command is refused under auto gate). Estimate: the namespace reports `NABO` != 0 (basis: §2.2 leaves 0 only through `NABO` or a failed validation; the boot's kernel log holds no `WARNING` and no "AWUPF ignored" line; with `NABO` 0 the driver would report one LBA, 512, not 0; confidence: medium). Either way the device's unit could be at most what it reports, and it reports no unit covering 8 KiB | `journalctl -k -b` |
| multipath | `nvme_core.multipath = Y`, one path, no `nvme0c0n1` node exposed | `/sys/module/nvme_core/parameters/multipath`, `/sys/class/block/` |
| volume | `dm-0` `fedora-root` (LVM linear over `nvme0n1p3`): every atomic limit 0 | `/sys/block/dm-0/queue/atomic_write_*` |
| file system | XFS, block 4,096, sector 512, **`reflink=1`**, `rmapbt=1`, internal log | `xfs_info /`, `findmnt` |
| the file (`statx`) | `STATX_WRITE_ATOMIC` answered, `STATX_ATTR_WRITE_ATOMIC` set, **`unit_min` 4,096, `unit_max` 4,194,304, `unit_max_opt` 0**, `segments_max` 1; `dio_mem_align` 512, `dio_offset_align` 512 | probe, `probe-xfs.txt` |

**What the probe's writes did** (`bench/io_ac_001_atomic_probe.cpp`, built
`g++ -std=c++20 -O2 -fno-exceptions` under `mlock build`, binary
`$HOME/bench-runs/io-ac-001/bin/atomic_probe` sha256 `2a3a4079e902eb33...`;
run under `mlock build` on a 1 MiB file in `$HOME/bench-runs/io-ac-001/xfs/`,
removed after):

| write on a direct descriptor | XFS | tmpfs (`/dev/shm`) |
|---|---|---|
| plain 8 KiB at 8 KiB | ok | ok |
| `RWF_ATOMIC` 8 KiB at 8 KiB (one page, as `PageOffset` places it) | **ok** | `EOPNOTSUPP` |
| `RWF_ATOMIC` 4 KiB at 4 KiB, 16 KiB at 16 KiB, 32 KiB at 32 KiB | ok | `EOPNOTSUPP` |
| `RWF_ATOMIC` 8 KiB at 4 KiB (misaligned) | `EINVAL` | `EOPNOTSUPP` |
| `RWF_ATOMIC` 24 KiB at 48 KiB (not a power of two) | `EINVAL` | `EOPNOTSUPP` |
| `RWF_ATOMIC` 8 KiB in two 4 KiB `iovec`s | `EINVAL` | `EOPNOTSUPP` |
| `RWF_ATOMIC` 8 KiB past the end of the file | ok (extends it) | `EOPNOTSUPP` |
| 64 `RWF_ATOMIC` 8 KiB writes to adjacent pages, `fdatasync` | 0 refused; the file's extents 4 before, 6 after | 64 refused |
| `RWF_ATOMIC` 8 KiB on a **buffered** descriptor | `EOPNOTSUPP` | `EOPNOTSUPP` |

Read from it:

- **Today the engine cannot issue an atomic write at all**: its data file is
  buffered (`file_page_device.cpp`, no `O_DIRECT`; IO-AB-001 is unbuilt),
  and a buffered atomic write is refused `EOPNOTSUPP` (§2.1, measured).
  R2's first condition fails on every host until IO-AB-001.
- **The XFS path is copy-on-write** (`unit_max_opt` 0: no hardware
  offload): every atomic page write allocates a block run, writes it and
  remaps the range in an XFS log transaction. Its price against a plain
  direct write is S3's (H4) and not read here. 64 adjacent pages written
  in one burst left 6 extents, so the allocator placed them together; a
  random write-out over a long run may fragment the file, which a direct
  read of a run (IO-AB-001) would then pay. **Unverified**: the extent
  count after a long random write-out; method: S3's cell with `FIEMAP`
  read before and after.
- **tmpfs has neither path**: `DEV-TMPFS` and any `/dev/shm` data file can
  never hold the guarantee. `DEV-FIXED` (`null_blk` with XFS) was not
  read; on XFS with reflink it would take the software path whatever
  `null_blk` reports (§2.3) `[source-read]`, unverified on the host.

### H1 - verdict

**[verified] H1 holds by its letter, at the file**: `statx` on the data
file's file system reports `unit_min` 4,096 and `unit_max` 4,194,304, which
covers 8 KiB, and an 8 KiB atomic write at a page's offset is taken.
**[refuted] at the device**: the drive and its volume report no unit, so
the guarantee on this host is XFS's out-of-place write and its log, not
the device's. The order's refutation clause ("S0's `statx` and the queue's
limits report none or a smaller one") reads the two as one; on this host
they disagree, and §6 hands S1 the question of which one counts.

## 4. The images' share of the log `[measured]`, quoted

H2's bar is "under 5 % of bytes" `[PROPOSED]` (R8). **No fresh cell was run
for this stage**: WAL-AD-001's S0 and S1 cells were measured on
2026-12-04 at `906f9f021`, and between `906f9f021` and this stage's
`324066468` no build input changed (`git diff --stat`: `bench/`, `docs/`,
`instructions/`, three Python drivers under `tools/`). Those cells are the
order's "one fresh scenario cell", fourteen of them, at this tree's
engine. This substitution is CLA's, adopted under auto gate (runner run
1796357029877), recorded in the order's §9 and `raft-marks-2026-12-04.md`
§8. The S0 rows below are the base arm's only (WAL-AD-001-S0's spike arm
ran a patched binary, not this tree's engine). FY's close file
(`bench/v3.5.3/results-fy-close-v3.5.3-289-g933b34aa0.md`) carries no
write-fetch image figure: its saving is the split's record (reader 2 in
§5), out of C1's reach.

| source | method | cell | image bytes | share of the log | note |
|---|---|---|---|---|---|
| `bench/v3.6.9/results-wal-ad-001-s0-v3.6.9-2-g906f9f021.md` | `DEV-TMPFS` | scenario 5, `group`, 1 core | 405 to 411 B a commit | 7.5 to 7.6 % | 3 runs a cell, base arm; 100 % of the image bytes re-armed by the checkpoint's writeback copy |
| same | `DEV-TMPFS` | scenario 5, `group`, 4 cores | 508 to 525 B a commit | 9.2 to 9.5 % | |
| `bench/v3.6.9/results-wal-ad-001-s1-v3.6.9-3-gd00c1f838.md` | `DEV-GATED` | scenario 5, `group`, 1 core, 5 s interval | 577, 601 B a commit | 10.4, 10.7 % | one run a cell, A/A pair |
| same | `DEV-GATED` | 4 cores, 5 s | 792, 851 B a commit | 13.6, 14.5 % | |
| same | `DEV-GATED` | 1 and 4 cores, interval 0 (no cadence) | 0 B | 0 % | the no-image arm of scenario 5 with the working set in the pool |
| `bench/v3.6.2/results-ga-close-v3.6.2-13-g7e8e60776.md` | (GA's) | scenario 5, `group`/`strict`, 1 and 4 cores, arm B | 821 to 1,145 B a commit | 15 to 19 % | every image kind (10 and 35) |
| `bench/v3.4.15/results-dh-close-v3.4.15-5-g22818e44.md` | (DH's, partial run) | update under pool pressure, 1 core (`m3`), arm B3 (images verbatim) | 6,659 B a statement | 96 % (of 6,909) | 0.81 images a statement; A0 (no images) 249 B a statement |

Methods differ across rows; no figure is compared across them, only each
against the 5 % bar.

**Do these bytes move a commit's sync?** `[source-read]` the write fetch
appends the image inside the statement that writes the page, before that
transaction's commit record (`docs/spec/wal.md` §10, "the write fetch
pays it"), so the sync that makes the commit durable carries it. Estimate:
the images' share of the bytes a commit's sync carries equals their share
of the log (basis: every image is appended on a writing transaction's path
before its commit record; confidence: medium; no counter separates the
bytes a sync carries by kind).
Two readings bound the effect:

- **Working set in the pool (scenario 5)**: WAL-AD-001-S1 took 83 to 85 %
  of the image bytes off by a 30 s interval and the interval-0 cell took
  all of them off; throughput and `commit.wal_flush` sat inside or just
  outside the A/A pair (4 cores: 4,654 and 3,523 commits/s A/A against
  4,833 at 30 s and 4,828 at 0; one run a cell). At one core the
  interval-0 cell sits inside the A/A pair (2,441 commits/s against 2,421
  to 2,494; `commit.wal_flush` mean 708 us against 319 to 752). At four
  cores it sits just outside on the faster side (4,828 against 4,654 at
  the pair's top, +3.7 %; 833 us against 904 at its bottom), on one run,
  where the A/A pair itself differs by 32 % in throughput: no direction is
  readable.
- **Pool pressure (DH's `m3`)**: A0, no images, ran 3,585 statements/s
  against B (packed) 2,887 (mean of two rounds, 2,843 and 2,930) and B3
  (verbatim) 2,547 (A0 and B3 one round each): the
  no-image arm 24 % above the packed engine. That gap includes the image's
  CPU and the log's bytes together; DH did not separate them.

### H2 - verdict

**[verified] H2 holds against its bar**: 7.5 to 19 % on scenario 5 across
three methods, 96 % under pool pressure verbatim. That the bytes are
"large enough to move a commit's sync" reads true where the pool is under
pressure (DH, 24 %) and is **not shown** on scenario 5 with the working
set in the pool (WAL-AD-001-S1's interval-0 cells: inside the A/A pair at
one core, 3.7 % past it at four on one run, against a pair 32 % apart).
H6 (S4) inherits this: a C1 gain on scenario 5 at the default interval is
not expected to read outside the spread; a cell under pool pressure is
where it would.

## 5. Every reader of an image `[source-read]` at `324066468`

The writer side (who logs an image) is §1 of the order and is not repeated;
`src/wal/manager.cpp:614-615` appends the write fetch's.

| # | reader | where | what it does with an image |
|---|---|---|---|
| 1 | **mount redo** | `src/wal/redo.cpp:552-569` (decode full and packed), `:429` (`heals` = an image or `PAGE_INIT`), `:432-445` (a page failing its checksum is poisoned unless the record heals; a healing record goes through `PageStore::CreateOverTorn`), `:475-478` (a poisoned page's ordinary records are skipped), `:634-638` (a page still poisoned at the end refuses the mount `Corruption`) | heals a torn page of a logged class; also an ordinary page-LSN-gated image laid over an untorn one |
| 2 | **a split's pages at redo** | `redo.cpp:579` (`DecodeSplitPages`, kinds 30, 37) | laid as images; a record of work, not of protection - out of C1's reach (order §7) |
| 3 | **`PAGE_INIT` at redo** | `redo.cpp:429` | heals as an image does; a record of work - out of reach |
| 4 | **a backup's log check (B9b)** | `src/server/restore.cpp:336-357` (`VerifyBackupLog` gathers `whole_in_log`: kinds 10, 35, `PAGE_INIT`, the pages of 30 and 37), `:139-156` (`WalkDataFile`: a page failing its checksum passes only if it is in `whole_in_log`), reached by `VerifyDataFilePages` (`:278`) and `ForgetUnwrittenPages` (`:228`). Callers: a backup's STOP, path B's copy and a snapshot's alike (`src/server/backup.cpp:451-466`, the passed pages written to the manifest's `torn_pages`); a restore's layout (`restore.cpp:550-551`, `:679`); `src/server/main.cpp:413-426` (`--verify-backup`); `main.cpp:516` (`CheckTornPagesHealed` after the restore's mount) | lets a torn copied page into a backup or a restore's layout because the backup's log rebuilds it |
| 5 | **a restore's mount** | reader 1 over the backup's log `[start, stop]` (`docs/spec/backup.md` B9b, "the restore's mount heals each") | heals the pages reader 4 passed |
| 6 | **point-in-time recovery** | reader 1 to a stop LSN or time (`backup.md`) | as 5, over the archive's window |
| 7 | **an incremental chain (B16)** | `MustCopyPage` (`backup.md` B16) reads a page's CRC32C and `page_lsn` against the parent's, not the log; its restore is reader 5 | reads no image directly; the image's stamp raises a page's `page_lsn` (and lowers its recLSN, `wal.md` §10), which B16's test reads (corrected at S1) |
| 8 | **counters** | `src/server/command_dispatcher.cpp:2984-2985` (`sys.meta` `wal_image_*`, `wal_packed_image_*`) | counts and bytes; observability, no correctness |
| - | **a server copy (path B)** | `backup.md` B5 | its copier reads no image: the fence keeps the engine's writes from tearing a copied page. Its STOP check is reader 4 all the same (`backup.cpp:451-466`), so a page torn by anything else passes where the log holds it whole. B5's "its checks still refuse a torn copied page" reads against B9b and the code; S1 should name which is the contract |

Readers 1, 4, 5 and 6 are the four whose answer depends on a write fetch's
image being in range; 7 depends on its stamp. They are H3's list for S1.
Reader 1's refusal (a page poisoned to the end) is R5's machinery and
stays in every mode.

## 6. What S0 hands S1

- **Which guarantee counts** `[design]`: the device's (`REQ_ATOMIC`,
  `statx` `unit_max_opt` > 0 or the queue's `atomic_write_unit_max_bytes`)
  or the file system's (XFS copy-on-write, `unit_max` with `unit_max_opt`
  0). The second rests on XFS's log and the device's flush, as the engine's
  own log does; the first rests on the device's report, which the kernel
  does not check (§2.2). CLA's reading for S1: the file system's is the
  stronger of the two on this host and the costlier (an allocation and a
  log transaction a page); R2's "the unit read from the file at mount" as
  written accepts both. Q2's report should name which one a mount read.
- **A volume that moves** gets a sharper form: a data file copied off XFS
  with reflink onto ext4, tmpfs or XFS without reflink loses the unit
  even on the same device.
- **The mount's own writes** (DB-R2) can be atomic only once the data file
  is direct; until IO-AB-001 nothing is (§3).
- **Readers 1, 4, 5, 6 and 7** (§5) are H3's.
- **H6's cell**: a pool-pressure cell, not scenario 5 at the default
  interval (§4).

## 7. What was not done

- The device's identify fields (`NAWUPF`, `NABO`, `AWUPF`, `NSFEAT`) were
  not read: no root. Method: `nvme id-ns /dev/nvme0n1 -H` and `nvme id-ctrl
  /dev/nvme0 -H` as root.
- `DEV-FIXED`'s stack (`null_blk` with XFS) was not probed; its rig is
  unverified on the host (WAL-AB-002-S0).
- Fedora's kernel patches over `v7.3.6` were not read.
- No timing of an atomic write (S3, H4); no power-loss cell (S3, H5).
