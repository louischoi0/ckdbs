# Work order WAL-AF-004 - a run's steps held to four fifths of the spread, not half: the snapshot's pages at a lower rate beside the log

Status: **WRITTEN 2026-12-11, not opened.** **Follows WAL-AF-001**
(`instructions/v3.6.0/workorder-wal-af-001-data-file-sync-beside-the-log.md`),
whose S3 gave a run's steps the first half of the spread and its publish
the rest (WAL-AF-001-Q5 (b)) when the publish wrote every dirty page, and
whose S4 then cut the publish to what its anchor needs without moving the
half: the steps, which write most of a run's pages, were left with half
of its time.

Written by CLA in a claude.ai session, in a clone's checkout on
`wal-af-004-steps-share-of-the-spread` from `caaa47202` (`origin/dev`,
`v3.7.0-15-gcaaa47202`), documents only, on the operator's word of
2026-12-11, given in Korean and rendered here: *"Write a milestone for the
plan that puts the write section's share at 80 of the spread, then push"*
(`raft-marks-2026-12-11.md` §1). **Nothing was built, run or measured for
this order, and no `critics-developer` review was made of it.** Inside
this file `S0`, `R1`, `Q1` are `WAL-AF-004-S0`, `-R1`, `-Q1`.

**Source**: the perf archive's published cases
(`louischoi0/df-perf-archive` at `2f1d00d`: `cases/DBC01-KDS-v3.7.0-AA`
r1, reps 1 and 2 of 3, a provisional publication;
`cases/DBC02-KDS-v3.7.0-AA` r1, reps 1 to 3;
`cases/DBC01-PGS-17.12-AA` and `-AB`), read in the session from each
rep's `case.json`, `raw/<n>/collect.json` and `raw/<n>/engine.log`; and
the tree at `caaa47202`.

Tags: `[source-read]` at `caaa47202` with `path:line`; `[measured]` a
figure of a published case, with the case; `[computed]` a figure CLA
derived in the session from a case's raw files by a script that was not
kept - each says from what, and S0 re-derives the ones the order rests
on; `[design]` CLA's proposal, unbuilt; `[assumed]` unverified;
`[operator]` the operator's word.

## 0. What WAL-AF-004 is

A cadence run writes its pages in two parts: the steps write the snapshot
taken at its start, then the publish writes what its anchor still needs,
syncs the data file and writes the anchor. The steps are paced over the
first half of `checkpoint_interval_ms x checkpoint_spread_percent / 100`
and the publish's batches over the rest. At C01 the snapshot is the
stock table almost whole, the half is too short for it, and commits made
during a run are booked at about a quarter of the rate outside one (§1).

This order moves the steps' share of the spread from one half to four
fifths `[operator]` and reads what that does at C01 and at C02. It
changes one constant's value, or adds one setting (Q1), and the texts
that state the half. It changes no order of writes, syncs or records
(R1). **C02 is not to be harmed** `[operator]` (the session's word before
this order: C01 is to gain without C02 losing).

## 1. Survey

### 1.1 What the code holds `[source-read]`

- The steps' line: after each step of `pages_per_step` pages the task
  parks until `paced_from + PacedShare(spread_ns / 2, done, total)`
  (`src/wal/checkpointer.cpp:743` to `:747`); `PacedShare` is
  `span x done / total` (`:208`).
- The publish's line: from its collection to `paced_from + spread_ns`
  (`:849` to `:851`), a park between batches (`:862` to `:865`); with no
  park when the steps ran past the spread's end.
- A step whose page needs the log further parks on the log and runs
  again (`:720` to `:736`); the line is of progress, so a late step is
  followed by shorter parks or none (`:660` to `:666`).
- `spread_ns` is `CheckpointerConfig`'s
  (`include/kds/wal/checkpointer.hpp:647` to `:655`); the server sets it
  from `checkpoint_spread_percent`, 0 to 90, default 50
  (`src/server/expeditor.cpp:651` to `:661`).
- The half is stated in `docs/spec/wal.md:163` (§8 item 2),
  `kds.conf.sample:251` to `:258`, `manual/server/server.md:186`,
  `manual/server/backup-restore.md:298`, and held by
  `tests/checkpoint_task_test.cpp:246` and `:310`.
- A publish under `checkpoint_publish = needed` writes an entry with no
  recLSN or one below the run's begin record and leaves the rest to the
  next run, counted as `publish_left` (`src/wal/checkpointer.cpp:836` to
  `:840`). **A run's report carries no count of the pages its publish
  wrote** `[assumed]`: none was found among the `[checkpoint] run:` line's
  fields; S0 confirms.

### 1.2 What the archive's cases read

The measured configuration is `checkpoint_interval_ms = 15000`,
`checkpoint_spread_percent = 90`, `checkpoint_backlog = datasync`,
`checkpoint_backlog_pages = 128`, `checkpoint_publish = needed`,
`cores = 8`, `buffer_pool_frames = 131072`
(`configs/KDS-v3.7.0-AA.json`) `[measured]`. The spread is 13,500 ms, its
half 6,750 ms.

Per rep, the runs that began and ended inside the measured window
`[computed]` (from `engine.log`'s `[checkpoint] run:` lines and
`case.json`'s `commit_wait.commits`):

| | C01 rep 1 | C01 rep 2 | C02 reps 1 to 3 |
|---|---|---|---|
| NOPM `[measured]` | 46,168 | 43,071 | 76,758 to 79,933 |
| the window inside a run | 55 % | 53 % | 44 to 46 % |
| commits a second inside a run | 675 | 674 | 1,706 to 1,768 |
| commits a second outside a run | 2,840 | 2,521 | 3,664 to 3,918 |
| a commit's `w3 + w4` inside a run, ms | 23.1 | 21.1 | 7.9 to 8.5 |
| snapshot pages a run | 49,139 | 45,223 | 28,407 to 29,139 |
| a run's time parked on the log | 59 % | 54 % | 17 to 23 % |
| a run's time parked for pace | 23 % | 25 % | 71 to 76 % |
| log syncs beside a data sync, ms each | 14.0 | 13.4 | 5.0 to 5.2 |
| `publish_left` a run | 14,958 | 14,483 | 11,485 to 11,631 |

- `oc_stock` holds 47,627 pages at C01 and 4,762 at C02; `oc_customer`
  30,007 and 3,000 (`collect.json`, `engine_end.relation_stats`)
  `[measured]`. A C01 run's snapshot is about the size of the stock
  table.
- On the line, 47,181 pages (the two reps' mean) over 6,750 ms is 6,990
  pages a second; a C02 run's 28,900 is 4,280 `[computed]`.
- At C01 the device's write requests waited 24 to 25 ms with 71 to 73 in
  flight; at C02 7 to 11 ms with 12 to 20 (`case.json`, `os.device`)
  `[measured]`.
- PostgreSQL 17.12 on the same host read 79,159, 82,015 and 69,683 NOPM
  at C01 with defaults (`DBC01-PGS-17.12-AA`) `[measured]`; its server
  ran on 4 P cores against 8 and its driver on P cores, so the two are
  not one method.

### 1.3 What the readings say `[design]`

- **The steps do not hold their line at C01.** A run that holds it parks
  for pace most of its length, as at C02; at C01 it parks for pace a
  quarter of its length and on the log more than half. The page writes
  lengthen the log's sync and the longer sync holds the next step.
- **The half was set for a publish that wrote as much as the steps.**
  WAL-AF-001-Q5 (b)'s reason was "about as many as the snapshot once the
  run is long"; S4 of the same order left the publish at about 17 % of a
  run's pages at its spike's cell (that order's Stage log, S4). Half the
  time is held for a part that writes a sixth of the pages at that cell;
  what it writes at C01 and C02 is not counted (§1.1).
- **Four fifths lowers the line's rate by 37.5 %**: 10,800 ms in place
  of 6,750 at a spread of 90. C01's line falls from 6,990 to 4,369 pages
  a second, C02's from 4,280 to 2,675 `[computed]`. C01's new line is
  about C02's present one, at which C02's commits inside a run are booked
  at about half the rate outside: the change is expected to narrow C01's
  loss inside a run, not to remove it.
- **What it takes from the publish**: its batches get 2,700 ms at a
  spread of 90 (1,500 at the default 50) where they had 6,750 (3,750).
  If the publish writes more than a fifth of a run's pages, its rate
  rises above the steps' and the burst this order removes from the steps
  returns at the publish (H3).

## 2. The hypotheses `[design]`

| | hypothesis | refuted when |
|---|---|---|
| H1 | At C01 the steps over four fifths of the spread raise NOPM: commits inside a run are booked at a higher rate because the snapshot's pages reach the device at a lower one | C01's NOPM, median of the arm's reps, is not above the base's median by more than the base's own rep spread; or commits a second inside a run do not rise |
| H2 | C02 loses nothing | C02's NOPM median falls below the base's by more than the base's rep spread, or any transaction type's p99 rises by more than its rep spread |
| H3 | The publish's batches fit a fifth of the spread: its pages are at most a fifth of a run's at C01 and C02 | the publish writes more than a fifth of a run's pages at either cell, or log syncs beside a data sync lengthen during the publish against the base |
| H4 | A run still ends inside its period: no cadence tick is lost to a run that outlasted it | the count of runs in the window falls against the base at either cell |

None is `[quiet-wrong]`: the order moves when a write is asked for, never
whether or in what order (R1).

## 3. Rules

- **R1** The order of a run is unchanged: the durable begin record, the
  steps, the publish's pages, the maps, the parked data sync, the anchor
  and its sync. Only the two lines' spans move. No record, no anchor
  field and no on-disk format changes; `kSuperBlockVersion` does not
  move.
- **R2** The line stays one of progress against the clock: a step or a
  log park that ran long is followed by shorter parks or none, and a run
  whose steps ran past the spread publishes with no park, as now.
- **R3** A synchronous run - mount's, shutdown's, a test's - reads no
  spread, as now.
- **R4** `checkpoint_spread_percent` keeps its name, range and default;
  no second name is given to what it expresses. What is new is the
  steps' share of it.
- **R5** Every text that states the half is changed in the stage that
  changes the code (§1.1's list), and the two cells that hold the half
  are rewritten to hold the new share, not deleted.
- **R6** The archive is read before anything is measured: the base at
  C01 and C02 is the published case where Q3 allows it, and a figure
  names its case and the archive's commit.

## 4. Items (WAL-AF-004-Q), CLA's proposals

| | item | options | CLA proposes |
|---|---|---|---|
| Q0 | Whether the order is opened | (a) open; (b) leave written | the operator's |
| Q1 | The share's surface | (a) a constant, four fifths; (b) a setting, `checkpoint_steps_share_percent`, default 80 | (a): the operator named one value; a setting is a second knob on one line with nothing read to say it needs turning, and an A/B is two commits either way |
| Q2 | The value | (a) 80; (b) what S0 reads the publish's share to be, rounded down to a tenth, capped at 80 | (a), the operator's word; S0's reading is reported beside it and (b) is taken only if H3 is refuted at S0 |
| Q3 | The base arm at S2 and S3 | (a) the archive's published cases, the new arm alone measured, on a build of `v3.7.0` with this change only; (b) both arms run interleaved on the day | (a), by the rule of 2026-12-08; a difference inside the base's rep spread is then read as none, and (b) is asked for only if H1's reading lands there |
| Q4 | The method and the budget | the archive's harness at C01 and C02 runs three reps of a 600 s window, which is over the 25 minutes a stage is given | the operator names the method and lifts the budget, or names fewer reps |
| Q5 | Whether the run's report gains the publish's page count | (a) one field, `publish_pages`; (b) none | (a) if S0 confirms it is absent: H3 cannot be read without it |

## 5. Stages

| | stage | lands |
|---|---|---|
| S0 | The census, no build: the publish's pages a run at C01 and C02 from the archive's raw files if they say, else stated as unread; §1.2's table re-derived by a kept script; every place the half is stated or held (§1.1) confirmed | `wal-af-004-s0-census.md` |
| S1 | The build: the steps' span four fifths of the spread and the publish's the rest (Q1, Q2); the texts and the two cells (R5); the report's field (Q5) | code, cells, `docs/spec/wal.md` §8 item 2, `kds.conf.sample`, `manual/server/` |
| S2 | C01 read under Q3 and Q4: NOPM, each type's p50 and p99, the waits through ASH, §1.2's rows for the arm | `bench/<version>/results-wal-af-004-s2-<describe>.md` |
| S3 | C02 read the same way; the close | `bench/<version>/results-wal-af-004-s3-<describe>.md` |

Four stages: one `z` tag at the close.

## 6. The design `[design]`

One named constant beside `PacedShare`, the steps' share as a fraction
with its derivation in the comment (the publish's measured share of a
run's pages, S0), used at the steps' deadline in place of
`spread_ns / 2`. The publish's deadline is unchanged: it already runs
from its collection to the spread's end, so it takes what the steps
leave. Under Q1 (b) the fraction is a `CheckpointerConfig` member the
server sets, refused outside 50 to 90.

At a spread of 90 and a period of 15,000 ms the steps' line ends at
10,800 ms and the spread at 13,500 ms, 1,500 ms inside the period. A
cadence entry is refused inside half a period of the last one admitted
and a tick during a run submits nothing (WAL-AF-001 §1): the admission's
time does not move, and H4 reads whether a run now outlasts its period.

The anchor is published no later than before when the run holds its
lines, since the spread's end is where it was. A restore to a time
states its resolution as a period plus the time a run takes to write its
pages (`manual/server/backup-restore.md:298`); that sentence's "half"
becomes the new share.

## 7. What WAL-AF-004 does not do

- It does not change `checkpoint_interval_ms`, `checkpoint_backlog`,
  `checkpoint_backlog_pages` or `checkpoint_publish`, or any default of
  theirs.
- It does not change what a step does when its page needs the log
  further: the park on the log stays (a step that defers such a page to
  the run's end is another order's).
- It does not open the log direct or write-through (WAL-AA-001), or the
  data file direct (IO-AB-001).
- It does not explain why PostgreSQL's log sync is 0.7 to 0.9 ms beside
  three times the page writes on the same device; that is unread.
- It does not read C03 or C04.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-11

Documents only, from `caaa47202`. Nothing built, run or measured; the
suite not executed; no review. §1.2's `[computed]` figures were derived
in the writing session by a script that was not kept, and S0 re-derives
them.
