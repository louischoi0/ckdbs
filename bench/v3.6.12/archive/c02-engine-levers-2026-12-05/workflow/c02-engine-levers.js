export const meta = {
  name: 'c02-engine-levers',
  description: 'Engine-only levers to raise C02 NOPM by 40 % with no score penalty: six areas investigated, each adversarially verified, then composed',
  phases: [
    { title: 'Investigate', detail: 'one deep reader per engine area, v3.6.12 source and the three reps raw data' },
    { title: 'Verify', detail: 'one skeptic per area: citations, arithmetic, prior refutations, correctness risk' },
    { title: 'Compose', detail: 'combine surviving levers in one closed-loop model, overlaps removed' },
  ],
}

const WT = '/home/ukjin/workspaces/ckdbs/.claude/worktrees/c02-engine-research'
const RUN = '/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015'
const ARCH = '/home/ukjin/workspaces/db-perf-archive'

const COMMON = `
## Task frame (read fully)

Goal of the whole research: find ENGINE-SIDE changes (engine code, engine design, or engine settings in kds.conf) that raise NOPM of the perf archive's cell C02 by 40 % or more over today's, WITHOUT a score penalty. Driver / harness / workload changes are OUT OF SCOPE (do not propose reordering the driver's statements, changing the driver's templates, worker counts, or the scenario). A kds.conf setting counts as engine-side.

This is READ-ONLY research. Hard limits:
- Do NOT build, do NOT start any server, do NOT run benchmarks, tests or ctest, do NOT kill any process, do NOT modify, create or delete any file inside any repository or run directory, do NOT run git commands that change state. Small notes may go only under /tmp/claude-1000/s/400469866438/scratchpad/.
- The file ${RUN}/rep*/engine.log is about 1 GB: never cat or Read it whole.
- collect.json is 8 MB: parse it with python3, never print it whole.
- Do not delegate to further subagents.

## Where things are
- Engine source and docs at tag v3.6.12 (commit 90716c791), a detached read-only worktree: ${WT}
  (src/, include/, docs/spec/, docs/rules/, docs/inflight/known-gaps.md, instructions/v3.6.0/, bench/, kds.conf.sample). Cite as path:line relative to that root.
- Raw data of the measured case DBC-C02-ICR-KDS-0015 (v3.6.12 binary, 3 reps, 120 s ramp + 600 s window): ${RUN}/rep1, rep2, rep3, each with driver.json, collect.json, settings.json, host_load.json, checks.json; ${RUN}/case.json is the assembled case.
- The perf archive (harness, scoring, other cases incl. PostgreSQL PGS-0004 and v3.6.10 KDS-0013): ${ARCH} (registry/score.json, lib/score.mjs, scenarios/C02.json, configs/KDS-0015.json, cases/DBC-C02-ICR-*/r*/case.json, harness/oltpc/src/*.rs to see exactly which statements the engine receives).

## collect.json structure (verified)
- top: engine_start, engine_end (snapshots at the window's two ends; take end minus start), os_start, os_end.
- wait_stats rows: [core, event, class, count, time_us, extra]; the row with core = null (None) is the rollup of cores 0-7: use EITHER the per-core rows OR the rollup, never both.
- meta rows: [section, field, value]. Many counters in sections 'wal', 'txn', 'commit_wait' are ONE core's (the answering core's) view, about 1/8 of the instance (e.g. txn.commits 238,071 against 1.89 M commits); 'contention_*' and 'pool_*' are instance sums; 'load' has per-core c<n>_ fields. Check which before you scale.
- statement_stats rows: [shape_text, calls, refused, total_us, max_us, rows_examined, pages, page_reads, cpu_us].
- relation_stats rows: [oid, name, deletes, purged, lock_waits, lock_wait_us, lock_deadlocks, est_delete_marked, leaves, leaf_divisions].
- commit_wait_spans rows, lock_waits (a ring of the last 32,768 waits: [seq, core, waited_us, unit, mode, outcome, rel_oid]), checkpoints, access_stats.

## The cell
C02: OLTP-C (TPC-C shaped), 1 warehouse, 16 terminals closed-loop with no think time, 4 deferred-Delivery workers, mix NewOrder 45 / Payment 43 / OrderStatus 4 / Delivery 4 / StockLevel 4. KDS config: cores = 8 (reactors pinned to P-cores 0-7), durability = group, buffer_pool_frames = 131072, checkpoint_interval_ms = 5000, disk_queue = ring, driver mode 'templates mixed' (NewOrder and Payment are one CALL of a registered template each; Delivery, OrderStatus, StockLevel are client statements in BEGIN/COMMIT). One NVMe holds data file and log.

## Score and penalties (registry/score.json, lib/score.mjs)
score = median TPS over 3 reps x product of factors (1 - cost x amount): failed per 10k commits 0.02; deadlock per 10k 0.01; other aborts (serialization, lock timeout, error) per 10k 0.002; CV of NOPM across reps above 5 %, per point 0.01; rt90 limit exceeded, per transaction type 0.10 (Delivery's limit is 80 s, the others 5 s, StockLevel 20 s). A broken consistency condition invalidates the case.

## What was already measured on these three reps (CLA's reading; re-derive anything you rely on)
- NOPM 85,757 / 86,714 / 84,435 (rep1, rep2, rep3): CV about 1.1 to 1.3 %, no CV penalty. Commit wait a writing commit 2.88 / 2.75 / 3.02 ms; device mean write time 3.27 / 3.09 / 3.42 ms; lock wait 3,739 / 3,861 / 3,633 s; Delivery p90 86.4 / 87.9 / 75.8 s against the 80 s limit (two reps fail rt90, one passes by 4 s); serialization aborts 40 / 64 / 63. A FOURTH rep exists as ${RUN}/rep3.set-aside-oracle-io: it is the first rep 3, set aside by the operator because another container (an Oracle instance) did unguarded I/O on the same device during it; it read 73,165 NOPM with commit wait 4.07 ms, device write time 3.80 ms, lock wait 2,849 s and Delivery p90 37.9 s. It is NOT one of the case's reps; use it only as a natural experiment of a slower device under the same binary (what a longer sync does to commit wait, lock wait, Delivery and NOPM).
- Rep 1, per terminal transaction (cycle 16 x 600 s / 1,827,702 = 5.25 ms): commit wait 2.64 ms (commit.wal_flush 5,110 s over 1.775 M waits = 2.88 ms a writing commit; spans w3_sync_wait 1.70 ms + w4_sync 0.93 ms + w5_resume 0.12 ms); lock wait 1.43 ms (oc_warehouse 3,727,290 waits and 2,056 s = 4.56 waits and 2.51 ms a Payment; oc_district 527,240 waits, 538 s; oc_new_order 140,344 waits, 1,130 s, the Delivery workers'); latch waits 0.37 ms (contention_frame_table 341 M contended acquisitions, 402 s; contention_window 2.68 M waits, 291 s = 109 us a wait); the rest about 0.8 ms (CPU, run queue, client, network).
- Server CPU 1,623 s over the 600 s window = 2.70 of 8 cores (user 1,165 s, system 458 s); 129 M voluntary context switches. The server is not CPU-bound.
- Log 20.0 GB in the window = 10.6 KB a transaction, about 39 % of it page images (pool_fetch_image_bytes 7.83 GB), 298 segment rolls of 64 MiB; checkpoint wrote 2.34 M pages; device 111 MB/s written, mean write time 3.27 ms. About 1.4 commits a releasing sync.
- CALL (both templates fold into one shape): 1,597,418 calls, 4.90 ms mean, 667 us CPU each. Delivery: 38.4 ms each; DELETE FROM oc_new_order 1.51 ms a call, almost all lock wait; the oldest-order read 0.55 ms a call over 282 pages a call.
- PostgreSQL 17 on the same host and cores (PGS-0004): 96,681 NOPM, NewOrder p50 1.06 ms, Payment p50 4.8 ms, Delivery p90 7 ms.
- Target: cycle 5.25 ms -> 3.75 ms or less (cut 1.50 ms) while Delivery keeps up (about 178 deliveries a second would be queued at +40 %; 104 a second are completed today).

## Prior work you must read before proposing (so nothing already refuted is proposed as new)
instructions/v3.6.0/txn-aa-001-s0-census.md (F1..F5), workorder-txn-aa-001-*.md, txn-aa-002-s1-switches.md, txn-aa-002-s2-decision.md, txn-aa-002-s4-close.md, workorder-gc-*.md, workorder-ge-*.md, ge-s0-census.md, workorder-gf-*.md, gf-s2-proof.md, workorder-fs-hot-row-hold.md, workorder-fz-run-queue-wait.md, workorder-wal-aa-001-*.md, workorder-wal-ab-00*.md, workorder-wal-ac-001-*.md, workorder-wal-ad-001-*.md, workorder-wal-ae-001-*.md, workorder-key-aa-001-*.md, workorder-io-a*.md, docs/inflight/known-gaps.md (KG-040, KG-120, KG-133, KG-498..KG-511, KG-520..KG-524), the matching bench/ results files. Read the ones your area needs; skim the rest.

## Tags
Tag every statement: [source-read] with path:line, [measured] with the file and how it was computed, [derived] arithmetic over quoted figures, [design] your proposal, [assumed] unverified. [quiet-wrong] marks a change where a wrong choice yields a wrong answer with no error. Write in English.
`

const LEVER = {
  type: 'object',
  properties: {
    id: { type: 'string', description: 'short stable id, e.g. COMMIT-1' },
    title: { type: 'string' },
    kind: { type: 'string', enum: ['setting', 'code-local', 'code-structural', 'format-event', 'spec-decision'] },
    mechanism: { type: 'string', description: 'what the engine does today, with path:line, and what would change' },
    evidence: { type: 'array', items: { type: 'object', properties: { claim: { type: 'string' }, source: { type: 'string' }, tag: { type: 'string' } }, required: ['claim', 'source', 'tag'] } },
    cycle_cut_ms_low: { type: 'number', description: 'estimated cut of the 5.25 ms terminal cycle, pessimistic' },
    cycle_cut_ms_high: { type: 'number', description: 'optimistic' },
    estimate_basis: { type: 'string', description: 'the arithmetic, step by step' },
    other_effect: { type: 'string', description: 'effect outside the cycle: Delivery capacity, rep-to-rep variance, aborts, CPU' },
    correctness_risk: { type: 'string', description: 'invariants, spec rules, recovery, [quiet-wrong] if any' },
    penalty_risk: { type: 'string', description: 'could it raise aborts, deadlocks, failed, rt90, CV' },
    needs_decision: { type: 'string', description: 'which operator decision or spec rule it touches, or none' },
    prior_work: { type: 'string', description: 'orders, known gaps or results that own, tried or refuted it' },
    verify_by: { type: 'string', description: 'the measurement or test that would confirm it' },
    confidence: { type: 'string', enum: ['high', 'medium', 'low'] },
  },
  required: ['id', 'title', 'kind', 'mechanism', 'evidence', 'cycle_cut_ms_low', 'cycle_cut_ms_high', 'estimate_basis', 'correctness_risk', 'penalty_risk', 'prior_work', 'verify_by', 'confidence'],
}

const FINDINGS = {
  type: 'object',
  properties: {
    area: { type: 'string' },
    summary: { type: 'string', description: 'what the area costs today and why, 5-10 sentences with figures' },
    corrections_to_given_figures: { type: 'array', items: { type: 'string' }, description: 'any figure in the task frame you found wrong, with the right one and how computed' },
    levers: { type: 'array', items: LEVER },
    rejected: { type: 'array', items: { type: 'object', properties: { idea: { type: 'string' }, why: { type: 'string' } }, required: ['idea', 'why'] }, description: 'ideas considered and dropped, incl. those prior work refuted' },
    unverified: { type: 'array', items: { type: 'string' } },
  },
  required: ['area', 'summary', 'levers', 'rejected', 'unverified'],
}

const VERDICTS = {
  type: 'object',
  properties: {
    area: { type: 'string' },
    verdicts: { type: 'array', items: { type: 'object', properties: {
      id: { type: 'string' },
      verdict: { type: 'string', enum: ['confirmed', 'weakened', 'refuted'] },
      cycle_cut_ms_low: { type: 'number' },
      cycle_cut_ms_high: { type: 'number' },
      citation_errors: { type: 'array', items: { type: 'string' } },
      arithmetic_errors: { type: 'array', items: { type: 'string' } },
      reasons: { type: 'string', description: 'why this verdict; what the investigator missed; overlaps with other levers' },
      correctness_or_penalty_risk_missed: { type: 'string' },
    }, required: ['id', 'verdict', 'cycle_cut_ms_low', 'cycle_cut_ms_high', 'reasons'] } },
    figure_corrections: { type: 'array', items: { type: 'string' } },
    missed_levers: { type: 'array', items: { type: 'string' }, description: 'engine-side levers in this area the investigator did not raise, one line each with the evidence' },
  },
  required: ['area', 'verdicts', 'figure_corrections', 'missed_levers'],
}

const AREAS = [
  { key: 'commit-path', prompt: `
## Your area: the commit path (50 % of the cycle)
Explain, from the source, exactly what a 'group' commit waits for between its commit record's append and its reply: the WAL stream's protocol (include/kds/wal/stream.hpp, src/wal/*, the writer / SyncDevice, FinishCommitBody in src/txn/manager.cpp, the w1..w5 spans, wal_drain_interval_us in kds.conf.sample, docs/spec/wal.md section 6). Answer with evidence:
1. Why does a commit wait 1.70 ms for a sync in flight and then 0.93 ms for its own, when 16 terminals produce about 3,150 commits a second? Why are there only about 1.4 commits a releasing sync (wal_group_commits / wal_group_batches, cwf_releasing_syncs) - what in the code ends a batch early, and what would let a commit ride the next sync whole instead of two?
2. Why is one log sync 0.93 ms in this cell when the host's lone-syncer probe reads 74 us a sync? What does the fdatasync cover (segment files, metadata, the data file sharing the device, XFS log), which writes are in the device cache when it runs, and what do KG-498, KG-506, KG-507, KG-508, KG-511 and GE's results say about each cause? Use the sync-length distributions if collect.json or the bench files have them.
3. The set-aside rep (rep3.set-aside-oracle-io, a foreign writer on the device) read a commit wait of 4.07 ms and 73,165 NOPM against 2.75 to 3.02 ms and 84,435 to 86,714 in the three kept reps. Compare the four reps' commit spans, roll counters, checkpoint rows and os disk counters: what is the elasticity of the commit wait and of NOPM to the device's write time, and what does it say a shorter sync would buy?
4. How does PostgreSQL finish a NewOrder in 1.06 ms p50 including its WAL flush on the same device (reason from PGS-0004's case.json and settings), and what is structurally different?
Then propose engine-side levers for the commit wait, each with a mechanism and an estimate (e.g. a commit joining the next sync without waiting two, a bounded gather before a sync, the sync on a write that is durable at return, what the sync covers, a second sync in flight, the reply path after durability). State for each what GC, GE, GF, WAL-AA-001 already decided, measured or refuted, and whether durability at 'group' (a replied commit survives a crash) is kept - a lever that weakens it is out.` },
  { key: 'device-write-load', prompt: `
## Your area: what the engine writes to the device (log volume, page images, checkpoints, segment bodies)
The device takes 111 MB/s and its mean write time is 3.27 ms; the log's sync shares that device. Account for every byte written in the window, from the source and the counters: (a) the log by record class (row and undo records, page images and packed images, split records, commit records, padding) - note the per-core counter caveat; (b) which pages get an image and why (the re-arm after a checkpoint: src/storage/*, pool_fetch_images, WAL-AD-001's census and results in bench/v3.6.9/), and how the image volume scales with checkpoint_interval_ms in THIS cell (C02 at 8 cores, images about 39 % of the log) rather than scenario 5 where WAL-AD-001 kept 5,000 ms; (c) what a checkpoint run writes (2.34 M pages in 600 s) and syncs (contention_data_syncs), and how often the same hot page is rewritten; (d) the next segment's body (64 MiB zero-filled and synced per roll, 298 rolls: KG-506, WAL-AB-001..004, GF) and whether v3.6.12 still zero-fills; (e) leaf splits (packed split records, BTREE-AA-001/002, KG-518/519) for the ascending-key relations; (f) the undo and row record sizes (WAL-AC-001, WAL-AE-001, GA).
Then propose engine-side levers (settings first: checkpoint_interval_ms and any other knob in kds.conf.sample that moves written bytes; then code), each with the bytes it takes off the device a transaction and - separately and honestly - how that maps to the commit's sync time and the 5.25 ms cycle (state the mapping's evidence: GE's tmpfs cells, KG-507/508, the comparison of write MB/s and device write time against commit wait across the three reps and the set-aside rep). Include the price: recovery replay range and mount time, torn-page protection (hard requirement: a torn page of a logged class must still heal), disk space.` },
  { key: 'hot-row', prompt: `
## Your area: the hot row inside the engine (27 % of the cycle is lock wait; oc_warehouse alone is 2,056 s)
The driver's Payment template updates oc_warehouse in its first statement and that is NOT to be changed (engine-only research). So: what can the ENGINE do so that 1,363 Payments a second through one row wait less than 4.56 times and 2.51 ms each?
Read and explain with path:line: the lock table (src/txn/lock_table.cpp: TryAcquire, the wake slot, WakeWaiters 'a wake is not a grant'), how a refused statement parks and is re-dispatched (src/server/command_dispatcher.cpp around app.lock_wait; does a CALL re-run from its first byte, re-parse, take a new transaction id, re-bind?), the template executor (docs/spec/template.md, the CALL path: is the compiled body kept, what is done per call), when the locks are released at 'group' (FinishCommitBody, src/txn/manager.cpp) and what the holder does between taking U on the warehouse row and that release (statements 2 to 5 of oc_pay in ${ARCH}/harness/oltpc/src/tmpl.rs:115-121, the commit record's append, latch sleeps, run-queue yields, page reads). Build the hold's anatomy in microseconds from statement_stats, wait_stats and the contention counters; say what part of the 0.55 ms mean wait is the holder's work, what part is the woken waiters' re-runs and scheduling, and what part is the wake's latency (cross-core kick, sched_wakes, idle blocks).
Also explain the serialization aborts (37 to 64 a rep; driver.json last_error 'row id=110 was written by transaction ...; template oc_pay statement 2') from txn.md section 5 and the code: why a READ COMMITTED template is refused there and whether the engine could re-run it (CR's rule).
Then propose engine-side levers: e.g. a FIFO hand-off or wake-one, a grant that resumes the waiter in place instead of re-dispatching, the holder run to completion without yielding, a shorter path from the last statement to the release, the wake delivered without a sleeping reactor, oc_district's waits. For each: the estimate, what txn.md section 5 / AR0 decisions it touches, deadlock-detector and fairness consequences (the fault net lock_wait_fault_net_ms), and what TXN-AA-001, FS, CR, EN decided or left open.` },
  { key: 'latches', prompt: `
## Your area: the instance-wide latches (frame table, visibility window, lock partition, page latch)
Measured in rep 1: contention_frame_table_waits 341 M (402 s waited, about 1.2 us each, 180 a transaction, against pool_hits 696 M); contention_window_waits 2.68 M (291 s, 109 us each); contention_page_latch_spin_turns 768 M; system CPU 458 s of 1,623 s; 129 M voluntary context switches. Read include/kds/base/latch.hpp (the std::mutex try-then-block, the reason given, KDS_LATCH_HOLD_CENSUS), src/storage/device_page_store.cpp (every place the frame-table latch is taken on a hit, an unpin, a miss), src/txn/instance_visibility.cpp (BeginCommit, PublishCommit, LookupCommit, Reclaim and its re-arm), src/txn/visibility.cpp, include/kds/storage/page_latch.hpp, the lock table's partition latch, and docs: rules.md section 3 (the latch order), page.md section 3, AR0-M2 (instructions/v3.0.0/ar0-architecture-revision.md), CW (instructions/v3.4.0/workorder-cw-optimistic-page-read.md), DO (instructions/v3.5.0/workorder-do-frame-table-long-holds.md), KG-120, KG-133, TXN-AA-001's F2.
Answer: per transaction, how many acquisitions of each latch, how many contended, what a contended acquisition costs in wall time and in syscalls (is the 1.2 us a futex round trip?), what fraction of system CPU and context switches these latches explain, and which waits fall inside a hot row's hold (so they lengthen every waiter's wait).
Then propose engine-side levers in increasing size - a bounded spin for the kinds whose sections do no device I/O, a per-core or per-statement pin cache so a hit takes no instance latch, a latch-free read of a published commit (memo / published window), sharding the frame table, 38 visibility lookups a transaction avoided - each with exact code sites, the invariant that keeps it correct (hard invariant 10: page pin and latch discipline; MVCC visibility must not change: a wrong visibility answer is [quiet-wrong]), an estimate for the cycle and for CPU, and what AR0-M2 / CW / DO left decided or open.` },
  { key: 'reactor-cpu', prompt: `
## Your area: the reactor, scheduling, the wire and CPU per call
Server CPU is not the bottleneck (2.70 of 8 cores) but every microsecond inside a hot row's hold or on the latency path counts, and KDS spends about 860 us of server CPU a transaction against PostgreSQL's about 400 us. Account for it:
1. CPU per statement shape from statement_stats (cpu_us / calls) for the three reps: the CALL (667 us), the client statements of Delivery / OrderStatus / StockLevel, the pre-read SELECTs the driver sends before a CALL (item prices, customer by name, warehouse: about 5.9 a CALL - see ${ARCH}/harness/oltpc/src/oltpc.rs and tmpl.rs for what is sent; these stay as they are, but their engine-side cost per round trip is in scope).
2. From the source: what one KWP EXECUTE of a named SELECT costs end to end (src/server/*, protocol.md), what a CALL costs (is the CALL text re-parsed each time - IMP-003 in the main checkout's IMP/ or ${ARCH}/kdbs-imp/; the template body's execution; the coroutine frames), and where 458 s of system CPU goes (futex from latches, io_uring enter, epoll, send/recv per statement, the writer's kicks).
3. The scheduler counters: sched_idle_blocks 2.39 M, sched_wakes_sent 3.2 M, sched.run_queue 314 s over 24.8 M turns, sched_foreground_polled_us, w5_resume 119 us a commit (the gap between durability and the task's resume), cross-core kicks. Read docs/spec/sched.md, crosscore.md, FZ's order and results. How long does a reactor take to notice a lock release, a durable sync, a readable socket when it is parked?
4. Is cores = 8 right for 16 terminals + 4 workers on 8 P-cores (docs/pending/multicore-scaling-cores4-below-cores2.md; sessions per core; would fewer reactors cut cross-core latch contention and kicks, would spin-before-park help)?
Then propose engine-side levers (settings such as cores / reactor_cpus / any poll or park knob in kds.conf.sample first, then code): each with the latency it takes off the cycle (not just CPU), and say plainly which are CPU-only and therefore do not move NOPM in this cell.` },
  { key: 'delivery', prompt: `
## Your area: Delivery in the engine (the only current rt90 penalty, and the capacity needed at +40 %)
Delivery is 4 client-statement workers, each transaction covering 10 districts: SELECT no_key FROM oc_new_order WHERE no_key >= ? AND no_key <= ? ORDER BY no_key LIMIT 1 (0.55 ms, 282 pages a call), DELETE FROM oc_new_order WHERE no_key = ? (1.51 ms, lock wait: 140,344 waits of 8 ms on oc_new_order), then updates of oc_orders, oc_order_line, oc_customer and a COMMIT (3.2 ms). Completed / queued is 0.817 in rep 1 and p90 is 86 s against the 80 s limit; at +40 % NOPM about 178 Deliveries a second are queued against 104 completed today. The driver stays as it is.
Read with path:line: the range walk and its head seek (src/exec/step_vm.cpp kRange, src/storage/btree/btree.cpp descent and leaf chain), why emptied leaves stay linked (docs/spec/heap-and-tuple.md sections 4.1c, 4.1e, 5; KG-520, KG-060, DK-R5), the engine's retire new in this version (src/exec/tombstone_retire.cpp, KEY-AA-001's order, census, proof and close results in bench/v3.6.11/, KG-522, KG-524), TXN-AA-002's S1/S2/S4 (C3 'a leaf passed whole', the unlink variant, C4), and how the DELETE's wait resolves when the holder commits (the loser finds no row; does it wait for the holder's whole transaction? is a delete-marked row whose deleter is undecided waited on or skipped by the LIMIT 1 read?).
From the three reps compute Delivery's time budget per transaction (walk, lock wait, the writes, commit), the leaves of oc_new_order at start and end, pages a call over time if available, and what the three reps (p90 86.4 / 87.9 / 75.8 s) and the set-aside rep (p90 37.9 s at 15 % fewer NewOrders) says about the capacity threshold.
Then propose engine-side levers that make Delivery keep up at 178 a second without touching the driver: e.g. the walk skipping or unlinking emptied leaves; an advisory low-water hint per relation or per key range that tells a range walk where the first live row can be (advisory only - hard invariants 8 and 9: it may say where to look, never what is visible; say exactly how a stale hint stays harmless); a descent that lands on the first live key; what shortens the DELETE's wait in the engine. For each: [quiet-wrong] analysis (a skipped live row is a wrong answer; K1 and hard invariants 2, 3, 4, 11), the estimate of Delivery's time and of completed / queued, what TXN-AA-002 and KEY-AA-001 decided (Q3 (a), Q7) and what is the operator's own word, and the effect on the terminals' cycle (Delivery workers contend with NewOrder on oc_new_order's rightmost leaves and with Payment on oc_customer).` },
]

log(`6 areas x (investigate -> verify), then one compose agent: 13 agents`)

const results = await pipeline(
  AREAS,
  a => agent(`You are a deep reader of the KDS storage engine (C++), investigating one area.\n${COMMON}\n${a.prompt}\n\n## Output\nReturn the structured findings. Every lever must be engine-side, carry path:line evidence at v3.6.12, a step-by-step estimate of what it cuts from the 5.25 ms terminal cycle (low and high; 0 if it only helps Delivery, variance or CPU - then say so in other_effect), and its correctness and penalty risks. List the ideas you dropped and why. Prefer five well-proved levers to fifteen sketched ones, but do not leave out a large one because it is hard.`,
    { label: `investigate:${a.key}`, phase: 'Investigate', schema: FINDINGS, effort: 'high' }),
  (found, a) => {
    if (!found) return null
    return agent(`You are an adversarial verifier. Another agent investigated the area '${a.key}' of the KDS storage engine and returned the findings below. Your job is to REFUTE them: assume each lever is wrong or overstated until the evidence forces otherwise.\n${COMMON}\n## The area as it was assigned\n${a.prompt}\n\n## The findings to attack (JSON)\n${JSON.stringify(found)}\n\n## What to check for every lever\n1. Open every cited path:line in ${WT} and say whether the code says what is claimed (citation_errors).\n2. Recompute every figure the estimate rests on from ${RUN}/rep1, rep2, rep3 (and rep3.set-aside-oracle-io where the lever cites it) collect.json and driver.json (arithmetic_errors); check the per-core versus instance-sum caveat and the rollup-row caveat.\n3. Is the estimated cycle cut double counted (time that is not on a terminal's latency path, time that another wait would simply absorb - e.g. cutting commit wait raises the Payment rate into an already saturated oc_warehouse row; cutting CPU where the server is not CPU-bound), and does it overlap another lever of this area?\n4. Did prior work already refute, measure or decide it (instructions/v3.6.0/, docs/inflight/known-gaps.md, bench/)? Quote the line.\n5. Correctness: hard invariants (CLAUDE.md), the owning spec, recovery, MVCC visibility, durability at 'group'; anything [quiet-wrong] the investigator did not flag. Penalty: could it add aborts, deadlocks, failed transactions, an rt90 breach or rep-to-rep variance.\n6. Is it really engine-side (no driver, harness or scenario change needed for the gain)?\nGive each lever a verdict (confirmed / weakened / refuted) and YOUR corrected low and high cycle cut in ms (0 and 0 if refuted). Default to weakened or refuted when uncertain. Then list engine-side levers of this area the investigator missed, each with its evidence in one line.`,
      { label: `verify:${a.key}`, phase: 'Verify', schema: VERDICTS, effort: 'high' })
      .then(v => ({ area: a.key, found, verdict: v }))
  }
)

const ok = results.filter(Boolean)
log(`${ok.length}/6 areas returned; composing`)

phase('Compose')
const COMPOSE = {
  type: 'object',
  properties: {
    baseline: { type: 'string', description: 'the cycle model used, with the figures, and how the set-aside rep is treated' },
    ranked: { type: 'array', items: { type: 'object', properties: {
      id: { type: 'string' }, title: { type: 'string' }, kind: { type: 'string' },
      standalone_nopm_gain_pct_low: { type: 'number' }, standalone_nopm_gain_pct_high: { type: 'number' },
      why_rank: { type: 'string' }, risk: { type: 'string' }, needs_decision: { type: 'string' },
    }, required: ['id', 'title', 'kind', 'standalone_nopm_gain_pct_low', 'standalone_nopm_gain_pct_high', 'why_rank', 'risk'] } },
    packages: { type: 'array', items: { type: 'object', properties: {
      name: { type: 'string' }, lever_ids: { type: 'array', items: { type: 'string' } },
      nopm_gain_pct_low: { type: 'number' }, nopm_gain_pct_high: { type: 'number' },
      model: { type: 'string', description: 'how the combination was computed, incl. the hot-row saturation check and Delivery capacity check' },
      penalties_after: { type: 'string' }, reaches_40: { type: 'string', enum: ['yes', 'likely', 'uncertain', 'no'] },
    }, required: ['name', 'lever_ids', 'nopm_gain_pct_low', 'nopm_gain_pct_high', 'model', 'penalties_after', 'reaches_40'] } },
    binding_constraints: { type: 'array', items: { type: 'string' }, description: 'what caps the gain after each package (e.g. the warehouse row at N Payments a second, the device sync floor, Delivery capacity)' },
    contradictions: { type: 'array', items: { type: 'string' }, description: 'where investigators and verifiers, or two areas, disagree and which reading you kept' },
    gaps: { type: 'array', items: { type: 'string' }, description: 'what no agent verified and what measurement would settle it' },
  },
  required: ['baseline', 'ranked', 'packages', 'binding_constraints', 'contradictions', 'gaps'],
}
const composed = await agent(`You are composing the result of an engine-only performance research on the KDS storage engine.\n${COMMON}\n## Input: six areas, each investigated and then attacked by a verifier (JSON)\n${JSON.stringify(ok)}\n\n## Your job\n1. Use ONLY levers whose verdict is confirmed or weakened, with the VERIFIER's corrected ranges. Carry forward the verifiers' missed_levers only as gaps, not as gains.\n2. Build one closed-loop model of the cell: 16 terminals with no think time (throughput = 16 / mean cycle), the mix, the hot oc_warehouse row as a single server whose service time is the Payment hold (derive the hold from the data; with locks released at the commit record's append, state the utilisation today and after each package, and bound the Payment rate by 1 / hold), the commit wait as a function of sync time and batching, Delivery as 4 workers whose capacity must exceed 4 % of the terminal rate. Recompute anything you need from ${RUN}/rep1, rep2, rep3 (and rep3.set-aside-oracle-io as the slow-device experiment) with python3. Say how you treat the set-aside rep.\n3. Rank the levers by standalone NOPM gain, then form packages in order of cost (settings only; settings + local code; + structural code; + format events) and for each give the combined NOPM gain with overlaps removed and the saturation and Delivery-capacity checks applied, the penalties that remain (rt90 for Delivery, CV, aborts), and whether it reaches +40 %.\n4. List the binding constraints, the contradictions you resolved, and the gaps. Do not round up: where the evidence supports only a range, give the range.`,
  { label: 'compose', phase: 'Compose', schema: COMPOSE, effort: 'high' })

return { areas: ok, composed }
