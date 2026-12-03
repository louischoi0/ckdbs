# Work order WAL-AA-001 - the log written direct and write-through: a flush that is durable when its write returns, with no cache flush behind it

Status: **WRITTEN 2026-12-03, not opened** (`raft-marks-2026-12-03.md` §2),
on the operator's words, each given in Korean and rendered here: *"Compare
and analyse direct writes on Linux, database by database"*; *"What
direction should kdbs take?"*; then, to CLA's answer, which proposed four
steps - the log written direct, a completion queue in the reactor, the data
file opened direct, the device's atomic write - *"Write the milestones for
steps 1 to 4, one milestone each."* This is step 1. Written by CLA in a
claude.ai session on `direct-io-orders-and-document-ids`, a branch of the
session's clone, from `34c31605` (`origin/dev`), documents only. **Nothing
was built, run or measured.** §1 is read in the tree at `34c31605`; every
figure is quoted from the file named beside it.

**The first order named under `docs/rules/rule-document-ids.md`.** Inside
this file `S0`, `R1`, `Q1` are `WAL-AA-001-S0`, `-R1`, `-Q1`.

**Exploratory, measurement first.** A census (S0) and a microbenchmark
(S1) come before any engine change, and a proof (S2) before the build.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line` at `34c31605`; `[measured]` quoted, with its file;
`[design]` CLA's, unbuilt; `[assumed]` unverified.

Related: `instructions/v3.6.0/ge-s0-census.md` §3.3 to §3.5 (the kernel
paths GE read, v6.12); `instructions/v3.6.0/workorder-ge-commit-wait-two-syncs.md`
§7 (GE keeps `O_DIRECT` out) and its close; `docs/inflight/known-gaps.md`
KG-498, KG-507, KG-508, KG-513; `include/kds/wal/file_log_device.hpp:27-40`;
`docs/spec/wal.md` §2, §4.1, §6; `instructions/v3.6.0/gf-s2-proof.md` (the
tear model M1); `bench/v3.6.2/results-ge-s2-two-syncs-baseline-v3.6.2-18-g3ddad5856.md`.

## 0. What WAL-AA-001 is

`[measured]` GE closed narrow on this reading (KG-498, KG-507): with the
log on the device, `w3_sync_wait` + `w4_sync` is 4,632 to 9,075 us a commit
against 0 to 20 us on tmpfs; 83 to 90 % of the two spans is spent in events
of 8.2 ms and over, behind 1.9 to 2.9 % of the log's syncs; and the largest
class of those, 38 to 48 %, is a mode of about 10 ms a lone syncer on an
idle host also sees, "and no candidate of GE addresses it" (KG-507).

`[source-read]` GE's census found why its candidate F could not: "A
buffered `RWF_DSYNC` write is a write and an `fdatasync` of its range ...
**The FUA write that needs no flush exists for `O_DIRECT` only**"
(`ge-s0-census.md` §3.5, citing `fs/iomap/direct-io.c`), and GE's §7 kept
`O_DIRECT` out because `file_log_device.hpp:38-40` binds it to "the open
I/O backend decision" and to "alignment requirements on the ring buffer
that nothing satisfies". H5 of GE, measured buffered, was refuted: the
`RWF_DSYNC` write's median is the plain write's and `fdatasync`'s.

**So one arm was never run: a direct write into a prewritten block, sent
write-through.** `[assumed]` On a device that reports FUA, such a write is
durable at its return and the block layer issues no cache flush for it;
where the device reports none, the kernel falls back to a flush and the arm
gains nothing. Whether KG-507's mode is the cache flush's is exactly what
this arm reads.

**What WAL-AA-001 is for, in one line**: the commit's two syncs are the
device's, and the one way of asking the device that GE's rules excluded is
tried, measured before it is built, and built only behind the `LogDevice`
seam.

## 1. The tree as read `[source-read]`, at `34c31605`

- **Open.** A segment's descriptor is `O_RDWR | O_CLOEXEC` (plus
  `O_CREAT | O_EXCL` at creation), `src/wal/file_log_device.cpp:167-171`.
  No `O_DIRECT`, no `O_DSYNC`.
- **Write.** `WriteAt` is a `pwrite` loop at the record's own offset and
  length (`:652`); nothing rounds either to a block.
- **Sync.** Every segment whose `written` differs from its `synced` is
  `fdatasync`ed (`:781` and below); GE §1 has the accounting (ET).
- **Segments are created at full size**: reserved, zero-filled and synced
  (`file_log_device.hpp:27-33`), so a commit-path write is an overwrite of
  written blocks and "every commit-path Sync() is data-only fdatasync".
- **The buffer.** The stream's ring is a `std::vector<std::byte>`
  (`include/kds/wal/stream.hpp:524`); a flush swaps it with `flush_buf_`
  and writes `[from, from + used)` (`src/wal/stream.cpp:568`, `:579`; the
  unswapped arm `:620`). Records are 8-byte aligned
  (`include/kds/wal/record.hpp:353`), so a flush begins and ends at
  8-byte, not block, boundaries.
- **The contract.** `LogDevice::WriteAt` is "not durable until Sync()"
  (`include/kds/wal/log_device.hpp:190-204`); the simulation's device is
  the in-memory one (`wal.md` §2).
- **The segment header is one 4 KiB block** (`wal.md` §4.1).
- **Readers of a segment file**: recovery, a backup's log range, the
  archive. `[assumed]` all through `ReadAt` (`:686`) or a copy of the
  file; S0 lists them.

## 2. The candidates `[design]`

**C1 - direct, write-through.** A segment's commit-path descriptor is
opened `O_DIRECT`; a flush is one `pwritev2` with `RWF_DSYNC` of whole
logical blocks from an aligned buffer. Two consequences, both inside the
device and the stream's flush:

- **The head block.** A flush that begins inside a block rewrites that
  block whole: the bytes below `from` are the bytes already written there,
  kept by the stream (at most one block), and written again unchanged.
- **The tail block.** The bytes past the flush's end, up to the block's
  end, are written as zeros - what the prewritten body already holds there.

A flush written so is durable at its return, so `Sync` finds
`written == synced` for it and makes no call. `LogDevice`'s contract does
not move (R2).

**C2 - direct, then `fdatasync`.** The same write without `RWF_DSYNC`,
then today's sync. A measurement arm only: it parts what the page cache
costs from what the cache flush costs.

**C3 - today's path**, the control.

**What it does not propose**: a second sync in flight (GE's E), a log on
another device (GE's D), `io_uring` (IO-AA-001), any change to the group
commit's policy, the segment's size or format.

## 3. The hypotheses `[design]`, and what would refute each

| id | hypothesis | refuted if |
|---|---|---|
| H1 | The measuring host's log device, through its volume manager and file system, accepts a direct write-through overwrite as a FUA write with no cache flush | S0 reads `queue/fua` 0 anywhere in the stack, or the kernel's conditions for the write-through path (as GE read them, at the host's version) are not met by a prewritten segment; the order then closes narrow, as GE's D did |
| H2 | C1's write, at the flush sizes GE-S2 used (4, 16, 64 KiB), has no mode at about 10 ms: its events of 8.2 ms and over are under half C3's, as a share of writes | S1's histogram shows the mode at C3's rate |
| H3 | C1's median is no worse than C3's write plus `fdatasync` (109 to 150 us, GE-S2) | it is higher outside the spread |
| H4 | C1 beside a data-file syncer (KG-508's class, 16.4 to 262 ms) waits less than C3 does | S1's paired arm shows the class at C3's share |
| H5 | **The head block's rewrite changes no durable byte's value, under any tear** `[quiet-wrong]`: under GF's model M1 (a write no returned sync covered may be on the device in any subset of its sectors) every state the device can hold after a torn C1 flush is a state it can hold after a torn C3 flush of the same records | S2's proof finds a state C3 cannot reach - for instance where the logical block is smaller than the block the stream keeps |
| H6 | On scenario 5, `group`, 32 terminals, 4 and 8 cores, `w3_sync_wait` + `w4_sync` falls outside the A/A spread with no loss of throughput outside it | S4's interleaved A/B reads inside the spread |
| H7 | One core, and a statement that commits nothing, pay nothing | any `cores = 1` cell reads above A outside the floor |

## 4. Rules

- **R1. Measure before building.** S3 opens only on S1's reading and the
  operator's word (Q0, Q5).
- **R2. The seam does not move.** `LogDevice::WriteAt` stays "not durable
  until `Sync()`"; a device whose write is already durable makes its
  `Sync` cheap, not absent. Nothing above `FileLogDevice` learns the open
  mode, and the in-memory device is unchanged.
- **R3. No durable byte is written with another value** (H5). The proof
  comes before the code, and a simulation cell that tears a head-block
  rewrite sector by sector pins it.
- **R4. The block size is the device's, read at open** (`statx`'s direct
  I/O alignment where the kernel reports it, else the device's logical
  block size); no constant stands in for it (Guideline 2). Where it cannot
  be read, the segment is opened as today.
- **R5. A file system that refuses the mode is not a refusal to start.**
  The log opens buffered as today, the server says so once at `warn`, and
  a `sys` view reads the mode in force (Q3). The mode is fixed for a
  mount.
- **R6. A failed log write or sync fail-stops the log**, as today
  (`wal.md`); a short direct write is finished or is a failure, never a
  silent buffered retry of part of a flush.
- **R7. No format moves.** No segment, record or superblock version
  changes; if the build finds it needs one, it stops for the operator.
- **R8. Zero overhead at one core**, and FA-S4's one-core policy for who
  syncs is unchanged.
- **R9. The body's builder is not the commit path.** A segment's body is
  still reserved, zeroed and synced once; whether its zero-fill is written
  direct is S0's to price, not assumed.

## 5. Items for the operator (WAL-AA-001-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q0 | Is the order opened, and how far? | S0 and S1 at once - a census and a microbenchmark, no engine code - then a stop | (b) through S2's proof; (c) whole | |
| Q1 | How the write is made durable. | `RWF_DSYNC` on each commit-path `pwritev2` into an `O_DIRECT` descriptor | (b) the descriptor opened `O_DIRECT \| O_DSYNC` | |
| Q2 | The aligned buffer. | the ring and `flush_buf_` allocated block-aligned, the stream keeping the head block's written prefix (at most one block) | (b) a bounce buffer a flush is copied into, one more copy of up to a ring | |
| Q3 | Where direct I/O is refused (tmpfs, some virtual file systems). | buffered as today, said at `warn` and in a `sys` view; no setting | (b) a boot key naming the mode; (c) the server refuses to start | |
| Q4 | Where the device reports no FUA. | C1 is used only if S1 shows it no worse than C3 there; otherwise the log stays buffered on that device | (b) direct regardless | |
| Q5 | The bar for S3. | built if S1 shows H2 or H4 standing and H3 not refuted; otherwise the order closes after S1 with the figures recorded | (b) built whatever S1 shows | |
| Q6 `[quiet-wrong]` | The head block's rewrite (H5, R3). | the operator's own mark, on S2's proof | - | |
| Q7 | The kernel the mode needs. | probed at open, nothing assumed from a version; the floor itself is the platform decision's and is not set here | (b) a floor set by this order | |

## 6. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the census, no engine code. The host's stack for `wal_dir`: device, volume manager, file system, `queue/fua`, `queue/write_cache`, logical and physical block size, what `statx` reports. The kernel's write-through conditions read in the source at the host's version. Every caller of `WriteAt`, `ReadAt` and `Sync` and its thread; every reader of a segment file. The flush-size histogram from GE-S2's archive. What tmpfs and the test suite's directories do with `O_DIRECT`. H1 answered | `instructions/v3.2.0/wal-aa-001-s0-census.md` |
| **S1** | the microbenchmark: C1, C2, C3 on a prewritten 64 MiB file on the log's device, at 4, 16 and 64 KiB and at S0's histogram's sizes; alone, and beside a thread that writes and syncs a second file as the data file's write-out does; lengths in GE's buckets. H2, H3, H4 answered; a stop | `bench/<version>/results-wal-aa-001-s1-<describe>.md`; the benchmark under `bench/` |
| **S2** | the proof of H5 and R3 on paper, and the buffer's design (Q2): what the stream keeps, who owns it across a roll, a refused write, a fail-stop. A stop for Q6 | `instructions/v3.2.0/wal-aa-001-s2-proof.md` |
| **S3** | the build, in `FileLogDevice` and the stream's flush only: the open, the aligned buffer, the head and tail blocks, the fallback (R5), the `sys` field; cells: a torn head-block rewrite recovers to the same records as a torn buffered flush (the crashable device, sector by sector); a refused mode falls back and says so; a short write | code; `wal.md` §2, §6 |
| **S4** | scenario 5, `group`, `strict` and `relaxed`, `cores` 1, 4, 8, interleaved A/B with A/A, the last run of each cell with ASH. H6, H7 answered | `bench/<version>/results-wal-aa-001-s4-<describe>.md` |
| **S5** | the close: `file_log_device.hpp:38-40` restated, KG-507 and KG-508 restated with what was read, the manual's note on `wal_dir` and the device | specs, `known-gaps.md`, `manual/server/` |

`[PROPOSED]` tag groups, fixed here before a stage lands: {S0, S1},
{S2, S3}, the close.

## 7. What WAL-AA-001 does not do

- Touch the data file's open mode (IO-AB-001) or add a completion queue
  (IO-AA-001).
- Change who writes or who syncs, add a writer thread, or put two syncs
  in flight.
- Change a durability class's meaning, the commit's park, or any wait
  event's booking.
- Make direct I/O a requirement of a volume.

## 8. What must be met first, and what waits for it

- Nothing blocks S0 and S1. S3 changes `stream.cpp`'s flush, which DY
  (reopened) and GF's residue are written against; Q0 orders them.
- IO-AA-001 and IO-AB-001 do not wait for this order; IO-AB-001 reuses
  R4's reading of the block size.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-03

Written on `direct-io-orders-and-document-ids` from `34c31605`, documents
only. §1 read at `34c31605`; no device, kernel source or timing was read
for this order - GE's census is quoted for what it read.
