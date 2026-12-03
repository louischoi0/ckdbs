# Work order IO-AB-001 - the data file opened direct: the pool the one cache of a page, a miss priced at the device's time before anything is built, and a read that lands in memory the engine owns

Status: **WRITTEN 2026-12-03, not opened** (`raft-marks-2026-12-03.md` §2),
on the operator's words, each given in Korean and rendered here: *"What
direction should kdbs take?"*; then, to CLA's answer, which proposed four
steps - the log written direct, a completion queue in the reactor, the data
file opened direct, the device's atomic write - *"Write the milestones for
steps 1 to 4, one milestone each."* This is step 3. Written by CLA in a
claude.ai session on `direct-io-orders-and-document-ids`, a branch of the
session's clone, from `34c31605` (`origin/dev`), documents only. **Nothing
was built, run or measured.** §1 is read in the tree at `34c31605`; every
figure is quoted from the file named beside it.

Named under `docs/rules/rule-document-ids.md`. Inside this file `S0`, `R1`,
`Q1` are `IO-AB-001-S0`, `-R1`, `-Q1`.

**Measurement first, then a proof, then the build.** S1 prices the miss
with the tree as it is; S2 proves where a read lands before any code.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `34c31605`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `docs/spec/page.md` §4, §8, §9, §12, §13, §14;
`include/kds/storage/file_page_device.hpp:36-38`;
`include/kds/storage/device_page_store.hpp:1657-1664` (the slot's stride);
`include/kds/storage/page_reader.hpp` (DE-Q9);
`instructions/v3.4.0/workorder-de-page-read-off-the-reactor.md` DE-Q4,
DE-Q9; `instructions/v3.4.0/workorder-dm-leaf-upper-bound.md` (the cut
"real-device regime"); `docs/spec/eviction.md`; `docs/spec/backup.md`;
`docs/inflight/known-gaps.md` KG-508 and the page reader's entries;
`workorder-io-aa-001-completion-queue.md`; `workorder-wal-aa-001-log-written-direct.md`
R4.

## 0. What IO-AB-001 is

`[source-read]` The engine has a pool of its own - "one pool for the
instance, `buffer_pool_frames` required and a hard ceiling" (`CLAUDE.md`,
Buffer-pool eviction) - and reads and writes the data file through the
operating system's cache as well: "There is no O_DIRECT" (`page.md` §9);
"the file is opened `O_RDWR | O_CREAT | O_CLOEXEC` ... Nothing in this
class's shape blocks it later" (`file_page_device.hpp:36-38`). So a page
the pool holds is, as a rule, held twice, and a page the pool evicted is
often still one copy away.

Three things in the tree rest on that second copy:

- **DE's miss.** The page reader "leaves the page there and the
  statement's next fetch copies it"; "`O_DIRECT` is not built, and with it
  this path would leave nothing behind" (`known-gaps.md`; `page.md` §12).
- **The measurements.** "A miss took 3.5 us" where the cache answered
  (`instructions/v3.4.0/workorder-dm-leaf-upper-bound.md`), against a device probe's p50 of
  46.6 to 48.1 us (`bench/v3.5.0/results-dt-s0-premise-v3.4.17-150-g60dc593af.md`)
  and 89.4 us (`bench/v3.5.2/results-fa-s0-census-v3.5.2-6-geec5268ae.md`);
  DM cut "the real-device regime without a cgroup" as needing `O_DIRECT`.
- **A restart.** A page the pool lost at shutdown is in the operating
  system's cache at the next mount.

DE-Q4 (a) deferred the question in these words: "worth asking only after
a miss no longer stops a core". **IO-AB-001 asks it**: what a direct data
file gains (memory held once, a write-out and a sync the engine alone
times, a miss whose cost is the same on every host) and what it exposes
(every miss at the device's time, on every reader that still blocks its
core).

**What IO-AB-001 is for, in one line**: the pool becomes the one cache of
a page, behind a mode that is measured against the buffered file before
it becomes the default.

## 1. The tree as read `[source-read]`, at `34c31605`

- **Open**: `src/storage/file_page_device.cpp:60`, no `O_DIRECT`.
- **Reads**: `pread` at `page_id * kPageSize` (`ReadAt`); the no-wait
  probe is `preadv2` with `RWF_NOWAIT` (`:169-170`). `kPageSize` is 8192
  (`include/kds/base/common.hpp:15`).
- **Writes**: `pwrite` (`:139`); the data file's sync is `fsync`
  (`:284`), made by the instance's sync thread (`sched.md` §9).
- **Growth**: `posix_fallocate`, then `ftruncate` where it is needed
  (`:262`, `:272`).
- **A frame is not block-aligned, on a measurement.** A slot is "a page
  and one cache line": `kSlotStride = kPageSize + 64`
  (`device_page_store.hpp:1664`), because pages at an exact 8 KiB stride
  cost 33.5 ns a hit against 23 ns (`:1657-1663`, BE's close). A chunk is
  one `make_unique_for_overwrite<std::byte[]>` (`src/storage/device_page_store.cpp:1029`).
  So slot `i`'s page begins `64 * i` bytes off any block boundary, and a
  direct read cannot be made into it.
- **Write-out already copies**: "a coalesced write-out run is still a
  bounded copy into scratch" (`page.md` §9).
- **Who reads the device**: `device_page_store.cpp`, `backup.cpp`,
  `restore.cpp`, the memory device for the simulator
  (`grep ReadPage\|WritePageRun src`); S0 lists every buffer each passes.
- **Who blocks its core on a read** is `page.md` §12's list: a write and
  its read phase, a locking read, a walk's inner fetches, an undo chain,
  recovery, every background task.

## 2. The candidates `[design]`

**C1 - the mode.** The data file opened `O_DIRECT`; every buffer handed to
the device block-aligned in address, offset and length (the block size
read as WAL-AA-001's R4 reads it).

**C2 - where a read lands.** Three shapes, S2 proves one:

- (a) **aligned scratch, then a copy into the frame.** The request reads
  into a block-aligned buffer the asker owns; at completion the asker's
  core copies 8 KiB into the reserved slot and publishes it. The slot's
  stride stays (BE's 23 ns); a miss gains one page copy beside a device
  read.
- (b) **the frame itself**, the chunk re-laid so a page is block-aligned.
  It gives the copy back and takes BE's stride away, or pays memory to
  keep both.
- (c) **a slot stride that is a block multiple and still breaks the
  aliasing**, where the device's block is 512 bytes; not general.

**C3 - the miss with no second copy.** `ReadPageNoWait` has nothing to
find: under the mode every miss of DE's three callers parks and is read
through IO-AA-001's seam into C2's buffer, then published by the asker's
own core. Every other reader blocks for the device's time, as `page.md`
§12 already says it does - but now always.

**C4 - write-out.** The scratch run aligned; the sync still made, by the
same thread, for what the file system owes.

**What it does not propose**: read-ahead, a warm-up at mount, converting a
blocking reader, a pool that sizes itself, or any change to the page's
format or checksum.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | With the tree as it is and the operating system's cache held away (a memory cap, as DE's and DM's rigs applied), a read cell whose data exceeds the pool pays the device's p50 a miss on every blocking reader, and the cells it moves are named | S1 finds no scenario cell outside its spread; the exposure is then smaller than §0 says |
| H2 | At equal memory given to the instance - the pool raised by what the operating system's cache held - the direct mode misses less and reads faster on those cells | S5's cells read inside the spread or worse |
| H3 | The log's syncs that begin beside a data-file sync (KG-508's class, 16.4 to 262 ms, 16 to 21 % of the two spans) shorten when the data file's write-out is direct | S5's counter shows the class at its share |
| H4 `[quiet-wrong]` | **No reader ever sees a page's bytes before its asker's core has published them, and a page has one image outside the device** (DE-Q9, restated for a read that lands in engine memory) | S2's proof finds an interleaving - a cancelled asker, a timed-out park, an eviction of the reserved slot, recovery's synchronous caller, `cores = 1` - in which a second image or an unpublished read exists |
| H5 | A resident workload - no miss - reads inside the floor in either mode, at `cores` 1 and 4 | any such cell reads above A |
| H6 | C2 (a)'s copy is under 1 % of a miss's time on the measuring host's device | S1's probe reads the copy above it; (b) is then priced |
| H7 | A restart's time to its steady rate is longer in the direct mode, by an amount the manual can state | not measured |

## 4. Rules

- **R1. Price the exposure before building** (H1): S1 runs on the opening
  commit, with no engine change.
- **R2. One image, published by the asker's core** (H4). The proof comes
  before the code and names who publishes in each of DE-Q9's cases; the
  simulator pins each.
- **R3. The mode is one mount's, said plainly.** Fixed at open, read in a
  `sys` view; a file system that refuses it is buffered, said once at
  `warn` (WAL-AA-001's R5), unless the operator's key demands the mode,
  in which case the mount is refused by name.
- **R4. Alignment is enforced where the simulator can see it.** The
  memory device refuses a misaligned buffer, offset or length when it
  stands in for a direct file, so no caller is found only on a real disk.
- **R5. No format moves**: page, checksum, superblock, log.
- **R6. A torn page is healed as today.** A direct write tears as a
  buffered one does; DB's images, the checksum and recovery are untouched
  (IO-AC-001 is the order that asks more).
- **R7. `buffer_pool_frames` stays required and a hard ceiling.** The
  order changes what the manual says the number should be, not who sets
  it.
- **R8. Every reader that blocks its core is listed and priced, and none
  is converted here.** A cell that regresses past the bar because of one
  is a finding, and its conversion a follow-up order.
- **R9. BE's stride is not given up on an argument.** A change to
  `kSlotStride` needs BE's measurement repeated (Guideline 2).
- **R10. A backup's server copy and a restore read and write the file
  correctly in either mode**; S0 says through which descriptor.
- **R11. Zero overhead at one core.**

## 5. Items for the operator (IO-AB-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1 - a census and the exposure priced on the tree as it is - then a stop | (b) through S2's proof; (c) whole, once IO-AA-001's S2 has landed | |
| Q1 | How the mode is chosen while the order is open. | a boot key, `buffered` by default, `direct` built and measured beside it; the default is Q6's | (b) direct at once wherever the file system allows; (c) no key, a build option | |
| Q2 `[quiet-wrong]` | Where a read lands and who publishes it (H4, R2). | the operator's own mark, on S2's proof; CLA will propose C2 (a) | - | |
| Q3 | The readers that block their core. | stay as they are, priced (R8) | (b) the write's read phase converted in this order | |
| Q4 | Read-ahead for a walk. | none here; S5 reads the walk cells, and a regression past the bar is `IO-AB-002`'s | (b) built here | |
| Q5 | A warm-up at mount. | none; H7 measured and written in the manual | (b) the pool's page ids kept at a clean shutdown and read back | |
| Q6 | The bar for `direct` as the default. | at the pool size the manual then advises, no scenario cell worse outside its spread and the weighted reading (read 45, update 25, insert 20, delete 10) better outside it; otherwise the key stays `buffered` and the close says why | (b) the operator decides on the figures, no bar | |
| Q7 | Growth under the mode. | as today - reserved by `posix_fallocate` - with S0 reading what a direct write into a reserved, unwritten extent costs | (b) new extents zero-written before use | |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census, no engine code. Every buffer handed to `PageDevice`, by caller, with its alignment; every reader that can block its core, with its count on the scenario cells; the file system's and device's direct-I/O alignment; what the suite's directories and the image do with `O_DIRECT`; how a backup and a restore open the file | `instructions/v3.2.0/io-ab-001-s0-census.md` |
| **S1** | the exposure, on the opening commit: the scenario read and write cells with the operating system's cache capped, against uncapped; the device probe; an 8 KiB copy's time. H1, H6 answered; a stop | `bench/<version>/results-io-ab-001-s1-<describe>.md` |
| **S2** | the proof of H4 and the design of C2 and C3 on paper. A stop for Q2 | `instructions/v3.2.0/io-ab-001-s2-proof.md` |
| **S3** | alignment with no behaviour changed: every device caller's buffer, the write-out's scratch, the memory device's refusal (R4); the file still buffered; the suite and the sim corpus | code |
| **S4** | the mode: the open, the key, the miss through IO-AA-001's seam landing as Q2 marked, the fallback and the refusal (R3); cells for each of S2's interleavings | code; `page.md` §9, §12, §13 |
| **S5** | the grid: both modes at equal instance memory, `cores` 1, 4, 8, interleaved, the last run with ASH; the restart; the log's syncs beside the data file's. H2, H3, H5, H7 answered | `bench/<version>/results-io-ab-001-s5-<describe>.md` |
| **S6** | the close: the default (Q6), the manual's pool-size advice, `file_page_device.hpp:36-38` and `known-gaps.md` restated | specs, `manual/server/`, `known-gaps.md` |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1},
{S2, S3}, {S4, S5}, the close.

## 7. What IO-AB-001 does not do

- Build the request seam (IO-AA-001) or touch the log's device
  (WAL-AA-001).
- Drop, shrink or switch off a page image (IO-AC-001).
- Convert a blocking reader, add read-ahead or a warm-up (Q3 to Q5).
- Change the eviction policy, the pool's ceiling or a page's layout.

## 8. What must be met first, and what waits for it

- Nothing blocks S0, S1 and S2.
- **S4 waits for IO-AA-001's S2** - the seam and a backend - not for its
  kernel queue.
- IO-AC-001's build waits for this order's S4.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-03

Written on `direct-io-orders-and-document-ids` from `34c31605`, documents
only. §1 read at `34c31605`; the figures in §0 are quoted from the files
named and were not re-run.
