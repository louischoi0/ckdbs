# EN close: the claim-first re-run costs nothing on an uncontended row and, at four cores and more, stalls a contended one for 1 s

**One line.** At `02acbe1f2` (`v3.5.1-99-g02acbe1f2`), against the commit EN
opened from (`116f51f09`, `v3.5.1-96-g116f51f09`), interleaved on one host
in one window: EN's two changes cost **nothing this run resolves on the
paths that are not contended** (server CPU per statement 0.99 to 1.02 on a
point select and an uncontended autocommit point `UPDATE`, scenario 2's
four phases inside their spread, 5 rounds), and at **two cores** the
claim-first re-run does what EN-S2 says (retryable refusals of a hot row
4,060 to 3 over 5 rounds, longest operation 3.2 ms at most in OLD, 1.8 ms in NEW). **But
"nothing slower outside the spread" is not met**: on a hot row (`v = v + 1`
on one row) from **four and eight clients on a four- and eight-core
server, NEW's lock waits end at the 1 s lock fault net** (longest lock wait
1,000.9 ms in 11 of 15 NEW runs against 0.2 ms at most in 15 of 15 OLD
runs), and throughput falls from **159,233 to 45,508 /s at 4 cores
(-71 %) and from 149,719 to 29,064 /s at 8 cores (-81 %)**. A bisect over
EN's own commits puts it in **EN-S2 (`20291efdd`), not EN-S1
(`91f29cea8`)**: S1 alone is clean (0 of 10 runs stall), S2 stalls 10 of 10.
The close is therefore not green on this axis; no engine code was changed.

Measured by `ck-tester` on `worktree-en-two-core-cells`.

**Amendment:** a re-measure after the remedy `746a90c83` is in the section "Remedy `746a90c83`" below, and a third, after the second remedy `145181f91`, in "Remedy 2 `145181f91`" (verdict: nothing slower outside the spread); the findings above are the first run's and stay.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-29, 01:52 to 02:34 UTC (both builds finished and were copied at 01:54 UTC; the cells ran 01:55 to 02:29; the S1/S2 bisect 02:31 to 02:34) |
| Branch | `worktree-en-two-core-cells` |
| NEW | `02acbe1f2` = `v3.5.1-99-g02acbe1f2`, `kds_new` `sha256` `e643221ce664f0683870068e3ecc2820d79a02ab783aa5dcc395db5f9721f4e6`. Source binary (`build-release-new/kds_server`) mtime 2026-11-28 20:53:03 -0500 = 01:53:03 UTC on the 29th, **15 minutes after** the commit's 20:37:44 -0500 timestamp; no file under `src/` or `include/` is newer than it. The working tree was dirty with documents only (`CLAUDE.md`, `docs/`, `manual/`, `instructions/`; no build input), and HEAD was `02acbe1f2` itself |
| OLD | `116f51f09` = `v3.5.1-96-g116f51f09`, the commit EN opened from, built from `git archive` into `old-src/`; `kds_old` `sha256` `ba187eb4029b774f3a3d24c806b605a3d0a96e9308b678c318ab962991384467`; source binary mtime 20:54:36 -0500 (01:54:36 UTC), 51 minutes after the commit's 20:03:29 -0500 |
| Bisect binaries | `91f29cea8` (EN-S1 alone) `kds_s1` `sha256` `3ca1531ea7b6e911a8c6fd4e688ded96c33db272a2844d3199f53c36deb5515a`; `20291efdd` (EN-S1 + EN-S2, before the review's changes) `kds_s2` `sha256` `4be0a5d31cd8ce936fd3d3d78feec33672421a6f05b96d6a0ee66271a33c5938` |
| Build | Release, every binary (`-DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF`, target `kds_server`), each in its own build tree under this worktree. Every server was started only from its copy under `bench-run/bin/` |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T` at run time); data and WAL under `bench-run/work*/` in this worktree, never tmpfs. Intel Core Ultra 7 270K Plus, 24 CPUs, P-cores 0 to 7. **Server pinned to CPUs 0 to 7, every client to 8 to 23** (hybrid host) |
| Host load | Before every cell: no build or test process of this repository and at most 8 % of the CPUs busy over 2 s (`*.host.txt` in the archive: 0.7 % busy, 1-minute load 1.0 to 3.5 at the start, held by another project's idle `kds_server` and containers, untouched). No quiet-gate hold occurred |
| KDS configuration | `cores` and `durability` per cell (the cell's name says both), `buffer_pool_frames = 65536`, every other key the default (`join_order = fixed`, `lock_wait_fault_net_ms` 1,000), a fresh server and data file for every run |
| Drivers | New: `tools/en_close.py` (one KWP connection a client, a named prepared statement, one process a client, a fixed count of completed operations a client; its docstring is its documentation; `bench/docs/` stays closed, `bench/README.md`). Scenario 2 and 5: `tools/eqbench` (`eqbench` `sha256` `b9df9f9aa6980be444636bab35231b2e0299773cf38f54598b86230865d700be`, the ER close's binary; no file under `tools/eqbench/` changed since) through `tools/eqbench/matrix.py` (KDS only) with `en_close_s2.py` in the archive. The Python clients of `en_close.py` pay the same client cost in both arms; **they are the ceiling of the throughput columns** (about 50,000 statements a second a client), so a rate here is a comparison between arms and not the engine's limit |
| Order | Each cell, each round: OLD then NEW in odd rounds, NEW then OLD in even rounds (the bisect: S1 then S1+S2) |
| Rule | Latency columns are the median over rounds of each round's statistic. Rate = completed operations over the wall time of the slowest client (scenarios 2 and 5: 1,000,000 / mean us, derived). **Spread = (max - min) / median over the rounds**; a delta smaller than the larger of the two arms' spreads is inside the noise and is not a finding, and where a cell is bimodal (a few rounds hit a stall) the verdict is also read by rank over the rounds, and the rounds are shown |
| Verification | Every run: return code 0 and its check: a hot-row run's final `v` equals the completed increments and an insert run's `COUNT(*)` equals the completed inserts (all 240 runs of `en_close.py` verified, 0 failed), scenario 2 and 5's own consistency checks (`bookings-without-failure`, I1 to I4, the TPC-C checks) all passed in all 46 eqbench runs (30 of scenario 2, 16 of scenario 5); 0 failed runs |
| Suite | **Not executed by this stage**; no code was changed. EN-S3's three suites are the order's own gate |
| Time | About 45 minutes from the first command to this file: builds 1.5 min (the first OLD build attempt silently did not start and was redone), the cells 34 min, the bisect 4 min. No quiet-gate hold |

## What was measured, and what was cut

| EN-R5 asks for | Measured by | State |
|---|---|---|
| The kicker's fence | No microbenchmark exists for it, and none was written in this stage. Priced only inside cells that cross cores (`upd-4c-*`, `insert-4c-*`) | **Not isolated.** Server CPU per statement NEW/OLD is 0.999 and 1.028 (those cells' own CPU spread is 124 to 217 %), so the fence's share is below what this run resolves |
| The sleep path's fence | Same | **Not isolated.** `upd-4c-relaxed` (cores idle between statements) NEW/OLD CPU per statement 0.986 against a 13 % / 19 % spread |
| The re-run on an uncontended point update | `upd-1c-200 / 1000 / 10000` | Measured: 0.0 to +1.0 % of server CPU per statement, p50 identical, inside the spread |
| The re-run on a contended point update, with a hot-row booking | `hot-2c / 4c / 8c-relaxed`, `hot-4c-group`; scenario 2's `booking` | Measured: **fails at 4 and 8 cores (below)**; scenario 2's `booking` inside its spread |

**Cut, and why** (the one-hour budget, `CLAUDE.md`): scenarios 0, 1, 3 and
4 were not run (EN-S4 names "the standard cells" and scenario 2; the
cells above are the ones EN's changes touch, and the other scenarios are
single-core cells of the shape scenario 2 already covers); scenario 5 ran
**2 rounds with `seconds=20`** (not 60 and not 5 rounds), so its 300-operation phases are
unresolved at the 5 % level (below); `hot-*` cells with `strict`
durability, and 16 or more clients, were not run; PostgreSQL was not
measured (a floor, `bench/README.md` rule 4; none for these shapes). **No
prior number for the `en_close.py` cells exists, so these are the baseline
the next run is read against.** Scenario 2's rows can be set beside
`results-er-close-v3.5.1-91-gd9d7e6cf6.md` (`customer-statement` 209 us there,
203 to 205 us here, both arms) but no delta is taken across it.

**Cell definitions** (`tools/en_close.py`): `select-1c-<rows>`: 1 core, `group`, 1 client,
`SELECT v FROM t WHERE id = ?`, 60,000 operations; `upd-1c-<rows>`: 1 core,
`relaxed`, 1 client, `UPDATE t SET v = v + 1 WHERE id = ?` on a random row of
`<rows>`, 40,000 operations; `upd-4c-*`: 4 cores, 4 clients, each its own 2,500
of 10,000 rows, 15,000 operations a client; `hot-<k>c-*`: `k` cores, `k`
clients, `UPDATE t SET v = v + 1 WHERE id = 1`, a retryable refusal retried at
once (2c, 4c: 15,000 completed increments a client; 8c: 8,000); `insert-4c-<rows>`:
4 cores, `group`, 4 clients, `INSERT` of disjoint keys, `<rows>` in all
(rows = 200, 1,000, 10,000: rule 9's three sizes; `rows/4` a client). `t` is
`(id int64, v int64) BTREE`: every statement reaches a row by its tuple key
(`bench/README.md`, "What a relation is stored as"). Rule 9: the point
select and the point update do not scale with the row count, and the three
sizes are shown as evidence of it; a hot row is one row by definition.

## The finding: a hot row on four cores and more waits out the lock fault net

EN-S2 re-runs a `READ COMMITTED` point write refused because its row
committed after the view, claiming the row first. On two cores that is
what the table shows: the retries a client had to make fall from 4,060 to 3
(five rounds, 150,000 increments each arm), the longest single operation
falls from 1.6 to 3.2 ms (OLD) to 1.1 to 1.8 ms (NEW), and throughput is inside the
spread (92,943 to 95,066 /s, +2.3 %, spreads 10 % and 7 %). **From four
clients up the re-run's claim meets an undecided holder on another core,
and the wait does not end when that holder decides**: it ends at the fault net,
1,000 ms later.

**Lock waits, five rounds summed** (`app.lock_wait`, all cores, from `sys.wait_stats` after each run)

| cell | arm | rounds | lock waits (count) | lock wait total | longest lock wait | rounds with a wait of 900 ms or more | operations over 500 ms | retryable refusals (retried by the client) |
|---|---|---|---|---|---|---|---|---|
| hot-2c-relaxed | OLD | 5 | 1,012 | 0.3 ms | 0.1 ms | 0 of 5 | 0 | 4,060 |
| hot-2c-relaxed | NEW | 5 | 835 | 0.5 ms | 0.1 ms | 0 of 5 | 0 | 3 |
| hot-4c-relaxed | OLD | 5 | 9,890 | 0.7 ms | 0.0 ms | 0 of 5 | 0 | 28,451 |
| hot-4c-relaxed | NEW | 5 | 11,786 | 5,005.0 ms | 1,000.9 ms | 3 of 5 | 5 | 92 |
| hot-8c-relaxed | OLD | 5 | 187,678 | 36.9 ms | 0.2 ms | 0 of 5 | 0 | 218,181 |
| hot-8c-relaxed | NEW | 5 | 31,735 | 25,048.4 ms | 1,001.0 ms | 5 of 5 | 25 | 1,691 |
| hot-4c-group | OLD | 5 | 49,307 | 1.8 ms | 0.1 ms | 0 of 5 | 0 | 36,107 |
| hot-4c-group | NEW | 5 | 42,681 | 7,009.9 ms | 1,001.8 ms | 3 of 5 | 7 | 15 |

**Per round** (throughput, longest operation, operations over 500 ms, longest lock wait)

| cell | arm | round 1 | round 2 | round 3 | round 4 | round 5 |
|---|---|---|---|---|---|---|
| hot-2c-relaxed | OLD | 92,943 /s; max 3,029 us; 0 over 500 ms; lock wait max 0.1 ms | 91,589 /s; max 3,121 us; 0 over 500 ms; lock wait max 0.0 ms | 86,573 /s; max 3,162 us; 0 over 500 ms; lock wait max 0.0 ms | 96,321 /s; max 1,643 us; 0 over 500 ms; lock wait max 0.0 ms | 94,568 /s; max 3,211 us; 0 over 500 ms; lock wait max 0.0 ms |
| hot-2c-relaxed | NEW | 94,870 /s; max 1,272 us; 0 over 500 ms; lock wait max 0.0 ms | 91,354 /s; max 1,766 us; 0 over 500 ms; lock wait max 0.0 ms | 98,303 /s; max 1,075 us; 0 over 500 ms; lock wait max 0.0 ms | 96,943 /s; max 1,170 us; 0 over 500 ms; lock wait max 0.1 ms | 95,066 /s; max 1,774 us; 0 over 500 ms; lock wait max 0.0 ms |
| hot-4c-relaxed | OLD | 159,233 /s; max 3,169 us; 0 over 500 ms; lock wait max 0.0 ms | 160,279 /s; max 3,341 us; 0 over 500 ms; lock wait max 0.0 ms | 163,542 /s; max 5,045 us; 0 over 500 ms; lock wait max 0.0 ms | 150,475 /s; max 3,247 us; 0 over 500 ms; lock wait max 0.0 ms | 157,183 /s; max 3,386 us; 0 over 500 ms; lock wait max 0.0 ms |
| hot-4c-relaxed | NEW | 45,128 /s; max 1,000,885 us; 2 over 500 ms; lock wait max 1,000.6 ms | 44,807 /s; max 1,001,794 us; 1 over 500 ms; lock wait max 1,000.5 ms | 161,126 /s; max 7,412 us; 0 over 500 ms; lock wait max 0.0 ms | 45,508 /s; max 1,002,362 us; 2 over 500 ms; lock wait max 1,000.9 ms | 175,313 /s; max 1,558 us; 0 over 500 ms; lock wait max 0.1 ms |
| hot-8c-relaxed | OLD | 146,105 /s; max 3,898 us; 0 over 500 ms; lock wait max 0.2 ms | 161,005 /s; max 3,552 us; 0 over 500 ms; lock wait max 0.1 ms | 153,965 /s; max 3,564 us; 0 over 500 ms; lock wait max 0.1 ms | 148,242 /s; max 3,679 us; 0 over 500 ms; lock wait max 0.0 ms | 149,719 /s; max 16,290 us; 0 over 500 ms; lock wait max 0.0 ms |
| hot-8c-relaxed | NEW | 29,010 /s; max 1,002,056 us; 7 over 500 ms; lock wait max 1,000.8 ms | 53,246 /s; max 1,001,689 us; 3 over 500 ms; lock wait max 1,000.4 ms | 52,532 /s; max 1,002,236 us; 4 over 500 ms; lock wait max 1,001.0 ms | 29,064 /s; max 1,002,479 us; 6 over 500 ms; lock wait max 1,001.0 ms | 28,987 /s; max 1,002,154 us; 5 over 500 ms; lock wait max 1,001.0 ms |
| hot-4c-group | OLD | 16,082 /s; max 9,994 us; 0 over 500 ms; lock wait max 0.0 ms | 16,194 /s; max 11,535 us; 0 over 500 ms; lock wait max 0.0 ms | 15,960 /s; max 6,199 us; 0 over 500 ms; lock wait max 0.1 ms | 16,031 /s; max 9,083 us; 0 over 500 ms; lock wait max 0.0 ms | 5,985 /s; max 26,623 us; 0 over 500 ms; lock wait max 0.1 ms |
| hot-4c-group | NEW | 16,145 /s; max 7,597 us; 0 over 500 ms; lock wait max 0.0 ms | 13,021 /s; max 1,003,709 us; 2 over 500 ms; lock wait max 1,001.8 ms | 15,933 /s; max 7,261 us; 0 over 500 ms; lock wait max 0.1 ms | 5,158 /s; max 1,004,877 us; 2 over 500 ms; lock wait max 1,000.4 ms | 5,489 /s; max 1,004,197 us; 3 over 500 ms; lock wait max 1,001.1 ms |

How to read it. `app.lock_wait` is the engine's own wait event, and its
longest wait is 1,000.1 to 1,001.8 ms in every stalled NEW run: the lock
family's fault net (`lock_wait_fault_net_ms`, 1 s), not a contention
time (OLD's longest lock wait in 15 runs is 0.2 ms). Each stalled operation
is one client's `UPDATE` that took about a second and then completed (the
run's final `v` equals its completed increments, so nothing was lost or
doubled; **a liveness defect, not a quiet-wrong one**). Throughput falls
because a client that waits 1 s offers no load for that second (a quarter of
the clients at four, an eighth at eight): at 8 clients every run stalls
3 to 7 operations, so every run takes about 1.2 to 1.4 s against OLD's
0.4 s. The two modes at four cores are by rank unambiguous: NEW's three
stalled rounds (44,807 to 45,508 /s) are below every OLD round (150,475 to
163,542 /s), and its two clean rounds (161,126, 175,313 /s) are inside or
above them; at eight cores all five NEW rounds (28,987 to 53,246 /s) are
below every OLD round (146,105 to 161,005 /s). The server CPU per statement
does not move (8.35 to 8.08 us at four cores, 21.7 to 13.1 us at eight,
the latter because OLD's immediate retries are statements the server also
ran): the cost is idle waiting, not work.

**Where it comes from: EN-S2, not EN-S1.** The same cells on the
S1-only commit (`91f29cea8`) and on S1 + S2 (`20291efdd`, the commit before
the review's changes), 5 rounds, the S1-only binary in the OLD column:

| cell | arm | rounds | ops | p0 us | p25 us | p50 us | p95 us | p99 us | mean us | tps | srv CPU us/op | refused (of attempts) | verify | spread tps | spread srv CPU |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| hot-4c-relaxed | OLD | 5 | 60000 | 16.2 | 18.7 | 19.1 | 43.7 | 82.9 | 23.9 | 157,087 | 8.68 | 30886 of 330886 | ok | 6% | 12% |
| hot-4c-relaxed | NEW | 5 | 60000 | 15.8 | 18.3 | 18.9 | 27.0 | 64.7 | 38.6 | 45,224 | 8.78 | 131 of 300131 | ok | 3% | 14% |
| hot-8c-relaxed | OLD | 5 | 64000 | 16.5 | 20.8 | 33.1 | 133.8 | 243.6 | 51.4 | 151,057 | 22.36 | 224466 of 544466 | ok | 3% | 22% |
| hot-8c-relaxed | NEW | 5 | 64000 | 16.1 | 18.8 | 19.2 | 44.6 | 96.9 | 102.5 | 29,051 | 12.72 | 1620 of 321620 | ok | 83% | 20% |

| cell | OLD tps | NEW tps | NEW/OLD tps | spread OLD / NEW | OLD CPU/op | NEW CPU/op | NEW/OLD CPU | CPU spread OLD / NEW | OLD p50 | NEW p50 | OLD p99 | NEW p99 | verdict (tps) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| hot-4c-relaxed | 157,087 /s | 45,224 /s | 0.288 (-71.2%) | 6% / 3% | 8.68 us | 8.78 us | 1.012 | 12% / 14% | 19.1 us | 18.9 us | 82.9 us | 64.7 us | NEW SLOWER |
| hot-8c-relaxed | 151,057 /s | 29,051 /s | 0.192 (-80.8%) | 3% / 83% | 22.36 us | 12.72 us | 0.569 | 22% / 20% | 33.1 us | 19.2 us | 243.6 us | 96.9 us | inside the spread |

S1 alone: 10 of 10 runs clean (0 operations over 500 ms, longest lock wait
0 ms, 157,087 and 151,057 /s). S1 + S2: 10 of 10 stall (1,000 to 1,001 ms
lock wait, 1 to 7 operations over 500 ms a run, 45,224 and 29,051 /s). The
review's changes at `02acbe1f2` do not remove it (the table above: 3 of 5, 5 of 5 and 3 of 5 runs).
`[assumed, unverified]` the mechanism: the re-run takes the row's claim
through the lock table and, finding an undecided holder on another core,
parks; the holder's decide does not wake that waiter, which then returns at
the fault net. The check is a trace of the waiter's park and wake in
`lock_table`, or the same cell with the claim-first path off. `txn.md`
§5's EN-S2 paragraph describes the re-run as one that waits for nothing ("the
row's writer has decided, so nothing is waited for"); a four-client hot row
is a case where the claim meets another writer's undecided claim
(`[assumed]`: the cell shows that a wait happens and how long it lasts, not
why the decide's wake does not reach it).

## The price on the paths that are not contended

Every cell of the matrix, OLD against NEW, `cores` and `durability` named in
the cell (`group` durability multi-core cells are bimodal in both arms and are
read in the next section). Latencies in microseconds, rate in operations a
second, server CPU in microseconds a statement (the sum over every thread of the
server, `/proc/<pid>/task/*/schedstat`).

| cell | arm | rounds | ops | p0 us | p25 us | p50 us | p95 us | p99 us | mean us | tps | srv CPU us/op | refused (of attempts) | verify | spread tps | spread srv CPU |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| select-1c-200 | OLD | 5 | 60000 | 19.5 | 21.2 | 21.4 | 22.1 | 25.3 | 21.7 | 44,674 | 5.58 | 0 of 300000 | ok | 2% | 3% |
| select-1c-200 | NEW | 5 | 60000 | 19.6 | 21.2 | 21.3 | 22.1 | 25.0 | 21.8 | 44,495 | 5.69 | 0 of 300000 | ok | 1% | 4% |
| select-1c-1000 | OLD | 5 | 60000 | 19.4 | 21.0 | 21.2 | 21.9 | 25.7 | 21.7 | 44,660 | 5.67 | 0 of 300000 | ok | 3% | 2% |
| select-1c-1000 | NEW | 5 | 60000 | 19.5 | 21.1 | 21.3 | 22.0 | 25.3 | 21.7 | 44,594 | 5.74 | 0 of 300000 | ok | 1% | 3% |
| select-1c-10000 | OLD | 5 | 60000 | 19.5 | 21.2 | 21.4 | 22.3 | 28.3 | 21.9 | 43,990 | 5.72 | 0 of 300000 | ok | 2% | 3% |
| select-1c-10000 | NEW | 5 | 60000 | 19.7 | 21.2 | 21.5 | 22.1 | 25.1 | 21.8 | 44,197 | 5.72 | 0 of 300000 | ok | 2% | 2% |
| upd-1c-200 | OLD | 5 | 40000 | 16.9 | 18.8 | 18.9 | 19.7 | 24.3 | 19.5 | 49,484 | 6.28 | 0 of 200000 | ok | 1% | 3% |
| upd-1c-200 | NEW | 5 | 40000 | 16.8 | 18.5 | 18.8 | 19.6 | 26.1 | 19.3 | 50,072 | 6.34 | 0 of 200000 | ok | 1% | 2% |
| upd-1c-1000 | OLD | 5 | 40000 | 17.0 | 18.6 | 18.9 | 19.8 | 29.7 | 19.6 | 49,421 | 6.34 | 0 of 200000 | ok | 2% | 2% |
| upd-1c-1000 | NEW | 5 | 40000 | 16.8 | 18.5 | 18.8 | 19.8 | 27.6 | 19.4 | 49,953 | 6.34 | 0 of 200000 | ok | 3% | 2% |
| upd-1c-10000 | OLD | 5 | 40000 | 16.9 | 18.6 | 18.9 | 19.7 | 27.8 | 19.3 | 49,798 | 6.34 | 0 of 200000 | ok | 2% | 4% |
| upd-1c-10000 | NEW | 5 | 40000 | 17.0 | 18.7 | 18.9 | 19.8 | 33.3 | 19.6 | 49,074 | 6.38 | 0 of 200000 | ok | 3% | 6% |
| upd-4c-relaxed | OLD | 5 | 60000 | 16.3 | 19.5 | 20.1 | 27.4 | 68.0 | 22.6 | 166,251 | 8.29 | 0 of 300000 | ok | 4% | 13% |
| upd-4c-relaxed | NEW | 5 | 60000 | 15.9 | 19.4 | 20.1 | 26.2 | 64.5 | 22.4 | 170,447 | 8.18 | 0 of 300000 | ok | 6% | 19% |
| upd-4c-group | OLD | 10 | 60000 | 139.7 | 217.0 | 220.8 | 295.2 | 455.0 | 249.4 | 15,908 | 16.12 | 0 of 600000 | ok | 65% | 204% |
| upd-4c-group | NEW | 10 | 60000 | 139.5 | 217.1 | 220.3 | 293.5 | 453.3 | 248.3 | 15,989 | 16.11 | 0 of 600000 | ok | 57% | 124% |
| hot-2c-relaxed | OLD | 5 | 30000 | 17.0 | 18.7 | 19.0 | 23.4 | 49.8 | 20.7 | 92,943 | 7.21 | 4060 of 154060 | ok | 10% | 8% |
| hot-2c-relaxed | NEW | 5 | 30000 | 17.1 | 18.9 | 19.2 | 24.1 | 40.3 | 20.5 | 95,066 | 7.16 | 3 of 150003 | ok | 7% | 19% |
| hot-4c-relaxed | OLD | 5 | 60000 | 15.8 | 18.8 | 19.2 | 43.0 | 73.0 | 23.7 | 159,233 | 8.35 | 28451 of 328451 | ok | 8% | 38% |
| hot-4c-relaxed | NEW | 5 | 60000 | 15.7 | 18.6 | 19.0 | 28.4 | 72.5 | 38.4 | 45,508 | 8.08 | 92 of 300092 | ok | 287% | 19% |
| hot-8c-relaxed | OLD | 5 | 64000 | 16.2 | 20.9 | 34.0 | 131.3 | 247.6 | 50.9 | 149,719 | 21.74 | 218181 of 538181 | ok | 10% | 33% |
| hot-8c-relaxed | NEW | 5 | 64000 | 15.8 | 18.8 | 19.2 | 45.9 | 117.3 | 104.1 | 29,064 | 13.07 | 1691 of 321691 | ok | 83% | 14% |
| hot-4c-group | OLD | 5 | 60000 | 139.1 | 218.0 | 221.2 | 292.9 | 420.2 | 248.0 | 16,031 | 16.85 | 36107 of 336107 | ok | 64% | 101% |
| hot-4c-group | NEW | 5 | 60000 | 136.6 | 217.1 | 220.2 | 296.0 | 459.1 | 275.2 | 13,021 | 17.61 | 15 of 300015 | ok | 84% | 178% |
| insert-4c-200 | OLD | 5 | 200 | 166.0 | 230.7 | 239.9 | 587.1 | 1682.0 | 336.1 | 10,807 | 60.12 | 0 of 1000 | ok | 15% | 41% |
| insert-4c-200 | NEW | 5 | 200 | 174.0 | 229.3 | 268.2 | 720.7 | 1534.4 | 341.6 | 10,723 | 57.32 | 0 of 1000 | ok | 77% | 101% |
| insert-4c-1000 | OLD | 10 | 1000 | 149.5 | 221.4 | 235.1 | 390.7 | 683.0 | 262.6 | 14,987 | 26.72 | 0 of 10000 | ok | 82% | 175% |
| insert-4c-1000 | NEW | 10 | 1000 | 153.4 | 219.0 | 232.5 | 400.6 | 715.5 | 264.4 | 14,859 | 27.46 | 0 of 10000 | ok | 83% | 217% |
| insert-4c-10000 | OLD | 5 | 10000 | 138.3 | 217.5 | 222.9 | 296.8 | 400.8 | 240.6 | 16,459 | 16.41 | 0 of 50000 | ok | 12% | 26% |
| insert-4c-10000 | NEW | 5 | 10000 | 141.9 | 217.0 | 222.0 | 295.7 | 357.5 | 239.9 | 16,468 | 13.61 | 0 of 50000 | ok | 11% | 46% |

The delta per cell (rate and server CPU of NEW against OLD, the spreads and
the verdict):

| cell | OLD tps | NEW tps | NEW/OLD tps | spread OLD / NEW | OLD CPU/op | NEW CPU/op | NEW/OLD CPU | CPU spread OLD / NEW | OLD p50 | NEW p50 | OLD p99 | NEW p99 | verdict (tps) |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| select-1c-200 | 44,674 /s | 44,495 /s | 0.996 (-0.4%) | 2% / 1% | 5.58 us | 5.69 us | 1.020 | 3% / 4% | 21.4 us | 21.3 us | 25.3 us | 25.0 us | inside the spread |
| select-1c-1000 | 44,660 /s | 44,594 /s | 0.999 (-0.1%) | 3% / 1% | 5.67 us | 5.74 us | 1.012 | 2% / 3% | 21.2 us | 21.3 us | 25.7 us | 25.3 us | inside the spread |
| select-1c-10000 | 43,990 /s | 44,197 /s | 1.005 (+0.5%) | 2% / 2% | 5.72 us | 5.72 us | 1.000 | 3% / 2% | 21.4 us | 21.5 us | 28.3 us | 25.1 us | inside the spread |
| upd-1c-200 | 49,484 /s | 50,072 /s | 1.012 (+1.2%) | 1% / 1% | 6.28 us | 6.34 us | 1.010 | 3% / 2% | 18.9 us | 18.8 us | 24.3 us | 26.1 us | inside the spread |
| upd-1c-1000 | 49,421 /s | 49,953 /s | 1.011 (+1.1%) | 2% / 3% | 6.34 us | 6.34 us | 1.000 | 2% / 2% | 18.9 us | 18.8 us | 29.7 us | 27.6 us | inside the spread |
| upd-1c-10000 | 49,798 /s | 49,074 /s | 0.985 (-1.5%) | 2% / 3% | 6.34 us | 6.38 us | 1.006 | 4% / 6% | 18.9 us | 18.9 us | 27.8 us | 33.3 us | inside the spread |
| upd-4c-relaxed | 166,251 /s | 170,447 /s | 1.025 (+2.5%) | 4% / 6% | 8.29 us | 8.18 us | 0.986 | 13% / 19% | 20.1 us | 20.1 us | 68.0 us | 64.5 us | inside the spread |
| upd-4c-group | 15,908 /s | 15,989 /s | 1.005 (+0.5%) | 65% / 57% | 16.12 us | 16.11 us | 0.999 | 204% / 124% | 220.8 us | 220.3 us | 455.0 us | 453.3 us | inside the spread |
| hot-2c-relaxed | 92,943 /s | 95,066 /s | 1.023 (+2.3%) | 10% / 7% | 7.21 us | 7.16 us | 0.994 | 8% / 19% | 19.0 us | 19.2 us | 49.8 us | 40.3 us | inside the spread |
| hot-4c-relaxed | 159,233 /s | 45,508 /s | 0.286 (-71.4%) | 8% / 287% | 8.35 us | 8.08 us | 0.968 | 38% / 19% | 19.2 us | 19.0 us | 73.0 us | 72.5 us | inside the spread |
| hot-8c-relaxed | 149,719 /s | 29,064 /s | 0.194 (-80.6%) | 10% / 83% | 21.74 us | 13.07 us | 0.601 | 33% / 14% | 34.0 us | 19.2 us | 247.6 us | 117.3 us | inside the spread |
| hot-4c-group | 16,031 /s | 13,021 /s | 0.812 (-18.8%) | 64% / 84% | 16.85 us | 17.61 us | 1.045 | 101% / 178% | 221.2 us | 220.2 us | 420.2 us | 459.1 us | inside the spread |
| insert-4c-200 | 10,807 /s | 10,723 /s | 0.992 (-0.8%) | 15% / 77% | 60.12 us | 57.32 us | 0.953 | 41% / 101% | 239.9 us | 268.2 us | 1682.0 us | 1534.4 us | inside the spread |
| insert-4c-1000 | 14,987 /s | 14,859 /s | 0.991 (-0.9%) | 82% / 83% | 26.72 us | 27.46 us | 1.028 | 175% / 217% | 235.1 us | 232.5 us | 683.0 us | 715.5 us | inside the spread |
| insert-4c-10000 | 16,459 /s | 16,468 /s | 1.001 (+0.1%) | 12% / 11% | 16.41 us | 13.61 us | 0.830 | 26% / 46% | 222.9 us | 222.0 us | 400.8 us | 357.5 us | inside the spread |

Reading it:

- **A point select and an uncontended autocommit point update are
  unchanged.** Server CPU a statement NEW/OLD: select 1.020, 1.012, 1.000
  at 200, 1,000, 10,000 rows (spreads 2 to 4 %), update 1.010, 1.000,
  1.006 (2 to 6 %); p0 to p99 equal within the p99's own noise
  (23 to 33 us). **The re-run's check on the conflict path of an
  uncontended update costs at most the 1.0 % the spread can hide**, and the
  fences are inside the same figure. Rows scale: none of the three sizes
  differ by more than the spread, which is the evidence a point lookup
  does not scale with rows.
- **Four-core uncontended updates**: `upd-4c-relaxed` 166,251 to 170,447 /s
  (+2.5 %, spreads 4 % and 6 %), CPU 0.986 (spreads 13 % and 19 %).
- **`insert-4c-200`** (200 inserts, 50 a client: about 20 ms of work) has a 77 % spread in NEW
  from one round with a 22.9 ms p99 (first pass): a fixed-cost cell, 20 ms of work, with
  no resolvable delta.

### Where the time goes (rule 3)

A statement's latency is client round trip, execution and, at `group`,
the commit's wait for the log. `sys.wait_stats` after each run, median
over rounds of each event's total over every core, divided by the
operations:

| cell | arm | client mean per op | commit.wal_flush per op | app.lock_wait per op | sched.run_queue per op | idle.* per op (all cores; not a statement's wait) |
|---|---|---|---|---|---|---|
| select-1c-1000 | OLD | 21.7 us | 0.01 us | 0.00 us | 0.07 us | 0.0 us |
| select-1c-1000 | NEW | 21.7 us | 0.01 us | 0.00 us | 0.07 us | 0.0 us |
| upd-1c-1000 | OLD | 19.6 us | 0.00 us | 0.00 us | 0.06 us | 0.0 us |
| upd-1c-1000 | NEW | 19.4 us | 0.00 us | 0.00 us | 0.06 us | 0.0 us |
| upd-4c-relaxed | OLD | 22.6 us | 0.00 us | 0.00 us | 0.16 us | 42.2 us |
| upd-4c-relaxed | NEW | 22.4 us | 0.00 us | 0.00 us | 0.13 us | 67.0 us |
| upd-4c-group | OLD | 249.4 us | 214.73 us | 0.00 us | 0.35 us | 0.0 us |
| upd-4c-group | NEW | 248.3 us | 213.52 us | 0.00 us | 0.31 us | 0.0 us |
| insert-4c-1000 | OLD | 262.6 us | 210.56 us | 0.00 us | 3.43 us | 0.0 us |
| insert-4c-1000 | NEW | 264.4 us | 216.54 us | 0.00 us | 3.53 us | 0.0 us |
| hot-4c-relaxed | OLD | 23.7 us | 0.00 us | 0.00 us | 0.12 us | 40.5 us |
| hot-4c-relaxed | NEW | 38.4 us | 0.00 us | 16.69 us | 0.11 us | 21.0 us |
| hot-8c-relaxed | OLD | 50.9 us | 0.00 us | 0.13 us | 0.71 us | 83.3 us |
| hot-8c-relaxed | NEW | 104.1 us | 0.00 us | 78.29 us | 1.04 us | 86.8 us |

At `group` the commit's log flush is **214 of 249 us** of an `upd-4c-group`
statement and 211 to 217 of 263 us of an insert, in both arms equally; at
`relaxed` and on a select no wait is in the statement beyond 0.1 us of
run-queue wait. **`app.lock_wait` is the one event that moves with EN: 0.00 to
16.7 us a statement at four cores and 0.13 to 78.3 us at eight**, which is
the finding above. The client's socket round trip is the remainder (the
`sys.wait_stats` has no event for it; unmeasured separately, the harness's
18.9 us p50 an update is round trip plus 6.3 us of server CPU, so the
round trip is about 12 us). `app.lock_conflict` counts but carries no time. No
statement-execution wait event exists; it is the remainder.

## Durability at the extreme: the 10 ms slow mode is still there

EN-S1's premise is that a lost cross-core kick costs a 10 ms idle block
(`known-gaps.md`), which at `group` shows as a slow mode. The `group` cells
at four cores are bimodal in both arms: a round either runs at about 16,000 /s
with a p99 of 400 us or at 4,000 to 8,000 /s with a p99 of 11 to 14 ms.
Ten rounds each in the second pass (and five in the first pass, in
`out/`, whose rounds are pooled below):

**Group-durability slow mode, ten rounds** (throughput in thousands /s; operations over 10 ms in brackets)

| cell | arm | slow rounds (over 20 operations over 10 ms) | rounds |
|---|---|---|---|
| upd-4c-group | OLD | 1 of 10 | 15.8k (1), 16.2k (0), 15.8k (0), 5.8k (1964), 15.9k (0), 16.0k (2), 15.8k (4), 16.1k (0), 15.9k (2), 16.2k (0) |
| upd-4c-group | NEW | 2 of 10 | 16.4k (4), 16.1k (0), 16.3k (3), 8.2k (48), 16.4k (0), 15.8k (0), 7.3k (1124), 15.9k (2), 16.4k (0), 15.9k (4) |
| insert-4c-1000 | OLD | 3 of 10 | 16.2k (0), 4.6k (35), 15.0k (0), 14.2k (0), 16.3k (0), 5.0k (31), 15.0k (0), 15.3k (0), 4.0k (35), 15.3k (0) |
| insert-4c-1000 | NEW | 3 of 10 | 15.6k (0), 4.7k (32), 15.1k (0), 14.9k (0), 14.8k (0), 3.3k (40), 14.1k (0), 15.5k (0), 4.5k (35), 15.3k (0) |

Slow rounds (a round whose p99 is over 5 ms), both passes pooled:

| cell | OLD slow rounds | NEW slow rounds | Fisher exact p (two-sided) |
|---|---|---|---|
| upd-4c-group | 3 of 15 | 5 of 15 | 0.68 |
| insert-4c-1000 | 3 of 15 | 4 of 15 | 1.00 |
| both | 6 of 30 | 9 of 30 | 0.55 |

**The difference is not resolvable, and the slow mode is not removed by
S1**: NEW has it in 9 of 30 `group` rounds, OLD in 6 of 30 (Fisher's exact
test p = 0.55). Either the slow mode this cell finds is not the lost kick S1
closes, or S1 closes it only where the cell does not reach; `[unverified]`,
and the method is EN-S0's `kicks_skipped` read against the stall on the same
run (this run read `sys.meta`'s `sched` section, idle blocks and wakes, after
each run, and it is in each JSON; `kicks_skipped` itself was not read). **EN-R1's
server-side goal (a `group` commit that no longer pays a lost kick) has no
data point in its favour in this run.**

## Scenario 2 and scenario 5, EF-S1's drivers

`tools/eqbench`, `cores = 1`, `group` (and `strict` for the one-booker
cell and scenario 5), 5 rounds for scenario 2. The harness is
single-core, so it prices S1's RMWs where there is no peer (the sleep path's
fence only) and S2's check on the conflict path of `booking`'s writes. Phases of fewer
than 50 operations are omitted by the table builder (none here). All
`checks` passed in all 30 runs.

| cell | phase | arm | rounds | ops | p0 us | p25 us | p50 us | p95 us | p99 us | mean us | rate /s (derived) | srv CPU us/op | spread mean | spread CPU |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| s2-four-bookers-kds-group | booking | OLD | 5 | 3160 | 95.0 | 772.4 | 902.3 | 1302.5 | 1727.9 | 904.6 | 1,105 | 97.4 | 87% | 38% |
| s2-four-bookers-kds-group | booking | NEW | 5 | 3161 | 98.0 | 779.5 | 910.3 | 1298.1 | 1665.6 | 907.3 | 1,102 | 99.8 | 91% | 19% |
| s2-four-bookers-kds-group | customer-statement | OLD | 5 | 50 | 184.1 | 188.1 | 191.4 | 322.6 | 487.6 | 231.9 | 4,312 | 184.4 | 25% | 14% |
| s2-four-bookers-kds-group | customer-statement | NEW | 5 | 50 | 186.6 | 190.0 | 193.7 | 306.9 | 384.1 | 213.5 | 4,685 | 179.2 | 14% | 9% |
| s2-four-bookers-kds-group | manifest-scan | OLD | 5 | 100 | 15.2 | 16.8 | 17.9 | 50.3 | 171.7 | 26.6 | 37,613 | 10.3 | 40% | 3% |
| s2-four-bookers-kds-group | manifest-scan | NEW | 5 | 100 | 16.1 | 17.7 | 18.9 | 25.1 | 26.5 | 20.7 | 48,399 | 10.6 | 65% | 4% |
| s2-four-bookers-kds-group | voyage-rollup | OLD | 5 | 100 | 14.3 | 15.4 | 15.8 | 33.0 | 33.6 | 17.9 | 55,767 | 9.1 | 62% | 4% |
| s2-four-bookers-kds-group | voyage-rollup | NEW | 5 | 100 | 14.7 | 15.9 | 16.5 | 34.6 | 129.9 | 21.6 | 46,244 | 9.4 | 25% | 4% |
| s2-one-booker-kds-group | booking | OLD | 5 | 3116 | 73.4 | 312.7 | 325.8 | 361.4 | 510.9 | 323.5 | 3,091 | 114.2 | 58% | 4% |
| s2-one-booker-kds-group | booking | NEW | 5 | 3116 | 76.6 | 316.3 | 330.2 | 360.7 | 428.4 | 324.1 | 3,086 | 113.9 | 19% | 4% |
| s2-one-booker-kds-group | customer-statement | OLD | 5 | 50 | 185.3 | 188.7 | 191.5 | 314.0 | 342.6 | 202.8 | 4,930 | 185.8 | 31% | 19% |
| s2-one-booker-kds-group | customer-statement | NEW | 5 | 50 | 181.4 | 186.0 | 188.6 | 281.8 | 315.9 | 205.0 | 4,879 | 178.1 | 15% | 3% |
| s2-one-booker-kds-group | manifest-scan | OLD | 5 | 100 | 14.4 | 16.4 | 17.2 | 40.4 | 165.1 | 22.9 | 43,726 | 10.3 | 48% | 8% |
| s2-one-booker-kds-group | manifest-scan | NEW | 5 | 100 | 14.5 | 16.5 | 17.2 | 129.0 | 163.4 | 26.3 | 37,969 | 10.3 | 47% | 3% |
| s2-one-booker-kds-group | voyage-rollup | OLD | 5 | 100 | 13.5 | 15.0 | 15.5 | 128.1 | 174.2 | 25.8 | 38,786 | 8.9 | 13% | 1% |
| s2-one-booker-kds-group | voyage-rollup | NEW | 5 | 100 | 13.6 | 15.1 | 15.6 | 115.1 | 162.2 | 23.3 | 42,936 | 9.0 | 57% | 2% |
| s2-one-booker-kds-strict | booking | OLD | 5 | 3116 | 73.4 | 311.7 | 324.6 | 358.0 | 444.4 | 322.0 | 3,105 | 112.9 | 10% | 3% |
| s2-one-booker-kds-strict | booking | NEW | 5 | 3116 | 74.1 | 315.5 | 328.1 | 367.4 | 428.4 | 324.3 | 3,083 | 114.3 | 2% | 2% |
| s2-one-booker-kds-strict | customer-statement | OLD | 5 | 50 | 184.2 | 186.2 | 189.7 | 293.1 | 319.9 | 199.6 | 5,010 | 177.8 | 19% | 4% |
| s2-one-booker-kds-strict | customer-statement | NEW | 5 | 50 | 181.4 | 185.4 | 188.3 | 294.6 | 364.7 | 205.5 | 4,866 | 178.8 | 14% | 2% |
| s2-one-booker-kds-strict | manifest-scan | OLD | 5 | 100 | 14.2 | 16.3 | 17.0 | 26.6 | 170.0 | 23.0 | 43,420 | 10.3 | 80% | 98% |
| s2-one-booker-kds-strict | manifest-scan | NEW | 5 | 100 | 13.7 | 16.3 | 17.2 | 21.3 | 34.7 | 17.9 | 55,864 | 10.5 | 52% | 4% |
| s2-one-booker-kds-strict | voyage-rollup | OLD | 5 | 100 | 13.6 | 14.9 | 15.6 | 18.4 | 23.4 | 16.2 | 61,799 | 9.0 | 67% | 2% |
| s2-one-booker-kds-strict | voyage-rollup | NEW | 5 | 100 | 13.6 | 14.8 | 15.4 | 110.9 | 170.1 | 24.4 | 41,046 | 9.1 | 63% | 3% |

| cell | phase | OLD mean | NEW mean | NEW/OLD mean | spread OLD / NEW | OLD CPU/op | NEW CPU/op | NEW/OLD CPU | verdict |
|---|---|---|---|---|---|---|---|---|---|
| s2-four-bookers-kds-group | booking | 904.6 us | 907.3 us | 1.003 (+0.3%) | 87% / 91% | 97.4 us | 99.8 us | 1.025 | inside the spread |
| s2-four-bookers-kds-group | customer-statement | 231.9 us | 213.5 us | 0.920 (-8.0%) | 25% / 14% | 184.4 us | 179.2 us | 0.972 | inside the spread |
| s2-four-bookers-kds-group | manifest-scan | 26.6 us | 20.7 us | 0.777 (-22.3%) | 40% / 65% | 10.3 us | 10.6 us | 1.031 | inside the spread |
| s2-four-bookers-kds-group | voyage-rollup | 17.9 us | 21.6 us | 1.206 (+20.6%) | 62% / 25% | 9.1 us | 9.4 us | 1.040 | inside the spread |
| s2-one-booker-kds-group | booking | 323.5 us | 324.1 us | 1.002 (+0.2%) | 58% / 19% | 114.2 us | 113.9 us | 0.997 | inside the spread |
| s2-one-booker-kds-group | customer-statement | 202.8 us | 205.0 us | 1.010 (+1.0%) | 31% / 15% | 185.8 us | 178.1 us | 0.959 | inside the spread |
| s2-one-booker-kds-group | manifest-scan | 22.9 us | 26.3 us | 1.152 (+15.2%) | 48% / 47% | 10.3 us | 10.3 us | 1.008 | inside the spread |
| s2-one-booker-kds-group | voyage-rollup | 25.8 us | 23.3 us | 0.903 (-9.7%) | 13% / 57% | 8.9 us | 9.0 us | 1.011 | inside the spread |
| s2-one-booker-kds-strict | booking | 322.0 us | 324.3 us | 1.007 (+0.7%) | 10% / 2% | 112.9 us | 114.3 us | 1.012 | inside the spread |
| s2-one-booker-kds-strict | customer-statement | 199.6 us | 205.5 us | 1.030 (+3.0%) | 19% / 14% | 177.8 us | 178.8 us | 1.006 | inside the spread |
| s2-one-booker-kds-strict | manifest-scan | 23.0 us | 17.9 us | 0.777 (-22.3%) | 80% / 52% | 10.3 us | 10.5 us | 1.022 | inside the spread |
| s2-one-booker-kds-strict | voyage-rollup | 16.2 us | 24.4 us | 1.506 (+50.6%) | 67% / 63% | 9.0 us | 9.1 us | 1.016 | inside the spread |

Scenario 2: **no phase is resolvably slower** and none resolvably faster (every verdict
inside the spread, which is up to 91 % on the 100-operation phases whose p95 and p99 are one
150 us outlier), server CPU a statement NEW/OLD 0.96 to 1.04 in all twelve
rows. The `booking` phase, the one with the hot-row writes of this scenario:
323.5 to 324.1 us (one booker, `group`), 322.0 to 324.3 us (`strict`), 904.6 to
907.3 us (four bookers), CPU 0.997 to 1.025.

Scenario 5, **2 rounds, 20 s mixes** (so ±5 % is unresolved):

| cell | phase | arm | rounds | ops | p0 us | p25 us | p50 us | p95 us | p99 us | mean us | rate /s (derived) | srv CPU us/op | spread mean | spread CPU |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| s5-four-terminals-kds-group | delivery | OLD | 2 | 300 | 1365.6 | 1391.4 | 1402.0 | 3658.7 | 9047.4 | 1788.0 | 559 | 571.3 | 3% | 0% |
| s5-four-terminals-kds-group | delivery | NEW | 2 | 300 | 1355.7 | 1389.5 | 1402.1 | 2068.7 | 6535.2 | 1595.9 | 627 | 568.2 | 11% | 0% |
| s5-four-terminals-kds-group | mix | OLD | 2 | 32464 | 88.4 | 805.9 | 1642.0 | 4844.7 | 7855.8 | 2272.3 | 440 | 213.2 | 17% | 2% |
| s5-four-terminals-kds-group | mix | NEW | 2 | 33149 | 88.7 | 806.2 | 1675.1 | 5230.2 | 13801.3 | 2362.5 | 423 | 215.6 | 8% | 2% |
| s5-four-terminals-kds-group | new-order | OLD | 2 | 300 | 400.5 | 884.1 | 1056.3 | 1494.1 | 7020.8 | 1180.9 | 847 | 388.6 | 18% | 3% |
| s5-four-terminals-kds-group | new-order | NEW | 2 | 300 | 412.8 | 892.7 | 1066.3 | 1506.5 | 3089.2 | 1110.7 | 900 | 384.2 | 0% | 1% |
| s5-four-terminals-kds-group | order-status | OLD | 2 | 300 | 59.9 | 64.5 | 69.2 | 76.0 | 104.1 | 71.3 | 14,035 | 31.4 | 6% | 0% |
| s5-four-terminals-kds-group | order-status | NEW | 2 | 300 | 59.5 | 63.8 | 68.4 | 75.4 | 77.7 | 70.2 | 14,249 | 31.6 | 3% | 3% |
| s5-four-terminals-kds-group | payment | OLD | 2 | 300 | 436.6 | 454.2 | 469.8 | 718.6 | 8835.4 | 658.5 | 1,519 | 75.1 | 5% | 7% |
| s5-four-terminals-kds-group | payment | NEW | 2 | 300 | 438.3 | 449.2 | 458.3 | 668.4 | 1547.4 | 507.1 | 1,972 | 67.5 | 5% | 2% |
| s5-four-terminals-kds-group | stock-level | OLD | 2 | 300 | 100.0 | 107.2 | 109.9 | 119.5 | 176.1 | 113.6 | 8,802 | 84.2 | 0% | 3% |
| s5-four-terminals-kds-group | stock-level | NEW | 2 | 300 | 96.3 | 103.4 | 105.8 | 111.1 | 147.0 | 107.3 | 9,315 | 80.7 | 2% | 0% |
| s5-four-terminals-kds-strict | delivery | OLD | 2 | 300 | 1341.6 | 1371.8 | 1391.3 | 1625.2 | 3296.6 | 1460.1 | 685 | 561.7 | 0% | 0% |
| s5-four-terminals-kds-strict | delivery | NEW | 2 | 300 | 1359.8 | 1400.3 | 1415.5 | 2001.6 | 3289.7 | 1520.4 | 658 | 569.8 | 1% | 0% |
| s5-four-terminals-kds-strict | mix | OLD | 2 | 36906 | 81.2 | 700.3 | 1493.7 | 5386.5 | 7535.2 | 2136.7 | 468 | 211.4 | 3% | 0% |
| s5-four-terminals-kds-strict | mix | NEW | 2 | 39090 | 79.7 | 697.1 | 1480.0 | 5302.0 | 7336.8 | 2062.2 | 485 | 211.6 | 2% | 0% |
| s5-four-terminals-kds-strict | new-order | OLD | 2 | 300 | 415.7 | 893.8 | 1069.9 | 1372.3 | 2797.5 | 1100.7 | 909 | 385.0 | 2% | 1% |
| s5-four-terminals-kds-strict | new-order | NEW | 2 | 300 | 413.9 | 897.9 | 1085.4 | 1695.3 | 4704.7 | 1161.8 | 861 | 389.1 | 5% | 0% |
| s5-four-terminals-kds-strict | order-status | OLD | 2 | 300 | 60.3 | 63.5 | 64.5 | 74.8 | 163.2 | 69.1 | 14,468 | 31.2 | 5% | 0% |
| s5-four-terminals-kds-strict | order-status | NEW | 2 | 300 | 59.5 | 68.9 | 70.6 | 74.7 | 80.6 | 70.5 | 14,175 | 32.1 | 15% | 5% |
| s5-four-terminals-kds-strict | payment | OLD | 2 | 300 | 434.5 | 452.4 | 461.0 | 573.0 | 2037.2 | 518.1 | 1,930 | 70.0 | 7% | 7% |
| s5-four-terminals-kds-strict | payment | NEW | 2 | 300 | 440.7 | 460.5 | 470.7 | 712.8 | 2179.6 | 529.9 | 1,887 | 71.6 | 0% | 9% |
| s5-four-terminals-kds-strict | stock-level | OLD | 2 | 300 | 98.4 | 105.7 | 107.9 | 115.8 | 140.4 | 110.4 | 9,061 | 82.5 | 3% | 2% |
| s5-four-terminals-kds-strict | stock-level | NEW | 2 | 300 | 101.3 | 108.3 | 110.7 | 116.5 | 150.2 | 113.2 | 8,834 | 84.8 | 4% | 0% |
| s5-one-terminal-kds-group | delivery | OLD | 2 | 300 | 1335.3 | 1380.9 | 1400.0 | 1826.8 | 2711.2 | 1463.8 | 683 | 569.8 | 6% | 2% |
| s5-one-terminal-kds-group | delivery | NEW | 2 | 300 | 1352.0 | 1404.2 | 1432.0 | 3119.1 | 13913.8 | 1868.1 | 535 | 597.9 | 41% | 9% |
| s5-one-terminal-kds-group | mix | OLD | 2 | 27402 | 64.3 | 339.3 | 559.2 | 1357.3 | 2077.7 | 714.9 | 1,399 | 238.3 | 4% | 1% |
| s5-one-terminal-kds-group | mix | NEW | 2 | 28206 | 63.5 | 343.7 | 566.9 | 1373.7 | 2340.6 | 706.7 | 1,415 | 241.0 | 1% | 0% |
| s5-one-terminal-kds-group | new-order | OLD | 2 | 300 | 400.2 | 870.8 | 1035.6 | 1338.0 | 2296.7 | 1052.3 | 950 | 384.5 | 4% | 1% |
| s5-one-terminal-kds-group | new-order | NEW | 2 | 300 | 431.5 | 921.1 | 1099.9 | 1598.9 | 14410.4 | 1376.3 | 727 | 401.7 | 3% | 4% |
| s5-one-terminal-kds-group | order-status | OLD | 2 | 300 | 61.1 | 64.4 | 66.2 | 91.2 | 102.0 | 73.8 | 13,553 | 31.6 | 15% | 5% |
| s5-one-terminal-kds-group | order-status | NEW | 2 | 300 | 59.3 | 65.4 | 68.4 | 73.5 | 224.5 | 73.1 | 13,688 | 31.7 | 9% | 2% |
| s5-one-terminal-kds-group | payment | OLD | 2 | 300 | 442.5 | 455.7 | 462.8 | 805.9 | 1823.3 | 529.2 | 1,890 | 106.9 | 7% | 72% |
| s5-one-terminal-kds-group | payment | NEW | 2 | 300 | 442.9 | 467.7 | 480.4 | 694.0 | 8263.1 | 680.5 | 1,469 | 80.8 | 2% | 9% |
| s5-one-terminal-kds-group | stock-level | OLD | 2 | 300 | 99.9 | 106.9 | 109.6 | 119.8 | 173.2 | 112.5 | 8,890 | 83.6 | 1% | 3% |
| s5-one-terminal-kds-group | stock-level | NEW | 2 | 300 | 98.6 | 106.6 | 109.6 | 122.7 | 305.5 | 115.4 | 8,663 | 82.2 | 7% | 1% |
| s5-one-terminal-kds-strict | delivery | OLD | 2 | 300 | 1335.5 | 1377.1 | 1396.0 | 2241.7 | 7814.9 | 1641.7 | 609 | 563.6 | 14% | 1% |
| s5-one-terminal-kds-strict | delivery | NEW | 2 | 300 | 1348.8 | 1382.6 | 1391.7 | 1663.1 | 2743.3 | 1449.9 | 690 | 571.6 | 4% | 1% |
| s5-one-terminal-kds-strict | mix | OLD | 2 | 23200 | 65.0 | 319.4 | 563.4 | 1363.2 | 6845.5 | 777.4 | 1,286 | 239.7 | 22% | 2% |
| s5-one-terminal-kds-strict | mix | NEW | 2 | 24218 | 65.1 | 318.9 | 561.3 | 1350.1 | 2435.7 | 759.7 | 1,316 | 239.5 | 17% | 1% |
| s5-one-terminal-kds-strict | new-order | OLD | 2 | 300 | 415.5 | 893.2 | 1066.4 | 1723.6 | 7417.4 | 1208.4 | 828 | 386.1 | 16% | 2% |
| s5-one-terminal-kds-strict | new-order | NEW | 2 | 300 | 416.5 | 885.1 | 1043.8 | 1363.0 | 2232.9 | 1067.7 | 937 | 389.7 | 6% | 2% |
| s5-one-terminal-kds-strict | order-status | OLD | 2 | 300 | 59.1 | 62.0 | 64.6 | 86.2 | 162.7 | 73.7 | 13,574 | 31.3 | 17% | 3% |
| s5-one-terminal-kds-strict | order-status | NEW | 2 | 300 | 60.0 | 64.6 | 66.7 | 86.2 | 156.6 | 70.9 | 14,096 | 32.6 | 1% | 5% |
| s5-one-terminal-kds-strict | payment | OLD | 2 | 300 | 433.7 | 454.3 | 463.8 | 747.9 | 6254.5 | 597.4 | 1,674 | 68.7 | 24% | 5% |
| s5-one-terminal-kds-strict | payment | NEW | 2 | 300 | 428.1 | 445.1 | 454.6 | 837.7 | 1516.3 | 518.5 | 1,928 | 109.5 | 4% | 57% |
| s5-one-terminal-kds-strict | stock-level | OLD | 2 | 300 | 96.4 | 104.2 | 107.2 | 118.3 | 195.2 | 109.9 | 9,098 | 82.2 | 2% | 1% |
| s5-one-terminal-kds-strict | stock-level | NEW | 2 | 300 | 98.9 | 105.7 | 108.4 | 116.1 | 238.1 | 112.1 | 8,918 | 82.6 | 3% | 3% |

| cell | phase | OLD mean | NEW mean | NEW/OLD mean | spread OLD / NEW | OLD CPU/op | NEW CPU/op | NEW/OLD CPU | verdict |
|---|---|---|---|---|---|---|---|---|---|
| s5-four-terminals-kds-group | delivery | 1788.0 us | 1595.9 us | 0.893 (-10.7%) | 3% / 11% | 571.3 us | 568.2 us | 0.995 | NEW faster |
| s5-four-terminals-kds-group | mix | 2272.3 us | 2362.5 us | 1.040 (+4.0%) | 17% / 8% | 213.2 us | 215.6 us | 1.011 | inside the spread |
| s5-four-terminals-kds-group | new-order | 1180.9 us | 1110.7 us | 0.941 (-5.9%) | 18% / 0% | 388.6 us | 384.2 us | 0.989 | inside the spread |
| s5-four-terminals-kds-group | order-status | 71.3 us | 70.2 us | 0.985 (-1.5%) | 6% / 3% | 31.4 us | 31.6 us | 1.007 | inside the spread |
| s5-four-terminals-kds-group | payment | 658.5 us | 507.1 us | 0.770 (-23.0%) | 5% / 5% | 75.1 us | 67.5 us | 0.899 | NEW faster |
| s5-four-terminals-kds-group | stock-level | 113.6 us | 107.3 us | 0.945 (-5.5%) | 0% / 2% | 84.2 us | 80.7 us | 0.958 | NEW faster |
| s5-four-terminals-kds-strict | delivery | 1460.1 us | 1520.4 us | 1.041 (+4.1%) | 0% / 1% | 561.7 us | 569.8 us | 1.015 | NEW SLOWER |
| s5-four-terminals-kds-strict | mix | 2136.7 us | 2062.2 us | 0.965 (-3.5%) | 3% / 2% | 211.4 us | 211.6 us | 1.001 | NEW faster |
| s5-four-terminals-kds-strict | new-order | 1100.7 us | 1161.8 us | 1.056 (+5.6%) | 2% / 5% | 385.0 us | 389.1 us | 1.011 | NEW SLOWER |
| s5-four-terminals-kds-strict | order-status | 69.1 us | 70.5 us | 1.021 (+2.1%) | 5% / 15% | 31.2 us | 32.1 us | 1.029 | inside the spread |
| s5-four-terminals-kds-strict | payment | 518.1 us | 529.9 us | 1.023 (+2.3%) | 7% / 0% | 70.0 us | 71.6 us | 1.022 | inside the spread |
| s5-four-terminals-kds-strict | stock-level | 110.4 us | 113.2 us | 1.026 (+2.6%) | 3% / 4% | 82.5 us | 84.8 us | 1.027 | inside the spread |
| s5-one-terminal-kds-group | delivery | 1463.8 us | 1868.1 us | 1.276 (+27.6%) | 6% / 41% | 569.8 us | 597.9 us | 1.049 | inside the spread |
| s5-one-terminal-kds-group | mix | 714.9 us | 706.7 us | 0.989 (-1.1%) | 4% / 1% | 238.3 us | 241.0 us | 1.012 | inside the spread |
| s5-one-terminal-kds-group | new-order | 1052.3 us | 1376.3 us | 1.308 (+30.8%) | 4% / 3% | 384.5 us | 401.7 us | 1.045 | NEW SLOWER |
| s5-one-terminal-kds-group | order-status | 73.8 us | 73.1 us | 0.990 (-1.0%) | 15% / 9% | 31.6 us | 31.7 us | 1.003 | inside the spread |
| s5-one-terminal-kds-group | payment | 529.2 us | 680.5 us | 1.286 (+28.6%) | 7% / 2% | 106.9 us | 80.8 us | 0.756 | NEW SLOWER |
| s5-one-terminal-kds-group | stock-level | 112.5 us | 115.4 us | 1.026 (+2.6%) | 1% / 7% | 83.6 us | 82.2 us | 0.984 | inside the spread |
| s5-one-terminal-kds-strict | delivery | 1641.7 us | 1449.9 us | 0.883 (-11.7%) | 14% / 4% | 563.6 us | 571.6 us | 1.014 | inside the spread |
| s5-one-terminal-kds-strict | mix | 777.4 us | 759.7 us | 0.977 (-2.3%) | 22% / 17% | 239.7 us | 239.5 us | 1.000 | inside the spread |
| s5-one-terminal-kds-strict | new-order | 1208.4 us | 1067.7 us | 0.884 (-11.6%) | 16% / 6% | 386.1 us | 389.7 us | 1.009 | inside the spread |
| s5-one-terminal-kds-strict | order-status | 73.7 us | 70.9 us | 0.963 (-3.7%) | 17% / 1% | 31.3 us | 32.6 us | 1.042 | inside the spread |
| s5-one-terminal-kds-strict | payment | 597.4 us | 518.5 us | 0.868 (-13.2%) | 24% / 4% | 68.7 us | 109.5 us | 1.594 | inside the spread |
| s5-one-terminal-kds-strict | stock-level | 109.9 us | 112.1 us | 1.020 (+2.0%) | 2% / 3% | 82.2 us | 82.6 us | 1.005 | inside the spread |

Scenario 5: the `mix`'s throughput is equal (OLD 440, NEW 423 /s four terminals
`group`, mean latency +4.0 %, spreads 17 % and 8 %; 468 against 485 /s `strict`;
1,399 against 1,415 /s one terminal), server CPU a statement 1.000 to 1.012. Four phases of single
cells print a literal `NEW SLOWER` (`one-terminal group` `new-order` +30.8 % and
`payment` +28.6 %, `four-terminals strict` `delivery` +4.1 % and `new-order` +5.6 %)
and the neighbouring cells print the opposite sign for the same phases
(`one-terminal strict` `new-order` -11.6 %, `payment` -13.2 %; `four-terminals group`
`payment` -23.0 %); the 300-operation phases carry one 8 to 14 ms outlier a
round in either arm, and the server CPU a statement says +4.5 % and -24.4 % for
the two +30 % rows. **Not resolved**, not a finding, and not a pass: it needs more rounds
than the budget gave.

## What the run says about the engine

1. **The claim-first re-run is cheap where it is not contended and its
   multi-core wait is not yet sound.** The price on the paths EN-R5 names is
   under 1 % of server CPU, but the re-run turns a hot row's
   refusal (cheap: 9 % of OLD's statements at four clients and 41 % at eight were
   a refused attempt retried at once) into a wait for a decide, and that wait on another
   core is where a wake can be missed. At two cores (the rig's shape) it is
   an improvement; at four it is a 1 s stall in 3 of 5 runs. This contradicts `txn.md`
   §5 (the EN-S2 paragraph: "nothing is waited for") for the case where the
   holder at the claim is a different writer.
2. **A fault net that worked as designed hid a lost wake as latency.** Every
   stalled run completed and verified: only `sys.wait_stats`'s `app.lock_wait`
   maximum (1,000 ms, a number equal to `lock_wait_fault_net_ms`) and a client's
   maximum say what happened. A check that reads the wait event's
   maximum against the fault net is what found it, and belongs in any
   multi-core cell of EN's follow-ups (EI, EK).
3. **`group` durability at four cores has a slow mode that EN-S1 did not
   remove**, in both arms (6 of 30 OLD rounds against 9 of 30 NEW, p = 0.55).
4. **Open decision**: the order's EN-Q2 chose (a), the one engine re-run; this run
   is its first multi-core data point and it argues for either repairing the wake
   or taking EN-Q2 (b) (a back-off or a row registration) for four cores and up;
   that is the operator's.

Recommendation: do not close EN-S4 on this run. Basis: 11 of 15 NEW runs at
four and eight cores stall 1 s on a lock wait, 0 of 15 OLD runs and 0 of 10
S1-only runs do. Trade-off: EN-S2's two-core liveness gain (4,060 refusals to 3, tail 3 to 1.8 ms)
is real and is kept if the wake is repaired rather than S2 reverted. Next
measurement: the same `hot-4c-relaxed` and `hot-8c-relaxed` cells against the
repair, and the missing 5-round scenario 5.

## Remedy `746a90c83`

**Verdict: the 1 s stalls are gone, and "nothing slower outside the spread"
is still not met, at eight cores.** With the remedy (a refused pre-claim's wake
registration no longer erased by the same transaction's later grant), 20 NEW2
runs of the four contended cells have no lock wait over 0.7 ms and no operation
over 500 ms (the first run's NEW: 11 of 15 runs with a 1,000 ms lock wait).
Refused (retried) statements are 0 of 1,070,000 attempts across the cells (OLD: 3,862 to 228,165 a cell).
But **`hot-8c-relaxed` runs at 112,014 /s against OLD's 154,368 /s (-27.4 %)**,
NEW2's five rounds (48,692 to 115,399 /s) all below OLD's five (147,843 to
162,733 /s), and **one NEW2 run in five at eight cores still has a 412 ms
operation**. The cell that paid in lock-wait time before now pays in work: the lock
family counts 647,070 lock waits in NEW2's five runs against 190,600 in OLD's,
totalling 2,281 ms against 32.7 ms, the longest 0.7 ms. At four cores the cells
are inside the spread.

Measured by `ck-tester` on `worktree-en-two-core-cells` at `746a90c83`
(`v3.5.1-101-g746a90c83`), 2026-11-29 02:56 to 03:01 UTC (cells), build 02:56 UTC.

| Field | Value |
|---|---|
| NEW2 | `746a90c83` = `v3.5.1-101-g746a90c83`, `kds_fix` `sha256` `e9d1cf3bb2c9b4a76dd65d0c86be40a791f28c9e6cead1767b0f8611b729f11f`; source binary (`build-release-new/kds_server`, rebuilt in place, Release, target `kds_server`, 23 s) mtime 2026-11-28 21:56:11 -0500, 3 min 53 s after the commit's 21:52:18 -0500; no file under `src/` or `include/` is newer than it; HEAD was `746a90c83` itself and the tree dirty with documents only |
| OLD | the first run's `kds_old` (`116f51f09`, hash in the Stamp), unchanged |
| Run | `tools/en_close.py --rounds 5 --only hot-2c-relaxed,hot-4c-relaxed,hot-8c-relaxed,hot-4c-group,upd-4c-relaxed,upd-1c-1000`, 60 runs, same pinning (server CPUs 0 to 7, clients 8 to 23), device (`/dev/mapper/fedora-root`, xfs), configuration, fixed-count work and order (OLD then NEW2 in odd rounds, reverse in even) as the Stamp; quiet gate passed every cell (0.6 % busy, no build, no hold); 60 s watchdog found no orphan; 60 of 60 verified, 0 failed |
| Not run | the suites (no code was changed by this stage), the other cells of the matrix, scenario 2 and 5 |

Throughput is the median of five rounds, the spread (max - min) / median.

| cell | OLD /s (spread) | NEW2 /s (spread) | NEW2 / OLD | OLD range | NEW2 range | server CPU per op OLD / NEW2 (spread) | max latency of any run OLD / NEW2 | runs with an op over 100 ms OLD / NEW2 | refused OLD / NEW2 | verify | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|
| hot-2c-relaxed | 93,982 (11 %) | 96,093 (8 %) | +2.2 % | 89,170 to 99,284 | 93,509 to 101,043 | 7.35 / 7.24 us (22 % / 20 %) | 11.2 / 4.4 ms | 0 / 0 | 3,862 / 0 | ok | inside the spread |
| hot-4c-relaxed | 160,428 (3 %) | 172,235 (11 %) | +7.4 % | 157,573 to 161,921 | 158,096 to 176,966 | 8.35 / 9.19 us (14 % / 11 %) | 14.3 / 11.1 ms | 0 / 0 | 32,245 / 0 | ok | inside the spread (ranges overlap) |
| hot-8c-relaxed | 154,368 (10 %) | 112,014 (60 %) | **-27.4 %** | 147,843 to 162,733 | 48,692 to 115,399 | 22.51 / 34.53 us (42 % / 150 %) | 6.1 / 412 ms | 0 / 1 | 228,165 / 0 | ok | **slower, outside the spread by rank**; CPU per op inside the spread |
| hot-4c-group | 10,963 (100 %) | 6,941 (138 %) | -36.7 % | 5,725 to 16,680 | 6,545 to 16,152 | 19.80 / 29.26 us (116 % / 73 %) | 95.1 / 86.3 ms | 0 / 0 | 40,940 / 0 | ok | inside the spread (bimodal, below) |
| upd-4c-relaxed (control) | 167,349 (8 %) | 166,734 (4 %) | -0.4 % | | | 8.33 / 8.50 us (22 % / 13 %) | 1.7 / 2.1 ms | 0 / 0 | 0 / 0 | ok | inside the spread |
| upd-1c-1000 (control) | 49,952 (2 %) | 50,164 (3 %) | +0.4 % | | | 6.34 / 6.25 us (2 % / 3 %) | 1.1 / 1.1 ms | 0 / 0 | 0 / 0 | ok | inside the spread |

Reading it.

- **`hot-4c-group` is bimodal in both arms** (the 10 ms slow mode of the group
  section): three of OLD's rounds and four of NEW2's are at or below 11,000 /s
  (OLD 8,350, 10,963, 5,725; NEW2 6,941, 7,631, 6,809, 6,545), the fast rounds at 16,600 to 16,700 /s
  (OLD) and 16,152 /s (NEW2). Three against four slow rounds of five does not separate the arms; the
  median's -36.7 % is the mode, not a finding. Operations over 10 ms: 2,953 (OLD) and 4,889 (NEW2) in 300,000 each,
  none over 100 ms.
- **`hot-8c-relaxed`'s delta is a cost, not a stall.** Four of NEW2's five rounds
  are 89,919 to 115,399 /s with a longest operation of 0.9 to 1.4 ms and a longest lock wait of
  0.7 ms; the fifth, 48,692 /s, carries a 412 ms operation (no lock wait over 0.4 ms in it, so it is not the fault net).
  Seven further NEW2 runs of this cell, run to read the log (not archived, only the matrix's JSON are),
  had one 333 ms operation and six of 1.3 to 5.4 ms: **two of 12 NEW2 runs at eight cores have a
  sub-second tail of 300 ms or more, none of OLD's 5**. Server CPU per op is 1.53 times OLD's with spreads of 42 % and 150 %,
  so by CPU alone it is inside the spread; the rank test on throughput is not.
- **The refused count is the remedy's other half**: NEW2 refuses nothing (0 of 1,070,000 attempts over the
  four contended cells) where OLD's clients retried 305,212 times, the claim-first re-run
  doing what EN-S2 says at every core count; at eight clients the price is the lock
  waits above.
- **`kds.log` of NEW2 hot runs has no `fault net` line.** The log (`log_level = warn`) is appended across the
  arms of a cell; the file read (225,609 lines, after the matrix) holds only retryable `TXN_CONFLICT` warnings, and no
  line containing `fault`, and no statement over 100 ms. A stalled NEW2 operation logs nothing at this level (the 412 ms run's
  server directory was overwritten by the next run), so the log cannot name the 412 ms.
  Unverified: what the 412 ms and 333 ms operations wait on; `sys.wait_stats` of the 412 ms run
  shows no lock wait over 0.4 ms. A run with `sys.ash` read at the stall would name it.
- **The two controls are clean**: `upd-4c-relaxed` -0.4 % and `upd-1c-1000` +0.4 %, both inside their spreads
  (4 to 8 % and 2 to 3 %), no operation over 2.1 ms. This also sets the noise floor for the rest of the section.

What the first run's verdict becomes: the two-core claim and the uncontended costs stand;
the fault-net stall at four cores and more is **fixed by `746a90c83`** (lock wait 1,000 ms in 11 of 15 runs
to 0 of 20); the close is **still not green at eight cores on a hot row** (-27.4 %, and a sub-second tail in 2 of 12 runs).
Cut: the rest of the matrix and the scenarios were not re-run (the remedy touches the contended-write path; the
uncontended cells are the two controls here), five rounds of six cells, 60 runs in 5 minutes.
The archive is `out-fix-746a90c83/` under this file's archive directory.

## Remedy 2 `145181f91`

**Verdict: nothing is slower outside the spread, in any of the eight cells, and
the 1 s stalls and the eight-core deficit are gone.** With the claim-first re-run
taken only after 4 consecutive committed-after-view losses, `hot-8c-relaxed` runs
at 152,201 /s against OLD's 155,288 /s (-2.0 %, spreads 4 % and 5 %, the
five-round ranges overlap; the remedy 1 run was -27.4 %). No run of either arm
has an operation over 100 ms, and no NEW3 run has a lock wait over 0.2 ms
(longest in 40 NEW3 runs; `fault net` is in none of the 9 server logs read).
**The price is that the re-run has stopped doing its job above two cores**:
NEW3's clients are refused and retry almost exactly as OLD's do (4 cores 33,394
against 31,404, 8 cores 228,384 against 209,802), and at two cores 2,796 against
4,424 (-37 %), where the first run's NEW had 3 and remedy 1's had 0. EN-S2's
claim of fewer retryable refusals on a hot row now holds at two cores only
partially and not at four or eight.

Measured by `ck-tester` on `worktree-en-two-core-cells` at `145181f91`
(`v3.5.1-103-g145181f91`), 2026-11-29 03:17 to 03:35 UTC (build 03:17 to 03:18,
matrix 03:18:26 to 03:24:27, log runs 03:25 to 03:26, scenario 2 03:26:41 to 03:29:08).

| Field | Value |
|---|---|
| NEW3 | `145181f91` = `v3.5.1-103-g145181f91`, `kds_r2` `sha256` `b3b8465268edc934b08cc5366643c0886cb460991fc86964aa775bad7e157f41`; source binary (`build-release-new/kds_server`, rebuilt in place, Release, target `kds_server`, 25 s) mtime 2026-11-28 22:18:09 -0500, 9 min 41 s after the commit's 22:08:28 -0500; no file under `src/` or `include/` is newer than it; HEAD was `145181f91` itself and the tree dirty with documents only |
| OLD | the first run's `kds_old` (`116f51f09`, hash in the Stamp), unchanged |
| Run | `tools/en_close.py --rounds 5` on `hot-2c-relaxed`, `hot-4c-relaxed`, `hot-8c-relaxed`, `hot-4c-group`, `upd-4c-relaxed`, `upd-1c-1000`, `select-1c-1000`, `insert-4c-1000`: 80 runs, same device (`/dev/mapper/fedora-root`, xfs, `df -T` at run time), pinning (server CPUs 0 to 7, clients 8 to 23), configuration, fixed-count work and order (OLD then NEW3 in odd rounds, reverse in even) as the Stamp. Quiet gate passed every cell (busy at most 1.8 %, no build, no hold); 60 s watchdog found no orphan; 80 of 80 verified (final `v` / `COUNT(*)`), 0 failed |
| Scenario 2 | EF-S1's `eqbench` through `matrix.py` as in the first close, `s2`, 5 rounds, OLD against NEW3 interleaved, all consistency checks passed, 0 failed |
| Also run | 9 further `hot-4c-relaxed`, `hot-8c-relaxed`, `hot-4c-group` runs (3 each, OLD and NEW3 each) whose `kds.log` was kept to grep for `fault net` (not archived: 45 MB, the matrix's own runs overwrite the log) |
| Not run | the suites (no code was changed by this stage), the rest of the matrix, scenario 5, `strict` hot cells |

Throughput is the median of five rounds, the spread (max - min) / median, the
rate the completed operations over the slowest client's wall time. Server CPU is
us per statement over every server thread. Lock waits are `app.lock_wait` from
`sys.wait_stats` after each run, five runs summed (longest = the largest of five).

| cell | OLD /s (spread) | NEW3 /s (spread) | NEW3 / OLD | OLD range | NEW3 range | srv CPU per op OLD / NEW3 (spread) | max latency of any run OLD / NEW3 | runs with an op over 100 ms OLD / NEW3 | refused (retried) OLD / NEW3 | verify | lock waits OLD: count, total, longest / NEW3 | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| hot-2c-relaxed | 91,988 (9 %) | 96,481 (11 %) | +4.9 % | 86,286 to 94,470 | 87,320 to 98,129 | 7.31 / 6.08 us (4 % / 26 %) | 3.4 / 15.1 ms | 0 / 0 | 4,424 / 2,796 | 5/5, 5/5 | 1,212, 0.6 ms, 0.3 ms / 625, 0.1 ms, 0.0 ms | inside the spread |
| hot-4c-relaxed | 157,866 (12 %) | 152,671 (6 %) | -3.3 % | 147,067 to 165,244 | 147,836 to 156,760 | 8.41 / 9.07 us (17 % / 9 %) | 3.7 / 3.9 ms | 0 / 0 | 31,404 / 33,394 | 5/5, 5/5 | 11,676, 1.0 ms, 0.0 ms / 12,359, 1.7 ms, 0.0 ms | inside the spread |
| hot-8c-relaxed | 155,288 (5 %) | 152,201 (4 %) | -2.0 % | 153,367 to 161,376 | 150,455 to 157,300 | 20.00 / 22.27 us (27 % / 6 %) | 11.4 / 8.0 ms | 0 / 0 | 209,802 / 228,384 | 5/5, 5/5 | 175,893, 27.4 ms, 0.1 ms / 182,420, 52.5 ms, 0.2 ms | inside the spread (ranges overlap; Mann-Whitney U = 5 of 25) |
| hot-4c-group | 15,999 (67 %) | 15,630 (64 %) | -2.3 % | 5,687 to 16,385 | 6,194 to 16,192 | 17.30 / 17.14 us (189 % / 136 %) | 49.4 / 99.9 ms | 0 / 0 | 42,682 / 38,349 | 5/5, 5/5 | 47,526, 2.7 ms, 0.2 ms / 41,587, 1.6 ms, 0.0 ms | inside the spread (bimodal in both arms, below) |
| upd-4c-relaxed | 168,860 (4 %) | 170,312 (6 %) | +0.9 % | 164,029 to 170,862 | 165,353 to 175,994 | 7.83 / 8.35 us (19 % / 21 %) | 11.4 / 5.4 ms | 0 / 0 | 0 / 0 | 5/5, 5/5 | none | inside the spread |
| upd-1c-1000 | 49,800 (1 %) | 49,360 (1 %) | -0.9 % | 49,331 to 49,841 | 48,977 to 49,552 | 6.36 / 6.31 us (2 % / 2 %) | 1.2 / 8.0 ms | 0 / 0 | 0 / 0 | 5/5, 5/5 | none | inside the spread by the larger spread; see below |
| select-1c-1000 | 44,321 (2 %) | 44,742 (2 %) | +1.0 % | 44,138 to 45,040 | 44,369 to 45,184 | 5.60 / 5.57 us (2 % / 3 %) | 1.3 / 1.2 ms | 0 / 0 | 0 / 0 | 5/5, 5/5 | none | inside the spread |
| insert-4c-1000 | 5,456 (196 %) | 5,573 (190 %) | +2.1 % | 4,743 to 15,438 | 4,776 to 15,383 | 44.27 / 26.34 us (110 % / 120 %) | 25.2 / 27.4 ms | 0 / 0 | 0 / 0 | 5/5, 5/5 | none | inside the spread (bimodal in both arms, below) |

Per round (throughput /s; longest operation ms; longest lock wait ms):

| cell | arm | round 1 | round 2 | round 3 | round 4 | round 5 |
|---|---|---|---|---|---|---|
| hot-2c-relaxed | OLD | 88,707; 3.4; 0.0 | 94,198; 3.3; 0.0 | 94,470; 3.3; 0.3 | 86,286; 3.3; 0.1 | 91,988; 3.2; 0.0 |
| hot-2c-relaxed | NEW3 | 98,129; 0.9; 0.0 | 96,577; 0.8; 0.0 | 88,954; 3.3; 0.0 | 87,320; 15.1; 0.0 | 96,481; 3.1; 0.0 |
| hot-4c-relaxed | OLD | 157,866; 3.3; 0.0 | 165,244; 3.3; 0.0 | 154,566; 3.7; 0.0 | 147,067; 3.3; 0.0 | 164,833; 3.2; 0.0 |
| hot-4c-relaxed | NEW3 | 152,376; 3.3; 0.0 | 156,760; 3.4; 0.0 | 152,671; 3.3; 0.0 | 155,458; 3.4; 0.0 | 147,836; 3.9; 0.0 |
| hot-8c-relaxed | OLD | 154,664; 3.8; 0.0 | 158,179; 3.5; 0.1 | 153,367; 11.4; 0.1 | 161,376; 3.5; 0.1 | 155,288; 3.8; 0.1 |
| hot-8c-relaxed | NEW3 | 154,793; 8.0; 0.2 | 150,455; 4.0; 0.1 | 157,300; 4.2; 0.1 | 152,201; 3.5; 0.1 | 150,610; 3.7; 0.1 |
| hot-4c-group | OLD | 5,687; 49.4; 0.1 | 15,904; 15.3; 0.1 | 15,999; 8.1; 0.0 | 16,154; 7.2; 0.0 | 16,385; 10.0; 0.2 |
| hot-4c-group | NEW3 | 6,194; 99.9; 0.0 | 16,071; 10.8; 0.0 | 15,630; 14.5; 0.0 | 16,192; 9.0; 0.0 | 6,741; 26.1; 0.0 |
| insert-4c-1000 | OLD | 14,706; 2.3 | 5,456; 25.2 | 4,743; 23.3 | 5,031; 23.6 | 15,438; 1.7 |
| insert-4c-1000 | NEW3 | 14,808; 1.9 | 5,573; 23.9 | 4,776; 27.4 | 5,214; 25.5 | 15,383; 1.6 |

Latency distributions, the median over five rounds of each round's statistic (us; ops a run, one client or all clients):

| cell | arm | ops | p0 | p25 | p50 | p95 | p99 | mean |
|---|---|---|---|---|---|---|---|---|
| hot-2c-relaxed | OLD | 30,000 | 17.1 | 18.9 | 19.1 | 26.6 | 58.3 | 21.1 |
| hot-2c-relaxed | NEW3 | 30,000 | 15.8 | 18.5 | 18.8 | 25.1 | 46.9 | 20.1 |
| hot-4c-relaxed | OLD | 60,000 | 16.1 | 18.9 | 19.3 | 44.4 | 82.8 | 23.8 |
| hot-4c-relaxed | NEW3 | 60,000 | 16.2 | 18.9 | 19.3 | 45.0 | 88.5 | 24.5 |
| hot-8c-relaxed | OLD | 64,000 | 16.9 | 21.1 | 31.4 | 127.8 | 235.9 | 49.5 |
| hot-8c-relaxed | NEW3 | 64,000 | 16.4 | 20.9 | 32.4 | 134.6 | 224.5 | 51.1 |
| hot-4c-group | OLD | 60,000 | 138.2 | 218.2 | 221.9 | 296.9 | 458.7 | 249.0 |
| hot-4c-group | NEW3 | 60,000 | 138.8 | 218.3 | 223.9 | 297.5 | 462.0 | 252.2 |
| upd-4c-relaxed | OLD | 60,000 | 16.2 | 19.6 | 20.3 | 29.4 | 62.3 | 22.4 |
| upd-4c-relaxed | NEW3 | 60,000 | 16.1 | 19.5 | 20.1 | 28.4 | 65.7 | 22.4 |
| upd-1c-1000 | OLD | 40,000 | 17.1 | 18.7 | 18.9 | 19.8 | 26.4 | 19.4 |
| upd-1c-1000 | NEW3 | 40,000 | 17.0 | 18.7 | 18.9 | 19.9 | 33.2 | 19.6 |
| select-1c-1000 | OLD | 60,000 | 19.6 | 21.2 | 21.4 | 22.2 | 24.3 | 21.8 |
| select-1c-1000 | NEW3 | 60,000 | 19.5 | 21.1 | 21.3 | 22.0 | 24.3 | 21.7 |
| insert-4c-1000 | OLD | 1,000 | 180.4 | 228.4 | 235.2 | 864.1 | 11,158.0 | 691.5 |
| insert-4c-1000 | NEW3 | 1,000 | 156.8 | 221.0 | 235.6 | 597.1 | 11,143.7 | 679.6 |

Reading it.

- **The eight-core cell is back inside the spread.** Remedy 1's NEW2 five rounds
  (48,692 to 115,399 /s) were all below OLD's; NEW3's (150,455 to 157,300 /s) overlap
  OLD's (153,367 to 161,376 /s). By rank U = 5 of 25 (two-sided p about 0.1), so the
  -2.0 % is not resolved at five rounds and is the size of the cell's own spread (4 % and
  5 %) and of the controls' (`upd-1c-1000` -0.9 %, `upd-4c-relaxed` +0.9 %). A deficit of a
  few percent at eight cores cannot be excluded by this run; one of that size is not a finding.
  The lock waits that were 3.4 times OLD's under remedy 1 are 1.04 times (182,420 against
  175,893), and the longest is 0.2 ms; server CPU per op 22.27 against 20.00 us is
  inside the 27 % spread.
- **The stalls are gone, and nothing else replaced them.** No run of either arm has an
  operation over 100 ms (remedy 1 had one NEW2 run in five at eight cores with 412 ms; 0 of 5
  here, and 0 of 3 NEW3 log runs, longest 3.8 ms); NEW3's longest operation in the four
  hot relaxed cells is 15.1 ms (`hot-2c`, one run; OLD's 11.4 ms at eight cores is the same
  kind of outlier). `hot-4c-group`'s 99.9 ms is a slow-mode round (6,194 /s) and is under the
  100 ms line by 0.1 ms; OLD's slow round is 49.4 ms. That cell's tail is the `group` mode's
  10 ms-class slow rounds (two of five NEW3 rounds, one of five OLD rounds; the three NEW3
  log runs are 6,858, 16,139 and 15,788 /s), not a lock wait (NEW3's longest
  lock wait there is 0.0 ms); it does not separate the arms (medians 15,630 and 15,999 /s).
- **`fault net`.** None in the 9 hot-cell `kds.log` files read (323,726 lines,
  `log_level = warn`, both arms in each), and no `app.lock_wait` over 0.2 ms in the 40
  NEW3 matrix runs (the first run's NEW: 1,000.9 ms in 11 of 15).
- **The re-run now claims first only for a session that has lost four times in a row,
  and at four and eight cores the refusals say none reaches it** (`[assumed]`: the run
  counts refusals, not per-session streaks). The refused count shows it: NEW3
  33,394 against OLD 31,404 at four cores, 228,384 against 209,802 at eight (higher than
  OLD's, as the lock waits are, because each barging retry is a statement the server
  runs). At two cores the 4-in-a-row limit is reached often enough to cut the refusals by
  37 % (4,424 to 2,796) with the longest operation unchanged (3.3 ms). So EN-S2's stated
  benefit (a hot-row `UPDATE` at `READ COMMITTED` completes without a retryable refusal)
  holds in full only where the starvation exists to be cured, and the earlier runs
  showed what it cost to give it to every session: at four and eight cores the claim met an
  undecided holder on another core. `txn.md` §5's EN-S2 paragraph is the document that
  carries the claim; the figures above are its data points for the new rule.
- **The controls.** `upd-4c-relaxed` +0.9 % (spreads 4 % and 6 %), `upd-1c-1000` -0.9 %
  (1 % and 1 %, so the delta is of the spreads' size, not below them; its ranges 49,331 to 49,841 and 48,977 to 49,552 overlap, its CPU per op is 6.36 against
  6.31 us, and its p50 is 18.9 us in both arms, so it is a one-run effect: NEW3 round 3
  has the cell's only 8.0 ms operation and the lowest rate, 48,977 /s; read as noise),
  `select-1c-1000` +1.0 % (2 % and 2 %). This sets the noise floor for the section at about
  1 % on the 1-core cells and 4 to 6 % on the contended multi-core ones.
- **`insert-4c-1000` and `hot-4c-group` are bimodal in both arms and in the same rounds.**
  The insert cell's slow mode (4,743 to 5,573 /s) is rounds 2 to 4 in both arms, the fast
  mode (14,706 to 15,438 /s) rounds 1 and 5 in both: the host's slow window, not the
  engine, and NEW3 matches OLD in each (14,808 against 14,706, 5,573 against 5,456). The
  CPU per op there, 26.34 against 44.27 us, has spreads of 110 % and 120 % and is not a
  result. Median rates of a bimodal cell are not compared; the mode-by-mode figures are.

**Scenario 2** (EF-S1's driver, 5 rounds OLD against NEW3, mean latency a phase; rate
derived as 1,000,000 / mean us; server CPU per op; every consistency check passed):

| cell | phase | ops | OLD mean us (spread) | NEW3 mean us (spread) | OLD rate /s | NEW3 rate /s | NEW3 / OLD mean | CPU per op OLD / NEW3 us | verdict |
|---|---|---|---|---|---|---|---|---|---|
| four-bookers group | booking | 3,181 | 974.7 (24 %) | 921.5 (33 %) | 1,026 | 1,085 | -5.4 % | 101.5 / 105.6 | inside the spread |
| four-bookers group | customer-statement | 50 | 216.7 (16 %) | 201.4 (23 %) | 4,615 | 4,964 | -7.0 % | 181.0 / 179.4 | inside the spread |
| four-bookers group | manifest-scan | 100 | 18.4 (58 %) | 23.1 (34 %) | 54,283 | 43,351 | +25.2 % | 10.4 / 10.5 | inside the spread (100 operations; the tail p99 129.7 against 22.9 us) |
| four-bookers group | voyage-rollup | 100 | 18.0 (59 %) | 24.6 (85 %) | 55,600 | 40,656 | +36.8 % | 9.1 / 9.4 | inside the spread (100 operations; p99 163.8 against 138.0 us) |
| one-booker group | booking | 3,116 | 325.9 (1 %) | 322.0 (3 %) | 3,069 | 3,106 | -1.2 % | 113.4 / 113.2 | inside the spread |
| one-booker group | customer-statement | 50 | 207.9 (3 %) | 210.4 (20 %) | 4,811 | 4,753 | +1.2 % | 180.3 / 177.4 | inside the spread |
| one-booker group | manifest-scan | 100 | 27.0 (37 %) | 26.1 (100 %) | 36,994 | 38,386 | -3.6 % | 10.2 / 10.2 | inside the spread |
| one-booker group | voyage-rollup | 100 | 21.1 (51 %) | 22.8 (73 %) | 47,481 | 43,882 | +8.2 % | 9.0 / 9.1 | inside the spread |
| one-booker strict | booking | 3,116 | 326.3 (68 %) | 326.0 (57 %) | 3,065 | 3,068 | -0.1 % | 114.3 / 112.6 | inside the spread |
| one-booker strict | customer-statement | 50 | 208.3 (18 %) | 205.5 (24 %) | 4,801 | 4,866 | -1.3 % | 178.8 / 179.7 | inside the spread |
| one-booker strict | manifest-scan | 100 | 25.2 (45 %) | 26.4 (60 %) | 39,608 | 37,936 | +4.4 % | 10.3 / 10.2 | inside the spread |
| one-booker strict | voyage-rollup | 100 | 18.2 (54 %) | 16.0 (47 %) | 54,969 | 62,451 | -12.0 % | 9.2 / 9.0 | inside the spread |

The two read phases of `four-bookers` (`manifest-scan`, `voyage-rollup`, 100 operations
each, run concurrently with the bookers) show means 25 % and 37 % above OLD's (the rates in
the table are 1,000,000 / mean, so -20 % and -27 %), inside spreads of 34 % to 85 % and
with server CPU per operation unchanged (10.4 to 10.5 and 9.1 to 9.4 us); the other
`group` and `strict` one-booker phases scatter both ways by the same amount (+8.2 % to
-12.0 %). They are 100-operation phases a round and the means are carried by a few
10 ms-class operations; the server work per operation does not move, so nothing says
the engine did more work. The cell is not resolved at the 25 % level by five rounds: stated as unresolved,
not as clean. `booking`, the phase the re-run is for, is 1,085 against 1,026 /s
(four bookers, group), 3,106 against 3,069 /s (one booker, group) and 3,068 against
3,065 /s (strict), all inside the spread.

**The verdict on "nothing slower outside the spread".** Met by this run on every
cell it measured: eight cells of `en_close.py` (the eight-core hot row -2.0 %, the four-core
hot row -3.3 %, both inside spreads of 4 to 12 % and with overlapping ranges) and twelve
phases of scenario 2. Two limits on it: the `hot-8c-relaxed` -2.0 % is a rank
result of p about 0.1 on five rounds, not a measured zero; and `manifest-scan` and
`voyage-rollup` under four bookers sit at +25 % and +37 % mean latency inside very wide
spreads and with unchanged CPU. EN's overhead A/B on the paths that are not contended
(first run: server CPU per statement 0.99 to 1.02) is not re-run beyond `select-1c-1000`
and `upd-1c-1000`, both inside 1 %. **What still limits the claim:** the work order's
EN-S2 benefit at four and eight cores is no longer delivered (refusals as in OLD), which
is the cost of the remedy and a design fact for the order's owner, not a
regression against OLD.

**Cut:** `insert-4c-200`, `insert-4c-10000`, the other `select-1c` and `upd-1c` sizes,
the `group` ten-round cells, the bisect and scenario 5 were not re-run (budget; the
remedy touches the contended-write path, and these are the cells of the first run's
matrix that were inside their spreads there). Five rounds of eight cells (80 runs, 6
minutes), nine log runs, scenario 2 (10 runs, 2.5 minutes). About 18 minutes in all, no hold.
The archive for this section is `out-r2-145181f91/` (the matrix) and
`out-s2-r2-145181f91/` (scenario 2) under this file's archive directory, with
`an_r2.py`, `args-r2.txt`, `args-s2r2.txt`, `watchdog-r2.sh` and the extended `sha256.txt`
and `mtimes.txt`.

## The closing code `9fa18f72f` (`v3.5.1-105-g9fa18f72f`), hot cells only

Remedy 2's review (`9fa18f72f`) moved code after the measurement above: the
threshold is an autocommit loser's only (an explicit transaction's loser is
re-run at its first loss), the streak is zeroed by the owned commit rather
than by a statement's result or a granted pre-claim. None of it is on an
uncontended path, so only the three relaxed hot cells were run again, 3
rounds interleaved, OLD `kds_old` against `kds_r3` (sha256
`8300be81...8736862`, Release from `build-release-new` at `9fa18f72f`),
the same pinning and `tools/en_close.py`; run by CLA, not `ck-tester`; the
host was noisier than in the runs above (OLD's own two-core range is 84k
to 129k).

| cell | OLD median (range) /s | NEW median (range) /s | max op OLD / NEW | refused OLD / NEW | CPU/op OLD / NEW us |
|---|---|---|---|---|---|
| hot-2c-relaxed | 123,926 (84,259-129,286) | 109,218 (100,697-123,418) | 8.3 / 7.2 ms | 4,518 / 4,322 | 6.80 / 7.43 |
| hot-4c-relaxed | 148,088 (121,434-153,041) | 142,921 (131,064-158,557) | 4.7 / 25.5 ms | 40,936 / 47,926 | 12.08 / 10.84 |
| hot-8c-relaxed | 120,297 (115,414-142,218) | 118,447 (109,815-130,930) | 4.5 / 4.3 ms | 174,384 / 168,417 | 27.62 / 25.85 |

Every NEW range overlaps OLD's; nothing is slower outside the spread at 3
rounds; 18 of 18 runs verified; no operation over 100 ms. Not run again:
`hot-4c-group`, the uncontended controls and scenario 2 (unchanged paths).
Raw: `archive/en-close-v3.5.1-99-g02acbe1f2/out-r3-9fa18f72f/`.

## Archive

`bench/v3.5.1/archive/en-close-v3.5.1-99-g02acbe1f2/`: every run's JSON
(`out`: the matrix, `out-hot`: the hot-row cells, `out-grp`: the ten-round `group`
cells, `out-bis`: the bisect, `out-s2`, `out-s5`: eqbench's), the per-cell host records,
`sha256.txt` and `mtimes.txt` of the binaries, the aggregation scripts and the watchdog. The
first pass of the matrix also ran the hot and group cells (5 rounds, driver before the tail
fields were added): `out/r*-hot-*.json` agree with the table (OLD 158,155 /s, NEW 45,293 /s at 4 cores
in round-by-round form; the same 1 s lock waits) and are kept as corroboration; the tables
use `out-hot` and `out-grp`. The watchdog (60 s) found no orphaned run.

The "Remedy 2 `145181f91`" section's archive: `out-r2-145181f91/` (matrix JSON and host records), `out-s2-r2-145181f91/` (scenario 2), `an_r2.py`, `args-r2.txt`, `args-s2r2.txt`, `watchdog-r2.sh`, and `sha256.txt` / `mtimes.txt` extended with `kds_r2`. The nine `kds.log` files of its log runs are not archived (45 MB).
