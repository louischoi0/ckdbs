# TXN-AC-001's close - an advisory lock, opening commit against closing commit, and one key contended

[measured] **H4 holds: a client that never sends `LOCK ADVISORY` pays nothing that is read.** C01 is +0.98 % and C02
+1.74 % in throughput with templates, +0.53 % and +1.21 % without, and none of the 36 figures (throughput, p50 and p99
of four transaction types, four cells) lies outside the opening commit's spread on the losing side. The gains are of the size two builds differ by
with no work between them and are no gain shown. A transaction that locks and reads leaves the log as one that only reads does.

**One key lost no update in 96 cells.** Contended with no work under it, it moves 72 % of what `SELECT ... FOR UPDATE` on one row moves at 8 sessions.
**Its bound costs no throughput; it costs some sessions their turn**: at 32 sessions of 50 ms each, the
default 1,000 ms leaves at least 6 sessions with nothing done in 10 s, where 10,000 ms gives each 7 or 8.

## Stamp

| | |
|---|---|
| Worktree | `wf-txn-ac-001` at `9243e9461`; the drivers uncommitted at the time, committed with this file |
| Work order | `instructions/v3.7.0/workorder-txn-ac-001-an-advisory-lock.md`, S5: H4, and Q4's 1,000 ms |
| Opening, `A` and `A2` | `93590eb3e` (`v3.7.11-66-g93590eb3e`), server sha256 `6e90ec8edb567009...`; `A2` is the same file, the noise floor |
| Closing, `B` | `9243e9461` (`v3.7.11-75-g9243e9461`), `4f3092dbf9979691...` |
| Build | `Release`, `KDS_WAL_SEGMENT_POOL=ON`, `KDS_WITH_TLS=ON`, one compiler; client `oltpc` `f484ae94e3f10eb5...` |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over NVMe. CLA's proposal, adopted under auto gate (runner run 1798737023713), not the operator's: what the milestone adds to another statement is CPU. No sync cost is read |
| Host | the ukjin workstation, governor `powersave`, `scx_bpfland`; server on CPUs 0-3, `cores = 4` (`quiet`: 1 core); `oltpc` on CPUs 4 to 7, `contend`'s sessions on 8 to 23 |
| Window | 2027-01-01 02:19 to 03:01 (KST), every run under `mlock measure`; no wait for the lock seen; load average 0.44 to 4.09 at a cell's start, no build running |
| Rules | `archive/txn-ac-001-s5/rule.md`, written before the timed runs; one amendment, before `contend` began |
| Raw | `archive/txn-ac-001-s5/`: `oltpc.json`, `oltpc-off.json`, `quiet.json`, `contend.json`, `full.log`; `probe.py`, `spin.sh`, `spin.out` (§3; a record, with this worktree's path in them and no `--help`). The driver is `tools/txn_ac_001_close.py` (`--report`) |
| Perf archive | `db-perf-archive` at `0c0af0b` holds no case of either commit |
| Budget | about 50 minutes of the close's 80, builds, a smoke and a probe that failed included |

**Cut or not collected.** C01 and C02 have 10 s windows after 2 s of ramp-up, not the archive's; their p0 and p25 are not kept by the client, and how
busy the cores were is not recorded, so whether those cells reached their limit is not shown. `sys.wait_histogram` and the
sampler's `late` and dropped counts were not collected. PostgreSQL's advisory lock was not measured. This is the first measurement of
an advisory lock here, so §3 has no delta.

## 1. H4: C01 and C02

`B`'s median against the median of the `A` and `A2` loads. **Refuted where it lies outside their spread, minimum to maximum, on the losing side**, in
throughput or in a type's p50 or p99. Delivery is left out, its latency a deferred queue's. None does, and none is a stated cost (p under 0.01).

| | C01, templates | C02, templates | C01, none | C02, none |
|---|---|---|---|---|
| loads, `A` + `B` | 12 + 6 loads | 12 + 6 loads | 8 + 4 loads | 8 + 4 loads |
| tps, `A` / `A2` | 13,053 / 13,031 tps | 13,405 / 13,336 tps | 12,137 / 11,977 tps | 7,776 / 7,764 tps |
| tps, `B` | 13,159 tps, +0.98 % | 13,610 tps, +1.74 % | 12,152 tps, +0.53 % | 7,858 tps, +1.21 % |
| `A`'s spread | 12,835 to 13,303 tps | 13,262 to 13,707 tps | 11,837 to 12,213 tps | 7,718 to 7,879 tps |
| New-Order p50, `A` to `B` | 1,439 to 1,439 µs, +0.63 % | 1,032 to 1,031 µs, -0.10 % | 1,929 to 1,905 µs, -0.99 % | 947 to 941 µs, -0.32 % |
| New-Order p99 | 8,670 to 8,462 µs, -2.78 % | 4,130 to 4,092 µs, -1.00 % | 5,232 to 5,328 µs, +0.41 % | 2,675 to 2,672 µs, -0.07 % |
| Payment p50 | 630 to 629 µs, -0.24 % | 979 to 954 µs, -1.85 % | 687 to 685 µs, -0.80 % | 3,435 to 3,412 µs, -0.54 % |
| Payment p99 | 2,550 to 2,581 µs, -1.11 % | 4,765 to 4,655 µs, -1.99 % | 2,563 to 2,642 µs, +0.86 % | 6,576 to 6,510 µs, -4.10 % |
| Order-Status p50 | 796 to 797 µs, +0.06 % | 402 to 405 µs, +0.75 % | 573 to 574 µs, -0.17 % | 114 to 114 µs, -0.44 % |
| Order-Status p99 | 3,578 to 3,698 µs, -2.79 % | 1,248 to 1,304 µs, +2.52 % | 1,745 to 1,752 µs, +0.40 % | 627 to 656 µs, -0.08 % |
| Stock-Level p50 | 700 to 706 µs, +0.21 % | 418 to 420 µs, +0.96 % | 457 to 447 µs, -1.22 % | 192 to 188 µs, -0.53 % |
| Stock-Level p99 | 2,190 to 2,336 µs, +6.64 % | 1,071 to 1,075 µs, +0.42 % | 954 to 973 µs, +2.15 % | 507 to 478 µs, -5.73 % |
| server CPU a transaction (a diagnostic) | 214.9 to 213.6 µs | 224.4 to 223.4 µs | 240.1 to 238.3 µs | 256.0 to 255.2 µs |

The microseconds are `A`'s and `B`'s own medians; the percentages are against `A` and `A2` together. Every spread is in the raw files' report. No
transaction failed. **What this does not say**: with 4 to 6 loads a loss inside the spread is not
excluded, only not read, and C01's Order-Status p99 without templates has a spread of 1,582 to 3,546 µs, under which a doubling would pass. **C01 carries H4**: C02
is bound by its row locks (51 to 55 % of its samples, 81 to 83 % without templates), so its throughput is weak evidence on a cost in CPU. KEY-AB-001's close read up to 2 % between two builds whose difference was not on the statement's path.

## 2. A transaction that only locked and read

2,000 transactions of one session a line, one core. `TXN_BEGIN` and the end record are the 64 B.

| transaction | log a transaction | group commits | the log's syncs | p0 / p25 / p50 / p95 / p99 |
|---|---|---|---|---|
| `READ COMMITTED`: read | 64 B | 0 commits | 11 syncs | 37.6 / 41.4 / 54.4 / 58.1 / 109.2 µs |
| lock, read | 64 B | 0 commits | 10 syncs | 48.7 / 50.5 / 50.9 / 52.9 / 55.1 µs |
| lock, read, write | 129 B | 2,000 commits | 2,001 syncs | 70.8 / 72.6 / 73.2 / 75.8 / 78.1 µs |
| `REPEATABLE READ`: read | 64 B | 0 commits | 7 syncs | 37.3 / 38.4 / 38.8 / 40.5 / 42.0 µs |
| lock, read | 64 B | 0 commits | 11 syncs | 49.8 / 51.1 / 51.6 / 53.5 / 55.5 µs |
| lock, read, write | 128 B | 2,000 commits | 2,000 syncs | 70.5 / 72.3 / 72.9 / 75.5 / 77.7 µs |

The 7 to 11 syncs are the log's own clock's, with or without the lock. The first line's p50 is this run's alone: a smoke minutes before
read 39.7 µs. One session shows nothing of a grant's wait for another session's commit.

## 3. One key, contended

`B` alone. A transaction reads a row, works `hold` ms, writes the row it read plus one, and commits. `advisory` meets on one key and one row,
`own` has a key and a row a session, `none` a row a session and no lock, `row` one row by `SELECT ... FOR UPDATE`. The median of two
rounds; the third, under ASH, in brackets. **No cell of the 96 lost an update, and no `REPEATABLE READ` transaction was refused.**

### No work under the lock (3 s a cell)

| | 1 session | 2 sessions | 8 sessions | 32 sessions |
|---|---|---|---|---|
| `none` | 12,061 tps (12,299) | 15,839 tps (17,127) | 43,606 tps (47,811) | 126,212 tps (125,860) |
| `own` | 10,029 tps (10,156) | 13,557 tps (15,450) | 44,314 tps (44,142) | 113,010 tps (112,769) |
| `advisory` | 10,077 tps (10,045) | 11,974 tps (11,930) | 14,892 tps (14,658) | *7,565 and 9,213 tps (2,877)* |
| `advisory`, `REPEATABLE READ` | 9,932 tps (10,115) | 11,754 tps (11,876) | 14,798 tps (14,845) | *8,045 and 9,745 tps (8,727)* |
| `row` | 12,251 tps (12,274) | 15,219 tps (15,360) | 20,610 tps (20,354) | *15,523 and 15,696 tps (15,449)* |

- **The lock is one round trip, 17 µs at p50**, and 10 % of the throughput at 32 sessions that share nothing (`own` against `none`).
- **On one key the lock shape is 72 % of `FOR UPDATE`'s at 8 sessions** (67 against 49 µs a transaction). The difference is about that round trip: the
  key is held over the client's read, its write and its commit, where `FOR UPDATE` locks and reads in one. `REPEATABLE READ` reads the same as `READ COMMITTED`.
- **The 32-session cells do not price the lock.** `advisory` read 18 to 59 % of `row` there, and only `advisory` swung, by three times between rounds. A probe that
  stamps each round trip (`spin.out`, its cells without spinners) finds spells in which the holder's own `SELECT` and `UPDATE`, which wait for no lock, take
  0.1 to 0.5 ms at the median in place of 0.03 to 0.05 ms. **At equal round trips `advisory` was the faster of the two**: the probe's `row` sends one `SELECT` more, five trips
  as `advisory` does, and the three pairs read 7,470 / 4,686, 5,331 / 2,867 and 8,628 / 5,077 tps; `row` was slow (a read's median past 150 µs) in 20 of its 51
  quarter-seconds, `advisory` in 9 of 51. So the spells come with the fifth trip and not with the lock, on what the probe shows. One client runs at a time
  there and every other CPU idles. Estimate: the wake of an idle CPU (the host's deepest state is 1,048 µs away) or its scheduler (confidence: medium; **unproven**).
  Spinners meant to keep the CPUs awake slowed every trip to 2 ms under `scx_bpfland`, so they decide nothing.

| `advisory`, no work | whole transaction p0 / p25 / p50 / p95 / p99 | the granted ask p0 / p25 / p50 / p95 / p99 |
|---|---|---|
| 1 session | 0.093 / 0.097 / 0.098 / 0.103 / 0.110 ms | 0.015 / 0.016 / 0.017 / 0.017 / 0.018 ms |
| 2 sessions | 0.096 / 0.163 / 0.164 / 0.172 / 0.329 ms | 0.015 / 0.017 / 0.044 / 0.082 / 0.084 ms |
| 8 sessions | 0.101 / 0.516 / 0.520 / 0.626 / 0.825 ms | 0.016 / 0.400 / 0.429 / 0.521 / 0.698 ms |

### 50 ms of work under the lock (10 s a cell): what the bound costs

The key can serve 19.4 transactions a second at most. The figures are the medians of two rounds, fewest and most the extremes of both, `whole` from a transaction's first `BEGIN` to its `COMMIT` with its
refused attempts in it; `left` is transactions still refused when the cell ended, which `whole` does not hold.

| sessions | bound | tps | refused asks | fewest / most a session finished | left | whole p50 / p95 / p99 |
|---|---|---|---|---|---|---|
| 2 | 200 / 1,000 / 10,000 ms | 19.2 / 19.2 / 19.2 tps | 0 / 0 / 0 asks | 96 / 97 | 0 | 104 / 105 / 106 ms at 1,000 ms |
| 8 | 200 ms | 19.2 tps | 193 asks | 16 / 43 | 4 | 209 / 1,042 / 1,690 ms |
| 8 | 1,000 ms, the default | 19.2 tps | 0 asks | 24 / 25 | 0 | 417 / 419 / 419 ms |
| 8 | 10,000 ms | 19.2 tps | 0 asks | 25 / 25 | 0 | 416 / 418 / 419 ms |
| 32 | 200 ms | 19.3 tps | 1,357 asks | 1 / 29 | 27 | 933 / 4,567 / 6,977 ms |
| 32 | 1,000 ms, the default | 19.2 tps | 120 asks | **0** / 11 | 12 | 1,041 / 1,044 / 6,580 ms |
| 32 | 10,000 ms | 19.2 tps | 0 asks | 7 / 8 | 0 | 1,662 / 1,692 / 1,693 ms |
| 32 | `FOR UPDATE`, the 1,000 ms fault net | 19.4 tps | 123 asks | **0** / 12 | 12 | 1,029 / 2,058 / 7,590 ms |

- **Throughput does not move with the bound**: the key is the bottleneck, and a refused ask took none of its time.
- **The bound decides who is served.** A wake goes to the waiters the key could admit in the order they registered (`lock_wake = first`, the default), though a new ask can still take the key first, and a refused ask loses its place, so
  where the queue is longer than the bound holds - 1,000 ms over 50 ms of work is 20 sessions - the
  same sessions are refused again and again. At 32 sessions the 12 left at the end were at the median 10.07 s old: at least 6 of them, in every round, had finished nothing since the cell began.
- **`FOR UPDATE` starves too at its net**, less evenly (what it left was 10.07, 9.05 and 5.03 s old at the median), and that net no setting names per statement; `WAIT <n> MS` is the way out only an advisory lock has. By the code, not measured: overlapping `SHARED` holders can keep an `EXCLUSIVE` ask out past any bound.
- **Q4 stands at 1,000 ms** (CLA's proposal, adopted under auto gate): it refused nobody whose queue took less than it. What it needs is the rule
  beside it, now in `manual/client/client.md` §5: a `WAIT` longer than the work times the sessions that may ask at once.

## Waits (last run)

One more round of each part, last, at 10 Hz, in no median. C01 and C02, 1,906 to 2,170 samples an arm with templates:

| | C01, `A` | C01, `B` | C02, `A` | C02, `B` |
|---|---|---|---|---|
| runnable (CPU) | 56.2 % | 57.1 % | 25.4 % | 24.7 % |
| `commit.wal_flush` (Commit) | 33.8 % | 32.8 % | 21.6 % | 23.2 % |
| `app.lock_wait` (Application) | 5.6 % | 6.7 % | 52.4 % | 51.4 % |
| `io.page_read` (User I/O) | 4.4 % | 3.4 % | 0.6 % | 0.7 % |
| commit wait a transaction, `sys.wait_stats` | 276.6 µs | 265.3 µs | 188.5 µs | 187.5 µs |
| lock wait a transaction | 80.5 µs | 75.4 µs | 725.3 µs | 691.1 µs |
| run-queue wait a transaction | 239.0 µs | 255.4 µs | 104.6 µs | 98.0 µs |
| throughput of this round | 12,958 tps | 12,851 tps | 13,123 tps | 13,627 tps |

`A2`, `A`'s own file, read 6.2 % of lock wait at C01, so the differences are not the milestone's to claim. Without templates, 1,612 to 1,780 samples an
arm: C01 `A` / `B` runnable 65.7 / 68.2 %, commit 21.8 / 19.2 %, lock 5.9 / 6.6 %, page read 6.5 / 6.0 %; C02 lock 80.9 / 82.6 %, runnable 13.5 / 12.0 %, commit 5.4 / 4.5 %.

One key, `advisory` beside `row`, no work, 8 sessions (221 and 227 samples): `app.lock_wait` 82.8 and 80.6 %, runnable 15.4 and 14.5 %, commit 1.8 and 4.8 %; a transaction waits 435 and 290 µs for the
lock. With 50 ms of work, 32 sessions and the default bound (3,202 samples): `app.lock_wait` 99.9 %; 331 waits ended, 211 granted and 120 `timeout` in
`sys.lock_waits`, where `FOR UPDATE`'s 121 refusals are `fault_net`. That view keeps the last 4,096 waits of a core, so the cells with no work overflow it.
The sampler shows no `ON_CPU`, CPU reading as runnable, and never samples a session idle between two statements. By core: `ash_by_core` in the raw files.

## 4. What it says of the engine

- **An advisory lock's wait is the row lock's**: one table, one wake, the same order, and starvation past the bound. Up to 8 sessions nothing in the wait was found to cost more than its round trip.
- Recommendation: a server-side form that takes the key and runs the first read in one trip - admitting `LOCK ADVISORY` to a template's body (Q8 (b)).
  Basis: the 17 µs trip, held under the key, is the measured gap to `FOR UPDATE`. Trade-off: a `CALL` would hold a wait of the application's length, which its rules do not admit today.
- Recommendation: a refused ask that is asked again keeping its place. Basis: the sessions that finished nothing at 1,000 ms. Trade-off: the table would hold a place for a
  transaction that has been rolled back, which its rule of no queueing ask forbids; a longer `WAIT` gives the same result with no code.
