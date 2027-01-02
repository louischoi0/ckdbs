# IO-AF-001-S0 - the census: what a step knows before it reads, what a hand-on has to be, and what the queue does with one

Stage S0 of `workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md`, on
`wf-io-af-001` at `97f5f75c2` (`v3.7.11-92-g97f5f75c2`). No engine code was
changed. The measurement is
`bench/v3.7.11/results-io-af-001-s0-v3.7.11-92-g97f5f75c2.md` ("the results
file"). Tags: `[source-read]` at `97f5f75c2`, with `path:line`; `[measured]`;
`[design]` CLA's, unbuilt; `[assumed]`. `V:` before a line number is
`src/exec/step_vm.cpp`, `D:` `src/server/command_dispatcher.cpp`. H, R, Q and C are
the order's.

## 0. The answers

- **H1 and H2 hold at every size read**: 53 to 95 % of a cold statement's time is
  its page reads (a key set of eight's are parked, not synchronous), and the never-miss sessions' p99 rises with it (§6).
- **More steps hold page ids ahead than the order lists.** A Cabin's set, a join's
  build map and a heap index entry carry a **page id**; the rest carry a key (§1).
- **No primitive names a btree leaf without fetching it**, and none asks whether a page is
  resident (§2, §3). Both are to be built for C1.
- **On B-ring a hand-on made by a running step does not leave the core until
  the step gives it back** (§4): with Q6 (a) a window there is worth nothing
  to a step that ends inside its slice, and to a longer one only past each boundary,
  unless the hand-on also submits.
- **B-thread's four threads bound the room at 3.9 times** for 64 pages, and the
  hint primitive IO-AE-001 built used three of them. Asking the kernel instead
  (`WILLNEED`) costs the core about 1 us a page and has no such bound (§5). It is a
  second form of the hand-on, put to S1 as Q10.
- **H4 is at risk from the naming, not from the asking** (§2): the window should
  not start until the step has missed once.

## 1. Every step that knows before it reads `[source-read]`

| step | what it holds, and when | what names the page | where it is read |
|---|---|---|---|
| index step (`RunIndexStep`, V:1574) | every tuple key of its range, sorted, before the first row | btree: the key; heap: the entry's rowid | `ResolveCollected`, one at a time; yields only outermost, every 1,024 or 2 ms |
| index union (V:2109) | the same, over every branch | the same | the same |
| streamed index step (`kIndexKeyStream`, V:2334) | a pass's rows, `room` at a time, few at first | the same | the same |
| ordered index step, both ways (V:2334, V:2496) | a leaf's matching entries | the same | `ResolveOrdered` |
| key set (`RunKeySetStep`, V:713) | every key, from the compile | the key | `AcceptByKey`; never yields |
| Cabin serve (V:2773) | the whole set | **the entry's page id**, a hint; else the key | twice a row: at the verify, then at the emit |
| a join's build map, replayed (`ProbeBuild`, V:1484) | the bucket | **the entry's page id** | `VerifyTupleAt`, one at a time |
| a join's inner probe by key (`RunPointStep`, V:693) | **one key**; the next ones are undecoded in the outer leaf, or, under an outer index step, in rows not yet read | the key | `AcceptByKey` |
| write by an index, a unique key, a list, a union (`CollectWriteKeys`, D:16190; the loop is `write_at`, D:20136) | every tuple key, sorted | the key: **a heap's rowids are read and dropped** (`rowids=nullptr`), so a heap row goes through its Keystone index or its rowid hint | `LocateByTupleKey`, exclusive |
| `FOR UPDATE`'s claim pass (D:20413) | as the write | the key | the same, shared |
| foreign key check over a child (`fk_check.cpp:171`) | the Cabin's set | the entry's page id, else the key | one at a time |
| unique check (`CheckUniqueKey`, `index_maintain.cpp:446`) | the run's keys; one or two as a rule | the key | one at a time |
| online index build's second read (`ReadRowAgain`, `index_ddl.cpp:272`) | a leaf's staged keys | key, or rowid | one at a time |

- **A Waystone trail** names a page id for each key it recorded, before the statement's first
  read (`AcceptByKey`'s replay, V:823). It is outside this order (its §7).
- An index's own leaves, in phase 1, are named one at a time by the right link.
- **The outer of C3's join is itself an index step in the common shape**, so its keys
  are in rows it has not read. A look-ahead in "the leaf it holds" (the order's
  C3) serves a walked outer only. For an indexed outer the join column is known early
  only where the index covers it.
- **Order §1.1 corrected**: four readers are refused a page, not three (`page.md` §12: the
  fourth is the column gather's step, PLAN-AE-002), and `SubmitWarm` is called at four places:
  D:968, D:2182, D:7394 and D:11233.

## 2. Naming a btree's leaf `[source-read]`

`BtreeSeekLeaf` answers a leaf's id, but by fetching the leaf: it is `DescendTo`
(`btree.cpp:266`) with the page dropped. The id is known one level
above, where `node.level() == 1` and `node.ChildFor(key)` are read
(`btree.cpp:385`). So the primitive is that descent ended at a level-1 node.

- It may meet a cold inner page, and then reads it as the step itself would a moment later.
- A tree that is one leaf has no parent and is not asked for.
- **One parent serves few scattered keys.** An inner node holds at most 678
  entries (12 bytes each in 8,144), so a relation of 16,384 leaves has 25 or more level-1
  nodes, and 64 scattered keys meet most of them: the order's "sorted keys share
  that parent for hundreds of leaves" is true of a clustered set, not of a scattered
  one.
- **Its cost on a resident step** `Estimate: up to half of phase 2's descent a row, 0.3 to 0.5 us
  of about 1 us (basis: 63 us for 64 resident rows, the results file; a naming descent makes
  all of the fetches but the leaf's; confidence: low).` That is not a cost H4 can
  miss.
- `[design]` **So the window starts at the step's first miss.** A step whose fetch
  was served by the pool names nothing. The store's miss count, read after each
  resolve, is the test; a resident step pays that compare and nothing else, and a cold one pays one
  read alone. On a heap naming is free (the rowid's page) and only §3's probe is saved.

## 3. The residency probe (R5) `[source-read]`

None exists: `DevicePageStore` answers `resident_pages()`, a count. What one takes is the
first half of a hit (`FetchAndPin`): at `cores = 1` one lookup in `frames_`; above, one
hold of the page's stripe (`page_stripe`, 16 of them) around the lookup and the
`loading_` test. The five acts the stripe admits read `frames_` and write one frame;
this one writes nothing, so it keeps their rules. It must not bump `usage`, move `hits_` or
pin. A page another core is loading is "asked for already".

## 4. What the queue does with a hand-on `[source-read]`

| | B-thread | B-ring |
|---|---|---|
| an id past the file (R2) | `ReadAt` refuses it, the status dropped; no device read | `WarmTarget` says no, `WarmPage` is called **on the asker's core** and refuses it; no device read |
| a freed page, a divided leaf's old page | read, the bytes dropped | the same |
| a full queue (R3) | **never full**: a deque with no bound; the order's "learns full" has no subject | `free.empty()`: read where it is asked, on the core |
| when the read begins | at once: the `notify_one` wakes a thread | **at the reactor's phase 5** (`Scheduler::SetSubmitHook`, `expeditor.cpp:3024`): `SubmitWarm` only writes the ring's tail |
| when its slot is free again | at the read's end | at phase 1, when the core drains it |
| cost to the asker | an allocation, a mutex, a futex wake | an allocation and a queue entry; the system call at phase 5 |

**Phase 5 is the finding.** An index step under 1,024 rows and 2 ms, a key set, an
inner step and a write's key loop hold the core from their first row to their last. On B-ring everything
they hand on is submitted after they have read it themselves. An outermost index step of more cold
rows reaches a boundary after about 2 ms, some 50 to 60 reads, and what it has handed on leaves there. Three ways out, for
S1 and S2: the hand-on submits what is queued (`io_uring_enter`, one call a window); the
step yields once after its first window (Q6 (b)), which serves the outermost step
alone; or the hand-on does not use the queue (§5).

**The refusing entry point** (order §1.4) was built and withdrawn by
IO-AE-001 (`git show 55edb2139`: `DiskQueue::TrySubmitHint`, `EnqueueHint` a backend). It
answers R3 and H6 as built: a second deque on B-thread, served behind the statements' and by at
most three of the four threads; a quarter of the ring's entries kept for statements.
It does not submit either, so phase 5 applies to it.

## 5. A second form of the hand-on: the kernel asked `[design]`

`posix_fadvise(fd, offset, 8192, POSIX_FADV_WILLNEED)`: the kernel starts the read into its
own cache and returns. What it leaves is what `WarmPage` leaves, so R1, R2 and R4
hold as written, and R4's exception for the direct file too.

| | through the disk queue | `WILLNEED` |
|---|---|---|
| on the core, a page | an allocation, a mutex and a wake (B-thread) | one system call, 0.95 to 1.25 us `[measured]` |
| 64 cold pages, whole `[measured]` | 775 us at four threads, 268 at 32 | 555 us, read by the asker itself behind the asks |
| 512 cold pages, whole `[measured]` | 5,928 us at four threads, 1,583 at 32 | 2,771 us |
| B-ring's phase 5 | applies | does not |
| a statement's parked read (H6) | shares its threads or slots | takes neither; both meet at the device |
| "full" (R3) | the queue's to say | not known; whether the call waits where the device's own queue is full is `[assumed]` not at a window's width |
| in flight, counted (Q9, R8) | yes | what was asked is countable, what is still in flight is not |
| the simulator (S2's cells) | the deferred queue | a device call the memory device has to model |

IO-AE-001-S4 found the same effect by accident: a refused `RWF_NOWAIT` read starts the
device's read (KG-093). `WILLNEED` is the call that says so.

`Recommendation: S2 builds the hand-on as one device call (PageDevice, WILLNEED under the
file device), and the queue's hint as the other arm of the same sweep. / Basis: the table;
the default backend's three hint threads would read 64 pages about three times as fast as the
step does alone (between two threads' 2.0 and four's 3.9; three were not run), and the ring needs a submission it does not make. / Trade-off: nothing counts
what is in flight, so Q9's one instance bound cannot be kept by counting, and a
window's width is the only limit.` It is Q10, S1's to mark.

## 6. What was measured `[measured]`

The results file has the cells. In short, `cores = 1`, a pool a quarter of the
relation, medians of three rounds:

| shape | cold p50 | warm-cache p50 | the reads' share of the cold time | never-miss p99, cold and warm |
|---|---|---|---|---|
| index, 8 scattered rows | 368 us | 35 us | 89 % | 1,092 us, 400 us |
| index, 64 scattered | 2,628 us | 174 us | 92 % | 3,235 us, 376 us |
| index, 512 scattered | 20,011 us | 1,399 us | 94 % | 13,440 us, 772 us |
| index, 64 clustered | 351 us | 64 us | 72 % | 727 us, 347 us |
| key set, 64 | 3,108 us | 186 us | 86 % | 2,190 us, 379 us |
| join, 64 inner probes | 2,720 us | 397 us | 91 % | 3,262 us, 464 us |
| `UPDATE` by index, 64 | 4,107 us | 871 us | 78 % | 4,551 us, 1,119 us |

- **A heap reads as a btree does** at every size (64 scattered: 2,616 us against 2,628).
- **Clustered rows are not free**: 64 rows are on 10 pages, of which the pool holds
  one or two; the kernel's own read-ahead takes each read left from 46 us to 29, and 512 rows still
  cost 1.9 times the warm cell.
- **The key set parks eight times and reads about 41 more pages on its core** (KG-093).
- **What a window could reach** `[measured]`: with the client asking for the row pages by
  `WILLNEED` as it sends the statement, the asks inside the time taken, 64 scattered
  rows take 403 us (btree) and 399 us (heap), a key set 320, the join 442.
  `Estimate: with B-thread's four threads 0.8 ms for the same 64 rows (basis: 51 reads at
  depth.txt's rate for four threads, and the 8 % that is not reads; confidence: medium).`

## 7. Adjacent pages, and leaf chains against file order `[measured]`

**A window's pages are next to each other only where its rows are.** Of N scattered
pages of 16,384, the share right after another of the set is 0.04 % (N = 8), 0.4 % (64)
and 3.1 % (512), as (N - 1) / 16,383; of a clustered set, all but one. Merging has no subject in a
scattered window (order §7).

**Leaf chains** (`tools/io_af_s0_leaf_order.py`): the step from a leaf to the next
of its chain, on the archive's 10-warehouse volume as loaded, and on a copy after
75 s of its own mix (139,313 new orders; server `v3.7.3-7dd41a05f`, the volume's own):

| relation | leaves, loaded and churned | next page | 2 to 16 pages ahead | 17 to 128 pages ahead | elsewhere, backward included |
|---|---|---|---|---|---|
| order lines | 47,640 and 72,780 leaves | 0.7 % and 0.5 % | 97.7 % and 64.1 % | 1.3 % and 12.0 % | **0.2 % and 23.5 %** |
| stock | 47,628 leaves, unchanged | 0.0 % | 99.1 % | 0.8 % | 0.1 % |
| customers | 30,007 leaves, unchanged | 10.0 % | 89.1 % | 0.5 % | 0.4 % |
| orders | 3,306 and 4,965 leaves | 0.0 % and 0.0 % | 0.0 % and 0.0 % | 87.2 % and 58.1 % | 12.8 % and 41.9 % |
| items | 1,516 leaves, unchanged | 44.6 % | 55.4 % | 0.0 % | 0.0 % |
| new orders | 551 and 727 leaves | 0.0 % and 0.0 % | 0.0 % and 0.0 % | 10.9 % and 0.0 % | 89.1 % and 100.0 % |

- Four loaders side by side interleave their relations' pages, so almost no leaf is
  followed by its neighbour, and a run of adjacent pages read as one request would merge
  nothing there.
- 16 pages are Linux's default read-ahead (128 KiB) and 128 this host's (1,024 KiB, `read_ahead_kb` of
  the volume's device). **Churn sends the growing relations' chains past both**: order lines from 0.2 to
  23.5 % past the larger in 75 s. What the kernel does with such a chain was not measured.
- This order's rig, loaded by one session, is the other end: 99.8 % next.
- It is evidence for the walk (IO-AB-001-Q4), which no stage here builds.

## 8. The archive `[measured]`

By `tools/io_ae_s0_archive.py`, IO-AE-001-S0's kept script, run again: the order's last row of §1.2
stands, 2.76 to 2.77 page reads a transaction at C03 and 1.32 to 1.45 % of its time. Of
those reads 26.9 % are an index's rows and their index (customers by last name at 2.5 reads a call, orders by
customer at 0.8). `Estimate: a perfect window at C03 is worth under 0.4 % of a transaction's time (basis:
26.9 % of 1.45 %; confidence: high for the bound).` The order says as much and claims nothing there.

## 9. The rig

`tools/io_af_s0_premise.py`; its docstring is the definition. Where it leaves the order:

- **The page cache is kept from answering by emptying it of the file before each statement**
  (`POSIX_FADV_DONTNEED`, outside the time taken), not by DE's memory-limited scope. The
  scope answers part of the reads from what it has not yet reclaimed, and killed the server in
  IO-AE-001-S1. **It makes the cold cell the worst case**: no page of a statement's is in
  the operating system's cache, where a real host's holds some.
- **The write runs paced only.** Back to back it dirties a 4,096-frame pool faster than the
  writeback empties it and is refused (`buffer pool full`), in the smoke run.
- `cores = 1` and the default backend: no hand-on exists, so Q8's second backend
  has nothing to show here but eight parks of a key set. S2 runs both.

## 10. The hypotheses, as S0 leaves them

| | |
|---|---|
| H1 | **holds** at 8, 64 and 512 rows, scattered and clustered, btree and heap |
| H2 | **holds** for the key set past its eight, the join's inner probe and the write's locate, each read apart |
| H3 | S2's. The `ask` cell says there is room: at p50 3.5 to 7.3 times for an index's scattered rows, 4.5 to 9.9 for a key set, 5.6 to 6.6 for the join, 1.2 to 2.2 for clustered rows |
| H4 | S2's, and at risk from naming (§2) |
| H5 | S2's sweep |
| H6 | S2's. Under `WILLNEED` its subject is the device's queue, not the engine's |

## 11. What S0 did not do

- No suite: no build input changed. No overhead: the close's.
- `io_uring` was not read as a hand-on; its depth figures are IO-AA-001-S1's.
- The Cabin serve and the build map are named in §1 and were not measured.
- Whether `WILLNEED` ever waits on a full device queue was not measured.
- The churn cell is one run of 75 s on one volume.
