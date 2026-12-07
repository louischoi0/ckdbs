# Work order SCHED-AA-002 - what the WAL writer's kicks for nothing carry, and the built yield's A/B: the two readings SCHED-AA-001's close left (exploratory, measurement only)

Status: **CLOSED NARROW 2026-12-06** at S4 on worktree `wf-sched-aa-002`
(runner run 1796540567402): S0, S1 and S3 landed, S2 not opened (no
launcher, R4). The mechanism is not read: H1 not resolved, M1 read as
refuted (H2, CLA's reading; R8 not met), M2 and M3 unread; KG-527 and KG-526 restated; no lever's order
written (H3 not run); Q4 (a). Opened 2026-12-06 in workflow mode at
`2a03a6851` (`v3.6.17-14-g2a03a6851`), under auto gate (runner run
1796534707392): Q0 (b), S0, S1 and S3.
Written 2026-12-06, before it was opened. Written by CLA in workflow
mode on worktree `wf-sched-aa-001` at `1597e66a7`
(`v3.6.16-12-g1597e66a7`), documents only, at SCHED-AA-001's close
(SCHED-AA-001-S5, runner run 1796531398689). **No operator's word asked for
it**: SCHED-AA-001-Q8 (b) names it, and that mark is CLA's proposal,
adopted under auto gate (runner run 1796522413123), so this order is
CLA's and opening it is the operator's (Q0). **Nothing was built, run or
measured for it when it was written.** Inside this file `S0`, `R1`, `Q1` are `SCHED-AA-002-S0`,
`-R1`, `-Q1`.

**Follows SCHED-AA-001**
(`workorder-sched-aa-001-what-a-woken-task-waits-for.md`, closed narrow
2026-12-06), which left it two readings: why a WAL writer that kicks only
the cores whose waits became durable loses about 5 % of C02's throughput
(SCHED-AA-001-S2; its cause was not read, KG-527), and the A/B of
`call_yields_to_durable_commit`, off against on, which SCHED-AA-001-Q4
makes the condition for the setting ever being on and which the
milestone's time budget cut (KG-526).

**Source**: `bench/v3.6.16/results-sched-aa-001-s2-v3.6.16-8-gf0e785e96.md`
§2, §4 to §6 and §9 (the finding, the three candidates, the arms that
would separate them, the resumes after a timeout);
`bench/v3.6.16/results-sched-aa-001-s3-v3.6.16-9-gf7791bcb8.md` §2, §5, §8
(what the build's A/B owes); `instructions/v3.6.0/sched-aa-001-s0-census.md`
§4 (the slot's fence argument); SCHED-AA-001's Stage log, S4.

Tags: `[source-read]` read in the tree at `1597e66a7` by CLA in this
session; `[measured]` quoted, with its file; `[design]` CLA's, unbuilt;
`[assumed]` unverified.

## 0. What SCHED-AA-002 is

`[measured]`, SCHED-AA-001-S2's results file (C02, eight cores, 20
sessions, `DEV-GATED`, two reps of alternating 20 s windows; arm A today's
kick, arm B a kick only where the durable mark covers a core's lowest
waited LSN):

- 32.2 % and 33.3 % of the writer's kicks reach a core none of whose waits
  the durable mark covers (SCHED-AA-001-S0: 32.3 %);
- under arm B the wakes that resumed and ran nothing fall from 724.4 to
  0.59 a second, `w5_resume` does not move, and **the throughput falls**:
  `d` -5.28 % (outside rep1's spread of ±3.60 %) and -4.97 % (inside
  rep2's -5.31 % to +5.22 %), 0 of 9 blocks up over both reps;
- the writer's sync cycle is 7.4 % and 8.9 % longer under arm B (530.2 to
  569.3 µs and 516.5 to 562.6 µs a device sync): the sync itself is longer
  from call to return (466.0 to 492.1 µs; 462.0 to 494.9 µs) and so is the
  gap between two syncs (65.9 to 78.1 µs; 55.6 to 68.9 µs);
- drain passes taken with a commit pending fall (`d` -6.8 % and -7.7 %),
  and drains that waited out another thread's log write fall by about a
  third;
- 2.9 and 4.5 more durable resumes a second follow a block the 1 ms
  timeout ended; whether any was owed a kick was not read.

`[source-read]` at `1597e66a7` (no file under `src/wal`, `include/kds/wal`,
`src/sched` or `include/kds/sched` moved since S2 read them at
`f0e785e96`):

- **The writer's pass.** `WalWriter::Pass` sleeps until `requested_` is
  above `durable_` (`src/wal/writer.cpp:108-114`), takes `requested_` as
  its target once (`:119`, "the snapshot rule", `:134-138`), syncs with no
  lock held (`:146`), publishes the target (`:154-159`), kicks (`:172`)
  and returns to the sleep. It never reads the stream's flushed point
  itself: its next target is whatever a reactor asked for meanwhile.
- **Who asks.** A reactor's drain pass with a commit pending
  (`src/wal/manager.cpp:787-808`; counted at `:754`) calls
  `RequestSyncNow`, which flushes the instance's ring (`:283`) and asks
  the writer for the stream's flushed point (`:295`). The flush is of
  every core's staged bytes, not the caller's alone.
- **The kick.** `KickDurableWaiters` kicks every core whose count of
  parked durability waits is above 0 (`src/wal/writer.cpp:184-196`).

**In one line**: a third of the writer's kicks wake a core for nothing, and
taking them away costs about 5 % of the throughput, so they do work
nobody wrote down; arms that restore one mechanism each read which work,
and the setting SCHED-AA-001 built is read for the first time.

## 1. The candidate mechanisms `[assumed]`

Each is SCHED-AA-001-S2's (its results file's §5), none separated there.

- **M1 - the drain's pump.** A core woken for nothing whose commit is
  still parked takes a drain pass, which flushes every core's staged bytes
  and moves the writer's request to the new flushed point. The writer's
  next pass then starts sooner and covers more. It fits the shorter gap,
  the shorter syncs and the drain counts. It does not say why a wait whose
  core already asked needs a second ask; S0 reads that on paper.
- **M2 - the depth of the idle state.** The writer's thread is unpinned on
  the reactors' CPUs and sleeps through each sync; with 724 fewer wakes a
  second the CPUs idle longer and deeper, and a wake pays the exit latency
  of the state reached (C2_ACPI's is 127 µs on the host). S2's rep2 read
  the direction (the C2 share of idle entries 8.21 % against 8.65 %) and
  did not resolve it.
- **M3 - the CPU scheduler's wake path.** The host runs `scx_bpfland -m
  auto`; how soon a woken thread runs and where it is placed may differ
  with fewer wakes, apart from the idle depth. A sleeping reactor's wake
  from a lock release is 0.50 and 0.39 µs slower under arm B, outside the
  spread in both reps.

## 2. The arms `[design]`

All in one binary, S2's spike (SCHED-AA-001-S0's counters and the P5 rule
behind a flag file) applied to a copy of the head, an arm being a flag the
writer's thread reads. Whether S0's and S2's edit scripts
(`bench/v3.6.16/archive/sched-aa-001-s0/rig/apply_spike.py`,
`archive/sched-aa-001-s2/rig/apply_p5.py`) still apply after
SCHED-AA-001-S4's edits is unverified; S0 checks it.

| arm | the writer's kick | beside it |
|---|---|---|
| **A** | today's (every core with a count above 0) | nothing |
| **B** | covered cores only | nothing |
| **B+ask** | covered cores only | after a pass the writer reads the stream's flushed point and, where it is above the mark it just published, takes it as its next target without waiting to be asked |
| **A+ask** | today's | the same self-ask |
| **B+flushask** | covered cores only | after a pass the writer takes a tried flush of the instance's ring (`TryFlush`, busy answered rather than waited on) and takes the new flushed point as its next target without waiting to be asked. Added at S0 (results file §1): the flush half of M1, which `B+ask` cannot restore. CLA's proposal, adopted under auto gate (runner run 1796534707392) |
| **B+pin** | covered cores only | the writer's thread on one CPU that S0 names with its core type, on which no reactor, driver, collector or sidecar runs (`sched_setaffinity`, the process's own right). The host is hybrid: a spare CPU may be an E-core, which changes the writer's speed as well as its placement, and the results file says which it was |
| **B+shallow** | covered cores only | C2_ACPI and C3_ACPI held off on the server's CPUs for the arm (`cpuidle/state*/disable`, the host's, privileged) |
| **B+eevdf** | covered cores only | the kernel's default CPU scheduler in place of `scx_bpfland` for the rep (the host's, privileged, host-wide) |

`B+ask` is a flush-free ask: it moves the target only to what is already
flushed, so it tests the request half of M1 and not the flush half. The
writer has no reader of the stream's flushed point today
(`include/kds/wal/writer.hpp`: it touches the stream only through
`sync_`); the spike adds one, safe by the snapshot rule, the bytes below
the point having been written before the read. **It may restore
little**: every `RequestSyncNow` asks right after it flushes
(`src/wal/manager.cpp:283`, then `:295`), so bytes flushed and not yet
asked for come only from a flush made outside it, which S0 counts on
paper before the arm is built. Where S0 finds the flush is what matters,
the arm that restores M1 is a drain taken at the kicked cores' period,
and S0 says so before S1 runs.

## 3. The hypotheses `[design]`, and what would refute each

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | The loss repeats at the head: under arm B the driver's throughput is below arm A's, outside the spread | A against B in windows inside two gated reps, S2's statistic | `d` inside a spread that resolves (R8) in both reps (the finding is then not there at the head: the order ends at S0 and KG-527 is restated) |
| H2 | M1: `B+flushask` (S0's replacement for `B+ask`, CLA's proposal, adopted under auto gate (runner run 1796534707392)) restores the writer's cycle - device syncs a second and the throughput are inside the spread against A and above B | `B+flushask` against B and against A, in windows of one rep (S1's row says whether as pairs or as three arms a block) | `B+flushask` against B inside a spread that resolves (R8). It refutes M1 as one arm restores it, the flush and the ask together |
| H3 | If H2 holds, a self-asking writer is a lever of its own: `A+ask` moves the throughput or a transaction type's p50 or p99 outside the spread, as a gain | A against `A+ask` | every one of them inside the spread (today's kicks already pump enough; nothing is proposed) |
| H4 | M2: with C2_ACPI and C3_ACPI held off, arm B's loss against arm A is gone | A and B, both under the shallow setting, the reactor CPUs' `cpuidle` counters as a per-window delta | B still below A outside the spread under it. It holds only where B against A is inside a spread that resolves (R8) and above S0's `d` of B against A by more than that spread's half-width |
| H5 | M3: with the writer's thread on a CPU of its own, or under the kernel's default scheduler, arm B's loss is gone | A and B under each; the writer's CPU's idle states read apart (a pinned writer's CPU sleeps a sync's length, which bears on M2 as well, so `B+pin` alone does not tell M2 from M3) | B still below A outside the spread under both. It holds only where B against A is inside a spread that resolves (R8) and above S0's `d` of B against A by more than that spread's half-width |
| H6 | No kick is lost under arm B | a counter the spike gains: a durable resume after a block the timeout ended, where the first kick round whose published mark covered the wait ended before the timeout fired (a covering round that kicked the core would have ended the block, a kick being latched in the eventfd) | any count above 0 |
| H7 | `call_yields_to_durable_commit` on repeats the spike's gain with no regression: NewOrder's p50 below off's, outside the spread, and no transaction type's p50 or p99 and no throughput the other way | off against on at the head, every one of the five transaction types by arm, in the form Q6 marks: the key is a boot key, so the build as it stands gives one arm a rep, and two reps an arm with their gates do not fit a 25-minute stage (SCHED-AA-001-Q7) | NewOrder's p50 inside the spread, or any type's p50 or p99 or the throughput worse outside it (the setting then stays off, and whether it is removed is Q4) |

## 4. Rules

- **R1. Measurement only.** Every arm of §2 is a spike that is not landed,
  and no engine code lands from this order. A lever a reading names (H3: a
  writer that asks itself) is an order of its own, written at the close and
  opened by the operator.
- **R2. The method is the operator's** (`CLAUDE.md`, `DEV-*`), asked at Q1.
  A figure is compared only with figures of the same method: S2's and S3's
  are `DEV-GATED` at C02 with `KDS-0019`'s settings.
- **R3. A kick that is lost is a defect** (EN-S1; SCHED-AA-001-R3). Arm B
  keeps the census's §4 fence, the slot compared against the higher of the
  writer's and the stream's durable marks, and carries H6's counter before
  its first rep.
- **R4. The host's settings are the host's.** `B+shallow` and `B+eevdf`
  need privileged commands, which the runner's session refuses
  (SCHED-AA-001-Q5): they run only from a launcher the operator approves,
  each restores what it changed when the rep ends, and a scheduler change
  holds every other session of the host off for its length. Neither
  changes a default; what the host should run is HOST-AA-001's.
- **R5. The budget** is 25 minutes a stage and 80 the milestone, building
  included; what does not fit is cut and the results file says what. Only
  the operator lifts it.
- **R6. The last run of a repeated cell collects its waits through ASH.**
- **R7. Landing** is `docs/rules/rule-dev-branch.md`'s. This order's close
  owes no overhead A/B of its own: nothing lands in the engine, and the
  close says so. SCHED-AA-001's overhead A/B, which its close did not
  run, is not taken here (KG-526).
- **R8. A reading resolves only where its spread's half-width is at most
  3.6 %, under the 5 % effect it is to read** (S2's rep1, six blocks of
  four 20 s windows: ±3.60 % on the
  throughput, which read a `d` of -5.28 % as outside; rep2's three blocks
  read -4.97 % as inside -5.31 % to +5.22 %). A `d` inside a wider spread
  is "not resolved": it neither holds nor refutes a hypothesis, and Q2's
  condition is not met by it. Each stage names its blocks an arm before
  its first rep; an arm added to a block widens every arm's spread, so a
  three-arm stage that cannot reach R8 in its budget runs its pairs in
  turn.

## 5. Items for the operator (SCHED-AA-002-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only; (b) through S1 and S3, the arms that need no privilege; (c) the whole order | (b): S2's two arms need the operator's launcher, and S1 may settle the cause without them | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796534707392): S0, S1 and S3 are opened; S2 is not, short of Q2's condition and the operator's launcher |
| Q1 | The method and the cell | (a) `DEV-GATED`, C02 at eight cores with `KDS-0019`'s settings, as S2 and S3; (b) `DEV-FIXED` at a level beside it; (c) the operator's | (a): the finding is a `DEV-GATED` figure and is compared with nothing else. (b) would say whether the loss follows the sync's length, and needs the fixed device's rig | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796534707392) |
| Q2 | The privileged arms (`B+shallow`, `B+eevdf`) | (a) run here from a launcher the operator approves; (b) left to HOST-AA-001; (c) not run | (a) only where S1 refutes H2; else (c) | **(a) only where S1 refutes H2, else (c)**, CLA's proposal, adopted under auto gate (runner run 1796534707392). Under (a) the arms still wait for a launcher the operator approves (R4); auto gate grants no privilege. **At S1**: H2 read as refuted in its throughput clause with the throughput's spread at ±5.89 %, wider than R8's 3.6 %, the `d` (-9.99 %) outside it and against H2's direction; reading that as Q2's condition met is CLA's proposal, adopted under auto gate (runner run 1796536988173). No launcher exists in the run, so S2 stays not opened |
| Q3 | Whether `A+ask` is run (H3) | (a) yes, where H2 holds; (b) no | (a): one more arm of the same binary, and it is the reading that says whether the finding is a lever | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796534707392) |
| Q4 | `call_yields_to_durable_commit` after S3 | (a) H7 holds: the setting stays, off by default, and turning the default is a later word of the operator's; (b) H7 refuted: the setting and its code are removed by an order of its own; (c) H7 refuted: it stays, off | (a) or (b) by the reading; not (c), a switch nobody may turn being code the suite must carry | **(a) or (b) by H7's reading, never (c)**, CLA's proposal, adopted under auto gate (runner run 1796534707392); which one is read at S4. **At S3**: H7 holds as read, with "throughput" read as the instance's total (three types' own rates fall outside their spreads by under 0.5 point, against H7); that reading is CLA's proposal, adopted under auto gate (runner run 1796538826662). **At S4: (a)**, CLA's proposal, adopted under auto gate (runner run 1796540567402): the setting and its code stay, off by default; nothing is removed |
| Q5 | Whether S3 belongs here or is an order of its own | (a) here; (b) its own | (a): it is what SCHED-AA-001's close left, on the same cell and method, one stage long | **(a)**, CLA's proposal, adopted under auto gate (runner run 1796534707392) |
| Q6 | How S3 forms H7's spread inside its stage | (a) the operator lifts S3's budget to two gated reps an arm, the client's percentiles by arm; (b) a spike over the head that reads the key from a flag file each core polls, both arms in windows of one rep as S2's and S3's were, the server's histogram extended to the five types; (c) one rep an arm: a direction, no bar, and the setting stays off | (b): the one form that yields a spread in 25 minutes. Its cost: what is measured is the build plus the switch, not the build as it boots, and the percentiles are the server's (S3's limits). (a) is the reading Q4's words ask for and is the operator's to allow | **(b)**, CLA's proposal, adopted under auto gate (runner run 1796534707392) |

## 6. Stages

Five stages: a large milestone. No group tags are fixed: nothing here
lands in the engine, and `dev` carries no tag (`rule-dev-branch.md`
rule 6).

| stage | what | gate |
|---|---|---|
| **S0** | On paper: what moves the writer's request and when the writer finds work at a pass's end; why a parked commit whose core asked could need a second ask; which half of M1 an arm must restore; H6's counter. Then the spike at the head and **H1 and H6**: A against B in two gated reps of S2's design, six blocks a rep or more (R8). Ends the order where H1 is refuted | documents and a results file; review |
| **S1** | The pump: `B+flushask` against B and against A (`B+ask` only if the budget holds it after them; CLA's proposal, adopted under auto gate (runner run 1796534707392), at S0), then `A+ask` against A under Q3, each pair at the blocks R8 needs (three arms in one block only if S0's spread says it resolves): **H2, H3**; `B+pin` if the budget holds it | results file; review |
| **S2** | The host's arms under Q2: `B+shallow`, `B+eevdf`, `B+pin` where S1 left it: **H4, H5** | results file; review; the operator's launcher |
| **S3** | `call_yields_to_durable_commit`, off against on at the head in the form Q6 marks, every transaction type by arm, its turns a second (`contention_call_commit_yields`), the length a call holds its rows: **H7**. Independent of S0 to S2 and may run first | results file; review |
| **S4** | The close: which mechanism, KG-527 and KG-526 restated or struck, the lever's order if a reading names one, Q4 | the close's suite (documents only: the suite stands on the last build input's run) |

## 7. What SCHED-AA-002 does not do

- It does not build P5, change the writer's kick, the drain or the
  writer's pass in the tree, or land a counter.
- It does not turn `call_yields_to_durable_commit` on by default, extend
  its cells (EN's, the claim-first guard, a statement parked mid-walk) or
  add a simulator case; those stay KG-526's.
- It does not change the host's `cpuidle` policy, its CPU scheduler or the
  writer thread's placement outside a rep (HOST-AA-001).
- It does not re-open SCHED-AA-001's dropped candidates (P1, P1h, P2, P3,
  P4 (2), the any-kick pause).
- It moves no default, hard invariant or superblock version.

## 8. What must be met first, and what waits for it

- The operator opens the order (Q0) and names the method (Q1). Met for this run by the Q0 and Q1 marks, CLA's proposal, adopted under auto gate (runner run 1796534707392); whether that stands as the operator's opening is the operator's.
- S2 waits for a launcher the operator approves (Q2, R4).
- S3's rig was written at SCHED-AA-001-S4 and never run; it is outside
  the tree (`~/bench-runs/sched-aa-001/bin/` on the ukjin host:
  `build_s4.sh`, `run_s4.sh`, `sidecar_s4.py`, `kds_server-s4-on`), so a
  session on another host writes it again.
- A measuring host another order holds is shared by turns, under `mlock`,
  and the results file states the waits.

## 9. Stage log (CLA, appended as stages land)

### Written 2026-12-06, not opened

- [paused] Written at SCHED-AA-001's close on `wf-sched-aa-001` at
  `1597e66a7`, documents only, from SCHED-AA-001-S2's and -S3's results
  files and its Stage log. Re-read at `1597e66a7` by CLA:
  `src/wal/writer.cpp:99-175`, `:184-196`; `src/wal/manager.cpp:271-299`,
  `:754`, `:787-808`. It stands written and waits for the operator's Q0.

### S0 - landed 2026-12-06

- [measured] SCHED-AA-002-S0 on `wf-sched-aa-002` at `2a03a6851`
  (`v3.6.17-14-g2a03a6851`), `DEV-GATED`, C02 with `KDS-0019`'s settings,
  SCHED-AA-001-S2's window design. Both apply scripts applied unchanged
  at the head. Results:
  `bench/v3.6.17/results-sched-aa-002-s0-v3.6.17-14-g2a03a6851.md`;
  raw output and rig: `bench/v3.6.17/archive/sched-aa-002-s0/`. The
  stage's builds and reps took 24.3 of its 25 minutes, with no lock wait.
- [experiment] On paper (results §1): only a reactor's ask moves the
  writer's request. Each drain ask flushes the instance's whole ring, and
  a core with a parked commit asks again on every iteration it runs, so a
  kick for nothing pumps other cores' staged bytes to the writer. Bytes
  flushed and never asked for come only from a roll, a seal or a ring-full
  drain. `B+ask` should restore little, and the flush half is the
  candidate. `B+flushask` (§2) replaces `B+ask` in S1 (H2, S1's row), CLA's
  proposal, adopted under auto gate (runner run 1796534707392).
- [measured] H1 is not resolved. Driver throughput, arm B against arm A:
  rep1 `d` +2.98 % inside ±4.03 % (6 blocks; the harness's guard
  discarded the rep for 430 MiB of foreign writes, and it is read as a
  diagnostic); rep2 `d` -4.01 % inside ±7.10 % (5 blocks, cut to fit the
  budget). Neither band is at or under R8's 3.6 %, so the order does not
  end at S0. SCHED-AA-001-S2's 0-of-9 blocks up did not repeat: 6 of 11
  blocks are up.
- [measured] The writer's gap between two device syncs is longer under
  arm B in all 11 blocks: +15.0 % (±7.66 %) and +16.3 % (±9.25 %), outside
  both times (S2: +17 % and +21 %). In rep2 a device sync is also longer
  (+15.5 %) and syncs a second fall (-13.6 %), both outside; in rep1
  neither is outside.
- [verified] H6 ("No kick is lost under arm B") holds. The counter found
  0 lost kicks in each arm of each rep, over 2,917 and 1,221 timeout-ended
  durable resumes under B. rep2's counter was corrected after the review:
  a round that read the slot before the wait registered is not a loss.
  The waits that no recorded writer round covered (`no_round`: 540 and 387
  under B, 365 and 171 under A) fall outside H6's test, and why they found
  none is open for S1's spike.
- [hypothesis] S1's designs cannot resolve 4 % in its budget. Estimate:
  8 to 19 blocks a rep are needed (confidence: low). S1 reads the writer's
  cycle first and states the throughput's spread beside it.
- Reviews (`critics-developer`): one pass over H6's counter code, during
  rep1. Its findings 1 and 3 were fixed for rep2; findings 2 and 4 were
  not, and both are stated in results §5. One pass over the documents: 8
  errors fixed by the reviewer and 4 overreaches cut by CLA.
  - The wrong flush-without-ask list was fixed.
  - The `no_round` explanation was reduced to `[assumed]`.
  - The block-count estimate was widened.
  - The budget's wall time was stated.
- Suite: no build input moved since `ec120358e`, whose suite read 0 failed
  of 6,019 (SCHED-AA-001-S4). This stage changes `bench/` and
  `instructions/` only, so the suite was not run again.
- Aspects: no engine code, on-disk format, recovery path or cross-core
  rule was touched, so those aspects do not apply.

### S1 - landed 2026-12-06

- [measured] SCHED-AA-002-S1 on `wf-sched-aa-002` at `d0c9fab63`
  (`v3.6.17-15-gd0c9fab63`), `DEV-GATED`, C02 with `KDS-0019`'s settings,
  one gated rep of 40 windows (10 blocks), arm B against `B+flushask`.
  Results: `bench/v3.6.17/results-sched-aa-002-s1-v3.6.17-15-gd0c9fab63.md`;
  raw output and rig: `bench/v3.6.17/archive/sched-aa-002-s1/`. Build and
  rep took 17.0 of the stage's 25 minutes, with no lock wait.
- [implemented] The spike gained `B+flushask` (`rig/apply_s1.py`): after a
  successful pass's kick round the writer tries a flush of the ring and asks
  itself for the flushed point, behind a second flag file. It also gained a
  breakdown of H6's `no_round` waits. Not landed (R1).
- [refuted] H2 ("M1: `B+flushask` restores the writer's cycle") in its
  throughput clause. Device syncs a second rise +21.07 % (outside ±9.57 %)
  and the gap between syncs falls from 79.9 to 15.5 µs, but the driver's
  throughput falls 9.99 % (outside ±5.89 %, 1 of 10 blocks up). Parked
  commits a sync fall from 1.34 to 0.99, and the server p50 of `COMMIT` and
  NewOrder rise +21.4 % and +11.3 % (both outside). The spread is wider
  than R8's 3.6 %, so the refutation is CLA's reading of a `d` outside it
  and against H2's direction: CLA's proposal, adopted under auto gate
  (runner run 1796536988173), recorded in Q2's mark.
- [verified] H6 ("No kick is lost under arm B") holds again: 0 lost kicks
  over 8,257 timeout-ended durable resumes. Of the `no_round` waits, 474
  and 543 became durable between the writer's publish and the round's
  record (the counter's blind spot). 412 and 306 are covered by no mark at
  the leave; their cause is unread.
- [discarded] `B+flushask` against A (H2's second leg) was not run: the
  rep ran B against `B+flushask` only, and H2's "above B" already fails.
  `A+ask` (H3) was not run: Q3 (a) runs it only where H2
  holds. `B+pin` was cut: the 8 minutes left could not hold a gated rep.
  S2 stays not opened: Q2's condition reads as met, but no launcher the
  operator approves exists in this run (R4).
- [error] Review (`critics-developer`), one pass over the spike during the rep's
  gate. Finding 1 was fixed in the rig after the rep: on a one-core
  instance the writer's flush would race the reactor on an unlatched
  stream. The measured binary predates the fix, which is never reached at
  `cores = 8`. Finding 4 (two biases in the `no_round` split) is stated in
  results §3. The two cuts (merge the flag polls, derive `passes`) were
  rejected: the spike is unlanded and they change no reading.
- [discarded] Suite not run: no build input moved since `ec120358e`, whose suite read 0 failed
  of 6,019 (SCHED-AA-001-S4). This stage changes `bench/` and
  `instructions/` only, so the suite was not run again.

### S2 - not opened

- [paused] Not opened under Q0 (b). Q2's condition reads as met at S1,
  but `B+shallow` and `B+eevdf` need a launcher the operator approves
  (R4), and none exists in the run. H4 and H5 stay unread.

### S3 - landed 2026-12-06

- [measured] SCHED-AA-002-S3 on `wf-sched-aa-002` at `6ba92e15c`
  (`v3.6.17-16-g6ba92e15c`), `DEV-GATED`, C02 with `KDS-0019`'s settings,
  one gated rep of 40 windows (10 blocks), the setting off against on in
  Q6 (b)'s form. Results:
  `bench/v3.6.17/results-sched-aa-002-s3-v3.6.17-16-g6ba92e15c.md`; raw
  output and rig: `bench/v3.6.17/archive/sched-aa-002-s3/`. Build and rep
  took 19.1 of the stage's 25 minutes (the gate's three tries 228 s), with
  no lock wait. Milestone so far: 60.4 of 80 minutes.
- [implemented] The spike (`rig/apply_s3.py`, `rig/sched_aa_s3.hpp`) sets
  each core's `call_yields_to_durable_commit_` from a flag file polled
  every 20 ms at a statement's head. It times the explicit transactions
  (OrderStatus, Delivery, StockLevel, a 15-line NewOrder) from `BEGIN` to
  their end, keyed by session. 232 per-core switches (29 arm changes, 8
  cores); 0 untyped, 0 orphan. Not landed (R1).
- [verified] H7 ("`call_yields_to_durable_commit` on repeats the spike's
  gain with no regression") holds as read. NewOrder's server p50 falls
  -8.60 % (outside ±3.47 %, 0 of 10 blocks up), and `COMMIT`'s p50
  -4.35 % (outside). No type's p50 or p99 moves the other way outside its
  spread. The driver's throughput reads -2.57 %, inside ±3.35 %, a spread
  that meets R8. Beside it: throughput up in 3 of 10 blocks, NewOrder's
  p99 up in 9 of 10 (inside), the mean run-queue wait +10.9 % (outside),
  row-lock wait time -3.7 % in sum (per wait -0.94 %, inside; the length
  a call holds its rows was not measured). "Throughput" is read as the
  total, CLA's proposal, adopted under auto gate (runner run
  1796538826662), in Q4's mark. Q4 therefore reads (a) at S4.
- [verified] H6 under today's kick in both arms: 0 lost kicks over 2,077
  timeout-ended durable resumes.
- Review (`critics-developer`), one pass over the spike during the rep:
  no correctness bug. Biases B1 to B4 are stated in results §4. B1 was
  read against the refusals: off refuses more, so it does not favour on.
  Its three cuts were rejected: the spike is not landed and none changes a
  reading.
  One pass over the documents: 5 errors fixed by the reviewer (a row-lock
  claim the per-wait figure did not support, `w3_sync_wait` +7.56 % left
  out, a false resolution sentence, a rounding, a mislabelled column) and
  two causes reduced to `[assumed]`. Its point that H7's verdict rests on
  reading "throughput" as the total was applied (above). Its two cuts
  (fold the verdict's repeats, shorten the Version row) were rejected as
  style.
- [discarded] Suite not run: no build input moved since `ec120358e`,
  whose suite read 0 failed of 6,019 (SCHED-AA-001-S4). This stage
  changes `bench/` and `instructions/` only.

### S4 - landed 2026-12-06, the close (closed narrow)

- [experiment] SCHED-AA-002-S4 on `wf-sched-aa-002` at `05c8d4ed3`
  (`v3.6.17-17-g05c8d4ed3`), documents only. **Which mechanism: none is
  read.** H1 is not resolved at S0: the loss did not repeat inside a
  spread meeting R8. M1, the drain's pump, is read as refuted at S1 (H2,
  CLA's reading under auto gate; R8 not met): `B+flushask` takes 21 % more
  syncs a second than B and loses 9.99 % of the throughput against it. M2
  and M3 stay unread, because S2 was not opened.
- [verified] H6 ("No kick is lost under arm B") holds at every stage: 0
  lost kicks over 12,395 timeout-ended durable resumes under the exact
  kick (S0, S1) and 2,077 under today's kick (S3).
- [implemented] `docs/inflight/known-gaps.md`: KG-527 and KG-526
  restated, not struck, because what each records is still open.
- [verified] H7 ("`call_yields_to_durable_commit` on repeats the spike's
  gain") as read at S3 gives Q4 (a), CLA's proposal, adopted under auto gate (runner run
  1796540567402): the setting stays, off by default, and nothing is
  removed. `docs/spec/template.md` §4 and `docs/spec/sched.md` §3
  already state the key as off by default. A measurement is not a
  contract, so neither spec gains a sentence.
- [discarded] No lever's order is written: H3 (`A+ask`) was not run
  (Q3 (a) runs it only where H2 holds), so no reading names a lever (R1).
- [discarded] R7: no overhead A/B is owed and none was run, because no
  engine code landed from this order. Close measurement: not executed,
  not owed.
- [discarded] Suite not run: no build input moved since `ec120358e`,
  whose suite read 0 failed of 6,019 (SCHED-AA-001-S4). This close
  changes `docs/inflight/` and `instructions/` only.
- [measured] Budget: S0 24.3 + S1 17.0 + S3 19.1 = 60.4 of the
  milestone's 80 minutes. S4 ran nothing measured.
- [paused] Left for the operator: whether the Q0, Q1, H2 (S1) and H7 (S3)
  readings under auto gate stand; a launcher for S2's arms; and whether
  `call_yields_to_durable_commit`'s default is turned on. That reading
  would need Q6 (a), client-side by arm.
- [error] Review (`critics-developer`), one pass over the close's
  documents. Every figure matched its results file.
  - The reviewer fixed 8 errors:
    - KG-526's title and body still said the setting was unmeasured;
    - KG-526 said H6 with the key on was unread;
    - M1 was stated as refuted without R8's qualifier, in three places;
    - "restores" was claimed against an arm A that S1 never ran;
    - four Stage log tags were wrong or missing.
  - CLA made 3 of its 6 cuts:
    - dropped KG-526's duplicated "ran none of it" sentence;
    - shortened this entry's KG list;
    - added "R8 not met" to the two index rows.
  - 3 cuts were rejected:
    - the S3 and S1 figures stay in KG-526 and KG-527, so each entry
      reads without its results file;
    - the index row keeps the length of its neighbours.
