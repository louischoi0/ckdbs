# Milestone register

One row per milestone work order across `instructions/<version>/`, plus a
row for milestone work that lives on a branch with no order on `main`. **Each
order's status header is the authority - its row in its version's
`index.md` where the header carries none (AP, AX, AY, AZ, BI, BJ, BW, CJ) -
and this file is the index to it**,
and a row is updated in the same commit that changes its order's status.
Dates are `YYYY-MM-DD`; `last` is the latest of `written`, `opened`,
`closed` and the date of the `landed` commit, and is the sort key. `landed`
is the commit by which the order's work reached `main` (the one the order
names, else the commit that recorded its close; for an open order, its last
landed stage), `n/a` where there is nothing to land and `-` where nothing
has landed. `tag` is the first version tag containing that commit; `(local)`
marks a tag not on `origin`, and `-` a commit no tag carries yet. `order`'s
directory is the order's y-series, placed by `README.md`'s rule. Rows as of
`c22a1a95` (`origin/main`, 2026-11-22), with DG's close record `e98163d2`,
and each later row as its status commit wrote it; the `tag` column was
refilled from git and every `order` path re-filed on 2026-12-03 at
`34c316050` (`v3.6.4`).

## Queries

Run from the repository root.

```sh
# one milestone (two rows where a letter has two orders: AM, AT)
grep '^| DN ' instructions/milestones.md

# the 10 most recent (rows are kept sorted by last, newest first)
grep -E '^\| [A-Z]{2} ' instructions/milestones.md | head -10

# by status: open, written, paused, closed, closed-narrow, closed-paper, abandoned, branch-only
grep -E '^\| [A-Z]{2} \| open ' instructions/milestones.md

# not yet closed
grep -E '^\| [A-Z]{2} \| (open|written|paused|branch-only) ' instructions/milestones.md

# by month, or by day, of the last event
grep -E '^\| [A-Z]{2} \| [a-z-]+ \| 2026-10-' instructions/milestones.md
grep -E '^\| [A-Z]{2} \| [a-z-]+ \| 2026-11-21 ' instructions/milestones.md

# an order named <CATEGORY>-<LL>-<NNN> (docs/rules/rule-document-ids.md,
# from 2026-12-03): the patterns above match two-letter ids only
grep '^| WAL-AA-001 ' instructions/milestones.md
grep -E '^\| [A-Z]{2,5}-[A-Z]{2}-[0-9]{3} ' instructions/milestones.md          # every such order
grep -E '^\| IO-[A-Z]{2}-[0-9]{3} ' instructions/milestones.md                  # one category
grep -E '^\| WAL-AA-[0-9]{3} ' instructions/milestones.md                       # a milestone and its follow-ups
grep -E '^\| ([A-Z]{2}|[A-Z]{2,5}-[A-Z]{2}-[0-9]{3}) \| (open|written|paused|branch-only) ' instructions/milestones.md   # not yet closed, both forms

# alphabetical by id
grep -E '^\| [A-Z]{2} ' instructions/milestones.md | sort

# landed but untagged
awk -F' *[|] *' '$2 ~ /^[A-Z][A-Z]$/ && $8 ~ /^[0-9a-f]+$/ && $9 == "-"' instructions/milestones.md

# carried first by a given tag
grep -E '\| v3\.4\.15( \(local\))? \|' instructions/milestones.md

# columns by number: 2 id, 3 status, 4 last, 5 written, 6 opened, 7 closed,
# 8 landed, 9 tag, 10 title, 11 order
awk -F' *[|] *' '$2 ~ /^[A-Z][A-Z]$/ {print $2, $3, $8, $9}' instructions/milestones.md

# closed in a given month, by the closed column
awk -F' *[|] *' '$2 ~ /^[A-Z][A-Z]$/ && $7 ~ /^2026-11-/ {print $7, $2, $3}' instructions/milestones.md | sort
```

## Status vocabulary

- `written` - written, not opened.
- `open` - opened, not closed; includes an order built but not closed (BS).
- `paused` - opened, then stopped on the operator's word until resumed.
- `closed` - closed.
- `closed-narrow` - closed with a narrower scope than written.
- `closed-paper` - closed on paper, on the operator's word.
- `abandoned` - closed with nothing built.
- `branch-only` - work on a branch with no order on `main`.

## Register

| id | status | last | written | opened | closed | landed | tag | title | order |
|---|---|---|---|---|---|---|---|---|---|
| KEY-AA-002 | written | 2026-12-05 | 2026-12-05 | - | - | - | - | KEY-AA-001's H4 read with the device held: the close's C02 A/B (A `863b0c2a5`, B `5cd96b9d0`; A's arm M and arm P, B's arm M, four reps an arm, ASH in every rep) under `DEV-FIXED` `L100`, on the operator's words of 2026-12-05 (level, budget: the estimate plus 30 minutes, written and handed to the queue); follows KEY-AA-001, which left it KG-524; nothing built; each stage's rig calls in one launcher the operator approves, the run queued with auto gate off; Q1, how H2's bar is read, the operator's | v3.6.0/workorder-key-aa-002-h4-on-a-fixed-device.md |
| KEY-AA-001 | closed | 2026-12-05 | 2026-12-04 | 2026-12-04 | 2026-12-05 | 2026-12-05 (`dev`) | - (the S2 to S4 group's `z` tag and the close's due at the operator's merge to `main`; no superblock move) | a tuple key rebound and updated: K1 and K2 lifted on the operator's word, the delete-marked row retired by the engine under `PURGE`'s horizon rule, `PURGE FROM` removed once that stands, a key `UPDATE` as a delete-mark and an insert in one statement; a btree's key forms unchanged; census and proof first, Q1, Q2 and Q4 `[quiet-wrong]` and the operator's own; an emptied leaf's removal left to its own order (Q7) (opened in workflow mode under auto gate, S0 the census and S1 the proof landed, documents only; Q1 (b) on a btree, Q2 (b), Q4 (a) and Q3, Q11 to Q16 adopted as CLA's proposals under auto gate, none the operator's own word; the S0 to S1 group's `z` tag due and not made from `dev`; S2 landed, K1 in the engine: a deleted key is free on a btree and, once no reader needs the row, on a declared-Keystone heap; S3 landed, the retire: the engine retires a delete-marked row unasked - a driver over the btree leaves `DELETE`s noted, an `INSERT` at a full leaf or naming the key, every heap's slot release - with no whole pass (KG-522) and H4's A/B not executed, owed to the close; S4 landed, `PURGE FROM` removed: no statement retires a deleted row, Q5 (a) adopted under auto gate, `PURGE INDEX` and `PURGE DROPPED COLUMNS` standing; the S2 to S4 group's `z` tag due and not made from `dev`; S5 landed, K2: a key `UPDATE` moves its one row on a btree as a delete-mark and an insert in one statement, a heap's and a multi-row one not built (KG-523), H6's A/B not executed, owed to the close; S6, the close, stopped at its A/B: H5 holds (Delivery completed / queued 0.986 to 0.995 with no `PURGE`), H4 is refuted on p99 (NewOrder's and Payment's above the opening commit's in 3 of 4 reps, cause not found, KG-524), H6 read and not decided; the close's suite green on the tree merged with `origin/dev`; not merged into `dev` (`rule-dev-branch.md` rule 3), the operator's word awaited; **stopped again at its second session** (runner run 1796427604160; set 3, the opening commit with arm P's `PURGE` session, `bench/v3.6.11/results-key-aa-001-close-set3-v3.6.11-45-g5cd96b9d0.md`): the retire's log refuted as the cause, on the opening commit's binary NewOrder's, OrderStatus's and StockLevel's p99 following what the log's sync met in the rep (that binary alone reads NewOrder's p99 at 22.32 and 25.00 ms in two adjacent reps), Delivery keeping up not separated from it, Payment's p99 in two of B's reps not explained, nothing fixed, 76 min 3 s of the close's 80 spent; **landed at its fourth session** (runner run 1796433602210), on the operator's (B): set 4, a `DEV-GATED` re-run of arm M, six reps an arm at `ash_interval_ms = 100` with ASH in every rep (`bench/v3.6.11/results-key-aa-001-close-set4-v3.6.11-45-g5cd96b9d0.md`): H4 still refuted rep by rep (B7's NewOrder p99, B2's and B4's Payment p99), no regression detected on B's median at low power (Q17 (b), adopted under auto gate after the figures were read; not a pass); p99 means +0.5 to +4.2 %, none separated, kept open in KG-524; Q6, Q7, Q10 (a) adopted under auto gate; the suite green on the tree merged with `origin/dev` at `55623850c`; merged into `dev`; no tag (`rule-dev-branch.md` rule 6, no superblock move)) | v3.6.0/workorder-key-aa-001-key-rebound-and-updated.md |
| TXN-AA-002 | closed | 2026-12-04 | 2026-12-04 | 2026-12-04 | 2026-12-04 | 2026-12-04 (`dev`) | - (v3.6.12 due; its creation was held under auto gate, not made) | why Delivery falls behind at one warehouse (the perf archive's C02, `KDS-0013`): four workers waiting on one oldest order for the holder's whole transaction, and the oldest-order walk passing every delivered order; the deficit counted, then the two switches that exist read - one transaction a district, `PURGE` on a schedule - before any engine build (follows TXN-AA-001, taking over its S3, H5 and Q3; exploratory first; opened in workflow mode under auto gate, S0 the count, S1 the two switches, S2 the decision, S3 (nothing to build) and S4 the close landed; Q3 (a), nothing new in the engine; over 600 s a scheduled `PURGE` holds Delivery at 0.801, the leaves growing 700 to 5,902, KG-520) | v3.6.0/workorder-txn-aa-002-why-delivery-falls-behind.md |
| TXN-AA-001 | open | 2026-12-04 | 2026-12-04 | 2026-12-04 | - | - | - | what a contended row waits for at one warehouse (the perf archive's C02): the latches a reactor sleeps on, the wake that re-runs every waiter, a queue relation's delete-marked rows, the hold itself; each change behind a setting defaulting to today's behaviour, C02's A/B the measurement host's (exploratory; opened on the operator's standing go-ahead; S0 the census landed; S3 withdrawn to TXN-AA-002, its Q6 (a)) | v3.6.0/workorder-txn-aa-001-what-a-contended-row-waits-for.md |
| BTREE-AA-002 | written | 2026-12-04 | 2026-12-04 | - | - | n/a | - | where a mid-chain leaf divides: KG-518's two-group reading counted, and a cut leaving the incoming key on top of the old leaf (C2) or at the insertion point (C1) priced in a spike before any build; no format event; Q2 2 % of scenario 5's whole log (follows BTREE-AA-001; exploratory first) | v3.6.0/workorder-btree-aa-002-where-a-mid-chain-leaf-divides.md |
| TOOL-AA-001 | closed | 2026-12-04 | 2026-12-04 | 2026-12-04 | 2026-12-04 | - | - | `kds-inspect`: a read-only tool set printing what the host and the volume's devices report, each fact with its source and status, behind one platform-layer interface the device and host profiles build on (first of three; opened in workflow mode under auto gate; S0 the census, S1 the library, `kds_inspect`, and the tool; closed at S2 on the session's host only, none of Q4's hosts reached, the close A/B cut as no server input changed) | v3.6.0/workorder-tool-aa-001-inspect-tools.md |
| IO-AD-001 | written | 2026-12-04 | 2026-12-04 | - | - | n/a | - | a device profile: what the volume's devices report and what a bounded probe reads (sync distribution, bytes to the drive's knee, the queue-depth curve, where completions land, a layered stack's trust), behind one seam and one `sys` view, for the modes other orders build; trusted for no choice a wrong report would turn into a wrong page (exploratory first) | v3.6.0/workorder-io-ad-001-device-profile.md |
| HOST-AA-001 | written | 2026-12-04 | 2026-12-04 | - | - | n/a | - | a host profile: the CPUs and memory the server may use (cpuset, siblings, core types, caches, nodes, quotas, huge pages) and a short probe (kick matrix, per-CPU speed, pool touch), checked against `cores` and `reactor_cpus` and reported in `sys.host`; no default changed (exploratory first) | v3.6.0/workorder-host-aa-001-host-profile.md |
| IO-AA-001 | closed | 2026-12-04 | 2026-12-03 | 2026-12-04 | 2026-12-04 | - | - | a completion queue in the reactor: a disk request submitted from a core and completed on it, behind one seam with a backend that needs no kernel interface the host may lack | v3.6.0/workorder-io-aa-001-completion-queue.md |
| WAL-AE-001 | open | 2026-12-04 | 2026-12-04 | 2026-12-04 | - | n/a | - | an update logged as one record: the undo append and the row record under one envelope, and whether redo can rebuild the undo record from the page it updates (follows GA's V4 and part A; exploratory first) | v3.6.0/workorder-wal-ae-001-update-as-one-record.md |
| BTREE-AA-001 | closed-narrow | 2026-12-04 | 2026-12-04 | 2026-12-04 | 2026-12-04 | - | - | where scenario 5's splits come from, and an append split logged as its new leaf, its separator and its link in place of three whole pages (follows FY's P3; exploratory first; closed narrow at S0: H1 refuted, median divisions carry 87.9 to 89.5 % of the split bytes, B1 would save 0.36 to 0.55 % of the log, nothing built; KG-518, KG-519) | v3.6.0/workorder-btree-aa-001-split-logged-as-what-it-changed.md |
| WAL-AD-001 | closed | 2026-12-04 | 2026-12-04 | 2026-12-04 | 2026-12-04 | - | - | the page images a commit pays, by what re-armed them, against the checkpoint cadence: a measurement before any setting or code moves | v3.6.0/workorder-wal-ad-001-page-images-and-checkpoint-cadence.md |
| WAL-AC-001 | written | 2026-12-04 | 2026-12-03 | - | - | n/a | - | an update's redo and undo as the bytes it changed: GA's V2 and V3 read on full rows and on the operator's shapes, where GA's cells did not look, before a format event for the row's records and the undo record (follows GA; exploratory first; KG-504; amended 2026-12-04 with the undo half after steal was read) | v3.6.0/workorder-wal-ac-001-update-redo-as-changed-bytes.md |
| WAL-AB-002 | open | 2026-12-03 | 2026-12-03 | 2026-12-03 | - | - | - | the body pool read on a device whose state is set: Q10's build, and WAL-AB-001's device-dependent readings asked again under a named measurement method (`DEV-FIXED`, `DEV-GATED`, `DEV-ASIS`, `DEV-TMPFS`); follows WAL-AB-001 | v3.6.0/workorder-wal-ab-002-pool-read-on-a-fixed-device.md |
| WAL-AB-004 | closed narrow | 2026-12-04 | 2026-12-04 | 2026-12-04 | 2026-12-04 | - | - | the body pool's read-back and its disk space on the host's drive under `DEV-GATED`, both arms rebuilt at the head; follows WAL-AB-003 | v3.6.0/workorder-wal-ab-004-pool-read-back-on-the-drive.md |
| WAL-AB-003 | closed narrow | 2026-12-04 | 2026-12-04 | 2026-12-04 | 2026-12-04 | - | - | the body pool read under `DEV-FIXED` at `L100` and `L1000`: WAL-AB-002's H1 and S3's levels, blocked there by the agent's permission gate; follows WAL-AB-002 | v3.6.0/workorder-wal-ab-003-dev-fixed-levels.md |
| WAL-AB-001 | open | 2026-12-03 | 2026-12-03 | 2026-12-03 | - | n/a | - | a retired segment's file as the next segment's body above one core: a seed in the segment's header that every record's checksum starts from, so that no old byte is read as the stream's (follows GF; a format event; KG-506, KG-511, KG-512) | v3.6.0/workorder-wal-ab-001-recycled-segment-body.md |
| IO-AC-001 | closed-narrow | 2026-12-04 | 2026-12-03 | 2026-12-04 | 2026-12-04 | - | - | a page written whole or not at all: the device's atomic write read where it exists, and what the page image costs set beside what would have to be true to stop owing it (re-opens DB-Q4, whose mark stands; closed narrow at S1, the census and the paper: S2 to S5 wait for the operator's own word on Q1 and IO-AB-001's S4) | v3.6.0/workorder-io-ac-001-page-written-whole.md |
| IO-AB-001 | written | 2026-12-03 | 2026-12-03 | - | - | n/a | - | the data file opened direct: the pool the one cache of a page, a miss priced at the device's time before anything is built, and a read that lands in memory the engine owns | v3.6.0/workorder-io-ab-001-data-file-direct.md |
| WAL-AA-001 | written | 2026-12-03 | 2026-12-03 | - | - | n/a | - | the log written direct and write-through: a flush that is durable when its write returns, with no cache flush behind it (exploratory first) | v3.6.0/workorder-wal-aa-001-log-written-direct.md |
| GF | closed-narrow | 2026-12-03 | 2026-12-02 | 2026-12-02 | 2026-12-03 | - | - | the next segment's body off the commit's sync (KG-506): a retired segment's file taken as the next body, proved at recovery, a restore and a point-in-time recovery before it is built, with the one-core row, `strict` and `relaxed` and the paced build measured first (ended at the proof: nothing built) | v3.6.0/workorder-gf-segment-body-off-the-commits-sync.md |
| GD | closed-narrow | 2026-12-03 | 2026-12-02 | 2026-12-02 | 2026-12-03 | - | - | the statement's coroutine frames: every heap allocation a resident statement makes counted by site, the frames that need no suspension removed, and the frames that remain recycled per core through the promise's own allocation (closed narrow: two frames cut from a point `SELECT` and the four left recycled per thread behind `KDS_CORO_FRAME_CACHE`; a frame priced at 46 ns recycled and 201 ns uncached on the measuring host; the change's server CPU unmeasured there, H5's refutation clause met on a rig that cannot resolve it - KG-517; zero global frame allocations shown at one core and for three shapes of six at four - KG-515; no suite in a cache-on tree - KG-516) | v3.6.0/workorder-gd-coroutine-frame-cost.md |
| GE | closed-narrow | 2026-12-02 | 2026-12-02 | 2026-12-02 | 2026-12-02 | - | - | the commit's two syncs: the wait for the sync in flight (W3) and the sync itself (W4), each long sync's cause found, and three changes tried as spikes - the log on a device of its own, a second sync in flight, a write durable when it returns (exploratory) | v3.6.0/workorder-ge-commit-wait-two-syncs.md |
| GC | closed-narrow | 2026-12-02 | 2026-12-02 | 2026-12-02 | 2026-12-02 | - | - | the commit's wait outside its sync: the wait cut into its spans, and three changes to the log's flush tried as spikes - a flush handed over instead of waited out, a flush at the park, flushes side by side under a contiguous watermark (exploratory; closed narrow: the spans built and read on a cut grid, the wait found to be two device syncs with 0.7 to 1.1 % outside them, so no candidate spiked, proved or built - KG-498, KG-499, KG-500; the close A/B has no A/A floor, no 8-core, `strict` or `relaxed` cell, and its 4-core rate difference is unexplained) | v3.6.0/workorder-gc-commit-wait-outside-the-sync.md |
| DY | open | 2026-12-02 | 2026-11-26 | 2026-12-02 | - | 033e377d | v3.5.2 | a WAL segment roll that does not hold the append latch across its I/O, a proof before any code; reopened 2026-12-02 on the operator's re-mark of DY-Q6 (a) | v3.5.0/workorder-dy-segment-roll-off-the-latch.md |
| FR | open | 2026-12-01 | 2026-11-30 | 2026-12-01 | - | - | - | the agent's session: a lever set that holds the plan surface and nothing that destroys, with ownership, budgets and a record | v3.6.0/workorder-fr-agent-role.md |
| FM | closed-narrow | 2026-12-01 | 2026-11-29 | 2026-12-01 | 2026-12-01 | - | - | costs measured and never located: the 44 entries re-measured on a host with no counters, nothing built (closed narrow: KG-346, KG-321 measured, KG-442's answers checked, KG-090 owned, KG-395, 441, 167 reproduced, KG-207, 425 not reproduced, no inter-commit entry resolvable) | v3.6.0/workorder-fm-costs-never-located.md |
| GB | open | 2026-12-01 | 2026-12-01 | 2026-12-01 | - | - | - | the templated transaction a business writes: one row read under a hold and its values carried into the writes, a body bound and planned at registration and kept compiled, and tuned statement by statement by an agent through an extension package | v3.6.0/workorder-gb-template-read-modify-write.md |
| GA | closed | 2026-12-02 | 2026-12-01 | 2026-12-02 | 2026-12-02 | - | - | the fixed-length row in the log: what a row write appends beyond the bytes it changed - the padded cell, the carried cells, the old row a second time, the spilled value's two records - measured by part, then cut in the record and nowhere else (judged by the whole log's size and the commit wait; built: V1, every row record and undo append packed, kinds 38 to 41) | v3.6.0/workorder-ga-fixed-length-row-in-the-log.md |
| FZ | closed-narrow | 2026-12-02 | 2026-12-01 | 2026-12-02 | 2026-12-02 | - | - | the run queue's wait: what a statement waits behind on its core while other cores idle, counted by cause, and each lever priced (exploratory) | v3.6.0/workorder-fz-run-queue-wait.md |
| FY | closed | 2026-12-02 | 2026-12-01 | 2026-12-02 | 2026-12-02 | - | - | a split's pages packed in its record: `BTREE_SPLIT`'s whole-page volume measured page by page, then cut with the zero-byte pack the write fetch's image already uses (KG-032, FD-Q4; scope the split's record only, judged by the whole log's size and the commit wait) | v3.6.0/workorder-fy-packed-split.md |
| CH | closed-paper | 2026-12-01 | 2026-10-21 | 2026-12-01 | 2026-12-01 | - | - | a tuple key change in one transaction: an exploratory concept check | v3.4.0/workorder-ch-tuple-key-update.md |
| FX | closed-narrow | 2026-12-01 | 2026-12-01 | 2026-12-01 | 2026-12-01 | - | - | stalls and refusals whose cure is itself quiet-wrong: the stale root, the column purge's fence, and the segment roll under the append latch, each proved before it is built (KG-056, KG-465, KG-040) | v3.6.0/workorder-fx-cures-that-are-quiet-wrong.md |
| FW | written | 2026-12-01 | 2026-12-01 | - | - | n/a | - | admitted by decision, and the decision is owed: a departure past a bound, a locking read's strength, write skew outside the named units, and a positional row after a column change (KG-378, KG-460, KG-347, KG-158) | v3.6.0/workorder-fw-admitted-by-decision.md |
| FV | written | 2026-12-01 | 2026-12-01 | - | - | n/a | - | answers a client acts on: a read and a refusal that name a commit a crash would take back, and a key order that is not commit order (KG-063, KG-458, KG-459) | v3.6.0/workorder-fv-answers-a-client-acts-on.md |
| FU | closed | 2026-12-01 | 2026-12-01 | 2026-12-01 | 2026-12-01 | - | - | the quiet-wrong premises no cell holds: a cell that fails without each rule, and a cell that pins each admitted wrong answer before anything decides it (KG-359, KG-404; pins for KG-158, KG-378, KG-063, KG-459) | v3.6.0/workorder-fu-quiet-wrong-premises-no-cell-holds.md |
| FT | written | 2026-12-01 | 2026-12-01 | - | - | n/a | - | the wrong answers EX found and left: a join over a name dropped after its statement's head, and what the undo walk's comparison still passes (KG-072, KG-051) | v3.6.0/workorder-ft-wrong-answers-ex-left.md |
| FS | written | 2026-12-01 | 2026-12-01 | - | - | n/a | - | the hot row's hold and the parallel ceiling: the 19 fault-net waits' wait statistics, the hold's anatomy beside PostgreSQL, and each lever priced (exploratory) | v3.6.0/workorder-fs-hot-row-hold.md |
| FN | closed-narrow | 2026-12-01 | 2026-11-29 | 2026-12-01 | 2026-12-01 | - | - | scenario 5 above one core: the stop mid-mix found, the harness freed of its eight-warehouse limit, and the plateau read beside PostgreSQL on the same CPUs, under measurement conditions recorded (cores apart, the harness's load, an added network round trip) | v3.6.0/workorder-fn-scenario-5-above-one-core.md |
| ED | closed-narrow | 2026-12-01 | 2026-11-26 | 2026-12-01 | 2026-12-01 | - | - | backup, a second pass: recovery to a time, incremental, compressed and encrypted, a snapshot's torn page healed | v3.6.0/workorder-ed-backup-second-pass.md |
| EZ | closed-narrow | 2026-11-30 | 2026-11-29 | 2026-11-30 | 2026-11-30 | - | - | waits that end as refusals (closed narrow: 6 entries retired or narrowed - KG-049, 061, 064, 071, 096, 163 - and 15 stand; no census count, so no hand-off built) | v3.6.0/workorder-ez-waits-that-end-as-refusals.md |
| CR | closed-narrow | 2026-11-30 | 2026-11-12 | 2026-11-30 | 2026-11-30 | - | - | a READ COMMITTED write that lost to a newer version is run again (re-scoped at CR-S0 to what EN left: the marker wait, the census's cells, the tally, the manual) | v3.6.0/workorder-cr-read-committed-rerun.md |
| EW | closed-narrow | 2026-11-30 | 2026-11-29 | 2026-11-30 | 2026-11-30 | - | - | the known gaps counted: every entry re-verified at one commit, given a number and an owner, and what is a decision moved to the spec that owns it (closed narrow: all 466 numbered and classed, 450 not re-read) | v3.6.0/workorder-ew-known-gaps-census.md |
| FQ | closed-narrow | 2026-12-01 | 2026-11-30 | 2026-11-30 | 2026-12-01 | - | - | templated transactions: a body registered once, called as one transaction, and kept compiled for the instance | v3.6.0/workorder-fq-templated-transaction.md |
| FP | closed-narrow | 2026-11-30 | 2026-11-30 | 2026-11-30 | 2026-11-30 | - | - | extension: an interface a user builds against, one function catalog under it, and packages of SQL | v3.6.0/workorder-fp-extension-interface.md |
| FO | closed-narrow | 2026-11-30 | 2026-11-30 | 2026-11-30 | 2026-11-30 | d4b8af98 | v3.6.1 | the plan written in the statement: a `PLAN` clause that is SQL, finer pins, and templated transactions the engine keeps compiled | v3.6.0/workorder-fo-plan-clause-templated-transaction.md |
| EK | closed-narrow | 2026-11-30 | 2026-11-28 | 2026-11-30 | 2026-11-30 | ecc238ad9 | v3.6.1 | the write skew that named units do not close: a declaration, a lock or a level | v3.6.0/workorder-ek-write-skew-outside-named-units.md |
| FA | closed-narrow | 2026-11-30 | 2026-11-29 | 2026-11-30 | 2026-11-30 | 6837b9fd | v3.5.3 | what still stops a core: the statements, the passes and the syncs that do not give their reactor back | v3.5.0/workorder-fa-what-still-stops-a-core.md |
| EI | closed-paper | 2026-11-29 | 2026-11-28 | 2026-11-29 | 2026-11-29 | 04943633 | v3.5.2 | atomic commit across services: whether this engine is a two-phase participant, explored before anything is built | v3.5.0/workorder-ei-atomic-commit-across-services.md |
| EL | closed | 2026-11-29 | 2026-11-28 | 2026-11-29 | 2026-11-29 | 0c1f6845 | v3.5.2 | a retry that cannot run twice: CN-5's token proved first as a row the client writes, and the truthful code where the engine does not know an outcome | v3.5.0/workorder-el-commit-outcome-and-at-most-once.md |
| FL | written | 2026-11-29 | 2026-11-29 | - | - | n/a | - | cells the suite lacks: what is argued and not tested, and the mutants nothing kills | v3.5.0/workorder-fl-cells-the-suite-lacks.md |
| FK | written | 2026-11-29 | 2026-11-29 | - | - | n/a | - | backup's remainder, the tools and the scenario drivers | v3.5.0/workorder-fk-backup-remainder-tools-drivers.md |
| FJ | written | 2026-11-29 | 2026-11-29 | - | - | n/a | - | Cabin and Waystone: the one store's gate, the controller that accelerates nothing unasked, and the directories | v3.5.0/workorder-fj-cabin-and-waystone-residue.md |
| FI | written | 2026-11-29 | 2026-11-29 | - | - | n/a | - | the SQL surface: refusals with no byte, forms refused by name, and where the dialect differs | v3.5.0/workorder-fi-sql-surface.md |
| FH | written | 2026-11-29 | 2026-11-29 | - | - | n/a | - | access paths one shape wide: key sets, ordered walks, keyed writes and the key forms | v3.5.0/workorder-fh-access-paths-one-shape-wide.md |
| FG | written | 2026-11-29 | 2026-11-29 | - | - | n/a | - | the plan and the compile kept: what managed plans and the prepared statement left | v3.5.0/workorder-fg-plan-and-compile-kept.md |
| FF | written | 2026-11-29 | 2026-11-29 | - | - | n/a | - | the planner's inputs: priors, selectivity, and an arm chosen by a count rather than a rank | v3.5.0/workorder-ff-planner-inputs.md |
| FE | closed-narrow | 2026-12-01 | 2026-11-29 | 2026-12-01 | 2026-12-01 | - | - | what the views do not say: the statistics stores', the wait events' and `ANALYZE`'s residue | v3.6.0/workorder-fe-what-the-views-do-not-say.md |
| FD | closed-narrow | 2026-11-30 | 2026-11-29 | 2026-11-30 | 2026-11-30 | - | - | the log's volume, the replay range above one core, and what the per-core engine left (closed narrow: KG-036, 138, 139, 394 retired; KG-032, 034, 037 restated with FD-S1's figures; a packed split left to FD-Q4's own order) | v3.6.0/workorder-fd-log-volume-and-replay-range.md |
| FC | written | 2026-11-29 | 2026-11-29 | - | - | n/a | - | space given back: pages no root reaches, values never released, and the purges that nothing drives | v3.5.0/workorder-fc-space-given-back.md |
| FB | closed-narrow | 2026-11-30 | 2026-11-29 | 2026-11-30 | 2026-11-30 | - | - | sessions: a cancel that is taken, a placement that knows core 0, and bounds that hold (closed narrow: KG-103, KG-272 retired; KG-042, 098, 265, 267, 270, 375 narrowed by a statement ceiling, 4,096 reader leases, a cancel's kick and SET MAX_CONNECTIONS; placement unbuilt) | v3.6.0/workorder-fb-sessions-and-their-bounds.md |
| EY | closed-narrow | 2026-11-30 | 2026-11-29 | 2026-11-30 | 2026-11-30 | - | - | what a crash, a full pool or a refused step leaves half done (closed narrow: of 21 entries KG-200 and KG-216 struck, 19 kept, EY-S1, EY-S2 and EY-S4 built nothing; no overhead measured) | v3.6.0/workorder-ey-half-done-residue.md |
| EX | closed-narrow | 2026-11-30 | 2026-11-29 | 2026-11-30 | 2026-11-30 | - | - | the quiet-wrong entries: each closed, shown unreachable by a cell that would fail, or put to the operator (closed narrow: one entry struck, twelve kept - two of them wrong answers found, KG-051 refused in the form shown and KG-072 filed; no overhead measured) | v3.6.0/workorder-ex-quiet-wrong-entries.md |
| EV | abandoned | 2026-11-29 | 2026-11-29 | 2026-11-29 | 2026-11-29 | n/a | - | a keyed inner that its own filter leaves small, built once instead of descended per outer row: explored first, weighed as a read-only gain | v3.5.0/workorder-ev-filtered-keyed-inner-build.md |
| EU | closed-narrow | 2026-11-29 | 2026-11-29 | 2026-11-29 | 2026-11-29 | 22ee93c8 | v3.5.2 | a prepared statement's compile, paid once where nothing can answer differently: explored first, built in the order the CRUD weights give | v3.5.0/workorder-eu-prepared-chain-reuse.md |
| ET | closed | 2026-11-29 | 2026-11-29 | 2026-11-29 | 2026-11-29 | b991582a | v3.5.2 | a writing commit's sync covers the segments written since the last sync, not every live segment: BQ's rung 3 with the commit as its consumer | v3.5.0/workorder-et-sync-only-what-was-written.md |
| ES | written | 2026-11-28 | 2026-11-28 | - | - | n/a | - | four or more clients: the equal-client scenarios at cores = 8, and what serialises KDS when it has the cores | v3.5.0/workorder-es-many-clients-at-eight-cores.md |
| ER | closed | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | 0391ea14 | v3.5.2 | scenario 2's customer statement: a grouped join over a walked heap at six times PostgreSQL's server CPU | v3.5.0/workorder-er-grouped-join-over-a-walked-heap.md |
| EQ | closed | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | d89624f2 | v3.5.2 | the commit of a transaction that wrote nothing: no record and no sync of its own, and a writing commit's flush attributed | v3.5.0/workorder-eq-commit-that-wrote-nothing.md |
| EP | closed | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | d0acb68c | v3.5.2 | a read refused "undo chain revisits the record": whether an undo record is recycled while a reader can still reach it | v3.5.0/workorder-ep-undo-chain-revisit.md |
| EO | closed | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | e29110c1 | v3.5.2 | three engines on one client: KDS, PostgreSQL and Oracle through one Rust harness, every scenario's relations their own kind, and a commercial OLTP scenario | v3.5.0/workorder-eo-three-engine-equal-client.md |
| EN | closed | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | 5f411af6 | v3.5.2 | the two-core cells: a kick that cannot be lost, and a row's loser that cannot lose forever | v3.5.0/workorder-en-two-core-cells.md |
| EM | closed-narrow | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | a398b2f4 | v3.5.2 | the statement front end's repeated work, cut only where no cut can change an answer | v3.5.0/workorder-em-front-end-reuse-without-quiet-wrong.md |
| EJ | written | 2026-11-28 | 2026-11-28 | - | - | n/a | - | what leaves the instance: a feed of committed changes and a standby, explored from the one log | v3.5.0/workorder-ej-change-feed-and-standby.md |
| EH | closed | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | 7c9fcf5b | v3.5.2 | what the native fold pays for a row: an aggregate over a whole relation | v3.5.0/workorder-eh-native-fold-per-row.md |
| EG | closed | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | 7c9fcf5b | v3.5.2 | one client's durable write beyond its sync: an insert left unattributed, a one-core commit the wait statistics do not see | v3.5.0/workorder-eg-one-client-durable-write.md |
| EF | closed | 2026-11-28 | 2026-11-28 | 2026-11-28 | 2026-11-28 | 7c9fcf5b | v3.5.2 | the scenario drivers on an equal client, and a short read's fixed cost only if one is left behind it | v3.5.0/workorder-ef-equal-client-scenario-drivers.md |
| EB | closed | 2026-11-27 | 2026-11-26 | 2026-11-27 | 2026-11-27 | 97ed790e | v3.5.1 | the key forms in the executor: ranges, joins by a whole key, an elided order, an upsert by any key | v3.5.0/workorder-eb-key-forms-in-the-executor.md |
| EE | abandoned | 2026-11-27 | 2026-11-26 | 2026-11-27 | 2026-11-27 | da8b9436 | v3.5.1 | the decide slot: one wake behind every wait for a transaction's decide | v3.5.0/workorder-ee-decide-slot.md |
| DZ | closed | 2026-11-27 | 2026-11-26 | 2026-11-27 | 2026-11-27 | 238db14c | v3.5.1 | what a checkpoint still does on its reactor: the dirty-table walk, the page writes, the map barrier | v3.5.0/workorder-dz-checkpoint-reactor-residue.md |
| DV | closed-narrow | 2026-11-27 | 2026-11-26 | 2026-11-27 | 2026-11-27 | 8dd5ce8e | v3.5.1 | pages no root reaches: counted, then reclaimed | v3.5.0/workorder-dv-unreachable-page-reclaim.md |
| DW | closed | 2026-11-27 | 2026-11-26 | 2026-11-27 | 2026-11-27 | 9a229dbb | v3.5.1 | what a btree relation's deletes leave, purged unasked: index entries first | v3.5.0/workorder-dw-btree-purge-driver.md |
| EA | closed | 2026-11-27 | 2026-11-26 | 2026-11-27 | 2026-11-27 | b1708f96 | v3.5.1 | a prepared statement parsed once, and the compile's reuse put before the operator again | v3.5.0/workorder-ea-prepared-statement-reuse.md |
| EC | closed-narrow | 2026-11-30 | 2026-11-26 | 2026-11-30 | - | 2ab3052f | v3.6.1 | a multi-core instance crashed and mounted under a seed: the simulator given cores | v3.6.0/workorder-ec-multi-core-crash-harness.md |
| DX | closed | 2026-11-27 | 2026-11-26 | 2026-11-27 | 2026-11-27 | 7700ef25 | v3.5.1 | the buffer pool under pressure: a full pool that waits for its writeback, an abort never refused a frame | v3.5.0/workorder-dx-pool-under-pressure.md |
| DT | closed-narrow | 2026-11-26 | 2026-11-26 | 2026-11-26 | 2026-11-26 | 6e43ec8c | v3.5.1 | a write that gives its core back: the write path's page miss off the reactor, a write walk that yields | v3.5.0/workorder-dt-write-path-yield.md |
| DU | closed | 2026-11-26 | 2026-11-26 | 2026-11-26 | 2026-11-26 | `5f9b6546` | v3.5.1 | a write that finds its rows by a key: a bound on the tuple key, an index | v3.5.0/workorder-du-keyed-write.md |
| DS | closed | 2026-11-26 | 2026-11-26 | 2026-11-26 | 2026-11-26 | f42341d3 | v3.5.1 | four contained known gaps: the backup tool behind authentication, a hung archive command, two refusals with no byte | v3.5.0/workorder-ds-contained-known-gaps.md |
| DR | closed | 2026-11-23 | 2026-11-23 | 2026-11-23 | 2026-11-23 | 71a148e1 | v3.5.1 | a primary key of any type and column count over an unchanged Keystone | v3.5.0/workorder-dr-primary-key-over-keystone.md |
| BG | closed-narrow | 2026-11-23 | 2026-10-07 | 2026-10-07 | 2026-11-23 | b27916f3 | v3.1.0 | scan resistance: a scan's frames reclaimed before the hand laps | v3.0.0/workorder-bg-scan-queue.md |
| BS | closed-narrow | 2026-11-23 | 2026-10-13 | 2026-10-13 | 2026-11-23 | b5928bf2 | v3.4.0 | test hardening: the verification methods of a production engine | v3.4.0/workorder-bs-test-hardening.md |
| DQ | closed | 2026-11-23 | 2026-11-22 | 2026-11-23 | 2026-11-23 | 38b5aa69 | v3.5.1 | a Cabin's miss answered from a map: the correlated probe's unobserved keys served by the build | v3.5.0/workorder-dq-cabin-miss-build.md |
| CW | abandoned | 2026-11-22 | 2026-11-17 | 2026-11-22 | 2026-11-22 | da5d5c05 | v3.5.1 | the optimistic page read, measured before it is built | v3.4.0/workorder-cw-optimistic-page-read.md |
| DM | abandoned | 2026-11-22 | 2026-11-20 | 2026-11-22 | 2026-11-22 | e3f6bb8b | v3.5.1 | a leaf that knows its own upper bound | v3.4.0/workorder-dm-leaf-upper-bound.md |
| DP | closed | 2026-11-22 | 2026-11-22 | 2026-11-22 | 2026-11-22 | 8fef04fa | v3.5.1 | VIEW: a stored SELECT absorbed by text before any plan | v3.5.0/workorder-dp-view.md |
| DO | closed | 2026-11-22 | 2026-11-21 | 2026-11-21 | 2026-11-22 | c22a1a95 | v3.5.1 | the frame table's long holds | v3.5.0/workorder-do-frame-table-long-holds.md |
| DN | closed | 2026-11-21 | 2026-11-20 | 2026-11-20 | 2026-11-21 | 48a3276c | v3.5.1 | the heap redefined again: an Oracle-style heap | v3.5.0/workorder-dn-heap-rowid.md |
| DL | closed | 2026-11-21 | 2026-11-20 | 2026-11-20 | 2026-11-20 | f0c95a09 | v3.5.1 | statistics queue no statement, an off consumer collects nothing | v3.5.0/workorder-dl-statistics-queue-no-statement.md |
| DK | closed-narrow | 2026-11-21 | 2026-11-20 | 2026-11-21 | 2026-11-21 | 46ee8a6e | v3.5.1 | a btree descent that leans on the immutable low key | v3.5.0/workorder-dk-descent-low-key.md |
| DG | abandoned | 2026-11-21 | 2026-11-18 | 2026-11-21 | 2026-11-21 | dcab41e5 | v3.5.1 | a WAL segment's body: what the zero fill and its absence cost | v3.4.0/workorder-dg-wal-segment-body.md |
| DD | closed | 2026-11-21 | 2026-11-18 | 2026-11-20 | 2026-11-20 | 2c2639df | v3.5.1 | secondary index entries removed: an index entry purge | v3.5.0/workorder-dd-index-entry-purge.md |
| DJ | closed | 2026-11-20 | 2026-11-20 | 2026-11-20 | 2026-11-20 | 56d57f16 | v3.5.1 | connections, sessions and cursors | v3.5.0/workorder-dj-connections-sessions-cursors.md |
| DI | closed | 2026-11-20 | 2026-11-20 | 2026-11-20 | 2026-11-20 | fba5529f | v3.4.17 | a shape's statistics named by what the statement binds | v3.4.0/workorder-di-shape-identity.md |
| DH | closed | 2026-11-20 | 2026-11-20 | 2026-11-20 | 2026-11-20 | 799a767d | v3.4.17 | the page image's price where pages are written often | v3.4.0/workorder-dh-page-image-volume.md |
| DA | closed | 2026-11-20 | 2026-11-18 | 2026-11-19 | 2026-11-19 | 1eeab8ce | v3.4.15 | access statistics kept, their storage moved to memory | v3.4.0/workorder-da-access-stats-memory-resident.md |
| CV | closed | 2026-11-20 | 2026-11-15 | 2026-11-20 | 2026-11-20 | fda024cf | v3.4.16 | ORDER BY ... LIMIT served by the order a structure already holds | v3.4.0/workorder-cv-ordered-index-walk.md |
| DF | closed | 2026-11-19 | 2026-11-18 | 2026-11-18 | 2026-11-19 | 135d2570 | v3.4.15 | the statistics the engine records, widened | v3.4.0/workorder-df-statistics-coverage.md |
| DE | closed-narrow | 2026-11-19 | 2026-11-18 | 2026-11-19 | 2026-11-19 | 12887a14 | v3.4.15 | a page read that does not stop its core: the miss off the reactor | v3.4.0/workorder-de-page-read-off-the-reactor.md |
| DC | closed | 2026-11-19 | 2026-11-18 | 2026-11-19 | 2026-11-19 | 35086008 | v3.4.14 | SELECT ... FOR UPDATE: a read that claims the rows it returns | v3.4.0/workorder-dc-select-for-update.md |
| DB | closed | 2026-11-19 | 2026-11-18 | 2026-11-19 | 2026-11-19 | 480add9d | v3.4.15 | a torn page healed, not refused: the full-page image the log owes | v3.4.0/workorder-db-torn-page-healing.md |
| CZ | closed | 2026-11-19 | 2026-11-18 | 2026-11-18 | 2026-11-18 | 0f4edbd5 | v3.4.14 | a checkpoint that does not hold its reactor on a segment roll | v3.4.0/workorder-cz-checkpoint-roll-wait.md |
| CY | closed | 2026-11-19 | 2026-11-18 | 2026-11-18 | 2026-11-18 | 647ad6d4 | v3.4.13 | managed statistics | v3.4.0/workorder-cy-managed-statistics.md |
| CX | closed | 2026-11-19 | 2026-11-18 | 2026-11-18 | 2026-11-18 | 828899f6 | v3.4.13 | the plan as a managed object | v3.4.0/workorder-cx-managed-plans.md |
| CU | closed | 2026-11-17 | 2026-11-15 | 2026-11-16 | 2026-11-17 | a0672010 | v3.4.12 | a value list as a key: IN (...) served by one descent per value | v3.4.0/workorder-cu-key-set-access.md |
| CS | closed | 2026-11-16 | 2026-11-15 | 2026-11-15 | 2026-11-15 | 1edf5c54 | v3.4.12 | BEGIN READ ONLY: no id, nothing logged, a held snapshot | v3.4.0/workorder-cs-read-only-transaction.md |
| CQ | closed-narrow | 2026-11-12 | 2026-11-11 | 2026-11-11 | 2026-11-12 | ce5347e6 | v3.4.9 | column reservations: a numeric delta that does not hold its row | v3.4.0/workorder-cq-column-reservation.md |
| CP | closed | 2026-11-11 | 2026-11-07 | 2026-11-08 | 2026-11-11 | b0c11e0a | v3.4.8 | the lock model re-examined: modes and units | v3.4.0/workorder-cp-lock-model-exploration.md |
| CL | closed | 2026-11-07 | 2026-11-01 | 2026-11-02 | 2026-11-06 | 6c4b9a6d | v3.4.7 | an undecided transaction's reservations: crash loser, failed commit | v3.4.0/workorder-cl-assertion-reservations-of-an-undecided-transaction.md |
| CM | branch-only | 2026-11-02 | 2026-11-02 | 2026-11-02 | - | - | - | a physical standby: the one log shipped and replayed without end | - |
| CK | closed | 2026-11-01 | 2026-10-31 | 2026-10-31 | 2026-11-01 | a59f9a2e | v3.4.7 | an assertion reservation's commit settle, removed | v3.4.0/workorder-ck-assertion-commit-settle.md |
| CJ | closed | 2026-11-01 | 2026-10-31 | 2026-10-31 | 2026-11-01 | 175deeac | v3.4.7 | wait events and ASH | v3.4.0/workorder-cj-wait-events-ash.md |
| CA | closed | 2026-10-31 | 2026-10-17 | 2026-10-17 | 2026-10-31 | 3f225096 | v3.4.7 | the advisory optimizer, in the background | v3.4.0/workorder-ca-background-advisory-optimizer.md |
| CI | closed | 2026-10-24 | 2026-10-23 | 2026-10-23 | 2026-10-24 | fb36e416 | v3.4.6 | an online index build: CREATE INDEX without the relation X | v3.4.0/workorder-ci-online-index-build.md |
| CG | closed | 2026-10-24 | 2026-10-21 | 2026-10-23 | 2026-10-24 | 0de51f22 | v3.4.6 | INSERT ... ON CONFLICT DO UPDATE: an exploratory concept check | v3.4.0/workorder-cg-on-conflict-do-update.md |
| BL | closed | 2026-10-22 | 2026-10-11 | 2026-10-12 | 2026-10-22 | 27e9d03a | v3.4.3 | no session is pinned: a session balancer and priority | v3.4.0/workorder-bl-session-balancer-priority-affinity.md |
| CF | closed | 2026-10-21 | 2026-10-21 | 2026-10-21 | 2026-10-21 | 2a1da9ac | v3.4.1 | Waystone's premise: measure, then remove, default off, or opt in | v3.4.0/workorder-cf-waystone-premise.md |
| CE | closed | 2026-10-20 | 2026-10-20 | 2026-10-20 | 2026-10-20 | 244b031c | v3.4.0 | streaming the KWP reply: a result leaves while its statement runs | v3.4.0/workorder-ce-streaming-reply.md |
| CB | closed | 2026-10-20 | 2026-10-18 | 2026-10-18 | 2026-10-20 | 65dc45c5 | v3.3.0 | a join planner: join order, build side, range bounds via a join key | v3.3.0/workorder-cb-join-planner.md |
| BZ | closed | 2026-10-20 | 2026-10-17 | 2026-10-17 | 2026-10-20 | b98271a9 | v3.4.0 | the heap redefined: a btree relation with no tuple key column | v3.4.0/workorder-bz-heap-hidden-key.md |
| BY | closed | 2026-10-20 | 2026-10-16 | 2026-10-16 | 2026-10-20 | b98271a9 | v3.4.0 | REINDEX, and a dropped index's pages reclaimed | v3.4.0/workorder-by-reindex-drop-index-reclaim.md |
| BV | closed | 2026-10-20 | 2026-10-14 | 2026-10-14 | 2026-10-20 | 2dc67c6d | v3.2.0 | Transition: a column's allowed state changes, row-local | v3.2.0/workorder-bv-transition-constraints.md |
| BR | closed | 2026-10-20 | 2026-10-12 | 2026-10-12 | 2026-10-20 | fe47814c | v3.1.0 | backup and restore: a volume snapshot and a base backup plus archive | v3.0.0/workorder-br-backup-restore.md |
| BO | closed | 2026-10-20 | 2026-10-11 | 2026-10-13 | 2026-10-20 | ff708dfb | v3.4.0 | four statistics relations, and SHOW as sugar over SELECT | v3.4.0/workorder-bo-sys-statistics-show-sugar.md |
| AV | closed-paper | 2026-10-20 | 2026-09-07 | 2026-09-07 | 2026-10-20 | e0dd4d04 | v3.4.0 | the deterministic two-core rig | v3.0.0/workorder-av-two-core-rig.md |
| AU | closed-paper | 2026-10-20 | 2026-09-05 | 2026-09-05 | 2026-10-20 | e0dd4d04 | v3.4.0 | ring retirement: the wake first, the transport last | v3.0.0/workorder-au-ring-retirement.md |
| AN | closed-paper | 2026-10-20 | 2026-09-03 | 2026-09-03 | 2026-10-20 | e0dd4d04 | v3.4.0 | the instance read view | v3.0.0/workorder-an-read-view.md |
| AL | closed-paper | 2026-10-20 | 2026-09-02 | 2026-09-02 | 2026-10-20 | e0dd4d04 | v3.4.0 | AR0 M0: the single WAL stream | v3.0.0/workorder-al-m0-single-wal.md |
| CD | closed | 2026-10-19 | 2026-10-19 | 2026-10-19 | 2026-10-19 | 420f584d | v3.4.0 | cleaning dropped columns: clean in place, then reuse their slots | v3.4.0/workorder-cd-dropped-column-cleaning.md |
| CC | closed | 2026-10-19 | 2026-10-18 | 2026-10-18 | 2026-10-19 | 8fbad5f7 | v3.3.0 | statistics and identifiers in the join planner | v3.3.0/workorder-cc-plan-statistics.md |
| AS | closed | 2026-10-17 | 2026-09-05 | 2026-09-05 | 2026-10-17 | ecf17cc3 | v3.1.0 | SUS-1: heap relations suspended (lifted by BZ) | v3.0.0/workorder-as-sus1-heap-suspended.md |
| BX | closed | 2026-10-16 | 2026-10-15 | 2026-10-15 | 2026-10-16 | 0479cb29 | v3.3.0 | UNIQUE: the unique index and the unique constraint | v3.3.0/workorder-bx-unique-index.md |
| BU | closed | 2026-10-15 | 2026-10-13 | 2026-10-13 | 2026-10-15 | 621b93da | v3.3.0 | the basic query surface: OR, NOT, lists, HAVING, outer joins, set ops | v3.3.0/workorder-bu-basic-query-surface.md |
| AQ | closed | 2026-10-15 | 2026-10-06 | 2026-10-06 | 2026-10-15 | 87d2893c | v3.3.0 | expression and predicate Cabins, expr_id, cover serving | v3.3.0/workorder-aq-expression-cabins.md |
| BW | closed | 2026-10-14 | 2026-10-14 | 2026-10-14 | 2026-10-14 | 3b5daa80 | v3.3.0 | instant ADD COLUMN / DROP COLUMN over reserved slots | v3.3.0/workorder-bw-instant-add-drop-column.md |
| BT | closed | 2026-10-13 | 2026-10-13 | 2026-10-13 | 2026-10-13 | 0807eaf1 | v3.2.0 | the rejected row's fixed cost in AcceptTupleAt | v3.2.0/workorder-bt-accept-tuple-row.md |
| BQ | closed | 2026-10-13 | 2026-10-12 | 2026-10-12 | 2026-10-13 | d0022b19 | v3.1.0 | the WAL segment roll: its latched hold measured and cut | v3.0.0/workorder-bq-wal-segment-roll.md |
| BP | closed | 2026-10-13 | 2026-10-12 | 2026-10-12 | 2026-10-13 | d0022b19 | v3.1.0 | what the per-core engine left | v3.0.0/workorder-bp-per-core-residue.md |
| BM | closed | 2026-10-13 | 2026-10-12 | 2026-10-13 | 2026-10-13 | ae4aca0f | v3.1.0 | the scan row kernel: a filter that rejects before it decodes | v3.0.0/workorder-bm-scan-row-kernel.md |
| BN | closed | 2026-10-11 | 2026-10-11 | 2026-10-11 | 2026-10-11 | 2f4f7c61 | v3.1.0 | the read and update paths: less work per statement and per row | v3.0.0/workorder-bn-opt-read-update-path.md |
| BK | closed | 2026-10-11 | 2026-10-11 | 2026-10-11 | 2026-10-11 | 8a0dd59a | v3.1.0 | a 48-bit Keystone id | v3.0.0/workorder-bk-keystone-48.md |
| BI | closed | 2026-10-11 | 2026-10-08 | 2026-10-11 | 2026-10-11 | ec827a19 | v3.1.0 | the checkpoint stops holding its reactor | v3.0.0/workorder-bi-checkpoint-off-the-reactor.md |
| BJ | closed | 2026-10-10 | 2026-10-10 | 2026-10-10 | 2026-10-10 | 683ba291 | v3.1.0 | expressions in UPDATE ... SET | v3.0.0/workorder-bj-expression-update.md |
| BA | closed | 2026-10-10 | 2026-10-02 | 2026-10-09 | 2026-10-10 | 836b9551 | v3.1.0 | parallelism against the PostgreSQL floor: twelve serialisation points | v3.0.0/workorder-ba-parallelism.md |
| BH | closed | 2026-10-08 | 2026-10-08 | 2026-10-08 | 2026-10-08 | 4015736d | v3.1.0 | PURGE: a deleted key freed, K1's one named exception | v3.0.0/workorder-bh-purge-key.md |
| BF | closed | 2026-10-08 | 2026-10-07 | 2026-10-07 | 2026-10-08 | 3e53df01 | v3.1.0 | DROP TABLE page reclamation | v3.0.0/workorder-bf-drop-table-page-reclaim.md |
| BB | closed | 2026-10-08 | 2026-10-06 | 2026-10-06 | 2026-10-08 | 1e3233a5 | v3.1.0 | the id fixed under the leaf it lands on | v3.0.0/workorder-bb-issue-under-the-leaf.md |
| BE | closed | 2026-10-07 | 2026-10-07 | 2026-10-07 | 2026-10-07 | e9ff9599 | v3.1.0 | a bounded buffer pool: the configured frames are a ceiling | v3.0.0/workorder-be-bounded-pool.md |
| BD | closed | 2026-10-07 | 2026-10-07 | 2026-10-07 | 2026-10-07 | bc144dbf | v3.1.0 | a named key lands where it sorts: leaves in key order by placement | v3.0.0/workorder-bd-sorted-leaf-named-keys.md |
| BC | closed | 2026-10-07 | 2026-10-07 | 2026-10-07 | 2026-10-07 | f37dd695 | v3.1.0 | WAL recycling: segments below the durable redo start removed | v3.0.0/workorder-bc-wal-recycling.md |
| AP | closed | 2026-10-02 | 2026-10-02 | 2026-10-02 | 2026-10-02 | 16ecf20a | v3.1.0 | fetch_id, rule 0' and the function catalog | v3.0.0/workorder-ap-function-catalog-fetch-id.md |
| AZ | closed | 2026-09-30 | 2026-09-30 | 2026-09-30 | 2026-09-30 | 8165bc25 | v3.1.0 | what AY carried: seven items, one letter | v3.0.0/workorder-az-ay-carry-forward.md |
| AY | closed | 2026-09-30 | 2026-09-29 | 2026-09-29 | 2026-09-30 | 9a0525db | v3.1.0 | the following letter: D9(a), D7's last gate, what AT and AX left | v3.0.0/workorder-ay-following-letter.md |
| AX | closed | 2026-09-29 | 2026-09-08 | 2026-09-08 | 2026-09-29 | e52ba9be | v3.1.0 | the instance in-flight publication | v3.0.0/workorder-ax-inflight-publication.md |
| AT | closed | 2026-09-28 | 2026-09-09 | 2026-09-09 | 2026-09-28 | 8627f0d0 | v3.1.0 | AR0 M3: Uniformity | v3.0.0/workorder-at-m3-uniformity.md |
| AT | closed | 2026-09-28 | 2026-09-26 | 2026-09-26 | 2026-09-28 | 8627f0d0 | v3.1.0 | AT close, an AT order: what AR0-5 left open | v3.0.0/workorder-at-close-ar0-5-left-open.md |
| AO | closed | 2026-09-09 | 2026-09-03 | 2026-09-04 | 2026-09-09 | df8cc5f1 | v3.1.0 | AR0 M2: the lock family | v3.0.0/workorder-ao-m2-lock-family.md |
| AW | closed | 2026-09-08 | 2026-09-06 | 2026-09-06 | 2026-09-08 | 0e1ed85c | v3.1.0 | M1 close and the read-view cutover | v3.0.0/workorder-aw-m1-close.md |
| AM | closed | 2026-09-08 | 2026-09-03 | 2026-09-03 | 2026-09-08 | 0e1ed85c | v3.1.0 | AR0 M1: the shared buffer pool, page latches, scalar page LSN | v3.0.0/workorder-am-m1-shared-pool.md |
| AM | closed | 2026-09-06 | 2026-09-06 | 2026-09-06 | 2026-09-06 | 15a57c2d | v3.1.0 | AM-S2-P, an AM order: the scan ring of c7c3a67 ported onto main | v3.0.0/workorder-am-s2-p-scan-ring-port.md |
