# GF-S2 - the proof for R: eight lemmas hold on paper under a protocol written here, and (a) is not proved for bytes inside a logged payload - on a recycled body the reader has no test that tells them from the stream's

Written by CLA on worktree `wf-gf` from `a87902f51`
(`v3.6.2-35-ga87902f51`), in workflow mode under auto gate (runner run
1796226625976). Documents and one measurement
(`bench/v3.6.2/results-gf-s2-one-core-writer-placement-v3.6.2-35-ga87902f51.md`,
§8); **no build input changed and nothing was built**. `git diff 8a5b2fb88
a87902f51` outside `docs/`, `bench/` and `instructions/` is empty, so every
line number below is the tree's at `8a5b2fb88` too. The order is
`workorder-gf-segment-body-off-the-commits-sync.md`; R, the lemmas (a) to
(i), the rules GF-R1 to GF-R10 and the items GF-Q0 to GF-Q10 are its §2, §4
and §5; the census is `gf-s0-census.md`, whose reader numbers (R1 to R13)
and zero-assumption numbers (Z1 to Z14) are used here.

Tags as the order's. A line number is `[source-read]` at `a87902f51`,
read in this stage unless it is cited "(census)", which is the census's
reading, reviewed there and not re-read. **Nothing in §2 to §6 was run**: a
lemma here is an argument from the lines it names, and each one's cell is
listed in §6 and is unwritten.

**The result in four lines.**

1. Under the protocol of §2, **(b) to (i) hold** by the lines they name:
   (e) with one writer's rule more (the seal writes its short tail as
   zeros, §4.5), (g) and (h) with one test more than GF-Q10 (a) proposed
   (the extents' sharing flag, §4.7), and (f) given (a).
2. **(a) holds for every record an earlier segment wrote as a record, and
   does not hold for bytes inside a payload**: the reader accepts a record
   on its length, an unkeyed CRC32C and `lsn == position`, a logged payload
   can carry bytes a client chose, and on a recycled body such bytes lie
   where the stream's end is read at a mount. By accident the three tests
   pass together about once in 2^105 mounts; for a writer who chooses the
   bytes the reader has no test left, and whether a client can place them
   through SQL is `[assumed]`, read from the formats and not run (§3).
3. **No guard that closes (a) fits GF's rules**: a key or a seed in the
   CRC is a format event (GF-R1), zeros made durable ahead of the stream are
   `[assumed]` to cost as P does, which GF-S1 measured as taking nothing
   off the commit's wait, a test of every appended byte keeps the format
   and lets a client force rolls, and a body with no data write gives up
   (h) (§3.4).
4. **CLA's proposal, adopted under auto gate: R is not built in GF**
   (GF-Q7 (b); the mark is the order's §5a, "Recorded at GF-S2"). The
   stage's measurement leaves the one-core fall without a cause (§8),
   which by the order's §5a alone gives the same answer.

## 1. The model and the words

- **A run** is one `FileLogDevice` object from its `Open` to its
  destruction. **A body** is a segment's file before its header is written.
  **Residue** is the census's word: what a recycled body holds where the
  stream has not written, the bytes of every segment its file was before.
- **`S`** is the segment size (64 MiB); a segment `n` holds LSNs
  `[n × S, (n + 1) × S)`; a record at offset `o` of segment `n` has
  `lsn = n × S + o` (`record.cpp:110`, `stream.cpp:188`, `:205`).
- **M1, a write.** `[assumed]`, the model `wal.md` §4.2's "hole" already
  rests on: a `pwrite` not yet covered by an `fdatasync` that returned may,
  after a power cut, be on the device in any subset of its device sectors,
  each sector whole; a sector not kept holds what was durable there before.
  A process kill with the kernel alive loses no completed `pwrite`.
- **M2, a name.** A `rename` or an `unlink` not yet covered by an `fsync`
  of the directory that returned may or may not survive a power cut; two of
  them under one directory sync are ordered by nothing the engine controls
  (`file_log_device.cpp:622-626`).
- **M3, an extent.** `[assumed]`, for a file system that overwrites in
  place (this host's xfs with no shared extent; not a copy-on-write or a
  log-structured one, where an overwrite allocates): a file whose size and
  written extents were made durable by an `fsync`, and which is never
  truncated, punched or shared, keeps both: a later overwrite allocates nothing and its
  `fdatasync` has only data to flush (`file_log_device.cpp:129-134`,
  `:153-160`, `:772-776`). The host's kernel source was not read.

## 2. The pool's protocol `[design]`, as `log_device.hpp`'s header would carry it

Unbuilt. Each rule names the lemma that needs it; a rule with its guard
taken out is what §6's cell for that lemma fails on.

```
// **A retired segment's file may become a later segment's body** (GF).
// The pool is a set of files in the log's directory under names of their
// own, `pool-<core>-<k>.body`: not a segment's name and not a temporary
// one, so `Open` adopts none and no creation removes one as a leftover.
//
//   P1  A read-write `Open` unlinks every pool file it finds and syncs
//       the directory before it returns; the pool is empty at every such
//       open, a fresh instance's included. `OpenReadOnly` (the restore's
//       check of a backup's log) removes nothing and pools nothing.
//   P2  A segment is poolable only if this object created it
//       (`CreateSegment`) or adopted it (`AdoptPrepared`): a segment
//       found by `Open`, at, above or below the anchor's, never is.
//   P3  `ReclaimDetached` pools a poolable segment only if the pool is
//       below `kMaxPooledBodies`, the file is exactly `segment_size()`
//       long, has one link, and none of its extents is shared or
//       unwritten; any other segment is unlinked, as before GF.
//   P4  Pooling is a rename of the segment's own name to a pool name,
//       never over a file already there. The file is in the pool only
//       once the directory sync that follows the batch's renames has
//       returned OK; a failed one leaves it out of the pool for the run.
//   P5  A body is taken only inside the body's build, after the leftover
//       temporary file of the number being built has been unlinked: the
//       pool's oldest file is renamed to that temporary name, never over
//       a file already there. An empty pool is the build as before GF
//       (reserve, zero, fsync). Nothing else decides (GF-R4).
//   P6  A taken body is the creation's from there on exactly as a built
//       one: the header over its first block and that write's
//       `fdatasync` before the name, the name never over a file already
//       there, the directory synced after it.
//   P7  No descriptor of a pooled file is kept by the pool. The take
//       opens the file by its temporary name.
//   P8  A segment at or above the archiver's hold is not reclaimed
//       (the hold at `ReclaimDetached`), and one a backup pins is not
//       detached (the pin at the detach's bound); neither is pooled
//       (GF-R10).
//
// `CreateSegment`'s contract then reads: "readable as zeroes but for
// `header` **up to the first byte no earlier segment of this file wrote**;
// below that, bytes of earlier segments of this run, each record among
// them naming an LSN below this segment's first". `ReadAt`'s "bytes never
// written read as zeroes" becomes "bytes this segment's stream never wrote
// are zeroes or an earlier segment's".
```

`kMaxPooledBodies` `[design]`, GF-Q4: 4, `[provisional]` (basis: a 1 s step
of `wal_segments_removed` held 1 to 3 segments in GF-S1's ten cells that
read it, against 5 to 12 rolls a 30 s window; one more than the largest
step). What is retired above the bound is unlinked.

## 3. (a) - no old record is read as the stream's

### 3.1 What the reader tests `[source-read]`

`RecordReader::Next` accepts the bytes at its cursor as a record when
(`record.cpp:135-151`, `:191-221`):

1. the next 32 bytes are not all zero;
2. `total_len` (bytes 0 to 3) is at least 32, a multiple of 8, and no more
   than what is left of the segment;
3. the CRC32C of bytes 8 to `total_len` equals bytes 4 to 7. **The CRC has
   no key and no seed that differs between segments or files**
   (`record.cpp:128-130`, `:146-151`);
4. `lsn` (bytes 8 to 15) equals the cursor's position, `n × S + o`
   (`record.cpp:215`).

Nothing else is tested there: not `type`, `flags`, `reserved` or `txn_id`
(`record.cpp:153-170`). Analysis and redo refuse an unassigned or retired
kind later (`record.hpp:293-311`), which a record of an assigned kind
passes.

### 3.2 (a1) - a record an earlier segment wrote as a record. **Holds.**

**Claim.** Let segment `n`'s body be a pool file. No record header that an
earlier segment of that file wrote is accepted by any scan of segment `n`,
at any number of reuses of the file.

**Proof.** A byte of the file at offset 4096 or above that segment `n` has
not written was last written by one earlier segment `m` of the same file,
or by the zeros of the file's first build. (1) `m < n`: the file entered
the pool from `ReclaimDetached` of segment `m` in this run (P2, P3; no
file crosses an open, lemma (b)); `m` was detached, so `m` was below
`first_segment()` then (`file_log_device.cpp:818-822`); a creation takes
only `end_segment()` (`:479`), which never decreases in a run, so every
later creation has `n ≥ end_segment() > m`. (2) A record `m` wrote at
offset `o` carries `lsn = m × S + o` (`record.cpp:110`; the stream's LSN is
the record's position). The reader at offset `o` of segment `n` asks for
`n × S + o` (test 4), and `m ≠ n`. (3) The first block is the new header's
whole: `EncodeSegmentHeader` zeroes all 4096 bytes before it writes the
fields (`record.cpp:229`), and the header's write and `fdatasync` precede
the name (P6; `file_log_device.cpp:552-559`), so no scan reads a block 0
that is partly an older header. ∎

This is what GE-S3's arm lacked in the run that was refused: its pool
crossed instances, so `m = n = 0` (census §6). P1 and P2 are the guards.

### 3.3 (a2) - bytes inside a payload an earlier segment logged. **Does not hold.**

A scan reaches offset `o` of segment `n` as a record boundary by walking
the records before it. Where `o` is the stream's end, the bytes at `o` are
residue: bytes segment `m` wrote at offset `o`, which in `m` may lie
**inside a record's payload**, not at a record's start. Test 4 then says
nothing by itself: the eight bytes at `o + 8` are payload bytes.

**Which payloads are logged as the page or the value holds them**
`[source-read]`:

| kind | what it carries | when |
|---|---|---|
| `FULL_PAGE_IMAGE` (10) | the page, 8,192 bytes, at the record's byte 32, no prefix (`payload.hpp:402-410`) | the write fetch's image where the page does not pack to under a page (`payload.hpp:469-471`); **always** for an index build's root, a catalog chain's link edit, an assertion build and `PURGE INDEX`'s leaf (`wal.md` §10) |
| `VARHEAP_APPEND` (16) | a spilled value's bytes (`record.hpp:65-70`) | every spilled value; no packed kind exists for it (`record.hpp:284-287`) |
| `INDEX_INSERT` (17) | a secondary-index entry's bytes, the indexed columns' values among them (`record.hpp:71-86`) | every index entry appended to a leaf that did not split; no packed kind exists for it |
| `HEAP_INSERT`, `HEAP_OVERWRITE`, `BTREE_INSERT`, `UNDO_WRITE` (5, 6, 29, 14) | the row kind's payload | where the packed record would not be shorter (`record.hpp:270-279`) |
| `BTREE_SPLIT` (30) and a page of kind 37 in form 0 | whole pages | where a page does not pack (`payload.hpp:529-538`) |

A packed image keeps a word of eight nonzero bytes as nine and a 128-byte
bitmap beside them (`payload.hpp:432-437`), so a page of which 895 of the
1,024 words hold no zero byte packs to 8 + 128 + 895 × 9 = 8,191 bytes,
over `kPackedImageMaxPayload` (8,184), and is logged verbatim.

**By accident.** Estimate: about 2^-105 a mount (basis: for bytes that do
not depend on the position, test 2 passes about once in 2^9, test 3 once
in 2^32, test 4 once in 2^64; one position is exposed a mount, the
stream's end; confidence: medium - residue is not uniform, and the figure
is an order, not a bound).

**By construction.** What the reader accepts (steps 4 and 5) is
`[source-read]`. **That a client can place the bytes through SQL (steps 1
to 3) is `[assumed]`**: each step is read as possible from the formats,
no step was run, and no page or log was inspected for it.

1. `[assumed]` An `int64` cell is eight bytes of the client's choosing,
   and a row's cells lie one after another in a page (invariant 13); four
   of them are a record header, with `total_len`, a CRC computed by the
   client, and `lsn = n × S + o` for a later segment `n` and the offset
   `o` the bytes will have in the log. A header's zero bytes (the high
   bytes of `total_len`, of the LSN and of `txn_id`) are few; rows that
   otherwise hold no zero byte keep the page over the packing bound, and
   the page is logged as kind 10 at its next write fetch after a
   writeback.
2. `[assumed]` The record's start is 8-aligned and the page begins at its
   byte 32, so a cell at a page offset that is a multiple of 8 lies at an
   8-aligned log offset; the schema chooses the cell's offset.
3. `o` and `n` are not secret in kind: the append point is printed by
   `sys.meta`, and under P5 a file retired as `m` becomes the body of a
   segment a bounded number of rolls later. **For a page image `o` must
   be predicted**: the image is logged at a write fetch the client does
   not time, after the bytes are in the page. A spilled value
   (`VARHEAP_APPEND`) is the route where `o` can be read first: the
   record is appended by the statement that carries the value, at the
   append point read just before it - on an instance with other writers,
   a race the client can repeat. **That route rests on a fact not read**
   (§10): a header's LSN has zero bytes, `char(N)` refuses a value
   holding a NUL (`types.md:90-91`), and whether a `varchar` value can
   carry one was not read.
4. The scan of segment `n` reads those bytes as a record if the stream's
   end is at `o` at a mount: after a clean shutdown, which seals nothing
   (`WalStream::Seal` has no caller but the backup's `AppendAndSeal`,
   census §9), or after any stop. `ScanTail` reads the end's own position
   (`stream.cpp:218-232`), and a record accepted there moves the end past
   itself, so a planted run of records is read to its last. The gate
   that refused GE-S3's arm does not refuse this: there a fresh stream
   had scanned nothing and stood at 4096 under records recovery read
   above it (census §6); here the stream's own open walks the planted
   run and sets its append point past it (`stream.cpp:227-228`), so no
   record recovery reads is at or past the append point.
5. What is replayed is then a record of any assigned kind: a row in any
   relation, a commit, a page image.

**Constraint**: under R, bytes a client wrote into a page or a value can
be read as the log at a mount / **Effect**: rows that no assertion,
transition, foreign key or unique index admitted, in any relation the
record names, with no refusal - `[quiet-wrong]`, and against purpose 1 of
`CLAUDE.md`'s "What This Project Is". With roles on it is also a write by
a session that holds no right to it.

**Today this does not exist**: a segment's body is zeros where its own
stream has not written, a scan starts at a position the anchor or a
segment's header gives, and it never arrives inside a record of the same
segment. The one way an intact record can lie past the end today is the
hole (`wal.md` §4.2), a lost run's own record, which the open's scrub
answers.

**(a3), narrower and not new in kind.** Under M1 a record of the new
stream can reach the device with some of its sectors kept and others
holding residue. Where the mix passes the CRC it is read as a record that
was never written. Today the same mix holds zeros in residue's place, and
an unkeyed CRC lets a writer who chooses the record make that pass too, so
R widens what the kept-out sectors can hold and adds no new class. Of
§3.4's guards G2, G4 and G5 put zeros back in residue's place and so
return (a3) to what it is today; G1 and G3 do not change it (a CRC's
collisions between two inputs of one length do not depend on its seed,
and the sieve tests whole records, not mixes of sectors).

### 3.4 What would hold (a2), and why none is proposed in GF `[design]`

| guard | what it is | proves (a2)? | cost, and the rule it meets |
|---|---|---|---|
| G1, a seed | the segment header carries a random 64-bit value drawn at the creation; every record's CRC of that segment starts from it | to 2^-32 a mount at which the end stands on a planted record: the value does not exist when the bytes are planted | **a format event** - a header field and a CRC rule, `kSegmentFormatVersion` 3 and a superblock move - which GF-R1 excludes and GF-Q3 (b) named as not proposed |
| G2, zeros durable ahead of the stream | the stream writes records only below a frontier of zeros that an earlier sync made durable | yes, under M1: a sector not kept holds zeros or the stream's own bytes | each byte of the log written twice and a sync between a frontier's write and its use. `[assumed]` to cost as P does, being the body's zeroing moved beside the stream: GF-S1 measured P, not G2, at 3.9 % and 5.3 % off the two spans, inside the A/A spread |
| G3, a sieve at the append | no record is appended whose bytes hold, at an 8-aligned offset `o`, a word at `o + 8` equal to `k × S + o` for a later segment `k` | yes: then no residue passes test 4 | the format stands; one compare a word on every append; a hit must be answered by a seal and a roll (a mid-segment `PAD` ends the segment for every reader, `log_scanner.cpp:147-153`) or by refusing the statement - **a client can force rolls**, 64 MiB of log each |
| G4, a body with no data write | `FALLOC_FL_ZERO_RANGE`: the extents unwritten, reading zeros | yes: there is no residue, and (e), (f) and Z1 to Z7 stand as today | (h) is given up: the conversion of unwritten extents inside the commit's sync, the order's §2 "named and not tried"; cut from GF-S1 for time and never measured here |
| G5, the zeros kept | the body zeroed as today | yes | KG-506 as it stands |

**CLA's reading**: R as §2 writes it is G5's cost removed with nothing put
in its place for (a2), and each of G1 to G4 is a design of its own with a
measurement or a format decision in front of it. None is a step of GF-S3
or GF-S4.

## 4. (b) to (i)

### 4.1 (b) - no file crosses a mount, a restore, a cut or a fresh instance; no file the run did not build is pooled. **Holds under P1 to P3.**

- **A mount.** P1 empties the pool before `Open` returns, and `Open` runs
  before the first creation (`stream.cpp:77-84`). `OpenReadOnly` shares
  `OpenImpl` (`file_log_device.cpp:204-213`; the restore's
  `VerifyBackupLog`, `restore.cpp:310`) and must leave a directory as it
  finds it, so P1 is the read-write open's alone; a read-only device
  creates no segment and so takes no body. A file `Open` finds
  under a segment's name is never poolable (P2): below the anchor it is
  queued unopened (`file_log_device.cpp:289-292`) and the first reclaim
  unlinks it, as today; at or above it, it is in the run and, when retired,
  unlinked. So the lemma rests on nothing a mount checks in a file.
- **A fresh instance in a used directory.** The same `Open`: P1 runs when
  the anchor is 0 too, so segment 0 is built by zeroing (Z13). The files
  of another instance under segments' names are KG-512's and are adopted
  today; R adds nothing to that and takes nothing from it.
- **A restore and a point-in-time cut.** A restore refuses a `wal_dir`
  that is not empty or absent (`restore.cpp:531-536`), lays out segments'
  names only (R11, census), and its first mount is a mount. A cut is made
  by the restore before that mount (R8, census).
- **A file the run did not build.** P2, and P3's tests for what P2 cannot
  see in a file it did build (§4.7).

**The guards**: P1 (the cell: a fresh instance on a directory holding a
pool file whose bytes are a segment 0's log); P2 (the cell: a segment
found at the open, short or sparse, retired in the run, then a roll).

### 4.2 (c) - a leftover temporary file is never a pool file. **Holds under P5 and the names.**

A pool name fails `ParseSegmentNo` (it does not end in `.log`,
`file_log_device.cpp:61-71`) and is not `<segment's name>.tmp`. The take
looks at pool names only. A leftover temporary file of number `n` - a
body built ahead and never entered, or a taken one a crash left - is
unlinked by the build of `n` before anything is taken or built
(`file_log_device.cpp:380-382`; P5 keeps the take after that line), and a
leftover of a number the run does not reach stays a temporary file. P4's
and P5's renames never replace a file, so no rename can turn a leftover
into a pool file or a body.

**The guard**: the unlink at `:380` standing before the take (the cell: a
temporary file of the next number holding well-formed records at the
positions their LSNs name; with the take made to keep an existing
temporary file, the stream reads them).

### 4.3 (d) - the old name durably gone before the header is overwritten; nothing through a held descriptor. **Holds under P4 to P7.**

- **The name.** The only write into a pool file is the header's, in the
  creation that took it (P6). The take needs the file in the pool, which
  needs the directory sync after its rename to have returned (P4). So
  when block 0 changes, `wal-<core>-<m>.log` is durably absent, and after
  any crash a file under a segment's name `m` carries `m`'s header.
  Between the rename and its directory sync a crash leaves the file under
  its old name with its old header (found below the anchor, never pooled,
  P2) or under a pool name (unlinked, P1). The archiver, which restarts
  from the lowest file on disk (census §4), therefore never meets a body
  that disagrees with its name.
- **The descriptor.** A sync's pass keeps each segment it copied open to
  its end and calls `fdatasync` only where `written != synced`
  (`file_log_device.cpp:762-781`). **A detached segment's counts are
  equal**: a detached segment lies wholly below a durable anchor's redo
  start (`wal.md` §11), so a sync that returned covered its last byte;
  every sync, the stream's and the writer thread's, goes through one
  gate, one at a time (`stream.cpp:122-123`; `manager.cpp:141-145`); and
  nothing writes a segment below the last after that (`WriteAt` is the
  stream's flush at its append point; ET-S0's P8,
  `file_log_device.cpp:723-725`). A detach takes only segments below the
  last (`stream.cpp:378`). So no `fdatasync` goes through a held
  descriptor of a pooled file, and one that did would flush an inode's
  data and move no count of the new segment's, which has its own
  `Segment` object (`file_log_device.cpp:578`). `ReadAt` and `WriteAt`
  index the live table alone (`:645`, `:680`), and the pool keeps no
  descriptor (P7).

**The guards**: P4's sync before the file counts as pooled (the cell: a
crash between the rename and the directory sync with the archive on,
census §11 item 4; with the take allowed before that sync the archiver
meets segment `m`'s name over `n`'s header).

### 4.4 Z10 and Z11 - why a taken body enters the table clean

A pool file's every byte was written by a segment that lay wholly below
`D`, and was covered by a sync that returned before its detach (§4.3); its size and
extents were made durable by its first build's `fsync` (M3) and P3 admits
no file that is short, has unwritten extents or shares one. The header's
write is covered by its own `fdatasync`. So `synced == written == 0` on
entry says what it says for a built body - no byte of the file is
unsynced - and the commit's `fdatasync` has only data to flush.

### 4.5 (e) - the seal and the tail still end the stream, and residue is not read as damage. **Holds with one writer's rule more; one report changes meaning.**

- **Past a `PAD`**: nothing is read (`log_scanner.cpp:147-153`). An old
  `PAD` in residue is a record an earlier segment wrote, (a1).
- **A seal with no `PAD`, the short tail** (census §2.3; GF-Q9). **E1,
  `[design]`: the seal writes the tail's 8, 16 or 24 bytes as zeros in the
  flush it already makes** (`stream.cpp:409-416`; today's comment says
  they are "left as the zeroes the segment was created with"). The roll
  syncs that flush before the next segment exists (`stream.cpp:174-181`),
  so every sealed segment that has a successor, a backup's stop segment
  (`backup.cpp:332`, B7) and every archived segment (archived only below
  the durable LSN's segment, `wal_archive.cpp:136-139`) ends on a `PAD` or
  on zeros, and `RecordReader::Next` reads a clean end there
  (`record.cpp:191-202`). **No reader changes what it reports or
  refuses**, which is why E1 is proposed over the reader's change that
  GF-Q9 (c) names as a reason not to build. A crash that loses the seal's
  flush leaves the segment the last one, unsealed, which is the next
  case.
- **An unsealed last segment.** The end is found by tests 2 to 4 on
  residue ((a1); (a2) is §3.3). `stopped_early` is set, so **R5 reports
  `recovery_torn_tail = 1` at every mount whose stream did not end on
  zeros**, and nothing refuses. The open's scrub then writes the tail as
  zeros from 32 bytes past the end (Z4: up to the whole segment; H4), so
  after a mount the last segment holds no residue past that.
- **R7, the restore's damage test, never reads an unsealed tail with
  residue**: it reads a backup's segments, whose last is sealed (B7), and
  the archive's, all sealed; path D's log is the backup's own copy too
  (B8); a cut writes its own zeros to the segment's end (R8, census). The
  test is unchanged (GF-R5).

**What changes meaning**: `recovery_torn_tail`. It would read 1 after a
clean shutdown on a recycled body. GF-Q9 (a) restates it; the price is a
report that no longer tells a torn tail from a whole one. GF-Q9 (b), the
32 zero bytes behind every flush's tail, would keep its meaning after a
clean stop and a kill; it is a change to the flush's write and proves
nothing of (a2) under M1.

**The guards**: E1 (the cell: a segment sealed with no `PAD` over residue
that reaches its last 24 bytes, read last by a restore's target scan;
without E1 the restore refuses a whole log); the `PAD` rule (the cell: a
seal with residue behind it holding records of a lower number).

### 4.6 (f) - a backup, a restore and the archive carry the residue. **Holds; nothing to build but two sentences.**

R9 to R11 and R13 copy a segment's file whole, as bytes, and check a size
and a CRC of the whole file (census §2.2); R6 does not read
`stopped_early`; `SameBytes` compares the file with the copy made from
that same file, and (d) keeps a name and its body together across a
crash. No reader refuses a file for bytes past its seal or its stop, and
none takes them up, given (a). GF-Q5 (a)'s sentence for `wal.md` §4.1 and
`backup.md` B8 is the whole of it; its constraint stands as the order
wrote it.

### 4.7 (g) and (h) - the archive's copy shares nothing; a pool file is full size, every extent written, none shared. **Hold under P3, with a constraint that no test closes.**

- A hard link raises the link count to 2: P3 unlinks, and the archive
  keeps an inode nobody writes, as today. The hold (P8;
  `file_log_device.hpp:112-118`, `file_log_device.cpp:839-849`) keeps a
  segment from the reclaim until its archiving has returned, so the count
  is read after the link exists.
- A copy by reference leaves the link count at 1 (census §5, measured on
  this host's `cp` and xfs). **GF-Q10 (a) alone does not see it; P3 adds
  GF-Q10 (c)'s test**, the extents' flags by `FIEMAP`
  (`FIEMAP_EXTENT_SHARED`, and `FIEMAP_EXTENT_UNWRITTEN` for (h)), and a
  file system that does not answer `FIEMAP` pools nothing. The archived
  copy is whole either way; what the test protects is (h), the promise
  that an append allocates nothing.
- **What no test at the reclaim closes**: a link or a copy by reference
  made after the test - an `archive_command` that exits 0 while a process
  it started still reads `%p` (census §5), or a tool run by hand in
  `wal_dir`. **Constraint**: nothing outside the engine may link, copy by
  reference or keep open a file of `wal_dir` after the engine was told it
  is done / **Effect**: where one does, a later reader of that descriptor
  reads another segment's bytes, or a commit's sync allocates and can
  fail for space, which fail-stops the log. `backup.md` B11 and the manual
  owe the sentence, and the manual's example `cp --reflink=never`.

**The guards**: the link count's test and the extents' test, each with its
cell on `FileLogDevice` (a hard-linking command; a `cp --reflink=always`
one on a file system that has it).

### 4.8 (i) - DY's lemmas stand. **Holds.**

The take is inside the body's build, which ends before any name is given.
Lemma C's test (`file_log_device.cpp:485-495`) and `NameAdopted`'s one
pass at a time (`:607-634`) read `named_end_` and the table, which the
pool does not touch; P4's rename is of a detached segment, which lemma D
already requires to be named (`:811-815`). A taken body under its
temporary name is, for `AdoptPrepared` (unlanded, DY-S2), the object a
built one is.

## 5. The order's items as this stage leaves them `[design]`

CLA's proposals for the order that builds a form of R. **None is marked
in GF**: each decides something only where a pool is built.

| item | CLA's proposal after the proof |
|---|---|
| GF-Q3 | (a), as P1 and P2 |
| GF-Q4 | (a): `kMaxPooledBodies` 4, `[provisional]`; B13 counts a pool file as a free segment |
| GF-Q5 | (a), unchanged |
| GF-Q8 | (a), unchanged; H4 was not measured |
| GF-Q9 | (a) **with E1**; the report's restated meaning is the price, and (b) is the alternative that keeps it |
| GF-Q10 | (a) **and (c)** together, with the constraint of §4.7 |

## 6. The cells, each with the guard whose absence fails it

Unwritten. "Reader" cells run on `MemoryLogDevice` given a body that
begins with a retired segment's bytes (census §7's device change);
"device" cells on `FileLogDevice`.

| # | lemma | the cell | the guard taken out | side |
|---|---|---|---|---|
| C1 | (a1) | a body that was segment `m`, entered as `n > m`, crash-looped: no scan of `n` yields a record of `m` | the reader's `lsn` test (`record.cpp:215`) | reader |
| C2 | (a1), (b) | a body that was segment `n` itself in another run | P1 or P2 | device |
| C3 | (a2) | **a well-formed record for `n × S + o` planted inside an old payload at `o`, the stream of `n` ended at `o`, mounted: today's code replays it**. The cell has no guard to take out; it is the lemma's counterexample and passes only under one of G1 to G4 | - | reader |
| C4 | (b) | a fresh instance on a directory holding pool files | P1 | device |
| C5 | (b) | a short and a sparse file found at the open, retired in the run, then a roll: the body is built | P2 | device |
| C6 | (c) | a temporary file of the next number holding records at their own positions | the unlink before the take | device |
| C7 | (d) | a crash between the pool's rename and its directory sync, the archive on: the archiver finds `m`'s body under `m`'s name or no file | P4's sync before the take | device, crash |
| C8 | (d) | a sync's pass holding a detached segment while its file is taken and written | none to take out: the cell pins that no count of the new segment moves | device |
| C9 | (e) | a seal by a `PAD` with residue behind it | the scanner's `PAD` rule (`log_scanner.cpp:147-153`) | reader |
| C10 | (e) | a seal with no `PAD` over residue in its last 24 bytes, read last by a restore's target scan | E1 | reader, restore |
| C11 | (e) | a hole over residue (planted by hand: the simulated cut is a suffix) | the open's scrub | reader |
| C12 | (e) | a clean stop on residue: mounts, reports the tail, refuses nothing | none: pins GF-Q9's report | reader |
| C13 | (f) | a server copy and a snapshot backup across a recycled segment, restored; an archived recycled segment read back | none: pins that no reader refuses residue | restore |
| C14 | (g), (h) | an `archive_command` that hard-links: the segment is unlinked, not pooled | the link count's test | device |
| C15 | (g), (h) | one that copies by reference: not pooled | the extents' test | device, on a reflink file system |
| C16 | (i) | DY's cells for lemmas C and D with every body a taken one | - | device |

## 7. `wal.md`'s sentences that become false under R, with their replacements

Quoted from `docs/spec/wal.md` at `a87902f51`. **Not applied**: nothing is
built, and the spec states what is.

| where | the sentence | under R |
|---|---|---|
| §4.1 | "a thread of the device's own reserves, zeroes and fsyncs it under the temporary name" | "a thread of the device's own takes a retired segment's file from the pool under the temporary name where the pool holds one, and otherwise reserves, zeroes and fsyncs a new file" |
| §4.1 | "A sealed segment is immutable — the unit of archiving (§13) and recycling (§11)." | "A sealed segment's bytes do not change while a file carries its name. A retired segment's file can become a later segment's body (§11-4), so an archived or copied segment can hold, past its seal or its stop, bytes of earlier segments of the same run that no reader takes up." |
| §4.1 | "a creation a crash interrupted leaves at most a temporary file, which the next creation of that number removes" | the same, with "or a pool file, which the next open removes" |
| §4.2 | "Torn-tail detection needs no commit marker: recovery walks forward; the first record with a bad CRC or impossible `total_len` is the durable end of the stream." | "... the first record with a bad CRC, an impossible `total_len` or an `lsn` that is not its position is the durable end of the stream." (the code's rule today, `record.cpp:215`; under R, where the residue at the end is an old record's header, the `lsn` test is what ends the stream, and where it is the inside of an old record, the length or the CRC does, short of §3.3) |
| §4.2 | "so a clean tail costs a memory test and no I/O - with the two syncs, about 5 ms a mount on a 64 MiB segment" | "a tail that is zeros costs a memory test and no I/O; on a recycled body the tail is not zeros, and the open writes it, up to the segment less its header" (H4, unmeasured) |
| §4.2 | "The header at the end itself is kept, so the scans after the open still report the torn tail." | "... still report a tail that did not end on zeros, which on a recycled body is every unsealed tail (`recovery_torn_tail`)." |
| §11 step 4 | "the unlinks and one directory sync run on core 0's writer thread right after a pass's sync" | "the renames into the pool, the unlinks and one directory sync ..." |
| §11 step 4 | "The filesystem frees a removed file's blocks at its last close, which can be a syncing thread's." | the same for an unlinked segment; "a pooled one's blocks are not freed" |

Beside them: `log_device.hpp:137-139` and `:194` (§2's last paragraph),
the comments of Z1, Z2, Z9, Z10 and Z11 (census §3), and
`docs/spec/client-manual.md:512-516`, where `wal_roll_body_hit`,
`_waited` and `_inline` gain a fourth outcome.

## 8. The one-core measurement (H1b)

`bench/v3.6.2/results-gf-s2-one-core-writer-placement-v3.6.2-35-ga87902f51.md`
`[measured]`, read by rules written before its cells
(`bench/v3.6.2/archive/gf/s2/plan.md`): 12 one-core cells, the device
probed before every one. Its findings are that file's; what the proof
takes from it is one line. **The one-core fall has no cause**: H1 was not
determined at GF-S1, H1b is not determined there, and H1c, formed there,
passed the one test written for it on three cells with where the
reactor's thread sleeps unread. On the means the arm is under A in all
three passes that ran the pair as built (-26.0 %, -23.3 %, -13.5 %), and
GF-R7 stands as the order wrote it.

## 9. The reading of §2's lemmas, and what follows

**CLA's reading, not a mark**: GF-R3 keeps the mark on each of (a) to (i)
for the operator, and no session's proposal stands in for it.

| | CLA's reading | what it rests on |
|---|---|---|
| (a) | **not proved** for R as the order's §2 writes it. (a1) holds; (a2) does not | §3 |
| (b) | holds under P1 to P3 | §4.1 |
| (c) | holds under P5 and the pool's names | §4.2 |
| (d) | holds under P4 to P7 | §4.3 |
| (e) | holds with E1; `recovery_torn_tail` changes meaning | §4.5 |
| (f) | holds, given (a) | §4.6 |
| (g) | holds under P3's two tests, with §4.7's constraint | §4.7 |
| (h) | holds under P3 and M3, with the same constraint | §4.4, §4.7 |
| (i) | holds | §4.8 |

"Holds" is "argued on paper from the lines named, under M1 to M3": every
one is still `[quiet-wrong]` and none has a cell.

**The one mark this stage makes is GF-Q7 (b)** - GF ends at the proof and
R is not built in GF - CLA's proposal adopted under auto gate (runner run
1796226625976), with its grounds, what was passed over and the plan that
follows in the order's §5a, "Recorded at GF-S2". No word of the
operator's exists on it.

**Recommendation**: an order of its own for KG-506, opened on the
operator's word, taking in this order (1) the threat model for (a2) -
whether bytes a client chose are in it - and with it the guard: G1, a
format event whose version the operator names, or G4 after its
conversion cost is measured at 4 and 8 cores; (2) what makes the arm wait
flushes out at 4 and 8 cores (KG-511); (3) the one-core cause, H1c first,
with the scheduler's tracepoints opened to the measurement; and only then
the cells of §6 and a build. / **Basis**: (a2) is a wrong answer with no
refusal; GF-S1's arm bought no rate at 4 and 8 cores while it waited
flushes out; three passes put the arm under A at one core on the means. /
**Trade-off**: KG-506 stays as GE left it - one sync class of 262 ms and
over, 20 to 30 % of the two spans a commit at 4 and 8 cores, and
transactions of 0.4 to 1.6 s - until that order closes.

## 10. Not done here

- No lemma was run. §3.3's construction is read from the formats and not
  attempted; C3 is the cell that would show the reader's half of it, on
  the device's bytes and not through a client. **Whether a client can
  place the bytes through SQL is not shown by C3 either**: that is a
  cell of its own (a table of `int64` columns or a spilled value, the log
  read back), unwritten.
- Whether a `varchar` value can carry a zero byte, and so a whole record
  header in one value, was not read; §3.3 rests on `int64` cells and on
  the kinds that are logged verbatim always.
- G1 to G4 are named with what each would cost by reading; none was
  spiked or measured.
- M1 to M3 are assumptions about the device and the file system; the
  host's kernel was not read (census §12).
- H4 and H5 are not measured: no build holds a pool.
