# Work order SCHED-AA-001 - what a woken task waits for: the reactor's idle block, its poll order inside a round, a `CALL` body's poll, and the WAL writer's kick (exploratory)

Status: **OPEN 2026-12-06** (workflow mode, auto gate, runner run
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
built. Written by CLA in a claude.ai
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
| Q2 | `sched.md` §4, FIFO inside `foreground`: may a woken task or a holder's arrival be polled ahead of the queue | (a) yes, behind a setting; (b) no: P3 and P4 (2) are not spiked | (a) for the spike only; (b) if TXN-AB-001 is opened first, since the verifier reads the queue as under one waiter after HOT-1 | **(a), for the spike only**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06: TXN-AB-001 is written and not opened; nothing lands against `sched.md` §4 without the operator's own mark (R6). S0 read P3 as having nothing to pass at C02 (`sched-aa-001-s0-census.md` §7) |
| Q3 | Whether a `CALL` body may pause between statements (P4 (1); `docs/spec/template.md` §4, the record §10.1) | (a) yes, at a bound, holding what a paused write holds; (b) no | (b) unless Q2 is (a): alone it gains nothing by the verifier's reading | **(a), for the spike only**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06: Q2 is (a), and S0 found a busy destination's kick-to-resume the largest part read (245.38 and 288.04 µs on the mean, an estimated 210 to 260 µs of it before the task's round begins); nothing lands against `template.md` without the operator's own mark (R6) |
| Q4 | Which candidates are built at S4 | the operator's, on S1 to S3's results files | asked at S3's end; none proposed now. **At S2's end, for P5 alone: not built** (its spike lowers the throughput: `d` -5.28 %, outside rep1's spread, and -4.97 %, inside rep2's, 0 of 9 blocks up over both; `results-sched-aa-001-s2-v3.6.16-8-gf0e785e96.md` §2); P4's part of the proposal is S3's | open |
| Q5 | The method and the cell | (a) C02 at eight cores under `DEV-FIXED` at `L100`, with one `DEV-GATED` rep an arm beside it; (b) `DEV-GATED` only; (c) the operator's | (a), once WAL-AB-002-S0 has verified the rig; else (b) | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06: the fixed device's rig needs a privileged command the runner's session refuses, so no `DEV-FIXED` arm can run in it |
| Q6 | Whether P5 stays here or becomes a `WAL` order | (a) here: its question is what a kick costs a reactor; (b) a `WAL` order of its own | (a) | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796517073521), 2026-12-06 |
| Q7 | How S2's A/A spread is formed inside the stage's 25 minutes (R1's bar needs one; four gated reps of two arms at S0's length are 48 minutes) | (a) reps of one arm each, as many as fit: one an arm, no spread; (b) both arms in one binary, alternating in 20 s windows inside a gated rep (`ABBA` then `BAAB`), the spread being the statistic under every within-block relabelling of the windows; (c) the operator lifts the budget | (b): the one design that yields a spread in the budget. Its cost: no client-side percentile by arm, a p99 a 20 s window resolved poorly, and a spread that is not one between reps | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796522413123), 2026-12-06; the design, its statistic and its limits: the S2 results file's §1 and §9 |
| Q8 | Where the cause of P5's throughput loss is read (S2 left three candidates, the drain's pump, the idle state's depth and the CPU scheduler's wake path, unseparated: the S2 results file's §5) | (a) the separating arms inside S3; (b) a follow-up order (`SCHED-AA-002`) written at this order's close, opened by the operator; (c) not read | (b): S3 is P4's and has 25 minutes; two of the separating arms need the host's settings (cpuidle, the CPU scheduler), which §6 leaves to HOST-AA-001; and the finding (today's kicks for nothing carry about 5 % of C02's throughput by a mechanism not read) is a lever of its own, not P5's | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796522413123), 2026-12-06; S5 writes the order and a `known-gaps.md` entry for the finding, and this run opens neither |

## 5. Stages

Six stages: a large milestone. Group tags are the close's question
(`rule-dev-branch.md` rule 6); nothing lands on `main` from this order
before the operator's merge.

| stage | what | gate |
|---|---|---|
| **S0** | The census, on paper: every site that kicks a core and what it publishes first; every wait a kick ends; `[record]`'s citations re-read; R3's argument for P5's slot. Then the readings by a spike: H1's kick-to-poll latency by cause, H5's futile kicks, a resumed task's place in its round, the idle blocks by what ended them. P1, P2 and P5 dropped here where H1 or H5 is refuted | documents and a results file; review; **stops for Q1 to Q3** |
| **S1** | P1 (and P1h under Q1 (b)) and P2 as spikes: H2, H3. **Void**: its three candidates were dropped at S0 (§8) | results file; review |
| **S2** | P5 as a spike, if H5 held: `w5_resume`, the reactor's futile wakes, throughput. **Landed: the bar is refuted** (the throughput falls); both arms in one binary, in alternating windows (Q7 (b)) | results file; review |
| **S3** | P3 and P4 as spikes under Q2 and Q3: H4. The proposal Q4 is asked on | results file; review; **stops for Q4** |
| **S4** | The build of what Q4 marks: each behind its setting, `sched.md` §4 and §7 (and `wal.md`, `template.md` where touched) restated, EN's cells extended, the two-core rig's and the simulator's cases | review; full suite; simulator corpus |
| **S5** | The close: H6, the overhead A/B, `known-gaps.md` (KG-501, KG-502 where a reading answers them; S2's finding, Q8), the follow-up order Q8 (b) names, what is built and switched off | the close's suite |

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
