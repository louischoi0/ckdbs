# Work order WAL-AH-001 - `max_wal_size`: a checkpoint asked for by the log accumulated, and the idle threshold read against the same size, not a segment's

Status: **OPEN 2026-12-12: S0, S1, S2 and S3 landed on `goal/1796863935153/r6` by goal run G1797033636885 (§8), opened under that run's auto gate with no operator answering; not on `dev` or `main`. S4 and the close are the operator's.** Written 2026-12-12. **Follows WAL-AG-001**
(`instructions/v3.6.0/workorder-wal-ag-001-an-idle-instance-writes-nothing.md`,
the idle test, whose threshold is a share of one
log segment) and **WAL-AD-002** (the cadence read on C02). It is a new
piece of work under `docs/rules/rule-document-ids.md` rule 3: the instance
has no size for its log and no checkpoint asked for by volume.

Written by CLA in a claude.ai session, in a clone's checkout on
`wal-ah-001-max-wal-size` from `5ca0bf174` (`origin/dev`,
`v3.7.3-3-g5ca0bf174`), documents only, on the operator's word of
2026-12-12, given in Korean and rendered here: *"Then let KDS set a max
wal size too, and let the checkpoint threshold be set as n % of this
accumulated amount. Not the segment. Keep the default at 1 GB. And the
period and the threshold must look at this wal size, not at a single
segment's size. Write this milestone."* (`raft-marks-2026-12-12.md` §1);
**amended the same day before it was pushed**: *"Keep the default at
4 GB and set 25 %. Push to dev."* (§2 there). The size's default is
4 GB and the threshold's 25 %, 1 GiB of log.
**Nothing was built, run or measured for this order, and no
`critics-developer` review was made of it.** Inside this file `S0`, `R1`,
`Q1` are `WAL-AH-001-S0`, `-R1`, `-Q1`.

**Source**: the tree at `5ca0bf174`; the perf archive's published cases
(`louischoi0/df-perf-archive` at `fc0ed8a`: `cases/DBC01-KDS-v3.7.0-AA`
r1, `cases/DBC02-KDS-v3.7.0-AA` r1, `cases/DBC01-PGS-17.12-AA` r1,
`cases/DBC02-PGS-17.12-AD` r3), each rep 1's `raw/1/collect.json`.

Tags: `[source-read]` at `5ca0bf174` with `path:line`; `[measured]` a
figure of a published case, with the case; `[computed]` a figure CLA
derived in the session from a case's raw files by a script that was not
kept - S0 re-derives the ones the order rests on; `[design]` CLA's
proposal, unbuilt; `[assumed]` unverified; `[operator]` the operator's
word.

## 0. What WAL-AH-001 is

A cadence checkpoint is asked for by the clock alone: one run each
`checkpoint_interval_ms`, the cores in turn. The only place the log's
volume is read is the idle test, which leaves a period untaken while the
asking core's log since its mark is at most `checkpoint_skip_log_percent`
of **one segment** (64 MiB). Nothing asks for a run because the log grew.

This order gives the instance a size for its log, **`max_wal_size`,
default 4 GB** `[operator]`, and a **threshold stated as a percent of
it, default 25** `[operator]` - 1 GiB: when the log accumulated since the last checkpoint
reaches that share, a run is asked for without waiting for the clock.
The idle test's threshold is restated against the same size, so that
**neither the period nor a threshold is read against a segment**
`[operator]`. The clock's period stays as the other of two conditions,
whichever comes first (Q3).

It moves when a run is asked for. It changes no record, no order of a
run's writes and no on-disk format (R1).

## 1. Survey

### 1.1 What the code holds `[source-read]`

- The cadence is a timer: `scheduler.SubmitEvery(checkpoint_interval_ns,
  ...)` submits a run on core 0 (`src/server/expeditor.cpp:2654` to
  `:2656`), and each peer core has the same interval
  (`:2459`). The gate admits one cadence run a period, the cores in turn
  (`:2451` to `:2454`; `include/kds/wal/checkpointer.hpp`,
  `CheckpointGate::SetRotation`, `Turn`), and refuses a cadence entry
  inside half a period of the last one admitted (`kSpacingDivisor`).
- `kds.conf.sample:241` to `:244`: "one checkpoint starts each interval
  at any `cores`, the cores taking turns, so a core's own checkpoint
  comes every `cores` intervals and crash recovery replays up to about
  that much log."
- The idle test: `SetIdleSkip(percent, segment_bytes, period_ns)` sets
  `idle_skip_bytes_ = segment_bytes / 100 * percent`
  (`include/kds/wal/checkpointer.hpp:450` to `:456`); the server passes
  `wal_->segment_size()` (`src/server/expeditor.cpp:2380`). `Idle` reads
  the asking core's own mark (`:522` to `:534`), and a moved log is left
  without a run for at most `kIdleSkipMaxPeriods` = 4 periods (`:461`).
- A core's mark is the append point when its run published
  (`src/wal/checkpointer.cpp:946` to `:949`, `CheckpointGate::Mark`);
  `LogSinceOldestMark` is the append point less the oldest mark among
  the cores (`include/kds/wal/checkpointer.hpp:485` to `:492`), and
  `newest_mark_` the newest.
- The setting: `checkpoint_skip_log_percent`, 0 to 100, default 20
  (`include/kds/server/expeditor.hpp:244` to `:253`,
  `src/server/expeditor.cpp:674` to `:684`); stated in
  `kds.conf.sample:272` to `:278` as "20, the default, is 12.8 MiB".
- Segments wholly below the durable redo start are recycled
  (`docs/spec/wal.md` §11 item 4); the redo start is the fold of every
  core's contribution. `wal_pool_bodies`' text sizes the pool by "the
  segments one checkpoint period writes" (`kds.conf.sample:348` to
  `:359`).
- **No setting, constant or counter named for a size of the log was
  found** (`max_wal`, a ceiling or a cap; `grep` over `include/kds/wal/`
  and `kds.conf.sample`) `[assumed]` - S0 confirms. Every setting in the
  file is read by `GetUint`; none carries a unit suffix
  (`src/server/expeditor.cpp:270` to `:408`).
- A paced run's lines are spans of
  `checkpoint_interval_ms x checkpoint_spread_percent / 100`, the steps
  over its first nine tenths (`src/wal/checkpointer.cpp`, `StepsSpan`,
  `e49dd66b2`).

### 1.2 What the archive's cases read

600 s windows, rep 1, `checkpoint_interval_ms = 15000`, `cores = 8`.

| | KDS C01 | KDS C02 | PostgreSQL C01 (`AA`) | PostgreSQL C02 (`AD`) |
|---|---|---|---|---|
| log written in the window `[measured]` | 12.1 GiB | 11.6 GiB | 37.7 GiB | 11.9 GiB |
| checkpoints in the window | 40 (the period) `[computed]` | 40 `[computed]` | 72, all by volume `[measured]` | 24, all by volume `[measured]` |
| log a checkpoint `[computed]` | 303 MiB | 297 MiB | 523 MiB | 496 MiB |
| log a second `[computed]` | 20.2 MiB | 19.8 MiB | 62.8 MiB | 19.8 MiB |

- PostgreSQL's two configurations run `max_wal_size = 1GB` at the
  default `checkpoint_timeout` and took no timed checkpoint
  (`num_timed` 0) `[measured]`.
- At `cores = 8` a core's own run comes every 120 s, so the oldest mark
  is up to eight periods back: about 2.4 GiB of log at C01's rate
  `[computed]`, from `kds.conf.sample:241`'s statement, not read from a
  case. **What the log directory actually holds in a window is unread**;
  S0 reads it.
- A period at these two cells writes about 300 MiB: 7 % of 4 GiB, and
  29 % of the default threshold's 1 GiB.

### 1.3 What the readings say `[design]`

- **"The amount accumulated" has two readings in this engine and they
  differ by `cores`.** Since the newest mark (the instance's last run,
  as PostgreSQL counts from its last checkpoint) a period holds about
  300 MiB at C01. Since the oldest mark (what recovery replays and the
  recycler keeps) it is up to eight times that. Q2 is which the
  threshold reads.
- **Read from the oldest mark, the default threshold's 1 GiB is already
  exceeded at C01 and C02 at the present period** (about 2.4 GiB), and
  the default shortens the period at those cells. Read from the newest
  mark, the default asks for nothing there that the clock did not (a
  period's 300 MiB against 1 GiB); a percent of 7 or under would.
- **A shorter period is a cost at C01**: a page owes an image after
  every checkpoint copy, and run 2 of the C01 goal read 11.4 KB of log a
  commit at 15 s against 6.77 KB with no cadence run in the window
  (`docs/goal-runs/G1796875733972.md`, H3). The operator's bar of
  2026-12-10 stands: C01 is to gain without C02 losing.
- **The idle threshold moves sixty-four-fold if its percent is kept.**
  20 % of 64 MiB is 12.8 MiB; 20 % of 4 GiB is 819.2 MiB, under which
  every period at C01 and C02 (300 MiB) would read as idle and be taken
  only by the four-period bound. One percent of 4 GiB is 41 MiB: no
  integer percent of the size states the 12.8 MiB WAL-AG-001 measured
  (Q5).
- **A run asked for by volume has no line.** The spread is a share of
  the clock's period; a run asked for sooner than a period after the
  last would be paced over a span longer than the gap to the next (Q6).

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | With the threshold read from the log accumulated, the log between two runs is bounded by the threshold's bytes plus what one check interval appends, at any rate of writing | a window at a rate above the threshold's a period shows a gap between runs' begin records above that bound |
| H2 | At the default size and percent, the archive's C01 and C02 are not harmed: no run is asked for there that the clock did not ask for, or the ones asked for cost nothing read | NOPM's median at either cell falls below the base's by more than the base's rep spread, or any type's p99 rises by more than its rep spread |
| H3 | The idle test restated against `max_wal_size` keeps WAL-AG-001's result: an idle instance writes and syncs nothing, and a trickle gets a run within four periods | an idle cell shows a cadence run, or a trickle cell shows none within four periods |
| H4 | The check costs nothing a commit pays: it reads the append point and one mark where they are already read | server CPU a transaction, or the commit's wait, rises at C02 beyond the rep spread; or the check is found to take a latch |

None is `[quiet-wrong]`: a run asked for sooner or later changes no
answer. **What is `[quiet-wrong]`-adjacent is R3**: a threshold that
could leave the log unbounded while the instance writes.

## 3. Rules

- **R1** No record, no anchor field and no on-disk format changes;
  `kSuperBlockVersion` does not move. The order of a run's writes, syncs
  and records is untouched. `max_wal_size` is a server setting, read at
  start, changeable at any restart.
- **R2** One quantity, one name: the log's size is `max_wal_size`
  (the operator's term; its unit is Q1) and nothing else names it. No
  threshold or text states a share of a segment after this order; the
  segment's size stays what a file is, not what a threshold is read
  against.
- **R3** The clock's bound is kept: with the volume condition on, a
  moved log still gets a run within `kIdleSkipMaxPeriods` periods, and
  `checkpoint_interval_ms = 0` still means no cadence run at all, by
  volume or by clock, as documented.
- **R4** `max_wal_size` is a target the threshold is computed from, not
  a refusal: no append, commit or roll is ever refused or parked because
  the log is above it. What holds the log above it - a backup's pin, the
  archive's floor, a long transaction's undo, the rotation - is reported,
  not enforced (Q7).
- **R5** `cores = 1` pays nothing new: one stream, one mark, the check
  where the cadence already runs.
- **R6** Every text that states "a log segment" as a threshold's base is
  changed in the stage that changes the code (§1.1's list), and the
  cells that hold 12.8 MiB are rewritten to hold the new bytes, not
  deleted.
- **R7** The archive is read before anything is measured (the rule of
  2026-12-08): the base at C01 and C02 is the published case, and a
  figure names its case and the archive's commit.
- **R8** No constant without a measured or explicitly provisional value:
  the defaults of 4 GB and 25 % are the operator's and are read at S3;
  the idle percent of Q5 and the check's interval of Q8 are provisional
  until S1's cells and S3 read them.

## 4. Items (WAL-AH-001-Q), CLA's proposals

Unmarked but Q4. The size's default (4 GB) and the threshold's (25 %)
are the operator's.

| | item | options | CLA's proposal |
|---|---|---|---|
| Q0 | Whether the order is opened | (a) open; (b) leave written | the operator's |
| Q1 | The setting's name and unit | (a) `max_wal_size_mb`, an integer of MiB, default 4096; (b) `max_wal_size` with a unit suffix (`4GB`), which needs a size parser no setting has | (a): every setting is an integer today; (b) adds a parser for one key |
| Q2 | What "accumulated" is measured from | (a) the newest mark: the log since the instance's last published run; (b) the oldest mark: the log recovery replays and the recycler keeps | (a): it is what one more run can reduce, and PostgreSQL's count; (b) at `cores = 8` asks for runs eight times as often for the same number, and is reported beside it (Q7) |
| Q3 | How the volume condition and the clock combine | (a) whichever comes first, the clock kept; (b) volume alone, `checkpoint_interval_ms` becoming only R3's bound | (a): the loss-window meaning of the interval is documented and backups state their resolution by it |
| Q4 | The threshold's setting and default | a new setting, 1 to 100, **default 25** `[operator]` - **marked 2026-12-12**: 1 GiB at the default size. Its name is CLA's: `checkpoint_wal_percent` | the default is the operator's. Under Q2 (a) it asks for nothing at the archive's cells that the clock did not (§1.3), so S3 also reads a percent that does (7 or under) |
| Q5 | The idle test's percent after it is restated | `checkpoint_skip_log_percent` keeps its name and is read against `max_wal_size`: (a) default 1 (41 MiB, the least an integer percent states; 12.8 was measured); (b) default 20 kept (819.2 MiB), under which C01's and C02's periods read as idle; (c) the setting read as a percent of the checkpoint threshold's bytes, default 1 (10.2 MiB) | (c): it keeps what WAL-AG-001 measured within 2.6 MiB and stays a share of the size through the threshold; (a) triples the measured bytes on no reading; (b) changes what a loaded instance does |
| Q6 | The line of a run asked for by volume | (a) the further of the clock's share and the log's share of the threshold, as PostgreSQL paces; (b) the clock's spread unchanged, and a volume ask that finds a run in flight waits for it; (c) the spread scaled to the gap since the last run | (b) for S1 and S2, (a) as S4, exploratory: (a) moves the pacing WAL-AF-004 and run 5 just measured |
| Q7 | Whether the log held is reported | (a) two figures on the run line and in `SHOW META`: the log since the newest mark and since the oldest, beside `max_wal_size`; (b) none | (a): Q2's two readings cannot be told apart in a window without them |
| Q8 | Where the amount is read | (a) at a tick of its own, a fraction of the period; (b) on the log writer's pass after a sync publishes, which kicks the core in turn; (c) at a segment's roll | (a) or (b) after S0 reads what each costs; not (c): the operator's word is that it is not the segment |
| Q9 | Whether `wal_pool_bodies`' default and text follow | (a) text only, restated against the threshold's bytes; (b) the default derived from `max_wal_size` | (a): the pool's bound is WAL-AB's, measured there |
| Q10 | The method and the budget of S3 | the archive's harness at C01 and C02 runs three reps of a 600 s window, over the 25 minutes a stage is given | the operator names the method and lifts the budget, or names fewer reps |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census, no build: every place a threshold or text is read against a segment (§1.1) confirmed; the log directory's size over a window at C01 and C02 from the archive's raw files if they say, else stated as unread; §1.2's table re-derived by a kept script; what Q8's two sites cost, read from source | `wal-ah-001-s0-census.md` |
| S1 | The setting and the restated idle test: `max_wal_size` (Q1), `checkpoint_skip_log_percent` read against it (Q5), the texts and cells (R6), the two reported figures (Q7). No run is asked for by volume yet | code, cells, `docs/spec/wal.md` §11, `kds.conf.sample`, `manual/server/` |
| S2 | The volume condition: `checkpoint_wal_percent` (Q4), the check (Q8), the gate's entry for a run asked for by volume beside the rotation and the spacing (Q2, Q3), its line (Q6 (b)); cells for H1 and H3 | code, cells, the same texts |
| S3 | C01 and C02 read under Q10 at the default and at a percent that asks for runs there; H2, H4 | `bench/<version>/results-wal-ah-001-s3-<describe>.md` |
| S4 | Exploratory: the line of Q6 (a), built only if S3 shows a run asked for by volume not holding its line; else closed unbuilt. The close | `bench/<version>/results-wal-ah-001-s4-<describe>.md` or the close's record |

Five stages: one `z` tag at the close.

## 6. The design `[design]`

**The threshold.** `threshold_bytes = max_wal_size x
checkpoint_wal_percent / 100`, computed once at start and handed to the
gate beside the idle bytes: 1 GiB at the defaults. The idle bytes are
a percent of the size or of the threshold as Q5 settles; `SetIdleSkip`
takes that base in place of the segment's.

**The ask.** Where Q8 settles, the append point is compared with the
mark Q2 names. Above the threshold, the core in turn is asked for a run
as a cadence tick asks it: through `SubmitRun` and the gate, so one run
is in flight at a time and the rotation holds. The spacing rule
(`kSpacingDivisor`, half a period since the last admitted entry) would
refuse exactly the entry this order adds; a volume ask is admitted past
it, and is refused only while a run is in flight. An ask that finds a
run in flight is not queued: the next check asks again.

**The clock.** Under Q3 (a) the timer is unchanged. A tick that comes
shortly after a volume-asked run meets the idle test, which reads the
core's own mark and so skips when little was written since.

**The line.** Under Q6 (b) a run asked for by volume is paced as any
cadence run. At a rate that reaches the threshold in less than the
spread, the next ask finds the run in flight and waits for it: runs
follow one another back to back, and the log between them is the
threshold plus what a run's length appends. H1's bound is stated with
that term, and S3 reads whether it is reached.

**What `max_wal_size` does not bound.** With Q2 (a) the log on disk at
`cores = 8` can be several thresholds: the redo start is the fold over
every core's mark. Q7's second figure is that amount. Bounding it is
either Q2 (b) or a run that advances every core's contribution, which
is not this order's.

## 7. What WAL-AH-001 does not do

- It does not refuse or park a write because the log is large (R4).
- It does not change `checkpoint_interval_ms`'s default, the rotation,
  `checkpoint_spread_percent`, the steps' share, `checkpoint_backlog`,
  `checkpoint_backlog_pages` or `checkpoint_publish`.
- It does not change the segment's size, the body pool's bound, or what
  the recycler removes.
- It does not make one run advance every core's mark.
- It does not open the log direct (WAL-AA-001) or explain why
  PostgreSQL's log sync is shorter beside more page writes on the same
  device; that is unread.
- It does not read C03 or C04.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-12

Documents only, from `5ca0bf174`. Nothing built, run or measured; the
suite not executed; no review. §1.2's `[computed]` figures were derived
in the writing session from the archive's `collect.json` files by a
script that was not kept, and S0 re-derives them. Amended before the
push on the operator's second word of the day: the default size 4 GB
and the percent 25, Q4 marked, §1.3 and Q5 restated for them.
PostgreSQL's behaviour named in Q2 and Q6 is CLA's statement of its documented design, not
read from its source in the session.

### Opened, and S0 to S3 landed, 2026-12-12 (goal run G1797033636885)

On `goal-1796863935153-r6`, branch `goal/1796863935153/r6`, cut from `dev`
at `f76f3c381`. **No operator answered during the run**: the order was
opened on the goal run's instruction, Q0 (a) adopted under its auto gate,
not marked. Nothing of this branch is on `dev` or `main`; the operator
merges it.

**Adopted under the auto gate, CLA's proposals, not the operator's marks**:
Q0 (a); Q1 (a) `max_wal_size_mb`, an integer of MiB; Q2 (a) the newest
mark; Q3 (a) whichever comes first; Q5 (c) the idle percent read against
the threshold's bytes, default 1 (10.24 MiB); Q6 (b) the clock's spread;
Q7 (a); Q8 (a) a tick of its own, a sixteenth of the period - the divisor
is provisional (R8), no cell read another; Q9 (a) text only; Q10 one rep
of 60 s + 180 s a cell, the goal runs' method, in place of the archive's
three reps of 600 s. The size's default and the percent's are the
operator's (Q4).

**S0** (`wal-ah-001-s0-census.md`; script
`bench/v3.7.3/archive/wal-ah-001-s0/derive.py`; the archive at `1edfe08`).
§1.1 stands with three places added (`docs/spec/client-manual.md`,
`CLAUDE.md`'s WAL row, the simulator's `SetIdleSkip` caller) and no test
cell holding 12.8 MiB. §1.2's "GiB" row is MiB / 1000 (C01 11.83 GiB);
KDS C01 took 39 runs, 311 MiB a run; KDS C02 291 MiB a run and
19.4 MiB a second. The log above the fold's redo start reads 2.11 to
3.02 GiB at C01 and 1.93 to 2.84 GiB at C02, computed from the engine
log's anchor lines; the log directory itself is unread. Q8: (a) reads two
relaxed words on the asking core's thread; (b) is a message from the
writer thread under its kick's mutex.

**S1, S2** (`880f82131`, `fe8b7a228`). `max_wal_size_mb` (4096),
`checkpoint_wal_percent` (25), the threshold
`Expeditor::Config::CheckpointWalBytes` (1 GiB to the byte);
`CheckpointGate::SetIdleSkip` takes that base, `checkpoint_skip_log_percent`
1 by default; `CheckpointGate::SetVolumeAsk`, `VolumeDue`,
`LogSinceNewestMark`; `Checkpointer::SubmitRunIfLogDue` on a tick of
`CheckpointVolumeCheckNs` on every core; the gate admits a volume ask past
the spacing and past the idle test, by the rotation, and reads the
threshold again under its hold. The run line and report carry `by_volume`,
`log_since_newest_mark`, `log_since_oldest_mark`; `SHOW META`
`checkpoint_log_since_newest_mark`, `checkpoint_wal_bytes`,
`checkpoints_by_volume`. R6's texts: `docs/spec/wal.md` §11,
`kds.conf.sample`, `manual/server/server.md`, `docs/spec/client-manual.md`,
`docs/spec/sys-views.md`, `docs/spec/backup.md`, KG-538, `CLAUDE.md`.
Review (`critics-developer`, on `880f82131`): no correctness defect; its
cuts and text findings applied in `fe8b7a228`. Suite at `fe8b7a228`
(Debug, `ctest -j4 -LE bs-nightly`): 6,225 passed, 2 skipped, 0 failed of
6,227.

**Where the build differs from §6, or leaves a rule short** (KG-540):

- **§6 "The clock" does not hold at `cores` above 1.** It says a tick
  shortly after a volume-asked run meets the idle test. The idle test reads
  the asking core's own mark, which at eight cores is eight runs old, so
  the tick is not idle; what refuses it is the half-period spacing, and
  only inside half a period. S3 shows the other case: a clock's run entered
  0.01 s after a volume run ended, with 0.2 MiB of log since the newest
  mark.
- **Under Q6 (b) no threshold brings two runs closer than a run's length.**
  A run is paced over the clock's spread whatever asked for it, and an ask
  that finds it in flight waits; at a 90 % spread a run is about 12.2 s of
  a 15 s period, so a volume ask can only move the next start into the
  2.8 s before the clock's tick. This is what Q6 (a) is for.
- **R5**: `cores = 1` gets the tick too - two relaxed loads every sixteenth
  of the period, on the reactor where the cadence runs. It is new work at
  one core, small, and not nothing.
- **R2 at the simulator**: `sim/mc_instance.cpp` keeps its own base for the
  idle test, its device's 512 KiB segment, and says so; it states no
  `max_wal_size_mb` and asks for no run by volume.
- **A synchronous run sets no mark**, so a volume run can follow a `SYNC`
  at once; its report carries the two log figures.
- **No cell pins** the data floor raised on a volume entry, or
  `SetVolumeAsk` left unset at `checkpoint_interval_ms = 0` (the server's
  start has no unit seam; R3 is pinned at the tick, which is 0).

**S3** (`bench/v3.7.3/results-wal-ah-001-s3-v3.7.3-6-gfe8b7a228.md`;
`DEV-ASIS` with a 90 s idle, 60 s + 180 s, one rep a cell, the method
adopted under the auto gate; the stage's 25 minutes passed on the goal
run's limit, C02's second pair and the server's idle cell cut).

- **H2 at the defaults**: no run was asked for by volume at C01 or C02
  (0 of 33 runs; the log since the newest mark at most 193 MiB against
  1 GiB). NOPM is not separable by this method: C01 49,070 (A) against
  38,326 (B); C01 pair 2 (B then A) 49,687 against **44,784** (-9.9 %; probes 15,355 and 27,321 syncs in 2 s, within-cell ratios 0.822 and 0.705); C02 80,731 (A) against 70,896 (B), while the same
  binary read 38,326 to 53,811 at C01 and 70,896 to 99,934 at C02 across
  its cells. The within-cell ratios are split between the arms and CPU a
  transaction does not separate them. The patch is below the base in three pairs
  of three; no gain is claimed and no-loss is not shown: **H2 is open**.
- **H2 re-read under the archive's method** (goal run G1797039999921,
  `bench/v3.7.3/results-wal-ah-001-h2-v3.7.3-9-g2cf269a3c.md`;
  `DEV-ASIS`, 120 s + 600 s, three reps an arm, no idle, arms crossed,
  2026-12-12): **not refuted at either cell.** C01 NOPM median 36,148
  (A) against 39,780 (B), A's rep spread 12,298; C02 63,057 against
  65,492, spread 4,942; no type's p99 median above A's by more than A's
  rep spread, every C02 p99 at or below A's; 0 of 600 runs by volume.
  C01's spread is the device's (probe 25,637 falling to 2,915 syncs in
  2 s by the third cell), so no gain is claimed. **Runs over 15 s are
  not the patch's**: C01 A 3 of 117, B 1 of 120, a build with the tick
  off 2 of 118, none at C02; this replaces the signal against the patch
  recorded below. The order's close stays the operator's.
- **At a threshold that asks** (`max_wal_size_mb = 1024`,
  `checkpoint_wal_percent = 1`, 10.24 MiB): 12 of 13 runs at C01 and 14
  of 14 at C02 by volume, the cores in turn; starts 13.13 s apart for
  15.00; 53,811 NOPM at C01 and 99,934 at C02 (A 49,070 and 80,731), one
  cell each, not claimed.
- **H1** holds as §6 states it, and its run-length term is the whole of
  it: 79 to 515 MiB between two runs' begin records under a 10.24 MiB
  threshold.
- **H3** not read on the server; the unit cells and the simulator's crash
  cell stand for it.
- **H4**: no latch `[source-read]`; CPU a transaction within 2 % at the
  defaults, +6 % at C02 under the asking threshold beside 24 % more
  throughput and 9 deadlock aborts.
- **Runs over 15 s, boundary runs counted**: at C01 four in the
  patched binary's three cells (24.1 s under the asking threshold; 16.2 s
  and two of up to 15.3 s at the defaults) with four lost ticks, none in
  the base's two cells, none at C02; a signal against the patch,
  unattributed (the base's class:
  18.4 s runs in goal run 5's cells).
- **S4's condition**: a run asked for by volume held its line (wall
  12.2 to 12.4 s at the median, as the clock's) - and that line is why
  the threshold moves so little. Q6 (a) is the open design question, not
  a defect of the line.

**S4 and the close are not this run's.** S4's condition - a run asked for
by volume not holding its line - is read in the results file; Q6 (a) was
not built. No tag is made and no version moves: the close, its `z` tag
and every mark above are the operator's.
