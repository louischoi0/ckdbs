# IO-AE-001-S0 - the census: where a transaction's cold reads are, what a warm's descent holds, and what the disk queue has to learn

Stage S0 of `workorder-io-ae-001-a-key-warmed-ahead.md`, on `wf-io-ae-001` at
`918abd095` (`v3.7.11-80-g918abd095`). No engine code was changed. Tags:
`[source-read]` at `918abd095` with `path:line`; `[measured]` from the perf
archive at `0c0af0b`, or from the rig's smoke where it says so; `[design]`
CLA's, unbuilt. `D:` before a line number is
`src/server/command_dispatcher.cpp`, `P:` `src/storage/device_page_store.cpp`.
H, R and Q are the order's.

## 0. The answers

- **§1.3 of the order stands, row for row**, derived again by
  `tools/io_ae_s0_archive.py`. At C03 a transaction makes 2.76 to 2.77 pool
  misses and spends 1.32 to 1.45 % of its time in them. **60 % are made inside
  a `CALL`** (§1).
- **The driver's pre-reads leave a `CALL` its customer row and none of its
  stock rows.** The stock keys are known to the client before the call and
  nothing asks for them (§2). That is IO-AE-002's subject, not this order's.
- **A read descent holds one page at a time, and a refused one holds nothing**
  but its relation's `IS` and its core's statement epoch, both given back
  before a park. R6 needs no new discipline: the column gather's step already
  is this task (§3).
- **R5 is not kept by calling `SubmitWarm`.** Four of its paths read on the
  asker's core, and one more reads a queued request there later (§4). A refusing
  submit is one new entry point of the seam, for this order and IO-AF-001.
- **H6 has a hole outside the queue**: on a file system that refuses
  `RWF_NOWAIT`, the "no wait" read is a blocking one. There a warm has to do
  nothing at all (§4.3).
- **R10 fails on both backends today**: B-thread is one queue in arrival order,
  and on B-ring a hint can take the slot a statement needs, which then reads on
  its reactor (§4.2).
- **A frame has the room R11 needs**: one byte of padding, no growth. Its cost
  is a test on every hit, H7's to read (§5).
- **R8 needs a fifth heat**: no fetch today enters a fault at usage 1 and
  leaves a hit alone (§5).
- **S1 runs under `DEV-GATED`** (Q8): `DEV-FIXED` needs root, which this run
  has not (§9).

## 1. Where a transaction's reads are `[measured]`

    python3 -I tools/io_ae_s0_archive.py

Case `KDS-v3.7.6-AB`, three reps a scenario. The first table reproduces the
order's §1.3 for reads a transaction, time, share and parks. What it adds:

| scenario | reads a tx | of them var-heap | µs a read |
|---|---|---|---|
| C01 | 0.61 to 0.62 | 0.19 to 0.20 | 3.9 to 4.9 |
| C02 | 0.00 to 0.01 | 0.00 | 14.0 to 33.8 |
| C03 | 2.76 to 2.77 | 1.01 to 1.02 | 31.4 to 34.1 |
| C04 | 0.07 to 0.08 | 0.02 | 55.0 to 68.9 |

**Q7 (a) leaves a third of C03's reads out of reach** (1.01 of 2.77 are a
spilled value's page).

By statement shape at C03, all reps (12,340,714 page reads):

| shape | calls | page reads | a call | of all |
|---|---|---|---|---|
| `CALL`, every template | 4,280,779 | 7,393,402 | 1.727 | 59.9 % |
| customers by last name (an index, then its rows) | 1,261,807 | 3,187,407 | 2.526 | 25.8 % |
| stock by key | 2,716,958 | 934,390 | 0.344 | 7.6 % |
| customer by key | 2,183,667 | 566,002 | 0.259 | 4.6 % |
| orders by customer (an index) | 178,877 | 139,847 | 0.782 | 1.1 % |
| the collector's `sys.relation_stats` | 3 | 110,030 | - | 0.9 % |
| item by key | 20,029,041 | 9,400 | 0.000 | 0.1 % |

- **`sys.statement_stats` has one row for every `CALL`**, whatever template it
  names, so the archive cannot split the 59.9 % by template.
- A run DE discards counts its reads again (KG-093), so the shapes that park
  read a little high.
- 26.9 % of the reads are an index's rows, which `WARM` does not name (§6 of
  the order); they are IO-AF-001's.

## 2. What the archive driver's pre-reads leave for its `CALL` `[source-read]`

`harness/oltpc/src/oltpc.rs` at the archive's `0c0af0b`.

| transaction | read before the call | what the body touches | left cold |
|---|---|---|---|
| NewOrder (`new_order_call`) | each line's item, the warehouse, the customer | district, orders, new-order, order lines (appends), **each line's stock row** | **the stock rows** |
| Payment by name, 60 % (`payment`) | every customer of the name | that customer, warehouse, district, history | the customer's spilled value, where the body reads it |
| Payment by id | nothing | the same | **the customer row** |
| Order-Status | the customer, its last order | the order's lines | the lines' leaf |
| Stock-Level | the district | 20 orders' lines and their stock | both |
| Delivery (`oc_dlw`, one call) | nothing | ten districts' oldest orders | all |

**That a read sent ahead serves the write is already measured**: on the
driver's explicit path (4 % of its transactions) each stock `UPDATE` follows a
`SELECT` of the same key, and in C03's first rep, start-up included, the
1,169,330 updates made 0 page reads where the reads before them made 418,288.

`Estimate: the stock rows are 60 to 95 % of the CALLs' reads at C03 (basis:
20.0 million order lines in three windows x the explicit path's 0.344 reads,
which counts discarded runs, against 7.39 million; confidence: low).` It is
stated because it says where IO-AE-002 would look, and it moves nothing here:
the oracle over every read is still 1.3 to 1.5 % (§1).

## 3. What a descent holds, and the task a warm is `[source-read]`

**The descent.** `DescendTo` (`src/storage/btree/btree.cpp`) reads an internal
page, takes its child's id and releases it before asking for the child: one pin,
one shared page latch. A write's leaf aside, two pages are held in one place
only: `LeafStillCoversKey` fetches the right sibling under the leaf's hold.
`BtreeLookup` reaches it for a key past its leaf's last one - an absent key, or
a racing split's.

- **A warm calls `BtreeSeekLeaf`, not `BtreeLookup`** `[design]`. It ends with
  the leaf fetched, never asks the sibling and never looks at a slot, so R4's
  "reads no row" holds by the call chosen. A leaf split between the parent's
  read and its own is then the wrong half; a warm may be wrong (R3).
- A read descent asks the anchor for a stale root never, and gives up
  `TxnConflict` after its restarts, having noted a structural refusal on the
  thread. **The task clears that note too** (`storage::ClearStructuralRefusal`),
  as the gather's clears the pool's. Every statement's head clears both, but a
  statement that parked after its body reads the structural one as it resumes
  (`StructuralRerunDue`, D:1523), and would run again for a warm's.
- **The fetch may wait for a page latch** (`AcquirePageLatch`, a spin): a warm's
  shared one waits out a writer that holds the page exclusive, and that writer
  may be reading a sibling from the device under it. A `SELECT`'s descent waits
  the same way. No wait event is booked, so **H6's count does not see it**; the
  count to read is `contention_page_latch_waits`.

**At a refusal** the store has reserved a slot before it asks the device
(`FaultIn`, P:1243) and gives it back. So a refused fetch may have reclaimed: at
a full pool a warm's first pass can evict, walking batches until one frees a
frame, and it writes nothing back (`ReserveFrame`'s drain is for a statement that
armed it, P:991). A pool with nothing to give costs it every retry's laps and a
walk of the whole frame table before `ResourceExhausted` (P:997). A page another
core is reading is refused with no slot taken (P:3145); submitting it asks the
device for the same page twice.

**What stands outside the descent** at a `SELECT`'s park: nothing (D:955,
"Its view, its borrow and its pins ended with the run"). A warm's pass is
`StepGatherPages`' (D:7357), which PLAN-AE-002 built for the same reason:

1. `StatementEpochScope`, which also revalidates the catalog;
2. a try of the relation's `IS` under a read holder's id; busy means a DDL, and
   the warm is dropped (R3) where the gather asks again later;
3. the relation by oid - gone, or no longer a btree, drops it. **The gather does
   this outside its refusal scope** (D:7381), and `InitTableAccess` on a memo miss
   reads the catalog's chains and the relation's anchor, which the sweep may have
   taken: blocking reads on the core, against R5. Any root growth or DDL drops the
   memo, between two passes too. `[design]`: a warm takes the memo's entry or
   drops the key; it never fills. The statement's own bind fills it as a
   `SELECT`'s does, and may read there: H6 is the task's, not the bind's;
4. **a `MissRefusalScope` for each key** `[quiet-wrong]`: the note keeps the
   first page refused, so one scope over the set would name one page, and a
   note outliving its scope discards the next statement of the thread and runs
   it again;
5. everything given back; the refused pages, less duplicates, submitted
   together (R7); the wait, under a deadline as every read's park is.

**The pass after a read books an `io.page_read`** for its copy out of the
operating system's cache, unless the fetch runs in a `ParkedReadScope` naming the
page (P:1281). So does a first pass the cache answers. H6 as written, "no
`io.page_read` booked", is then refuted by a warm that never waited: S3 takes the
scope for the first and S4 reads the time, or the event's rows, for the second.

The task is a unit (`sched::Task::unit`): it holds page ids while it descends,
and a leaf unlinked meanwhile waits for it. It is one while it is parked too, so
an unlinked page's free, any relation's, waits for the oldest warm.

**Passes.** A pass brings each key one level closer, so a cold key needs at most
the tree's height; the archive's trees are of height 3 `[assumed]`, and their
inner pages are resident. The bound is a small constant, past which the key is
dropped and counted: R5's "never read where it stands" is what separates it
from DE's eight.

## 4. The disk queue: what a refusing submit has to be

### 4.1 Where `SubmitWarm` reads on the asker's core `[source-read]`

Four call sites today, not the order's three: D:968 (a descent's re-run), D:2182
(the synchronous dispatch), D:7394 (the column gather, since PLAN-AE-002) and
D:11233 (the walk's park).

| backend | when | what a hint must get instead |
|---|---|---|
| B-ring | the core's 32 slots all in flight (`full()`) | a refusal |
| B-ring | after `Stop` | a refusal |
| B-ring | `WarmTarget` says no: an id past the file, or a device with no descriptor | a refusal; past the file the read itself fails before the device |
| B-ring, **later** | the kernel refuses the submission: `SubmitPending` makes every queued read in place, in phase 5 | **a hint's is marked done unread** |
| B-thread | no thread runs | a refusal |
| B-sim, inline | always | a refusal: the inline shape has nowhere to complete |

### 4.2 The order of service (R10) `[source-read]`

- **B-thread**: one `deque`, first come first served, 4 threads, no bound on its
  length. A statement's read behind 64 hints waits for 61 of them.
- **B-ring**: a queue a core, in the kernel's order, so a request is not queued
  behind another in the engine. **But the slots are shared**: with 32 hints in
  flight a statement's own refused page finds the ring full and is read on the
  reactor - the stall DE removed, put back by a hint.

### 4.3 The entry point `[design]`

    // A read nobody waits for. Refused (false) where taking it would read in
    // place, or would leave no room for a statement's; never reads here.
    virtual bool TrySubmitHint(PageId page_id, std::uint32_t core, Ticket* ticket) = 0;

- **B-thread**: a second deque, taken from only when the first is empty, and at
  most `kPageReadThreads - 1` hints on threads at once, so one thread is always
  the statements'. No statement's read is queued behind a hint's; a second one at
  the same instant may still wait for a hint a thread has begun. Refused past a
  bound on the deque's length.
- **B-ring**: refused where taking it would leave fewer than a reserve of the
  core's slots free. The request carries a `hint` flag for `SubmitPending`. **A
  statement's read past the reserve still finds the ring full** and is read on
  the reactor, where without hints it had 32 slots: the reserve bounds R10's
  breach and does not end it. Making it end is a queue of refused statement reads
  the ring does not have.
- **B-sim**: deferred mode only; the seed's draw interleaves hints and reads.
- It is IO-AF-001-R3's primitive too (that order's §1.4), and is built here.
  A hand-on there drops its ticket; a warm keeps it for its next pass.

**A device that cannot answer "would wait"** `[source-read]`:
`FilePageDevice::ReadPageNoWait` remembers a file system's refusal of
`RWF_NOWAIT` and from then on reads synchronously (`file_page_device.cpp:160`).
A `SELECT` loses nothing by it; a warm would stop its core for every page. **So
the device says so** (one virtual, `false` by default), and a warm on such a
device is accepted and dropped, counted under that cause. The read that finds it
out is still made, once an instance.

**R9's bound**: hints in flight, instance-wide. The reserve, the deque's bound
and the budget are three numbers S4 prices; `[provisional]` starts are a reserve
of 8 slots and 64 pages in flight. **On B-ring the slots bind first**: a warm runs
on one core, so it has 24, and R5's "else the key is dropped" would drop 40 of 64
cold keys on the first pass. **So a key refused for room is asked again at the
warm's next pass, within the pass bound, and dropped only past it**; R5's "never
read where it stands" is untouched. Adopted under the auto gate (the order's
§4a).

## 5. The frame, the heat and the counters `[source-read]`

- **Room**: `Frame` is 56 bytes under a `static_assert`
  (`device_page_store.hpp:1217`). After `pins` come `usage`, `writing`,
  `owes_image` and one byte of padding before `dirty_gen`: R11's mark goes
  there and the size does not move.
- **Who sets it**: `InsertFrame`, on a warm's fault. **Who clears it**: the
  first hit that is not a warm's, counted "used"; `ReleaseFrameLocked`, the one
  function every eraser passes through, counts it "untouched" while it stands.
  Pages read, less used, less untouched, are the ones still waiting.
- **The hit pays one test of a byte on a line it has loaded** (`HitLocked`,
  P:1214). R11 asks for it and H7 prices it. If it is read, the fallback is the
  mark in `usage`'s top bit, looked at only where the count is not below its
  cap; four sites read `usage` (P:852, P:1223, P:1354, P:3744), which is why it
  is not the first form.
- **The heat**: `FetchHeat` has four values and none is R8's. A fifth enters a
  fault at 1 and leaves a hit alone. The hit's test stays one compare only if
  the two that leave a hit alone are the last two: `kScanNoWait` stands after
  `kRing` today and bumps, so it moves ahead of it. `GetForRead` fixes
  `kWarm`, so `DescendTo` takes its read's `PageAccess` from its caller. A second way in with no heat change is refused:
  a repeated `WARM` would hold a page at the cap (EV3, EV7).
- **A descent's inner pages** are hits a warm must not bump either; the same
  access carries it.

## 6. The statement's way in `[source-read]`

- **Routing**: `WARM` as a verb of `DispatchInner`, tested last, beside
  `IsAdvisoryLock`, so no other statement pays (D:2743). No word is reserved.
- **`RequiredRole`** (D:2256) refuses an unlisted word to all but admin: Q3 (a)
  is one name in the readonly floor's list.
- **`READ ONLY` transactions** admit by a list too (`ReadOnlyAdmits`, D:297): a
  warm writes nothing and joins it, which Q4 (a) implies.
- **A failed transaction** refuses it with no line added
  (`Session::AdmittedWhileFailed`); **the archive's gate** does not name it, and
  need not: no record is written.
- **Bound parameters**: a statement with no kept parse has its `?` replaced by
  literals before it is dispatched (`kwp_session.cpp`, `LiteralOf`), so a verb
  takes them with nothing built.
- **The `WHERE`** has no parser of its own. `UPDATE r SET ... WHERE` and
  `SELECT` share `ParseOptionalWhere`; the key forms are the compiler's
  (`Lookup` with a key or a `KeySet`, `step_compiler.cpp`). S3 compiles the same
  conditions and asks which step came out, so `WARM` cannot name a key a
  `SELECT` would not. An embedded primary key comes with it: its equality
  compiles to a `Lookup`. **The step's kind is not enough for R1**: `id = 5 AND
  c0 = 3` is a `Lookup` too, its other conjunct in the residual, and taking it
  would accept a spelling and do something else. S3 also asks that every conjunct
  is the key's, and refuses a heap by the relation's kind.
- **The task** is submitted to the session's own core, `maintenance`, as the
  gather's is (D:7313).

## 7. DT's Census B and C, read again

- **B** (a write that wrote nothing may be run again) and **C** (who swallows a
  refused fetch on a write path) stand as written and are not this order's: a
  warm runs in no statement's body, arms the thread for its own fetches alone
  and leaves no note. **No write's fetch is made refusable here.**
- What they say for S1: a cold write's miss stops its core whatever is sent
  ahead, unless the page is resident by then. The cells count exactly that
  (§9, reads on a core).

## 8. The hypotheses, as S0 leaves them

| | |
|---|---|
| H1, H2 | S1's. The archive bounds H1 at C03 (§1) |
| H3 | its reading half is confirmed by source: a key set of `SELECT` hands on one page a run and reads the rest on the reactor past eight (`kMaxMissReruns`, `command_dispatcher.hpp:2950`; `RunKeySetStep` descends key by key). S1 counts it |
| H4 | S4's |
| H5 `[quiet-wrong]` | rests on §3's list: no view, no row, no slot read, three thread notes (miss, structural, pool) cleared on every way out, the store's own fetch the one publisher |
| H6 | false of `SubmitWarm` (§4.1) and of a device that refuses `RWF_NOWAIT` (§4.3); S3 builds both ways out and tests each |
| H7 | two things on an idle instance's path: §5's test on a hit, and nothing else found |

## 9. S1's cells

`tools/io_ae_s1_ceiling.py`; its docstring is the definition. A btree of 900,000
rows, 1,008 MiB, over a pool of 16,384 frames (128 MiB) in a scope whose memory
is held to the server's own plus 128 MiB.

| | |
|---|---|
| the write | one autocommit `UPDATE ... WHERE id IN (<K keys>)`, K = 1, 8, 64; keys drawn uniformly over eight pools' worth, so about nine in ten miss (0.89 page reads a batch at K = 1 in the smoke) |
| open arms | A no ask; B0, B1, B10, B100 the batch's keys sent that many device reads before it is due, shared over 8 connections; O10 (K > 1) the same by one `SELECT` on one connection, for H3; C10 half the keys wrong |
| closed arms | TA and TB, batches back to back, in TB each asker up to 4 batches ahead, going on from the writer when caught: the throughput half of Q1 |
| beside them | two sessions of resident point reads on the writer's core: H1's "sessions on its core" |
| counted | throughput, p50 and p99 from the due instant; batches due and never sent; reads made on a core, which are the page and var-heap reads less the discarded runs; ASH in the last round |
| `cores` | 1, then 4 with the writer and the point reads on core 0 (`SET PRIORITY analytic`) and the askers over cores 1 to 3 |
| rounds | 3, every arm once a round; the gate reads each round's ratio to its own A |

**Q8**: `DEV-GATED` `[design]`, adopted under the auto gate (the order's §4a).
`DEV-FIXED` loads a kernel module, which needs root, and the runner refuses
that. The gate here is a probe of random 8 KiB reads, not the sync probe
`CLAUDE.md` describes: the cell's wait is a read's.

**Durability is `relaxed`** `[design]`: a sync a batch would add a wait an ask
cannot touch. It makes S1's figure a ceiling, and the results file has to say so.

**What the smoke runs showed** `[measured]`, one or two rounds of 1.5 to 2.5 s,
kept outside the tree in `~/bench-runs/io-ae-001/smoke/`. **They set the rig and
decide nothing.**

- With 32 MiB over the server's own memory, on a smaller relation, the kernel
  killed the server for the scope's limit; at 128 MiB it ran.
- At an open rate of 1,000 batches of 8 keys a second, writing back and logging
  the pages stalled reads for tens to hundreds of ms, in A as in B, and hid
  every difference. The rate is now a tenth of what the batch's reads would
  fill, 500 batches a second at most.
- A closed slice's write-back spilled into the slice after it. The closed slices
  now come last in a round, each followed by `SYNC` and 3 s.
- So settled, two rounds of A read p99 at 621 and 735 µs (K = 1) and 1,595 and
  3,699 µs (K = 8). **S1's spread at K = 8 may exceed the gate's 5 %**; three
  rounds of 4 s are what the budget holds.

**What the review found in the rig, changed and smoked again** `[measured]` (one
round, 2 s a slice, `cores` 1 and 4, K = 1, 8, 64, gap 10; 34 slices, 0 errors,
0 wrong replies; `smoke/out3`):

- At `cores = 4` the placer had moved the sessions between slices. A connection
  does not hold a core; the priority partition does. Now every slice read the
  writer and the point reads on core 0 and the askers on cores 1 to 3.
- In TB the asker had fallen behind and asked for batches already written. At
  K = 8, `cores = 1`, it now reads 19,655 parks against 5,277 reads on a core,
  where it had read 161 against 10,364.
- One `SELECT` reads its keys one at a time and stops its core past eight, so it
  was no ceiling at K = 64. The keys are now shared over 8 connections, 8 each.
  Reads on a core at K = 64, B10 against O10 against A: 1,967, 2,636 and 2,747
  at `cores = 1`; 589, 2,693 and 2,919 at `cores = 4`.

**Three limits the verdict has to state.** Eight askers still ask 8 keys each in
turn, so at K = 64 B stays below what a `WARM` asking for all together could
give: no gain there does not refute the statement. The device is gated once a
mount, not once a slice. And at K = 8 and 64 the closed arms run the device into
its write-back: the point reads' p50 passed 100 ms in three of those eight
slices, and TB's throughput against TA read from 0.68 to 2.50 in the one round.

`Estimate: S1 takes 18 to 20 minutes, load and rests included (basis: 156
slices of 4 s, 1.5 s of overhead a slice in the smoke, two mounts' rests;
confidence: medium).` The stage's budget is 25.

## 10. What S0 did not do

- No suite: no build input changed. No overhead: S5's.
- `join`, `EXPLAIN` and template bodies' classes were not read for `WARM`; a
  `WARM` inside a template is refused by whatever refuses an unknown body
  statement today `[assumed]`, and S3 checks it.
- The archive's tree heights were not read (§3).
- `TrySubmitHint`'s effect on B-thread's lock was not priced: the second deque
  is under the same `mu_`.
