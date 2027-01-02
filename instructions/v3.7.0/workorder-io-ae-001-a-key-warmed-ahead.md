# Work order IO-AE-001 - a key warmed ahead: `WARM`, a statement that asks for a key's pages to be in the pool and is answered before they are

Status: **CLOSED 2027-01-01: `WARM` is in the engine as an option, off by
default** (`warm_keys_per_second`, 0 to 1,000 keys a second for the instance).
It had closed narrow on 2026-12-31: built at `55edb2139`, short in S4 of the bar
S2 had set for it to stay, and withdrawn by S5. The operator's word of
2027-01-01 brought it back with no gain to show, provided it costs nothing and breaks
nothing (`raft-marks-2027-01-01.md` §1), and S6 did that. S0 to S6 landed, under
auto gate (§4a). Written 2026-12-29. New letters in `IO`
(`docs/rules/rule-document-ids.md` rule 2.3). **Measurement first, then a
gate, then the build**: S0 and S1 build nothing in the engine, and S3 opens
only on Q1.

Written by CLA in a claude.ai session on `io-ae-001-a-key-warmed-ahead` from
`f878c328` (`origin/dev`), documents only, on the operator's words of
2026-12-29 (KST), given in Korean and rendered in `raft-marks-2026-12-29.md`
§4. **Nothing was built for this order, no suite was run, no cell was
measured and no `critics-developer` review was made of it.** §1.3 is read
from the perf archive's raw files, by a script the session did not keep. Inside
this file `S0`, `R1`, `Q1` are `IO-AE-001-S0`, `-R1`, `-Q1`.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree at
`f878c328`; `[measured]` quoted, with its file; `[design]` CLA's proposal,
unbuilt; `[assumed]` unverified.

Related: `docs/conceptnotes/cn1-agent-operable-optimization-surface.md`
(CN-1: R1 to R6, §5's `WARM` row, §7's gate, §8 items 2, 3 and 5);
`docs/spec/page.md` §12; `docs/spec/eviction.md` EV1, EV7, §7;
`docs/spec/sched.md` §4; `docs/spec/protocol.md` §10 (roles);
`include/kds/sched/disk_queue.hpp`; `include/kds/storage/miss_refusal.hpp`;
`include/kds/storage/page_store.hpp` (`FetchHeat`);
`instructions/v3.4.0/workorder-de-page-read-off-the-reactor.md` (DE);
`instructions/v3.5.0/workorder-dt-write-path-yield.md` (DT, §7's Census B
and C); `instructions/v3.6.0/workorder-io-aa-001-completion-queue.md`;
`instructions/v3.6.0/workorder-io-ab-001-data-file-direct.md`;
`instructions/v3.6.0/workorder-txn-ab-001-call-claims-its-keyed-rows-at-its-head.md`;
`docs/inflight/known-gaps.md`
KG-089, KG-093, KG-462.

## 0. What IO-AE-001 is

`[operator]` A statement, sent as an asynchronous command, that loads the
pages of a named key into the pool ahead of the statement that will use
them. It is offered as an optimization API to the AI agent that operates a
kdbs instance.

`[design]` CN-1 named this lever in September - `WARM rel WHERE id IN
(...)`, "no residency-priority verb exists" - and left two things open:
whether the agent's observation is a dedicated verb or its own `SELECT`
(§8 item 2), and a measurement before anything is built (§7). This order is
the dedicated verb, behind that measurement.

**What a `SELECT` sent ahead already does, and what it does not.** A plain
`SELECT` by tuple key leaves its pages resident, and its descent parks
rather than stops its core (DE). Four things separate it from the lever the
operator describes:

1. it is answered after the read, not before;
2. it reads one refused page a run, is run again from its head, and after
   eight refusals reads the rest on the reactor (KG-093);
3. it takes a view and reads the row;
4. nothing bounds it and nothing counts whether the pages it left were
   used.

S1 measures the ceiling with that `SELECT`, with no build. The verb is
built only if the ceiling is worth it (Q1) and only for what the `SELECT`
cannot do (H3).

## 1. Survey

### 1.1 What the code does `[source-read]`

- **There is no prefetch.** "There is no prefetch and no read coalescing"
  (`page.md` §12); eviction's non-goals leave it to "the scan/executor
  layer" (`eviction.md` §7).
- **A miss is a blocking `pread` on the reactor for every caller but
  three**: a top-level plain `SELECT`'s head run inline, its outermost walk,
  and its outermost reverse walk (`page.md` §12, KG-462). **A write's miss
  always stops its core** (KG-089): DT measured it and built nothing.
- **The seam a warm needs exists.** `DiskQueue::SubmitWarm(page_id, core)`
  reads a page off the reactor and drops the bytes; what it leaves is the
  page in the operating system's cache, where `ReadPageNoWait` finds it
  (`disk_queue.hpp`, `page_device.hpp`). It has three call sites, all in
  `command_dispatcher.cpp`.
- **A full ring reads where it is asked.** With every slot of a core in
  flight, B-ring "makes the read where it is asked ... the asker's core
  waits for the device" (`ring_disk_queue.hpp`); depth 32 a core,
  `[PROPOSED]`. B-thread has 4 threads and one queue, first come first
  served (`thread_disk_queue.hpp`), `[provisional]`. **Neither tells one
  asker's request from another's.**
- **The refusal arm is a statement's**, set by the dispatcher around a body
  "that writes no page and has handed no row on" (`miss_refusal.hpp`).
- **Heat is the fetch's**: `kWarm` enters a fault at usage 1 and bumps a
  hit; `kScan` enters at 0 and bumps a hit; `kRing` enters at 0 and never
  bumps (`page_store.hpp`). The cap is 5. No value enters at 1 and leaves a
  hit alone.
- **Groups are `foreground`, `maintenance` and `system`**, engine-defined;
  "adding one is a design change" (`sched.md` §4).
- **Authorization is by statement class**: three ranks and one capability,
  `+plan`; "unclassified commands require admin" (`protocol.md` §10). There
  is no agent role and no grant on a relation.
- **The path rests on the operating system's cache** and would leave nothing
  behind under `O_DIRECT` (KG-093); IO-AB-001, written and not opened, is
  the order that opens the data file direct.

### 1.2 What was measured before `[measured]`

| what | reading | where |
|---|---|---|
| a cold point `UPDATE`, device probe p50 47 µs, `cores = 1` | the reactor held 87 to 91 µs a read, 27 to 28 % of the core at 2,000 writes a second; co-located p95 from 0.40 ms to 1.5 to 2.0 ms, p99 unmoved | `bench/v3.5.0/results-dt-s0-premise-v3.4.17-150-g60dc593af.md`, KG-089 |
| a miss answered by the operating system's cache | 3.5 µs | DM, quoted in IO-AB-001 §0 |
| a parked miss under B-ring against B-thread | parks 34 to 44 % less, 8 to 12 µs more CPU on the asking core | `bench/v3.6.5/results-io-aa-001-s4-v3.6.5-47-g765451c59.md` |
| four reader threads against one ring, standalone | about 31,000 against 54,000 to 117,000 8 KiB reads a second | `bench/v3.6.5/results-io-aa-001-s1-v3.6.5-44-gecd79c56b.md` |

### 1.3 What the perf archive already holds `[measured]`

`db-perf-archive` at `0c0af0b`, config `KDS-v3.7.6-AB` (`762948f50`, 8
reactors, `disk_queue = ring`, `buffer_pool_frames = 131072`, templates
`only-dlw`), three reps a scenario, 600 s each. Read from each rep's
`raw/<n>/collect.json`: `sys.wait_stats`' instance rows for `io.page_read`
and `io.var_heap_read`, end less start, and `pool_would_wait`; transactions
from `driver.json`. **Derived in the writing session by a script that was
not kept; S0 derives it again with one that is.**

| scenario | reads a transaction | read time a transaction | share of a transaction's mean time | parked reads a rep |
|---|---|---|---|---|
| C01 baseline | 0.61 to 0.62 | 2.4 to 3.0 µs | 0.07 to 0.08 % | 4,404 to 5,032 |
| C02 high contention | 0.00 to 0.01 | 0.1 to 0.2 µs | 0.01 % or less | 243 to 398 |
| **C03 memory exceeded** | **2.76 to 2.77** | **87 to 94 µs** | **1.32 to 1.45 %** | 39,117 to 44,225 |
| C04 single terminal | 0.07 to 0.08 | 4.2 to 5.2 µs | 0.66 to 0.75 % | 2,655 to 2,789 |

- "Mean time" is terminals x 600 s over transactions: 6.0 to 6.8 ms at C03.
- A read's mean at C03 is 31 to 34 µs, at C01 3.9 to 4.9 µs: at C01 the
  operating system's cache answers, at C03 it answers most.
- The time includes the parks, which stop no core; it is an upper reading
  of what stopped one.
- **So an oracle that removed every read at C03 gives back at most 1.3 to
  1.5 % of a transaction's own time.** What a stopped core cost the
  sessions beside it is not in these rows; DT's cell is the one reading of
  it.
- The driver already sends reads ahead of its `CALL`s (8,113,534 beside
  1,525,745 calls in C03's first rep, `driver.json`'s `pre_reads`). Which
  pages those leave resident for the call is S0's.

**This is why the gate is not read at a scenario** (Q1): CN-1 §6 ranks
uniform-random OLTP "weak" and says a concept that claims it "will not
measure well and should not be claimed".

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | Where a write's pages are cold on the device and its key is known ahead, a read sent ahead moves throughput, p50 or p99 of the writer or of the sessions on its core | no arm of S1 leaves the spread in 3 interleaved pairs |
| H2 | The gain needs lead time: it falls to nothing as the gap between the ask and the use falls under one device read | the gain is the same at every gap, or present at none |
| H3 | A key set of cold keys asked by `SELECT` is read one page a run and stops its core past eight; asked all at once and never on the reactor, it is resident sooner and stops nothing | the `SELECT` arm of S1 reaches the same residency in the same time with no `io.page_read` on the reactor |
| H4 | A wrong ask costs a bounded amount: `WARM` of keys nobody uses, at the budget's rate, leaves C01's and C02's throughput, p50 and p99 inside the spread | any leaves it |
| H5 `[quiet-wrong]` | No statement's answer depends on a `WARM`: every reply of the simulator's schedules is byte-equal with and without warms interleaved, a dropped relation and a split under a warm included | one reply differs |
| H6 | A `WARM` never stops a core: no `io.page_read` or `sysio.*` is booked on a reactor's stack for one, with the queue full and with it empty | one is booked |
| H7 | An instance nobody sends `WARM` to costs what it did | C01 or C02 leaves the spread against the opening commit |

## 3. Rules `[design]`

- **R1 - the statement.**
  `WARM <relation> WHERE <tuple key equality or key set>`: the `WHERE` forms
  a `SELECT` compiles to a `Lookup` step, a key set included
  (`parser-v2.md` §1, I10). Literals or bound parameters. A dispatcher
  verb: no word reserved, no fingerprint version moved. Any other `WHERE`,
  a heap relation, a view and an index are refused `NotImplemented` at the
  byte of the offending token.
- **R2 - answered at acceptance.** The reply leaves after the parse, the
  bind and the role check, and before any page is asked for. It carries no
  row and no count: not how many keys exist, not how many pages were
  resident. A `WARM` that names a relation that does not exist is refused;
  one that names a key that does not exist is not.
- **R3 - a hint, and droppable whole.** Nothing waits for a warm and
  nothing reads its outcome. Any warm may be dropped at any point - at the
  budget, at a full queue, at a DDL on its relation, at `STOP` - and a drop
  is counted, never an error (CN-1 R6-1).
- **R4 - result-neutral `[quiet-wrong]`.** A warm takes no view, no row
  lock and no advisory unit, reads no row, and writes no page, no log
  record and no statistic a plan reads. A page it brings in is published
  by the store's own fetch and by nothing else: no second publisher of a
  page is added, under the operating system's cache today or under
  IO-AB-001.
- **R5 - never on the reactor.** A warm's fetch is always one that may be
  refused. A refused page goes to the disk queue only if the queue takes it
  without reading in place; else the key is dropped. A warm is never run
  again past a bound and then read where it stands, as a `SELECT` is.
- **R6 - holds nothing across a park.** No pin, no latch, no relation hold.
  Each pass takes what a `SELECT`'s descent takes and gives it back before
  it waits (AR2).
- **R7 - all of a statement's reads are asked together.** Every key's
  first refused page is submitted before the task waits for any.
- **R8 - no heat a foreground fetch did not give.** A page a warm faults in
  enters as an ordinary miss does, at usage 1; a page it finds resident is
  left as it is. Repeating a `WARM` holds no page (EV3, EV7).
- **R9 - budgeted.** One instance-wide bound on warm pages in flight,
  `[provisional]` until S4 prices it, and a bound on keys a statement.
  Past either, the rest is dropped and counted (CN-1 R3, D-G).
- **R10 - behind the foreground.** The task runs in `maintenance`; no group
  is added. A foreground statement's parked read is never queued behind a
  warm's: how, on each backend, is S0's to read and S3's to build.
- **R11 - observable by SQL.** `SHOW META` `warm_*`: statements, keys
  asked, keys resident already, pages read, keys dropped by cause, and
  pages a warm brought in that a foreground fetch hit before the sweep took
  them against those it took untouched (CN-1 R5).
- **R12 - the contract names the pool, never the path.** The manual says
  "resident in the pool, on a best effort". The operating system's cache is
  how, today.
- **R13 - the bar** is throughput, p50 and p99 (`bench/README.md`); CPU is
  reported and decides nothing. The archive is read first (`CLAUDE.md`).

## 4. Items (IO-AE-001-Q), CLA's proposals

No item carries the operator's mark; §4a has CLA's.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether and when it is opened | (a) now; (b) after the TPC-C work in hand | the operator's. §1.3 says the scenarios gain little, so CLA sees no harm in (b) |
| Q1 | **The gate that opens S3** | (a) one cell of S1 where a read sent ahead improves throughput or p99 by 5 % or more in each of 3 interleaved pairs, p50 no worse; (b) GB's bar, 1 %; (c) build regardless; (d) a scenario of the archive only | (a), `[provisional]`. (d) is answered by §1.3. The bar's value is the operator's |
| Q2 | Which workload the gate is read at | (a) a batch of known keys over a relation several times the pool, written by tuple key, the device answering; (b) (a) and one the operator names | (a), and (b) where one is named: (a) is CN-1 §6's first row as CLA imagines it, not evidence that an application has it |
| Q3 | Who may send it | (a) any rank that may `SELECT`; (b) `readwrite`; (c) a capability beside the rank, `+warm`, as `+plan` is | (a): it changes nothing a reader could not change with a `SELECT`. An agent role (CN-1 R4) is not built here |
| Q4 | Inside an explicit transaction | (a) accepted, takes nothing of the transaction's and is not undone with it; (b) refused | (a). In a failed transaction it is refused as every statement is |
| Q5 | The group | (a) `maintenance`; (b) a fourth group | (a) |
| Q6 | Heat `[design]` | (a) R8; (b) enters at 0, as a scan's | (a): at 0 the sweep may take the page before its user arrives. S4 reads both |
| Q7 | A spilled value's page and the undo chain | (a) not warmed; (b) the value's page too | (a): both need the row read, which R4 forbids |
| Q8 | The method (`DEV-...`) | asked when S1 opens | a cell where the device answers needs `DEV-GATED` or `DEV-FIXED` |
| Q9 | Whether CN-1 §8 items 2 and 3 are answered by this order's close | (a) yes; (b) left open | (a), at the close and not before |

## 4a. Marks

None is the operator's. Each is **CLA's proposal, adopted under auto gate
(runner run 1798740680997)**, 2026-12-31, and is the operator's to change.
"Census" is `io-ae-001-s0-census.md`.

| what | adopted in S0 |
|---|---|
| Q0 | (a): opened. The operator's standing word opened the run |
| Q1 | (a), `[provisional]`: 5 % of throughput or p99 in each of 3 interleaved pairs, p50 no worse. Read by S2, on S1's file, against A of the same round |
| Q2 | (a). No workload was named by the operator, so (b) has no subject |
| Q3 | (a): any rank that may `SELECT` |
| Q4 | (a). It is admitted in a `READ ONLY` transaction too: it writes nothing |
| Q5 | (a) |
| Q6 | (a), until S4 reads both |
| Q7 | (a). It leaves a third of C03's reads out of reach (census §1) |
| Q8 | `DEV-GATED`: `DEV-FIXED` needs root, which this run has not. Its probe is random 8 KiB reads (census §9) |
| Q9 | (a), at the close |
| **R4 `[quiet-wrong]`, how it is kept** | a warm ends at `BtreeSeekLeaf`, which reads no slot; each key's fetches run in a `MissRefusalScope` of their own; the miss, structural and pool notes are cleared on every way out (census §3) |
| R5, how it is kept | one new entry point of the disk queue that refuses instead of reading in place, shared with IO-AF-001; on a device that cannot answer "would wait" a warm is accepted and dropped (census §4) |
| **R5, amended** | a key refused for lack of queue room is asked again at the warm's next pass, within the pass bound, and dropped only past it; R5's text drops it at once, which on `io_uring` would lose 40 of 64 cold keys (census §4.3) |
| S1's arm B | the batch's keys shared over 8 connections, a single `SELECT` kept as its own arm for H3: one `SELECT` reads its keys in turn and is no ceiling at K = 64 (census §9) |

**S2's marks**, each **CLA's proposal, adopted under auto gate (runner run
1798745082455)**, 2026-12-31, and the operator's to change:

| what | adopted in S2 |
|---|---|
| **The verdict on Q1** | **passed as marked, S3 opens.** The cell is `cores = 4`, K = 1, back to back (§7, S2). The operator has not answered it |
| CN-1 §7's own gate | not discharged: its sum on the benchmarks is small (§1.3), and it says a small one closes the concept. The build goes on in spite of it, on Q1 (a) and Q2 (a), a workload no application is known to have |
| **What S4 must show for the verb to stay** `[provisional]` | at K = 64, `cores = 4`, the same lead, in each of 3 pairs with no batch unsent: one `WARM` gives a writer's p50 at least 5 % below that of one `SELECT` of the same keys (O10), and leaves at most half its reads on a core a batch, a warm's parked reads taken out by its own counter. Else S5 closes withdrawing the verb |
| The neighbours in S4 | the point readers' p50 pair by pair, at K = 8, back to back and paced; a pair whose base stalled is void and named. Worse in any valid pair at the paced rate is the verb's cost, and the default budget goes below it |
| What S4 has room for | S1's cells at `cores = 4` only, closed pairs in alternating order and an even number of them, one pair with a commit that waits for its sync as a diagnostic. H7 is the close's A/B and is read in S5's time, H4 beside it. What still does not fit is cut and named |

**S3's marks**, each **CLA's proposal, adopted under auto gate (runner run
1798745314364)**, 2026-12-31, and the operator's to change. The contract is
`page.md` §12.1:

| what | adopted in S3 |
|---|---|
| The bounds `[provisional]` | 64 hints in flight for the instance; 128 keys a statement; 32 live warms a core; 8 passes; 1 s; a 200 us back-off; a step of 64 keys and 2 ms. S4 prices them |
| R9's budget has no configuration key | `DiskQueue::set_hint_budget` alone, `0` refusing every hint; whether an operator needs a key is asked once S4 has a price |
| R9, past the key bound | the rest is dropped and counted, as R9 says; the statement is not refused |
| R9, amended: live warms a core | R9 bounds reads and keys, and not tasks: a client that pipelines warms would fill `maintenance` and hold every page free by the units they are. Past 32 a warm is accepted and dropped, `warm_dropped_busy` |
| R5, one exception | a file system that refuses `RWF_NOWAIT` is known only by its first refusal: the one descent that meets it reads in place, once a mount |
| R10, on each backend | B-thread: a second queue, served only when no statement's read waits, and never by the last thread. B-ring: a quarter of the entries kept out of hints |
| R11, "keys resident already" | `warm_keys_no_read`: a page the operating system's cache held was copied in, and the store does not tell the warm which of the two it was |
| Booking | a warm's park is one `io.page_read` however many pages it waits for; `warm_parks` is what S4 takes out |

**S4's marks**, each **CLA's proposal, adopted under auto gate (runner run
1798748389521)**, 2026-12-31, and the operator's to change:

| what | adopted in S4 |
|---|---|
| **The verdict on the first bar** | **not met.** Of its two halves the writer's p50 holds, 0.30 to 0.34 of one `SELECT`'s; the reads left on a core do not, 0.49, 0.59 and 0.68 where each pair owes at most half (§7, S4) |
| **What follows** | what S2 marked: **S5 closes withdrawing the verb.** The bar was written before the figures, and is not moved after them |
| What the operator may say instead | (b) keep the verb as built, on its p50 alone; (c) one more stage before the close, the same bar read once more after a change to the warm. CLA's reading: (c) needs a cause first. The queue's width is not shown to be it (at a budget of 8 the warms brought in no fewer pages); that a warm copies nothing in until its whole pass is read is `[hypothesis]`. Neither was measured |
| Were it kept | a hinted page enters at usage 1 (Q6 (a)), and there is no configuration key. The budget is open: 64 is as built, but S2's mark puts the default below it once a paced pair is worse, and one is (2.54); no paced K = 8 slice ran at a lower one |
| How S4 was measured | the deciding pairs were run again under the gate, after the rig was found to have let the first mount run ungated; the gated pairs decide, though the others pass |

**S5's marks**, each **CLA's proposal, adopted under auto gate (runner run
1798750320455)**, 2026-12-31, and the operator's to change:

| what | adopted in S5 |
|---|---|
| **The verb's fate** | (a) of S4's three: withdrawn, as S2 marked. The operator has said nothing of (b) or (c) |
| The queue's hint, `TrySubmitHint` | withdrawn with it: it would have no caller. IO-AF-001 §1.4 is told where it stands |
| Q9, amended | CN-1 §8 item 2 is answered, by the agent's own `SELECT`. **Item 3 stays open**: R8 gave a page no priority, so nothing here read one |
| H7 and the close's A/B | not run: the closing engine is the opening one, file for file (§7, S5) |
| H4 | not read: it has no subject without the verb |

**S6's marks.** The first is the operator's; the rest are each **CLA's
proposal, adopted under auto gate (runner run 1798836239957)**, 2027-01-01, and
the operator's to change:

| what | in S6 |
|---|---|
| **The verb's fate** `[operator]` | **provided, optionally, whether or not it shows an effect, as long as there is no performance regression and no error** (`raft-marks-2027-01-01.md` §1). It overrules S5's withdrawal and S4's bar as its ground |
| What "optionally" is | nothing happens unless a client sends a `WARM`, and the instance has a setting, off by default |
| The setting | `warm_keys_per_second`: the keys a second all sessions' warms together may ask for, 0 to 1,000, 128 at once after an idle time. First built as a bound on reads in flight; S6's first gate refuted that as a bound on cost |
| Its default `[provisional]` | 0. A wrong ask costs the other sessions, and any user who may `SELECT` may send one |
| Its ceiling `[provisional]` | 1,000. At 2,000 C02's New-Order p50 was 1.5 % worse. It is below the rate most of S1's and S4's cells asked at, so what those gained is not to be expected whole |
| A `WARM` while it is off | checked, answered and dropped, counted `warm_dropped_off`, not refused: a refusal would fail the transaction of a client that sends one |
| S3's "no configuration key" | overtaken by the two rows above. The 64 hints in flight stay a constant |
| The gate's method | `DEV-TMPFS`, C01 and C02 cut to 10 s measured, against `fd624122f`, by the rule in `bench/v3.7.11/archive/io-ae-001-s6/rule.md` |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census, no run: §1.3 by a kept script, with reads split by statement shape (`sys.statement_stats`); which pages the archive driver's pre-reads leave for its `CALL`; what a `SELECT`'s descent holds at its park (R6); each backend's order of service and what a refusing submit needs (R5, R10); whether a frame has room for R11's mark; the routing token and `RequiredRole`; DT's Census B and C re-read; the cells and scripts of S1 | `io-ae-001-s0-census.md`, the scripts |
| S1 | The ceiling, **no build**: a writer by tuple key over a relation several times the pool, the device answering; arm A nothing sent ahead, arm B a second connection's `SELECT` of the same keys sent ahead at a gap of 0, 1, 10 and 100 device reads, arm C the same with half the keys wrong. `cores = 1` and 4; key sets of 1, 8 and 64. H1, H2, and H3's `SELECT` half | `bench/<version>/results-io-ae-001-s1-<describe>.md` |
| S2 | The verdict against Q1, put to the operator: build, or close narrow at the measurement | this file §7; CN-1 §7 |
| S3 | The build: the verb, its task, the refusing submit, R8's heat, R9's budget, R11's counters. Simulator schedules for H5 and H6 before the server's | code, `tests/`, `docs/spec/page.md` §12 |
| S4 | `WARM` against arm B and arm A in S1's cells; the budget priced; Q6's two heats; H4 and H7 at C01 and C02 (moved to S5's A/B by S2, §4a) | `...-s4-...` |
| S5 | The close: `page.md` §12, `eviction.md`, `protocol.md` §10, `sys-views.md`, `manual/sql/`, `kds.conf.sample`, CN-1 §5 and §8, `known-gaps.md` | the closing commit |
| S6 | **Added 2027-01-01 on the operator's word**: the verb brought back as an option over that day's `dev`, H7 and H4 read at C01 and C02, the suite, the simulator's corpus and a review; the manual says what was measured; then the close again | code, tests, specs, manual, `...-s6-...` |

Tag groups, fixed here: S0 to S2 (documents and results, no tag owed), S3
to S5.

## 6. What IO-AE-001 does not do

- **No template declaration.** A `CALL` that warms its parameter-keyed rows
  at its head, beside TXN-AB-001's claim, is the follow-up (`IO-AE-002`,
  not written). It reuses S3's task and adds no round trip.
- No secondary index, no heap relation, no range, no walk.
- No pin and no residency priority (CN-1 §5's "the pin must be a
  priority"): R8 gives a page what a miss gives it and no more.
- No `EXPLAIN` of a `WARM` (CN-1 R6-2), no agent role, no rate limit by
  role: the instance has no identity finer than a rank.
- It does not make a write's miss park. That is DT's unbuilt half and stays
  KG-089's; a warm removes the miss where its key was known, and nowhere
  else.
- It does not open the data file direct. Under IO-AB-001 the second pass's
  copy from the operating system's cache has nothing to copy; R12 keeps the
  statement's meaning, and that order states where a warm's read lands.
- It claims nothing at C01 to C04.

## 7. Stage log (CLA, appended as stages land)

### S0 - the census, 2026-12-31

On `wf-io-ae-001` from `918abd095`: `io-ae-001-s0-census.md`,
`tools/io_ae_s0_archive.py`, `tools/io_ae_s1_ceiling.py`. No engine code changed.

- [verified] §1.3, derived again by a kept script, row for row. 60 % of C03's
  page reads are made inside a `CALL`; 26 % are the rows of an index.
- [verified] The driver's pre-reads leave a `CALL` its customer row and none of
  its stock rows. The subject is IO-AE-002's.
- [refuted] H6 of the queue as it stands, by reading: `SubmitWarm` reads on the
  asker's core where the ring is full, where the kernel refuses a submission and
  where no thread runs; a hint can take the slot a statement needs. S3 adds an
  entry point that refuses.
- [verified] R11's mark has room: one byte of the frame's padding.
- [hypothesis] R11's test on every hit costs nothing that C01 or C02 shows (H7).
- [error] §1.1's "three call sites" of `SubmitWarm` are four since PLAN-AE-002.
- [experiment] S1's rig was run small to set its rates; its figures decide
  nothing (census §9).
- [error] The review found the 4-core cells' sessions moved off their cores, and
  a warm's relation lookup able to read the catalog on the reactor: the rig is
  corrected and smoked again, the lookup is a rule for S3 (census §3).

Review: `critics-developer`, 15 findings, all applied to the census and the rig,
none rejected; its open calls are answered in §4a and census §9. Suite: **not
executed in S0**; it stands from `9243e9461` (6,778 passed, 2 skipped, 0 failed,
`ctest -LE bs-nightly`, TXN-AC-001-S4's run), since when only documents and four
Python scripts no build or test reads have changed. Overhead not measured; measured at the
milestone's close.

### S1 - the ceiling, 2026-12-31

On `wf-io-ae-001` from `1b118220b`:
`bench/v3.7.11/results-io-ae-001-s1-v3.7.11-81-g1b118220b.md`, `DEV-GATED`,
`relaxed`, a premise with no build. No engine code changed.

- [measured] H1 holds in throughput for a set: keys asked ahead by `SELECT` gave the
  closed writer of K = 8 at least 1.45 times its base's batches at 4 cores (1.45,
  1.54, 3.17, 13.39) and 1.27 at 1 core (1.27, 1.35, 4.36). The largest are bases
  that stalled.
- [measured] For one key at 4 cores the ratios, 2.34, 34.18 and 2.42, carry stalls of
  the base that are not reads; the slowest asked slice over the fastest base is 1.10.
  At 1 core one key gains nothing: 0.83, 1.15 and 0.93.
- [measured] The open writer's p50 at 4 cores falls from 829 to 347 us (K = 8) and from
  5,216 to 1,294 (K = 64) with 100 device reads of lead; at 1 core as much.
- [measured] p99 decides nothing: stalls fall on every arm, and an arm with half
  its keys wrong passes the 5 % too.
- [verified] H2 for one key; a set gains at gap 0 already, except 64 keys at 1 core.
  H3's `SELECT` half at K = 64: one `SELECT` leaves 7,153 reads on a core where the
  base has 7,240.
- [measured] At K = 8 the point readers beside the writer pay in their p50 where the
  base did not stall (2.0 to 6.1 ms against 0.7 at 4 cores): S2 weighs it against
  Q1's "p50 no worse", which the rule passes against the worst base only.
- [error] Two runs ended early on the rig's limits, not the engine's: the scope's
  memory at 128 MiB of slack, then a 5 s client timeout on a `SYNC`. Cut: the closed
  pair at 4 cores, K = 64, and the 1-core cells' waits.

Review: `critics-developer`, 17 findings, all applied, none rejected: it took the
headline from one key's 2.34 to the set's 1.45, voided two p99 passes the rule's item 3
forbids, and corrected the driver's defaults. The corrected text was not reviewed
again. Suite: **not executed in S1**; it stands from `9243e9461` (6,778 passed, 2
skipped, 0 failed), since when no build input has changed. Overhead not measured;
measured at the milestone's close.

### S2 - the verdict, 2026-12-31

On `wf-io-ae-001` from `e02d5f15d`, read from S1's committed file and `rule.md`; no
run, no engine code.

**Q1 (a) is passed as marked: S3 is built.** Adopted under auto gate; the operator has
not answered. The bar is 5 % of throughput or p99 in each of 3 interleaved pairs, p50 no
worse. Back to back:

| cell | throughput, three pairs | slowest asked over fastest base, every run | writer's p50 | point readers' p50, asked against base | reading |
|---|---|---|---|---|---|
| **4 cores, K = 1** | 2.34, 34.18, 2.42 | 5,415 over 4,940 batches a second, **1.10** | lower in each | lower in each: 266 / 311 / 220 us against 292 / 3.4 s / 247 | **passes, pair by pair** |
| 4 cores, K = 8 | 13.39, 1.45, 3.17 | 1,388 over 955, 1.45 | lower in each | higher in both pairs whose base did not stall: 5,307 us against 654, and run 2's 1,962 against 688 | passes `rule.md`, which reads the worst base; not pair by pair |
| 1 core, K = 8 | 1.35, 1.27, 4.36 | 1,182 over 933, 1.27 | lower in each | higher in two: 28,160 and 7,754 us against 832 and 764 | the same |
| 1 core, K = 1 | 0.83, 1.15, 0.93 | 4,510 over 7,237, 0.62 | lower in each | higher in two, equal in one | fails |
| 1 core, K = 64 | 1.16, 0.58, 1.68 | 81 over 139, 0.58 | lower in each | higher in two | fails; at 4 cores the pair was cut |

- [verified] **The passing cell is thin.** Its bases were slowed by more than their
  reads, so 1.10 is the figure to quote, and it sets run 3's slice against run 2's base.
  Round 2's point p50 is read against a stalled base; its 311 us is above every base
  that did not stall (247 to 292).
- [verified] **It is not evidence for the verb.** At K = 1 a `SELECT` is the ask, and a
  `WARM` adds its early reply only. The verb's reason is H3's, a count of reads at
  K = 64: one `SELECT` leaves 7,153 on a core of the base's 7,240, eight connections
  2,337. No throughput gain was shown there. `[design]` The verb is to give one
  connection what the eight have, reading no row and never stopping the core. S4's
  first bar (§4a) is where that is shown or the verb goes.
- [hypothesis] Whether the neighbours pay for the faster writer or for the ask is not
  separated. At 255 batches a second (4 cores, K = 8) B1's point p50 is 196 to 278 us
  against 248 to 430 in run 3, but 335 against 267 in run 1 and 830 ms against 225 us in
  run 2, and one `SELECT` asking read 37 and 11 ms in two rounds of run 3's three.
- **Limits.** Eight askers at K = 64 read eight keys each in turn, below what a `WARM`
  could reach. The device was gated once a mount, not once a slice. The closed arms at
  K = 8 and 64 drive it into write-back. p99 cannot be read, no figure has a commit that
  waits for its sync, and C01 to C04 are bounded at 1.5 % (§1.3).

Review: `critics-developer`, 13 findings, all applied, none rejected. It kept the
verdict and narrowed its claim: "on the strictest reading too" was false, contrary
slices had been left out of the neighbours' reading, and S4's first bar would have kept
almost any verb. The corrected text was not reviewed again. Suite: **not executed in
S2**; it stands from `9243e9461` (6,778 passed, 2 skipped, 0 failed), since when no
build input has changed. Overhead not measured; measured at the milestone's close.

### S3 - the build, 2026-12-31

On `wf-io-ae-001` over `4af754bc3`: `WARM`, its task, the disk queue's hint, the hint's
heat and mark, the budget, `sys.meta`'s `warm` section and `page.md` §12.1. No
persisted format, reserved word, fingerprint version or configuration key moved.

- [implemented] `WARM <relation> WHERE <tuple keys>` (R1 to R4), a `maintenance` task that
  submits every key's first missing page before it waits (R7) and holds nothing at a park
  (R6).
- [implemented] `DiskQueue::TrySubmitHint` on both backends (R5, R10): refused, never read
  in place, and behind every statement's read. IO-AF-001 can use it.
- [verified] H5 in the simulator: the pairing of every committed seed, one instance with
  warms and one without, answers alike; crashes, faults, heaps, a dropped relation and an
  unlinked leaf under a parked warm lose and invent nothing. Sampled pairs brought in 207
  to 318 pages, 100 to 175 of them used.
- [verified] H6 in the simulator: no turn of a reactor with warms on it read a page in
  place, with the queue full and with it empty. On a real reactor it is S4's to read.
- [error] A back-off's park stood outside every wait scope, which aborts a Debug reactor;
  it books `idle.background`.
- [error] The "can this device refuse a read" question was asked once a step, so the first
  refused `RWF_NOWAIT` let up to 64 keys be read in place; it is asked at each key.
- [error] The simulator's first check of a warm's reply was too narrow: relations keyed by
  other columns and injected faults are answered with a refusal, not `WARM`.
- [hypothesis] H7: one branch on a byte of the frame at each hit costs nothing C01 or C02
  shows. S5's A/B reads it.

**Not covered**: a warm through the whole engine on `disk_queue = ring` (only the queue's
own cell ran on a ring), a file system that refuses `RWF_NOWAIT`, sanitizer builds,
`ckdbs-sim-mc`.

Review: `critics-developer`, 10 findings. Four were fixed by it (the two engine errors
above, two unsound assertions of the rig cell, small corrections). Applied after it: the
bound on live warms, an always-empty field cut, the simulator's read count that could
wrap, and two stale texts. Rejected: folding `RefuseWarmSubquery` into a shape check
made before the bind, since an unknown column would then need a second copy of the
binder's refusal; and a stronger free check in `AWarmUnderACrash...`, which
`AParkedWarmHoldsTheFreeOfALeafUnlinkedUnderIt` makes. What was applied after the review was
not reviewed again. Suite: green on this tree, Debug, `ctest -LE
bs-nightly -j4`: 6,803 passed, 2 skipped, 2 disabled, 0 failed. `ckdbs-sim --warm` over seeds 1
to 16 in six modes: 96 runs, none failed. Overhead not measured; measured at the
milestone's close.

### S4 - the price, 2026-12-31

On `wf-io-ae-001` at `55edb2139`:
`bench/v3.7.11/results-io-ae-001-s4-v3.7.11-84-g55edb2139.md`, `DEV-GATED`, 4 cores. No
engine code changed; the probe build that varied the budget and the heat is a patch in
the archive.

- [refuted] **The first bar** (§4a, S2): one `WARM` of 64 keys gives the writer 0.30, 0.34
  and 0.34 of one `SELECT`'s p50, and leaves 0.49, 0.59 and 0.68 of its reads on a core, not
  at most half in each. S5 withdraws the verb. Counting the writer's own reads alone, 0.26,
  0.42 and 0.52, one pair still fails.
- [measured] With twice the lead both halves hold in six pairs of six; with 100 reads of
  lead one `SELECT` does as well for the writer, and leaves about 49 reads a batch on its
  core where the `WARM` arm has 7 to 10 in five rounds of six.
- [verified] H6 on a real reactor, both backends, with hints refused and without: no blocking read
  under 350 warms, 37 under the control.
- [measured] The paced neighbours at K = 8 are worse in one of two valid gated pairs (2.54)
  and in none of six ungated; no lower budget ran paced. At K = 1, ungated, in four of five.
- [measured] No throughput gain is shown: at K = 1 and 8, and with a commit that waits for
  its sync, at least one round of the four falls under its base.
- [measured] Budget: 32 holds the p50 of 64, and 16 does over its valid rounds; the reads a
  smaller one adds are the warms' own copies. Heat: entering at 0 gains nothing.
- [measured] The hint threads' width is not shown to bound a warm: at a budget of 8 the queue took 1,305
  reads and the warms brought in 6,398 pages, against 6,306 and 5,449 at 64 (round 1).
- [measured] A refused `RWF_NOWAIT` read starts the device's read by itself, on this kernel
  and xfs: 64 cold pages refused, all served 0.5 to 1.1 ms later with nothing else asking.
- [hypothesis] What costs the lead is the reply and the warm's wait for its whole pass.
- [error] The rig's gate took its first probe as the rested one, so the main mount ran on a
  drive at half its rate. The rig takes the rested rate now, and the pairs were run again.

**Cut**: gated runs of the closed neighbours, of K = 1 and of a lead of 100; any figure on
`disk_queue = ring`. H4 and H7 are S5's.

Review: `critics-developer`, 5 findings and one note, all applied. The verdict stood when
recomputed from the raw slices; the cause first given for it, the queue's width, did not, and
the budget's reading, contrary slices and S1's slice order in the rig were corrected. The
corrected text was not reviewed again. Suite: **not executed in S4**; it stands from S3's
tree at `55edb2139` (6,803 passed, 2 skipped, 2 disabled, 0 failed), since when no build
input has changed. Overhead not measured; measured at the milestone's close. The stage used
about 24 of its 25 minutes of measurement.

### S5 - the close: the verb withdrawn, 2026-12-31

On `wf-io-ae-001` over `9dea37dd0`. S3's change to the engine, the simulator, the tests
and the two specs is reversed whole.

- [discarded] `WARM`, its task and counters, the disk queue's hint on each backend, the
  hint's heat and frame mark, and the simulator's `--warm`. The code, its 25 cells and
  `page.md` §12.1 are at `55edb2139`; `git show 55edb2139` is the whole of it.
- [verified] Against the opening commit `918abd095` the whole tree is equal but for
  documents, `bench/` and two Python tools nothing builds. No A/B was run: it would have
  read one source against itself.
- [error] S3 had also corrected `miss_refusal.hpp`'s head comment, which says "two callers"
  where `page.md` §12 lists four; the reversal brings the old text back. It is left for the
  next change to the engine, so that this tree stays the opening one.
- **No tag is made** for the group S3 to S5: no engine code is left for one to claim, the
  runner's gate holds the tag command, and KEY-AB-001's `v3.8.0` is due first (TXN-AC-001 §7).
- What stays known without the verb: KG-093 (a refused read starts the device's read; keys
  shared over connections against one key set) and KG-089 (what a read sent ahead gives a
  writer).

**How each hypothesis closed.**

- H1 holds for the writer's p50, in S1 and again in S4. For throughput it holds in S1's
  pairs for a set of keys, and did not repeat in every round of S4's ungated main mount, 4
  cores, `SELECT` asked over nothing asked (`main-slices.jsonl`, TB over TA): 1.22, 1.03, 1.17
  and 0.88 at K = 1, the cell that passed Q1; 32.15, 0.60, 3.36 and 1.27 at K = 8.
- H2 holds for one key; a set gains with no lead too, but for 64 keys at 1 core (S1).
- H3 holds in part: one `SELECT` stops its core at nearly every page. At 0.46 ms of lead the
  `WARM` left half to two thirds of those reads, at twice that, ungated, 0.14 to 0.38, and at
  100 reads of lead one `SELECT` served the writer as well (S4).
- H5 held in the simulator (S3), H6 on real reactors (S4).
- H4 and H7 were not read. A return of the verb under S4's (b) or (c) owes both.

Review: `critics-developer`, 6 findings and 3 trims. It found the withdrawal whole and the
missing A/B sound, and had H1 and H3 closed with their contrary readings, which S4 had not
stated. Applied, but for two trims rejected: KG-093's `SELECT` figures stay a bullet of their
own, and "no A/B" stays in both the marks and this log, one the decision and one its ground.
The corrected text was not reviewed again. Suite: green on this tree, Debug, `ctest -LE
bs-nightly -j4`: 6,778 passed, 2 skipped, 2 disabled, 0 failed. Overhead: **not executed**, no
subject. No measurement was made in S5; the milestone used about 47 of its 80 minutes.

### S6 - the verb back, as an option, and the close, 2027-01-01

On `wf-io-ae-001` over `fd624122f`. The gate's file is `bench/v3.7.11/results-io-ae-001-s6-v3.7.11-161-gecd736149.md`.

- [implemented] `WARM` from `55edb2139` over a `dev` that had since gained a read-ahead of its own: one `TrySubmitHint`, one owner, the contract at `page.md` §12.3. Off by default.
- [error] On the merge the simulator's reclaim moved the unit counter past a parked warm's stamp, so a value could have been given back while a warm was live. Fixed in `sim/instance.cpp` (`PublishUnits`).
  The crash cell of the simulator had also gone vacuous, `dev`'s workload having changed; seed 59 was added.
- [verified] **H7.** Nobody sending one: 0 of 18 figures red in gate 1 and 0 of 18 in gate 2. Not read on the landed commit, which changes the ceiling, a config check and an unused accessor.
- [refuted] **H4, as first built.** With 64 reads in flight as the only bound, 64 wrong keys every 2 ms cost C01 21.7 % and C02 14.0 % of throughput. A bound on how many at once is none on how many a second.
- [improved] The setting is a rate. At 2,000 keys a second the same asks left no figure red; 8 wrong keys 255 times a second left C02's New-Order p50 1.5 % worse, red in two gates. At 1,000 they leave 0 of 9 red.
- [verified] **H4 at 1,000 keys a second, C02.** Three readings of the 64-key asks: one figure red in the first, two others in the second, none repeated, and none of nine in the third, of five rounds (throughput +0.07 %).
  New-Order's p50 was 0.2 to 1.3 % worse in each, inside the spread and so not red by the rule, but +1.04 % with p 0.007 over the three together: a real cost of about 1 % where the option is on, at its widest and misused. C01 was not read at 1,000: it had no red at 2,000.
- [error] The review found that a config value past 32 bits was cut to its low bits, for every key read into a narrower type (4294967297 passed as 1). It is refused now.
- [measured] The stage used about 39 of its 25 minutes, the milestone about 86 of its 80, by estimate: each gate after the first was owed by a red one.

**Hypotheses closed here**: H7 holds. H4 was refuted for a bound on reads in flight and holds for a rate of 1,000 keys a second at C02, by the gate's rule; it was not read at C01 at that rate.

**What is left**: `IO-AE-002` (a template's `CALL` warming its keys) is not written. What the verb gains under its setting was not measured. CN-1 §8 item 3 stays open.

Review: `critics-developer`, three passes. The first, of `50cdcb98d`: nine findings, no wrong answer, crash or leak; all applied. The second, of the rate (`37a629e7c`): the bucket correct; the config value above, two gaps in the
rate's tests and three stale texts fixed, an unused accessor removed; **rejected**, making the hint budget a plain word, since a cell sets it on a running queue. The third, of `ecd736149` and these documents: no defect in the code; it re-derived every table and
found gate 3's closing unsound, its second reading's rule having been narrowed. Applied: the third reading, and the narrower wording. The text after that reading was not reviewed again.
Suite: on `ecd736149`, Debug, `ctest -LE bs-nightly -j4`: **6,950 passed, 2 skipped, 2 disabled, 0 failed**, 602 s; documents and `bench/` alone after it. Simulator on the same commit: `scripts/sim.sh 2` passed, and 160 runs with `--warm` over 20 seeds and 8 modes, 0 failed.
Overhead: gates 1 and 2's arm `B`, the opening commit against the option as it comes, none of 18 figures red. No superblock move; no tag is made, the runner's gate holding the command.
