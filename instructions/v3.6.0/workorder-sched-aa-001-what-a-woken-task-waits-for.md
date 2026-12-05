# Work order SCHED-AA-001 - what a woken task waits for: the reactor's idle block, its poll order inside a round, a `CALL` body's poll, and the WAL writer's kick (exploratory)

Status: **WRITTEN 2026-12-05, not opened.** Written by CLA in a claude.ai
session on `sched-wake-order`, a branch of the session's clone and no
worktree, from `1cd7b5dac` (`origin/dev`, `v3.6.13-14-g1cd7b5dac`),
documents only, on the operator's words of 2026-12-05, given in Korean and
rendered here (`raft-marks-2026-12-05.md` §3): *"Write a milestone that
deals with the content below and push it to dev"*, the content being four
items of CLA's answer of the same session: HOT-5, REACT-PARK-1,
REACT-HOL-1, and the WAL writer's kick of every core that has a durable
waiter. **Nothing was built, run or measured.** Inside this file `S0`,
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
| Q0 | Whether the order is opened, and how far | (a) S0 only: the census and the readings; (b) through the spikes (S3); (c) through the close | (a): three of the four are weakened and one rejected, and H1 and H5 can end P1, P2 and P5 at S0 | open |
| Q1 | `sched.md` §7, "There is no busy-poll mode": may a bounded spin before the block exist behind a setting | (a) yes, default 0 (today); (b) only the holder-scoped form P1h; (c) no: P1 is not spiked | (a) for the spike; the form that lands is S1's figures' | open |
| Q2 | `sched.md` §4, FIFO inside `foreground`: may a woken task or a holder's arrival be polled ahead of the queue | (a) yes, behind a setting; (b) no: P3 and P4 (2) are not spiked | (a) for the spike only; (b) if TXN-AB-001 is opened first, since the verifier reads the queue as under one waiter after HOT-1 | open |
| Q3 | Whether a `CALL` body may pause between statements (P4 (1); `docs/spec/template.md` §4, the record §10.1) | (a) yes, at a bound, holding what a paused write holds; (b) no | (b) unless Q2 is (a): alone it gains nothing by the verifier's reading | open |
| Q4 | Which candidates are built at S4 | the operator's, on S1 to S3's results files | asked at S3's end; none proposed now | open |
| Q5 | The method and the cell | (a) C02 at eight cores under `DEV-FIXED` at `L100`, with one `DEV-GATED` rep an arm beside it; (b) `DEV-GATED` only; (c) the operator's | (a), once WAL-AB-002-S0 has verified the rig; else (b) | open; asked when S0 opens |
| Q6 | Whether P5 stays here or becomes a `WAL` order | (a) here: its question is what a kick costs a reactor; (b) a `WAL` order of its own | (a) | open |

## 5. Stages

Six stages: a large milestone. Group tags are the close's question
(`rule-dev-branch.md` rule 6); nothing lands on `main` from this order
before the operator's merge.

| stage | what | gate |
|---|---|---|
| **S0** | The census, on paper: every site that kicks a core and what it publishes first; every wait a kick ends; `[record]`'s citations re-read; R3's argument for P5's slot. Then the readings by a spike: H1's kick-to-poll latency by cause, H5's futile kicks, a resumed task's place in its round, the idle blocks by what ended them. P1, P2 and P5 dropped here where H1 or H5 is refuted | documents and a results file; review; **stops for Q1 to Q3** |
| **S1** | P1 (and P1h under Q1 (b)) and P2 as spikes: H2, H3 | results file; review |
| **S2** | P5 as a spike, if H5 held: `w5_resume`, the reactor's futile wakes, throughput | results file; review |
| **S3** | P3 and P4 as spikes under Q2 and Q3: H4. The proposal Q4 is asked on | results file; review; **stops for Q4** |
| **S4** | The build of what Q4 marks: each behind its setting, `sched.md` §4 and §7 (and `wal.md`, `template.md` where touched) restated, EN's cells extended, the two-core rig's and the simulator's cases | review; full suite; simulator corpus |
| **S5** | The close: H6, the overhead A/B, `known-gaps.md` (KG-501, KG-502 where a reading answers them), what is built and switched off | the close's suite |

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
