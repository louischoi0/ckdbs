# Raft marks - 2026-12-04

The operator's words of 2026-12-04 (KST; 2026-12-03 23:54 UTC), recorded
in English.

## 1. WAL-AC-001 amended: the undo record as the old bytes of the changed ranges; steal read first

| | |
|---|---|
| **Words** | On the perf archive's report, *"Why is the WAL file size larger than PostgreSQL's?"*; to CLA's answer (old row logged as undo, splits, page images), *"If a row's redo walks back up the chain anyway, would a HOT-update way hold up as a trade-off? I thought a full image had to be there for recovery to work at once."*; to CLA's answer (redo walks no chain; a page image, not a row image, is what a torn page needs; PostgreSQL's small update comes from keeping the old version in the heap page; the smaller lever is a delta in both halves, and whether KDS steals decides whether undo can be skipped), *"Put the undo delta in, and check first whether it steals."* (all given in Korean in a claude.ai session) |
| **Mark** | **`workorder-wal-ac-001-update-redo-as-changed-bytes.md` amended, still not opened**, by CLA on `wal-ac-001-undo-delta` from `d020817e` (`origin/dev`), documents only; nothing built, run or measured. `[operator]`: that the undo delta goes into WAL-AC-001, and that steal is checked first. `[source-read]`, CLA's, at `d020817e` (§1a of the order): **KDS steals** - the writeback's only gate is the log's (`docs/spec/eviction.md:45`, `src/storage/device_page_store.cpp:2329`), `txn.md` §3.3 (`docs/spec/txn.md:412`) says a loser's write may be on a page written back before a checkpoint, and recovery repeats history then rolls losers back from the undo pages (`src/wal/recovery.cpp:51-56`, `:97-108`). So the before-image stays durable; only its form is open. `[design]`, CLA's: U1 (a new undo type carrying the old bytes of the redo record's ranges), H7 to H10, R2 narrowed, R2a, R2b, Q8 to Q10 |
| **What CLA's answer said that the order corrects** | The answer said "the undo is the bigger cost" from the update's record sizes (146 B redo, 170 B undo). GA's paper reading of V3 puts the undo half's reach at 3.6 to 3.7 % of scenario 5's log after V1 (28 B an update), about the redo half's; the two together about 7 points, under GA-Q3's tenth. The larger undo-side part, the undo append's logging (V4, 12.3 to 12.7 %), is not in this order |
| **Does not settle** | whether the order is opened (Q0); the cells, the bar, the forms, the checks, the format event (Q1 to Q5, Q8, Q9); what an in-place writer under a U1 chain takes (Q10); V4 |
| **Recorded at** | this file; the order (§0, §1a, §2 to §9); `index.md`; `milestones.md` |

## 2. Three orders written in the operator's order: the page images, the splits, an update as one record

| | |
|---|---|
| **Words** | *"Then where else can it be cut?"*; to CLA's answer, which listed by the log's class in GA's close (row records and undo 56 %, splits 22 %, page images 15 %) the page images against the checkpoint cadence, the splits by where they come from, and the undo append's logging with the record envelope, in that order, *"Write the milestones in that order, then push."* (both given in Korean in a claude.ai session) |
| **Mark** | **Three orders written, not opened**, by CLA on `wal-log-volume-orders` from `887763b5` (`origin/dev`), documents only; nothing built, run or measured: **`WAL-AD-001`** (`workorder-wal-ad-001-page-images-and-checkpoint-cadence.md`), **`BTREE-AA-001`** (`workorder-btree-aa-001-split-logged-as-what-it-changed.md`), **`WAL-AE-001`** (`workorder-wal-ae-001-update-as-one-record.md`). `[operator]`: that the three are written, in that order, and pushed. `[design]`, CLA's: each id, scope, candidate, hypothesis, rule and proposal; the new category `BTREE` and its row in `docs/rules/rule-document-ids.md` §4; one order a step rather than the measurement-only order CLA had first offered for steps 1 and 2 |
| **What CLA's answer said that the orders correct** | The answer called the checkpoint interval "the cheapest lever" on PostgreSQL's per-checkpoint rule. `wal.md` §8 owes a page image per writeback, not per checkpoint, and FD-S1 read the replay range at about `cores + 1` intervals, so a longer interval is weighed against the mount at the core count: WAL-AD-001 measures both before any default moves. The answer guessed hashed-home indexes as the splits' source; reading the split path showed an append split images the old leaf and the parent whole for a link and a separator, which BTREE-AA-001 makes its candidate, its share in scenario 5 still unread |
| **Does not settle** | whether any order is opened, and how far (each Q0); the methods (WAL-AD-001-Q2); the bars (each Q2); the `[quiet-wrong]` checks and proofs (BTREE-AA-001-Q3, WAL-AE-001-Q3, -Q4); whether one format event carries WAL-AC-001's, BTREE-AA-001's and WAL-AE-001's kinds |
| **Recorded at** | this file; the three orders; `index.md`; `milestones.md`; `docs/rules/rule-document-ids.md` §4 |

## 3. Three orders written: a read-only tool set, a device profile, a host profile

| | |
|---|---|
| **Words** | *"A database engine optimised to the form of its device, that behaves like a kernel - how is that as a concept?"* and *"Write the device profiling milestone for now."* (2026-12-03, whose order never reached `dev`); then, on CLA's table of what the profile detects and what else is worth exploring, *"Add the recommended ones to the milestone as you recommended, and write the widening option as a separate milestone."*; and *"So write a small milestone too for a set of look-up tools that only check all these values - for a developer, a tuner or a DBA - made an interface, as a function the later milestones link to."* (all given in Korean in claude.ai sessions, rendered here) |
| **Mark** | **Three orders written, not opened**, by CLA in a claude.ai session on a clone of `origin/dev` at `72b0610f`, documents only; nothing built, run or measured: **`TOOL-AA-001`** (`workorder-tool-aa-001-inspect-tools.md`), **`IO-AD-001`** (`workorder-io-ad-001-device-profile.md`, replacing the unpushed draft of 2026-12-03 and adding CLA's recommended items 1, 2, 3 and 6: the device's node, queues and IRQs; sync latency against bytes written; the queue-depth curve; a virtual or layered stack), **`HOST-AA-001`** (`workorder-host-aa-001-host-profile.md`). Two categories added: `HOST`, `TOOL` (`docs/rules/rule-document-ids.md` §4). `[operator]`: that the three are written, with those contents in outline. `[design]`, CLA's: each id and category, the interface (`kds::platform::inspect`, the fact record, `FactSource`), the order of the three (TOOL-AA-001-Q5), every rule, hypothesis and proposal |
| **Found while writing** | `[source-read]` the start-up check refuses `cores` above `std::thread::hardware_concurrency()` (`src/server/expeditor.cpp:863`); `[assumed]` libstdc++ answers with the CPUs online rather than the process's allowed CPUs, so a narrowed cpuset may accept a `cores` that doubles reactors on a CPU - HOST-AA-001's H1, read in its S0 |
| **Does not settle** | whether any order is opened (each Q0); the categories (TOOL-AA-001-Q1, HOST-AA-001-Q1); the knee probe's bound (IO-AD-001-Q9); the default `reactor_cpus` (HOST-AA-001-Q2); whether the operator's concept is adopted (IO-AD-001-Q8) |
| **Recorded at** | this file; the three orders; `index.md`; `milestones.md`; `docs/rules/rule-document-ids.md` §4 |

## 4. WAL-AB-004 opened from WAL-AB-003's hand-over; WAL-AB-003-Q3 and -Q4 marked

| | |
|---|---|
| **Words** | *"Continue the work, using the hand-over below"*, with WAL-AB-003's hand-over pasted; then, to CLA's four questions, **`DEV-GATED`** for the first stage, **both arms rebuilt at the head**, **WAL-AB-003-Q3 (a)** (one printed step's tolerance under a 20 µs probe), **WAL-AB-003-Q4 (a)** (H1 read per level) (given in Korean in an interactive session, rendered here) |
| **Mark** | **`WAL-AB-004`** (`workorder-wal-ab-004-pool-read-back-on-the-drive.md`) written and opened by CLA on `wal-ab-004-pool-read-back-gated` from `8207dfd4f`. `[operator]`: the method, the rebuild, Q3 (a), Q4 (a). `[source-read]`, CLA's: WAL-AB-003's binaries at `7c5b194c4` are no longer the tree's (IO-AA-001-S2 and -S3 moved 25 build-input files). `[design]`, CLA's: H1 to H4, R1 to R3, the cell grid, Q1 |
| **Does not settle** | H7, H8, `L0`'s S1 cells (WAL-AB-004-Q1); the option's default |
| **Recorded at** | this file; WAL-AB-004 §1; WAL-AB-003 §5; `index.md`; `milestones.md` |

## 5. The body pool's line ends; the option stays off

| | |
|---|---|
| **Words** | After WAL-AB-004's close and its merge into `main` (`v3.6.8`), to CLA's proposal of a WAL-AB-005 for H7, H8 and `L0`: *"It seems better to finish this line here. For now, keeping the default off looks better."* (given in Korean in an interactive session, rendered here) |
| **Mark** | **WAL-AB-004-Q1 (c)** `[operator]`: no further order measures the body pool; `KDS_WAL_SEGMENT_POOL` stays a build option, off by default. Recorded by CLA on `wal-ab-004-pool-read-back-gated`, documents only. `[design]`, CLA's: that the option's code and tests are kept as built, not removed |
| **Does not settle** | whether the option and its code are ever removed; WAL-AB-002's H7 and H8, `L0`'s S1 cells, WAL-AB-004's H2 cause - unread |
| **Recorded at** | this file; WAL-AB-004 §5, §7; `known-gaps.md` KG-514; `index.md` |

## 6. The body pool deleted

| | |
|---|---|
| **Words** | To CLA's recommendation, after §5, of a small order to remove the option and its code: *"Yes - delete this feature entirely and push again."* (given in Korean in an interactive session, rendered here) |
| **Mark** | **The body pool is deleted** `[operator]`: `KDS_WAL_SEGMENT_POOL`, the pool in `FileLogDevice` and `MemoryLogDevice`, the preparer's read of a taken body, the seal's short-tail zero write (E1), `sys.meta`'s `wal_pool_*`, the simulator's pool flags and `tests/wal_body_pool_test.cpp`, by a revert of `c93ee5bab` and `7c5b194c4` on `remove-wal-segment-pool`; KG-514 retired, KG-513's pooled-body paragraph removed. `[design]`, CLA's: no cleanup of `pool-<core>-<k>.body` files an earlier pool-enabled build left (the open skips them; the operator removes them by hand) |
| **Does not settle** | nothing further; §5's open items lapse with the feature |
| **Recorded at** | this file; WAL-AB-004 §7; `known-gaps.md`; `instructions/v3.5.0/known-gaps-coverage.md` |

## 7. WAL-AD-001-Q4: `checkpoint_interval_ms` stays 5,000; WAL-AD-001 closed

| | |
|---|---|
| **Words** | None given for Q4. The runner's standing auto gate (runner run 1796356724589): where an order reserves a decision for the operator, CLA's proposal is adopted and recorded as such |
| **Mark** | **WAL-AD-001-Q4: keep 5,000 ms**, CLA's proposal, adopted under auto gate (runner run 1796356724589), not the operator's word. Basis (`bench/v3.6.9/results-wal-ad-001-s1-v3.6.9-3-gd00c1f838.md`, "Q4"): 30 s took 83 to 85 % of the page-image bytes and 8.4 to 12.4 % of the log a commit off, while at four cores the commit wait and server CPU a commit sat inside an A/A pair and throughput just above it (one run a cell; at one core the 30 s wait read 5 % above an A/A pair spanning 2.4 times, and throughput just below it); the mount after a crash grew (3.40 s against 1.30 to 1.76 s at four cores within a 45 s run; Estimate: about 10 s at steady state, confidence low). Trade-off: 680 to 730 B a commit of log stays written at four cores. Recorded by CLA on `wf-wal-ad-001` at WAL-AD-001-S2, documents only |
| **Does not settle** | a mount bar (WAL-AD-001-Q3 left none); the 30 s interval's steady replay range and mount, and eight cores (KG-034); a device the log's bytes bind |
| **Recorded at** | this file; WAL-AD-001 §5, §9; `docs/spec/wal.md` §10; `known-gaps.md` KG-034; `index.md`; `milestones.md` |


## 8. IO-AC-001 opened to S0 and S1 under auto gate; S0's fresh cell taken from WAL-AD-001

| | |
|---|---|
| **Words** | None given for Q0. The runner's standing auto gate (runner run 1796357029877): where an order reserves a decision for the operator, CLA's proposal is adopted and recorded as such |
| **Mark** | **IO-AC-001-Q0 (a)**: S0 and S1 - a census and a paper, no engine code - then a stop; CLA's proposal, adopted under auto gate (runner run 1796357029877), not the operator's word. **S0's "one fresh scenario cell"** is met by WAL-AD-001-S0's and -S1's cells, measured 2026-12-04 at `906f9f021`, whose build inputs are S0's `324066468`'s; no new cell run. CLA's substitution, adopted under auto gate. DB-Q4's mark (a) stands (IO-AC-001-R1). Recorded by CLA on `wf-io-ac-001` at IO-AC-001-S0, documents and a standalone probe only |
| **Does not settle** | Q1 to Q5; DB-Q4 |
| **Recorded at** | this file; IO-AC-001 §0 status, §5, §9; `instructions/v3.6.0/io-ac-001-s0-census.md` §4; `index.md`; `milestones.md` |

## 9. IO-AC-001-Q1 answered "not now" under auto gate; DB-Q4 (a) stands

| | |
|---|---|
| **Words** | None given for Q1. The runner's standing auto gate (runner run 1796357914789): where an order reserves a decision for the operator, CLA's proposal is adopted and recorded as such |
| **Mark** | **IO-AC-001-Q1: not now** - the image stays owed on every write-out; DB-Q4's mark (a) stands unchanged. CLA's proposal, adopted under auto gate (runner run 1796357914789), not the operator's word and not a re-mark of DB-Q4 (IO-AC-001-R1, §7). Basis: S1's paper (`instructions/v3.6.0/io-ac-001-s1-paper.md` §8): C1's whole cost is a broken guarantee turning a heal into a refused mount; C1 cannot be built before IO-AB-001's S4. Recorded by CLA on `wf-io-ac-001` at IO-AC-001-S1, documents only |
| **Does not settle** | Q2, Q3 (not reached), Q4, Q5; DB-Q4. The operator's own word on Q1 re-opens C1 |
| **Recorded at** | this file; IO-AC-001 status, §5, §9; the S1 paper §8 |

## 10. The disk queue's default: `ring` where the start probe creates it, `thread` where it is refused

| | |
|---|---|
| **Words** | Asked, outside performance, what moving to `io_uring` costs and gives, CLA set out three options - (a) `thread` stays the default and `ring` an option; (b) `ring` the default where the start probe creates the queue, `thread` where it is refused; (c) `ring` only, the supported environments narrowed - and named (b) the largest gain at the price of one binary behaving per environment. The operator: *"Mark it (b) and push."* (given in Korean in an interactive claude.ai session, rendered here) |
| **Mark** | **IO-AA-001's open question, the default backend: (b)** `[operator]`. `disk_queue`'s default is to become `ring`, falling to `thread` where `RingDiskQueue::Create` is refused (IO-AA-001-Q3 (a)'s probe, unchanged), the backend in force named in `sys.meta`'s `disk_queue` section. B-thread is kept as the refused path, not removed. Recorded by CLA on `dev` from `2b924bf49`, documents only |
| **Does not settle** | **The change itself**: no code moved - the boot key's default is still `thread` in the tree, `docs/spec/eviction.md`, `docs/spec/sys-views.md` §`disk_queue` and `CLAUDE.md`'s buffer-pool row still state it, and the flip, its suite and its close A/B belong to an order not yet written (`IO-AA-002` by `docs/rules/rule-document-ids.md`). What that order must read first: S4's 8.0 to 11.5 µs more CPU a miss on the asking core (H3 refuted, cause not traced); B-ring at rest, open at six rounds (IO-AA-001 S5, Part B); 1, 2 and 8 cores; `kPageReadThreads` (R7), which `thread` keeps as the fallback's count; whether an operator may still name `thread`; what the manual says of containers whose default policy refuses the queue (H1) |
| **Recorded at** | this file; IO-AA-001 §5, §9; `index.md` |

## 11. IO-AC-001 closed narrow at S1 under auto gate

| | |
|---|---|
| **Words** | None given for the close. The runner's standing auto gate (runner run 1796358527473): where an order or the rules reserve a decision for the operator, CLA's proposal is adopted and recorded as such |
| **Mark** | **IO-AC-001 closed narrow at S1**: S0 and S1 landed; S2 to S5 not opened, waiting for the operator's own word on Q1 (IO-AC-001-R1) and for IO-AB-001's S4, and taken up by a new order. CLA's proposal, adopted under auto gate (runner run 1796358527473), not the operator's word. No build input moved, so neither the suite nor the overhead A/B was executed at the close (5902/5902 on `906f9f021`, whose build inputs are the close's). No tag: `rule-dev-branch.md` rule 6, no superblock move. Recorded by CLA on `wf-io-ac-001` at the close, documents only |
| **Does not settle** | Q1 to Q5; DB-Q4; whether IO-AB-001 opens |
| **Recorded at** | this file; IO-AC-001 status, §5, §9; `index.md`; `milestones.md` |

## 12. BTREE-AA-002 written: where a mid-chain leaf divides (KG-518); its Q2 bar 2 %

| | |
|---|---|
| **Words** | Asked which issues are left to try for shrinking the btree's log, CLA named KG-518 (scenario 5's divisions as median cuts of mid-chain leaves, a cut changed) and KG-519 (a division's parent imaged whole, B2). The operator: *"Of the two, write first the one that is cheaper and will finish quickly. And make the Q2 bar 2 %."* (given in Korean in a claude.ai session, rendered here) |
| **Mark** | **`workorder-btree-aa-002-where-a-mid-chain-leaf-divides.md` written, not opened**, by CLA on `btree-aa-002-mid-chain-cut` from `f745a9bd8` (`origin/dev`), documents only; nothing built, run or measured. A follow-up to BTREE-AA-001 (`rule-document-ids.md` §2.3), taking up KG-518. `[operator]`: that KG-518's order is written first, and **BTREE-AA-002-Q2 marked (a): 2 % of scenario 5's whole log a commit**. `[design]`, CLA's: that KG-518's is the cheaper one (no format event; a spike counter and a one-line cut); C1 and C2, H1 to H4, R1 to R8, Q0, Q1, Q3, Q4 |
| **Does not settle** | whether the order is opened, and how far (Q0); Q1, Q3 `[quiet-wrong]`, Q4; BTREE-AA-001-Q2 (its 5 %) is not moved by this mark; KG-519's order is not written |
| **Recorded at** | this file; the order; `index.md`; `milestones.md` |

## 13. A change is judged by throughput; server CPU is not a cost

| | |
|---|---|
| **Words** | *"I will add the following to the ckdbs workflow. Until now a feature has been judged as a compound of CPU, wait time, throughput and the like; from now on CPU use is not to be weighed much, and more weight goes on raising real throughput. In the end I/O and row-lock waits decide a database's performance, so spending more CPU to raise throughput is welcome."* (given in Korean in a claude.ai session, rendered here) |
| **Mark** | **The evaluation rule written**, by CLA on `cpu-weight-throughput` from `1407603e` (`origin/dev`), documents only; nothing built, run or measured. `[operator]`: throughput is the weight, server CPU is not, and CPU spent to raise throughput is welcome. `[design]`, CLA's: the owning section `bench/README.md` "What a change is judged by" (a bar on throughput at a cell that reaches its limit, under the stage's method; server CPU an operation a diagnostic; the waits by class beside every verdict; a saturated cell's CPU priced through its throughput; no back-fill); the milestone close's overhead A/B read in throughput with server CPU beside it (`CLAUDE.md` Session Workflow step 3); `ck-tester` rule 5b; `rule-workflow-mode.md`'s performance aspect |
| **Does not settle** | **Q-a**: a change that raises server CPU and leaves throughput inside its spread - CLA's proposal: reported and named in the analysis as spent without return, not a bar. **Q-b**: whether the CPU hypotheses and bars of open or written orders are re-marked to throughput - `WAL-AB-002` H1's CPU clause, H5 and Q6; `WAL-AB-001` H3; `GB`'s server-CPU readings. **Q-c**: whether a latency bound (p99) is set beside the throughput bar |
| **Recorded at** | this file; `bench/README.md`; `CLAUDE.md` (Working Rules, Session Workflow step 3); `.claude/agents/ck-tester.md` rule 5b; `docs/rules/rule-workflow-mode.md` |

## 14. §13's Q-a to Q-c marked: a CPU-only change rejected, the open orders re-marked, p99 beside throughput

| | |
|---|---|
| **Words** | To §13's three questions: **Q-a** (a change that raises server CPU and leaves throughput inside its spread) *"Rejected, naturally."*; **Q-b** (whether the CPU hypotheses and bars of the open orders are re-marked to throughput) *"Yes."*; **Q-c** (whether a p99 bound stands beside the throughput bar) *"Naturally - p99 often decides the whole performance."*; then *"Process the above and push to dev again."* (given in Korean in a claude.ai session, rendered here) |
| **Mark** | By CLA on `cpu-weight-qabc` from `5826e989` (`origin/dev`), documents only; nothing built, run or measured. `[operator]`: Q-a rejected, Q-b yes, Q-c yes. `[design]`, CLA's: the bar as throughput and each transaction type's p99 read together - a gain is throughput above A's spread or p99 below it, a regression is throughput below or any p99 above it, and a gain carrying a regression is a regression; a CPU-only change measured at a cell whose cores are saturated. Re-marked where each bar stands: `WAL-AB-001` H3; `WAL-AB-002` H1 (its CPU clause, now p99) and H5; `GB` GB-R5 and its GB-S5 line. Readings already taken under the first words stand. Recorded in `bench/README.md` "What a change is judged by", `CLAUDE.md`, `ck-tester` rule 5b, `rule-workflow-mode.md` |
| **Does not settle** | **Q-d**: Q-a's scope. CLA's reading, applied until marked: Q-a's refusal is for a change made for performance; a change made for correctness or durability (WAL-AB-001's keyed tag, for one) is held to "no regression" on throughput and p99, not to a gain, so a CPU cost alone does not refuse it. Read literally, Q-a would refuse such a change. **Q-e**: how wide "A's spread" is when a stage names no figure (the cells' min-max, or a percentage) |
| **Recorded at** | this file; `bench/README.md`; `CLAUDE.md`; `.claude/agents/ck-tester.md`; `docs/rules/rule-workflow-mode.md`; the three orders |

## 15. The bar's latency is p50 and p99

| | |
|---|---|
| **Words** | On §14's bar of throughput and p99: *"Throughput, p99 -> throughput, p50, p99."* (given in Korean in a claude.ai session, rendered here) |
| **Mark** | By CLA on `bar-p50-p99` from `cc4fdc19` (`origin/dev`), documents only; nothing built, run or measured. `[operator]`: the bar is throughput, p50 and p99. `[design]`, CLA's: p50 enters §14's reading on the same terms as p99 - a gain is throughput above A's spread or a type's p50 or p99 below it, a regression is throughput below or any type's p50 or p99 above it; Q-a's refusal reads "none of throughput, p50 or p99". Restated in `bench/README.md` "What a change is judged by", `CLAUDE.md`, `ck-tester` rule 5b, `rule-workflow-mode.md`, and the re-marks of `WAL-AB-001` H3, `WAL-AB-002` H1 and H5, `GB` GB-R5 and its GB-S5 line |
| **Does not settle** | §14's Q-d and Q-e |
| **Recorded at** | this file and the files the mark names |

## 16. TXN-AA-001 written and opened: the C02 review in report form, then the exploration in CLA's order

| | |
|---|---|
| **Words** | *"Review overall whether there is room to optimize this project for the TPC-C high-contention scenario. The performance reports are in the perf archive."*; to the review CLA gave in the session, *"For now, push it to the repo in report form, commit it and reflect it on dev."*; *"Under the same conditions PG now came out at about 95,000."*; *"Go ahead with the exploration in the order you propose"*, with the skill `go-ahead-achieving-milestone` (its standing word: go ahead until the milestone is achieved, CLA's proposal followed where a decision is needed, in this session) (given in Korean in a Claude Code session on this host, rendered here) |
| **Mark** | **`workorder-txn-aa-001-what-a-contended-row-waits-for.md` written and opened, and `txn-aa-001-s0-census.md` landed as its S0**, by CLA on worktree `review-tpcc-contention` from `5c7056b69` (`origin/dev`), documents only; nothing built, run or measured. `[operator]`: the review, that it is filed in report form and reaches `dev`, that the exploration goes ahead in CLA's order, and PostgreSQL's figure - about 95,000 NOPM under `DBC-C02-ICR-KDS-0013`'s conditions, of which no case is in the archive as read (`d1e0cef`). `[design]`, CLA's: the id and the new category `TXN`; that the review is the order's S0 census; the order of the stages (the latch spin, the wake, the queue relation, the hold); H1 to H5, R1 to R9. **Adopted on the operator's standing go-ahead of 2026-12-04 (go-ahead-achieving-milestone), not the operator's own marks**: TXN-AA-001-Q0 (b), Q1 (a), Q2 (a) |
| **Does not settle** | TXN-AA-001-Q3 `[quiet-wrong]` (a queue relation's deleted rows; an option that widens K1's exception is not adoptable under the go-ahead), Q4 (FS's cell), Q5 (whether any default moves: the operator's, on a C02 reading). AR0-M2's "not decided here" on the latch primitive is answered only as a setting that defaults to today's behaviour |
| **Recorded at** | this file; the order; the census; `index.md`; `milestones.md`; `docs/rules/rule-document-ids.md` §4 |

## 17. For TXN-AA-001, each stage reaches `dev` and is pushed; a conflict is resolved, not skipped

| | |
|---|---|
| **Words** | *"And reflect each stage on dev and push; if a conflict arises, resolve it and keep the work going."*, then *"Reflect each stage on dev and push it, so that I can follow the work from another server too."* (given in Korean in the same session, rendered here) |
| **Mark** | `[operator]`: TXN-AA-001's stages are merged into `dev` and pushed stage by stage, and a conflicting merge is resolved. `[design]`, CLA's reading: the word is for this order (TXN-AA-001-R8) and leaves `docs/rules/rule-dev-branch.md` rule 2b as written for every other; a conflict is resolved by merging `origin/dev` on the work branch, with the suite run again where the merge brought a build input; a documents-only stage is pushed with the pre-push hook skipped and says so; `main` is not pushed and no tag is taken |
| **Does not settle** | whether rule 2b's "a conflict skips the offer" changes for other orders |
| **Recorded at** | this file; TXN-AA-001-R8 |

## 18. TXN-AA-002 written: why Delivery falls behind at one warehouse; the completion asymmetry is the same deficit

| | |
|---|---|
| **Words** | On CLA's report of TXN-AA-001 and its answers on the serialization aborts and on Delivery's p90: *"For now, take this over and write a milestone that deals with the Delivery p90 spike."*, then *"And investigate the request-completion asymmetry that appears only in kdbs."* (given in Korean in a claude.ai session, rendered here) |
| **Mark** | **`workorder-txn-aa-002-why-delivery-falls-behind.md` written, not opened**, by CLA on `txn-aa-002-delivery-falls-behind` from `b1f140d00` (`origin/dev`), documents only; nothing built, run or measured. A follow-up to TXN-AA-001 (`rule-document-ids.md` §2.3), taking over its S3, H5 and Q3. `[operator]`: that the order is written, and that the asymmetry is investigated. `[measured]`, `[derived]`, CLA's reading of the perf archive at `d1e0cef` (the order's §1): the asymmetry is Delivery's alone and `DBC-C02-ICR-KDS-0013`'s alone - 0.68 and 0.70 Deliveries completed an OrderStatus, 0.99 to 1.02 in every other C02 case - and is the p90 seen from the other side, four workers finishing 89 a second where about 132 are queued; of a Delivery's 44.8 ms, 53.5 % is the `DELETE` of an order another worker has taken (19.8 % delete nothing, each having waited for the holder's commit; 457 `X` waits of 21.3 ms mean in the run's last 4 s) and 20.4 % the oldest-order walk (0.21 ms in the ramp, 0.91 ms over the window). **This restates TXN-AA-001's census**, which put Delivery's p50 behind the delete-marked rows alone. `[design]`, CLA's: the id as a follow-up; C1 to C5, H1 to H5, R1 to R7; that the two existing switches (`--templates only`, a scheduled `PURGE`) are read before any engine build |
| **Does not settle** | whether the order is opened, and how far (Q0); the method (Q1); the bar for "keeps up" (Q2); Q3 `[quiet-wrong]`, taken over from TXN-AA-001-Q3; the workers' shape in the judging cell (Q4); a locking read that passes a held row (Q5); whether TXN-AA-001's S3 is withdrawn (Q6). The count of Deliveries queued, the relation behind `rel_oid` 4052 and the `X` waits over the whole window are unverified (the order's §1.6). The serialization aborts of the templated arm (TXN-AA-001's census §7 item 4) are in no order |
| **Recorded at** | this file; the order; `index.md`; `milestones.md`; a pointer in TXN-AA-001's order |

## 19. KEY-AA-001 written: K1 and K2 lifted, the delete-marked row retired by the engine, `PURGE` removed; a btree's integer primary key kept

| | |
|---|---|
| **Words** | On CLA's answers that a `DELETE` with no `PURGE` slows a walk because nothing else retires a delete-marked row, and that the mark is also the version an older reader reads: *"The delete mark was made because the tuple key was once given an immutable property; now I will lift that."*; then *"Proceed. First, the PURGE statement is deleted, the PK's immutability is removed too, and the PK's fixation to an integer must be removed."*; then *"For now, for the btree only, keep the PK's integer fixation."*, *"The PURGE statement is deleted."*, *"K1 is lifted."* and *"A key update should work, I think."* (given in Korean in a claude.ai session, rendered here) |
| **Mark** | **`workorder-key-aa-001-key-rebound-and-updated.md` written, not opened**, by CLA on `key-aa-001-key-rebound-and-updated` from `393f95fb` (`origin/dev`), documents only; nothing built, run or measured. `[operator]`: K1 is lifted; `PURGE` is removed; a tuple key `UPDATE` is supported (K2); on a btree the primary key's integer form is kept. A new category, `KEY` (`rule-document-ids.md` §4). `[design]`, CLA's: the delete-mark stays, because it is also the version a reader before the delete reads; what replaces `PURGE` is a retire the engine runs under `PURGE`'s own horizon rule |
| **Does not settle** | whether the order is opened (Q0); when a deleted key is free while a reader can still see its row (Q1, `[quiet-wrong]`); who retires (Q2, `[quiet-wrong]`); a key `UPDATE` of a referenced row (Q3); a relation carrying a Transition (Q4, `[quiet-wrong]`); whether `PURGE INDEX` is within "the PURGE statement" (Q5); what the integer fixation's removal means outside a btree (Q6); an emptied leaf's removal, without which a queue relation's walk is not bounded (Q7); the wording of the purpose's "never rebound" in `CLAUDE.md` and `README.md` (Q9). No contract document is changed by this mark: hard invariant 11, K1 and K2 read as before until the stages that build them |
| **Recorded at** | this file; the order; `index.md`; `milestones.md`; `rule-document-ids.md` §4 |
