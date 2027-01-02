# Slice 10 - the step VM and its stores

Tree: worktree `audit-whole-engine` at `08b0c1efe` (`v3.7.12`). Everything below is `[source-read]`;
nothing was built, run or measured.

## Coverage

Read whole: every file and range of `slices/10-step-vm.txt` - `include/kds/exec/{budget,chain_frame,
inner_build,kept_chain,kept_write,leaf_cursor,read_ahead,sort,step_vm,trail_collector,trail_replay}.hpp`
and `src/exec/{budget,chain_frame,kept_chain,kept_write,sort,trail_replay,step_vm}.cpp`.
Read in part, to follow callers and callees: `btree.cpp`, `index_tree.cpp`, `heap_release.cpp`,
`heap_store.cpp`, `tuple_verify.cpp`, `cabin_store.cpp`, `kept_parse.cpp`, `step_compiler.cpp`,
`command_dispatcher.cpp`, `page_latch.hpp`, `device_page_store.hpp`.
Not read: the whole of `known-gaps.md` and `docs/pending/` (searched by term, and the named entries read).

## Findings

### 10-1. A join's or a correlated subquery's outer leaf stays latched shared for every inner walk its rows run, so a writer on another core spins its reactor for that long
Lens: risk
Severity: high
Confidence: high (the hold and the spin are read link by link); how often it is met is not measured
Where: `src/exec/step_vm.cpp:3251-3253` (`leaf_ref` lives for the whole slot loop), `:4188` (`EvaluateSubChain`) and `:4235` (`RunStep(steps, index + 1)`), both inside `AcceptTupleAt`, which the slot loop calls; `:939` and `:1627` (a descent's leaf, held the same way); `include/kds/storage/page_latch.hpp:157-169` (`Acquire`: 64 pauses, then `std::this_thread::yield()` with no bound)
Scenario: `cores > 1`. `SELECT ... FROM a JOIN b ON a.x < b.y`, or any inner walk the statement build does not take or that is past `join_build_max_rows`. For one leaf of `a` the walk holds `S(leaf)` while each of the leaf's rows walks `b` whole, its device reads included. An `UPDATE` on another core of any row in that leaf asks `X`, is refused while a shared holder exists, and waits in `Acquire` on the reactor thread. Every session of that core is stopped until the leaf's last inner walk ends. A tick job that needs the leaf exclusive stops core 0 the same way. Neither a cancel nor a ceiling reaches a thread inside `Acquire`.
Checked: The row is already decoded into the frame, and the span released, before the inner step (rule R1), so the hold protects nothing the inner step reads. The suspend audit sees only parks, and this is no park. The slice boundary is between outer leaves, so it does not shorten the hold. `page_latch.hpp:54-55` and `device_page_store.hpp` state the premise this breaks: "a holder is in a critical section measured in nanoseconds". `workorder-bg-scan-queue.md:172` rejected the scan ring because it would hold a latch "across ... nested joins", "where today each page's pin lives for one visit call"; the visit call itself contains the nested join. `workorder-de-page-read-off-the-reactor.md:433` lists the pinned leaf under a join's inner step as a fact about reads, not as a writer's wait. No `known-gaps.md` entry was found. KG-087 records the missing yield, not the latch. KG-053 and KG-551 are unexplained stalls; no link to them is established.
Proposal: for a step with a deeper step or a sub-chain, give the leaf back before descending and take it again to continue: by last tuple key on a btree, by slot on a heap, which is the resume `WalkPrefix` already has. Or decode a leaf's qualifying rows into a batch, release, then run the inner steps. Trade-off: one more fetch per passing outer row, or a leaf's rows buffered. Single-step walks are untouched.

### 10-2. The unlink of an emptied leaf can deadlock two cores for good against a self-join, because a join reader holds a leaf and asks for the one to its left
Lens: risk
Severity: high
Confidence: medium (each hold and wait is read; the interleaving is narrow and was not run)
Where: `src/storage/btree/btree.cpp:1850-1863` (`BtreeUnlinkLeaf` U2: left sibling `X`, then the leaf `X`, then the parent); `src/exec/step_vm.cpp:3253`, `:4235` (reader's hold, 10-1); `include/kds/server/expeditor.hpp:474` (`unlink_emptied_leaves = true`); `src/server/command_dispatcher.cpp:14360`
Scenario: btree `t`, neighbouring leaves P and L, every slot of L retired.
1. The tick reads L as empty and releases it (U1), then waits for `X(P)`, which another join's outer hold (10-1) can make long.
2. An insert places a row in L and commits.
3. A self-join on another core (`FROM t c JOIN t p ON c.parent = p.id`) stands on that row, holding `S(L)`.
4. The tick is granted `X(P)` and asks `X(L)`, refused by the reader's share.
5. The reader's inner descent asks `S(P)`, refused by the `X`.

Both spin in `PageLatch::Acquire`, which has no bound. Core 0 and the reader's core stop until the process is killed.
Checked: U3 (a) re-tests emptiness, but only after all three holds are granted. The proof (`instructions/v3.6.0/btree-ab-001-s2-proof.md:105-110`, `:257-263`) rests on P3, "Nothing holds a page and asks for the page to its left", and `btree.cpp:135-139` says the same. That is true of the tree's own code and false of the step VM's nested steps. Its reader census covers missed rows, not holds. The other multi-page write holds read here close no cycle with a reader: `HopRight` releases first, `LeafStillCoversKey` takes its neighbour shared, `SecureParents` takes only internal nodes, and the heap slot release holds one page. Not found recorded.
Proposal: 10-1's fix removes this cycle too. Alone, a smaller fix: in U2 take the leaf and the parent by try-acquire and abandon the unlink when either is busy, which the function already treats as an answer with nothing written. Trade-off: a busy neighbourhood keeps an emptied leaf until a later visit, and the store needs a try form of an exclusive fetch.

### 10-3. `max_rows_touched` does not bound an `UPDATE` or `DELETE` whose `WHERE` holds a subquery: each outer row gets a fresh allowance
Lens: risk
Severity: high
Confidence: high
Where: `src/exec/step_vm.cpp:4716` (`Budget spend = budget.Fresh()`, inside the per-row `EvaluateConjuncts`); sole caller `src/server/command_dispatcher.cpp:19626`, driven by `CollectTargets`, `:18928-18946`, with `/*cursor=*/nullptr`
Scenario: `UPDATE t SET a = 1 WHERE EXISTS (SELECT 1 FROM u WHERE u.x = t.y)`, a million rows each, `u.x` unindexed. Each of `t`'s rows may decode 100,000,000 rows of `u` (`budget.hpp:60`), so about 10^12 decodes are admitted and none is refused. The collection pass has no cursor, so it neither yields nor takes a cancel, and the core serves nobody meanwhile. The `SELECT` with the same `WHERE` is refused at 10^8, or answered by the inner build, which a write never gets (`step_compiler.cpp:3721-3728`).
Checked: The runner's own comment names this as what the budget exists to stop (`step_vm.cpp:4332-4335`): "a per-chain budget would let a correlated subquery spend the full allowance once per outer row". `parser-v2.md` §7, **Cost**, promises a per-statement budget. The written relation's own rows are not charged either. KG-087, KG-312 and KG-332 record the two walks and the missing yield, not the budget.
Proposal: hold one mutable `Budget` in `WriteWalk` for the statement, pass it by reference to `EvaluateConjuncts`, and charge the collected rows to it. Trade-off: a write that runs today past 10^8 decodes is refused `ResourceExhausted`, as its `SELECT` is.

### 10-4. A write re-walks an uncorrelated subquery once per outer row
Lens: perf
Severity: medium
Confidence: high
Where: `src/exec/step_compiler.cpp:3741-3749` (every sub-chain is attached to the step, none hoisted); `src/exec/step_vm.cpp:4723-4724` (a new `ChainRunner`, so a new `StatementStore`, per row, with `cabins` null)
Scenario: per outer row of `DELETE FROM t WHERE EXISTS (SELECT 1 FROM flag WHERE on = 1)` or `... WHERE v IN (SELECT v FROM u)`: the sub-chain is bound again, its step shape is checked again, its scan kernel is compiled again and its walk is run again. `SELECT` runs an uncorrelated `EXISTS` once (`step_vm.cpp:4789-4801`, `AnsweredOnce`).
Checked: The collection pass runs before the first write, so the answer cannot change between rows. `docs/pending/keyed-write-beside-a-subquery.md` concerns the arm the write takes.
Proposal: keep one runner (or one `StatementStore`) in `WriteWalk` for the collection pass, and hoist in `CompileWhere` as `CompileBound` does. With 10-3 this is one change. Trade-off: the runner's life must end with the pass, since it holds `TableAccess` pointers.

### 10-5. `StillOwned` fetches a relation's anchor and first page at every bind, a sub-chain's per-outer-row bind included
Lens: scaling
Severity: medium
Confidence: high for the fetches, medium for the weight (not measured)
Where: `src/exec/step_vm.cpp:350-386` (`Bind`, `StillOwned`), `:320` (`Run`), `:588-593` (a runner per outer row)
Scenario: per statement, two pins and two shared latch acquisitions per relation before any work. Per outer row of a correlated subquery, the same again for each inner relation. Every reader of a relation on every core writes the latch word of the same two frames. The anchor is needed by no ordinary read, so its cache line moves between cores for this check alone.
Checked: KG-081 records that the check is made once per bind in place of per-page checks, and KG-133 the cost of a fetch's holds; neither records the per-outer-row repeat or the shared word. The code calls the check a second net behind the replay gate and the statement epoch.
Proposal: ask once per statement and relation (a small set in `StatementStore`), and drop the anchor's fetch where the first page is checked. Trade-off: one net fewer against a reclaim-gate defect, so the anchor half is the operator's to decide.

### 10-6. A Cabin hit fetches and verifies every entry's page twice
Lens: perf
Severity: medium
Confidence: high
Where: `src/exec/step_vm.cpp:2918-2981` (phase 1), `:3017-3050` (phase 2)
Scenario: per served entry of every observed value: phase 1 pins, latches and verifies the hinted page and keeps only its location; phase 2 pins, latches and verifies it again. A value with n entries costs 2n fetches.
Checked: Phase 1's dedupe and the sort read only `entry.tuple_key`, which needs no page. The heal needs the located page, which phase 2 also has. Phase 1 emits nothing and declines nothing. KG-046 to KG-048 record other Cabin costs.
Proposal: copy the entries with their index, sort and dedupe by tuple key, then verify or descend, heal and accept in one pass. Trade-off: duplicate keys with different hints need a rule (prefer a valid hint), and a `LIMIT` stop leaves later hints unhealed.

### 10-7. An index step allocates a hash node per entry and a `std::function` per walk
Lens: perf
Severity: medium
Confidence: high for the allocations, medium for the weight (not measured)
Where: `src/exec/step_vm.cpp:1946` (`seen_tuple_keys_.insert`), `:1953` (`index_rowids_.emplace`, heap relations), `:1902-1923` (the visitor's captures); `src/storage/index/index_tree.cpp:804-808`
Scenario: per index entry collected, one `unordered_set` node, and on a heap one `unordered_map` node. Per index walk - per outer row where the probe is an inner step - one `std::function` whose capture is past the library's inline buffer, then an indirect call per entry.
Checked: The keys are sorted before phase 2, so duplicates could be dropped there. The seen set must stay where `CAP` counts descents, and in the skip and union forms. `include/kds/base/function_ref.hpp` exists.
Proposal: collect `(tuple key, rowid)` pairs in one reused vector, then sort and unique, when no cap is set; take `FunctionRef` in the three index visitors. Trade-off: duplicates stand in the vector until the sort.

### 10-8. The inner build's table degrades to quadratic on join keys that share their low bits
Lens: perf
Severity: low
Confidence: high for the mechanism; no cell was run
Where: `include/kds/exec/inner_build.hpp:163`, `:224`, `:248` (`hash & mask_`, linear probing), `:211-214`; `src/stats/cabin_store.cpp:11-28`
Scenario: for an integer key the hash is `constant ^ (int_val + constant)`, so its low bits depend only on the value's low bits. Join keys built as `(tenant << 32) | small`, or integral `float64` values stored by their bits, share the low 17 bits and start at one slot. With 65,536 distinct keys (`join_build_max_rows`) the inserts make about 2 * 10^9 slot steps, inside an inner walk that does not yield and charged to no budget.
Checked: The tag avoids key compares, not slot steps. The comment records that a finalizing mix measured worse on consecutive keys; it does not name this shape. Not found recorded.
Proposal: fold the high half in cheaply (`h ^ (h >> 32)`) before masking: consecutive keys below 2^32 stay consecutive up to a constant. Trade-off: one shift and one xor a probe, to be measured on the same micro-benchmark.

### 10-9. Every outer row of a join opens a coroutine frame for an inner point step that cannot suspend
Lens: perf
Severity: low
Confidence: medium
Where: `src/exec/step_vm.cpp:4235`, `:692-712`
Scenario: per outer row, `AcceptTupleAt` makes a `RunStep` coroutine and drives it to its end, though for `kLookup` and `kProbe` the body is a plain call (`RunPointStep`, `RunKeySetStep`, `RunEmbeddedProbeStep`).
Checked: Release builds recycle frames (`CoroFrameCache`), so what is saved is frame setup and the driver loop, not an allocation.
Proposal: a plain function for the point kinds, called from `AcceptTupleAt` and from `RunStep`. Trade-off: a second dispatch site to keep in step.

### 10-10. Small accessors with test-only callers, and a flag every fetch tests for tests alone
Lens: dead
Severity: low
Confidence: high for the callers (grep over `src`, `include`, `tests`, `sim`, `tools`, `fuzz`, `contrib`)
Where: `include/kds/exec/step_vm.hpp:527-532` (`PageSpanGuardTripped`, `ResetPageSpanGuard`, `LivePageSpans`), `src/exec/step_vm.cpp:57`, `:84-86`; `include/kds/exec/budget.hpp:125-127` (`touched`, `limit`, `unlimited`)
Scenario: all six are test-only. `g_guard_tripped` is tested for and set on the fetch path in a release build and read by tests alone.
Checked: `g_live_spans` has a production reader, the suspend audit (`step_vm.cpp:4663`), and stays. `UninstallSuspendAudit` and `hole_offsets` have production callers.
Proposal: compile the tripped flag in debug builds only. Trade-off: the R1 tests then assert nothing in a release suite.

## Recorded and still open

- KG-046, KG-047, KG-048: a Cabin builds rarely on a busy instance; recording touches walk per outer row; a converged join reads dearer.
- KG-081: owner checks are made at the bind, not per page (10-5 is its per-row cost).
- KG-087: only a `SELECT`'s outermost walk, and the other walks it lists, yield.
- KG-121, KG-122: a step's first visible row takes the full path; the kernel holds literals only.
- KG-312, KG-332: a write with a subquery walks twice and takes no arm.
- KG-320: a key-set statement never yields and takes no cancel.
- KG-341, KG-344, KG-345: a descent per leaf backward; the ordered decline holds every match; an ordered walk resolves entry by entry.
- KG-454: `WAYSTONE ON` is refused over an embedded key.
- KG-550, KG-552: the index union's cold cost; an `EXISTS` no row passes.
- KG-551, `bugs/pinned-scan-runs-two-minutes-beside-writers.md`: cause unknown; no cause was found in this slice.

## Checked and sound

- Walk resume after a yield or a refused read: no pin or span held, `cur` refetched once, a split moves rows only rightward.
- Trail, memo, Cabin and build locations all pass `VerifyTupleAt`, then visibility and the full residual; a trail is only advisory.
- Kept chain: keyed on the schema word and catalog version, every hole covered or not kept; a clock-folded literal is never kept. Kept write keyed on the table's fill, and its expressions are evaluated again per call.
- Forward, reverse and streamed index orders resume by key, resolve a tuple key once, and elide a sort only for order-preserving keys.
- Top-N is bounded only where the cap covers `OFFSET + LIMIT`, with a saturating add; otherwise it refuses at the cap.
- Build cap: the map freezes, the mark stops at the row that hit it, and later misses walk on from there.
- NULL join keys match nothing; `NOT IN` is three-valued; a scalar subquery of no row is unknown.
- A leaf freed under a parked walk: an unlinked leaf keeps its right link. `leaf_cursor.hpp:16-19`'s "never freed" is stale since BTREE-AB-001 F3; whether the free gate covers a parked online index build was not traced to its end.
