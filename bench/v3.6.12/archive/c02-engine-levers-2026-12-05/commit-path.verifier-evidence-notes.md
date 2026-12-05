# notes-commit-path-verify (adversarial verifier, lens: evidence and arithmetic) - running notes
Source root: /home/ukjin/workspaces/ckdbs/.claude/worktrees/c02-engine-research (v3.6.12, 90716c791). My scripts: scratchpad/vcp/*.py

## Re-derived (all reproduce from collect.json / driver.json / cklines)
- w3 1774.6/1675.7/1849.2/2511.2 us; w4 965.0/932.8/1031.1/1396.5; device_sync 1,522,497 @317.3 us etc; commits/sync 1.165/1.153/1.175/1.372; data_sync 14,071 @6.78 ms; beside_data 54,484 @1,819 us. OK.
- device bytes rep1 66.68 GB = log 20.04 + body 20.00 + ckpt counter 19.14 + 7.50 residual. BUT checkpoint run lines in window sum pages 1,976,259 (16.2 GB), counter contention_checkpoint_pages_written 2.337 M (19.1 GB): 18 % apart; residual is 7.5 to 10.4 GB.
- os 'flushes' field is constant (1086058 both ends); 'flush_ms' delta 1,524,754 = the flush COUNT (fields mislabelled by the collector). set-aside: 1,551,333 flushes vs 1,113,346 writer syncs -> foreign writer issued ~0.43 M flushes.
- ts.py regression (tps = 2935 - 948 ck + 796 body) uses a clock offset 1 s early ((max(u-e)-1+min(u-e))/2); timeline.py's (median+0.5) is right: tps = 3604 - 2416 x ckfrac reproduces (3632-2517, 3610-2568, set-aside 3165-2152).
- checkpoint: 120 runs/window, start cadence 5.000 s exactly (exogenous), wall sum 112.8 s, 39 short/81 long. log_park 67.5 s of the 112.8 s: a run is long because the LOG sync it waits on is slow.

## Causality of the regression (my event study, vcp/ev1.py, view.py)
- tps by second relative to run start (start at .91 of second 0): all runs -1:3547 0:3339 +1:2375 +2:3168 +3:3368 +4:3531 (rep1). Phase-locked dip is real (cadence exogenous): if every second ran like the best phase: +11.9 %; like the mean of the 3 best: +8.1 %. NOT the regression's +14.4 %.
- same work, two costs: short run 17.6k pages in 334 ms (log_park 97 ms), long run 14-18k pages in 1.1-2.2 s (log_park 0.6-1.8 s). Run length follows state before the run: pre-fast (>=4000 tps) mean wall 521-714 ms, 22-48 % long; pre-mid 1,086-1,156 ms, 77-89 % long.
- tps declines 2-3 s BEFORE a long run starts (e.g. rep1 s109-113: 4685 4097 3557 3073 2116, run starts 113.91). So ckfrac is endogenous: slope -2416 is confounded.
- pattern S,L,L(,L): fast phase 5.5 s then slow 10.9 s, cycle 16.3 s (vcp/phases.py). slow-phase durations tightly 9-13 s.
- PostgreSQL PGS-0004 same host: fast (>=4000) 48 % of seconds at 4,830 tps; slow (<2500) 30-32 % at ~1,990; fast phases 15.5 s, slow 14 s, cycle 29-31 s. KDS fast-class tps 4,764 = PG's 4,830. Set-aside rep: fast phases 3.2 s, slow 10.5 s.
- fast-phase length vs device ingest in the fast phase: PG ~112 MB/s -> 15.5 s; KDS ~163 MB/s -> 5.5 s; set-aside ~199 MB/s -> 3.2 s. Fits Tf = C/(R - D), C ~ 0.2-0.44 GB, D ~ 84-105 MB/s (3 points, 2 parameters; sensitive to how bytes are split by phase). [derived, model]
- body build: asked at half a segment (stream.cpp:549-557), so roll-time gate samples (the investigator's 892 samples) are blind to it. 12 isolated builds outside checkpoints: tps s-1 2835, s 2151, s+1 3222 (-24 %); in fast-class seconds no dip (4605 vs 4573).

## Prior work that the levers' basis missed
- KDS_WAL_SEGMENT_POOL does not exist at v3.6.12: commit 358011996 (v3.6.8-2) deleted the pool on the operator's word after WAL-AB-004-Q1 (c) ended the line. Measured 4 times (WAL-AB-001-S4/S5 DEV-ASIS, WAL-AB-002-S3 DEV-GATED 6,088 vs 6,295-6,319 tps, WAL-AB-003-S1 DEV-FIXED, WAL-AB-004-S1 DEV-GATED 6,166-6,614 vs 5,862-6,840): device bytes -14..-20 % a tx, rate never outside A/A. Segment format 3 / superblock 44 (keyed tag) stays.
- GF-S1: no-body arm spans -64..-79 %, rate inside A/A at 4 and 8 cores (2,418 vs 2,167/2,392), KG-511 flush wait-out 0.5-2.2 ms a commit. Paced body build: -3.9/-5.3 % of spans, inside A/A.
- KG-507: the 8.2-16.4 ms class (38-48 % of w3+w4 in scenario 5) is seen by a lone syncer on an idle host; data file off the device leaves it; no body leaves as many.
- GE: block layer runs one cache flush at a time; buffered RWF_DSYNC = write + fdatasync (H5 refuted); the flush-free FUA write is O_DIRECT's only -> WAL-AA-001 (written, not opened) is the one arm never run.
- WAL-AD-001-S1: 30 s interval: images -83..-85 %, log -8.4..-12.4 % a commit; rate inside A/A (S5_4: 4,833 vs 4,654/3,523; no cadence 4,828); Q4 keep 5,000 (CLA under auto gate). 45 s mix, one run a cell, scenario 5.

## Round 2
- gate waits at rolls by class x place (vcp/gatex.py, 893 rolls, 3 kept reps, sum 2,167 ms): >=16 ms: 21 rolls = 34.5 % of the sum, 19 of them inside a checkpoint run (32.5 %); 8-16 ms: 90 rolls = 42.7 % (in-run 27 = 12.8 %, <=1 s after 22 = 10.7 %, elsewhere 41 = 19.2 %; rate a roll 20 % in-run, 8-9 % elsewhere = KG-507's mode, present everywhere); 1-8 ms 19.1 %; <1 ms 3.6 %.
- phase-locked bound for ALL checkpoint in-run effects: best-phase +11.9/+12.0/+13.0 %, mean-of-3-best +8.1/+8.9/+10.8 % (rep1/2/3) -> cycle 0.39 to 0.60 ms. Loss a long (>=0.5 s) run ~2,600 tx, a short run ~500.
- commits a releasing sync: rollup releasing_syncs 1,537,269 for 1,774,019 commits = 1.154; the 1.45 figure is wal_group_commits/wal_group_batches (one core's drain batches).
- checkpoint pages: counter 2.337 M includes publish batches (checkpointer.cpp:367, 649, 929); run lines' pages (steps) 1.976 M.
- engine.log in window (rep1): 4,509,322 lines, 0.887 GB, 4,500,902 TXN_CONFLICT refusals logged at WARN (3,998,721 oc_pay CALLs): part of the 7.5 GB "other".
- score.mjs:19: rt90 counts a type if ANY rep fails -> KDS-0015 already pays Delivery's 0.10; any terminal-side gain raises queued deliveries.
- set-aside elasticity: sync mean +49.2 % -> commit wait +41.2 % (0.84) -> cycle +0.886 ms = 0.75 x the per-terminal commit-wait rise (lock wait/term -0.22 ms) -> NOPM -14.6 %. Ceiling: every second at the fast-class rate = x1.51 = 1.77 ms.
- Verdicts: C1 confirmed 0.25-0.8; C2 weakened 0.1-0.4; C3 weakened 0-0.6 (pool deleted, 4 A/Bs no rate gain); C4 confirmed, range widened 0-0.8 (unmeasured; GE H5 was buffered); C5 weakened 0-0.15. Combined, overlaps removed: 0.3 to 1.2 ms.
