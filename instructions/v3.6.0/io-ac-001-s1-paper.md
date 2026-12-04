# IO-AC-001-S1 - the paper: what stands in the page image's place under C1, case by case and reader by reader, what happens when the guarantee stops, and what the log must say

Work order `instructions/v3.6.0/workorder-io-ac-001-page-written-whole.md`
§6 S1. Written by CLA on `wf-io-ac-001` at `ed1885b47`
(`v3.6.9-7-ged1885b47`), 2026-12-04 UTC, on S0's census
(`instructions/v3.6.0/io-ac-001-s0-census.md`). **Documents only: nothing
was built, run or measured.** C1, C2 and C3 are the order's §2.

Tags: `[source-read]` read in the tree at `ed1885b47` (engine files as at
`324066468`) or in the kernel at `v7.3.6`, with `path:line`; `[measured]`
quoted from S0 with its file; `[design]` CLA's, unbuilt; `[assumed]`
unverified.

**In one line**: every reader of a page image has a stand-in under C1
except one - **a torn page the guarantee did not prevent**, which C1 turns
from a heal into a refused mount, recovered only by a restore. No reader
answers wrongly for want of an image: the CRC32C still detects the tear
and redo's poison still refuses it (R5, R6). So H3 holds for every reader
but the heal itself, which is what C1 trades away by definition; a path D
snapshot and an open backup are covered only if **an open backup owes
images as today** (§2.5). The question C1 puts to the operator is
therefore not correctness but availability: whether a volume may be lost
to a restore when the device or the file system breaks a guarantee it
reported, in exchange for 7.5 to 19 % of scenario 5's log (S0 §4).

## 1. The premise C1 rests on, stated once

`[source-read]` Redo replays a record iff `record.lsn > page_lsn`
(`docs/spec/wal.md` §9). A page on disk that is **whole** - some version
the engine once wrote, entire - needs no image: its own `page_lsn` says
where its history stops, and every record after it is in the replay range
(WAL-before-data, `wal.md` §8). An image is needed only for a page that is
**not** whole: a write-out cut part way. So an image protects against one
event, a torn write-out, and nothing else; C1 is sound exactly where that
event cannot happen, and every case below is a way it can happen anyway.

`[source-read]` What detects a page that is not whole is the header's
CRC32C, at load (`page.md` §10); what refuses it is redo's poison
(`src/wal/redo.cpp:432-445`, `:634-638`). Neither reads the image. **Under
C1, both stay** (R5); only the heal is lost (R6).

## 2. The order's five cases (§2)

### 2.1 A volume that moves

The data file is copied, restored or snapshotted to a stack whose `statx`
reports no unit covering 8 KiB - another device, or, sharper on this host
(S0 §6), the same device under ext4, tmpfs or XFS without reflink.

- **The pages that arrive are whole** where every write-out before the
  move was atomic and the copy itself was whole (a fenced path B copy,
  B5; a restore's layout, which is checked, B9b). A torn copy is §2.5.
- **The next mount reads no unit** and, by R2, owes images from that
  mount's end. Nothing the earlier mount left needs an image: its pages
  are whole.
- **What can go wrong**: the mount reads the unit *once* (R2) and the
  volume is moved *under* a running engine - not a case: a running
  engine's file is not moved, and a copy of it is a backup (§2.5).
- **The log's statement (§4) is not what makes this correct.** Redo needs
  no image for a whole page whichever mount wrote it. CLA's reading
  `[design]`: the order's "or recovery cannot tell a page that needs no
  image from one whose image is missing" holds for diagnosis, not for
  correctness - a torn page is refused either way (§3, reader 1), and what
  the statement adds is the *name* of the refusal: "a guarantee the volume
  reported was broken" rather than "an image the engine owed is missing",
  which is a bug. That distinction is worth a record (§4); it is not a
  `[quiet-wrong]` guard.

**Stand-in**: none needed. The move costs nothing but the images the new
stack owes.

### 2.2 A guarantee that stops

An atomic write refused part way through a mount: `EINVAL` (a run the
engine split wrongly - a bug), `EOPNOTSUPP` (the file lost the mode: not
expected on one open descriptor), `ENOSPC` (XFS's copy-on-write needs new
blocks for every atomic write, S0 §2.3, so **a full file system refuses
an atomic write that a plain overwrite would take**), or `EIO`.

`[source-read]` What the refused write left on disk: for `EINVAL` and
`EOPNOTSUPP`, nothing (refused before I/O, `fs/read_write.c:1806-1823`,
`xfs_file.c:1168-1176`). For `ENOSPC` on the copy-on-write path, nothing:
the CoW fork is allocated before the data is written and the mapping
switched only by the end transaction (`xfs_file.c:796-866`, `:657`). For
`EIO` on either path, the guarantee is whole-or-nothing by its contract,
so the old page `[assumed]` - the kernel does not check the device's
claim (S0 §2.2), and XFS's holds only if its own log write succeeded.

**So the page on disk after a refusal is the previous whole version**, and
the log holds every record after it. Nothing is lost at that instant. What
is at risk is the *next* write-out of that page, which can no longer be
atomic: R3's sequence (§5) covers it.

**Stand-in**: R3's sequence - an image logged durable before any plain
write-out, and images owed for the rest of the mount.

### 2.3 A device that reports what it does not do

`[source-read]` The kernel takes NVMe's `NAWUPF` on the device's word:
NVMe has no atomic write command, so the driver's only check is that a
request lies within the limits the device reported
(`nvme_valid_atomic_write`, `drivers/nvme/host/core.c:985-1010`); nothing
checks that the device keeps them.
XFS's software path rests instead on its log and on the device honouring
flush and FUA - the premise the engine's own log already rests on.

- **Under C1 a lying device tears a page with no image to heal it.** The
  CRC32C detects it at the next mount's redo or at the page's first read;
  redo poisons it; the mount is refused `Corruption` naming the page
  (`redo.cpp:634-638`). A torn page redo does not reach would be refused
  at its first read by its checksum, never served; `[assumed]` unreachable
  for a tear by the crash being recovered, since a write-out in flight
  means a dirty page whose records are in range.
- **Nothing answers wrongly**: the CRC32C's miss is 2^-32 a torn page, as
  today. What is lost is the volume's availability: it opens only by
  restore and PITR (§3, readers 5 and 6).
- **There is no stand-in, and none can be built from the engine's side.**
  H5 (S3's power-loss cells under C2) is the only test of a device's word
  this order has, and it reads one host over one run's cuts.

**This is the case DB-Q4 (b)'s objection names**, and it stands in full:
the price of a wrong report is a refused mount, not a wrong answer.
`[design]` CLA's reading of which guarantee is the weaker: the device's
(`statx` `atomic_write_unit_max_opt` > 0, the queue's
`atomic_write_unit_max_bytes`), because nothing but the device's identify
page vouches for it; the file system's copy-on-write (`unit_max` with
`unit_max_opt` 0, this host) rests on what the engine's log already
trusts, at an allocation and an XFS log transaction a page (S0 §3). §6
carries the question.

### 2.4 The mount itself

`[source-read]` Images are off through the whole mount (DB-R2,
`wal.md` §10), so redo's write-outs and the mount's own checkpoint log
none, and "a tear of the mount's own write whose last image is below the
scan start stays refused" - **today's engine already has this refusal
class**; C1 does not add it.

- Under C1 the mount's own writes can be atomic, *if* the unit is read
  before the first write-out the mount issues (analysis and redo write
  through the pool, eviction included). That **narrows** today's gap:
  the mount's writes stop tearing where the guarantee holds. It requires
  the unit read at open, before analysis - R2's "read at mount" placed
  at the mount's start, not its end.
- **A refused atomic write during the mount** cannot follow R3 (images are
  off: an image logged inside redo is DB-R2's `[quiet-wrong]` ground).
  `[design]` CLA's proposal: the mount falls back to a plain write for
  that page and for every later write-out of the mount, which is today's
  behaviour and today's refusal class, and images are owed from the
  mount's end as R2 has it with the guarantee absent. The fall-back is
  logged at `warn` with the errno and the page.

**Stand-in**: none needed beyond today's - the mount's own tear is refused
as it is today, and C1 makes it rarer.

### 2.5 A snapshot backup (path D), and an open backup

`[source-read]` A path D copy is a snapshot "that does not freeze the
filesystem" (`backup.md` §5): a file-level copy of a running data file, or
a block snapshot of a state a crash would leave. Its torn page is passed
by B9b only where the backup's own log `[start, stop)` holds a whole-page
record of it, and refused by the three checks where it does not.

- **A block-level point-in-time snapshot** (LVM, a storage array) of a
  volume written under C1 is a crash state: every page in it is whole if
  every write-out was atomic and the snapshot is point-in-time at the
  block layer. **Unverified** `[assumed]`: whether a dm-snapshot origin
  passes `REQ_ATOMIC` at all (`blk_stack_atomic_writes_*` would give the
  origin no unit if the snapshot target reports none; S0 §2.2); method:
  read `drivers/md/dm-snap.c`'s limits at `v7.3.6`. If it reports none,
  the mount reads no unit while a snapshot exists and C1 is off.
- **A reflink copy** of a running file (`cp --reflink`, `FICLONE`) is not
  a reader: XFS takes the source's `IOLOCK` exclusive and waits for
  direct I/O in flight before it shares the extents
  (`fs/xfs/xfs_reflink.c:1703`, `fs/remap_range.c:320`, at `v7.3.6`), and a
  direct atomic write holds that lock shared (`xfs_file.c:796-866`), so the
  clone sees each atomic write whole or not at all: it is the
  point-in-time case above.
- **A file-level copy** (`cp`, `rsync`) reads each page under no fence. An atomic write protects a page from a
  *crash*, not from a *concurrent reader*: a buffered read racing a direct
  atomic write may see half of each (`[assumed]`: no kernel contract
  orders the two; method: read `iomap_dio_rw`'s invalidation against
  `filemap_read`). So **path D's tears do not come from the write and C1
  does not remove them**; under C1, the image that B9b would have found is
  not in the log, and the backup is refused at STOP or at the layout.
  Refused, not wrong - but a backup method that works today stops
  working.

**Stand-in** `[design]`, CLA's proposal: **an open backup owes images as
today.** From `BACKUP START` to its `BACKUP_END` (B3, B7) the write fetch
owes an image for every frame as C3 does, so B9b's log holds what it
holds today; C1's saving applies only outside a backup's window.
PostgreSQL does the same with `full_page_writes` forced on through
`pg_backup_start`/`pg_backup_stop`. The cost is the image volume during a
backup only. With this rule, readers 4, 5 and 6 (§3) are as today for
every backup.

The switch-on must make every frame owe its image at START (each frame's
`owes_image` set, as a writeback copy sets it, `device_page_store.cpp:2281`).
That alone is not enough: a frame dirtied inside C1's window with no
image, and not fetched for write again after START, is still written out
plain while path D reads the file, and its torn copy has no whole-page
record in `[start, stop)` - refused, where today it passes, because
today's image of it lies at or above its recLSN and so at or above `D`
(`wal.md` §10, "in the replay range of every anchor that could need it").
So START must also either **run a checkpoint to completion after the
switch and before it returns** (PostgreSQL's order: `pg_backup_start`
completes a checkpoint after forcing `full_page_writes`), so every such
frame is on disk before the operator's snapshot begins, or **have the
write-out image such a frame**, as R3's step 5 does (§5). Where the
window's closing record lies against `D` does not matter: `D` is the
redo start of an anchor already durable at START (B3), so every record
appended after START is above it.

## 3. H3's readers, each with its stand-in

The readers are S0's census §5. "As today" means the reader's input is
the same under C1 as under C3.

| # | reader | what the image gives it today | under C1 | stand-in | verdict |
|---|---|---|---|---|---|
| 1 | **mount redo** (`redo.cpp:429-445`, `:475-478`, `:552-569`, `:634-638`) | the heal of a torn logged-class page | a whole page needs no heal (§1); a torn one is poisoned and refuses the mount | **none for the heal**; the refusal stays (R5) | **no stand-in for a torn page.** This is C1's trade by definition (R6) |
| 2 | a split's pages at redo (kinds 30, 37) | a record of work | unchanged (order §7) | - | as today |
| 3 | `PAGE_INIT` at redo | a record of work | unchanged | - | as today |
| 4 | **a backup's log check (B9b)** (`restore.cpp:139-156`, `:336-357`; `backup.cpp:451-466`; `main.cpp:413-426`, `:516`) | passes a torn copied page the log rebuilds | inside a backup's window images are owed (§2.5) | §2.5's rule | **as today** with §2.5; without it, a path D tear is refused where it passes today |
| 5 | **a restore's mount** | reader 1 over `[start, stop]` | the pages reader 4 passed are healed by images §2.5 keeps; every other page is whole or was refused at the layout | §2.5's rule | as today with §2.5 |
| 6 | **point-in-time recovery** | reader 1 to a stop | the base backup is reader 5; the archive's records past the stop replay onto whole pages - the restored volume is not written to between its layout and the replay's end except by redo itself, whose writes are §2.4's | §2.5 and §2.4 | as today with §2.5; a tear of redo's own write during the replay is §2.4's |
| 7 | **an incremental chain (B16)** | the image's stamp on a page | a page changed after the parent's start is stamped by the record that changed it, under the hold that changed it (ED-S0, citing DB-S0's census); the sites that log after release are an index build's tree, a build's root and an unstamped `PAGE_INIT` logged at 0, none of them a write-fetch image, and all keep logging (`workorder-ed-backup-second-pass.md:195-205`); the CRC32C diff stays | the change's own record, and the CRC32C diff | **as today**: the write fetch's image stamp is not one of B16's needed stamps. `[assumed]` at the level ED-S0 argued it; method: re-read DB-S0's census for any site whose only stamp is the write fetch's image |
| 8 | counters (`sys.meta` `wal_image_*`) | counts | fewer | - | not a correctness reader |

**H3 - verdict** `[design]`, on paper: **H3 holds for readers 2 to 8**,
readers 4 to 6 only with §2.5's rule. **Reader 1 has no stand-in for a
torn page**, and none is possible: the heal *is* the image. By H3's
refutation clause ("S1 finds a reader with no stand-in; C1 is then not
offered for that case"), **C1 is not offered for a torn page** - which is
what R6 already says C1 is: a torn page under C1 is a refusal. So C1 is
offered only where a torn write-out is excluded by the guarantee, and its
whole risk is §2.3: a guarantee reported and not kept costs the volume
its mount.

## 4. What the log must say (R4)

**What it is for** (§2.1): naming, not correctness. Redo needs no
statement to stay correct; it needs one to name a refused tear inside a
C1 window as "the volume's guarantee broke" and not as "an owed image is
missing", which is an engine bug, and so that an older build refuses a
log it cannot name rather than replay it under a premise it does not hold.

**What it must say** `[design]`:

- **Where the window opens**: the LSN from which the write fetch owes no
  image - the mount's end, after the unit was read, with the unit's value,
  its source (device or file system, §6), and the data file's identity.
- **Where it closes**: the LSN at which images are owed again - R3's
  instant, `BACKUP START` (§2.5), or a clean shutdown's last record. The
  closing statement is durable before the first write-out that relies on
  the images it re-owes (§5 step 3).
- **Nothing about pages**: the statement is about the mount, not per page.
  A per-page "written atomically" flag would be a stamp on the page and a
  format event of `page.md`; it is not needed, because a page's history
  is whole by §1 whatever window wrote it.

**Where**: Q3. CLA's proposal stands as the order wrote it - a new record
kind at the mount's end (open) and at R3's instant (close), a named format
event as kind 35 was, with one difference the order did not see.
`[source-read]` Kind 35 is refused by an older build because it names a
page: redo reaches `ApplierFor` and refuses `UNKNOWN`
(`src/wal/redo.cpp:605-614`). A record that names no page
(`kInvalidPageId`) is skipped by redo whatever its kind
(`redo.cpp:546-549`), and analysis passes an unknown kind
(`src/wal/analysis.cpp:194-195`), so **a statement that names no
page is replayed past by an older build, not refused** - which R4 ("must
refuse such a log by name") does not allow as written. `[design]` Either
the record names a page an older build's redo reaches (whether one exists
that analysis may dirty harmlessly is unverified; method: read
`analysis.cpp`'s dirty-page entry for page 0 against `redo.cpp`'s page-0
handling), or R4's refusal is read as not owed here: an older build that
replays past the record loses nothing - the record changes no page, and a
torn page is refused either way (§1). That choice is Q3's. A superblock
field (Q3 (b)) would move `kSuperBlockVersion` and `y` for a statement
that corrects nothing.

## 5. R3's sequence: a page whose atomic write is refused

`[design]`. The writer is the pool's write-out (a checkpoint's writeback
copy or an eviction), holding a copy of the frame's bytes taken under the
frame's hold (`page.md` §8, §9).

1. **The atomic write of page `p` is refused** with errno `e`. The disk
   holds `p`'s previous whole version (§2.2); `p`'s copy is not marked
   clean.
2. **The mount leaves C1**: a mount-wide flag is cleared, under which the
   write fetch owes images as C3 does from this instant; every resident
   frame is marked owing (`owes_image`, as a writeback copy marks it), so
   a frame fetched for write after this point logs its image as today.
3. **The window's closing record** (§4) is appended with `e` and `p`, and
   made durable.
4. **Before `p` is written plain**, the copy is **re-taken under `p`'s
   frame hold and its image appended in that same hold**, then made
   durable; the re-taken copy is what step 6 writes. The image must not
   be of step 1's copy: the hold was released after that copy, so a
   record `M` of `p` may lie between the copy's `page_lsn` and the image's
   LSN `L`, and redo lays an image and then stamps the page `L`
   (`src/wal/redo.cpp:486-489`, `:514`), so `M` - replayed before the
   image, or skipped as poisoned - would be erased with no tear at all
   (`[quiet-wrong]`). Taken in one hold, no record of `p` lies between
   the image's bytes and `L`, as with the write fetch's image today.
   `p`'s recLSN is at or below its first dirtying record, below `L`, so
   every anchor whose replay range could need the image holds it
   (`wal.md` §10's argument, the image now logged at writeback instead of
   at fetch).
5. **Every other dirty frame** whose last write-fetch logged no image
   (fetched inside the window) is in the same state as `p`: its next
   write-out is plain and its on-disk version is whole but has no image
   in range for the bytes about to replace it. **Each is imaged at its
   write-out**, as step 4, before its plain write - the write-out path
   imaging what the write fetch did not. A frame imaged by a write fetch
   after step 2 needs nothing more.
6. **`p` is written plain.** A tear of this write heals from step 4's
   image at the next recovery, as under C3.
7. The mount stays out of C1 until the next mount re-reads the unit.
   `e`, `p` and the instant are reported in Q2's `sys` view and at `warn`.

Two properties the steps hold `[design]`:

- **No page is written plain without an image of the bytes it carries
  durable in the log first, appended in the hold that took those bytes**,
  from step 1 on - the condition C3 meets by the write fetch, met here by
  the write-out.
- **A refused image append at step 4 is a fail-stop**, as every image
  append is today (`wal.md` §10): the page is not written, and the mount's
  recovery finds `p` whole at its previous version.

Unverified `[assumed]`: that the pool's write-out can append to the log
on every path it runs on (the eviction reserve, a checkpoint's `system`
task) without a lock-order the log's append forbids; method: read
`device_page_store.cpp`'s write-out paths against `wal.md` §6 and
`page.md` §8 when S4 is designed.

## 6. Which guarantee counts (census §6)

| | device (`REQ_ATOMIC`) | file system (XFS copy-on-write) |
|---|---|---|
| read as | `statx` `atomic_write_unit_max_opt` > 0, the queue's `atomic_write_unit_max_bytes` | `statx` `atomic_write_unit_max` >= 8 KiB with `_max_opt` 0 |
| vouched for by | the device's identify page; the kernel does not check it (`nvme/host/core.c:985-1010`) | XFS's log, on the device's flush and FUA - the engine's own log's premise |
| on this host | none (S0 §3) | 4,096 to 4,194,304 |
| price a page | `[assumed]` a plain write's (H4) | an allocation, a remap and an XFS log transaction; fragmentation over a long random write-out, unverified (S0 §3) |
| full file system | as a plain write | `ENOSPC` where a plain overwrite succeeds (§2.2) |

`[design]` CLA's proposal: R2's "the unit read from the file at mount"
stands as written and **accepts both**; the mount records which one it
read (§4) and Q2's view names it. Basis: the file system's guarantee
rests on nothing the engine does not already trust; the device's rests on
a report the engine cannot check, which §2.3 prices. Trade-off: the
software path is the costlier per page and may be the one whose price
erases C1's saving (H4 decides).

## 7. `backup.md` B5 against B9b (census §5)

`[source-read]` B5 says path B's checks "still refuse a torn copied page".
B9b and the code say a backup's STOP check, path B's included, passes a
torn page where the backup's log holds a whole-page record of it
(`backup.cpp:451-466`, `restore.cpp:139-156`). **The code and B9b are the
contract**; B5's clause was written before ED-S2 added B9b. Corrected in
this stage: B5 now says the copier does not lean on the images, because
its fence keeps the engine's writes from tearing a copied page, and that
its checks pass a torn page only where B9b does. No behaviour changes.

## 8. The stop for Q1, and how it is handled

The order stops here for Q1 ("DB-Q4, again: may an image ever not be
owed?"), on which it says "CLA proposes no answer". This run is under the
operator's standing auto gate (runner run 1796357914789), which adopts
CLA's proposal where an order reserves a decision.

**CLA's proposal on Q1**: **not now - the image stays owed on every
write-out; DB-Q4's mark (a) stands.** Basis:

- the order forbids changing DB-Q4's mark without the operator's own word
  (§7, R1); an auto gate is not the operator's own word, so the only
  proposal it can adopt is the one that leaves the mark;
- C1 cannot be built before IO-AB-001's S4 (the data file direct; a
  buffered atomic write is refused, S0 §3), and IO-AB-001 is written, not
  opened (`instructions/milestones.md`);
- on this host the guarantee is the file system's, not the device's, and
  its price (H4) is unread;
- C1's whole cost is §2.3's (H3's verdict, §3); that is the availability
  trade DB-Q4 (a) declined, and nothing in S0 or S1 makes it smaller.

This is recorded as an adopted proposal, not a re-mark of DB-Q4: it leaves
DB-Q4 (a) exactly as the operator marked it.

Trade-off: 7.5 to 19 % of scenario 5's log stays paid (S0 §4), and under
pool pressure DH's no-image arm ran 24 % above the packed engine (DH's
`m3`; its 96 % share was the verbatim arm, not today's packed images).

Q2 and Q3 are not reached (each opens "if Q1 allows it"). Q4 and Q5 bear
on C2 (S2, S3), which waits for IO-AB-001's S4 whatever Q1 reads (order
§8); they are left unmarked for the stage that can open.

**The operator's own word on Q1 re-opens C1 in full**: this paper is the
input the order promised for it, and nothing in this stage closes the
question.
