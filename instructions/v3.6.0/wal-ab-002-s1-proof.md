# WAL-AB-002-S1 - the proof for H2: the pool may hand over its newest file - no lemma's argument uses the take's order, one exposure already accepted (KG-513) may be made easier to meet, and the preparer's read of a taken body adds no state a crash can leave

Written by CLA on worktree `wal-ab-002-pool-read-fixed-device`, cut from
`0d2b49daf` (`origin/dev`, `v3.6.5-26-g0d2b49daf`), under the operator's
standing go-ahead of 2026-12-03 (go-ahead-achieving-milestone). Documents
only: **no build input changed and nothing was built or run.** The order
is `workorder-wal-ab-002-pool-read-on-a-fixed-device.md` (H2, R3, Q3);
GF's proof is `gf-s2-proof.md` (model M1 to M3, protocol P1 to P8, lemmas
(a) to (i)); WAL-AB-001's is `wal-ab-001-s1-proof.md` (M4, M5, lemmas K,
L, F, S, §6's H8). Those names are used here as those files define them.

Tags as the order's. A line number is `[source-read]` at `0d2b49daf`.
**A lemma here is an argument from the lines it names; S2's cells are
its guards (§5).**

**This document is for the operator's own mark (Q3, R3).** The standing
go-ahead does not reach it: Q3's own proposal is "the operator's own mark
on S1's document", and that is what the order adopts. S2 does not open
until the operator marks it.

**Marked 2026-12-03**: Q3 is accepted as CLA's proposal, adopted under
auto gate (runner run 1796310693298) - the runner's prompt for that run
reaches a `[quiet-wrong]` item; it is not the operator's own mark, and the
operator may reverse it (the order's §5, Q3).

## 0. The result in five lines

1. **H2 holds** for every lemma of the two proofs: none uses the order in
   which the pool hands over its files. Each argument uses only that a
   pooled file was retired in this run (P2, P3), whole and synced below a
   durable redo start (§4.3 and §4.4 of GF's proof), is in the pool only
   after its directory sync (P4), and is the build's after the leftover's
   unlink (P5). Each of those is a property of **every** file the pool
   holds, so it holds of whichever one is taken (§2).
2. **One route may be made easier, and no bound moves**: GF's (a2) route and
   WAL-AB-001's H8 ask a planter to know which earlier segment's bytes lie
   under a later one. With the newest taken, the body is the file pooled
   last, which needs no count of the pool to name; under either order it
   is a function of what `sys.meta` prints (`wal_pool_*`,
   `wal_segments_removed`, the append point), and that the newest is
   easier to predict in practice is not shown. Lemma F's 2^-32 does not use which segment it is (the key is
   drawn after the residue is fixed, whatever residue it is); H8's case is
   KG-513's, already accepted with nothing built (WAL-AB-001-Q4 (a)), and
   its condition may be met more easily, by an amount not quantified (§3).
   `[quiet-wrong]`, listed for Q3.
3. **The preparer's read** - the body built ahead, where it is a taken
   one, read whole before it is offered to a roll - writes nothing,
   renames nothing and opens nothing new; a crash between the take and the
   read, or inside it, leaves what a crash after the take leaves today: a
   temporary file of number `n` holding an earlier segment's bytes, which
   lemma (c) covers (§4).
4. **What changes in the tree** (S2, §1): P5's "oldest" becomes "newest"
   in `log_device.hpp`, `file_log_device.hpp` and GF's protocol as the
   tree carries it; `TakePooled` and `MemoryLogDevice::TakeBody` take
   `back()`; `BuildAhead` reads a taken body. No format, record or
   superblock field moves.
5. **Three items this stage adds** (Q9 to Q11 of the order, §6): where the
   read runs, what a failed read does, and how S2 shows that the read
   happened. CLA's proposals, adopted on the standing go-ahead.

## 1. What S2 builds `[design]`

- **P5'**: *"A body is taken only inside the body's build, after the
  leftover temporary file of the number being built has been unlinked:
  the pool's **newest** file is renamed to that temporary name, never
  over a file already there."* `pool_` is appended to only after a
  batch's directory sync (`src/wal/file_log_device.cpp:1097-1116`), in
  the batch's order, so its back is the file pooled last.
- `TakePooled` pops `pool_.back()` (`src/wal/file_log_device.cpp:493-494`
  today pops the front); `MemoryLogDevice::TakeBody` the same
  (`src/wal/memory_log_device.cpp:59-60`), so the simulation's device and
  the file device agree. `tests/wal_body_pool_test.cpp:243-263`
  (`ThePoolIsBoundedAndHandsOutItsOldestFirst`) pins the oldest today and
  is turned to the newest.
- **The read** (Q9 (a)): in `BuildAhead`, after `BuildBody` returns a
  body that `TakePooled` handed over, and before the header is written
  over its first block, the preparer reads the file whole - 1 MiB `pread`s
  into one buffer, discarded - so its pages are in the page cache when the
  log reaches them. A body the build zeroed is not read: its pages were
  just written. A take made inline by the creating roll
  (`CreateSegmentTimed` -> `BuildBody`, `:711`) is not read: there the
  read would be the roll's own wait, which is what Q10 of WAL-AB-001 was
  written to take off it.
- **A failed read** (Q10 (a)): the taken body is closed and its temporary
  name unlinked, and nothing is prepared - as a failed header write drops
  a built or taken body today (`:584-588`; a failed `BuildBody` removes
  its own file, `:529-533`, and `:577-578` returns); the creating roll
  then builds or takes inline. `BuildBody` does not report whether it
  took or built: S2 has it say so.
- **A count**: `BodyPoolCounts` gains `read` (bodies the preparer read
  whole) beside `taken` (Q11 (a)); `held` stays derived. The counts are
  summed over cores where they are reported (the order's R7), which is
  S2's other item and not this proof's.

## 2. Every lemma, re-read for the take's order

"Uses the order" means: the argument names which of the pool's files is
taken, or rests on a property that one pooled file has and another lacks.

| lemma | what its argument uses of the pool | uses the order? |
|---|---|---|
| GF P1 to P4, P6 to P8 | that the pool is emptied at an open (P1), holds only this run's retired files (P2, P3), each whole, unshared, one link (P3), counted pooled only after its directory sync (P4); a taken body becomes the creation's (P6); no descriptor (P7); the hold and the pin (P8) | no: each is a property of every member, checked at entry (`:1063-1075`, `:1097-1116`) |
| GF (a1), §3.2 | a record an earlier segment `m` of this run wrote names an LSN in `[m x S, (m+1) x S)`, below `n x S`; the reader's `lsn` test refuses it | no: true of every `m < n` |
| GF (a2), §3.3 | step 3: "under P5 a file retired as `m` becomes the body of a segment a bounded number of rolls later" - the planter's prediction of `o` and `n` | **its step 3 names the order** (§3), and its "a bounded number of rolls later" no longer holds for a file left at the pool's front (below); the lemma's verdict, under C1', is lemma F's, which does not |
| GF (b), §4.1 | P1 to P3 | no |
| GF (c), §4.2 | the take looks at pool names only and comes after the unlink at `:519-521` | no: every pool name fails `ParseSegmentNo` and is not a temporary name |
| GF (d), §4.3 | "the take needs the file in the pool, which needs the directory sync after its rename to have returned (P4)"; a detached segment's `written == synced` | no: `pool_` holds a name only after that sync (`:1116` after `:1097`), and every detached segment lies below a durable anchor's redo start |
| GF §4.4, Z10 and Z11 | a pool file's every byte synced before its detach; its extents durable from its first build's `fsync` (M3) | no: of every member |
| GF (e), §4.5, E1 | the seal and the tail; E1 at every seal, pooled or not (`raft-marks-2026-12-03.md` §11, item 2) | no |
| GF (f), (g), (h), (i) | whole-file copies; the link count and extents; `named_end_` | no |
| WAL-AB-001 lemma K, §4.1 | "every pooled or poolable `m` is at most `n - 2`" when `StartSegment(n)` runs, because a detach takes only segments below the last (`stream.cpp:378` in that proof, at `1d57650ef`; `stream.cpp:416-420` here) | no: a bound on every member. With the newest taken, `m = n - 2` can be met whenever the last batch pooled `n - 2` (the detach's bound follows the durable redo start, so how often is not read here); K's argument covers it - `m`'s last write, its seal's flush, precedes `StartSegment(m + 1)` and so `StartSegment(n)` |
| WAL-AB-001 lemma L, §4.2 | what of a key or a tag leaves the engine | no; the read (§4) returns nothing to anyone |
| WAL-AB-001 lemma F, §4.3 | the four bytes at `p + 4` are residue fixed before the key (K), zeros, or the stream's non-tag bytes; M5 | no: F holds for residue of any segment; it does not use which |
| WAL-AB-001 lemma S and the count, §4.4 | the open's scrub over the last segment | no |
| WAL-AB-001 §5 (H2 for C1', C2, C4) | the table of GF's lemmas above | no |
| WAL-AB-001 §6, H8 | "for another writer's record if the planter knows that record's bytes in the lost sectors" | **which segment meets its condition changes, possibly to one easier to name** (§3); its statement does not change |
| WAL-AB-001 §6.2, E2 | the header the scrub keeps | no |
| WAL-AB-001 §7, C2 | the volume identity | no |

**A body's age** (the order's H2 names "a body's age bounding what
residue it holds" as a refutation). With the newest taken, the pool is a
stack: while retirements keep it from emptying, the files at its front
are never taken and stay to the run's end (P1 removes them at the next
open), so a taken body's residue can be any earlier segment of the run,
and up to `kMaxPooledBodies - 1` files can sit unused - disk the pool
already holds today when full, not more. No lemma above bounds a body's
age: (a1) and K need only `m < n` and `m <= n - 2`, (b) only "this run",
F only "fixed before the key", §4.4's Z10 and Z11 only "synced before its
detach". Under the oldest-first take a pooled file is taken within
`kMaxPooledBodies` takes; that bound is what GF's (a2) step 3 states and
what this order gives up, and no lemma but that step reads it. One stated
exposure lengthens without changing its statement: GF §4.7's constraint (a
link or a reference copy made after P3's test) now has a front file's
whole stay in the pool, up to the run, to be met in before the file is
taken.

**DY's adoption** (`AdoptPrepared`, `:595-622`) compares a prepared
header byte for byte and enters the body clean; with a taken body that
was read, the counts' "nothing unsynced" holds as before - a read
dirties no page.

## 3. What the order does change: which bytes lie under a segment `[quiet-wrong]`

With the oldest taken, the body of segment `n` is the file pooled
earliest among up to four (`kMaxPooledBodies`). With the newest, it is the
file pooled last (`pool_`'s back, `:1116`) - not always the segment
detached last: a detached segment the pool's bound, P3's tests or a
failed directory sync turned away was unlinked, not pooled. Under either
order the segment `m` under `n` is a function of what `sys.meta` prints
(the append point, `wal_segments_removed`, `wal_pool_pooled`,
`wal_pool_taken`, `wal_pool_held`); under the newest it is, in the
common case, the one pooled last, which needs no count to name. That this
makes it easier to predict in practice is a reading, not shown here.

- **For (a2) under C1'** this gains the planter nothing. Lemma F's bound
  is over the key, which is drawn in `StartSegment(n)` after every byte of
  residue was fixed (lemma K), and M4 makes it independent of the residue
  whichever segment's it is. A planter who knows exactly which `m` lies
  under `n`, and every byte of it, still meets a tag at a new input. GF's
  step 3 was written for a reader with no key, where the planter's
  knowledge was the route; the pool is built only on segment version 3,
  where every reader applies the key (`wal-ab-001-s1-proof.md` §4.6, "a
  reader that does not apply it").
- **For H8** (a torn record over residue, KG-513) the condition "the
  planter knows that record's bytes in the lost sectors" is used by
  laying `X` in the segment whose file will lie under the tear, at the
  offset the record will have (WAL-AB-001 §6.1's table): the planter must
  name that segment. The take's order changes which segment that is.
  **No bound depended on it**: WAL-AB-001's §6.1 states the case by
  construction without naming which file is taken, and its Q4 (a) built
  nothing for it. The exposure's
  statement stands; that it may be met more easily is recorded here and in
  KG-513's line at S2.
- **Recommendation**: accept, as Q3's mark. **Basis**: no lemma's
  verdict and no stated bound moves; the one route possibly made easier is a case
  already accepted with its guards named. **Trade-off**: KG-513 may be wider
  in practice by an amount this document does not quantify; a reader who
  wants it unchanged keeps the oldest-first take, and then the preparer's read (Q9)
  alone carries the cold body (S5: the 11 bodies taken read 0 to 7 MiB of 64 in the cache at
  their last sighting in the pool, so the read would be of a cold body at
  nearly every take).

## 4. The preparer's read, and a crash around it

- **What the read touches.** The descriptor `BuildBody` returned, opened
  by the temporary name (P7; `:508`); `pread` only. No byte is written,
  no name changes, no descriptor outlives the build but the one already
  kept as `prepared_fd_`. The buffer is discarded; no byte of it is
  copied into a page, a record, a reply or a log line (lemma L's list is
  unchanged).
- **Where the file stands while it is read.** Under `<segment n>.log.tmp`,
  renamed there by the take (`:500`), its first block an earlier
  segment's header, its other blocks residue, `prepared_no_` not yet `n`.
  `prepare_mutex_` is held across the read as across a build (`:547`), so
  a creating roll of `n` that arrives waits on it, or its `AdoptPrepared`
  answers `kNotReady` (`:604-608`) - the existing paths for a body not
  ready.
- **A crash between the take and the read, or inside the read.** The
  device holds what it holds after a crash between the take and the
  header today: the rename to the temporary name is or is not durable
  (M2), and the file under either name holds an earlier segment's bytes.
  Under the pool name the next `Open` unlinks it (P1); under the temporary
  name `Open` does not adopt it (`ParseSegmentNo`), and the build of `n`
  unlinks it before anything is taken or built (lemma (c);
  `:519-521`). The read adds no state: a read changes nothing on the
  device.
- **A read that fails** (Q10 (a)): the body is dropped - descriptor
  closed, temporary name unlinked - and nothing is prepared; the creating
  roll builds or takes inline. An unlink that does not reach the disk
  leaves a temporary file, the case above.
- **Its cost, not its correctness**: the read holds `prepare_mutex_` for
  as long as a cold 64 MiB read takes, where a take holds it today for a
  rename, an open and the header's write and sync only. A creating roll
  that meets it blocks on the mutex (`:662-667`) for the rest of the read
  (`SegmentCreateTiming::body_wait_ns`) - the roll's wait §1 keeps off the
  inline take, here met when the preparer is late. S3 reads that wait.

## 5. The guards, each with the cell whose absence fails it (S2)

| guard | cell | fails if |
|---|---|---|
| P5' (newest) | `wal_body_pool_test`: pool two retired files, roll once; the new segment's inode is the second's | the take is the front |
| the memory device agrees | `MemoryLogDevice` with the pool on: the body taken carries the bytes of the segment pooled last (not retired last: a batch over the bound pools its lowest numbers, `memory_log_device.cpp:269-270` as `file_log_device.cpp:1061-1062`) - the same retire sequence, overflow included, run on both devices takes the same segment's bytes | `TakeBody` takes the front |
| the read happens | a pool of one, a body asked for ahead: after `BuildAhead`, `body_pool().read == 1` and `taken == 1` | the read is skipped |
| the read precedes the offer | `AdoptPrepared` of `n` answers `kNotReady` until `BuildAhead` of a taken body returns (`prepare_mutex_` held across the read; the cell asks with a header, since the stream's ask is headerless, `stream.cpp:591`, and blocks the read in a seam) | the read runs after `prepare_mutex_` is released - a cost guard, not a correctness one: a `pread` beside the log's appends changes no byte |
| a failed read drops the body | the read made to fail (a seam S2 adds, as `SetDirSyncSeamForTest` fails the directory sync today, `wal_body_pool_test.cpp:427-441`): no prepared body, the temporary name gone, the roll builds | a failed body is offered |
| (c) after the read | `FileLogDevice` only (`MemoryLogDevice` has no temporary name): the state a crash after the take and the read leaves - `<n>.log.tmp` holding an earlier segment's bytes, laid as `ALeftoverTemporaryFileIsRemovedBeforeTheTake` lays it (`:400-416`) after a take - then a reopen: it adopts nothing of `n`, and the next build of `n` unlinks the leftover | a leftover is adopted |

## 6. Items this stage adds to the order, CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q9 | Where is a taken body read? | by the preparer, in `BuildAhead`, before the header; an inline take is not read | (b) also inline; (c) `posix_fadvise(WILLNEED)` instead of a read | adopted on the standing go-ahead |
| Q10 | What does a failed read do? | the body is dropped as a failed build is; the roll builds or takes inline | (b) the body is offered unread | adopted on the standing go-ahead |
| Q11 | How is the read shown? | a count `read` in `BodyPoolCounts`, beside `taken` | (b) no count; a cell's `mincore` | adopted on the standing go-ahead |

Reasons: Q9 (a) - S5 measured that a cold body's cost is paid by the
commits that write into it (64 to 177 µs a write against 1); a read on the
preparer moves it off every append path, and an inline read would put it
on the roll's. (c) is advice the kernel may drop, and no reading on this
host shows it bringing a cold body back whole: S5's W arm asked for it and
also read short files whole (`results-wal-ab-001-s5-v3.6.4-34-gc93ee5bab.md`,
the arms' table), and `cacheprobe.sh`'s output was not kept. Q10 (a) - a read error on a retired
file says its blocks are not to be trusted; the build path is always
there. Q11 (a) - H7 and H3 need to tell a read body from an unread one,
and a cell needs a count it can pin.

## 7. Not done here

- No cell, no build. §5's cells are S2's.
- KG-513's width under the newest-first take is not quantified.
- Whether the page cache keeps a read body until the log reaches it is
  S3's measurement (H3), not a lemma: the reclaim S5 saw on this host has
  no established cause.
