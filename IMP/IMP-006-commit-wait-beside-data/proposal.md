# IMP-006 — A commit released by a log sync beside a data-file sync is not counted, so the data file's share of `commit.wal_flush` can only be estimated

Status: **proposed** (2026-12-07). Written against `5f3189c31` (`v3.6.21`).
Nothing decided.

## Observed

- `[source-read]` `src/wal/stream.cpp:139,155`: a log sync asks
  `DataSyncNear` as its device call begins and passes the answer to
  `CommitSpanLog::NoteSync`.
- `[source-read]` `include/kds/wal/commit_span_log.hpp:139-145`: `NoteSync`
  uses that answer only to total the sync a second time
  (`sync_beside_data_totals_`, the `device_sync_beside_data` row of
  `sys.commit_wait_spans`). The ring's `Event` (`commit_span_log.hpp:121`)
  keeps `number`, `lsn`, `begin_ns` and `end_ns`, and nothing about the
  data file.
- `[source-read]` `src/wal/manager.cpp:362-398`: a booked commit finds the
  sync that covered it (`FirstSyncAbove`) and cuts `w3_sync_wait` and
  `w4_sync` at that sync's begin and end, but it cannot tell whether that
  sync ran beside a data-file sync. No count or time of "commits released
  by a beside-data sync" exists, per core or per instance.
- `[measured]` db-perf-archive scenario C02 (OLTP-C, 1 warehouse, 16
  terminals, 8 reactors on P cores, 120 s ramp-up + 600 s window, 3 reps;
  `cases/<id>/r1/raw/<n>/collect.json` in that repository). Medians of 3:

| case (binary) | log syncs beside data / all | mean µs beside / other | `commit.wal_flush` |
|---|---|---|---|
| DBC02-KDS-0021 (`694c0c395`, checkpoint 5 s) | 36,865 / 1,205,140 | 3,209 / 350 | 6,309 s |
| DBC02-KDS-0022 (`v3.6.19`, checkpoint 5 s) | 34,834 / 1,087,672 | 3,602 / 382 | 6,591 s |
| DBC02-KDS-0023 (`v3.6.21`, checkpoint 15 s) | 14,985 / 1,254,040 | 4,648 / 381 | 6,265 s |
| DBC02-KDS-0024 (`v3.6.21-2-g577354838`, segment pool on) | 13,972 / 1,254,552 | 6,288 / 360 | 6,110 s |

  About 3 % of log syncs run beside a data-file sync and take 10 to 17
  times as long as the others, holding 13 % (KDS-0023) to 23 % (KDS-0022)
  of all log-sync time.

- `[measured]` → derived (an **estimate**, not a reading): the archive
  prices the data file's share of `commit.wal_flush` as
  `(beside-sync time − beside count × other syncs' mean) × (w3_sync_wait +
  w4_sync) / device_sync time`, i.e. the excess time of beside syncs times
  the mean number of commits a log sync holds (10.1 to 12.0 here). That
  gives 1,341 s, 20.3 % (KDS-0022), 732 s, 11.7 % (KDS-0023) and 938 s,
  15.4 % (KDS-0024). The archive's case pages show it labelled "(추정)".

## Why it matters

Moving `checkpoint_interval_ms` from 5 s to 15 s (KDS-0022 → KDS-0023, with
the six defaults and the binary changing too) raised NOPM by 22.8 %, and
the estimate above says a large part of that came through fewer log syncs
beside data-file syncs. Which knob to turn next — the checkpoint interval,
the data syncer's pacing, a separate device for the log — depends on that
share, and the estimate has two known biases the engine could remove:

1. **It is low.** A long sync holds more commits than the mean one (the
   commits that park during it), so multiplying by the mean undercounts.
2. **It is blind past 16.384 ms** (`kBesideDataSyncNs`,
   `commit_span_log.hpp:116`): a data file's writeback that slows the log's
   sync later through the device's write cache is not seen.

Only the engine knows, per commit, which sync released it.

## Proposal

1. **Keep the beside-data answer on the sync's ring entry.** Add
   `bool beside_data` to `CommitSpanLog::Event`, set by `NoteSync`
   (`commit_span_log.hpp:139`). The ring is single-writer inside the sync
   gate, so this is one more store under the existing publish.
2. **Book it with the commit.** Where `manager.cpp` books a commit's spans
   (`:362-398`), when the covering sync's `beside_data` is set, add the
   commit to a new count `beside_data_commits` and its `w3_sync_wait +
   w4_sync` to `beside_data_sync_us` (and, if cheap, its whole wait to a
   third total). Expose both as rows of `sys.commit_wait_spans` per core
   and on the NULL-core total, as `roll_overlapped` is.
3. **Optional, the second bias:** a second window, e.g. 128 ms, as a
   second flag (`beside_data_late`), so a reader can see whether the slow
   syncs cluster just past 16.384 ms.

Alternatives considered: (a) a histogram of commits held per sync, split by
the flag — answers the "mean holds" bias but still needs the estimate's
product; (b) leave the engine as is and sample `sys.commit_wait_span_histogram`
more often — cannot attribute commits at all.

## Pros / cons

- Pros: the data file's share of `commit.wal_flush` becomes a reading, per
  core, with no estimate; checkpoint-interval and data-syncer A/Bs get a
  direct metric. Cost on the hot path: one byte on a ring entry the sync
  already writes, one load and two relaxed adds per booked commit — the same
  order as `roll_overlapped`.
- Cons: two (three) more rows in `sys.commit_wait_spans`, which readers
  that index rows by position must take (db-perf-archive indexes by name);
  `Event` grows by a byte (padding likely absorbs it). The 16.384 ms window
  stays a convention, now on two counters instead of one.

## Consistency

- A span is a statistic and decides nothing (`docs/spec/wait-events.md`,
  `commit.wal_flush`): nothing here adds a latch, fetch or wait, and no
  decision reads the new rows.
- `docs/spec/sys-views.md` §6.6a lists the view's rows in order; the new
  rows are appended after the existing counts and the section restated.
- No WAL format, storage or recovery change.

## How to verify

- Unit: a sync noted with `beside_data` releases N parked commits →
  `beside_data_commits` += N and `beside_data_sync_us` equals their
  `w3_sync_wait + w4_sync`; a sync without the flag adds nothing.
- Measured: rerun db-perf-archive C02 on the build (3 reps) and compare
  `beside_data_sync_us` with the archive's estimate on the same reps; the
  prediction is that the reading is at or above the estimate (bias 1). An
  A/B of `checkpoint_interval_ms` 5000 vs 15000 on the same binary then
  shows how much of the 15 s gain is this share.

## Evidence

db-perf-archive `cases/DBC02-KDS-00{21,22,23,24}/r1/raw/<n>/collect.json`
(`commit_wait_spans` rows, start and end snapshots) and the case pages'
"데이터 파일 sync로 늘어난 커밋 대기 (추정)" row (`scripts/build.mjs`,
`dataSyncExtraMs`). From 2026-12-07 the archive also reads
`sys.commit_wait_span_histogram`, so a later run carries the sync-length
distribution beside and apart from data-file syncs.
