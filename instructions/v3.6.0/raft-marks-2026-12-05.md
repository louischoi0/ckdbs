# Raft marks - 2026-12-05

The operator's words of 2026-12-05 (KST), recorded in English. Sections
are appended as words arrive; an order's own stage log may carry earlier
marks of the same day.

## 1. BTREE-AB-001-Q1 marked (b): an emptied leaf unlinked by the retire, its page freed after a grace

| | |
|---|---|
| **Words** | On KG-520 (an emptied leaf stays in the chain; `oc_new_order`'s leaves 700 -> 5,902 in 600 s, against PostgreSQL, whose index vacuum takes an empty page out of the chain), *"It has to be retired at once and its page allocated."*; to CLA's answer - the unlink at once, but the page's reallocation after a grace, since a walk parked holding the leaf's id fetches it again by id (`src/exec/step_vm.cpp:2724-2745`, DE-Q8) and would read the page's next owner (`[quiet-wrong]`) - *"Go with the grace. To dev."* |
| **Mark** | **BTREE-AB-001-Q1 (b), F3, the operator's own mark** (TXN-AA-002-R6 met for F3): the engine's retire unlinks a btree leaf left with no keyed slot at once (left sibling, leaf and parent exclusive, one logged record), the leaf marked removed with its right link kept, and its page freed only after a grace outlasting every task that could hold its id. F2 and BTREE-AB-001-Q3 withdrawn. Recorded by CLA in a claude.ai session on `btree-ab-001-q1-unlink` from `e319e6c54` (`origin/dev`), documents only; nothing built, run or measured |
| **CLA's proposal not taken** | Q1 (a), F2 (a droppable bypass table): one or two stages, nothing on disk. The operator's F3 is persistent and bounds the chain across restarts |
| **Adopted with it, under the standing go-ahead** | BTREE-AB-001-Q7 (a): F1 (S1, no stored fact) kept beside F3 until S3 lands; the operator's words left it unanswered, and it is not `[quiet-wrong]` |
| **Does not settle** | the grace's form (BTREE-AB-001-Q5) and the unlink's record and a crash before the free (BTREE-AB-001-Q6), both `[quiet-wrong]`, the operator's, proposed at S2; whether a parent's leftmost child and an emptied parent are removable (S2); the close's method (Q4) |
| **Recorded at** | this file; `workorder-btree-ab-001-emptied-leaf-out-of-the-walk.md` (status, §0a, §2, §3, §4, §5, §6, §7); `index.md`; `milestones.md` |

## 2. WAL-AD-002-Q5: `checkpoint_interval_ms` defaults to 15,000; not measured

| | |
|---|---|
| **Words** | After WAL-AD-002 closed with Q5 left to the operator, at about 09:25 UTC, to the Claude Code session that had written the order: *"notify current session: checkpoint interval default = 15s, rafted, marked. don't measure about it, just start from this issue"* (given in English in an interactive session, spelling normalised) |
| **Mark** | **WAL-AD-002-Q5: the engine's default `checkpoint_interval_ms` is 15,000** `[operator]`, **moved with no measurement of it** `[operator]`: the 3-rep set of 5 s, 15 s and 30 s that CLA proposed at the close (WAL-AD-002 §4, Q5's proposal (b)) is not run, and no overhead A/B is run for the change. It replaces WAL-AD-001-Q4's "keep 5,000 ms", which was CLA's proposal adopted under auto gate and not the operator's word (`raft-marks-2026-12-04.md` §7) |
| **CLA's reading and what CLA did** | `[design]` "start from this issue" is read as this change applied first, in this session; it opens no other order. Applied by CLA on worktree `c02-milestone-orders`, branch `wal-ad-002-q5-checkpoint-default-15s`, from `b11d63b7a`: `Expeditor::Config::checkpoint_interval_ns` (`include/kds/server/expeditor.hpp`), `kds.conf.sample`, `manual/server/server.md`, `docs/spec/client-manual.md`, `docs/spec/wal.md` §10, `known-gaps.md` KG-034 |
| **What the figures behind it are, and are not** | `[measured]` 5 s and 30 s only, on C02 at eight cores, one rep an arm, `DEV-GATED` (`bench/v3.6.12/results-wal-ad-002-s1-v3.6.12.md`): at 30 s the device's bytes a commit 0.645, the commit wait -16.8 %, NOPM +9.5 %; the mount after a `kill -9` at 30 s 24.51 s over a 6.98 GB replay (`results-wal-ad-002-s0-v3.6.12.md` §2a). 15 s lies between the two arms and was run nowhere: its image bytes, commit wait, replay range and mount are unmeasured; the one estimate is KG-034's, at low confidence |
| **Found while applying** | WAL-AD-002 had been opened and closed by runner runs 1796452121849, 1796454140723 and 1796455825014 (auto gate on) between its writing and these words, while `milestones.md`'s row and `index.md`'s row still read "written, not opened"; both rows are corrected with this mark. `[source-read]` What follows the default and names no interval of its own moves with it: `tools/eqbench/servers.sh`'s `kds-up` writes a config with no `checkpoint_interval_ms`, so an eqbench A/B whose arms straddle this change compares two intervals; a restore to a time resolves to the checkpoint cadence (`docs/spec/backup.md`, "the resolution is the checkpoint cadence"), now 15 s at the default where it was 5 s |
| **Does not settle** | the C02 cell's own setting: `KDS-0015` names 5,000 in the perf archive and is not the engine's default, and a cell at 15 s is a new config id there; a mount bar (WAL-AD-002-Q3 (a) set none); the 30 s arm's unexplained 4.5 s maxima (results file §6 item 3); whether `kds-up` pins an interval; whether TXN-AA-003 or TXN-AB-001 is opened (BTREE-AB-001 was opened the same day in workflow mode, under auto gate) |
| **Recorded at** | this file; WAL-AD-002 (status header, §4, §8); `docs/spec/wal.md` §10; `known-gaps.md` KG-034; `c02-engine-levers-2026-12-05.md` §13; `index.md`; `milestones.md` |


## 3. SCHED-AA-001 written, not opened: the reactor's wake-side levers in one exploratory order

| | |
|---|---|
| **Words** | In a claude.ai session, about 11:34 UTC, after CLA's answers on which milestones deal with waits, wakes and waiters: *"Write a milestone that deals with the content below and push it to dev"* (given in Korean, rendered here), the content being four items quoted from CLA's answer: HOT-5 (a woken waiter polled first in its round, a spin before the idle block; weakened; partly reverses EN-S1), REACT-PARK-1 (a spin before the idle block and a block ceiling under 1 ms; weakened; the sign can be negative), REACT-HOL-1 (a `CALL` body's poll bounded, lock holders served first; weakened), and the WAL writer's kick of every core with a durable waiter after each sync |
| **Mark** | **One order is written for the four and pushed to `dev`** `[operator]`. It is not opened: the words ask for an order, not a run, and no item of it is marked |
| **CLA's reading and what CLA did** | `[design]` Written as **SCHED-AA-001**, a new milestone in a new category `SCHED` (`docs/rules/rule-document-ids.md` §4, row added), exploratory: the record's verifiers weakened three of the four and the record rejected the fourth as CPU-only, and no file measures a kicked reactor's kick-to-poll latency, so the order measures first, spikes each change, and builds only what passes its bar on the operator's mark (its R1, Q4). FZ-R6 makes a lever on the pick inside `foreground` or the idle policy an order of its own; this is that order. Written on `sched-wake-order` from `1cd7b5dac`, documents only; nothing built, run or measured |
| **Found while writing** | CLA's earlier answer of the session had listed the WAL writer's kick as "in the investigator's notes only, unverified"; `c02-engine-levers-2026-12-05.md` §4.5 lists it among the reactor area's rejected ideas ("CPU-only"), which CLA corrected in the answer before these words. The order states the rejection and reads the kick as a count first (its H5) |
| **Does not settle** | whether the order is opened and how far (SCHED-AA-001-Q0); `sched.md` §7's "There is no busy-poll mode" (Q1), §4's FIFO inside `foreground` (Q2), a `CALL` that pauses between statements (Q3); what is built (Q4); the method (Q5); whether the kick is a `WAL` order instead (Q6) |
| **Recorded at** | this file; `workorder-sched-aa-001-what-a-woken-task-waits-for.md`; `docs/rules/rule-document-ids.md` §4; `c02-engine-levers-2026-12-05.md` §13; `index.md`; `milestones.md` |

## 4. BTREE-AB-001 closed by the operator's decision: arm B adopted, its two p99 cells accepted

| | |
|---|---|
| **Words** | At 22:09 (KST), 13:09 UTC, after runner run 1796471692236 stopped BTREE-AB-001's close on a measured p99 regression (NewOrder +10.0 %, Payment +21.9 %, one rep an arm), given in Korean and rendered here: *"Adopt B and bring it into dev"* and *"Mark BTREE-AB-001 as the operator's decision and close it."* |
| **Mark** | **BTREE-AB-001 closed** `[operator]`: arm B of the close's measurement (`93b80f164`, `unlink_emptied_leaves` and `pass_emptied_leaves` on, `KDS-0017`) is adopted as measured, and its NewOrder p99 +10.0 % and Payment p99 +21.9 % are accepted for this close; no re-gate is run; the work branch is merged into `dev` |
| **CLA's proposal not taken** | lift the budget and re-gate: a reversed pair, three reps an arm and a settings-off B arm, about 80 minutes (`bench/v3.6.13/results-btree-ab-001-close-v3.6.13-14-g93b80f164.md`, Recommendation) |
| **Does not settle** | the two settings' defaults (both stay off); BTREE-AB-001-Q5 (a'), still flagged for the operator's reversal; the p99 cells' cause, unread |
| **Recorded at** | this file; `workorder-btree-ab-001-emptied-leaf-out-of-the-walk.md` (status, §3 Q4, §7 "Closed"); the results file above; `index.md`; `milestones.md`. Recorded by CLA in runner run 1796476159194 on `wf-btree-ab-001` from `7e6b08990`, documents only |
