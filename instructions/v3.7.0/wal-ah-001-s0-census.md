# WAL-AH-001-S0 - the census: what is read against a segment, what the archive's windows hold, and what Q8's two sites cost

Stage S0 of `workorder-wal-ah-001-max-wal-size.md`, on
`goal-1796863935153-r6` at `f76f3c381` (`v3.7.3-4-gf76f3c381`). Read-only:
nothing was built, run or measured; one script was kept. Tags:
`[source-read]` at `f76f3c381` with `path:line`; `[measured]` a published
case's figure; `[computed]` by `bench/v3.7.3/archive/wal-ah-001-s0/derive.py`
from the perf archive at `1edfe08`; `[design]` CLA's; `[assumed]` unverified.

## 0. The answers

- **§1.1 stands line for line, with three corrections** (§1, §2): its list
  misses `docs/spec/client-manual.md:139`, `CLAUDE.md:60` and the
  simulator's caller (`sim/mc_instance.cpp:116`); **no test cell holds
  12.8 MiB** - R6's cells are 15 gate cells holding `N` bytes written as
  `SetIdleSkip(1, 100 * N, ...)`; and `GetUint` reads the integers only.
- **Nothing names a size of the log**; `checkpoint_log_since_mark` already
  reports Q7's oldest-mark figure (§2).
- **§1.2's rates agree; the "GiB" row is MiB / 1000** (12,115 MiB is
  11.83 GiB), KDS C01 took 39 runs (311 MiB a run), and KDS C02 reads
  291 MiB a run and 19.4 MiB a second, not 297 and 19.8 (§3).
- **The log held, read indirectly**: 2.11 to 3.02 GiB at C01 and 1.93 to
  2.84 GiB at C02 above the fold's redo start, 31 to 50 segments - over
  half of a 4 GiB `max_wal_size`. The directory itself is unread (§3).
- **Q8: (a)**: two relaxed loads on the asking core's thread, no latch, no
  cross-core message; (b) is a cross-core message by construction (§4).

## 1. Every place a threshold or text is read against a segment `[source-read]`

`git grep` at `f76f3c381` over the tree for `skip_log_percent`,
`SetIdleSkip`, `idle_skip`, `12.8`, `13421772`, `of a segment`,
`of one segment`, `segment_bytes`, `checkpoint period`, `period writes`.

| path:line | what it says | S1 must change |
|---|---|---|
| `include/kds/wal/checkpointer.hpp:445-456` | `SetIdleSkip(percent, segment_bytes, period_ns)`; `idle_skip_bytes_ = segment_bytes / 100 * percent` (`:453`), compared at `:528`; comment "at most `percent` of `segment_bytes`" | the parameter takes the base Q5 settles; the comment |
| `src/server/expeditor.cpp:2377-2381` | comment "`checkpoint_skip_log_percent` of a log segment"; the call passes `wal_->segment_size()` | the argument and the comment |
| `src/server/expeditor.cpp:677-682` | refusal text "the share of a log segment below which a cadence checkpoint is not taken" | the text |
| `include/kds/server/expeditor.hpp:244-253` | "this share of a log segment - 20, the default, is 12.8 MiB of a 64 MiB segment"; default 20 | the comment; the default per Q5 |
| `sim/mc_instance.cpp:116-117` | the second caller, passing the harness's `wal_->segment_size()` (512 KiB, `sim/mc_instance.hpp:69`, `include/kds/wal/stream.hpp:184`) | **missed by the order**: the harness needs a base |
| `sim/mc_instance.hpp:76-80` | "at or under this share of a segment" | the comment |
| `kds.conf.sample:272-278` | "this percent of a log segment (64 MiB): 20, the default, is 12.8 MiB" | the text; the default per Q5 |
| `docs/spec/wal.md:179` (§11, "A period not taken") | "`checkpoint_skip_log_percent` of a segment (20 by default, 12.8 MiB of 64 MiB; 0 takes every period)" | the base and the bytes |
| `docs/spec/client-manual.md:139` | "at or under this share of a segment, `0`..`100`" | **missed by the order**: the text |
| `manual/server/server.md:190` | "this percent of a log segment (64 MiB; `20` is 12.8 MiB)" | the text |
| `docs/inflight/known-gaps.md:1368-1381` (KG-538) | "up to 12.8 MiB and a period's appends behind the log"; "The four and the 12.8 MiB were adopted" | the bytes restated |
| `CLAUDE.md:60` (WAL row) | "within `checkpoint_skip_log_percent` (20) of a segment" | **missed by the order**: the row |
| `tests/checkpoint_task_test.cpp:880`, `:889`, `:910`, `:920`, `:932`, `:970`, `:1001`, `:1020`, `:1038`, `:1050`, `:1066`, `:1087`, `:1101`, `:1127`, `:1145` | 15 calls `SetIdleSkip(1, 100 * N, period)` (`:910` is `(0, 1u << 20)`): `N` bytes by the formula's shape; `:887` pins "at the threshold skips, one byte over enters" | rewritten to the new signature holding the same `N`; none deleted |
| `tests/config_file_test.cpp:372-386` | `TheCheckpointSkipIsTwentyPercentOfASegmentByDefaultAndBounded`; comment `:373`; default 20 at `:376` | the name, the comment, the default per Q5 |
| `tests/sim_mc_test.cpp:123-143` | "the server's default share of the harness's segment" (`:127-128`); percent 20 at `:135` | the comment; the harness's base |
| `src/server/command_dispatcher.cpp:3517-3523`, `docs/spec/sys-views.md:658-663` | `checkpoints_idle_skipped`, `checkpoint_log_since_mark`; no base | Q7: the newest-mark figure and the size beside them |
| `kds.conf.sample:348-362`, `docs/spec/wal.md:70`, `manual/server/server.md:182`, `include/kds/wal/log_device.hpp:175` | the pool's bound: "the segments one checkpoint period writes (the log's MiB a second x checkpoint_interval_ms / 1000 / 64 MiB)" | Q9 (a), text only: a count of segments, not a threshold |

Naming the test or the period with no base, unchanged by R6:
`src/wal/checkpointer.cpp:1245-1246` (the debug line),
`sim/mc_loop.hpp:42-43`, `sim/mc_main.cpp:71-72` and `:84`,
`docs/spec/backup.md:288-292`, `kds.conf.sample:236-249` and
`manual/server/server.md:185` (the interval; S2 adds the volume condition).
**No cell pins 12.8 MiB, 13,421,772 or `segment_size / 100 * percent`**: no
hit under `tests/` (`12.8` alone hits two `BW-Q12.8` item ids,
`tests/insert_column_list_test.cpp:84`, `:183`). No test holds the
default's bytes; S1 adds that cell. Records stay as written:
`instructions/` (7 files) and `bench/v3.6.24` to `bench/v3.7.2` (88 files).

## 2. No name for a size of the log `[source-read]`

- `git grep -nIi "max_wal\|wal_size\|log_size\|wal_ceiling\|wal_cap"` over
  `include src kds.conf.sample docs/spec manual sim tests tools scripts
  docs/rules docs/inflight`: one hit, `compress_log_size=5` in a mount
  fixture (`tests/fixtures/inspect/aarch64-hybrid-proot/root/proc/self/mountinfo:1`).
  A second pass (`wal_bytes`, `wal_limit`, `wal_max`, `max_log`, `wal_keep`,
  `wal_target`, `max_segments`) finds none; `log_bytes` is a statement's
  record bytes (`docs/spec/sys-views.md:378`).
- **A reported amount exists**: `checkpoint_log_since_mark` is
  `LogSinceOldestMark(appended_lsn())` (`src/server/command_dispatcher.cpp:3522-3523`,
  `include/kds/wal/checkpointer.hpp:485-492`). `newest_mark_` (`:614`) has
  no public reader; Q2 (a) and Q7 need one.
- **Settings**: `src/server/expeditor.cpp` calls `GetUint` at 34 sites
  (`:270` to `:912`, not `:408`), `GetString` for 12 named keys (`:294` to
  `:940`) and a helper (`:256`), `GetBool` in a helper (`:263`). `GetUint`
  refuses any trailing character (`src/server/config_file.cpp:133-137`),
  so no unit suffix can be read. Q1 (b) needs a parser, as the order says.

## 3. §1.2 re-derived `[computed]`

`python3 -I bench/v3.7.3/archive/wal-ah-001-s0/derive.py <archive>`, the
archive at `1edfe08`; the four cases are identical to `fc0ed8a`, the commit
the order names (`git diff --stat fc0ed8a 1edfe08 -- <cases>` is empty).

| case | window s | log written MiB | GiB | order's GiB | checkpoints | order's | MiB a checkpoint | order's | MiB a second | order's |
|---|---|---|---|---|---|---|---|---|---|---|
| KDS C01 | 600.0 | 12115 | 11.83 | 12.1 | 39 recorded, 39 run lines | 40 | 311 | 303 | 20.2 | 20.2 |
| KDS C02 | 600.0 | 11629 | 11.36 | 11.6 | 40 recorded, 40 run lines | 40 | 291 | 297 | 19.4 | 19.8 |
| PGS C01 AA | 600.0 | 37669 | 36.79 | 37.7 | 0 timed, 72 requested | 72 | 523 | 523 | 62.8 | 62.8 |
| PGS C02 AD | 600.0 | 11879 | 11.60 | 11.9 | 0 timed, 24 requested | 24 | 495 | 496 | 19.8 | 19.8 |

- KDS C01: checkpoint_log_since_mark 1928 MiB at the start, 2351 MiB at the end; wal_pool_held 0 -> 6, wal_pool_built +16, wal_pool_overflow +3, wal_rolls +190; idle skipped +0
- KDS C01: log above the fold's redo start at a publish, MiB: min 2163 / median 2533 / max 3095 (39 publishes)
- KDS C01: segments that log spans: min 35 / median 41 / max 50
- KDS C01: log between two runs' begin records, MiB: min 121 / median 281 / max 569
- KDS C02: checkpoint_log_since_mark 2288 MiB at the start, 2105 MiB at the end; wal_pool_held 0 -> 6, wal_pool_built +10, wal_pool_overflow +5, wal_rolls +182; idle skipped +0
- KDS C02: log above the fold's redo start at a publish, MiB: min 1973 / median 2525 / max 2912 (40 publishes)
- KDS C02: segments that log spans: min 31 / median 40 / max 47
- KDS C02: log between two runs' begin records, MiB: min 179 / median 280 / max 480
- PGS C01 AA: checkpoint complete lines in the window 72; distance MiB: min 513 / median 528 / max 649
- PGS C01 AA: lsn less redo lsn at completion, MiB: min 481 / median 496 / max 592; WAL files removed and recycled a checkpoint: min 31 / median 33 / max 39
- PGS C02 AD: checkpoint complete lines in the window 23; distance MiB: min 528 / median 528 / max 528
- PGS C02 AD: lsn less redo lsn at completion, MiB: min 475 / median 476 / max 489; WAL files removed and recycled a checkpoint: min 33 / median 33 / max 33

**Agree**: every PostgreSQL figure (495 against 496 is rounding), KDS
C01's MiB a second, KDS C02's 40 runs. **Disagree**: the "GiB" row in all
four columns; KDS C01's runs (303 is 12,115 / 40); KDS C02's 297 and 19.8
(19.8 is PostgreSQL C02's rate). "A period writes about 300 MiB" holds.

What the cases ran `[measured]` (each case's `raw/1/settings.json`): KDS
`v3.7.0 (a0892a26e)`, `cores = 8`, `checkpoint_interval_ms = 15000`,
**`checkpoint_spread_percent = 90`**, not the default 50,
`checkpoint_skip_log_percent = 20`, `wal_pool_bodies = 16`; PostgreSQL
`max_wal_size = 1024 MB` in both. `checkpoint_timeout` is in neither
file's 22 rows, so "the default" is `[assumed]`.

**What the log directory holds: unread.** No raw file lists it
(`collect.json`, `host_load.json`, `syscalls.json`, `checks.json`,
`driver.json`). Read in its place: `durable_lsn` less the fold of every
core's latest `redo_start` at each `anchor published` line
(`src/wal/checkpointer.cpp:519-523`), the log the recycler must keep, and
`wal_pool_held` 6 at each window's end (384 MiB of bodies; the bound is
1 GiB). The order's "about 2.4 GiB" since the oldest mark reads 1.88 and
2.30 GiB at C01's two ends, 2.23 and 2.06 GiB at C02's. The method that
would read the directory: the harness's collector taking the file count
and `du` of `wal_dir` at both ends, or Q7 (a)'s figures in `sys.meta`.

## 4. What Q8's two sites cost `[source-read]`

**(a) A tick of its own.** `Scheduler::SubmitEvery` arms one heap timer on
the calling core's scheduler (`src/sched/scheduler.cpp:119-125`), fired on
that reactor's thread, missed periods coalesced (`:156-171`). The cadence
is armed so on core 0 (`src/server/expeditor.cpp:2654-2657`) and on each
peer (`src/server/core_runtime.cpp:465-469`); every core already carries a
1 ms drain timer (`:438-440`, `src/server/expeditor.cpp:2879-2880`,
`include/kds/server/expeditor.hpp:679`). A
cadence tick's callback only calls `SubmitRun`, which tests and sets
`task_in_flight_`, the core's own plain flag, and submits a coroutine task
(`src/wal/checkpointer.cpp:578-586`). The gate answers at the task's first
poll: `wal_.appended_lsn()` (`:598`), a relaxed atomic load
(`include/kds/wal/manager.hpp:268`, `include/kds/wal/stream.hpp:298`), the
clock, then `TryEnter` (`src/wal/checkpointer.cpp:601`; `include/kds/wal/checkpointer.hpp:536-579`),
relaxed atomics only and no latch (`:390-397`). A volume tick that compares
the append point with `newest_mark_` before it submits costs two relaxed
loads and a timer's re-arm `[design]`; above the threshold it calls
`SubmitRun` on its own core, as the cadence does.

**(b) The log writer's pass.** `WalWriter::Pass` (`src/wal/writer.cpp:101-194`)
runs on the thread `kds-wal-writer` (`:91`), off every reactor (`:92`).
After its sync (`:163`) it publishes `durable_` under `mutex_`
(`:166-189`), then `KickDurableWaiters()` (`:191`), which holds
`kick_mutex_` for the round (`:206`) and calls `wake->Kick(core)`
(`:212-213`; `include/kds/sched/waker_table.hpp:136-147`, an eventfd write
where the destination sleeps). To ask for a run there it lacks: the gate;
the append point - it knows `target`, the flushed watermark as asked
(`src/wal/writer.cpp:136`), and "touches the stream only through `sync_`"
(`include/kds/wal/writer.hpp:62-66`); the core in turn, which `Turn`
computes on the asking core (`include/kds/wal/checkpointer.hpp:584-602`);
and a word for that core with a `Kick` under `kick_mutex_` and a reader on
the destination reactor, since `SubmitRun` touches that core's flag and
scheduler. Nor does every publish pass here: a reactor's own
`WalStream::Sync` and a roll publish on their caller's thread
(`src/wal/stream.cpp:709-728`, `:178-180`).

**Conclusion: (a).** H1's bound under it is the threshold plus one tick's
appends, 20 MiB a second of tick at C01's rate; the tick's fraction of the
period stays provisional (R8).

## 5. How a paced run computes its line `[source-read]`

1. `spread_ns = checkpoint_interval_ns / 100 * checkpoint_spread_percent` (`include/kds/server/expeditor.hpp:259-261`; 0 to 90, default 50, `:224-225`), handed to every core's checkpointer (`src/server/expeditor.cpp:1785`, `:2460`).
2. The line starts once the begin record is durable (`paced_from`, `src/wal/checkpointer.cpp:682-683`).
3. After each step's batch the task parks until `paced_from + StepsSpan(spread_ns) x done / total` (`:758-762`); `StepsSpan` is the spread less a tenth (`:222-225`).
4. The publish's batches run to `paced_from + spread_ns`, unpaced where the steps ran past it (`:865-867`, `:877-881`).
5. The period enters the run nowhere else - the gate holds it for the rotation, the spacing and the idle bound (`include/kds/wal/checkpointer.hpp:443`, `:454`, `:560`) - so under Q6 (b) a run asked for by volume is paced over the same `spread_ns`.

## 6. Unverified

- The log directory's files and bytes over a window; PostgreSQL's
  `checkpoint_timeout` in the two cases (§3).
- Whether the script's fold equals the durable anchor's: it is the minimum
  of the per-core `redo_start` lines, kept from going down
  (`include/kds/server/superblock_checkpoint_anchor.hpp:97-100`).
- The cases ran `v3.7.0` at a 90 % spread: nothing here reads `f76f3c381`
  or the default spread. A volume tick's wake-ups on an idle reactor: unread.
