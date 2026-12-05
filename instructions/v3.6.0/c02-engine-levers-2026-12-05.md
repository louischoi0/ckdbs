# C02's engine-side levers: what would raise NOPM by 40 % with no score penalty - a research record, 2026-12-05

2026-12-05 05:37 UTC

**This file decides nothing and licenses no code.** It records a read-only
research run: what was asked, what was read, what the agents returned and
what a verifier left standing. Every gain in it is an estimate; **nothing
was built, run or measured by the research.** Every lever that touches a
spec rule, a marked decision or an open order names it and leaves it to the
operator (§10). It is not a work order and takes no `<CATEGORY>-<LL>-<NNN>`
id: its name is date-based (`instructions/README.md`, "Where a document
goes", rule 4, "any other document"). **The name, and the placement - this
report under `instructions/v3.6.0/`, the raw material under
`bench/v3.6.12/archive/c02-engine-levers-2026-12-05/` - are CLA's choice and
the operator's to change.**

The operator's words, given in Korean in an interactive Claude Code session
on 2026-12-05 and rendered here `[operator]`:

1. *"Now that the engine is at 3.6.12, db perf has dropped from 87K to 55K
   against 3.6.10."*
2. *"Deep research on ways to raise the current NOPM to its maximum (without
   taking a penalty); target = +40 % or more over the existing figure."*
3. *"Not the driver - from the engine's side only."*
4. *"First push every document, before the commit-path verification; then
   run the composition again."*

Written by CLA on worktree `c02-engine-levers-report` from `c2581e94d`
(`origin/dev`, `v3.6.11-70-gc2581e94d`), documents only. The engine source
was read on the detached worktree `c02-engine-research` at `90716c791`
(`v3.6.12`); every `path:line` below is at that commit unless a line says
otherwise. The data is the perf archive's case `DBC-C02-ICR-KDS-0015`
(revision 2, the `v3.6.12` binary), run directory
`~/bench-runs/dpa/runs/20261204-215506/`, archive repository
`db-perf-archive` at `c59c530`. No `raft-marks-2026-12-05.md` exists in the
tree at `c2581e94d`: the four sentences above are recorded here only.

Tags: `[operator]` the operator's word; `[source-read]` read in the tree,
with `path:line`; `[measured]` read from a file of the run or the archive,
named beside it - measured by the case, not by this research; `[derived]`
arithmetic over figures quoted here; `[design]` CLA's, unbuilt; `[assumed]`
unverified; `[quiet-wrong]` a change in which a wrong choice gives a wrong
answer with no error. An estimate is a range, low / high, and is the
verifier's where a verifier corrected an investigator; the investigator's
range is then named as superseded.

## 0. The reading

**A penalty-free +40 % is not shown reachable from the engine's side: settings and local code do not reach it, and with structural code plus decisions that are the operator's it is uncertain.** `[derived]`, `compose-four-areas.json`: four areas of six, nothing built or run.

| package | NOPM gain low / high | mid | penalty-free part | reaches +40 % |
|---|---|---|---|---|
| A - settings only | +2.0 % / +19.1 % | +9.6 to +10.1 % | none: Delivery's rt90 fails in every rep | no |
| B - A + local code | +3.9 % / +30.8 % | +15.7 to +16.9 % | about +4 to +15 % | no |
| C - B + structural code and spec decisions | +12.1 % / +74.0 % | +34.5 to +36.8 % | ends near +35 % to +60 % | uncertain |
| D - C + a format event | as C | as C | as C | uncertain |

- **Two levers a penalty-free +40 % cannot do without, both the operator's:** HOT-1, a `CALL` claiming its parameter-keyed rows at its head (`docs/spec/txn.md` §5, `docs/spec/template.md:207-208`, `:232-233`), and DLV-1 or DLV-2, an emptied leaf bypassed or unlinked (TXN-AA-002-Q3 (b) and TXN-AA-002-R6, the operator's own mark).
- **The binding constraint is the commit wait:** 2.51 ms of the 5.25 ms cycle (48 %), which no non-device lever touches; every hot-row, latch, Delivery and log-level lever of C together reaches +9.6 to +28.4 % (mid +18.0 to +19.5 %), and +40 % then needs a net device term of 0.31 to 1.11 ms against a verified 0.10 to 0.85 ms.
- **The cheapest decisive measurement is a setting:** `checkpoint_interval_ms` at 15,000 and 30,000 on C02, three reps each (CKPT-1); it reads whether the commit wait follows the device's bytes (§10.2, a proposal only).
- **What is missing:** the commit path's own levers carry no verdict in this record (§5; their verdicts arrived after it was begun and are in the archive only) and the reactor's verified levers are outside the packages (§4.5); a composition over six areas is owed (§1.3).
- **The premise of sentence 1 is not shown:** the 55K reading was a 10 s + 30 s smoke; the case's three reps read 85,757 / 86,714 / 84,435 NOPM (§1.1).

## 1. What was asked, what was read, how

### 1.1 The four sentences, and CLA's finding on the first

Sentences 2 and 3 are the research's frame: engine code, engine design and
`kds.conf` settings; no driver, harness or scenario change. Sentence 4 is
why this file exists before the commit path is verified.

**Finding on sentence 1: no regression is shown.** The 55K reading was the
48,008 NOPM of a smoke of 10 s ramp + 30 s window, run
`20261204-215403-smoke` (`v3.6.12`) `[measured]`. `v3.6.10`'s own smokes of
that length read 45,750 (`20261204-063106-smoke`) and 66,884
(`20261204-001605-smoke`) `[measured]`. The case's three reps of 120 s +
600 s read 85,757 / 86,714 / 84,435 NOPM `[measured]`, against 82,632 to
88,940 for the configuration `KDS-0013` as the session stated it. Each
figure was re-read for this file in `~/bench-runs/dpa/runs/*/run.json` and
`*/rep1/driver.json`, with one remark: 88,940 is a 45 s + 210 s run of the
`v3.6.10` binary (`20261204-063531-smoke`), and 82,632 is a 45 s + 210 s run
of configuration `KDS-0013` whose binary is
`~/bench-runs/key-aa-001-s6/run/kds_server.base`
(`20261204-204646-smoke`), not the `v3.6.10` release binary. The published
case `DBC-C02-ICR-KDS-0013` (`v3.6.10`, 120 s + 600 s) reads 89,496 /
87,866 / 85,710 in its revision 1 and 86,983 / 85,376 / 88,605 in its
revision 2 `[measured]`, `db-perf-archive` at `c59c530`,
`cases/DBC-C02-ICR-KDS-0013/r{1,2}/case.json`. On either range the
`v3.6.12` reps sit inside or just under `v3.6.10`'s.

### 1.2 What was read

- **The engine** on `c02-engine-research` at `90716c791` (`v3.6.12`):
  `src/`, `include/`, `docs/spec/`, `docs/rules/`,
  `docs/inflight/known-gaps.md`, `instructions/`, `bench/`,
  `kds.conf.sample`.
- **The case** `DBC-C02-ICR-KDS-0015`, revision 2: reps 1 and 2 of run
  `20261204-215506`, rep 3 remeasured on the operator's decision, each
  with `driver.json`, `collect.json`, `settings.json`, `host_load.json`,
  `checks.json` and `engine.log`; and the first rep 3, kept as
  `rep3.set-aside-oracle-io`, which the operator set aside because another
  container did unguarded I/O on the device. **The set-aside rep is not a
  rep of the case and is in no baseline figure**; it is used as a
  slow-device experiment under the same binary.
- **The archive** `db-perf-archive` at `c59c530`: `registry/score.json`,
  `lib/score.mjs`, `scenarios/C02.json`, `configs/KDS-0015.json`, the
  harness `harness/oltpc/src/*.rs`, and the cases `DBC-C02-ICR-PGS-0004`
  (PostgreSQL) and `DBC-C02-ICR-KDS-0011`, `-0012`, `-0013`.
- **For this file**, CLA re-read `registry/score.json`, `lib/score.mjs`,
  the four reps' `driver.json`, the archive's `case.json` files named in
  §1.1 and §2, and `docs/spec/template.md` at `90716c791` (§8, last row).
  Every other figure is quoted from the agents' outputs in the archive
  directory (§11) and was not recomputed for this file.

### 1.3 How the research ran

A multi-agent workflow in the interactive session, read-only by its task
frame (no build, no server, no benchmark, no test, no file changed in any
repository or run directory); the three workflow scripts as run are in the
archive (`workflow/`).

1. **Six areas, each one investigator agent and then one adversarial
   verifier**: commit-path, device-write-load, hot-row, latches,
   reactor-cpu, delivery. A verifier was told to refute: to open every
   cited `path:line`, recompute every figure from the reps, look for double
   counting and for prior work that already decided the matter. Then **one
   composition agent**.
2. **Two investigators were stopped by the API's safeguards** about 20
   minutes in - a classifier reading `reasoning_extraction` - those of
   commit-path (request id `req_011ChhxiNVpumYEeTDNf7ifb`) and reactor-cpu
   (`req_011ChhxYDL94rNe3FtNZQo2U`). Both were run again
   (`workflow/c02-engine-levers-rerun.js`, which also had each investigator
   keep running notes). **reactor-cpu completed and was verified.
   commit-path was stopped again** (`req_011ChhzJtzww4DAcwezySqh5`).
3. **The commit path's running notes survive**
   (`commit-path.investigator-notes.md`): measured and source-read facts.
   Two verifiers were then started on those notes and on five levers the
   coordinator drew from them (`workflow/c02-commit-verify.js`). **Their
   verdicts arrived after this file was begun and nothing of theirs is in
   it or in the composition**: §5 gives the notes as the investigator left
   them and the levers as given. The verdicts are in the archive with the
   coordinator's addendum (`commit-path.verdict-evidence.json`,
   `commit-path.verdict-correctness.json`,
   `commit-path.verdicts-ADDENDUM.md`), left there for the six-area
   composition on the operator's sentence 4.
4. **So the composition covers four areas**: device-write-load, hot-row,
   latches, delivery (`compose-four-areas.json`, written 2026-12-05
   05:16 UTC). reactor-cpu's verified levers are reported beside it (§4.5)
   and are **not inside its packages**. The commit path enters the
   composition only through the device-write-load area's levers (CKPT-1,
   LOG-1, BODY-1, REC-1 and the others). **A composition over all six
   areas is to be run after the commit-path verification**, on the
   operator's sentence 4; it will be a later file or a dated note appended
   to this one.
5. **The first copy of the task frame carried figures the verifiers
   corrected** (commits a sync, the "device mean write time" read as a log
   sync, the latch wait a transaction, CPU a call). §3.3 lists them.
6. **The agents shared one scratch directory**, and one script was
   overwritten by another agent's file of the same name (`sim.py`,
   reported by the hot-row investigator, which rebuilt its model under a
   subdirectory and quotes only that). The scripts in the archive are as
   they stood when copied.

## 2. The cell, the score and today's penalties

**The cell** `[source-read]`, `scenarios/C02.json`, `configs/KDS-0015.json`
and the case's `settings_non_default`: OLTP-C (TPC-C shaped), 1 warehouse,
16 terminals closed-loop with no think time, 4 deferred-Delivery workers,
mix NewOrder 45 / Payment 43 / OrderStatus 4 / Delivery 4 / StockLevel 4,
120 s ramp + 600 s window, 3 reps. KDS: `cores = 8` with the reactors on
P-cores 0-7, `durability = group`, `buffer_pool_frames = 131072`,
`checkpoint_interval_ms = 5000`, `disk_queue = ring`,
`inline_cell_width = 64`; the driver on E-cores 8-11 in mode "templates
mixed". One NVMe holds the data file and the log.

**The score** `[source-read]`, `registry/score.json` and `lib/score.mjs`:

    score = median over the reps of TPS  x  product over penalties of max(0, 1 - cost x amount)

TPS is every committed transaction over the window (`lib/score.mjs:11`). The
weights are recorded there as CLA's first weights, `[design]`, 2026-12-01.

| penalty | amount | cost |
|---|---|---|
| failed after retries | per 10,000 commits, the reps' median | 0.02 |
| deadlock | per 10,000 commits, the reps' median | 0.01 |
| other aborts (serialization, lock timeout, error) | per 10,000 commits, the reps' median | 0.002 |
| rep-to-rep spread | each point of NOPM's CV above 5 % | 0.01 |
| 90th-percentile response limit exceeded | each transaction type **for which any rep fails** (`lib/score.mjs:19`) | 0.10 |

A case with a broken consistency condition in any rep has no score. The
90th-percentile limits are 80 s for Delivery, 20 s for StockLevel and 5 s
for the others (`rt90_limit_ms` in the case).

**The reps** `[measured]`, each rep's `driver.json`; the last three rows
from `compose-four-areas.json` and `hot-row.verdict.json`:

| | rep 1 | rep 2 | rep 3 | set-aside (not a rep) |
|---|---|---|---|---|
| NOPM | 85,757 | 86,714 | 84,435 | 73,165 |
| commits in the window | 1,890,177 | 1,912,465 | 1,862,758 | 1,619,898 |
| TPS | 3,150.3 | 3,187.4 | 3,104.6 | 2,699.8 |
| Deliveries completed / queued | 62,475 / 76,426 = 0.817 | 62,329 / 77,319 = 0.806 | 59,987 / 75,100 = 0.799 | 57,886 / 65,127 = 0.889 |
| Delivery p90, limit 80 s | 86.4 s, fails | 87.9 s, fails | 75.8 s, passes | 37.9 s, passes |
| serialization aborts | 40 | 64 | 63 | 37 |
| deadlocks, lock timeouts, failed | 0 | 0 | 0 | 0 |
| commit wait a writing commit | 2,879 µs | 2,750 µs | 3,017 µs | 4,071 µs |
| mean device sync (`commit_wait_spans`) | 317.3 µs | 305.4 µs | 329.7 µs | 473.6 µs |
| `oc_warehouse` wait a Payment | 2.515 ms | 2.598 ms | 2.453 ms | 2.149 ms |

**Today's score: 3,150.3 TPS x 0.90 x 0.9993 = 2,833.4** `[derived]`,
recomputed for this file from the three `driver.json` files. **The factor
carried is Delivery's rt90**: reps 1 and 2 fail, and `lib/score.mjs:19`
counts a type once when any rep fails, so rep 3's pass changes nothing. The
abort factor is 0.9993 (0.335 serialization aborts per 10,000 commits at
the median). NOPM's CV is 1.34 % by the sample formula
(`compose-four-areas.json`; the case's own analysis reads 1.1 %): under the
5 % line, no factor. Deadlocks and failed transactions are 0.

**"Without a score penalty" is read here as: Delivery passes rt90 in all
three reps**, the abort factor does not fall, and no new factor appears
`[design]` - CLA's reading of sentence 2. A higher NOPM adds no new factor
to a case that already carries x0.90, but it deepens the breach
(`compose-four-areas.json`, contradictions).

**The target** `[derived]`: +40 % over rep 1's 85,757 is 120,059 NOPM, a
cycle of 5.25 ms cut to 3.75 ms or less (1.50 ms), with about 178
Deliveries a second queued against the 100 to 104 a second completed today.

## 3. Where a terminal transaction's 5.25 ms goes

### 3.1 The cycle

The composition's model `[derived]`: a closed loop of 16 terminals with no
think time and a fixed mix (NewOrder 0.469, Payment 0.4475, OrderStatus +
StockLevel 0.083 of terminal transactions), so the NOPM gain is `T0 / T -
1`. Base: rep 1, the median-NOPM rep. `T0 = 16 x 600 s / 1,827,702 =
5.2525 ms` `[measured + derived]`, rep 1's `collect.json`, end minus start.

| part of the cycle | ms | of 16 terminals | how read |
|---|---|---|---|
| commit wait | 2.51 (2.45 to 2.57) | 7.6 | `commit.wal_flush` 5,109.7 s less 410 to 625 s taken as the Delivery workers' |
| `oc_warehouse` row wait | 1.125 | 3.43 | 2.515 ms a Payment x 0.4475 |
| `oc_district` row wait | 0.294 | 0.90 | 537.9 s over the terminal transactions |
| latch wait | 0.25 (0.19 to 0.30) | 0.76 | the latch verifier's burst correction |
| the rest: CPU, run queue, round trips | 1.07 | 3.3 | by subtraction |

### 3.2 The five responses the model rests on

Each is read from the four runs `[measured]`, `compose-four-areas.json`.

1. **The hot-row wait is proportional to the Payment rate.** `oc_warehouse`
   wait a Payment over the Payment rate reads 1.845 / 1.880 / 1.819 / 1.840
   ms per Payment-per-ms in rep 1 / rep 2 / rep 3 / set-aside (2.515,
   2.598, 2.453, 2.149 ms at 1,363, 1,382, 1,348, 1,168 Payments a second):
   elasticity 1.0. The district wait's elasticity is 0.28. The queue models
   (the investigator's simulation, the verifier's MVA, an M/G/1 at
   utilisation 0.65) predict -32 to -37 % for the set-aside rep against
   -14.6 % measured; an elasticity of 2.2 is kept as a sensitivity and sets
   the package lows.
2. **Pass-through.** A direct cut of `d` ms returns `0.80 d` of cycle at
   elasticity 1 (`0.65 d` at 2.2). Check on the set-aside rep: +1.186 ms
   of commit wait a terminal transaction gives 6.234 ms in the model
   (6.132 with the measured -0.12 ms of other time) against 6.146 measured.
3. **The commit wait follows the sync-time distribution, not the commit
   rate.** A writing commit waits 2,879 / 2,750 / 3,017 / 4,071 µs against
   a mean device sync of 317.3 / 305.4 / 329.7 / 473.6 µs: a ratio of 9.07
   / 9.01 / 9.15 / 8.60. A commit waits 1.76 syncs (27 % one, 70 % two, 3 %
   three); `w3_sync_wait` 1,775 + `w4_sync` 965 + `w5_resume` 122 µs; the
   writer is inside `fdatasync` 80.5 % of the window (88 % in the set-aside
   rep); 3.6 % of syncs run beside a data-file sync at 1.82 ms, 5.7 times
   the mean. Commits a sync are 1.24 (1.46 set-aside), the rate times the
   sync interval, so batching absorbs rate: the model takes the commit wait
   as independent of throughput. PostgreSQL's flush interval on this device
   (394 -> 330 µs) is then 0.35 ms of cycle, +7 %.
4. **The warehouse row as a single server.** One grant every 733.6 µs at
   1,363 Payments a second. Hold = own work 240 to 380 µs (`[assumed]`
   split of `CALL`'s 667 µs) + the district wait inside the hold 237 to
   289 µs = 477 to 669 µs: utilisation 0.65 to 0.91 today; a Payment-rate
   bound of 1,495 to 2,096 a second = NOPM +9.7 % to +53.8 %. +40 % is
   1,908 Payments a second: a hold of 524 µs or less at utilisation 1, 445
   µs or less at 0.85. Cross-check `[measured]`, `tps_1s`: the best 5 s
   windows of reps 1 to 3 read 5,168 to 5,464 tps = 2,244 to 2,368
   Payments a second, so hold plus hand-off was 422 to 446 µs or less
   there: **the hold depends on the device's state.**
5. **Delivery is a serial pipeline.** Four workers, serial on the queue's
   head: ms a Delivery = `10 w + K`, `K` = 3.44 / 3.57 / 4.34 ms, `w` =
   2.00 to 2.25 µs x the emptied leaves of a district. Queued 127.4 / 128.9
   / 125.2 a second = 4.18 % of the terminal rate; capacity falls from
   about 165 a second to 71 to 80 inside the window. The composition's
   fluid FIFO model reads completed / queued 0.813 / 0.802 / 0.782 and p90
   88 / 93 / 97 s against 0.817 / 0.806 / 0.799 and 86.4 / 87.9 / 75.8 s
   measured, and the set-aside rep out of sample at 0.884 / 40 s against
   0.889 / 37.9 s.

### 3.3 Corrections to the first task frame

The frame the agents were given (`workflow/c02-engine-levers.js`, "What was
already measured") was CLA's first reading of the reps. What the
investigators and verifiers corrected, and what the composition used:

| the frame said | corrected to | source |
|---|---|---|
| "about 1.4 commits a releasing sync" | 1.24 commits and 1.165 commit waits a writer sync in rep 1 (1.15, 1.18; 1.37 set-aside); 1.45 is `wal_mean_group_batch`, one core's view | `device-write-load.findings.json`, `.verdict.json` |
| "device mean write time 3.27 ms", beside the log's sync | the block layer's `write_ms / writes` over 4,751,528 writes with 26.5 requests queued: queued bulk writeback. A log sync averages 317 µs (`commit_wait_spans`), at most 0.394 ms (600 s / 1,522,723) | the same |
| `collect.json`'s `flush_ms` read as a time | the harness stores the flush count there and the discard time under `flushes` (`harness/oltpc/src/collect.rs:113-114`); no flush duration is collected | the same |
| the device account: log 20.0 GB, checkpoint 2.34 M pages | 27.5 GB of the 66.68 GB was unexplained: 20.00 GB is the next-segment bodies (298 rolls x 64 MiB) and 7.50 GB a residue; the 2.34 M pages are 1,977,741 by the runs' steps and at least 359,196 by the publish | the same |
| commit wait 2.64 ms a terminal transaction | 2.51 ms (2.45 to 2.57) once the Delivery workers' share is taken out | `compose-four-areas.json` |
| lock wait 1.43 ms | 1.42 ms: warehouse 1.125 + district 0.294 | `hot-row.findings.json` |
| latch waits 0.37 ms a terminal transaction | 0.25 ms (0.19 to 0.30): 0.37 divides instance-wide waits by terminal transactions (the investigator's 0.19 to 0.21 superseded) | `latches.verdict.json` |
| "`CALL` 667 µs CPU each" | `cpu_us` is ON_CPU, wall time inside polls with latch sleeps in it (`docs/spec/sys-views.md:367-369`): 1,904.0 s ON_CPU against 1,622.8 s of process CPU in rep 1, so it overstates CPU by about 17 % and is not disjoint from the latch waits | `latches.verdict.json`, `reactor-cpu.findings.json` |
| "the rest about 0.8 ms" | 1.07 ms in the composition's model; it holds the page latch's spin and yield and the unlockers' `FUTEX_WAKE`, which no wait counter holds | `compose-four-areas.json`, `latches.findings.json` |
| NewOrder and Payment are one `CALL` each | 9.1 % of NewOrders (78,062 of 857,567, the 15-line ones) are explicit `BEGIN ... COMMIT` transactions of 68 client statements, a template taking 16 parameters | `hot-row.findings.json`, `reactor-cpu.findings.json` |
| a refused `CALL` re-runs "from its first byte" | no: the call keeps its transaction, parses and bindings and re-dispatches only the refused body statement (`src/server/command_dispatcher.cpp:4686-4691`, `:4868-4872`) | `hot-row.findings.json` |
| serialization aborts "37 to 64 a rep" | 40 / 64 / 63; 37 is the set-aside rep's | `hot-row.findings.json` |
| Delivery queued 122 a second | 127.4 / 128.9 / 125.2 a second; completed 104.1 / 103.9 / 100.0 | `latches.verdict.json` |
| "two reps fail rt90, one passes by 4 s" | the score counts a type once if any rep fails: the case already carries x0.90 | all five verdicts |
| "`COMMIT` (3.2 ms)" as Delivery's | 3.18 ms is the mean of all 292,111 explicit `COMMIT`s, 152,277 of them read-only; a writing explicit commit averages 5.9 to 6.65 ms (5.45 ms by the reactor verifier's split) against about 2.6 ms inside a `CALL` | `delivery.findings.json`, `reactor-cpu.verdict.json` |
| "Delivery: 38.4 ms each" | the workers' time a completed Delivery (4 x 600 s / 62,475); the serialized cycle is 9.6 ms on average | `delivery.findings.json` |
| "38 visibility lookups a transaction" | 39.5 (72,141,334 / 1,827,702) | `latches.findings.json` |
| TXN-AA-001-S0's premise that `Reclaim` runs "a few times a second" | about 872,000 passes a window, 1,450 a second, at `v3.6.12` | `latches.verdict.json` |
| "`w5_resume` 119 µs" | the answering core's in rep 1 (26,708,657 µs / 224,436); over every core 121.9 / 123.7 / 119.1 µs | `hot-row.verdict.json`, `reactor-cpu.verdict.json` |
| one-core counters "about 1/8 of the instance" | in reps 1 and 2 the start and end snapshots were answered by different cores; the x8 scaling is good to about 6 % | `device-write-load.findings.json`, `.verdict.json` |

## 4. The levers by area

Each table's figures are the cut of the 5.25 ms cycle, low / high in ms,
standalone at today's operating point; "superseded" is the investigator's
range where the verifier changed it. A paragraph follows for each lever
whose verified high is 0.1 ms or more, or that a penalty-free result needs.
Every `path:line` is on `c02-engine-research` at `90716c791`. **The levers
of one area act on the same headroom and are not additive**; §6 combines
them.

### 4.1 device-write-load

`[measured]`, rep 1, reproduced by the verifier to the digit: the engine
put 66.68 GB on the device in the window, 111.1 MB/s, 35.3 KB a
transaction over 1,890,177 commits - log records 20.04 GB, next-segment
bodies 20.00 GB, checkpoint page writes 19.14 GB, a residue of 7.50 GB.
**The investigator's central `[assumed]` - the slow state is the device
bound by bytes, so throughput scales with 1 / bytes a transaction - is what
the verifier weakened**: a slow checkpoint run is 66 to 71 % log park, the
slow state is in place before the slow run starts (2,906 to 3,018 tps in
the second before it against 4,105 to 4,214 before a fast one), the drive
carried 137 to 168 MB/s under `DBC-C01-ICR-PGS-0002`, and across the four
runs the device completed the same number of flushes (1,488,481 to
1,556,982 in 600 s) while its bytes went from 109 to 120 MB/s. The area's
ceiling is 0.8 to 1.2 ms by the verifier (1.3 to 1.7 ms superseded), with
0.82 ms - PostgreSQL's flush rate on this device, +18.6 % - as the upper
bound for the whole area; the composition caps the device term at 0.85 ms.
Nothing in the area raises Delivery's rate.

| id | title | kind | verdict | verified low / high | superseded | needs decided | risk |
|---|---|---|---|---|---|---|---|
| CKPT-1 | `checkpoint_interval_ms` 5,000 -> 15,000 or 30,000 for the cell | setting | weakened | 0.10 / 0.85 | 0.25 / 1.3 | WAL-AD-001-Q4 and WAL-AD-001-Q3; a new archive config id | replay range 270 s at 30 s; the mount unmeasured at 8 cores |
| BODY-1 | the next segment's body by `FALLOC_FL_WRITE_ZEROES`, not 64 MiB of written zeros | code-local | weakened | 0 / 0.6 | 0.05 / 1.0 | `docs/spec/wal.md` §4.1; the body line the operator ended on 2026-12-04 | `[quiet-wrong]` against a device that breaks its write-zeroes contract |
| CKPT-2 | the cadence run's publish writes only pages with recLSN below `begin_lsn_` and unlogged classes | code-structural | weakened | 0 / 0.25 | 0.05 / 0.4 | `docs/spec/wal.md` §11 step 3 (BI-Q5 (a)), `docs/spec/page.md` §5 | `[quiet-wrong]`: an anchor ahead of a page not on the device |
| CKPT-3 | the replay range decoupled from the core count | code-structural | weakened | 0 / 0 | 0 / 0 | AT-S8, DH-Q10 (a), BI-Q7 (a), `docs/spec/wal.md` §11 | `[quiet-wrong]` in four places; it only lowers CKPT-1's price |
| LOG-1 | the log written direct and write-through (WAL-AA-001) | code-structural | weakened | 0 / 0.8 | 0 / 1.0 | WAL-AA-001-Q0; the I/O backend decision of `docs/spec/wal.md` §2 | WAL-AA-001-Q6 `[quiet-wrong]`; a FUA write may cost as much as a flush |
| REC-1 | an update's record as the bytes it changed (WAL-AC-001) | format-event | weakened | 0 / 0.3 | 0.05 / 0.45 | WAL-AC-001-Q0, WAL-AC-001-Q8 to WAL-AC-001-Q10 | `[quiet-wrong]` on redo and undo halves; older builds refuse the log |
| SPLIT-1 | a mid-chain leaf cut at the insertion point (BTREE-AA-002, form C2 only) | code-local | weakened | 0 / 0.15 | 0.02 / 0.2 | BTREE-AA-002-Q0, BTREE-AA-002-Q1, BTREE-AA-002-Q3 | BTREE-AA-002-Q3 is `[quiet-wrong]` in its order |
| LOGLVL-1 | `log_level = error` for the cell | setting | confirmed | 0.005 / 0.03 | - | none for the setting | the case loses every WARN line |

**CKPT-1.** `[source-read]` One cadence run a `checkpoint_interval_ms` for
the instance, the cores in turn (`docs/spec/wal.md:156`,
`kds.conf.sample:236-248`, parsed at `src/server/expeditor.cpp:346-352`);
every writeback copy sets `owes_image`
(`src/storage/device_page_store.cpp:2281`) and the page's next write fetch
logs a packed image (`:2847-2916`). `[measured]` 120 runs in the window;
2,003,810 images, 7.83 GB, 39.1 % of the log, against 2,336,937 copies; the
hot set (`oc_stock`'s 4,762 leaves, `oc_customer`'s 3,000) is re-dirtied
inside one 5 s interval, so every run rewrites it. **The byte fall is
solid**: at 30 s copies fall about 66 %, images about 75 %, device bytes
from 35.3 to about 22.5 KB a transaction, -36 % `[derived]` (the
investigator's -69 %, -81 % and -39 % superseded: order-line leaves that
Delivery re-dirties do not fall with the interval). **The mapping to the
cycle is the weak part.** Low 0.10 ms: what a longer interval removes for
certain is the stall second at a slow run's end, 5.8 to 6.3 % of the
window, 0.2 ms at 30 s, halved for the unknown stall of a 29,000-page run.
High 0.85 ms: PostgreSQL's flush rate at 23 to 24 KB a transaction (3,011
to 3,042 a second against KDS's 2,538) bounds what a 22.5 KB KDS could
gain. The composition's own reading of the high end: it needs the commit
wait down 1.06 ms (-42 %), while parity with PostgreSQL's sync interval is
0.35 ms (+7 %). **Risk: none to data** - the image is still owed after
every copy. **Price**: a replay range of (cores + 1) x interval = 270 s of
load at 30 s (135 s at 15 s) against about 45 s; Estimate: log kept 7.8 GB
at 30 s and 4.2 GB at 15 s against 1.3 to 1.8 GB, mount after a kill 9 to
10 s at 30 s and 4.5 s at 15 s against about 1.2 s (basis: 0.3 s a million
records from scenario 5 at 1 and 4 cores; confidence: low). The verifier
added: at 30 s the dirty table passes `CHECKPOINT_BEGIN`'s cut of about
23,000 entries on every run (`docs/spec/wal.md` §11 step 1), a path rare
today; and after each mount the anchor holds for 8 periods = 240 s
(`src/server/superblock_checkpoint_anchor.cpp:23-31`). Penalty: NewOrder's
and Payment's p99.9 (354 to 363 ms) may rise; Delivery's breach deepens
with every NewOrder gained. **Prior work**: WAL-AD-001 closed 2026-12-04;
WAL-AD-001-S1 measured 30 s in scenario 5 at 1 and 4 cores in 45 s cells
(83 to 85 % of image bytes off, nothing a commit pays moved)
(`bench/v3.6.9/results-wal-ad-001-s1-v3.6.9-3-gd00c1f838.md`). It neither
refutes nor supports the lever for C02. "Keep 5,000 ms" (WAL-AD-001-Q4) is
CLA's proposal under auto gate, not the operator's word
(`raft-marks-2026-12-04.md` §7); WAL-AD-001-Q3 left no mount bar.

**BODY-1.** `[source-read]` Past half a segment the stream asks for the next
body (`src/wal/stream.cpp:549-557`); the preparer thread builds it with
`posix_fallocate` (`src/wal/file_log_device.cpp:99-109`) and 64 writes of
1 MiB and an `fsync` (`:137-165`, called at `:394-411`), so that the commit
path never writes into an unwritten extent
(`include/kds/wal/file_log_device.hpp:27-33`). `[measured]` 298 rolls, every
body built ahead: 20.00 GB, 30 % of device bytes, as much as the log.
`[design]` `fallocate(FALLOC_FL_WRITE_ZEROES)` first, today's path as the
fallback on `EOPNOTSUPP`, `EINVAL` or `ENOSYS`, and a read-back of the body
off every append path. `[measured]`, the host read-only: the uapi header
defines the flag (`/usr/include/linux/falloc.h:96`), `nvme0n1` and `dm-0`
report `write_zeroes_unmap_max_hw_bytes = 1048576`, kernel 7.3.6, xfs with
reflink. **Low 0**: whether this xfs accepts the flag and returns written
extents is unprobed, and two of three prior A/Bs of a body-less log read no
rate change (WAL-AB-004-S1, GF-S1; 30 to 45 s cells on a rested drive; only
GE-S3 read +56 % at 8 cores, inside a pass KG-509 calls device-affected).
**High 0.6** because the span fall with no body was measured twice at 8
cores (56.8 %, and 64 to 79 % of `w3_sync_wait` + `w4_sync`). **Risk**:
`[quiet-wrong]` if the device returns nonzero bytes from a range it
acknowledged zeroed - the reader accepts a record on its length, an unkeyed
CRC32C and `lsn == position` (`instructions/v3.6.0/gf-s2-proof.md`, the
ninth lemma). If the extents come back unwritten, every commit-path sync
carries an extent conversion (DG-S0: a commit's median +76 to 94 %). The
read-back guard reads 64 MiB a roll; the first write to a deallocated block
is unmeasured on this drive; a block-level copy of a segment is a case to
name. **Prior work and decision**: this is DG's P5
(`instructions/v3.4.0/workorder-dg-wal-segment-body.md:265-269`), never
measured; it is not the recycled body or the pool, which were built, read
inside the spread and deleted. **The operator ended the body line on
2026-12-04** (`raft-marks-2026-12-04.md` §5, §6): reopening it is the
operator's.

**CKPT-2.** `[source-read]` After `CHECKPOINT_END` the run collects every
page dirty at that moment and writes all of it
(`src/wal/checkpointer.cpp:721-746`, counted at `:929`), as
`docs/spec/wal.md` §11 step 3 states. `[measured]` by subtraction the
publish wrote 359,196 / 333,983 / 352,906 pages a rep. `[design]` the
publish writes (a) dirty pages whose recLSN is below this run's
`begin_lsn_` and (b) dirty pages of unlogged classes and recLSN 0. 0 to
0.25 ms: the split is a subtraction, not a count, the publish's share of
images and of the end-of-run stall is unmeasured, and the lever is worth
one sixth of that once CKPT-1 is at 30 s. **Risk** `[quiet-wrong]`: an
anchor whose redo start stands for a page not on the device loses a
committed change at the next crash; rule (b) must name the unlogged
classes by the registry `ImagedClass` reads
(`src/storage/device_page_store.cpp:2922-2930`), not by page type, and
rule (a) must cover a snapshot page whose step write was abandoned. The
verifier also found the comment at `src/wal/checkpointer.cpp:626-629`
contradicting the code at `:649-655`. A spec change the operator rules on;
no order prices the publish's pages.

**LOG-1.** `[source-read]` A segment is opened buffered
(`src/wal/file_log_device.cpp:167-171`), written with `pwrite`
(`:666-667`) and made durable by `fdatasync` of every segment written since
its last sync (`:786-803`). `[measured]` 1,522,723 writer syncs and
1,524,754 device cache flushes in the window, 13,159 B of log a sync; the
host reads `fua = 1`, `write_cache` "write back", a 512-byte logical block.
The change is WAL-AA-001's, unbuilt: a direct `RWF_DSYNC` overwrite of the
prewritten block, a FUA write where the device has one, behind the
`LogDevice` seam. **It is the one device lever that addresses what the
four runs show conserved - flushes - and not bytes**, which is why it is
not refuted. Low 0: WAL-AA-001-S1's microbenchmark never ran, KG-507 does
not establish the 10 ms mode as the cache flush's, and a FUA write can cost
as much as a flush. High 0.8, bounded by the PostgreSQL flush-rate
comparison. **Risk**: WAL-AA-001-Q6 `[quiet-wrong]`, a head-block rewrite
must change no durable byte; direct writes need written extents (today's
`Prewrite` gives them, BODY-1 only if its extents come back written); a
stale cached page beside a direct writer is the reader case the proof must
name; if FUA is slower, the commit wait and with it the hot-row hold
lengthen. WAL-AA-001 was written 2026-12-03 and is not opened.

**REC-1.** `[source-read]` An `UPDATE_ROW` record is 48 fixed bytes plus the
before-image whole plus the new tuple whole
(`include/kds/wal/payload.hpp:403-424`, `:461-465`). `[derived]` row and
undo records are about 8.41 to 8.55 GB of the 20.04 GB log (one core's
counter x 8, good to about 6 %). 0 to 0.3 ms: the 3.5 to 5 GB saving is a
capped top-down figure, not a count, and whether `oc_stock`'s 24-character
values sit inline or spilled is unread. **Risk** `[quiet-wrong]` on both
halves: redo then depends on the page's prior bytes (with CKPT-1 at 30 s
up to 270 s of dependent deltas over one healing image), and a version walk
rebuilds a before-image by laying old bytes over a newer tuple on every
snapshot read, which C02's consistency conditions - sums - may not catch.
A new persisted undo-record format: older builds refuse the log.
WAL-AC-001 was written 2026-12-03, amended 2026-12-04, not opened; GA
measured the redo half at 3.3 to 3.4 points of scenario 5's log.

**SPLIT-1.** `[source-read]` Only the rightmost leaf divides at the insertion
point; a leaf with a right sibling divides at the median
(`src/storage/btree/btree.cpp:889-896`, `:963-973`). `[measured]`
`oc_order_line` grew 253,058 leaves with 240,527 divisions (95 %); packed
split records are about 2.5 GB, 12.7 % of the log. **The verifier's
correction: only BTREE-AA-002's form C2 halves the divisions; C1, which the
investigator's mechanism text describes, does not.** 0 to 0.15 ms. The
investigator's benefit "outside the cycle" for the oldest-order walk is
wrong: that walk is on `oc_new_order`, which shows 0 divisions. **Risk**:
BTREE-AA-002-Q3 is `[quiet-wrong]` in its order; C2's out-of-order-id risk
does not arise for order lines (inserts serialized by the district row)
but does for a relation whose keys are issued on several cores.
BTREE-AA-002 was written 2026-12-04, not opened; BTREE-AA-002-Q2's bar is
2 % of scenario 5's log `[operator]`.

**Rejected in this area**, one line each (`device-write-load.findings.json`):

- A retired segment's file as the next body, or a pool of bodies (WAL-AB-001 to WAL-AB-004): built, read inside A's interval, deleted on the operator's word; GF-S2 found the recycled form `[quiet-wrong]`.
- A body of unwritten extents (`posix_fallocate` alone, `FALLOC_FL_ZERO_RANGE`): DG-S0, a commit's median +76 to 94 %.
- A paced body build: GF-S1, inside the A/A spread; the same 20 GB.
- A larger or smaller segment: a format event; BQ-S2 found no roll cheaper.
- `checkpoint_interval_ms = 0`: the anchor never moves, the log is never recycled.
- `durability = relaxed`: a different durability class, not a like-for-like case.
- `wal_dir` on a second device: the host has one physical device.
- Dropping the images by a device atomic write (IO-AC-001): closed "not now"; the drive reports none.
- A split logged as what it changed (BTREE-AA-001's B1): 0.36 to 0.55 % of scenario 5's log; gains only after SPLIT-1.
- A general compressor for page images: unmeasured, a format event, and CKPT-1 takes most of the images first.
- Removing the sync request after every checkpoint step: BI-Q13's reason stands (the verifier reopened it as a missed lever, §9).
- The record envelope (32 bytes on about 52 M records): a format event no order has sized.
- The undo append not logged (GA's V4, WAL-AE-001's E2): E2a's order is broken for 41.6 to 99.1 % of updates.

### 4.2 hot-row

`[measured]`, rep 1: `oc_warehouse` 3,727,290 parks and 2,056.5 s = 4.56
parks and 2.515 ms a Payment, 552 µs a park; `oc_district` 527,240 parks
and 537.9 s; together 1.42 ms of the cycle. A release wakes every waiter
and grants none (`src/txn/lock_table.cpp:407-427`); at `group` the locks go
at the commit record's append, not at the sync
(`src/txn/manager.cpp:412-425`, `:363`), which the set-aside rep confirms
(commit wait 2.88 -> 4.07 ms, warehouse wait 2.515 -> 2.149 ms a Payment).
**The verifier's reading: HOT-1 survives the attack and is the only lever
of the area above 0.2 ms; HOT-2 to HOT-5 lose their queue leverage once
HOT-1 is in; the area's combined cut is about 0.4 to 0.9 ms** `[derived]`.

| id | title | kind | verdict | verified low / high | superseded | needs decided | risk |
|---|---|---|---|---|---|---|---|
| HOT-1 | a `CALL` claims its parameter-keyed rows at its head, all or nothing | spec-decision + structural code | confirmed | 0.3 / 0.7 | 0.3 / 0.8 | `docs/spec/txn.md` §5; `docs/spec/template.md:207-208`, `:232-233` | the ordered variant deadlocks; a starved call ends at the 1 s fault net |
| HOT-2 | the compiled body kept, `RETURNING ... INTO` read from the row the write holds (GB-S4, GB-S5) | code-structural | weakened | 0.04 / 0.20 | 0.05 / 0.3 | none new: GB-Q8 and GB-R9 as marked | `[quiet-wrong]` if a kept form is served across a DDL |
| HOT-3 | a tuple ask under a held fence reads that relation's fences, not 64 partitions (one lever with LOCKPART-1) | code-structural | confirmed | 0.01 / 0.08 | 0.02 / 0.12 | BP-Q15 (b), left for its own order (KG-141) | `[quiet-wrong]` if a tuple ask can miss a fence |
| HOT-4 | a call's trailing point read runs after the release | code-structural | weakened | 0 / 0.03 | 0.02 / 0.09 | `docs/spec/template.md` §4; what a post-commit read refusal answers | `[quiet-wrong]`; in no package |
| HOT-5 | a woken waiter polled first in its round; a bounded spin before the idle block | code-local with a spec decision | weakened | 0 / 0.08 | 0.02 / 0.15 | `docs/spec/sched.md` §3, §7; a new setting | partly reverses EN-S1; CPU from 2.7 toward 4.3 cores |
| HOT-6 | the claim-first re-run counted per body statement of a `CALL` | code-local | confirmed | 0 / 0 | 0 / 0 | a spec/code conflict, reported and not resolved | must not be renewed by a re-dispatch after a lock wait |
| HOT-7 | a refused attempt that parks writes no WARN line (one lever with LOGLVL-1) | setting | confirmed | 0 / 0.02 | - | none for the setting | the case loses every WARN line |

**HOT-1.** `[source-read]` A row unit is asked at the row, inside the write
walk's page hold (`src/server/command_dispatcher.cpp:16372-16392`); `oc_pay`'s
statement 1 takes `U` on the warehouse row, statement 2 asks the district
row and, refused, parks with the `U` still held - it goes only at
`FinishCommitBody` (`src/txn/manager.cpp:363`; the call's transaction lives
across dispatches, `src/server/command_dispatcher.cpp:4686-4691`,
`:4868-4872`). `[design]` At a `CALL`'s head, after its `BEGIN`
(`:4772-4776`), the executor tries the tuple units of every body statement
whose `WHERE` is `key = $parameter`, all or nothing: one refused, the
granted ones are released and the call parks on the refused unit holding
nothing. Each statement still makes its own claim and conflict check.
**Evidence** `[measured]`: in all four `lock_waits` rings, parks of 1 ms or
more carry 68.7 / 66.5 / 65.1 / 64.8 % of the warehouse wait, against 240
to 380 µs of own work - two thirds of the wait sits behind a holder that
is itself parked; 35.9 to 41.8 % of district-row refusals are `oc_pay`'s
(two 200 MB slices of rep 1's `engine.log`), so a Payment waits 237 to 289
µs for its district under the warehouse `U`, 32 to 39 % of the 734 µs
between grants. **Estimate 0.3 to 0.7 ms**: the short-park share that would
remain is about 0.6 to 0.7 ms a Payment, a gross cut of about 0.8 ms a
Payment, less the district-side growth (0.05 to 0.2 ms) and the closed
loop's regrowth. In the composition the hold falls from 477-669 µs to
240-380 µs, the row's utilisation at +40 % from 0.91-1.28 to 0.46-0.73, and
every other lever's pass-through rises from 0.80 to 0.85-0.92. **The
verifier's corrections**: the investigator's model ran an ordered claim,
not the all-or-nothing one (re-run with it: the same within 0.02 ms); only
one of its three calibrations reproduces rep 1; both models are about twice
too elastic against the set-aside rep; and the precedent cited, EN's
claim-before-view, is in the autocommit arm only. **Risk**: no hard
invariant moves while each statement keeps its own claim and conflict
check; `[quiet-wrong]` only if a head claim is read as leave to skip them.
**The ordered variant - the district held while the warehouse is waited
for - would deadlock against a client transaction writing warehouse then
district: only all-or-nothing may be built.** A head claim has no queue
position: a starved call ends at the call's one 1 s fault net
(`docs/spec/template.md:213-216`) as an abort of the lock-timeout class
(0.002 per 10,000), unmodelled. The head must take each relation's `IX`
before the tuple unit and fall back to today's path on a refused relation
ask. HOT-6 is a prerequisite. **Prior work**: FS
(`workorder-fs-hot-row-hold.md`, written, not opened) names "a holder's
lock wait as a refusal" and prices nothing; TXN-AA-001's C4 is paper;
nothing owns a head claim. **Decision**: `docs/spec/txn.md` §5 does not say
a unit may be asked before its statement outside EN's one re-run, and
`docs/spec/template.md:207-208` has a body statement wait "exactly as a
statement of a client's explicit transaction is"; the investigator's
variant B (the server rolls a call back and runs it again) also changes
`:232-233`, "the server retries no call".

**HOT-2.** `[source-read]` A call keeps each statement's parse and binding
(`src/server/command_dispatcher.cpp:4790-4803`) and nothing else: every
body statement is compiled at every call (`docs/spec/template.md:494-515`;
KG-483, KG-490, KG-491), and a write's `RETURNING ... INTO` parses again
and reads the row back (`:15469-15476`). A NewOrder template is 22
statements with 11.5 such repeats at 9.5 lines, `oc_pay` has 2, all under a
hot row's `U`. 0.04 to 0.20 ms standalone; 0.04 to 0.12 ms direct once
HOT-1 is in, the queue leverage being gone. The per-statement costs at C02
are `[assumed]`. **Risk**: a kept compiled form is `[quiet-wrong]` if
served across a DDL (GB-R9's key is the guard); a carried value must be the
bytes the write produced under its hold (GB-R1); one kept chain a core for
a parse every core shares is an unanswered lifetime question. Owned by GB
(open; GB-S4 next, GB-S5 its measurement).

**HOT-6.** `[source-read]` A `READ COMMITTED` statement that lost to a writer
committed after its view is re-run once, claiming the row first, only
while `claim_first_spent() != parking_statement_`
(`src/server/command_dispatcher.cpp:19632`); for a `CALL` that number is
the whole call's (`:1151-1155`, `:1198-1199`) and its only reset is in the
autocommit arm (`:19061`). So a statement 2 that loses the race after
statement 1 used the re-run is refused and the call rolled back.
`[measured]` serialization aborts 40 / 64 / 63, each rep's `last_error`
naming `oc_pay` statement 2. **0 ms of cycle; +0.04 to +0.07 % of score**
`[derived]`; **and a prerequisite of HOT-1** (the investigator's reading of
the two as alternatives superseded): a head-claimed unit granted
at a hand-off can still meet a view capped below the last holder's commit
(`commit.ceiling_wait` 11 / 11 / 23 in three of four runs). Not
established: that statement 1 spent the allowance in every abort - only
four `last_error` strings exist. **Risk**: the allowance must be cleared
where the loop advances to the next statement (`:4879`), not at each
dispatch, or a statement re-runs without bound inside the fault net.
**Decision**: `docs/spec/txn.md` §5 and `docs/spec/template.md:207-208` are
wider than the code. That is a conflict between a spec and the code,
flagged here for the operator and not resolved.

**Rejected in this area** (`hot-row.findings.json`):

- Wake-one / FIFO hand-off (TXN-AA-001's C2): the model reads it 0.04 to 0.10 ms worse; EN-S4 measured a hand-off at -27 % on a hot row. The verifier reopened a variant as a missed lever (§9).
- A grant that resumes the waiter in place: nowhere to park under a page span; AO-R4's re-check is mandatory.
- The holder first on its run queue, or run to completion: already true for a `CALL`.
- Release the locks before the commit's sync: built; the set-aside rep confirms it.
- Release the warehouse `U` before the commit: `[quiet-wrong]`; needs commit dependencies no spec admits.
- The engine reorders a template's statements: enforces something other than what was written.
- A claim order fixed by relation oid: the canonical order is today's order.
- Commutative delta writes or column-level locks (CN-7): a concept note awaiting the operator's ruling.
- Raising `kMaxTemplateParameters` from 16: the driver's `MAX_LINES = 14` must move too, out of scope; recorded as the largest single cause found (78,062 explicit NewOrders holding a district row across 65 round trips).
- `lock_wait_fault_net_ms` lowered or 0: the net is not reached; it would turn 4.45 M parks into aborts.
- A shorter path from the last statement to the release: its mean is a few µs; its tail is the latch and WAL areas'.

### 4.3 latches

`[measured]`, rep 1: the frame-table latch 341,108,646 contended
acquisitions, 402.1 s, 1.18 µs each; the window latch 2,676,565 waits,
291.3 s, 108.8 µs each; the lock-partition latch 2,087,948 waits and 0.60
s; the page latch 4,689,727 waits of 164 turns each, its duration not kept.
`Latch` is `try_lock` then `std::mutex::lock` with no spin
(`include/kds/base/latch.hpp:71-92`). **The verifier's two findings**: (1)
window waits follow bursts, not acquisitions, so nearly all are the
terminal path's and WINDOW-1's direct term is larger; (2) page-latch waits
track lock waits at 1.054 to 1.063 to 1 in all four runs, so the page-latch
terms (10 to 60 µs) the investigator added to three levers are removed. Area ceiling,
combined and not additive: 0.18 to 0.45 ms (0.30 to 0.70 superseded). No
lever of the area raises Delivery's capacity by more than about 5 %.

| id | title | kind | verdict | verified low / high | superseded | needs decided | risk |
|---|---|---|---|---|---|---|---|
| LATCH-1 | a bounded spin before the futex for `frame_table`, `window`, `lock_partition` (TXN-AA-001's C1) | code-local | confirmed | 0.10 / 0.28 | 0.12 / 0.40 | TXN-AA-001-Q1 (a) is CLA's proposal, TXN-AA-001-Q5 the operator's; AR0-M2 | `kFreeMapFlush` must be excluded by name; the bound against long holds |
| WINDOW-1 | `Reclaim` returns before the window latch when the floor cannot move by G ids (G 16 to 64) | code-local | confirmed | 0.05 / 0.20 | 0.03 / 0.19 | none found in a spec | the idle burn's termination argument is owed |
| WINDOW-2 | a published commit read with no latch: a ring of (`trx_id`, `commit_lsn`) | code-structural | weakened | 0 / 0.10 | 0.005 / 0.15 | `docs/rules/rules.md` §3, `docs/spec/txn.md` §4.1; the operator's mark on AN-Q3 | `[quiet-wrong]` in the predicate every reader decides by |
| FRAME-1 | a hit that takes no instance latch: pins kept for a task's slice, or the frame table sharded | code-structural | weakened | 0.02 / 0.15 | 0.03 / 0.35 | CW closed at V0; CW-Q10 names what reopens it | hard invariant 10; a lost write if the dirty mark leaves the latch |
| LOCKPART-1 | as HOT-3 | code-structural | confirmed | 0.01 / 0.05 | 0.01 / 0.04 | BP-Q15 (b) | as HOT-3 |
| WINDOW-3 | a smaller idle-burn threshold | code-local | weakened | 0 / 0.05 | 0 / 0.1 | `trx_id.hpp`'s `[PROPOSED]` constants; KG-187's revert | about 160 more data-file syncs a window |

**LATCH-1.** `[source-read]` `include/kds/base/latch.hpp:71-92` is `try_lock`,
two clock reads, `std::mutex::lock`; the header's reason (`:26-33`) is the
WAL segment sync held under the stream latch, and the same primitive serves
kinds whose sections touch no device. `[design]` On the failed-try path,
for `kFrameTable`, `kWindow` and `kLockPartition`, a pause-spin for a
bounded time (a setting, 0 = today), then the mutex. **0.10 to 0.28 ms**:
the terminal path's frame-table wait is 145 to 154 µs a transaction and 18
to 40 µs would remain after a spin; the unlockers' `FUTEX_WAKE` adds 20 to
40 µs of on-path time no wait counter holds. A syscall budget of 341 M
waits + 341 M wakes + 468 M yields reproduces about 410 s of the 458 s
system CPU, unprofiled. **What the verifier took off the high end**: the
window part is zero or slightly negative unless WINDOW-1 is taken
(`Reclaim`'s hold is near 50 to 65 µs, so under a shorter bound a window
waiter spins the bound and then parks anyway); the
0.17 ms lock-response term is unmeasured in both directions; "page-latch
spin turns fall" is unsupported. The lever also keeps frame-table occupancy
(0.23 today, about 0.32 at +40 %) from growing the wait. **Risk**: no
invariant touched, not `[quiet-wrong]`. `kFreeMapFlush`, held across device
I/O, sits inside the cited range of kinds (`include/kds/base/contention.hpp:44`)
and must be excluded by name; a bound long enough to cover `Reclaim` makes
every waiter behind a 15 to 90 µs frame-table walk (29,348 in the window)
burn it. **Prior work**: TXN-AA-001's C1 and its stage TXN-AA-001-S1,
written, the order opened 2026-12-04, not built at `v3.6.12`.

**WINDOW-1.** The area's one new finding, and the source forces it.
`[source-read]` The undo purge's horizon source is `visibility_->Reclaim();
return visibility_->Floor();` (`include/kds/txn/manager.hpp:340-343`),
called at every undo tail growth (`src/txn/undo_log.cpp:68-79`, `:93-97`);
`Reclaim` takes the window latch and walks the map twice while a view is
live (`src/txn/instance_visibility.cpp:375-438`). `[measured]`
`undo_pages_recycled` +108,973 / 108,681 / 107,034 on the answering core:
about 872,000 passes a window instance-wide, 1,450 a second - not the "few
times a second" TXN-AA-001-S0 assumed. `[design]` Return before the latch
when the floor candidate is less than G ids above the floor. **0.05 to
0.20 ms**: with waits following bursts, nearly all 2.68 M waits are the
terminal path's (38 to 151 µs a transaction, against the investigator's 38
to 54). The verifier's corrections: the 25 µs hold is a fit to the
collision count, about 65 µs by the burst reading; G = 1 is exact and
insufficient, skipping only about three quarters of the passes, so the
estimate needs G of 16 to 64. **Risk**: not `[quiet-wrong]` in the direction
taken - a floor lower than it could be is always safe, and the pass itself
is unchanged. Owed: `MaybeBurnIdleBlock`'s termination argument
(`src/txn/manager.cpp:650-664`) relies on `Reclaim` running after a burn;
that proof belongs in an order. **No spec decision was found**;
`docs/spec/txn.md` §4.1's reclamation text and `manager.hpp`'s comment
would be restated. Nothing owns `Reclaim`'s call rate.

**WINDOW-2.** `[source-read]` `ReadView::Visible`
(`include/kds/txn/read_view.hpp:106-115`) answers a writer at or above the
floor by `LookupCommit` under the window latch
(`src/txn/instance_visibility.cpp:356-368`); `[measured]` 72,141,334
lookups in the window. `[design]` A ring of (id, lsn) written inside
`PublishCommit`'s hold and read id-lsn-id with no latch; a mismatch falls
to today's latched lookup. 0 to 0.10 ms standalone and about 0.005 ms after
WINDOW-1: **lookups wait because they meet a `Reclaim` hold, not each
other**, so the verifier judges the cost-benefit after WINDOW-1 does not
justify it for C02. **Risk**: `[quiet-wrong]` in the predicate every reader
decides by; `ResolvedForEveryReader` (`src/txn/manager.cpp:869-880`) needs
its own ordering proof; the ring must store the map's value (the first
commit of a duplicated id), be empty at mount and never answer "not
committed". A spec change first (`docs/rules/rules.md` §3,
`docs/spec/txn.md` §4.1) and the operator's mark on AN-Q3
(`instructions/v3.0.0/ratification-an-commit-order.md`).

**FRAME-1.** `[source-read]` A read hit is two holds of the pool's one latch
(`src/storage/device_page_store.cpp:3005-3032` with `:3098-3115`, and
`:3392-3424`), an exclusive grant a third (`:3352-3359`), a page-LSN stamp
a fourth (`:1920-1952`). `[design]` Shape A: pins kept in a per-core table
for the running task's slice and dropped in one hold when it suspends;
shape B: the table partitioned by page id. 0.02 to 0.15 ms standalone,
0.02 to 0.03 ms after LATCH-1 by the investigator's own arithmetic. The
largest single user, the Delivery oldest-order walk (31 % of hits), gains
nothing from shape A. **Risk**: hard invariant 10 at every suspension point
(A) or about 60 guard sites (B); AT-S8 step 1b's post-grant dirty mark must
stay under the latch or a write is lost (`[quiet-wrong]`); a leaked cached
pin ends as `ResourceExhausted`, failed transactions at 0.02 per 10,000,
and a cached pin makes today's refusals on a pinned frame reachable by
timing. **Decision**: CW was closed at V0 and CW-Q10 names a saturated cell
as what reopens it (`instructions/v3.4.0/workorder-cw-optimistic-page-read.md`):
the operator's mark.

**Rejected in this area** (`latches.findings.json`):

- `cores = 4` to halve the contenders: no reading supports a gain; not derivable without a run.
- glibc tunables or an adaptive mutex through the environment: not a `kds.conf` setting; `std::mutex` does not use the tunable.
- A spin latch for every kind, or an unbounded spin: the WAL kinds hold across a segment sync.
- A per-core memo of commit LSNs: misses exactly on the hot rows.
- CW's C3, a pin-less optimistic page read: `[quiet-wrong]` by CW-R1 to CW-R3 and a data race by the language's rule.
- A reader/writer lock for the window or the frame table: a shared acquisition still writes the lock word's line.
- The page latch's yield replaced by a longer pause spin: cycle cut 0; a CPU cleanup only.
- Dirty generation and recLSN under the page latch: 7 % of holds, and it rewrites the writeback protocol.
- `Reclaim` made O(dropped) with an ordered window: unnecessary once WINDOW-1 skips the passes.
- Removing the Delivery fence or reordering the templates: driver-side.

### 4.4 delivery

`[measured]`: over the saturated bins of each rep, the milliseconds a
completed Delivery fit `9.42 w + 3.86` (r² 0.946), `10.02 w + 3.56`
(0.953), `13.06 w + 2.14` (0.932), `w` the client-timed oldest-order read;
with the slope fixed at 10, `K` = 3.44 / 3.57 / 4.34 ms. `[source-read]` The
slope of 10 is the mechanism: every worker reads district 1's oldest order
first, a reader gets the prior version of a row whose delete is undecided
(`src/exec/step_vm.cpp:3068-3079`, `:3132-3147`), its `DELETE` then waits
for the holder's decide (`docs/spec/txn.md:1053-1066`), so one Delivery at
a time holds the queue's head. `[measured]` `oc_new_order`'s leaves grow
1,156 -> 6,270 in rep 1 with deletes equal to purged (616,281 against
616,252): the engine's retire keeps up and the emptied leaves stay in the
walk, 2.03 / 2.06 / 2.28 µs a leaf. **The verifier's result: the Delivery
arithmetic reproduces, by an independent model as well; DLV-1 and DLV-2
stand as the levers that remove the x0.90 factor; their terminal-cycle cut
is small and overlaps other areas; DLV-4 and DLV-5 are refuted as cycle
levers. The area's value is the penalty.**

| id | title | kind | verdict | verified low / high | superseded | needs decided | risk |
|---|---|---|---|---|---|---|---|
| DLV-1 | a dead-leaf bypass table: memory-only, droppable, from an emptied btree leaf to its right sibling | code-structural | weakened as a cycle lever; confirmed as the rt90 lever | 0 / 0.12 | 0.05 / 0.20 | TXN-AA-002-Q3 (b), TXN-AA-002-R6: the operator's own mark; the structure's spec class | `[quiet-wrong]` class: a live row in a bypassed leaf |
| DLV-2 | unlink a leaf whose slots are all retired | code-structural | weakened; an alternative to DLV-1 | 0 / 0.12 | 0.05 / 0.20 | the operator's own mark (TXN-AA-002-R6; DK-R5 reopened); a new BTREE order | `[quiet-wrong]` at each descent consumer |
| DLV-3 | pass a leaf with no keyed slot after one slot-directory scan, no stored fact | code-local | weakened | 0 / 0.02 | 0.01 / 0.04 | the operator's reading: outside TXN-AA-002-R6 by the letter, inside TXN-AA-002-Q3 (b)'s title | result-identical by reading; rt90 at today's rate only |
| DLV-4 | start the head leaf's slot loop at the lower bound | code-local | refuted | 0 / 0 | 0.01 / 0.07 | none | - |
| DLV-5 | Delivery's non-walk hold `K` | code-structural | refuted: nothing is designed | 0 / 0 | 0.03 / 0.10 | - | - |

**DLV-1.** `[source-read]` The range walk seeks the leaf covering its lower
bound (`src/exec/step_vm.cpp:2679-2688`,
`src/storage/btree/btree.cpp:1423-1427`) and then fetches every leaf of the
chain and visits every slot (`src/exec/step_vm.cpp:2645-2659`,
`:2738-2794`); a retired slot answers `kRetired`
(`include/kds/storage/heap/heap_page.hpp:344-348`) and nothing removes or
skips a leaf whose slots are all retired (`docs/spec/heap-and-tuple.md`
§4.1e; KG-520). `[design]` An instance table of single atomic 64-bit entries
{leaf page id : next page id}, written under the leaf's own hold by a
holder that has read that the leaf holds no keyed slot, cleared at the one
placement door (`PlaceUnderHold`, `src/storage/btree/btree.cpp:1139`)
before the insert (`:1188`), read by `SELECT` walks only; dropping it
wholesale changes no result. **What it buys**: Delivery's capacity from 71
to 80 a second at the window's end to 172 to 248 a second, which removes
the x0.90 factor: **+11.1 % of score at unchanged TPS**. By NOPM it ranks
low (0 to 0.12 ms of cycle; 0 to 0.06 ms beside LATCH-1, which takes its
frame-table share); by score it ranks first. At +40 % the three readings
are: investigator, completed / queued 0.997 to 1.000 and p90 0.8 to 2.1 s;
verifier, 0.96 to 1.00 and 1 to 20 s at `K` + 0 to + 1 ms; the
composition's model, 0.90 to 1.00 and 2 to 52 s with 9 % table collisions
included. The widest is kept, and all three agree that `K` + 2 ms fails.
**The verifier's corrections**: the terminal-cycle terms (frame table, run
queue) are other areas' levers; one-rep natural experiments bound the NOPM
effect near noise (TXN-AA-002-S1: 24 % fewer walk pages and 13 % more
Deliveries at NOPM 88,970 against 88,940); the table as designed -
direct-mapped, collisions evict - thrashes about 9 % of a district's dead
leaves and needs 2-way sets or sizing; and TXN-AA-002-S1's arm O (Delivery
at 0.997) read -14.1 % NOPM with the cause unread, so whether a Delivery
that keeps up costs the terminals is unmeasured. **Risk**: `[quiet-wrong]`
class - a live row in a bypassed leaf is a wrong answer with no error. The
bypass must be restricted to `kBtreeLeaf`: the `SELECT` page loop is shared
with heap relations, whose slot is reused through a second door
(`SLOT_FREE` then `HEAP_INSERT`). A fact trusted with no pin and no latch
on the page departs from the letter of hard invariant 10 and needs a spec
class of its own - Cabin-like, authoritative while present, droppable - not
Waystone's (invariants 8 and 9), and a byte-for-byte contract suite. **It
is not the advisory hint the task frame asked for: it states absence in
leaves it does not read.** **Decision**: TXN-AA-002-Q3 (a), "nothing new in
the engine", was CLA's proposal adopted under auto gate; TXN-AA-002-R6
keeps (b), a per-leaf fact a reader trusts, for the operator's own mark.

**DLV-2.** `[source-read]` No structural modification removes a leaf: D1 and
D2 "hold only while no leaf is removed and no `min_key` is rewritten"
(DK-R5, `docs/spec/heap-and-tuple.md` §5), `BtreeSeekLeaf` asks no coverage
because a split only moves keys right
(`src/storage/btree/btree.cpp:1417-1427`), and a parked walk resumes at the
page it names holding no pin (`src/exec/step_vm.cpp:2796-2810`). `[design]`
The retire driver, on emptying leaf L, holds its left sibling, L and L's
parent exclusive, links past L, removes its separator and marks L unlinked;
the three pages go as the images of one `BTREE_SPLIT` record
(`docs/spec/wal.md:106`); a first stage never frees L. Same Delivery
arithmetic as DLV-1 and **an alternative to it, not an addition**. It is
the only form that bounds the walk for a run longer than this cell's 600 s
and survives a restart; several stages against DLV-1's one or two.
**Risk**: `[quiet-wrong]` at each descent consumer - a lookup reaching an
unlinked leaf through a stale parent moves right while the row lives on the
left, so the index resolve, the foreign-key forward check and the retire's
seek must each check the mark, not only the write descent. Each unlink
takes the previous district's hot insert leaf and its parent exclusive,
about 8.5 times a second. The first stage's unlinked pages (41.9 MB per 10
minutes) read as unreachable allocated pages and change the volume
census's meaning. **Decision**: the operator's own mark (TXN-AA-002-R6;
DK-R5 reopened) and a new BTREE-category order; KEY-AA-001-Q7 (a) left that
order unwritten, CLA's proposal under auto gate.

**DLV-3.** `[source-read]` For each of a leaf's about 168 slots the walk sets
up the kernel and span before the read answers `kRetired`
(`src/exec/step_vm.cpp:2560-2636`, `:3047-3060`). `[design]` One scan of the
leaf's 5-byte directory entries
(`include/kds/storage/heap/heap_page.hpp:116`, `:511-520`); if no slot is
keyed, go to the next leaf. No fact is stored and the predicate is the
read's own under the same hold, so the result is identical by reading.
**An rt90 lever at today's rate only**: the composition's model reads p90
26 to 36 s at -36 % a leaf and 54 to 63 s at -20 % at today's rate, and 85
to 93 s - a fail - at x1.20 even at -36 % (its error is up to 21 s). The
split of the 1.66 µs a leaf between fetch and loop is unmeasured. While
Delivery stays capacity-bound, walk traffic rises with completions, so the
cycle cut is about 0. Its slice option (dead leaves not counted toward
`pages_per_slice`) costs the terminals on a shared reactor and is not
taken.

**Rejected in this area** (`delivery.findings.json`):

- The oldest-order read skipping a row whose deleter is undecided: `[quiet-wrong]`; TXN-AA-002-Q5 (a) refused the clause itself.
- The loser's `DELETE` returning 0 rows without waiting: `[quiet-wrong]`; the wait is the spec's.
- One advisory low-water hint a relation or key range: a visibility statement over many leaves; verified on use it saves nothing.
- Run entries or path compression in the bypass table: `[quiet-wrong]` when a middle leaf revives.
- Retiring delete-marked rows faster: built (KEY-AA-001-S3) and keeping up; it does not bound the walk.
- A persisted per-leaf "all retired" flag: a maintained on-disk fact for no more than DLV-3 gives.
- Waking only the first waiter as a Delivery remedy: capacity is set by the hold, not the wake.
- Waystone or a Cabin for the oldest-order shape: the answer changes every call; a Cabin is a value set, not an order.
- An existing `kds.conf` setting: none reaches the walk, the retire or the hold.
- A different `pages_per_slice` for the walk alone: folded into DLV-3 as an option.
- Reusing an emptied leaf for later appends: breaks the chain's page-wise order.
- One `CALL` a district, a per-worker district order, fewer workers: driver changes.

### 4.5 reactor-cpu - verified, and not inside the composition's packages

`[measured]`: server CPU is 1,622.8 / 1,633.5 / 1,579.1 s a 600 s window,
2.7 of 8 cores, 888 / 883 / 876 µs a terminal transaction, with 129.4 M
voluntary context switches. **The server is not CPU-bound, so a CPU-only
lever does not move NOPM in this cell.** The verifier's sum for the area:
corrected highs 0.64 ms, with REACT-HOL-1, REACT-PARK-1 and LATCH-SYS-1
pricing overlapping events, and corrected lows 0.09 ms, against the 1.50 ms
the target needs. **Two of its levers are levers of other areas under
another name** `[derived]`, this file's reading: LATCH-SYS-1 is LATCH-1
(TXN-AA-001's C1), and REACT-PARK-1's spin before the idle block is HOT-5's
part (b). No figure of this subsection may be added to §6's packages before
the six-area composition removes the overlaps.

| id | title | kind | verdict | verified low / high | superseded | needs decided | risk |
|---|---|---|---|---|---|---|---|
| REACT-HOL-1 | bound a `CALL` body's poll; serve arrivals and lock holders before a yielded body resumes | code-structural | weakened | 0 / 0.30 | 0.06 / 0.5 | `docs/spec/sched.md` §4, §9; `docs/spec/template.md`; FZ-R6 makes it an order of its own | the sign of the net is not established |
| REACT-PARK-1 | a spin before the idle block, and a sub-millisecond block ceiling | code-local | weakened | 0 / 0.06 | 0.02 / 0.3 | `docs/spec/sched.md` §7; a new `kds.conf` key | the sign can be negative: the unpinned WAL writer loses its CPU |
| LATCH-SYS-1 | as LATCH-1, with the releaser's syscall share | code-local | weakened | 0.07 / 0.20 | 0.1 / 0.45 | as LATCH-1 | as LATCH-1; counted once, in the latch area |
| TXN-RO-1 | a read-only `COMMIT` waits only for what the transaction read | spec-decision | confirmed | 0.02 / 0.07 | 0.03 / 0.09 | `docs/spec/txn.md` §4.2, EQ-Q2 (a): the operator's own mark | `[quiet-wrong]`, wider than stated: an absence has no version to take an LSN from |
| WIRE-CALL-1 | IMP-003: a `CALL`'s arguments bound as typed values into a kept call | code-local | confirmed | 0 / 0.01 | - | `docs/spec/template.md` §4; none for throughput | CPU-only; listed so it is not proposed as a throughput lever |

**REACT-HOL-1.** `[source-read]` A `CALL` body runs every statement in one
poll (`src/server/command_dispatcher.cpp:4812-4893`, one dispatch a
statement at `:4871`, the single return at `:4877`); a task is polled at
most once an iteration, FIFO inside foreground
(`src/sched/scheduler.cpp:265-323`), and sockets are read once an iteration
(`:418`), so an arrival, a commit's resume or a lock hand-off on that core
waits for the running poll to end - about 250 µs for a Payment body, 900 µs
for a NewOrder's. `[design]` (1) a body pauses at a statement boundary past
a bound; (2) the round polls new arrivals, and first those of a session
holding a lock with waiters, before the yielded body. **0 to 0.30 ms.** The
verifier: part (1) alone gains nothing, a yielded task being polled first
by FIFO (FZ-S4's L6 says the same); the whole gain is part (2), a change of
FIFO inside foreground, which FZ-R6 makes an order of its own. The
investigator's "57 µs of unbooked time a round trip" is 42.5 µs unbooked
plus about 11 µs of booked run-queue wait, and the driver's wake on its
E-cores is inside it: the server-side wait before the read is at most about
20 to 30 µs, unmeasured (KG-502). The cost side is understated about
threefold (about 160 µs added to a templated NewOrder's district and stock
holds), and "holder first" contradicts the yield in the commonest case, the
yielded NewOrder body being itself a holder with a waiter. Its largest term
rests on the explicit 15-line NewOrder's district hold, inferred from the
ring's tail and not read.

**LATCH-SYS-1.** The lever is LATCH-1's; what this area adds is the
releaser-side `FUTEX_WAKE`, about 0.03 ms. The verifier set the window term
to 0 until a hold census exists and dropped a head-of-line term that
re-priced REACT-HOL-1's events.

**Rejected in this area** (`reactor-cpu.findings.json`):

- IMP-001, raising `kMaxTemplateParameters` and the template row: the driver's `MAX_LINES = 14` must follow; reported for the operator's ruling, not proposed (the largest single item seen from this area: an estimated 0.5 to 0.83 ms of the cycle).
- `cores = 4` or `6`: sign unknown at C02; no C02 cell below 8 cores exists. A measurement, not a lever.
- A `kds.conf`-only change (`wal_drain_interval_us`, `reactor_cpus`, a poll or park knob): no such key exists; the block is rounded up to 1 ms.
- PM QoS from the server: `/dev/cpu_dma_latency` is root-only on the host; a host-side change is not engine-side.
- The load placer's margin or dwell: FZ-S4 priced it at about 0.
- A WAL writer that kicks only cores whose LSN became durable: CPU-only.
- Work stealing: `docs/spec/sched.md` §9 forbids it.
- A cheaper read of a hot row: about 15 µs of the cycle, outside any hold.
- Coroutine frame cost, statistics records, an `epoll_wait(0)` an iteration: CPU-only and small.

## 5. The commit path, as far as it is known - UNVERIFIED IN THIS RECORD

**Everything in §5.1 is the stopped investigator's running notes
(`commit-path.investigator-notes.md`) as it left them, and no lever of
§5.2 carries a verdict here.** The two verifiers' verdicts on both are in
the archive and are not read into this section (§1.3, item 3). The notes'
author was stopped twice; they are facts and a reading, not findings in the
other areas' form.

### 5.1 What the notes hold

- **The protocol** `[source-read]`. A `group` commit appends `TXN_COMMIT`
  and counts itself pending, with no sync (`src/wal/manager.cpp:629-666`).
  A post-task hook drains each reactor iteration: pending and attached,
  the core asks for a sync now (`:736-836`, `:806`), which flushes the
  whole staged ring - every core's bytes - and asks the writer
  (`:271-300`). The writer runs **one sync in flight, with no gather
  delay**, and publishes only the target it read before the `fdatasync`
  (`src/wal/writer.cpp:99-175`). The span's sync begins before the sync
  gate's wait (`src/wal/stream.cpp:117-157`). A log write is a buffered
  `pwrite` and a sync is `fdatasync` on each segment written since the
  last one (`src/wal/file_log_device.cpp:651-685`, `:729-817`). A roll
  seals, syncs and creates the next segment under the stream latch
  (`src/wal/stream.cpp:165-181`, `:326-335`). Locks are released before
  the durability park (the notes cite `src/txn/manager.cpp:362`; the
  `Release` is at `:363`, opened for this file; the park at
  `src/server/command_dispatcher.cpp:1397`).
- **The spans and sync counts** `[measured]`, rep 1 / rep 2 / rep 3 /
  set-aside: commits booked 1,774,019 / 1,794,793 / 1,748,327 / 1,527,384;
  `w3` mean 1,774.6 / 1,675.7 / 1,849.2 / 2,511.2 µs; `w4` 965.0 / 932.8 /
  1,031.1 / 1,396.5 µs; `w5` 121.9 / 123.7 / 119.1 / 125.1 µs; `w1` 14.4 /
  14.2 / 13.9 / 12.1 µs. Device syncs 1,522,497 / 1,556,247 / 1,488,031 /
  1,113,200 at a mean of 317.3 / 305.4 / 329.7 / 473.6 µs. Syncs beside a
  data-file sync 54,484 (1,819 µs) / 55,789 (1,661) / 51,195 (1,998) /
  40,780 (2,792). Data-file syncs 14,071 (6.78 ms) / 14,941 (5.92) / 13,495
  (7.33) / 11,005 (9.84). Commits a device sync 1.165 / 1.153 / 1.175 /
  1.372. Syncs waited, rep 1: one 27 %, two 70 %, three 3 %.
- **Four runs compared** `[measured]`: mean device sync 317 / 305 / 330 ->
  474 µs (+49 %), commit wait 2.88 / 2.75 / 3.02 -> 4.07 ms (+41 %), the
  ratio of `w3` + `w4` to the mean sync 8.6 / 8.5 / 8.7 / 8.3; cycle 5.23
  -> 6.12 ms; NOPM -14.6 %; the warehouse wait a Payment did not rise.
- **A two-state per-second rate** `[measured]`, three reps: seconds at
  4,000 tps or more are 30.8 % of the time (mean 4,764 tps, 46.6 % of
  transactions), the middle 35.1 % (3,186 tps), seconds under 2,500 tps
  34.1 % (1,649 tps, 17.9 % of transactions); every second fast would be
  x1.51. Rep 1's per-second tps: mean 3,150, p10 1,208, p50 3,162, p90
  4,937; autocorrelation peaks near lags 15 to 20, 35 and 50, a period of
  about 17.5 s.
- **The sync gate sampled at the rolls** `[measured]`, 892 rolls: gate wait
  mean 2.43 ms; over 4 ms 17 % of the time and over 8 ms 12.4 %; in fast
  seconds mean 642 µs, in slow seconds 8.8 ms. Of the gate-wait sum, waits
  of 8 to 16 ms are 38 to 47 % and of 16 ms or more about 25 to 35 %.
- **The checkpoint's share** `[measured]`, `engine.log` run lines: 120 runs
  a window, wall 112.8 s (18.8 %); 39 short (mean 345 ms, 437 MB/s)
  against 81 long (1,226 ms, 119 MB/s); log park 67.5 s, data park 12.5
  s. Inside a checkpoint's window: 14.9 % of rolls and 51.3 % of the
  gate-wait sum, mean gate wait 8.4 ms against 1.4 ms outside. A
  regression reads tps = 3,604 - 2,416 x the checkpoint fraction.
  `[source-read]` A step writes 64 pages on the data-sync thread and then
  asks for a sync (`src/wal/checkpointer.cpp:633-656`); the data file is
  buffered and synced by `fsync` (`src/storage/file_page_device.cpp:291`).
- **Device bytes by writer** `[measured]`, rep 1: 66.7 GB (111 MB/s) = log
  20.0 GB + body zero-fill 20.0 GB + checkpoint 19.1 GB + about 7.5 GB
  other; 35.1 KB a commit.
- **PostgreSQL** `[measured]`, `DBC-C02-ICR-PGS-0004` revision 1, rep 1:
  NOPM 95,970; NewOrder p50 1.057 / p90 1.94 / mean 1.58 ms; Payment p50
  4.82, mean 8.57 ms. WAL syncs 1,801,801 in 600 s at 225.6 µs a sync;
  1.09 commits a sync. Sampled waits `IO:WalSync` 403.7 s +
  `LWLock:WALWrite` 475.0 s = 448 µs a writing commit, **2.0 times its
  mean sync against KDS's 8.6 times**. 35 checkpoints in the window, all
  by WAL volume, 596 of 600 s inside a write phase, 1,303 fsyncs. Device
  51.0 GB, 0.53 ms a write, mean queue 4.3 (KDS 66.7 GB, 3.27 ms, 26.5);
  WAL 8.8 KB a transaction. Its per-second tps is also two-state, period
  30 to 35 s: a slow state exists under PostgreSQL too, cause not
  determined.
- **The notes' reading**: the protocol is not the gap - both engines run
  about 1.1 to 1.2 commits a sync; the sync-length distribution is. The
  levers it names: the checkpoint's shape (paced, one data sync), the
  cadence, no body zero-fill, the log direct and write-through.

**Where a verified area already bears on the notes** `[derived]`, this
file's remark and not a verdict: the device-write-load verifier found the
slow state in place before a slow checkpoint run starts, so a correlation
of run length with rate reads one device state twice (§4.1). The notes'
regression on the checkpoint fraction and their "inside a checkpoint's
window" figures are open to the same objection. The notes' ratio of 8.3 to
8.7 and the composition's 8.60 to 9.15 are two numerators over the same
mean sync (`w3` + `w4` against the whole wait).

### 5.2 The five levers the coordinator drew from the notes

Passed to the two verifiers as arguments, so they are in no script;
recorded here as given, the titles shortened. **The ranges are the
coordinator's first guesses, not a verifier's.**

| id | lever | first guess, ms | the verified lever of §4.1 it maps onto `[derived]` |
|---|---|---|---|
| COMMIT-1 | `checkpoint_interval_ms` 5,000 to 30,000 | 0.25 / 0.50 | CKPT-1, verified 0.10 / 0.85 |
| COMMIT-2 | a checkpoint run paced and synced once | 0.35 / 0.65 | none. The nearest are two of the device verifier's missed levers (a pacing controller for the cadence run; fewer or range-limited per-step data-file syncs) and CKPT-2, which changes what the publish writes, not the pace. No gain is counted for either (§9) |
| COMMIT-3 | the next segment's body not zero-filled on the log's device: a retired segment's file reused (WAL-AB-001's pool), or an allocation that writes no data | 0.4 / 1.0 | its second form only: BODY-1, verified 0 / 0.6, as a write-zeroes body. Its first form is the pool §4.1 lists as rejected (built, read, deleted on the operator's word) |
| COMMIT-4 | the log written direct and write-through (WAL-AA-001) | 0 / 0.3 | LOG-1, verified 0 / 0.8 |
| COMMIT-5 | the data file written direct (IO-AB-001) | 0 / 0.3 | none in the area; IO-AB-001 is named only as LOG-1's neighbour |

So three of the five are already inside the composition's device term
under another id, and two (COMMIT-2, COMMIT-5) are in no package. Whether
the commit path holds a lever outside the device's write load - the batch,
the gather, the reply path - is exactly what the stopped investigation did
not reach.

## 6. The packages

The composition's four packages, in order of cost
(`compose-four-areas.json`). **Only confirmed or weakened levers, at the
verifiers' ranges.** Inside a package the device figures are converted to
direct commit-wait cuts and re-solved with the package's hot-row state;
the device levers share one headroom, capped at 0.85 ms; DLV-4 and DLV-5
(refuted) are not used, HOT-4 and WINDOW-3 (0 beside WINDOW-1) are in no
package, and the verifiers' missed levers count for nothing. Low ends use an elasticity of
2.2, mids and highs 1.0.

| package | levers | low | high | mid | reaches +40 % |
|---|---|---|---|---|---|
| A - settings only (`kds.conf`) | CKPT-1, LOGLVL-1 / HOT-7 | +2.0 % | +19.1 % | +9.6 to +10.1 % | no |
| B - settings + local code | A + BODY-1, SPLIT-1, LATCH-1, WINDOW-1, HOT-6, DLV-3 | +3.9 % | +30.8 % | +15.7 to +16.9 % | no |
| C - + structural code and spec decisions | B + HOT-1, HOT-2, HOT-3 / LOCKPART-1, HOT-5, FRAME-1, WINDOW-2, CKPT-2, CKPT-3, LOG-1, DLV-1 (or DLV-2) | +12.1 % | +74.0 % | +34.5 to +36.8 % | uncertain |
| D - C + a format event | C + REC-1 | +12.1 % | +74.0 % | as C | uncertain |

**A.** Hot-row check: 1,391 to 1,624 Payments a second on today's hold is a
utilisation of 0.66-0.93 (low) to 0.77-1.09 (high); the high end exists
only if the mean hold is 616 µs or less, and at 669 µs the row caps the
gain at +9.7 %. Delivery check: 130 to 152 a second queued against a
capacity that falls to 71 to 80: **fails** (model p90 104 to 164 s at +5 to
+20 %). Penalties left: Delivery's x0.90 in every rep; 40 to 64
serialization aborts a rep; CV unknown, the runs becoming fewer and larger;
NewOrder's and Payment's p99.9 may rise. **No penalty-free gain.**

**B.** Without any device term B's other levers give +1.9 to +9.1 %; +40 %
would need a device term of 1.15 to 1.75 ms, above the 0.85 ms bound.
Hot-row check: utilisation 0.68-0.95 to 0.85-1.19; the high end needs a
hold of 561 µs or less. With the device term at the fast-state ceiling of
1.19 ms the arithmetic reads +41.3 %, but at a warehouse utilisation of
0.92 to 1.29: not admitted. Delivery check with DLV-3: p90 26 to 36 s or 54
to 63 s at today's rate, 54 to 63 / 86 to 96 s at x1.10, 85 to 93 s at
x1.20. Penalties left: serialization aborts expected 0 with HOT-6
(mechanism not established for every abort); Delivery's rt90 passes only up
to about +5 % to +10-15 %, above which x0.90 stays. **The penalty-free part
of B is about +4 to +15 %.** BODY-1 is `[quiet-wrong]` against a device
that breaks its write-zeroes contract.

**C.** HOT-1 enters as a change of the hot row's state: warehouse wait a
Payment at today's rate 2.515 -> 1.55 (low) / 1.02 (mid) / 0.68 ms (high).
Hot-row check, hold = own work 240 to 380 µs: utilisation 0.37-0.58 (low),
0.45-0.71 (mid), 0.57-0.90 (high); a bound of 2,632 to 4,167 Payments a
second. **Without HOT-1 the same levers read +4.8 to +37.0 % at a
utilisation of 0.68 to 1.25.** Decomposition: all non-device levers of C
with the commit wait unchanged give +9.6 to +28.4 % (mid +18.0 to
+19.5 %); +40 % then needs a net device term of 1.00-1.11 ms (others at
low), 0.61-0.67 ms (mid) or 0.31-0.35 ms (high). Variants: with the device
term at the fast-state ceiling the mid is +40.7 to +43.5 %; with it at the
model's PostgreSQL-parity reading of 0.35 ms, +18.5 to +48.2 %, mid +30.3
to +32.3 %. Delivery check with DLV-1: capacity 172 to 248 a second against
144 / 171-174 / 214-222 queued; p90 5 s or less through x1.45 at today's
`K`; 4 to 52 s at x1.4 with 9 % collisions or `K` + 1 ms; 37 to 114 s from
x1.3-1.4 at `K` + 2 ms. Penalties left: Delivery's factor is removed up to
about +40-45 % if `K` stays within +1 ms and returns above about +50 % or
at `K` + 2 ms, so **the penalty-free part of C ends near +35 % (worst `K`
with collisions) to +60 %**. A starved head claim is a lock-timeout-class
abort, unmodelled; a leaked FRAME-1 pin is a failed transaction; CV
unknown. Seven levers of C are of the `[quiet-wrong]` class (DLV-1 or
DLV-2, WINDOW-2, LOCKPART-1, CKPT-2, CKPT-3, LOG-1's WAL-AA-001-Q6,
BODY-1): a broken consistency condition invalidates the case. **The high
end is every lever at the top of its verified range at once: a joint upper
bound, not an expectation.**

**D.** REC-1's 0 to 0.3 ms acts on the same device headroom and sits inside
the same cap: its low is 0 and it does not move the cap, so D's bounds are
C's. What it changes is which part of the device range is reached: device
bytes a transaction x0.86 to 0.89 beyond CKPT-1's x0.64, about 85 to 88
MB/s at +40 % against 99 MB/s with CKPT-1 alone and 156 MB/s as-is. Added
penalties: a new persisted undo-record format, and a `[quiet-wrong]` version
walk on every snapshot read.

## 7. Binding constraints

From `compose-four-areas.json`, `[derived]` unless tagged.

1. **The commit wait is 48 % of the cycle and no non-device lever touches
   it.** +40 % needs it cut by a further 0.38 to 1.71 ms a terminal
   transaction (0.76 to 1.04 ms at mid values) - a net device term of 0.31
   to 1.11 ms against the device verifier's 0.10 to 0.85 ms.
2. **The commit wait follows the sync-time distribution** `[measured]`: 8.6
   to 9.2 times the mean device sync in four runs. PostgreSQL on the same
   device reads 0.33 ms a flush; parity with that is worth 0.35 ms (+7 %)
   in the model, and more requires removing the tail - the roughly 10 ms
   mode, whose cause is not established (KG-507).
3. **The `oc_warehouse` row without HOT-1**: any package without it
   saturates the row before +40 % (utilisation 0.91 to 1.28 on today's
   hold) unless the mean hold is at its lower bound. `[measured]` The row
   did carry 2,244 to 2,368 Payments a second for 5 s in the device's fast
   state.
4. **After HOT-1 the district rows remain**: a template NewOrder holds one
   for its whole body (0.85 to 1.0 ms), and 9.1 % of NewOrders are explicit
   15-line transactions holding it across 65 round trips (the driver's
   `MAX_LINES = 14`, out of scope); the district wait grows by 0.05 to
   0.20 ms.
5. **Lock wait regrows with rate**: a direct cut of `d` ms anywhere returns
   `0.80 d`. At +40 % with nothing done on the row the warehouse wait is
   3.5 ms a Payment or more.
6. **Delivery's capacity** is `1000 / (10 w + K)` a second, 165 falling to
   71-80 inside the window, against 125 to 129 queued today and 178 at
   +40 %. Every package without DLV-1 or DLV-2 keeps the x0.90 factor.
   With DLV-1, `K` (about 60 explicit statements at about 63 µs) becomes
   the constraint.
7. **The device's byte rate at a higher throughput**: 156 MB/s as-is at
   +40 % against 111 MB/s today; 99 MB/s with CKPT-1 at 30 s. A package
   that raises throughput through the hot row and the latches with no byte
   lever puts 40 % more bytes on a device whose state already sets the
   commit wait; **the commit wait at a higher log rate is priced by no
   area**.
8. **Frame-table latch occupancy** `[measured]` 0.23 today, about 0.32 at
   +40 % unless LATCH-1 or FRAME-1 is taken.
9. **Decisions** `[source-read]`: CKPT-1's config id and mount price, and
   `log_level`, are the only levers needing no code. Every other lever of
   packages B to D that carries weight waits on the operator (§10).

## 8. Contradictions, and the reading kept

The composition lists 16 (`compose-four-areas.json`, contradictions). Those
against the task frame are in §3.3, the hot-row elasticity is in §3.2
item 1, and those between an investigator and its verifier that end in a
lever's range are in §4, under "superseded" and in the area's or the
lever's paragraph (CKPT-1, SPLIT-1, HOT-6, DLV-1, the latch wait and the
page-latch terms). The rest, and one found while writing:

| matter | the readings | kept |
|---|---|---|
| The device: bytes or flushes | investigator `[assumed]`: the slow state is the device bound by bytes (ceiling 1.3 to 1.7 ms). Verifier `[measured]`: flushes are conserved across four runs, a slow run is mostly log park, the slow state precedes the run | the verifier's ranges; 0.85 ms caps the package highs; the fast-state ceiling 1.06 to 1.19 ms is shown as a variant only |
| The device's upper bound | verifier: 0.82 ms (+18.6 %), PostgreSQL's flush rate at fixed commits a flush. Composition: commits a sync are not fixed, so parity of the sync interval is 0.35 ms (+7 %) | 0.85 ms as the range's top; 0.35 ms stated as the model's reading; the gap needs the tail removed, not the mean matched |
| The area cap in packages B, C, D | the device verifier states both "0.82 ms" and "0.8 to 1.2 ms" | 0.85 ms, not rounded up |
| The warehouse hold | investigator: 477 to 669 µs from an assumed split; verifier: the split is not established; `tps_1s` bounds hold plus hand-off at 422 to 446 µs in the best windows | both, as a hold that depends on the device's state |
| HOT-3 and LOCKPART-1; LOGLVL-1 and HOT-7 | one lever found by two or three areas with different kinds and ranges | each counted once: structural, 0.01 to 0.08 ms standalone; 0.005 to 0.03 ms |
| HOT-5 (b) against `docs/spec/sched.md` §7 | "There is no busy-poll mode"; EN-S1 removed the spin | in package C only, 0 to 0.04 ms, as a spec decision |
| Is a template's compiled body kept at `v3.6.12`? (found while writing; in no agent's contradictions) | reactor-cpu's WIRE-CALL-1: "GB-S4 built the kept compiled forms". hot-row's HOT-2: none is kept, GB-S4 is next | HOT-2's: `docs/spec/template.md:487` and `:495-496` at `90716c791` read "Not kept ... its compiled form" and "No compiled body" `[source-read]`. The reactor verifier did not catch it; WIRE-CALL-1's verdict does not rest on it |

## 9. What is not verified, and what would settle each

**Nothing was built or run: every gain is an estimate.** The gaps, each
with the measurement that would settle it (`compose-four-areas.json`,
gaps; item 3 is this file's, and item 9 carries the reactor verifier's
split beside the delivery verifier's).

1. **Whether the commit wait follows the device's bytes** - the question
   that decides whether +40 % is reachable at all. CKPT-1 itself, a
   setting: device term near 0.85 ms if it does, near 0.10 ms if not
   (§10.2). **Read at WAL-AD-002** (note, 2026-12-05,
   `bench/v3.6.12/results-wal-ad-002-s1-v3.6.12.md` §7, `DEV-GATED`, one
   rep an arm): it follows. At 30 s the device's bytes a commit were
   0.645 of 5 s's, the commit wait 2,792.2 -> 2,321.9 µs (-16.8 %, 0.47 ms,
   about midway between 0.10 and 0.85 ms), NOPM +9.5 %; the sync's tail
   was not read.
2. **Why the commit wait is 9 times the mean sync.** The sync-time
   distribution by device state and by neighbour is not collected. A
   per-sync histogram keyed "beside a body fsync / a data fsync / neither"
   on C02, or WAL-AA-001-S1's microbenchmark.
3. **The commit path's own levers** (§5): the two verifiers' verdicts, which
   are in the archive and not in this record, carried into the six-area
   composition.
4. **The Payment hold**: own work 240 to 380 µs is an assumed split of a
   statement shape that folds both templates; the hand-off gap is bounded,
   not read. A per-template shape in `sys.statement_stats`, FS-Q2's
   `held_us`, or timestamps on a unit's release and next grant.
5. **The lock-wait elasticity** beyond 1,168 to 1,382 Payments a second.
   HOT-1 behind a setting, an interleaved A/B.
6. **The commit wait at a higher log rate**: priced by no area; the model
   holds it constant.
7. **`FALLOC_FL_WRITE_ZEROES` on this xfs / dm-linear / NVMe stack**: a
   standalone probe (acceptance, written extents by FIEMAP, read-back
   zero, the first overwrite's cost). BODY-1's low end is 0 until it runs.
8. **Delivery's `K` at +40 %, and whether a Delivery that keeps up costs
   the terminals** (TXN-AA-002-S1's arm O: -14.1 % NOPM, cause unread).
9. **The explicit `COMMIT` anomaly**: of 929.9 s over 292,111 explicit
   `COMMIT`s, the 139,834 writing ones average 5.45 ms (the reactor
   verifier's split, 762 s) to 6.65 ms (the whole sum taken as theirs)
   against about 2.6 ms for a `CALL`'s commit, cause unread; up to 0.17 ms
   a terminal transaction if the 78,062 fallback NewOrders pay it, and
   about 8.1 ms of a Delivery's 38.4 ms. `sys.commit_wait_spans` by
   statement kind.
10. **`Reclaim`'s hold, the commit window's size, and whose holds the page
    latch waits behind**: one `KDS_LATCH_HOLD_CENSUS` build at C02; no perf
    profile of C02 exists for the futex and `sched_yield` share of the 458
    s of system CPU.
11. **Log bytes by relation** (REC-1, CKPT-2, the hot set's size are
    derived, not counted): WAL-AC-001-S0's and WAL-AD-001-S0's censuses on
    C02.
12. **Rep-to-rep CV after any package** (today 1.3 %; the 5 % line):
    unmodelled.
13. **The mount and the log kept at 15 s and 30 s on 8 cores** under C02's
    record mix.
14. **The x8 scaling of one-core counters**, good to about 6 %.
15. **The Delivery model's error**: its p90 misses the measured value by up
    to 21 s, so every rt90 margin under about 20 s is unresolved.
16. **The reactor's wake latency a round trip** (KG-502, unmeasured): the
    engine's only handle on the explicit 15-line NewOrder's district hold.

**The verifiers' missed levers, carried as gaps with no gain counted**
(the five verdicts' `missed_levers`):

- *Device.* An image owed per replay range instead of per copy
  (`[quiet-wrong]`; up to 29 % of the log). A pacing controller for the
  cadence run. Fewer or range-limited per-step data-file syncs (KG-498 and
  KG-508 attribute 16 to 21 % of `w3_sync_wait` + `w4_sync` to syncs
  beside a data sync). A recycled undo page's image that its own
  `PAGE_INIT` wipes. The commit path's tail-page rewrite, 9 % of device
  bytes, scaling with syncs. Reactors' blocking log writes
  (`sysio.wal_write`, 61 to 73 s a window).
- *Hot row and latches.* A woken waiter probing its unit before the
  statement is re-dispatched (about 2.9 M losing re-runs of about 25 µs;
  estimate 0.02 to 0.07 ms, confidence low). The page latch's yield policy
  (at least 468 M `sched_yield` calls a window). The window latch's sleeps
  and the frame-table latch inside the district hold, unpriced as hold.
  `StillOwned`'s two fetches a bind. A per-partition fence count, or a
  bounded window declared as tuple units, as smaller forms of LOCKPART-1.
  The oldest-order walk's first-leaf loop started at the lower bound, for
  the window latch's line traffic (the delivery verifier refuted it as a
  cycle lever, DLV-4).
- *Delivery.* A stateless pair (DLV-3's scan plus one frame-table hold a
  chain hop: 0.3 to 0.5 µs a leaf would read p90 4 to 73 s at x1.4,
  specific to this 600 s cell). DLV-1's table shape (2-way sets). Kept
  compiled chains for named keyed DML (`K` -0.1 to -0.4 ms, `[assumed]`).
- *Reactor.* A holder-scoped no-park: a reactor skips the idle block only
  while one of its sessions holds a lock with a waiter inside an explicit
  transaction. The `COMMIT` reply sent when the durable point is
  published, not when the parked task is next polled (`w5_resume` 0.118 ms
  of the cycle). The oldest-order read's slice yields (1.0 ms of a
  Delivery's 38.4 ms). `cores` below 8, an unmeasured setting fixed at
  database creation. The reactor time of futile lock re-runs (149 s a
  window).

## 10. What is the operator's, and CLA's proposal

### 10.1 Every decision a lever waits on, by document

CLA proposes none of these as decided. A lever is not opened by this file.

| document or decision | what it would have to say | levers |
|---|---|---|
| `docs/spec/txn.md` §5 | whether a unit may be asked before its statement outside EN's one re-run; the re-run rule for a body statement | HOT-1, HOT-6 |
| `docs/spec/template.md:207-208`, `:232-233`, §4 | a body statement's wait; "the server retries no call"; a `SELECT` "read whole before the commit"; a `CALL` that yields between statements | HOT-1, HOT-6, HOT-4, REACT-HOL-1, WIRE-CALL-1 |
| `workorder-txn-aa-002-why-delivery-falls-behind.md`: TXN-AA-002-Q3 (b), TXN-AA-002-R6 | a per-leaf fact a reader trusts - the operator's own mark; the bypass structure's spec class and hard invariant 10's letter; whether a state-free pass is inside the mark | DLV-1, DLV-3 |
| `docs/spec/heap-and-tuple.md` §5 (DK-R5), and a new BTREE-category order | a leaf removed from a chain | DLV-2 |
| `workorder-wal-ad-001-page-images-and-checkpoint-cadence.md`: WAL-AD-001-Q4, WAL-AD-001-Q3; the archive's config id | the cadence for a cell, a mount bar, the id of a configuration that differs in a setting | CKPT-1 / COMMIT-1 |
| `raft-marks-2026-12-04.md` §5, §6; `docs/spec/wal.md` §4.1 | reopening the body line the operator ended, as DG's unmeasured P5; whether a device's write-zeroes claim is trusted | BODY-1 / COMMIT-3 |
| `workorder-wal-aa-001-log-written-direct.md`: WAL-AA-001-Q0, WAL-AA-001-Q6; `docs/spec/wal.md` §2 | opening the order; the I/O backend | LOG-1 / COMMIT-4 |
| `workorder-io-ab-001-data-file-direct.md` | opening the order | COMMIT-5 |
| `docs/spec/wal.md` §11 step 3 (BI-Q5 (a)); `docs/spec/page.md` §5 | what the publish writes | CKPT-2 |
| AT-S8, DH-Q10 (a), BI-Q7 (a); `docs/spec/wal.md` §11 | per-core checkpoints and the fold's age, ruled twice already | CKPT-3 |
| `workorder-wal-ac-001-update-redo-as-changed-bytes.md`: WAL-AC-001-Q0, WAL-AC-001-Q8 to WAL-AC-001-Q10 | opening; a format event | REC-1 |
| `workorder-btree-aa-002-where-a-mid-chain-leaf-divides.md`: BTREE-AA-002-Q0, BTREE-AA-002-Q1, BTREE-AA-002-Q3 | opening; the cut and its fallback | SPLIT-1 |
| `workorder-txn-aa-001-what-a-contended-row-waits-for.md`: TXN-AA-001-Q1 (CLA's proposal), TXN-AA-001-Q5 (the operator's); AR0-M2 | the spin's kinds, bound and default; the latch primitive | LATCH-1 / LATCH-SYS-1 |
| `instructions/v3.4.0/workorder-cw-optimistic-page-read.md`: CW-Q10 | reopening CW on a saturated cell | FRAME-1 |
| BP-Q15 (b), KG-141 | the fence probe as its own order | HOT-3 / LOCKPART-1 |
| `docs/rules/rules.md` §3, `docs/spec/txn.md` §4.1; AN-Q3 | a commit read with no latch | WINDOW-2 |
| `docs/spec/sched.md` §3, §4, §7, §9; FZ-R6; a new `kds.conf` key | the idle policy, FIFO inside foreground, "no busy-poll mode" | HOT-5, REACT-HOL-1, REACT-PARK-1 |
| `docs/spec/txn.md` §4.2; EQ-Q2 (a) | what a read-only `COMMIT`'s durability promise covers - the operator's own mark | TXN-RO-1 |
| `include/kds/txn/trx_id.hpp`'s `[PROPOSED]` constants; KG-187 | the burn threshold | WINDOW-3 |
| GB-Q8, GB-R9, as marked | nothing new | HOT-2 |
| none found in a spec | `docs/spec/txn.md` §4.1's reclamation text restated; an order to carry the proof | WINDOW-1 |
| none for the setting | a comparability note against `KDS-0013` and `KDS-0015`; whether it takes a config id is the archive's rule `[assumed]` | LOGLVL-1 / HOT-7 |
| outside the frame, reported for the operator's ruling only | `kMaxTemplateParameters = 16` with the driver's `MAX_LINES = 14` (IMP-001): the largest single cause both the hot-row and the reactor area found | - |
| `CLAUDE.md`, "A measurement names its method" | the method of any measuring stage is the operator's, asked when the stage opens | every measurement of §9 |

### 10.2 CLA's proposal for the first measurement - a proposal only

**Proposal** `[design]`: CKPT-1 on C02 - `checkpoint_interval_ms = 15000`
and `30000`, three reps each, the binary and every other setting as
`KDS-0015`, under the method the operator names.

- **Basis**: it is a setting, so it needs no build, no proof and no spec
  change, and the image is still owed after every copy. It is the cheapest
  test of the whole device question: it reads whether the commit wait
  follows the device's bytes, which decides whether the device term is
  near 0.85 ms or near 0.10 ms, and with it whether +40 % is reachable at
  all (§7 item 1).
- **Readings**: mean `device_sync` and its tail and the commit wait
  (`sys.commit_wait_spans`), per-second tps against run ends, device MB/s,
  `pool_fetch_image_bytes`, `contention_checkpoint_pages_written`,
  `wal_rolls`; then a `kill -9` under load and `recovery_*` for the mount.
  The investigator's falsifier: device bytes a transaction fall by 25 % or
  more and NOPM stays within 5 %.
- **Trade-off**: it measures the lever with the widest range (0.10 to 0.85
  ms) and says nothing about the hot row or Delivery; by the model
  Delivery's rt90 fails in every rep of it, so no arm of it can be a
  penalty-free result. At 30 s the replay range is 270 s and the dirty
  table passes `CHECKPOINT_BEGIN`'s cut on every run, a path rare today.
- **Constraint**: six reps of 120 s + 600 s are 72 minutes of run time
  `[derived]`, above the 25-minute stage budget of `CLAUDE.md`. Effect:
  only the operator lifts it, or the arms are cut.
- **What it waits on**: the operator's go-ahead, the method, a config id
  for each arm, and the budget. WAL-AD-001-Q4's default is not touched by
  a cell's setting.

## 11. The archive

`bench/v3.6.12/archive/c02-engine-levers-2026-12-05/`, written with this
file on `c02-engine-levers-report` from `c2581e94d`. Its `README.md` says
what each file is: the composition (`compose-four-areas.json`), a
`findings` and a `verdict` file for each of device-write-load, hot-row,
latches, delivery and reactor-cpu, the investigators' and verifiers'
running notes, the three workflow scripts as run (`workflow/`) and 92
python files of the agents' arithmetic (`scripts/`). The JSON and the scripts are as the agents
produced them and were not re-run. There is no commit-path findings file;
the commit path's two verdict files and their addendum were added after
this file was begun and are outside it (§1.3, item 3).

## 12. The review of this file

Reviewed in place by a second CLA agent on `c02-engine-levers-report`,
begun on the tree from `c2581e94d` and ended over `142acae6b` (the
coordinator's commit of the record as written), 2026-12-05 05:53 UTC,
documents only; nothing built or run.

- **Figures**: every lever's verdict, kind and range, every package's
  lever list and bounds, the binding constraints and the gaps were compared
  with the archive's JSON by script and by reading; the reps, the score and
  the smokes of §1.1 were recomputed from `driver.json`, `run.json`,
  `registry/score.json` and `lib/score.mjs`; §5.1 was compared with the
  notes line by line and §5.2's ranges with the workflow's arguments in the
  session's log.
- **Citations**: 51 `path:line` opened on `c02-engine-research` at
  `90716c791`; 50 say what is claimed, and one of the commit-path
  investigator's is re-cited (`src/txn/manager.cpp:362` is a comment's last
  line, the `Release` is at `:363`; §5.1).
- **Corrected**: §0, §1.3 item 3, §5, §9 item 3 and §11, which said the
  commit-path verifiers were still running and nothing of theirs existed:
  their verdicts arrived after this file was begun and the coordinator
  added them to the archive during the review, outside this record; §3.3,
  whose `w5_resume` 119 µs is rep 1's answering core's
  and not rep 3's; §9 item 9, where 929.9 s is every explicit `COMMIT`'s
  and not the writing ones' alone; §5.2, COMMIT-3's first form named as the
  rejected pool; §4.3, the verifier's reason for LATCH-1's window part;
  §6, WINDOW-3 named as in no package; ids written whole in §4.1 and
  §10.1.
- **Cut**: nine rows of §8 that repeated §3.2, §3.3 or §4 (three figures
  only they held moved to §3.3, §4.2 and §4.3), and §11's table, which
  repeated the archive's `README.md`.
- **Not re-derived**: the agents' own figures from `collect.json` and
  `engine.log` (§1.2). No figure of the commit-path verifiers' output was
  read into this file.

## 13. Orders written from this record (note, 2026-12-05)

Appended by CLA on worktree `c02-milestone-orders` from `5a2715905`, on
the operator's words of 2026-12-05 (*"create milestones appropriately"*).
Each is **written, not opened**; none decides an item of §10.1. Only levers
no existing order owns were given an order; the others stay with theirs
(LATCH-1 TXN-AA-001-S1, LOG-1 WAL-AA-001, SPLIT-1 BTREE-AA-002, REC-1
WAL-AC-001, HOT-2 GB, COMMIT-5 IO-AB-001).

| order | levers | needs the operator's own mark |
|---|---|---|
| `workorder-wal-ad-002-checkpoint-cadence-on-c02.md` | CKPT-1 / COMMIT-1 (§10.2's first measurement) | the method, the budget, the default |
| `workorder-txn-aa-003-reclaim-skips-the-window-latch.md` | WINDOW-1 | none to build; the close's method |
| `workorder-txn-ab-001-call-claims-its-keyed-rows-at-its-head.md` | HOT-6, then HOT-1 | HOT-1 (`txn.md` §5); HOT-6's side of the conflict |
| `workorder-btree-ab-001-emptied-leaf-out-of-the-walk.md` | DLV-3, then DLV-1 or DLV-2 | DLV-1 / DLV-2 (TXN-AA-002-R6) |

Still owed and given no order: the six-area composition (§1.3 item 4).

Note, 2026-12-05, later the same day: WAL-AD-002 was opened and closed
under auto gate (§9 item 1 carries its reading), and the operator then
marked its Q5: **the engine's default `checkpoint_interval_ms` is 15,000**,
moved with no measurement of 15 s (`raft-marks-2026-12-05.md` §2). The
figures of this record are `KDS-0015`'s, whose config names 5,000; CKPT-1
as a setting of the cell is not marked.

Note, 2026-12-05, later again: on the operator's words
(`raft-marks-2026-12-05.md` §3) one more order was written from this
record, not opened: `workorder-sched-aa-001-what-a-woken-task-waits-for.md`
(SCHED-AA-001), for HOT-5, REACT-PARK-1, REACT-HOL-1 and §4.5's rejected
WAL-writer kick, exploratory. It decides no item of §10.1; the three
levers' verdicts and the kick's rejection stand as written here.
