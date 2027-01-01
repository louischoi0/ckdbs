# Work order IO-AF-001 - pages a step already names, read ahead of it: an index step's rows, a key set and a join's inner probe handed to the disk queue before the step reaches them, the premise measured before anything is built

Status: **OPENED 2026-12-31 under auto gate** (runner run 1798751116328, on the
operator's standing word; the marks are §5a), **CLOSED 2027-01-01 under auto gate: the window of an
index step, a key set and a write's key loops is built behind `read_ahead_pages`, 16 pages by default; a join's inner probe is not built.
H5 stands - one width serves every shape read - so IO-AF-002's gate does not open.** Written
2026-12-29. New letters in `IO`
(`docs/rules/rule-document-ids.md` rule 2.3). **Drafted as
`IO-AE-001` and re-lettered before its first commit**: `IO-AE-001` was
taken the same hour by `workorder-io-ae-001-a-key-warmed-ahead.md`
(`WARM`), written in another session and pushed first, and that order
keeps `IO-AE-002` for its own follow-up. **Exploratory first**: S0
measures and builds nothing in the engine, and one of its outcomes is that
nothing is built (Q1). IO-AF-002, written the same day, is the plan surface
this order's close decides on.

Written by CLA in a claude.ai session on `io-ae-read-ahead` from `f878c328`
(`origin/dev` as it then was; committed on `7c4d4df7`, two commits of
documents later), documents only, on the operator's words of 2026-12-29 (KST),
given in Korean and rendered in `raft-marks-2026-12-29.md` §6. **Nothing was
built for this order, no suite was run, nothing was measured and no
`critics-developer` review was made of it.** Inside this file `S0`, `R1`,
`Q1` are `IO-AF-001-S0`, `-R1`, `-Q1`.

Tags: `[source-read]` at `f878c328`, with `path:line`; `[measured]` quoted,
with its results file; `[design]` CLA's proposal, unbuilt; `[assumed]`
unverified; `[operator]` the operator's word; `[quiet-wrong]`.

Related: `workorder-io-ae-001-a-key-warmed-ahead.md` (IO-AE-001, `WARM`:
what the two share is §1.4); `docs/spec/page.md` §12; `instructions/v3.4.0/workorder-de-page-read-off-the-reactor.md`
(DE: C1, DE-Q7, DE-Q9); `instructions/v3.6.0/workorder-io-aa-001-completion-queue.md`
(the seam); `instructions/v3.6.0/workorder-io-ab-001-data-file-direct.md`
(Q4, and what direct takes away); `docs/inflight/known-gaps.md` KG-093,
KG-462; `docs/spec/index.md` IX3; `docs/conceptnotes/cn1-agent-operable-optimization-surface.md`
§5.

## 0. What IO-AF-001 is

`[operator]` The operator asked whether an agent, as a client, should be
able to set how pages are read - block I/O, prefetch - by range or by
query. CLA answered that the setting has nothing to set yet: the engine
reads one page at a time and reads none ahead. The operator's word was to
write the milestones in the order CLA recommended: measure, build one
fixed form, and only then open a setting.

`[design]` This order is the first two. It reads what the pages a
statement **already names before it reads them** cost while they are read
one by one, and - past a gate - hands them to the disk queue ahead of the
step. It adds no reader of a page's bytes and changes no statement's
control flow; that is why it can reach the readers DE could not convert.

## 1. Survey

### 1.1 What the code does `[source-read]`

- **Nothing is read ahead and no read is merged** (`docs/spec/page.md:189`).
  `eviction.md:334` leaves prefetching to "the scan/executor layer", where
  nothing took it up. `PageDevice::ReadPageRun` exists and its callers are
  the backup copier and the simulator's device, no statement
  (`src/server/backup.cpp:211`).
- **The data file is read through the operating system's cache**: opened
  without `O_DIRECT` (`src/storage/file_page_device.cpp:60`,
  `page.md:188`). The kernel's own read-ahead therefore serves leaves that
  are contiguous in the file and read in order, and serves no other
  pattern.
- **A miss is a synchronous `pread` on the reactor's thread for every
  reader but three** (`page.md:181-187`, KG-462): a top-level `SELECT`
  whose head is a `kLookup` or `kProbe` descent
  (`src/server/command_dispatcher.cpp:15201-15208`), a `SELECT`'s
  outermost walk, and its outermost reverse walk. Those three are refused
  a page that would wait (`src/storage/device_page_store.cpp:1251`), hand
  it to the disk queue and park.
- **The one request the disk queue takes is a page's warm read**
  (`include/kds/sched/disk_queue.hpp:19-27`): read into a buffer the
  backend owns, the bytes dropped, so what it leaves is the page in the
  operating system's cache. No byte a statement reads passes through it,
  and a ticket may be dropped at any time. Its three callers each ask for
  **the one page a statement was just refused**
  (`command_dispatcher.cpp:944`, `:2020`, `:10337`); none asks for a page
  ahead.
- **An index step knows every row it will read before it reads the
  first.** `RunIndexStep` is two phases (`src/exec/step_vm.cpp:1558`):
  phase 1 walks the index and collects every tuple key - and, on a heap,
  each entry's rowid - then sorts the keys (`:1791`); phase 2 resolves
  them one at a time (`:1819`), on a heap at the rowid's page and on a
  btree by a descent of the clustered tree (`ResolveIndexedRow`, `:1884`).
  It yields every 1,024 descents at the outermost step
  (`include/kds/exec/step_vm.hpp:363`, `:377`) and **a miss inside phase 2
  is none of the three above**: it stops its core for the device's time,
  once a cold row.
- **A key set knows its keys at the compile** and descends for them in
  ascending order, never yielding (`step_vm.cpp:697-705`). As a top-level
  head it is refused and **run again from its head for each cold page, at
  most eight times** (`include/kds/server/command_dispatcher.hpp:2853`),
  then reads the rest synchronously (KG-093).
- **A join's inner probe knows one key at a time**: the outer step
  re-enters `RunStep` for the next step once a row (`step_vm.cpp:1793-1797`
  says so of the index step; `AcceptByKey`, `:757`). The keys of the outer
  leaf's other rows are in a page the step holds, undecoded.
- **A write's read phase blocks too** - an `UPDATE`'s or `DELETE`'s locate
  by an index, a foreign-key or unique check - and DE left it so because
  "a write path's callers recover from a failed fetch in ways a refusal
  cannot pass through" (KG-462).
- **The backends**: B-thread, the default, is four threads
  (`include/kds/storage/thread_disk_queue.hpp:64`), so four reads are on
  the device at once whatever is queued. B-ring holds 32 slots a core
  (`include/kds/storage/ring_disk_queue.hpp:61`) and **a full ring makes
  the read where it is asked**, the asker's core waiting for the device
  (`ring_disk_queue.hpp:37-40`).
- **A Waystone trail "may only prefetch" for a step that searches, and
  nothing prefetches** (`docs/spec/waystone-concpets.md:35`, `:241`;
  `step_vm.cpp:3500-3504`). The spec names a consumer that was never built.

### 1.2 What was measured before `[measured]`

| what | reading | where |
|---|---|---|
| a miss with the page cache answering | a 4 to 5 us copy; never-miss sessions unharmed | `bench/v3.4.13/results-de-s0-premise-v3.4.13-19-g35086008.md`, cell (ii) |
| a miss with the page cache kept from answering | 540 to 551 us a read, 27 % of the core inside reads; never-miss p99 1,088 and 1,263 us against 387 and 545 us resident | the same, cells (iii), (v) |
| 8 KiB random reads, one at a time | 5,692 reads/s (four threads), 8,046 (ring), buffered | `bench/v3.6.5/results-io-aa-001-s1-v3.6.5-44-gecd79c56b.md` §2 |
| the same, many outstanding | four threads stop at about 31,000 reads/s from depth 8; one ring reaches 119,306 at depth 32 | the same |
| a cold point `UPDATE`, `cores = 1` | the reactor held 87 to 91 us a read, 27 to 28 % of the core at 2,000 writes a second | `bench/v3.5.0/results-dt-s0-premise-v3.4.17-150-g60dc593af.md`, KG-089, as IO-AE-001 §1.2 quotes it |
| the perf archive's four scenarios, page reads a transaction | 0.00 to 0.62 at C01, C02 and C04; **2.76 to 2.77 at C03**, 1.32 to 1.45 % of a transaction's mean time | IO-AE-001 §1.3, derived there from the archive's raw files by a script that order says it did not keep; not re-derived here |

`[design]` The last two rows are the room: a step that reads its cold rows
one by one is held to the first rate, and the same device answers 4 to 5
times as many a second through four threads and about 15 to 20 times as
many through a ring. They were read by a spike outside the server; what
part of that room a statement reaches is this order's question, and
nothing here is a forecast of it. **The last row is the other side**: no
archive scenario has a step with many cold rows, so this order, like
IO-AE-001, claims nothing at C01 to C04 and reads its gate at a shape that
has one (Q3).

### 1.3 What no earlier order took

DE's C1 was read-ahead for the yielding walk and was not built (DE-Q3,
DE-Q7 narrow). IO-AA-001 and IO-AB-001 each state that they add none
(`workorder-io-aa-001-completion-queue.md:217`,
`workorder-io-ab-001-data-file-direct.md:124`); IO-AB-001-Q4 leaves a
walk's regression under direct to `IO-AB-002`. **Nobody has priced the
keyed steps**, which the kernel's read-ahead cannot serve in either mode.

### 1.4 Beside IO-AE-001 `[design]`

IO-AE-001 (`WARM`), written the same day and read here at `7c4d4df7`, is
the agent's verb: a client names a btree's tuple keys and their pages are
brought into the pool, the reply sent first. This order is the engine's
own: a step hands on pages it has itself named, inside one statement.

- **No reader is shared.** IO-AE-001 takes no index, no heap and no range
  (its §6); C1 here is an index's rows and a heap's.
- **What each leaves differs.** A `WARM` leaves the page resident in the
  pool, through the store's own fetch (IO-AE-001-R4, R12). A hand-on here
  leaves it in the operating system's cache and takes no frame (R4).
- **Both need the same two things of the disk queue**, and neither exists:
  a submit that is refused where the queue is full instead of read in
  place (IO-AE-001-R5; R3 here), and a foreground statement's parked read
  never served behind a hint's (IO-AE-001-R10; H6 here). **It is one
  primitive and is built once**, by whichever order's build stage opens
  first; the other takes it. Both censuses read it.
- **Both put hint pages in flight**, and IO-AE-001-R9 bounds its own; Q9
  asks whether the bound is one.

IO-AE-001 is not amended by this order and does not name it.

**Added 2026-12-31 at IO-AE-001's close, CLA's note, no item of this order
moved.** IO-AE-001 built the primitive (`DiskQueue::TrySubmitHint`, both
backends, with its cells) and withdrew it with its verb, so neither exists in
the tree and this order builds it, from `git show 55edb2139` if it chooses. Two
of its measurements bear on S0: a refused `RWF_NOWAIT` read starts the device's
read by itself on the host's kernel and xfs (KG-093), and no width of the queue
was shown to bound a warm
(`bench/v3.7.11/results-io-ae-001-s4-v3.7.11-84-g55edb2139.md` §1).

**Added 2027-01-01 at IO-AE-001-S6, CLA's note, no item of this order moved.**
`WARM` is back as an option on the operator's word, and `DiskQueue::TrySubmitHint`
with it: it is in the tree, its one caller is the warm, and §7's two lines that say it is
not are of the close they were written at. This order's read-ahead still
asks the kernel and uses none of it.

## 2. The candidates `[design]`

Priced by S0; none is chosen here.

- **C0 - nothing.** The verdict if Q1's gate is not met.
- **C1 - the index step's phase 2.** After the sort, the step keeps a
  window: before the descent for key `i` it has handed on the pages of
  keys `i+1 .. i+W` that are not resident and not yet asked for. On a heap
  a page is its rowid's page, known with no read. On a btree it is the
  leaf under the key, which a descent stopped one level above the leaves
  names without fetching it; sorted keys share that parent for hundreds of
  leaves. No such primitive was found by the writing session's search
  (`include/kds/storage/btree/btree.hpp` has `BtreeLookup` alone); S0
  confirms.
- **C2 - a key set's head.** The same window over the set's keys, asked
  before the first descent. With it the eight run-agains are not the
  path's whole budget.
- **C3 - a join's inner probe.** The outer step looks ahead in the leaf it
  holds for the next rows' join keys and hands their inner pages on. This
  one reads row bytes the step has not yet accepted, to compute a page id
  only; it changes the step's order of work and is the most invasive.
- **C4 - a write's locate by an index** (`index.md` §9a): C1's window, on
  the path DE could not convert. Possible because nothing is refused and
  nothing is run again.
- **Not a candidate: the walk.** Leaves in file order are the kernel's
  today; S0 counts how far the scenario relations' leaf chains are from
  file order and no build follows from it here (§6).

**What a hand-on is**, in every candidate: `DiskQueue::SubmitWarm` and a
dropped ticket. The step then fetches exactly as today. A page that
arrived is a copy from the operating system's cache; one that did not is
today's synchronous read. **The first window is never there in time** - a
step with fewer cold rows than `W` gains nothing unless it also gives its
core back once after asking (Q6).

## 3. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | With the page cache kept from answering and the relation larger than the pool, an index step's phase 2 spends most of its statement's time inside synchronous reads, and the sessions of its core that never miss wait behind them | the share of the statement's time under `io.page_read` is below a third at every size read, and the never-miss sessions' p99 is inside the spread of the resident cell |
| H2 | The same holds for a key set past its eight run-agains, for a join's cold inner probe and for a write's locate by an index | as H1, each read separately; one may stand and another fall |
| H3 | Pages handed on `W` ahead bring the statement's p50 and p99 nearer the warm-cache cell than the cold one, and the never-miss sessions' p99 with them | the built step is inside the spread of the cold cell, or the never-miss sessions are worse than at the opening |
| H4 | **A step whose pages are resident pays nothing it can be shown to pay**: with the window on and every page in the pool, throughput, p50 and p99 are inside the spread of the opening commit; with it off the generated path is the opening's | a resident cell outside the spread in each of 3 interleaved pairs |
| H5 | **One window serves every shape read**: some `W` is inside the spread of the best `W` at every cell | a cell where the best `W` beats every single `W` chosen for the rest by 15 % or more at p50 or p99. **H5 refuted is what opens IO-AF-002** |
| H6 | The window harms nobody who did not ask: with it on, sessions parked under DE's own requests are not made to wait longer by a queue full of another statement's hand-ons | DE's close rig, run beside a windowed step, shows the parked sessions' p99 outside its spread |

## 4. Rules

- **R1 `[quiet-wrong]` No answer depends on a hand-on.** A hand-on is a
  warm read whose bytes are dropped (`disk_queue.hpp:19-27`). No fetch is
  skipped, shortened or re-ordered because of one, and a page id computed
  for one is used for nothing else. Every cell compares its replies with
  the window off, byte for byte; a difference stops the stage.
- **R2 A page id for a hand-on may be wrong and must be harmless.** A
  leaf divided since it was named, a rowid's page freed, an id past the
  file: the request reads whatever is there or nothing
  (`FilePageDevice::WarmTarget`, `file_page_device.cpp:195-200`), and the
  descent that follows is the authority, as it is today. S0 reads each
  backend for an id it cannot serve.
- **R3 A hand-on never makes its asker wait.** B-ring's full queue reads
  where it is asked (§1.1); a step does not hand on into a full queue, and
  the window is no wider than what the backend can hold in flight. How the
  step learns "full" without a new lock is S0's to read.
- **R4 A hand-on takes no frame.** It leaves the page in the operating
  system's cache and nothing in the pool, so it evicts no page of any
  session. **This rule is true of the buffered file only**: under
  IO-AB-001's mode a read lands in memory the engine owns, and that order
  restates R4 before its code or the window is off under the mode.
- **R5 A resident page is not asked for.** A request for a page the pool
  holds is a device read for nothing wherever the operating system's cache
  has let the page go. The step asks the pool first; what that probe costs
  at `cores > 1` is H4's.
- **R6 Off is the opening's path.** One setting, a window in pages, `0`
  off and the default until the close (Q5). Off collects nothing, counts
  nothing and adds no branch to a hit (`docs/rules/rules.md` §3a); a
  single-core instance pays no lock and no atomic for it.
- **R7 The window follows the step's own use.** A step that stops - a
  `LIMIT`, a quota, a cancel - leaves at most `W` requests behind, and
  they finish into nothing. No request is made for a key the step has not
  collected.
- **R8 What it did is read by `SELECT`**: pages handed on, pages found
  resident and skipped, hand-ons not made for want of room, a statement's
  and an instance's (`sys.meta`'s `disk_queue` section, `ANALYZE`'s step
  line). No counter waits and none is kept while the window is off.
- **R9 The bar is throughput, p50 and p99** (`bench/README.md`, "What a
  change is judged by"); server CPU is reported beside them and decides
  nothing. A window that raises CPU and moves none of the three is
  refused.
- **R10 No constant without a reading.** `W`'s values in S2 are a sweep,
  not a choice; the default is Q5's, at the close, on the sweep.

## 5. Items (IO-AF-001-Q), CLA's proposals

Every item is unmarked.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether and how far it is opened | (a) S0 and S1, then a stop; (b) whole, under the auto gate; (c) not before IO-AB-001's S1 | (a): the gate is the operator's to read. (c) is worth weighing - direct takes the kernel's read-ahead away and makes this order's subject larger |
| Q1 | **The gate that opens S2** | (a) one of S0's shapes, at a size an OLTP application plausibly has, where the cold cell is 30 % or more worse than the warm-cache cell at the statement's p50 or at the never-miss sessions' p99, in each of 3 interleaved pairs; (b) build regardless; (c) the operator rules on the figures, no bar | (a). 30 % is provisional and CLA's; the warm-cache cell overstates what a window reaches (§2, the first window) and the verdict says by how much it could |
| Q2 | Which candidates are built | (a) C1, then C2; C3 and C4 priced in S0 and built only on a second mark; (b) all four; (c) C1 alone | (a): C1 and C2 add no reader and no look-ahead. C4 is the largest prize DE left and gets its own mark because it sits on a write path |
| Q3 | The cells' data | (a) one relation at 4 times the pool with a non-unique index, 8, 64 and 512 rows matched, scattered and clustered along the tuple key, a btree and a heap; a two-relation join with a cold inner; (b) (a) and a workload the operator names | (a), and (b) where one is named: §1.2's last row says no archive scenario is this order's case, and (a) is CLA's idea of an OLTP step with many cold rows, not evidence that an application has one |
| Q4 | The method (`DEV-...`) and how the page cache is kept from answering | asked when S0 opens | DE-Q2's memory-limited scope (`[assumed]` to be what DE's close ran under; S0 reads its archive); a read-only cell needs no gate on the device's writes, so `DEV-ASIS` with the device's read latency stamped |
| Q5 | The default at the close | (a) off unless H3 and H4 both stand, then the one `W` H5 names; (b) off whatever is read, the setting documented; (c) the operator's on the figures | (a) |
| Q6 | Whether a step may give its core back once after its first hand-ons | (a) no: it reads on, and its first `W` rows are today's reads; (b) the outermost index step yields at that point as it does at a slice boundary, holding nothing; (c) priced in S2 beside (a), marked after | (c): (b) is what turns a short step's reads into parallel ones, and it is a second change to when a statement runs |
| Q7 `[quiet-wrong]` | C3's look-ahead reads slots the step has not accepted | the operator's own mark, on S0's reading of what the look-ahead touches; CLA will propose that it decode the join column only, under the leaf's hold, and judge no row | - |
| Q8 | The backend the cells run | (a) both, B-thread as the default and B-ring beside it; (b) the default alone | (a): four threads cap the room at about 5 times (§1.2), and the reading says whether the window is a reason to revisit `disk_queue`'s default |
| Q9 | Hint pages in flight: this order's hand-ons and IO-AE-001's warms | (a) one instance bound, both counted against it under one name; (b) each its own | (a), "one quantity, one name"; settled by whichever build opens second |
| Q10 | **Added 2026-12-31 by CLA at S0.** What a hand-on is made with | (a) the disk queue, by a submit that refuses when full; (b) one device call, `posix_fadvise(WILLNEED)` under the file device; (c) both arms in S2's sweep, marked after | (c), S1's to mark: census §5. (b) needs no thread, slot or phase and shows nothing in flight, so Q9 (a) cannot count it |

## 5a. Marks

None is the operator's. Each is **CLA's proposal, adopted under auto gate
(runner run 1798751116328)**, 2026-12-31, and is the operator's to change.
"Census" is `io-af-001-s0-census.md`.

| what | adopted in S0 |
|---|---|
| Q0 | Opened. (a)'s stop after S1 is replaced by S1's verdict adopted under the auto gate, which still gates: a bar not met builds nothing |
| Q1 | (a), `[provisional]`: 30 % at the statement's p50 or the never-miss sessions' p99, in each of 3 pairs. S1 applies it |
| Q3 | (a). No workload was named by the operator, so (b) has no subject |
| Q4 | `DEV-ASIS` with the device's read latency stamped. **The page cache is emptied of the file before each statement**, not held out by DE's memory-limited scope as proposed (census §9) |
| Q8 | (a), from S2 on. S0 ran the default alone: nothing hands on yet |

**S1's, each CLA's proposal, adopted under auto gate (runner run 1798752671706)**,
2026-12-31, and as much the operator's to change. The readings behind them are §8's S1.

| what | adopted in S1 |
|---|---|
| Q1 | **Met**, by (a) as written; S2 is opened |
| Q2 | (a): C1 in S2, C2 in S3. **C4 gets its second mark, for S3**, if S2 leaves H3 and H4 standing. **C3 is not built by this order**, priced though it is: it needs a look-ahead, and for the join S0 read that look-ahead would read each outer row twice |
| Q6 | (c): both forms read in S2, (b) at one or two widths, marked after |
| Q7 `[quiet-wrong]` | Adopted as the rule for whichever order builds C3; no stage here builds on it, and §5 keeps the operator's own mark owed before any does: the join column alone, decoded under the leaf's hold **into memory of its own, never the frame**, no row judged, the value used for a page id and nothing else |
| Q10 | (c): both arms in S2's sweep, marked after. On B-ring the queue's arm submits what it queued, or it is not read (census §4) |

**S2's, each CLA's proposal, adopted under auto gate (runner run 1798752958197)**, 2026-12-31,
the operator's to change. The readings are `bench/v3.7.11/results-io-af-001-s2-v3.7.11-96-gc922fdb6b.md`.

| what | adopted in S2 |
|---|---|
| Q6 | **(b)**: the outermost step gives its core back once, at the window's first asks. The neighbours' p99 is 1.01 to 1.50 times better in four of five shapes, and the statement's p50 moves in no one direction |
| Q10 | **(b), the kernel**: `posix_fadvise(WILLNEED)` under the file device. The disk queue's arm was measured at `203fa23d9` and taken out |
| Q9 | No subject under Q10 (b): the kernel holds nothing this engine can count. IO-AE-001 withdrew its warm |
| R3, R8 | With no queue there is no "full": nothing is refused, and R8's "not made for want of room" is not counted |
| R4 | Holds as written: the buffered file only |

**S3's, each CLA's proposal, adopted under auto gate (runner run 1798756180843, written here and kept by run 1798791628334)**,
2027-01-01, the operator's to change. The readings are `bench/v3.7.11/results-io-af-001-s3-v3.7.11-102-g2e175df25.md`.

| what | adopted in S3 |
|---|---|
| Q2, C4's second mark | Taken: S2 left H3 and H4 standing. C2 and C4 are built, C3 is not (S1's mark) |
| Q6, for a write | **(a)**: a key loop gives its core back at its slices alone. Given back at the first asks the neighbours' p99 was 3.8 and 2.8 times worse in the median |
| Q6, for a key set | Nothing to choose: it never yields (CU-Q8), and as a head its park gives the core |
| a heap's rows | Not named by a key set or a write: the Keystone leaf has to be read first, and neither keeps rowids |
| a key set's head under a refusal (S1's "S3's to choose") | It names and asks before the refusal leaves. The naming descent takes resident pages alone, so it neither needs the arm dropped nor writes the note |

**S4's, each CLA's proposal, adopted under auto gate (runner run 1798793707112, written here by run 1798800980607)**,
2027-01-01, the operator's to change. The readings are `bench/v3.7.11/results-io-af-001-s4-v3.7.11-130-gfd67a25dc.md`.

| what | adopted in S4 |
|---|---|
| Q5 | **(a): 16.** H3, H4 and H5 stand. 16 and 32 each serve every shape, and 32 read 512 clustered rows slower than off in every round. `oltpc-2` met the written rule's "back to 0" once (C01's order_status p50, red with the window on alone); the engine was changed in its place and the figure is green in `oltpc-3` |
| whether IO-AF-002 is opened | **Not opened.** H5 stands, which its Q0 (a) reads as no opening. Its Q0 (b), the surface for its own sake, stays the operator's |
| the method | The rig's cells `DEV-ASIS`, the overhead `DEV-TMPFS`, as the last closes ran |
| the version | No tag: `rule-dev-branch.md` rule 6 takes none on `dev` but a superblock's, and this milestone moved none |
| KG-556, KG-557 | Recorded, not fixed: the stalls are the opening's too; a heap's needless ask without waiting was found after the overhead run, which a fix would have voided |

No item is unmarked. None is the operator's own mark, and Q7 `[quiet-wrong]` stays owed to them before any order builds C3.

## 6. Stages

| | stage | lands |
|---|---|---|
| S0 | **Census and premise, no engine code.** Read: every step that holds a key or a page id before it fetches for it, and what each holds there; that no primitive names a btree leaf without fetching it; each backend's answer to an id it cannot serve (R2) and to a full queue (R3); what a pool residency probe takes (R5); the queue primitive §1.4 names, against IO-AE-001-S0 where it has landed; the perf archive by that order's kept script, where it has landed, else by this one's. Measure, with the server as it is: Q3's shapes in three cells - the pool holds the relation, the page cache warm, the page cache kept from answering - the statement's throughput, p50, p99 and `io.page_read` share (`sys.ash`), and never-miss sessions beside it on DE's rig. Count: the scenario relations' leaf chains against file order, after a load and after churn. H1, H2 | `io-af-001-s0-census.md`, `bench/<version>/results-io-af-001-s0-<describe>.md` |
| S1 | The verdict against Q1, put to the operator, with Q2, Q6 and Q7 as S0 left them | this file §8 |
| S2 | C1 behind the setting: the residency probe, the leaf-naming descent, the window, R3's room, R8's counters. Cells for R1 (replies equal with the window on and off, under the simulator's deferred queue and its seeds), R2 (a divided leaf, a freed page, an id past the file), R7 (a `LIMIT` and a cancel leave at most `W`). `W` swept at 4, 8, 16, 32 on S0's cells, and Q6's two forms. H3, H4, H6 | code, `tests/`, `bench/<version>/results-io-af-001-s2-<describe>.md` |
| S3 | C2, and C3 or C4 where marked, each behind the same setting and with S2's cells. H2's shapes read again | the same, `-s3-` |
| S4 | The close: the sweep read for H5; the default (Q5); `page.md` §12, `eviction.md` §"out of scope", `waystone-concpets.md` §2's "nothing prefetches", `sys-views.md`, `manual/server/server.md`, `known-gaps.md` KG-093 and KG-462 restated; **whether IO-AF-002 is opened**, put to the operator | this file §8, the specs, `milestones.md` |

S0 and S1 land results and no code, so the suite is not owed for them;
each results file gets a review of its arithmetic from the raw output.
The last run of each cell is taken with ASH (`bench/README.md`).

## 7. What IO-AF-001 does not do

- **It adds no setting a statement, a plan or a session can carry.** One
  instance setting, for the measurement. The per-shape surface is
  IO-AF-002's and waits for H5.
- **It reads no walk ahead.** DE's C1 and IO-AB-001-Q4 stand as written;
  S0's count of leaf order is evidence for whichever order takes them.
- **It merges no reads.** A run of adjacent pages asked as one request is
  not built; S0 reports how often a window's pages are adjacent, and a
  finding goes to IO-AB-001, under whose mode the kernel no longer merges.
- **It converts no blocking reader.** A fetch that misses still stops its
  core where it does today; the window makes that miss rarer and does not
  park it. KG-462's list is not shortened.
- **It warms nothing a statement did not name.** The verb that brings a
  set of keys into the pool ahead of any statement is IO-AE-001's `WARM`
  (§1.4).
- **It replays no Waystone trail as a prefetch.** The spec's permission
  stays unused; a trail's pages could feed the same window and no stage
  here builds it.
- It changes no page, no record and no format.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-29

Documents only, from `f878c328`. Nothing built or measured; the suite not
executed; no review. §1.1 was read from source and specs in the writing
session; §1.2 is quoted from two results files and was not re-derived from
their raw output; its archive row is IO-AE-001 §1.3's and was not
re-derived. The perf archive was not read by this session. Re-lettered
from `IO-AE` before the first commit, and IO-AE-001 read at `7c4d4df7`
for §1.4. Not read: the ordered
index steps (`RunOrderedIndexStep` and its reverse), the Cabin probe's
resolve, the hashed-home probe, and how a join's inner probe is reached
from a walked outer step beyond the two sites cited.

### S0 - the census and the premise, 2026-12-31

On `wf-io-af-001` at `97f5f75c2` (`v3.7.11-92-g97f5f75c2`). No engine code.
`io-af-001-s0-census.md`; `bench/v3.7.11/results-io-af-001-s0-v3.7.11-92-g97f5f75c2.md`;
the rig `tools/io_af_s0_premise.py`, and `tools/io_af_s0_leaf_order.py`.

- [verified] **H1 and H2 hold in every shape and size**: cold p50 is 1.8 to 17.2 times the
  warm cache's, 53 to 95 % of it in page reads (a key set's first eight parked, the rest synchronous), and the never-miss sessions'
  p99 is above every resident round in all eight shapes read beside them.
- [measured] 64 scattered rows by an index: 2,628 us cold, 174 us warm, 403 us where the client had asked the
  kernel for the pages first, a hint at the room and not a forecast.
- [measured] The device, 64 cold pages: 3,015 us one after another, 775 us by four
  threads, 268 us by 32.
- [error] Three premises of this order corrected: `SubmitWarm` has four call sites and four readers behind them, not three (§1.1); B-thread's queue is never
  full, so R3's "learns full" has no subject there; one parent does not serve scattered keys (§2, C1).
- [error] On B-ring a hand-on is submitted at the reactor's phase 5, so a step that keeps its core hands
  on nothing in time: with Q6 (a) it needs a submission of its own.
- [hypothesis] The window opens at the step's first miss, or H4 fails on the naming descent (census §2).
- [opened] Q10: the kernel asked directly, beside the queue.
- [measured] Leaf chains: after 75 s of the archive's mix 23.5 % of order lines' steps go further than this
  host's read-ahead (128 pages), 0.2 % after a load. Evidence for the walk; nothing here builds it.

Review (`critics-developer`): H1, H2 and Q1's bar re-derived from the raw slices by a second script and
standing; eleven errors found and fixed, the largest that leaf chains were read against a 128 KiB window
where this host's is 1,024 KiB (the tool now counts both), and that a key set's reads were called synchronous
where its first eight are parked. Not applied: sharing the page scan between the two tools, and `Shape` as
a function - no behaviour moves, and the rig stays the one that ran. Carried to S2: the never-miss figure
mixes a core's hold with the session's own backlog, to be stated or split there.
Suite: **not executed**, not owed (§6): no build input changed. Overhead not measured; measured at the
milestone's close. Budget: about 15 of 25 minutes.

### S1 - the verdict, 2026-12-31

On `wf-io-af-001` from `a7c392c83`. Documents and one reading script; nothing measured again. The
figures are S0's slices read by `bench/v3.7.11/archive/io-af-001-s0/verdict.py` (`verdict.txt`).

**Q1 (a) is met: S2 is opened.** The bar is 1.30 times in each of 3 pairs; "worst" is the lowest pair.

| shapes | cold / warm, p50, worst | never-miss p99, worst | cold / `ask`, p50, worst | part of the gap `ask` closes |
|---|---|---|---|---|
| index, 8 and 64 scattered, btree and heap | 10.37 to 15.96 | 2.24 to 8.60 (three of the four read) | 3.51 to 6.08 | 79 to 91 % |
| index, 512 scattered | 14.11 and 14.82 | 16.32 (btree) | 6.48 and 7.24 | 91 and 92 % |
| index, 8 and 64 clustered | 5.36 to 5.70 | 1.85 (one read) | 1.93 to 2.13 | 58 to 66 % |
| index, 512 clustered | 1.79 and 1.90 | not read | **1.22 and 1.26** | 41 and 48 % |
| key set, 8 and 64 | 14.16 and 16.75 | 4.89 (64) | 4.52 and 8.20 | 86 and 95 % |
| join, 64 probes | 6.69 | 6.80 | 5.59 | 98 % |
| `UPDATE` by index, 64 | 4.52 | 2.61 | 3.50 (2 pairs) | 92 % |

- [verified] The bar is passed by every shape. "A size an OLTP application plausibly has" is read as 8
  and 64 rows, and the verdict does not lean on 512. That such an application has these shapes stays
  CLA's idea (Q3).
- [verified] **By how much the warm cell overstates a window** (Q1's own condition): `ask` leaves 2 to 21 % of the
  gap open for scattered rows, key sets, the join and the write, and 34 to 59 % for clustered rows.
  Read against `ask` instead of `warm`, the bar still holds at p50 everywhere but at 512 clustered rows; the
  never-miss p99 of 64 clustered rows does not hold it (0.90 in the worst pair).
- [hypothesis] `Estimate: a window of 8 pages opened at the first miss makes the cold p50 2.8 to 4.7 times
  faster for scattered rows, a key set and the write, 1.5 to 2.2 for 8 and 64 clustered rows (basis: verdict.py's
  model - the warm p50, one read alone, then the rest at the larger of a read's time over W and
  WILLNEED's 8.7 us a page; confidence: medium).` Four threads at `W` = 4 give 2.4 to 3.4 and 1.4 to 1.9. The join
  reads 3.2, which only C3 would reach and this order does not build. No window has been run against the model.
- [hypothesis] **512 clustered rows are where the window may cost**: the same model puts them at 0.7 to
  1.0 times over both hand-ons, the kernel's read-ahead already serving a page in 7 to 9 us. The model has no read-ahead
  in it, and `ask` was 1.22 to 1.30 times faster than `cold` there in every pair, so this is a risk and not a forecast. S2 reads these shapes, and a loss there is H5's subject.
- [error] §2's "a step with fewer cold rows than `W` gains nothing unless it also gives its core back" does not
  hold where the read starts at the asking. A read that finds its page in flight waits for the rest of that read and not
  for one of its own: with no engine, 8 cold pages take 163 us asked together by `WILLNEED` and read at once by the asker,
  394 us one after another. B-thread also starts at the asking (census §4), but this was not measured through it. On B-ring
  without a submission of its own the sentence stands.
- [hypothesis] So under the first two, what Q6 (b) buys is the core, for the other sessions, more than the statement's own
  time. S2 reads both forms.

**The candidates, and why C4 and not C3** `[source-read]` at `a7c392c83`:

- **C4 is C2's window at two loops**, `WriteKeySet` and `WriteKeys` (`command_dispatcher.cpp:18318`, `:18363`);
  a locking read's walk of a heap's window (`WalkWindow`, `:18575`) is a third and is not meant.
  Each holds every key, sorted, and no page between two keys, so a hand-on there adds no reader
  and changes no order of work. It is made before `write_at`, never inside it: `write_at` holds the leaf
  exclusive. A heap's keys come without their rowids (census §1): `CollectWriteKeys` drops them. So a heap is named by
  rowids the collection is made to keep, through its Keystone index, or not at all, S3's to choose.
- **C3's look-ahead serves a walked outer, and an indexed one only where the index covers the join column** (census §1).
  S0's join has an indexed outer whose next keys are in rows the step has not read; to know them it would read each
  outer row twice. A walked outer over an inner probed by its tuple key was not measured, and nothing else serves it:
  the join's build map is never built for such an inner (`join-inner-build.md` §5). Not building C3 leaves that
  shape as it is.
- **What the look-ahead would touch, for Q7** `[quiet-wrong]`: the walk holds its leaf across the whole
  slot loop, so the bytes are stable. They are the newest version's, which this view may not see, and no
  conjunct has judged them: a wrong key names a wrong page, which R2 allows. **The hazard is the frame**: the
  row's decode writes `frame_.SlotsFor(index)` and `version_` (`step_vm.cpp`, `AcceptTupleAt`), and the inner steps and the emit read
  the frame, so a look-ahead that decoded there would hand the current row the next row's
  values.

**Carried to S2**, beside the census's own points:

- The naming descent can fail, or miss an inner page, and leave a note on the thread. It clears a structural refusal, as
  the walk's seek does. Its miss needs a frame, so a full pool leaves a note too, at worst a needless re-run. Under a
  miss refusal's arm (a key set's head, C2) it drops the arm for itself or does not run, or the head is refused for a page
  the statement was not at. Not running there hands nothing on for a key set's first eight cold pages, which is nearly all of
  `b:in8`, whose estimate above then falls: S3's to choose.
- The sweep that fits 25 minutes `[design]`: `W` at 4, 8, 16 and 32 by three hand-ons (`WILLNEED`, B-thread's queue,
  B-ring's with its submission) and off, over the index shapes, `closed`; then at one width of each
  the never-miss sessions, Q6 (b), H4's resident pairs and H6. What is cut from it the results file names.
- The never-miss figure's own backlog, to be stated or split (S0's review).

Review (`critics-developer`): the table and the ranges re-derived by a second script and standing. Fixed: a
false claim that the join's build map serves a walked outer over a tuple key, the join counted in the window's
estimate, the correction of §2 stated wider than it was measured, and the key set's arm left out. Not applied: §2
and §5 keep their first wording, corrected here and not there, as S0 did. One of its edits was changed after:
Q7 reads as adopted under the auto gate with the operator's mark still owed, not as a bare proposal.
Suite: **not executed**, not owed (§6): no build input changed. Overhead not measured; measured at the
milestone's close. Budget: nothing measured, 0 of 25 minutes.

### S2 - the index step's window, 2026-12-31

On `wf-io-af-001`: the sweep's build `203fa23d9`, what landed `c922fdb6b` (`v3.7.11-96-gc922fdb6b`).
`docs/spec/page.md` §12.1; `tests/read_ahead_test.cpp`; `bench/v3.7.11/results-io-af-001-s2-v3.7.11-96-gc922fdb6b.md`.

- [implemented] `read_ahead_pages` (0 to 32, 0 the default, more refused): an index step, a union of index
  branches and an index stream ask the kernel for the pages of the rows that follow, once a row's own read has
  waited. `sys.meta` and `ANALYZE` say what was asked, only while it is on. No superblock move.
- [verified] **H3**, for 64 and 512 scattered rows: 64 cold rows of a btree 5,262 us off, 1,119 at 8 pages, 773 at 32; the never-miss
  sessions' p99 5,233, 1,302 and 1,020 us on the landed build. Clustered rows gain at most 1.64 times and stay nearer the cold cell.
- [verified] **H4** in the pool: no throughput or p50 is shown to move; one p99 of eight does by 1 %, which is what chance gives.
- [measured] **Where the operating system's cache answers, the window reads up to 3.1 % less throughput** in three shapes of eight (off itself 1.2 % in
  one): the ask without waiting before a pool miss's read. S4 weighs it for Q5.
- [verified] **H6** at 8 pages on the sweep's build. Not read at 32, nor on the landed build: S4's to read, if 32 is to be the default.
- [measured] 512 clustered rows, S1's risk: a loss at 4 pages (0.88 to 0.90 times off's speed), even at 8, a gain at 16 and 32 (1.19 to 1.20).
- [hypothesis] H5 stands so far: 32 is the best of the four widths or within 4 % of it at p50 in every shape. 32 is also the ceiling, so a wider one is unread.
- [discarded] The disk queue's hand-on: four threads stop at 3.3 times, and the ring at 0.76 to 0.84 times off's speed for 64 clustered rows.
- [error] A cold inner page hid every row under it from the window, each then read alone. Found by the review, fixed before landing: the
  window waits at that page and goes on below it.

Narrower than §6 asked: R7's cancel is read as a statement ended at a row with `Cancelled`, not by a client's; R1's replies are compared on a
device where half the pages asked are not there in time and in the simulator's seeds, the deferred queue having no part in the kernel's hand-on.
`known-gaps.md` KG-093 and KG-462 are S4's to restate.

Review (`critics-developer`), three passes. The first found no path to a wrong reply; it stopped asks after a step had stopped (R7), took a branch
off the pool's hit (R6) and named the inner page's hole. The second read the fix and found nothing in it, but two cells weaker than they read;
both were strengthened, and each fails with its mechanism taken out. The third re-derived the results file and narrowed eight claims. Not
applied: one shared loop for the three sites, since each differs in its row and its yield.
Suite: `ctest -LE bs-nightly` in Debug on the tree of `c922fdb6b`: 6,787 passed, 2 skipped, 2 disabled, 0 failed, 515 s.
Overhead not measured beyond H4's cells; measured at the milestone's close. Budget: about 21 of 25 minutes for the Release builds and the
measuring; with the Debug builds and suites, about 18 more, **the stage is over its budget**.

### S3 - a key set's values and a write's rows, 2027-01-01

On `wf-io-af-001`: the sweep's build `9fca42eaf`, what was measured as landed `2e175df25` (`v3.7.11-102-g2e175df25`), merged with `origin/dev` `006810a8a` at
`063dee57d`. `include/kds/exec/read_ahead.hpp`; `docs/spec/page.md` §12.1; `tests/read_ahead_test.cpp`; `bench/v3.7.11/results-io-af-001-s3-v3.7.11-102-g2e175df25.md`.

- [implemented] C2 and C4 under the same `read_ahead_pages`: a list of tuple keys, and the key loops of an `UPDATE`, a `DELETE` and a `SELECT ... FOR UPDATE`,
  ask for the pages of a btree's rows that follow. One window serves the three (`AheadWindow::TopUp`). `ANALYZE`'s `write` line counts a write's. No superblock move.
- [verified] **H3 for both**: 64 cold keys 4,647 us off, 1,176 at 8 pages, 637 at 32; an `UPDATE` of 64 cold rows 4,370, 1,520 and 1,457 us; the never-miss sessions' p99 at 32
  pages, from the send, 3,590 to 937 us and 4,345 to 1,288. At 8 pages the `UPDATE`'s p99 is not shown to move. A list of 8 keys is 3.6 to 5.0 times faster and gains its neighbours nothing, its reads being parked already.
- [verified] **H4** in the pool: no figure of a read moves; an `UPDATE`'s p50 and p99 each read worse in a short run and not over 18 rounds.
- [measured] Where the operating system's cache answers, an index step of 64 rows reads 2.6 to 3.4 % less throughput than the opening in each pair, off 0.7 to 3.5 %. S2 saw the same size. Q5's.
- [discarded] A write's core given back at the window's first asks.
- [measured] A 64-key list asks for up to twice its pages: each run after a park asks its window again. 27 % more time on the core a statement at 8 pages, 9 % less at 32.
- [opened] Stalls of 63 to 731 ms in the resident `UPDATE`, one statement holding its core: 2 slices of 18 at the opening, 2 with the window off, 5 at 32 pages. Not explained, in every
  arm; S4's overhead run counts them.
- [error] The session before this one ended in a review whose harness had left mutants in the worktree, read from an environment word. They were taken out before any build of this
  session, every binary was built again, and no figure comes from a build that held them.
- [verified] For IO-AE-001: `DiskQueue::TrySubmitHint` is **not in the tree**. That order withdrew it and Q10 (b) gave this one no use for it, so there is nothing here to keep usable by both;
  it stands at `55edb2139`. What the two can share here is `PageStore::AskAhead`, `BtreeNameColdPage` and `AheadWindow`, none of them tied to a caller.

Carried to S4, beside S2's list: Q5 on both sweeps (32 is not the neighbours' best width at a key set, 8 is), the stalls above, H6 for a key set.

Review (`critics-developer`), two passes in this session, both reading alone; the one that failed before it left two stronger cells and a read saved with the window off (R6), kept on their merits. The first
found no path from the window to a reply, a row written or the miss note. Applied: a cell for `FOR UPDATE`, which had none; a bound that could not catch its own defect; two comparisons that two equal
refusals would have passed; what a key set does at a cold inner page, said in the spec; the locking read in the manual. Not applied: one loop for `WriteKeySet` and `WriteKeys`, which touches the resume
path for 25 lines. The second re-derived the results file: the tables stood, thirteen sentences were corrected or narrowed, and the p99 it found left out was measured again.
Suite: `ctest -LE bs-nightly` in Debug at `063dee57d`, `origin/dev` merged: 6,864 passed, 2 skipped, 2 disabled, 0 failed, 601 s; documents, `bench/` and no build input after it.
Overhead not measured beyond H4's cells; measured at the milestone's close. Budget: about 11 of 25 minutes for the Release builds and the measuring; with the Debug builds and the suite, about
16 more, **the stage is a little over its budget**.

### S4 - the close, 2027-01-01

On `wf-io-af-001`: the sweep's build `dc9d4637e`, what lands `fd67a25dc` (`v3.7.11-130-gfd67a25dc`).
`docs/spec/page.md` §12.1; `bench/v3.7.11/results-io-af-001-s4-v3.7.11-130-gfd67a25dc.md`.

- [verified] **H5 stands**: 4, 8, 16 and 32 pages over nine cold shapes, four rounds; nothing beats 32, and nothing that decides beats 16. 32 pages read a statement's p99 1.28 and 1.22 times better than 16 in
  two shapes, on slices of 55 statements, which the rule written before the run sets aside. **So IO-AF-002's gate (its Q0 (a)) does not open.**
- [implemented] `read_ahead_pages` is 16 by default (Q5 (a)).
- [verified] **H4** in the pool at 32 pages: 0 of 30 figures worse over twelve rounds. A run of four had read 8; it did not repeat. **H6** at 32 pages, a 64-key list included.
- [error] The overhead was red twice: C02's tps -1.5 and -0.8 %, C01's order_status p50 +2.8 and +2.3 %. The store asked every blocking miss of the instance first without waiting.
- [improved] It now does so inside `storage::ReadWatch` alone, held around a row with another behind it. The run on that engine is green: C01 +0.7 %, C02 +1.1 % in throughput, none of nine
  figures red in either. Why C02 recovered is not shown, it having been red with the window off too. By the written rule C01's figure sent the default back to 0; the engine was changed in place of that.
- [measured] What lands, cold, off and 16 pages, p50: 64 scattered rows 5,325 and 1,214 us, a list of 64 keys 6,041 and 1,530, an `UPDATE` of 64 rows 6,158 and 1,394.
- [refuted] That the changed engine is the slower one cold, which the review left open: run side by side for six rounds no figure is worse in each, and a list parks 3.14 times against 3.07.
- [verified] S3's stalls are not the window's: 6 slices of 14 each at the opening, off and at 16 pages. KG-556 has them.
- [opened] KG-557: a heap's key set and a heap's write, whose rows no window names, ask a cold page twice. Not fixed here: it would have voided the overhead run.

**What the milestone leaves**: C3, a join's inner probe, is not built and Q7 `[quiet-wrong]` stays the operator's. IO-AF-002-Q0 (b), the surface for its own sake, is the operator's. For IO-AE-001:
`DiskQueue::TrySubmitHint` is not in the tree and stands at `55edb2139`; what the two can share here is `PageStore::AskAhead`, `BtreeNameColdPage` and `AheadWindow`. KG-093, KG-462 and KG-550 are restated.
No superblock move, so no tag (`rule-dev-branch.md` rule 6).

Not run: C04 and C03's cut form on the landed engine (both on the one before it, none red); the perf archive's own cases; the window at 16 pages with nothing cold.

Review (`critics-developer`), three passes. The first read the engine before its last change; its fixes are in `fd67a25dc`. The second read that commit and found no path from the window or the watch to a reply,
a row written or the miss note; applied: three passages of the specs and the gaps; not applied: KG-557's fix, a cell for a multi-row heap set, and three simplifications, each a build input. The third re-derived the
results file by its own scripts: the tables and the verdicts stood, about fifteen sentences were corrected or narrowed, and `twin` was run for what it left open.
Suite: `ctest -LE bs-nightly` in Debug on `fd67a25dc`, which holds `origin/dev` `dc9d4637e` whole: 6,866 passed, 2 skipped, 2 disabled, 0 failed, 571 s; documents and `bench/` alone after it.
Budget: about 110 minutes under the lock by estimate, **over the close's 80**, the two red runs and the three void ones the cause.
