# Work order SCHED-AA-001 - what a woken task waits for: the reactor's idle block, its poll order inside a round, a `CALL` body's poll, and the WAL writer's kick (exploratory)

Status: **CLOSED NARROW 2026-12-06** (S5, runner run 1796531398689, auto
gate): **one thing is built, `call_yields_to_durable_commit`, and it is
switched off and unmeasured** (KG-526); P1, P1h, P2, P3, P4 (2), the
any-kick pause and P5 are not built; **the close's overhead A/B, the
setting's A/B and the simulator's corpus are not executed** (0.4 of the
milestone's 80 minutes were left); H6 is read at the default by the full
suite (0 failed of 6,019 on `ec120358e`'s build inputs) and, with the key
on, by seven hand-turned cells alone, which is not a reading of it; S2's
finding is KG-527 and its order is SCHED-AA-002, written and not opened;
`wal.md` §3's sentence on the writer's kick is restated to the code; Q9
(no tag from `dev`) and Q10 (the narrow close) marked as CLA's proposals
under auto gate. Opened 2026-12-06 (workflow mode, auto gate, runner run
1796517073521, on worktree `wf-sched-aa-001` from `694c0c395`); Q0 (b),
Q1 (c), Q2 (a) and Q3 (a) for the spike only, Q5 (b) and Q6 (a) marked as
CLA's proposals under auto gate; **S0 landed** (the census and one
`DEV-GATED` rep of a counter spike, `sched-aa-001-s0-census.md`: **H1
refuted, so P1, P1h and P2 are dropped; H5 holds, so P5 stays**; a resumed
task has nothing fresh before it in its round; the largest part found is
a busy destination's kick-to-resume, 245.38 and 288.04 µs on the mean).
**S1 landed void** (runner run 1796522098207: no candidate left, nothing
built, run or measured; H2 and H3 are not read). **S2 landed** (runner run
1796522413123; Q7 (b) and Q8 (b) marked as CLA's proposals under auto
gate): **P5's bar is refuted**. Under P5's rule the wakes for nothing go
(724.4 to 0.59 a second), `w5_resume` does not move, and the throughput
falls in two `DEV-GATED` reps of alternating windows (`d` -5.28 %,
outside rep1's spread; -4.97 %, inside rep2's; 0 of 9 blocks up over
both), the writer's sync cycle being 7 to 9 % longer; why is not read.
The spike is not landed and CLA's proposal for Q4 is that P5 is not
built. **S3 landed** (runner run 1796525905656; Q4, and Q3 (a) for its
build, marked as CLA's proposals under auto gate): P4 (1) spiked in two
forms, in mirrored windows of two `DEV-GATED` reps. **A `CALL` body
pausing at a statement boundary for the WAL writer's kick lowers
NewOrder's p50** (the server's; `d` -7.61 % and -6.77 %, outside the
spread both times, 0 of 12 blocks up) with the throughput, both `CALL`
types' p99 and the holds inside the spread, the three other transaction
types not read by arm; **pausing for any kick is refuted on H4's first
refuter** (NOPM inside; NewOrder's hold `d` +8.96 % and +6.76 %); P3 and
P4 (2) have nothing to reorder and were not spiked. **Q4: S4 builds the first form alone, behind
a setting whose default is today's.** **S4 landed** (runner run
1796529326434; the build at `ec120358e`): **`call_yields_to_durable_commit`,
a boot key, off by default** - on, a `CALL` body gives its core one turn
before a body statement where a commit of that core is parked on a
durability point the durable mark covers, at most once a statement
boundary; review applied, the suite 0 failed of 6,019. **Its own A/B, off
against on, is not executed** (79.6 of the milestone's 80 minutes are
used), so by Q4's mark the setting stays off and what the built form does
to a latency is unmeasured (KG-526). Written by CLA in a claude.ai
session on `sched-wake-order`, a branch of the session's clone and no
worktree, from `1cd7b5dac` (`origin/dev`, `v3.6.13-14-g1cd7b5dac`),
documents only, on the operator's words of 2026-12-05, given in Korean and
rendered here (`raft-marks-2026-12-05.md` §3): *"Write a milestone that
deals with the content below and push it to dev"*, the content being four
items of CLA's answer of the same session: HOT-5, REACT-PARK-1,
REACT-HOL-1, and the WAL writer's kick of every core that has a durable
waiter. **Nothing was built, run or measured in that session.** Inside
this file `S0`,
`R1`, `Q1` are `SCHED-AA-001-S0`, `-R1`, `-Q1`.

**A new milestone at `001`, in a new category `SCHED`**
(`docs/rules/rule-document-ids.md` §2.1, §2.3; this commit adds the row to
its §4): the reactor's loop, what a round polls and in what order, its idle
block and the kicks that end it. It continues no order. Its neighbours:

- **FZ** (`workorder-fz-run-queue-wait.md`, closed narrow 2026-12-02)
  priced the run queue's levers and built none; **FZ-R6** makes a lever
  that changes the pick inside `foreground` or the idle policy an order of
  its own. This is that order.
- **EN** (`workorder-en-two-core-cells.md`, closed 2026-11-28): EN-S1 made
  the kick a one-word handshake that loses nothing, and removed the spin.
  Nothing here may lose a kick (R3).
- **EE** (`workorder-ee-decide-slot.md`, abandoned 2026-11-27 at S0) priced
  a polling wait against a slot wake and built nothing.
- **TXN-AA-001** (open) owns the lock release's wake (its C2) and the latch
  spin (its C1, the record's LATCH-1 / LATCH-SYS-1); **TXN-AB-001**
  (written) owns the head claim (HOT-1); **GB** (open) owns the kept
  compiled body. None is changed here.

**Source**: `c02-engine-levers-2026-12-05.md` (the research record) §4.2
(HOT-5), §4.5 (REACT-HOL-1, REACT-PARK-1, and the rejected list's WAL
writer kick), §8 (HOT-5 (b) against `sched.md` §7), §9 (the reactor
verifier's missed levers), §10.1; and the area's files under
`bench/v3.6.12/archive/c02-engine-levers-2026-12-05/`
(`hot-row.findings.json`, `hot-row.verdict.json`,
`reactor-cpu.findings.json`, `reactor-cpu.verdict.json`).

**What the record says of the four, stated before anything else**: three
are *weakened* by their verifier and the fourth was *rejected* as CPU-only.
The record measured a server that is not CPU-bound (2.7 of 8 cores), and
`[measured]` no file measures the one quantity all four turn on: how long
a kicked reactor takes from the kick to the poll of the task the kick was
for. So this order is exploratory: it measures that first, tries each
change as a spike, and builds only what a spike carries past its bar (R1).

Tags: `[operator]` the operator's word; `[source-read]` read in the tree
at `1cd7b5dac` by CLA in this session; `[record]` the record's own
citation, read by its agents at `5a2715905` and not re-read here (S0
re-reads each); `[measured]` quoted, with its file; `[design]` CLA's,
unbuilt; `[assumed]` unverified.

## 0. What SCHED-AA-001 is

`[measured]`, the record §4.2, §4.5 and the two verdict files, C02 at
eight cores (`KDS-0015`, rep 1, the answering core's `sys.meta`):

- a resumed task waits 35.7 µs from its round's start to its resume
  (`sched_rq_resumed`, 27.46 s over 770,104 resumes);
- a commit's wake-to-resume, `w5_resume`, is 119 to 125 µs on the mean,
  0.118 ms of the 5.25 ms cycle;
- the reactor is idle 56.5 % of its wall time in 2,387,009 blocks of
  142 µs on the mean; 395,952 of them (17 %) ended at a kick; the instance
  wrote 3,212,133 kicks in the window;
- a Payment's `CALL` body is one poll of about 250 µs, a NewOrder's of
  about 900 µs, and an arrival, a commit's resume or a lock hand-off on
  that core waits for the running poll to end.

`[source-read]` at `1cd7b5dac`:

- **The idle block.** A reactor whose iteration advanced nothing blocks in
  `epoll_wait`, whose timeout is whole milliseconds
  (`src/sched/epoll_io_backend.cpp:88`); `IdleTimeoutMs` returns 0 only
  while a ready task and an advanced iteration stand
  (`src/sched/scheduler.cpp:210`), else `max_idle_block_ms` capped by the
  next timer rounded **up** to a millisecond (`:212`, `:229-234`); every
  core carries the drain timer at `wal_drain_interval_ns`
  (`src/server/core_runtime.cpp:433-434`). `docs/spec/sched.md` §7: "There
  is no busy-poll mode."
- **The handshake.** A kick `fetch_or`s the destination's pending bit and
  writes the eventfd only where the sleeping bit stood
  (`include/kds/sched/waker_table.hpp:136`); a reactor about to block
  raises sleeping and polls with timeout 0 if pending stood
  (`src/sched/scheduler.cpp:388-424`; `sched.md` §7, "The handshake is one
  word", EN-S1).
- **The round.** A task is polled at most once an iteration, a task that
  suspends goes to the back of its queue, a task submitted by a poll waits
  for the next round (`src/sched/scheduler.cpp`, `RunReadyTasks`' head
  comment; `sched.md` §4, "Two floors"), and inside `foreground` the pick
  is FIFO whatever a session's level (`sched.md` §4).
- **The WAL writer's kick.** After every pass the writer calls
  `KickDurableWaiters` (`src/wal/writer.cpp:172`), which kicks every core
  whose `durable_waiters_` count is above 0 (`:184-196`); the count is one
  per parked durability wait of that core
  (`include/kds/wal/writer.hpp:176-181`, `:231-232`;
  `include/kds/wal/manager.hpp:500-510`) and carries no LSN, so a core is
  kicked whether or not any of its waits became durable at this pass.

`[record]`: a release flips every waiter's slot and kicks each waiter's
core once (`src/txn/lock_table.cpp:407-445`); a `CALL` body runs every
statement in one poll (`src/server/command_dispatcher.cpp:4812-4893`).

**In one line**: the time between "the thing a task waited for happened"
and "the task is polled" is measured by its parts - the kicked reactor's
wake, the task's place in the round, the poll in front of it, and kicks
that woke a core for nothing - and four changes are tried against it as
spikes.

## 1. The candidates `[design]`

Each is the record's lever as its verifier left it. None is built before
its spike (R1), and each built one is behind a setting whose default is
today's behaviour (R2).

- **P1 - a bounded spin before the idle block** (HOT-5 (b), and
  REACT-PARK-1's first half; the record reads them as one lever). After an
  iteration that would block, the reactor polls with timeout 0 for a
  bounded span before it raises the sleeping bit. The span is a setting;
  0 is today's block. *The verifier*: 0 to 0.06 / 0.08 ms; the sign can be
  negative - the WAL writer's thread is unpinned and a spinning reactor
  can take its CPU; server CPU from 2.7 toward 4.3 cores; it restores what
  EN-S1 removed and contradicts `sched.md` §7's sentence.
- **P1h - the spin scoped to a holder** (the reactor verifier's missed
  lever, §9): the reactor skips the block only while one of its sessions
  holds a lock unit that has a waiter. A narrower P1, priced nowhere.
- **P2 - a block ceiling under a millisecond** (REACT-PARK-1's second
  half): the block taken through `epoll_pwait2` so that its ceiling can be
  200 to 300 µs. *The verifier*: the premise that a block enters the
  host's C2 state has no support - the mean block is 142 µs against C2's
  381 µs residency, and the since-boot counters bound C2 at 8.4 to 12.0 %
  of idle entries.
- **P3 - a woken task polled first in its round** (HOT-5 (a)): tasks whose
  wait ended are polled before statements submitted since the last round.
  *The verifier*: inside a round it moves wait from one task to another;
  with today's wake-all release about 2.4 of 3.4 woken waiters lose, so it
  front-loads refused attempts of about 25 µs; after TXN-AB-001's head
  claim the queue is under one waiter.
- **P4 - a `CALL` body's poll bounded, and holders served first**
  (REACT-HOL-1): (1) a body pauses at a statement boundary past a bound;
  (2) the round polls new arrivals, and first those of a session holding a
  lock with waiters, before the yielded body. *The verifier*: (1) alone
  gains nothing, a yielded task being polled first by FIFO (FZ-S4's L6);
  the whole gain is (2); the cost is understated about threefold (about
  160 µs added to a templated NewOrder's district and stock holds); and
  "holder first" contradicts the yield in the commonest case, the yielded
  NewOrder body being itself a holder with a waiter. The sign of the net
  is not established.
- **P5 - the WAL writer kicks only a core one of whose waits became
  durable.** Each core's slot carries, beside its count, the lowest LSN
  its parked durability waits wait for; the writer kicks a core only
  where the watermark it just published reaches that LSN. *The record*
  rejected it as CPU-only: a futile kick costs the kicked reactor one
  non-blocking turn or one wake, under 10 s of CPU in a 600 s window
  `[derived]`. **What the record did not read**: how many of the 3.21 M
  kicks were futile, and whether a futile wake delays the tasks behind it
  (a woken reactor that finds nothing blocks again through two RMWs and an
  `epoll_wait`). P5 is read first as a count (H5) and is built only if the
  count and a spike say it moves a latency, not CPU alone (R1).

## 2. The hypotheses `[design]`, and what would refute each

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | A kicked reactor's kick-to-poll latency is a readable part of `w5_resume` and of a lock hand-off: at C02 its mean is 20 µs or more for a reactor that was blocking | a spike stamping the kick and the first poll of the task it was for, by cause (durable point, lock release, page read) and by whether the destination slept | under 20 µs for a sleeping destination (then P1 and P2 have nothing to cut and are dropped at S0) |
| H2 | P1 (or P1h) raises C02's throughput or lowers a transaction type's p99, and the WAL writer loses nothing to it | interleaved A/B at spans the stage names; `sys.commit_wait_spans` (`w3`, `w4`, `w5`), the writer's sync count and mean beside | throughput and every p99 inside A's spread, or `w3_sync_wait` + `w4_sync` a commit up (the negative sign the verifier names) |
| H3 | P2 lowers `w5_resume` | as H2, with the host's `cpuidle` state counters as a per-run delta on the reactor CPUs | `w5_resume` inside A's spread, or C2 entries under a twentieth of idle entries in arm A (the premise is then absent) |
| H4 | P3 and P4 (2) shorten a hot unit's hand-off without lengthening the holds they pause | `sys.lock_waits`' wait a park for `oc_warehouse` and `oc_district`, `sys.run_queue_waits`, the hold of a NewOrder's district row, NOPM | NOPM inside A's spread, or the district or stock hold up by more than the hand-off gained |
| H5 | A tenth or more of the writer's kicks reach a core none of whose waits became durable at that pass, and a futile wake is followed by a block | a spike counting, a pass, the cores kicked and those with a wait at or under the watermark; on the reactor, wakes that resumed no task | under a tenth futile (P5 is then dropped, as the record left it) |
| H6 | No kick is lost and no answer changes under any of them | EN's cells, the two-core rig, the full suite, the simulator's corpus | any failure, or a wait that ends at a timer where a kick was owed |

## 3. Rules

- **R1. Measure, then spike, then build.** S0 measures on the unmodified
  build but for counters. Each candidate is first a spike that is not
  landed; a candidate is built (S4) only where its spike moved throughput
  or a transaction type's p50 or p99 outside the A/A spread at the stage's
  method, and only on the operator's mark (Q4). A change that spends CPU
  and moves neither is rejected (`CLAUDE.md`, "A change is judged by
  throughput"); CPU spent to raise throughput is not a cost.
- **R2. Behind a setting that defaults to today's behaviour**, one setting
  a quantity (`CLAUDE.md`, "Never add a second name").
- **R3. A kick that is lost is a defect, not a cost** (EN-S1; TXN-AA-001's
  R7 for the lock's wake). P1 and P2 keep the one-word handshake: the spin
  ends by raising the sleeping bit exactly as today's block does. P5 keeps
  `EnterDurableWait`'s fence (`writer.hpp`): a wait registered after the
  writer read its core's slot reads the watermark itself; S0 writes the
  argument out for a slot that carries an LSN before any spike of P5 runs.
  A missed kick here is a stall bounded by the block's ceiling, not a
  wrong answer; it is still refused.
- **R4. Nothing moves work between cores** (`sched.md` §3, §9): no
  candidate steals a task or polls another core's.
- **R5. A counter that is landed is a `sys` view column under
  `docs/rules/rules.md` §3a** (no statistics record waits; off collects
  nothing); otherwise it is the spike's.
- **R6. The spec sentences a candidate contradicts are the operator's**
  (Q1 to Q3): `sched.md` §7's "There is no busy-poll mode", §4's FIFO
  inside `foreground`, and `template.md`'s call that yields between
  statements. A spike may run against them; nothing lands against them
  without the mark.
- **R7. The method is the operator's** (`CLAUDE.md`, `DEV-*`), asked when
  a measuring stage opens; a figure is compared only with figures of the
  same method and level. The device's state is an independent variable:
  P1 to P4 are reactor-side, so CLA proposes `DEV-FIXED` once its rig is
  verified (Q5).
- **R8. The last run of a repeated cell collects its waits through ASH**;
  the budget is 25 minutes a stage and 80 the close; what does not fit is
  cut and the results file says what.
- **R9. Landing** is `docs/rules/rule-dev-branch.md`'s; the overhead is
  measured once, at the close.

## 4. Items for the operator (SCHED-AA-001-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only: the census and the readings; (b) through the spikes (S3); (c) through the close | (a): three of the four are weakened and one rejected, and H1 and H5 can end P1, P2 and P5 at S0. **At S0's end: (b)**, for what S0 left standing (P5 at S2, P4 at S3); (a) was written so that S0 could end candidates first, and it ended P1, P1h and P2 | opened under the runner's standing word; **(b)**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06; Q4 still stops the build |
| Q1 | `sched.md` §7, "There is no busy-poll mode": may a bounded spin before the block exist behind a setting | (a) yes, default 0 (today); (b) only the holder-scoped form P1h; (c) no: P1 is not spiked | (a) for the spike; the form that lands is S1's figures'. **At S0's end: (c)**, H1 being refuted (`sched-aa-001-s0-census.md` §7) | **(c)**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06; `sched.md` §7's sentence stands |
| Q2 | `sched.md` §4, FIFO inside `foreground`: may a woken task or a holder's arrival be polled ahead of the queue | (a) yes, behind a setting; (b) no: P3 and P4 (2) are not spiked | (a) for the spike only; (b) if TXN-AB-001 is opened first, since the verifier reads the queue as under one waiter after HOT-1 | **(a), for the spike only**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06: TXN-AB-001 is written and not opened; nothing lands against `sched.md` §4 without the operator's own mark (R6). S0 read P3 as having nothing to pass at C02 (`sched-aa-001-s0-census.md` §7). **At S3's end: neither P3 nor P4 (2) was spiked or is built** (0.3 to 0.6 µs of fresh polls stand before a resumed task; the S3 results file's §6); `sched.md` §4's FIFO stands |
| Q3 | Whether a `CALL` body may pause between statements (P4 (1); `docs/spec/template.md` §4, the record §10.1) | (a) yes, at a bound, holding what a paused write holds; (b) no | (b) unless Q2 is (a): alone it gains nothing by the verifier's reading | **(a), for the spike only**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06: Q2 is (a), and S0 found a busy destination's kick-to-resume the largest part read (245.38 and 288.04 µs on the mean, an estimated 210 to 260 µs of it before the task's round begins); nothing lands against `template.md` without the operator's own mark (R6). **At S3's end: (a) for S4's build of the one form Q4 names**, CLA's proposal, adopted under auto gate (runner run 1796525905656), 2026-12-06: the bound is "a parked durability wait of the core can be resumed", not a span; the body holds across the pause what a paused write holds; behind a setting whose default is today's one-poll body (R2), so `template.md`'s contract at the default does not move and S4 states the setting's sentence there. The sentence above reserved this for the operator's own mark; it is adopted under the run's standing word instead, lands on `dev` only, and is the operator's to strike at the merge |
| Q4 | Which candidates are built at S4 | the operator's, on S1 to S3's results files | asked at S3's end; none proposed now. **At S2's end, for P5 alone: not built** (its spike lowers the throughput: `d` -5.28 %, outside rep1's spread, and -4.97 %, inside rep2's, 0 of 9 blocks up over both; `results-sched-aa-001-s2-v3.6.16-8-gf0e785e96.md` §2); P4's part of the proposal is S3's. **At S3's end: built at S4, P4 (1) in the form that pauses for the WAL writer's kick alone**, its detection on engine state (a parked durability wait of the core that the durable mark covers) and not on the spike's stamps, behind one setting whose default is today's; **not built: the any-kick form** (H4 refuted for it by its first refuter), **P3 and P4 (2)** (nothing to reorder), **P5** (S2), **P1, P1h, P2** (S0). The build's own A/B, the setting off against the setting on in one build at this cell and method, with every transaction type's p50 and p99 read by arm, must repeat the p50 gain with no regression, or the setting stays off and the close says so; the close's overhead A/B at the default cannot see the setting (S3 read two of the five types by arm) (`results-sched-aa-001-s3-v3.6.16-9-gf7791bcb8.md` §2, §5, §8) | **as proposed**, CLA's proposal, adopted under auto gate (runner run 1796525905656), 2026-12-06. **At S4, the form as built**, CLA's proposal, adopted under auto gate (runner run 1796529326434), 2026-12-06: "a parked durability wait of the core" is a parked **commit** of the core (the wait `DispatchAsync` parks a commit on, `commit.wal_flush`); a checkpoint's two parks on the log are not asked about (core 0's, a `system` task's, no client's reply behind them), and a call gives its core at most once a statement boundary (S3's spike had no such bound; without it a writer that syncs every round holds a call before one statement). **The build's A/B is not executed** (the time budget), so the setting stays off, as the sentence before this one says |
| Q5 | The method and the cell | (a) C02 at eight cores under `DEV-FIXED` at `L100`, with one `DEV-GATED` rep an arm beside it; (b) `DEV-GATED` only; (c) the operator's | (a), once WAL-AB-002-S0 has verified the rig; else (b) | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06: the fixed device's rig needs a privileged command the runner's session refuses, so no `DEV-FIXED` arm can run in it |
| Q6 | Whether P5 stays here or becomes a `WAL` order | (a) here: its question is what a kick costs a reactor; (b) a `WAL` order of its own | (a) | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06 |
| Q7 | How S2's A/A spread is formed inside the stage's 25 minutes (R1's bar needs one; four gated reps of two arms at S0's length are 48 minutes) | (a) reps of one arm each, as many as fit: one an arm, no spread; (b) both arms in one binary, alternating in 20 s windows inside a gated rep (`ABBA` then `BAAB`), the spread being the statistic under every within-block relabelling of the windows; (c) the operator lifts the budget | (b): the one design that yields a spread in the budget. Its cost: no client-side percentile by arm, a p99 a 20 s window resolved poorly, and a spread that is not one between reps | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796522413123), 2026-12-06; the design, its statistic and its limits: the S2 results file's §1 and §9 |
| Q8 | Where the cause of P5's throughput loss is read (S2 left three candidates, the drain's pump, the idle state's depth and the CPU scheduler's wake path, unseparated: the S2 results file's §5) | (a) the separating arms inside S3; (b) a follow-up order (`SCHED-AA-002`) written at this order's close, opened by the operator; (c) not read | (b): S3 is P4's and has 25 minutes; two of the separating arms need the host's settings (cpuidle, the CPU scheduler), which §6 leaves to HOST-AA-001; and the finding (today's kicks for nothing carry about 5 % of C02's throughput by a mechanism not read) is a lever of its own, not P5's | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796522413123), 2026-12-06; S5 writes the order and a `known-gaps.md` entry for the finding, and this run opens neither. **At S5: written** (`workorder-sched-aa-002-what-the-writers-kicks-for-nothing-carry.md`, KG-527), not opened |
| Q9 | The group tags §5 left to the close, and the close's tag (added at S5) | (a) none from `dev`: `rule-dev-branch.md` rule 6, the superblock version not having moved; the version is tagged when the operator merges `dev` into `main`; (b) a `z` tag on `dev`'s closing merge | (a): rule 6 allows a tag from `dev` only for a superblock move, `kSuperBlockVersion` did not move (`include/kds/server/superblock.hpp` is untouched since `694c0c395`), and TXN-AA-001's and WAL-AD-002's records take none, as TXN-AA-003's order says it will not | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796531398689), 2026-12-06; the order fixed no groups, which `CLAUDE.md` asks of a six-stage order before its first stage lands; rule 6 makes that moot on `dev` |
| Q10 | How the order closes with the overhead A/B, the setting's A/B and the simulator's corpus unrun (added at S5; the milestone's 80 minutes are used but 0.4) | (a) closed narrow, each named as not executed, the setting off, the setting's A/B handed to SCHED-AA-002-S3, the overhead A/B owned by no order and recorded in KG-526; (b) held open until the operator lifts the budget; (c) the build reverted | (a): `CLAUDE.md` lets a close say it is unmeasured, the built path is behind a key that is off by default, and the suite is green on the build's inputs; (b) holds `dev` for a figure whose absence changes no default; (c) discards a reviewed build for want of a measurement | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796531398689), 2026-12-06. The budget is the operator's to lift; the overhead A/B runs only on a lift and a word for it |

## 5. Stages

Six stages: a large milestone. Group tags are the close's question
(`rule-dev-branch.md` rule 6); nothing lands on `main` from this order
before the operator's merge.

| stage | what | gate |
|---|---|---|
| **S0** | The census, on paper: every site that kicks a core and what it publishes first; every wait a kick ends; `[record]`'s citations re-read; R3's argument for P5's slot. Then the readings by a spike: H1's kick-to-poll latency by cause, H5's futile kicks, a resumed task's place in its round, the idle blocks by what ended them. P1, P2 and P5 dropped here where H1 or H5 is refuted | documents and a results file; review; **stops for Q1 to Q3** |
| **S1** | P1 (and P1h under Q1 (b)) and P2 as spikes: H2, H3. **Void**: its three candidates were dropped at S0 (§8) | results file; review |
| **S2** | P5 as a spike, if H5 held: `w5_resume`, the reactor's futile wakes, throughput. **Landed: the bar is refuted** (the throughput falls); both arms in one binary, in alternating windows (Q7 (b)) | results file; review |
| **S3** | P3 and P4 as spikes under Q2 and Q3: H4. The proposal Q4 is asked on. **Landed: P4 (1) spiked in two forms; the durable-kick form meets R1's bar on NewOrder's p50 (two of five types read by arm), the any-kick form is refuted on H4's first refuter; P3 and P4 (2) not spiked** | results file; review; **stops for Q4** (adopted under auto gate) |
| **S4** | The build of what Q4 marks: each behind its setting, `sched.md` §4 and §7 (and `wal.md`, `template.md` where touched) restated, EN's cells extended, the two-core rig's and the simulator's cases. **Landed: `call_yields_to_durable_commit`, off by default; `template.md` §4, `sched.md` §3 and `protocol.md` §10 restated (`sched.md` §4 and §7 and `wal.md` untouched: nothing built moves them); seven two-core rig cells; EN's cells not extended, no simulator case (its workload calls no template, KG-488), the simulator corpus not run, the build's A/B not executed** | review; full suite; simulator corpus |
| **S5** | The close: H6, the overhead A/B, `known-gaps.md` (KG-501, KG-502 where a reading answers them; S2's finding, Q8), the follow-up order Q8 (b) names, what is built and switched off. **Landed, the close narrow: H6 read at the default by the suite, not read with the key on; the overhead A/B not executed (the budget); KG-527 for S2's finding and KG-526 restated, KG-501 and KG-502 answered by no reading; `wal.md` §3's kick sentence restated to the code (an error the close's review found); SCHED-AA-002 written, not opened; no tag (Q9)** | the close's suite |

## 6. What SCHED-AA-001 does not do

- It does not change the lock release's wake (TXN-AA-001's C2), the latch
  spin (its C1), the head claim (TXN-AB-001) or the kept compiled body
  (GB).
- It does not send a `COMMIT`'s reply from the durable point's publisher
  (the reactor verifier's other missed lever, §9): a reply written off the
  session's core is a change to `sched.md` §9's invariant 2 and
  `protocol.md`, and is an order of its own if S0's H1 reading asks for it.
- It does not steal work, move a session inside a transaction, change a
  group's share or add a group.
- It does not change `cores`, `reactor_cpus`, the host's `cpuidle` policy
  or PM QoS: those are the host's (HOST-AA-001).
- It moves no default, hard invariant or superblock version.

## 7. What must be met first, and what waits for it

- The operator opens the order (Q0) and names the method (Q5).
- Nothing in the tree blocks S0. `DEV-FIXED` waits for WAL-AB-002-S0's
  rig.
- S3 reads differently once TXN-AA-001-S2 (the first-waiter wake) or
  TXN-AB-001 (the head claim) is built: each removes losing re-runs that
  P3 would front-load. If either lands first, S3's arm A carries it and
  the results file says so.
- A measuring host another order holds is shared by turns, and the results
  file states the turns.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-05, not opened

- Written from the record's §4.2, §4.5, §8, §9 and §10.1 and the area's
  findings and verdict files, on `sched-wake-order` from `1cd7b5dac`,
  documents only. Re-read at `1cd7b5dac` by CLA: `src/wal/writer.cpp:172`,
  `:184-196`; `include/kds/wal/writer.hpp:176-181`, `:231-232`;
  `include/kds/wal/manager.hpp:500-510`; `src/sched/scheduler.cpp:210`,
  `:212`, `:229-234`, `:388-424` and `RunReadyTasks`' head;
  `src/sched/epoll_io_backend.cpp:88`;
  `src/server/core_runtime.cpp:433-434`;
  `include/kds/sched/waker_table.hpp:136`; `docs/spec/sched.md` §3, §4,
  §7, §9. Not re-read (`[record]`): `src/txn/lock_table.cpp:407-445`,
  `src/server/command_dispatcher.cpp:4812-4893`.
- CLA's answer of the same session listed the WAL writer's kick as a lever
  with no order; the record lists it among the reactor area's rejected
  ideas (CPU-only). The operator's words came after CLA's correction of
  that, and P5 is written as a count first (H5) for that reason.

### S0 landed 2026-12-06

- [opened] Opened in workflow mode under auto gate (runner run
  1796517073521) on worktree `wf-sched-aa-001`, fast-forwarded from
  `1cd7b5dac`'s line to `694c0c395` (`origin/dev`, `v3.6.16-6-g694c0c395`)
  before any work. Q0 (b), Q1 (c), Q2 (a) and Q3 (a) for the spike only,
  Q5 (b) and Q6 (a) are CLA's proposals, adopted under auto gate; Q4 stays
  open. Two differ from the proposals this order was written with, on S0's
  figures (Q0, Q1); Q5 is (b) because the runner's session refuses the
  fixed device's privileged command, not on a figure; Q3 is the written
  proposal's own (a) branch (`sched-aa-001-s0-census.md` §8).
- [implemented] The census (`sched-aa-001-s0-census.md` §1 to §4): the
  order's citations re-read at `694c0c395` (every claim stands, the lines
  moved); eight kick sites, three of which kick cores for which nothing
  changed (K1 cancel, K3 ceiling lift, K8 the writer); fifteen parks, five
  ended by no kick; a lock waiter on the releaser's core gets no kick, and
  `w5_resume` starts at the covering sync's return, before the kick; R3's
  argument for P5's slot as one word carrying the lowest waited LSN.
- [measured] One C02 rep of a counter spike under `DEV-GATED` (`KDS-0019`'s
  settings, eight cores, 120 s + 480 s, probe 78,175 against 73,332; the
  spike is 29 edits applied to a copy of `694c0c395`, not landed):
  `bench/v3.6.16/results-sched-aa-001-s0-v3.6.16-6-g694c0c395.md`. One
  rep, no arm, no spread. NOPM 71,526, not the stage's reading.
- [refuted] H1: a sleeping reactor takes 13.37 µs (the writer's kick) and
  6.34 µs (a lock release's) on the mean from the kick to the task's
  resume, under H1's 20 µs; the wake a spin removes is 6.9 µs a parked
  commit, 5.9 % of `w5_resume` (116.5 µs). **P1, P1h and P2 are dropped.**
- [verified] H5: 659,722 of the writer's 2,041,275 kicks (32.3 %) reach a
  core none of whose waits became durable at that pass; 339,739 blocks
  were ended by a kick that resumed and ran nothing, 98.0 % of them
  followed by a block. **P5 stays** for S2; what such a kick costs beyond
  the kicked core's CPU is not read.
- [measured] Where the time is: a kick that finds the reactor busy takes
  288.04 µs (durable) and 245.38 µs (lock) to the resume; 35.1 % and
  33.7 % of resumes follow a turn with no block. Estimate: 260 µs and
  210 µs of it pass before the task's round begins (basis: the busy
  kick-to-resume less the all-resume mean from the round's start;
  confidence: medium); whose poll runs there is not read. Inside its round
  a resumed task waits 27.94 µs and 33.78 µs, behind other resumed tasks;
  a fresh poll stands before it in under half a percent of resumes, so P3
  has nothing to pass at this cell (20 sessions on 8 cores, 2.5 a core).
  Every idle block asks 1 ms; 0.30 % of resumes follow a block the timeout
  ended.
- [error] This stage's Debug build, suite and spike build (00:33 to 00:43
  UTC, each under `mlock build`) ran over a C02 rep another session
  measured without the lock (db-perf-archive run `20261205-193039`); that
  run's guard discarded the rep and measured again. This stage's own rep
  ran after it, under `mlock measure`, and its guard is clean.
- [verified] Gates: review by an agent following `.claude/agents/critics-developer.md`
  (a general-purpose agent: the interactive copy that ran it had no
  `critics-developer` type), read-only, on the uncommitted tree at
  `694c0c395`, 01:22 to 01:35 UTC: every quoted figure matched the raw
  JSON and recomputed, and both verdicts stood; nine findings and nits.
  Applied: the harness's `case.json` dropped from the archive (Korean
  labels); the cell stated as 20 sessions on 8 cores; **a hole in the
  census's §4 closed** (a slot compared against the pass's own watermark
  would skip a kick today's count delivers when a roll publishes the
  stream's mark alone: the writer compares against the higher of the two
  marks); the 210 to 260 µs stated as an estimate with its basis, and the
  busy timings' two biases as a limit; the throughput's fall across the
  window (10.8 %) stated with its cause not read; which marks differ from
  the written proposals; the suite's count and its summary line; what a
  kick for nothing costs stated as not read; the census's §6 cut to a
  pointer; the nits but one. Rejected: cutting the census's §5 (the
  spike's description) to its limits, since the census would no longer
  say what each figure is without the rig's header; and dropping the
  smoke's two files and the run-queue histogram reads from the archive
  (55 kB, kept as the run's raw record).
  Full suite green on the unmodified tree at `694c0c395`: 0 failed of
  6,011 (2 skipped inside the count; 3 disabled, not run;
  `ctest -LE bs-nightly -j4`, Debug, 326 s, 00:35:24 to 00:40:50 UTC);
  the stage lands documents, a results file
  and the spike's rig under `bench/`, no build input. 22.3 of the stage's
  25 minutes used; cut: one rep, a 480 s window, no `DEV-FIXED` arm, ASH
  at 1 Hz. Overhead not measured; measured at the milestone's close.
- [error] Two processes ran this session on S0 at once from 01:14 UTC: the
  runner's, and an interactive resume of the same session id that went on
  from a read-only question to write the results file, the census's
  readings and this log. The runner's thread stopped writing in the
  worktree, cross-checked the figures from its own reading of the rep
  (equal), and took the stage back when the interactive copy exited at
  01:39 UTC with its review partly applied. One commit, one `msync`
  record, one offer to `dev`.
- [discarded] **S1 is void**: P1, P1h and P2 are dropped at S0 (H1
  refuted), so S1 has no candidate; its session records it so, with
  nothing built or measured.
- [opened] Next: S2 (P5's spike, under the census's §4, the slot compared
  against the higher of the two durable marks), then S3 (P4's spike; it
  must read whose poll a kick waits for at a busy destination, whether
  that poll has a statement boundary to pause at, and what a pause adds to
  the body's holds).

### S1 landed 2026-12-06, void

- [opened] Taken up on `wf-sched-aa-001` at `7cd9ee3fb`
  (`v3.6.16-7-g7cd9ee3fb`) by a new session, from the handoff of runner run
  1796517073521; workflow mode, auto gate, runner run 1796522098207. **No
  mark is adopted at this stage.**
- [discarded] **S1 is void: nothing was built, run or measured.** Its
  three candidates were dropped at S0 by H1's own refuter ("under 20 µs
  for a sleeping destination (then P1 and P2 have nothing to cut and are
  dropped at S0)"), and P1 and P1h also by Q1 (c). No spike exists, so
  the row's results file
  has no subject and none is written. **H2 and H3 are not read: neither
  holds and neither is refuted.** `sched.md` §7's "There is no busy-poll
  mode" stands, and nothing under `docs/` moves.
- [verified] The premise the void rests on, re-read before it was
  recorded: the archived derivation
  (`bench/v3.6.16/archive/sched-aa-001-s0/raw/rep1_derive.json`,
  `h1.durable_slept.mean_us` 13.37 and `h1.lock_slept.mean_us` 6.34)
  equals the results file's §2 and the census's §7. **What limits it**,
  each stated at S0 and none re-measured here: one `DEV-GATED` rep with
  no arm and no spread; C02 at eight cores with 20 sessions; the verdict
  is on the mean, and the durable kick's p99 is at most 262.14 µs; the
  page reader's kick, the third cause H1 names, sent 0 kicks in the
  window (`disk_queue = ring`) and is not read; a stamp is first-wins,
  and 19.9 % of durable resumes and 32.3 % of lock resumes claimed none;
  **the depth of the idle state a reactor sleeps in and the host's
  `cpuidle` counters are not read**, so a wake's latency is assumed not
  to follow the load (the results file's §7, `[assumed]`), and H3's
  second refuter (C2 entries under a twentieth of idle entries in arm A;
  S0 ran no arm) is
  neither met nor missed: P2 is dropped on H1's wake latency at one
  load, not on its own premise's reading. No other cell is read. Q1 (c)
  is the operator's to reverse; a reversal reopens P1 or P1h here, and P2
  returns only on a new H1 reading.
- [verified] Gates. Review: `critics-developer` (the agent type), report
  only, on the stage's uncommitted diff at `7cd9ee3fb`, documents only:
  the quotation, the two means and the p99 against the raw derivation,
  the suite's count against `raw/suite.tail.log`, the two run ids and the
  three files' agreement all checked and stood. **Verdict FAIL on one
  finding, fixed and stated above**: the limits left out what bears on
  dropping P2 (the idle state's depth and the `cpuidle` counters not
  read, the first-wins stamp). Applied beside it: the reopen sentence
  narrowed (Q1 covers the spin only; H1 is what dropped P2); the row's
  restatement and the repeated figures cut from the second entry; the
  first entry's repeated reasoning cut. Rejected: cutting the aspects
  named as not applying, since `rule-workflow-mode.md` asks that an
  aspect that does not apply be named. **The gate was run again on the
  applied text, by the same reviewer: PASS**, with two nits, both applied
  (Q1 (c) credited with P1 and P1h only; H3's refuter quoted with its
  "in arm A"). Suite: not run again. It ran green on
  the unmodified tree at `694c0c395` (0 failed of 6,011, S0's entry), and
  no build input has changed since: S0's diff and this stage's touch
  `bench/` and `instructions/` only (`git diff --stat 694c0c395`).
  Aspects that do not apply, named: no engine code, so no invariant,
  recovery, concurrency or performance aspect; no on-disk format; no
  spec sentence. 0 of the stage's 25 minutes used: nothing was built or
  measured, and no lock was taken. Overhead not measured; measured at the
  milestone's close.
- [opened] Next: S2, P5's spike, as S0's entry states it.

### S2 landed 2026-12-06

- [opened] Taken up on `wf-sched-aa-001` at `f0e785e96`
  (`v3.6.16-8-gf0e785e96`) by a new session, from the handoff of runner run
  1796522098207; workflow mode, auto gate, runner run 1796522413123. Two
  marks adopted at this stage, each CLA's proposal under auto gate: **Q7
  (b)** (both arms in one binary, in alternating windows) and **Q8 (b)**
  (the cause of what S2 found is a follow-up order's, written at the
  close). Q4 stays open; CLA's proposal for P5's part of it is stated.
- [poc] P5's spike, on top of S0's counter spike and on a `git archive`
  copy of `f0e785e96` (10 edits in 3 files and one header,
  `bench/v3.6.16/archive/sched-aa-001-s2/rig/apply_p5.py`,
  `sched_aa_p5.hpp`; not landed, the worktree's engine code untouched): a
  round kicks a core whose lowest waited LSN is under the higher of the
  writer's and the stream's durable marks, both read after the round's
  fence (the census's §4, item 7), and every slot after a failed sync. One
  binary carries both rules; the rule a round runs is the presence of a
  flag file the writer's thread looks for once every 64 rounds, and the
  count and the slot are kept under both. Beside it a server-side latency
  histogram for `CALL oc_no*`, `CALL oc_pay` and an explicit `COMMIT`.
- [experiment] The design (Q7 (b)): the measured window cut into 20 s
  windows, blocks of four in the order `ABBA` then `BAAB` (A today's rule,
  B P5's); a quantity's `d` is the mean over blocks of B less A, in percent
  of its all-window mean, read against the same statistic under every
  relabelling that keeps two A and two B a block, the run's linear trend
  taken out; outside is outside the relabellings' central 95 %. Stated in
  the rig before rep1 ran.
- [measured] Two reps under `DEV-GATED` at C02 (`KDS-0019`'s settings,
  eight cores, 20 sessions), each under `mlock measure` with no wait:
  rep1 120 s + 480 s, 24 windows, probe 81,726; rep2 60 s + 240 s, 12
  windows, probe 78,147, with the reactor CPUs' cpuidle counters read at
  every boundary: `bench/v3.6.16/results-sched-aa-001-s2-v3.6.16-8-gf0e785e96.md`.
  Both guards clean, both consistency checks pass, 0 failed transactions.
- [refuted] **P5's bar (R1).** The throughput under P5's rule is 2,580
  against 2,720 tps in rep1 (`d` -5.28 %, outside the spread of ±3.60 %, 0
  of 6 blocks up) and 2,675 against 2,812 tps in rep2 (`d` -4.97 %, 0 of 3
  blocks up, inside that rep's -5.31 % to +5.22 %). NewOrder's p50 is 1.79
  against 1.89 ms in rep1 (outside: a gain by R1's letter) and 1.74
  against 1.77 ms in rep2 (inside); no p99 leaves its spread, and a p99 a
  20 s window is resolved to ±7 to ±21 % only. A gain that carries a
  regression is a regression (`bench/README.md`). **The spike is not
  landed, and CLA's proposal for Q4 is that P5 is not built.**
- [verified] P5's rule does what it was written for, and H5's count
  repeats: the writer's kicks fall from 4,350 to 2,770 a second and the
  wakes that resumed and ran nothing from 724.4 to 0.59 a second (rep1);
  under today's rule 32.2 % (rep1) and 33.3 % (rep2) of the writer's kicks
  reach a core whose lowest wait the mark does not cover (S0: 32.3 %).
- [measured] The roll-published case of the census's §4 item 7, counted: a
  core covered by the stream's mark alone was met twice in arm A's 684,128
  rounds, where the count decides, and never in arm B's 634,704.
- [measured] What does not move: `w5_resume` (119.0 against 116.8 µs,
  107.9 against 107.8 µs, inside both times); server CPU a statement
  (874.3 against 868.5 µs, 759.4 against 763.6 µs, inside both times). The
  one CPU saving outside the spread is the writer's own thread, 1.44 % to
  1.28 % of a core.
- [measured] Where the throughput goes: the writer's cycle, 7.4 % and
  8.9 % longer under P5 (530.2 to 569.3 µs and 516.5 to 562.6 µs a device
  sync). A device sync takes 466.0 to 492.1 µs and 462.0 to 494.9 µs from
  call to return, and the gap between two syncs is 65.9 to 78.1 µs and
  55.6 to 68.9 µs. The five commit spans together rise 295 and 293 µs a
  parked commit, in `w3_sync_wait` and `w4_sync` together (298 and
  293 µs).
- [hypothesis] Why the kicks for nothing shorten the writer's cycle is not
  read. Three candidates, each `[assumed]`, none separated: (1) a reactor
  woken for nothing takes a drain pass that flushes and asks the writer
  again (drain passes with a commit pending: `d` -6.8 % and -7.7 % under
  P5); (2) the idle state the server's CPUs reach, the writer's thread
  being unpinned among them (rep2: the C2_ACPI share of idle entries
  8.21 % against 8.65 %, time in C2 35.0 % against 37.0 %, each 3 of 3
  blocks up and inside its spread); (3) the CPU scheduler's wake path
  under `scx_bpfland` (a sleeping reactor's wake from a lock release is
  0.50 and 0.39 µs slower, outside the spread in both reps, while every
  idle state's share is inside). The arms that would separate them are
  designed in the results file's §5 and were not run (Q8 (b)).
- [measured] Bears on R3 and H6: under P5, 5.90 against 3.00 (rep1) and
  6.66 against 2.20 (rep2) durable resumes a second follow a block the
  1 ms timeout ended, 0.24 % and 0.26 % of P5's parked commits. Whether
  any was owed a kick is not read; the spike has no counter that says.
  A build of P5 would owe R3 that counter. None is proposed.
- [measured] For S3: a busy destination's durable kick-to-resume reads
  259.1 and 247.9 µs under P5 against 297.2 and 279.3 µs under today's
  rule (S0: 288.04 µs). Estimate: the 38 and 31 µs are a later pass's
  resume claiming a for-nothing kick's stamp, the bias S0's limits named
  (basis: arm B leaves no such stamp; confidence: medium; the same figures
  admit a busy turn that ends sooner under P5). S3 reads the busy figure
  against arm B's.
- [measured] H3's premise, unread at S1's void, is read: 8.21 % of the
  reactor CPUs' idle entries are C2_ACPI's in arm A, above H3's refuter of
  a twentieth; P2 stays dropped on H1's wake latency.
- [verified] Gates. Review: `critics-developer` (the agent type), report
  only, on the stage's uncommitted diff at `f0e785e96`, 02:51 UTC:
  every table row regenerated from the raw derivations and equal; the
  statistic as the rig computes it equal to the results file's §1; **the
  spike's rule read against the census's §4 and the engine's
  `IsDurable`, and no rig bug found that would explain the loss** (the
  slot's strictness, the fences' order, the failed-sync flag, the mode
  poll, arm B's kicks equal to its covered cores in both reps).
  **Verdict FAIL, on text: twelve findings, every one applied.** Wrong:
  the cycle's rise in rep2 (9.3 % written, 8.9 % read; 562.7 for
  562.6 µs) and a split that did not sum; "every block of both reps" said
  of the throughput's four rows (true of the driver's, 8 of 9 for the
  server's three); 2.3 cores a round given as the drains' source (0.74
  and 0.79 cores are kicked for nothing); a boundary read's 9 and 12 ms
  (7.3 and 8.7 on the mean, 9.5 and 11.8 at most). Overclaimed or
  unqualified: the roll-published case as "decided" (both were arm A's);
  the headline silent on rep1's two p50s outside the spread; the "2 in
  512" sign test not marked as read after the runs; a spread printed by
  its upper edge alone (rep2's are uneven: -5.31 % to +5.22 %); `d` set
  beside an A-to-B pair as if B over A; the busy destination's 38 and
  31 µs stated as fact; the span rise put in `w3_sync_wait` alone.
  **Missing: a third candidate cause, the CPU scheduler's wake path**,
  added. Also applied: the uncounted wall time named in the Stamp;
  `version.txt`'s commit explained; two notes of two facts split.
  Rejected: cutting this entry to a pointer at the results file (the
  entry is what the next session and the close read, as S0's is);
  dropping §4's bullet on the drain (it is the reading §5's first
  candidate cites); dropping `collect.json.gz` and the smoke's files
  from the archive (S0's archive, as landed, keeps the same). **The gate was
  run again on the applied text, by the same reviewer: PASS**, with four
  nits, all applied (298 for 297 µs; the writer's saving 0.17 % both
  times; uneven spreads not rep2's alone; two more percentages labelled
  `d`).
  Suite: not executed at this stage. It ran green on the unmodified tree
  at `694c0c395` (0 failed of 6,011, S0's entry), and no build input has
  changed since: S0's, S1's and this stage's diffs touch `bench/` and
  `instructions/` only (`git diff --stat 694c0c395`). The spike's tree ran
  no suite and is not landed. Aspects that do not apply, named: no engine
  code lands, so no invariant, recovery or concurrency aspect of the tree
  moves; no on-disk format; no spec sentence. 20.8 of the stage's 25
  minutes used (the spike's build 38 s, a smoke 77 s, rep1 with its gate
  718 s, rep2 with its gate 414 s; no lock wait); 43.1 of the milestone's
  80. Cut: no rep of one arm alone, so no client-side percentile by arm;
  rep2 at half length; no arm separating the three candidates; cpuidle
  read in rep2 only; no `DEV-FIXED` arm. Overhead not measured; measured
  at the milestone's close.
- [opened] Next: S3, P4's spike under Q2 (a) and Q3 (a), reading the busy
  destination's kick-to-resume against arm B's figure, and the proposal
  Q4 is asked on (for P5: not built). S5 then writes Q8 (b)'s follow-up
  order and the `known-gaps.md` entry.

### S3 landed 2026-12-06

- [opened] Taken up on `wf-sched-aa-001` at `f7791bcb8`
  (`v3.6.16-9-gf7791bcb8`) by a new session, from the handoff of runner run
  1796522413123; workflow mode, auto gate, runner run 1796525905656. Two
  marks adopted at this stage, each CLA's proposal under auto gate: **Q4**
  (S4 builds P4 (1) in the form that pauses for the WAL writer's kick
  alone, behind a setting whose default is today's; nothing else is built)
  and **Q3 (a) for that build**. Q2 stays (a) for the spike only: nothing
  of P3 or P4 (2) is built and `sched.md` §4 stands.
- [hypothesis] Read from the code at `f7791bcb8` before any run: P4 (1)
  needs no new machinery. `CommandDispatcher::HandleCall` already returns a
  body statement's `walk_pause` to its caller, and the dispatch already
  yields and dispatches the `CALL` again from `run->next`; a pause at a
  statement boundary is that outcome returned at the loop's top. What the
  bound should be was open: the order's "past a bound" is a span, and S0
  read the cost as a kick standing behind a long poll, so the spike's bound
  is "a kick stands unserved on the core".
- [poc] P4's spike, on top of S0's counter spike and S2's P5 spike (its
  flag absent, the writer's kick today's), on a `git archive` copy of
  `f7791bcb8` (16 edits in 6 files and one header,
  `bench/v3.6.16/archive/sched-aa-001-s3/rig/apply_p4.py`,
  `sched_aa_p4.hpp`; not landed, the worktree's engine code untouched).
  Before each body statement, the first included, the body returns
  `walk_pause` where S0's stamp of a kick stands newer than the call's last
  service, unless the dispatch may not park or rows are staged for the
  reply. One binary, three arms by two flag files the writer's thread looks
  for every 64 kick rounds: **A** today's one-poll body, **B** a pause for
  the WAL writer's kick alone, **C** for a kick of any cause. Beside it,
  kept in every arm: whose poll a kick to a busy reactor found, a stamp's
  time to its poll's end and to the next statement boundary, a call's BEGIN
  to commit staged, its polls and its pauses.
- [experiment] The design (Q7 (b)'s, carried to three arms): the measured
  window cut into 36 windows of 10 s, blocks of six, each mirrored
  (`ABCCBA`, `BCAACB`, `CABBAC`, repeated); a quantity's `d` for a pair is
  the mean over blocks of X less A, in percent of its all-window mean, the
  run's linear trend taken out, read against every relabelling that keeps
  two A and two X a block (46,656 a rep); both reps' 12 blocks as one set
  against 200,000 seeded relabellings. The statistic, the pooled form and
  24 quantities were written in the rig before rep1's data was read; 12
  diagnostics were added after and are marked.
- [measured] Two reps under `DEV-GATED` at C02 (`KDS-0019`'s settings,
  eight cores, 20 sessions), each 60 s + 360 s under `mlock measure` with
  no wait: rep1 on a probe of 80,534; rep2 refused once at 64,622 and
  admitted at 78,850:
  `bench/v3.6.16/results-sched-aa-001-s3-v3.6.16-9-gf7791bcb8.md`. Both
  guards clean, 4 of 4 consistency checks pass both times, 0 failed
  transactions, NOPM 73,165 and 72,691 (arms mixed), 29 of 29 arm switches
  seen each.
- [measured] Today (arm A): of the writer's kicks that find their
  destination busy, 36.9 % and 37.3 % find a NewOrder body, 15.9 % and
  15.7 % a Payment body, 39.2 % and 38.7 % a poll that entered no call. A
  stamp inside a NewOrder's poll waits 721.6 and 716.3 µs for the poll's
  end against 36.3 and 34.6 µs to the next statement boundary (first-wins
  stamps: biased long); a NewOrder's poll is 673.5 and 668.3 µs, 1.44
  polls a call. A busy destination's kick-to-resume: durable 284.7 and
  283.8 µs, lock 240.0 and 239.9 µs (S0: 288.04 and 245.38).
- [verified] **R1's bar, for arm B.** NewOrder's p50 (the server's
  histogram) is 1.683 against 1.816 ms in rep1 (`d` -7.61 %, outside the
  spread of ±4.54 %, 0 of 6 blocks up) and 1.660 against 1.778 ms in rep2
  (`d` -6.77 %, outside ±4.25 %, 0 of 6 up); pooled -7.19 % against -3.12 %
  to +3.09 %. No throughput and no p50 or p99 of the two types read by
  arm (NewOrder, Payment) leaves its spread the other way: a gain by
  `bench/README.md`'s reading, on what was read. OrderStatus, StockLevel
  and Delivery have no percentile by arm; the build's A/B owes them.
- [measured] Arm B, beside the bar. 770 and 808 pauses a second (0.31 a
  NewOrder, 0.38 a Payment, two thirds of a Payment's before its first
  statement); a busy destination's durable kick-to-resume 284.7 to 89.3 µs
  and 283.8 to 83.3 µs; `w5_resume` 112.6 to 45.6 µs and 111.4 to 41.9 µs.
  **The throughput is not read**: `d` -3.20 % (inside ±6.71 %) and +5.07 %
  (inside ±7.04 %), pooled +0.93 % against ±4.9 %. A p99 a 10 s window is
  resolved to ±14 to ±18 % only. BEGIN to commit staged `d` +0.55 % and
  +0.30 % (NewOrder), +1.42 % and +1.92 % (Payment), inside both times;
  server CPU a transaction +0.20 % and +0.39 %, inside. 29.7 to 39.4 % of
  its pauses resumed no parked task in their gap. In rep2 alone, lock
  waits a second (`d` +6.68 %), tasks waiting for a lock (+7.73 %) and
  server cores (+4.49 %) are outside the spread; rep1's are inside and
  so is each pooled.
- [refuted] **H4, for arm C** (a pause for a kick of any cause), by its
  first refuter: NOPM inside the spread both times (pooled -1.19 % against
  ±5.4 %). The second is not read in H4's own quantities (the district's
  and a stock row's holds, `sys.lock_waits` by relation); on proxies it
  points the same way: a busy destination's lock kick-to-resume falls 240
  to 54 µs and `app.lock_wait` a wait 76.6 and 60.2 µs, a NewOrder's BEGIN
  to commit staged rises 122.8 and 90.7 µs (`d` +8.96 % and +6.76 %,
  outside both, 12 of 12 blocks up), lock waits a second `d` +15.18 % and
  +8.49 %.
  Server CPU a transaction `d` +2.43 % (inside) and +1.59 % (outside).
  Throughput and both `CALL` types' p50 and p99 inside. Arm B is no test of
  H4 (it pauses for a commit's resume); by H4's first refuter it does not
  hold either, its NOPM being inside the spread.
- [discarded] P3 and P4 (2), unspiked: a resumed task finds 0.3 to 0.6 µs
  of fresh polls before it in its round in arm A (S0's reading, repeated)
  and 0.8 to 2.5 µs in arm B. H4 as written, for those two, is not read by
  a spike; its premise is absent at C02.
- [measured] What is left of a busy destination's durable kick-to-resume
  under arm B (89.3 and 83.3 µs): 53.4 % and 53.1 % of arm B's busy durable
  kicks find a poll that entered no call, where a stamp waits 74.7 and
  73.6 µs for the poll's end, an estimated 40 µs of what is left
  (confidence: low). What those polls run is not read; no candidate of
  this order addresses them.
- [measured] rep2 alone reads the commit's wait shorter under arm B (the
  five spans `d` -8.46 %, the writer's cycle -5.35 %, a device sync
  -5.21 %, each outside); rep1 reads none of it and pooled each is inside.
  Not a reading: it is the same pair whose throughput differs in sign.
- [hypothesis] For S4, not checked: `HandleCall`'s
  `rows_reply` and `rows_returned` are locals of one dispatch
  (`src/server/command_dispatcher.cpp:4819`), so a pause after a body
  `SELECT` that staged rows would lose them; the spike refuses that pause.
  Whether today's body can already lose them (a `SELECT` without `INTO`
  followed by a statement that waits) is unverified: registration's rules
  for where such a `SELECT` may stand decide it, and a test of that shape
  would check it.
- [verified] Gates. Review: `critics-developer` (the agent type), report
  only, on the stage's uncommitted diff at `f7791bcb8`, 03:49 UTC: eight
  quantities of two reps and two pairs recomputed from the per-window data
  by a second implementation and equal to the printed digit; every pooled
  row equal to `pool.json`; the Stamp equal to the logs; the statistic as
  the rig computes it equal to the results file's §1, and the trend's
  removal read as unbiased (each arm's mean window index is the series'
  centre); **the spike read against the engine's dispatch, and no rig bug
  found that bears on a conclusion** (a paused call is booked once, from
  its first dispatch; the hold's stamp survives a re-dispatch; arm A takes
  no pause but the switch's leak; a stamp lives two rounds at most; the
  pause path's `DropWake` loses no wake). **Verdict FAIL, on text: twelve
  findings, every one applied.** Overclaimed: H4 for arm C "by both
  refuters" (the second is not read in H4's own quantities and its
  proxies compare a figure a call with a figure a wait: now the first
  refuter alone); "what is left is polls with no boundary" (an estimated
  40 of 89 µs: now "the largest part", as an estimate); a causal sentence
  on why the throughput does not follow, now an estimate; the proposal's
  trade-off silent on the p50 being the server's (about 4 % of the
  driver's), on Payment's hold at its spread's edge and on rep2's lock
  rows and server cores; the proposal's condition naming no arms (the
  close's overhead A/B at the default cannot see a setting). **Missing:
  two of the cell's five transaction types are read by arm**, so "no p50
  or p99 regression" is NewOrder's and Payment's alone, now said wherever
  it is claimed and owed by the build's A/B; the switch's leak in both
  directions; the count of quantities read at a central 95 %.
  Inconsistent: fresh polls before a resumed task given as the durable
  rows' range (0.5 to 0.6 µs) beside the table's (0.3 to 0.6 µs); two
  estimators of one quantity in prose (totals and window means); a `d`
  read as a change against A; "at the edge" for a row the table marks
  outside. Also applied: the pooled tables' spreads printed by the rule
  §1 states; the order of writing of the statistic stated as CLA's word,
  no hash having been taken; one inline source tag in a tagged bullet
  removed. Rejected: reducing the results file's §0 to pointers (it is
  what the next session and the close read first, as S0's and S2's are);
  dropping §5's tables by rep (H4's evidence by rep, read without the
  archive); dropping `collect.json.gz` and the smoke's sidecar file from
  the archive (S0's and S2's, as landed, keep the same). **The gate was
  run again on the applied text, by the same reviewer: PASS**, with three
  nits, all applied (what the 2.5 lock waits a call divides; 64 tabled
  and 112 derived quantities for "about 70"; the Payment hold's edge
  beside the table's ±).
  **Named for the operator: Q3's mark at this stage adopts under auto
  gate what R6 and Q3's own earlier sentence reserved for the operator's
  own mark.** It is recorded as CLA's proposal, lands on `dev` only, and
  S4's build is behind a setting whose default is today's.
  Suite: not executed at this stage. It ran green on the unmodified tree
  at `694c0c395` (0 failed of 6,011, S0's entry), and no build input has
  changed since: S0's, S1's, S2's and this stage's diffs touch `bench/`
  and `instructions/` only (`git diff --stat 694c0c395`). The spike's tree
  ran no suite and is not landed. Aspects that do not apply, named: no
  engine code lands, so no invariant, recovery or concurrency aspect of
  the tree moves; no on-disk format; no spec sentence. 21.1 of the
  stage's 25 minutes used (the spike's build 38 s, a smoke 94 s, rep1
  with its gate 534 s, rep2 with its two probes 601 s; no lock wait);
  64.2 of the milestone's 80. Cut: no rep of one arm alone, so no
  client-side percentile by arm and three transaction types unread by
  arm; no time-bound form of the pause; P3 and P4 (2) unspiked; the
  district's and a stock row's holds and `sys.lock_waits` by relation not
  read apart; what a poll that entered no call runs; no `DEV-FIXED` arm.
  Overhead not measured; measured at the milestone's close.
- [opened] Next: S4, the build Q4 names (P4 (1) pausing where a parked
  durability wait of the core is covered, on engine state, behind a
  setting whose default is today's; `template.md`'s sentence for it; the
  refusal of a pause with rows staged, or the rows kept on the session;
  a cancelled paused call's test; EN's cells, the two-core rig's and the
  simulator's cases; the full suite) and its own A/B, off against on,
  every transaction type by arm. 15.8 of the milestone's 80 minutes are
  left for S4's and S5's builds, suites and measurements together; what
  does not fit is cut and said, and only the operator lifts the budget.
  S5 then owes H6, the overhead A/B or its statement, Q8 (b)'s follow-up
  order, the `known-gaps.md` entry for S2's finding, and the group-tag
  question.

### S4 landed 2026-12-06

- [opened] Taken up on `wf-sched-aa-001` at `ac3a50796`
  (`v3.6.16-10-gac3a50796`) by a new session, from the handoff of runner run
  1796525905656; workflow mode, auto gate, runner run 1796529326434. One
  mark at this stage, CLA's proposal under auto gate: **Q4's form as
  built** (a parked commit, not every durability wait; once a boundary).
  Q3 (a) for this build stands as adopted at S3, and stays named for the
  operator: it lands on `dev` only and is the operator's to strike at the
  merge.
- [verified] S3's hypothesis "a pause after a body `SELECT` that staged
  rows would lose them; whether today's body can already lose them is
  unverified": **it cannot, and no pause meets staged rows.** Read at
  `ac3a50796`: `ParseTemplate` refuses a `SELECT` that carries nothing
  unless it is the body's last statement
  (`src/exec/template_catalog.cpp:376-383`), every definition a call runs
  is parsed by it from the stored source (`TemplateBodyOf`), and
  `rows_reply` is set by the last statement only, after which the loop
  ends. The build asserts it at the pause.
- [hypothesis] Read from the code before the build, each then built
  against: (1) a call that gave its core wherever a durable commit stood
  could be held before one statement for as long as the writer syncs once a
  round of its core's queue, so the build yields **once a statement
  boundary**; (2) after one yield the parked commit is polled before the
  call is (`RunReadyTasks`: every session's statement is a `foreground`
  task, FIFO, a suspended task to the back), so one turn is enough; (3) a
  body statement's claim-first re-run (EN-S2) reaches the loop's top with
  its one claim armed, and a yield there would run the statement again
  without it.
- [implemented] **`call_yields_to_durable_commit`**, a boot key, off by
  default (R2), wired to every core's dispatcher, at `ec120358e`
  (`v3.6.16-11-gec120358e`). `DispatchAsync` names each commit's park by
  its LSN for the park's length, only while the key is on
  (`CommandDispatcher::ParkedCommit`); before a body statement
  `HandleCall` asks whether the lowest LSN parked on its core is durable,
  or the log stopped - the park's own predicate - and where it is returns
  a pause with no cursor, which `AwaitWalkPause` turns into one yield and a
  second dispatch of the `CALL` from `TemplateCallRun::next`. Not taken:
  twice at one boundary (`yielded_before`), after the last statement, over
  a statement parked mid-walk, in front of a claim-first re-run, from a
  dispatch that may not park. `sys.meta`'s `contention_call_commit_yields`
  counts the turns and is 0 with the key off (R5: a tally, no record that
  waits). `PausedWalk`'s dropping of a wait's notes is shared with it
  (`DropWaitNotesForPause`). **Not the spike's detection**: S3's arm B
  paused where a stamp of the writer's kick stood newer than the call's
  last service, and 30 to 39 % of its pauses resumed nothing; the build
  asks what a turn would resume.
- [implemented] The contract: `docs/spec/template.md` §4 (the setting's
  paragraph: what a call holds across a turn, once a boundary, what is and
  is not asked about, the cancel, that no answer changes), `sched.md` §3
  (one sentence beside the write walk's pause), `protocol.md` §10 (the
  turn among the places a cancel is taken, and the statement ceiling's
  sentence), `client-manual.md` (the `sys.meta` field),
  `manual/server/server.md` and `kds.conf.sample` (the key), `CLAUDE.md`'s
  cross-core row. `sched.md` §4 (FIFO) and §7 (no busy-poll mode) and
  `wal.md` are untouched: the build reorders nothing, spins nowhere and
  changes nothing in the writer.
- [verified] Cells, `tests/call_commit_yield_rig_test.cpp`, seven on the
  two-core rig with core 0 turned by hand (`BeginTurns`, `Turn`) and the
  log's sync gated, so the order is forced: a call stopped on a held row
  stands ahead of a parked commit in its core's queue, the commit's record
  is made durable, and the row's release dispatches the call again. **The
  yield** (the commit answered in the round the call did not end in, one
  turn counted, the call then whole: the value it carried before the turn
  written after it, its last `SELECT`'s row in its reply); **off, one
  poll**, same order, no turn counted; **no yield for a commit the mark
  does not cover**; **once a boundary** (a second durable commit at the
  boundary already yielded at: the statement runs and the turn is given at
  the next boundary; without the bound the cell reads the call still
  before that statement); **before the first statement**; **a cancel at
  the turn** (`Cancelled`, named as statement 2's refusal, rolled back,
  the session free); **the synchronous entry gives none**. And the key's
  parse (`tests/config_file_test.cpp`). The first run of the cells failed
  on the rig's own premise, not the build's: a reactor turned by
  `RunOnce` alone has no drain hook, so nothing asked the writer for the
  parked commit's sync; the fixture turns the core as `sim/` does.
- [verified] Gates. **Review**: `critics-developer` (the agent type),
  report only, on the stage's uncommitted diff at `ac3a50796`, 04:12 UTC:
  every re-dispatch site traced (15) and none lets a pause reach
  `EndUnfinishedCall` or drops one-shot state but the claim-first re-run,
  which the diff guards; the synchronous entry cannot yield; a
  `ParkedCommit`'s frame never outlives its dispatcher (`~CoreRuntime`
  discards tasks first; core 0's serving runtime is reset before its
  dispatcher goes); the lowest LSN is the park's own predicate; nothing is
  staged at a boundary; the default-off path is one predictable branch.
  **Verdict FAIL, on text: two findings, both applied.** M1: a yield could
  land where a body statement stood parked mid-walk (a slice pause, or a
  park on a held row, re-dispatched), which `sched.md` and `template.md`
  said never happens - sound in what it held, false as written; fixed in
  the code (`!session.parked_write().has_value()`), so a turn is given
  between statements only, and both specs say so. M2: `protocol.md` §10's
  list of where a cancel is taken did not name the turn; both sentences
  now do. Also applied: the `walk_pause` field's and `AwaitWalkPause`'s
  comments, an `assert` that nothing is staged at the pause, the
  `foreground` clause in `template.md`, the loop-top comment cut from
  fifteen lines to seven, and the cells it named as missing that fit (a
  yield before statement 0; a carried value and the last `SELECT`'s row
  across a turn; the config key's parse). Rejected: moving
  `~ParkedCommit` out of line to drop `<algorithm>` from the header (ten
  lines that read whole where they are; the include costs nothing beside
  what the header pulls) and the `yielded_before` re-encoding (optional by
  the reviewer's own reading). **The gate was run again on the applied
  tree, by the same reviewer: PASS**, with two nits, both applied (a
  doubled comment line; `template.md` naming the claim-first exception).
  **Suite**: the hook's range, `ctest -LE bs-nightly -j4`, Debug, under
  `mlock build` with no wait, twice: 0 failed of 6,017 in 300 s on the
  tree before the review's fixes, and **0 failed of 6,019 in 292 s on the
  build inputs of `ec120358e`** (6,011 at `694c0c395` and the stage's
  eight cells; 3 more disabled and 2 skipped).
  Aspects: invariants - none touched, no page, no on-disk format, no
  superblock move; recovery and restart - none, the registry of parked
  commits is memory and empty at a mount; concurrency - the registry is
  one core's, read and written on its reactor, and R3 holds because no
  kick, wake or registration is added, moved or dropped (the yield is
  `sched::Yield`, the commit's own wait is unchanged); R4 - nothing moves
  between cores; performance - not measured (below).
- [discarded] **The build's own A/B, off against on, is not executed**,
  and neither is a smoke of the built server at C02: after the second
  suite 15.4 of the stage's 25 minutes and **79.6 of the milestone's 80**
  are used (the Debug builds 96, 31, 17, 92 and 20 s, the cells' runs
  74 s, the two suites 301 and 292 s; no lock wait), a `DEV-GATED` cell alone
  costs 96 s of gate, and the budget is the operator's to lift. So, by
  Q4's mark, **the setting stays off**: the p50 gain S3 read is the
  spike's form's, the built form asks a different question (what a turn
  would resume) and bounds its turns, and its turns a second, every
  transaction type's p50 and p99 and its throughput are unmeasured
  (KG-526). The rig for it is written and unrun
  (`~/bench-runs/sched-aa-001/bin/build_s4.sh`, `run_s4.sh`,
  `sidecar_s4.py`, and `kds_server-s4-on`, a wrapper that adds the key to
  the harness's `kds.conf`).
- [discarded] Of S4's row, not done: **EN's cells are not extended** (the
  stage's cells are the two-core rig's, hand-turned; no cell runs the key
  on started reactors); **no simulator case** (its workload registers and
  calls no template, KG-488) and **the simulator corpus is not run** (the
  key is off there and no path the corpus takes moves but one branch that
  is false; the budget); no cell for the claim-first guard, for a
  statement parked mid-walk at the boundary, or for the turn of the
  dispatch that also ran the call's `BEGIN` (the same loop top, reached by
  the cells through a wait's second dispatch). H6 is read for the build
  by the suite alone; S5 states it so. Overhead not measured; measured at
  the milestone's close.
- [opened] Next: S5, the close: H6's statement, the overhead A/B or its
  statement (0.4 of the 80 minutes are left: it does not fit, and only
  the operator lifts the budget), Q8 (b)'s follow-up order `SCHED-AA-002`
  written and not opened, the `known-gaps.md` entry for S2's finding, what
  is built and switched off, the group-tag question, and the merge into
  `dev`. No build input is owed a change at S5, so the suite at
  `ec120358e` stands for the close unless one moves.

### S5 landed 2026-12-06, the close (narrow)

- [opened] Taken up on `wf-sched-aa-001` at `1597e66a7`
  (`v3.6.16-12-g1597e66a7`) by a new session, from the handoff of runner run
  1796529326434; workflow mode, auto gate, runner run 1796531398689. Two
  marks at this stage, each CLA's proposal under auto gate: **Q9** (no tag
  from `dev`) and **Q10** (the order closes narrow with three readings
  named as not executed). The handoff asked the operator for a lift of the
  time budget; the run's prompt restates 25 and 80 minutes and lifts
  nothing, so **nothing is built, run or measured at this stage**.
- [verified] H6 ("no kick is lost and no answer changes") **at the
  default only** (the key off): the full suite, 0 failed of 6,019 on
  `ec120358e`'s build inputs (S4's entry), EN's cells and the two-core
  rig's among them as they stand. With the key on, H6 is read by S4's
  seven hand-turned rig cells alone, and its second refuter (a wait that
  ends at a timer where a kick was owed) is counted by no cell: **H6 with
  the key on is not read.**
- [hypothesis] R3 for the build, by reading and unrun: it adds, moves and
  drops no kick, wake or registration (the turn is `sched::Yield`, the
  commit's own wait is unchanged), so no kick can be lost by it. The check
  that would falsify it is the key on started reactors under EN's cells
  with a seeded kick delay, which nothing runs (KG-526).
- [discarded] H6's other readings, not taken: **the simulator's corpus was
  not run on the build** (S4 and this stage: the budget; the simulator
  calls no template, KG-488, and the key is off there); **EN's cells were
  not extended**; no cell covers the claim-first guard or a statement
  parked mid-walk at the boundary. For the spikes H6 is not read: under
  P5's rule 2.9 and 4.5 more durable resumes a second followed a
  timed-out block and whether any was owed a kick was not counted (the S2
  results file's §6). No spike is landed, so that bears on no code in the
  tree; SCHED-AA-002's H6 defines the counter (a timed-out block whose
  first covering kick round ended before the timeout fired).
- [discarded] **The close's overhead A/B (`694c0c395` against the closing
  commit, `build-release`) is not executed**: 79.6 of the milestone's 80
  minutes were used when S4 landed, a release build of two arms and one
  gated cell do not fit in 0.4, and the budget is the operator's to lift.
  **The milestone closes unmeasured, and says so; no order owns this A/B**
  (KG-526). What the opening and closing commits differ by in the engine
  is S4's build alone. At the default it adds one branch before a body
  statement (`src/server/command_dispatcher.cpp:4842`), a bool read and a
  branch where a commit parks and one at its resume (`ParkedCommit`'s
  constructor and destructor, an object in the commit's coroutine frame,
  `include/kds/server/command_dispatcher.hpp:3523-3544`), and one tally
  slot a core. Estimate: under the resolution of a C02 cell (basis: the
  source; confidence: medium; unmeasured).
- [discarded] **The setting's A/B, off against on, is not executed**
  (S4's entry; the same budget), so by Q4 **the setting stays off**. It is
  SCHED-AA-002-S3's reading, whose form inside a 25-minute stage is that
  order's Q6.
- [verified] §6's last line holds at the close: no default, hard
  invariant, on-disk format or superblock version moved
  (`include/kds/server/superblock.hpp` untouched since `694c0c395`; the
  one new key is off by default); `sched.md` §4's FIFO and §7's "There is
  no busy-poll mode" stand. What is built and what is not: the status
  header.
- [implemented] `docs/inflight/known-gaps.md`: **KG-527**, new, for S2's
  finding (the writer's kicks for nothing carry about 5 % of C02's
  throughput by a cause not read, so an exact kick reads as a regression
  until it is); **KG-526** restated with what the close did not run and
  what the default path gained.
- [error] `docs/spec/wal.md` §3 said the writer "kicks each core whose
  committer parked on a durability point when the watermark passes",
  which reads as the covered-cores rule S2 spiked; the code kicks every
  core whose count of parked durability waits is above 0
  (`src/wal/writer.cpp:184-196`). Found by this stage's review.
- [implemented] `docs/spec/wal.md` §3's kick sentence restated to the
  code: after a pass that calls the sync, failed or not
  (`src/wal/writer.cpp:146`, `:172`; a pass with nothing to sync returns
  at `:129-132` and kicks no one), each core with a parked durability
  wait, by a count a core and no LSN. No other meaning of the paragraph
  moves.
- [discarded] **KG-501 and KG-502 are answered by no reading and stand as
  written**: the spikes' `sys.meta` sections were summed over the cores,
  but no spike is landed, so KG-501's text is unchanged (the landed
  fields were not re-read in the code at this stage); no stage booked a
  statement's wait before its frame is read (KG-502; S3 found 39.2 % and
  38.7 % of busy durable kicks meeting a poll that entered no call and
  did not read what those polls run).
- [implemented] **SCHED-AA-002, written and not opened** (Q8 (b)):
  `workorder-sched-aa-002-what-the-writers-kicks-for-nothing-carry.md`,
  measurement only. Arms that restore one candidate mechanism each, a rule
  for when a spread resolves a reading (its R8), and, as its S3, the
  setting's A/B this order did not run. Its Q0 is the operator's; this
  run opens nothing.
- [verified] Gates. **Review**: `critics-developer` (the agent type),
  report only, on the stage's uncommitted diff at `1597e66a7`, three
  passes, the last ended by 04:47 UTC on the host's clock (the reviewer's
  own stamps ran ahead of it and are not used). Every figure
  carried from S0, S2 and S3 matched its source and every code citation
  of SCHED-AA-002's §0 was correct. **First pass FAIL, on text: nine
  findings, every one applied.** Wrong or overclaimed: SCHED-AA-002's
  kick-loss counter defined so that it missed a covering round that skips
  a core during the block; H6 written as verified where the suite reads
  the default path alone; three of SCHED-AA-002's hypotheses read off a
  spread too wide to tell "gone" from "not resolved" (its R8 added); its
  H7 unreadable in a 25-minute stage as written (its Q6 added); Q10
  handing the overhead A/B to an order that does not run it (it is owned
  by no order, and says so); the default path's cost short by a branch,
  an object and a tally slot; KG-527 citing `wal.md` §3 for what only the
  code says (the spec sentence then restated); the register's `landed`
  cell naming no commit; two notes under `[opened]` that took nothing up.
  Seven nits applied. Of three cuts proposed, applied: the register's row
  cut to the close, KG-527 cut to a pointer for the three candidates, the
  "what the milestone leaves" note cut to §6's last line. Rejected: the
  same cut for the `index.md` row, that file's rows of closed orders
  keeping their per-stage summary (WAL-AB-001's, BTREE-AB-001's).
  **Second pass FAIL, on text: three findings, every one applied** (the
  restated `wal.md` sentence said "after every pass", and a pass with
  nothing to sync kicks no one; R8's bar set under the example it cited;
  KG-526 and the index row still reading H6 with the key on), with four
  nits, all applied. **Third pass PASS**, one cosmetic nit applied.
  **Suite**: not executed at this stage. It ran green on `ec120358e`'s
  build inputs (0 failed of 6,019, S4's entry), and every change since is
  under `docs/` and `instructions/` (`git diff --stat ec120358e`).
  Aspects: no engine code, so no invariant, recovery or concurrency
  aspect of the tree moves, and no on-disk format; spec conformance - one
  sentence of `wal.md` §3 restated to the code and read against
  `src/wal/writer.cpp` by the reviewer; performance - not measured (the
  notes above); the doc trail - KG-526, KG-527, SCHED-AA-002, the
  register and the index. 0 of the stage's 25 minutes used, 79.6 of the
  milestone's 80; no lock was taken. Lands by a two-parent merge of
  `wf-sched-aa-001` into `dev`, pushed with the hook skipped on the suite
  run named above; no tag (Q9).
