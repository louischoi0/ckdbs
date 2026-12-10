# G1796863950772 plan (written 2026-12-10 01:00 UTC, before stage 1's first cell ended)

Reading (no new measurement): archive `db-perf-archive` at `fc0ed8a`, run 20261209-180757 (C01, PGS-17.12-AD
against KDS-v3.7.0-AA, three reps a side, interleaved): PostgreSQL NOPM 80,182 / 76,111 / 73,435, KDS 46,168 /
43,071 / 40,839 - KDS at 0.57 of PostgreSQL; the goal (+40 %) is 2.47 times KDS's reading.
In KDS rep 1: 986,461 commits; w3_sync_wait 3,645 s + w4_sync 4,701 s = 8.46 ms a commit; of that
w3_beside_data 1,867 s (80,894 commits) + w4_beside_data 3,196 s (199,343 commits) = 5,063 s, 61 %.
Device: KDS 48.9 MiB/s written, 30.0 KB a commit; PostgreSQL 130.2 MiB/s, 46.0 KB a commit, at 1.74 times the TPS.
Log: 12.70 GB in 600 s (12.4 KB a commit), of which packed page images 239,707 x 8 cores' rows... (per-core row; see cells.py).

Hypotheses:
- H1 `checkpoint_backlog = writeback` (GB). Constraint: KG-533 - `datasync` is the default on the operator's word
  of 2026-12-07 ("no A/B"), read at no cell that judges it. Expected: the beside-data share of the commit wait falls;
  +30 to +90 % TPS (confidence low). Cost: one 4-minute cell.
- H2 `checkpoint_backlog_pages = 65536` (GC). Constraint: the operator's 128 of 2026-12-08 (WAL-AF-003), read at C02
  (one warehouse, a tenth of the dirty set). Expected: fewer data syncs but one long sync at the publish; sign unknown.
- H3 `checkpoint_interval_ms = 60000` (GD). Constraint: the operator's 15000 of 2026-12-07. Expected: the hot set
  (stock, customer pages) is imaged and written once a minute, not four times: log bytes a commit and data syncs
  both fall; +30 to +100 % (confidence low). Cost: replay range and log kept, to be read by a kill -9.
- H4 (code, after the read-only exploration): the data syncer's fdatasync kept out of the commits' way.
