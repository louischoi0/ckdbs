# FB close: the reader-lease registry, the statement-ceiling branch and the connection-limit atomic are inside the spread on every cell measured

**One line.** At `8a471bcc9` (`v3.5.3-91-g8a471bcc9`) against the commit FB opened from (`6371fb3fb`), interleaved on one host in one window, 10 rounds, 60 runs, three cells: **nothing is slower outside the spread.** The point `SELECT` differs by +2.1 % in rate (CPU per statement 0.979 of OLD), the point `UPDATE` by -1.5 % (CPU 1.016) and the 4-core insert by -8.1 % (CPU 1.089), inside rate spreads of 18 % to 35 %, 20 % to 31 % and 26 % to 88 % respectively. The insert cell resolves only changes of tens of percent (below), so its -8.1 % is not a finding in either direction.

Measured by `ck-tester` on `wf-fb`.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-30, 20:21 to 20:26 UTC (builds 20:21, 38 s for both; 60 runs 20:21:47 to 20:25:35) |
| Branch | `wf-fb`; tree clean at start |
| NEW | `8a471bcc9` = `v3.5.3-91-g8a471bcc9`; copy `kds_new` `sha256` `f072a28f2b1e15247a56467c1b93a54305a7be5854cfcee3d7b98647253c463e`; source binary mtime 15:21:42 EST (20:21:42 UTC), 1 minute after the commit's 15:20:36 EST timestamp (built from the worktree's own tree, clean) |
| OLD | `6371fb3fb` (the commit FB opened from), built from `git archive` into `$HOME/bench-runs/fb-close/old-src`; copy `kds_old` `sha256` `63dddb7bd05c5069f8cfd2dd594244f8260d8852ca8ac388405d3ada013c5a95`; source binary mtime 20:21:42 UTC |
| Diff measured | `git diff --stat 6371fb3fb 8a471bcc9 -- src include`: 16 files, 262 insertions, 32 deletions (`txn/manager.{hpp,cpp}`, `server/tcp_server.{hpp,cpp}`, `server/command_dispatcher.{hpp,cpp}`, `server/connection_limits.hpp`, `server/cancel_registry.hpp`, `server/kwp_session.cpp`, `wire/kwp.hpp`, `wire/handshake.hpp`, `server/load_placer.{hpp,cpp}`, `server/expeditor.{hpp,cpp}`, `server/core_runtime.hpp`) |
| Build | Release both (`-DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF`, target `kds_server`), trees `$HOME/bench-runs/fb-close/build-{old,new}`; every server started from its copy in `.../bin/` |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`); data and WAL under `$HOME/bench-runs/fb-close/work/`, never tmpfs. Intel Core Ultra 7 270K Plus, 24 CPUs; **server pinned to CPUs 0-7, clients to 8-23** |
| Host load | Driver gate before every cell: no build or test process and at most 8 % busy over 2 s; recorded in `*.host.txt`. Builds had ended before round 1 |
| KDS configuration | `cores` and `durability` per cell, `buffer_pool_frames = 65536`, other keys default, a fresh server and data file per run |
| Driver | `tools/en_close.py` unchanged (docstring documents it): one KWP connection per client process, a named prepared statement, a fixed count of completed operations per client |
| Order | OLD then NEW in odd rounds, NEW then OLD in even rounds; 10 rounds; a 60 s watchdog polled the driver's `status` file and never found it orphaned |
| Rule | Rate = completed operations over wall time; every statistic is the median of 10 rounds. **Spread = (max - min) / median** of the arm's rounds; a delta smaller than the larger spread is not a finding. U = NEW rounds above OLD rounds over 100 pairs (50 = no order) |
| Verification | All 60 runs: `verify_ok`, 0 refused, 0 failed |
| Suite | Not executed by this measurement (no ctest, by instruction) |
| Time | About 5 minutes of measurement plus 38 s of builds; no quiet-gate hold |

## What was measured, and what was cut

| Change in FB | On a measured path? | Cell |
|---|---|---|
| Reader-lease registry 256 to 4096 slots with two summary bitmap words; `LocalSnapshotBound` (run by `PublishCoreBounds` on every `Begin`/`Commit`/`Abort` and reader register/release) visits only non-empty words | **Yes**, every statement of every cell ends or begins a transaction through it | all three |
| `TcpServer::SubmitStatement` gains one branch on a zero `statement_ceiling_ms` | **Yes**, every statement | all three |
| KWP `C_TXN_BEGIN` access byte parsing, `SET MAX_CONNECTIONS` | **No**: the driver's statements are prepared executes; connections open once per run. Not priced | none |
| `ConnectionLimits::max_connections` as an atomic read at handshake | **No**: once per connection, outside the timed loop. Not priced | none |
| Cancel registry kick of every core, load placer, expeditor changes | Not on a path these cells enter (no cancel is issued, no balancer decision is forced). Not priced | none |

**Cut** from EZ's nine cells: the 200- and 10,000-row sizes of all three shapes (rule 9 of the documentation rules asks for the sweep; the budget did not allow it, and point lookups and updates do not scale with rows, EZ's file showing the three sizes agree), `upd-4c-*`, the contended hot cells, `strict` cells, PostgreSQL (a floor, not measured for these shapes). The baseline is OLD, interleaved; no earlier results file is compared. Cells are `tools/en_close.py`'s: `select-1c-1000` 1 core, `group`, 1 client, `SELECT v FROM t WHERE id = ?`, 60,000 operations; `upd-1c-1000` 1 core, `relaxed`, `UPDATE t SET v = v + 1 WHERE id = ?`, 40,000 operations; `insert-4c-1000` 4 cores, `group`, 4 clients, `INSERT INTO t VALUES (?, 0)`, 1,000 operations in all (250 a client). The client is one Python process per client, so rates compare arms and are not the engine's ceiling.

## Results

Latencies are medians over rounds, microseconds; p0, p25 and p95 are in the run JSONs. Rate is the driver's `tps`.

| Cell | ops | OLD rate /s | NEW rate /s | delta | spread OLD / NEW | p50 us OLD / NEW | p99 us OLD / NEW | CPU us/op OLD / NEW (ratio) | CPU spread OLD / NEW | U | n ok | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| select-1c-1000 | 60,000 | 65,967 | 67,348 | +2.1 % | 35 % / 18 % | 14.3 / 14.2 | 16.3 / 16.1 | 5.10 / 4.99 (0.979) | 10.4 % / 7.6 % | 60 | 10/10 | inside the spread |
| upd-1c-1000 | 40,000 | 72,389 | 71,307 | -1.5 % | 20 % / 31 % | 13.1 / 13.2 | 16.2 / 18.9 | 5.79 / 5.88 (1.016) | 6.9 % / 9.7 % | 33 | 10/10 | inside the spread |
| insert-4c-1000 | 1,000 | 14,280 | 13,127 | -8.1 % | 26 % / 88 % | 231.7 / 229.3 | 691.8 / 711.5 | 19.98 / 21.75 (1.089) | 55.6 % / 173.0 % | 36 | 10/10 | inside the spread |

**The per-statement path is unchanged.** The registry's summary words and the zero-setting branch do not show on the two single-connection cells: p50 moves by at most 0.1 us (14.3 to 14.2, 13.1 to 13.2), server CPU per statement is 0.979 and 1.016 of OLD, and the rate deltas (+2.1 %, -1.5 %) are below spreads of 18 % to 35 %, with U of 60 and 33 ordering the arms in opposite directions. The CPU spreads (7 % to 10 %) bound any per-statement cost below roughly 0.5 us on a 5 to 6 us statement; a smaller change would not be seen. These cells run one core with one reader slot in use, so they price the new bitmap walk at its best case (one non-empty word); the registry's benefit at many registered readers, and its cost with the lease table full, are not measured here.

**The insert cell resolves little.** A run is about 70 ms, the CPU spread is 56 % to 173 % and the NEW rate spread 88 %, so the -8.1 % rate and the 1.089 CPU ratio are inside noise; the claim is only that the success path is not slower by tens of percent. p50 (231.7 to 229.3 us) and p99 (692 to 712 us) agree.

## Verdict

| Question | Answer |
|---|---|
| Is anything slower outside the spread? | **No.** Worst rate delta -8.1 % (`insert-4c-1000`, spreads 26 % / 88 %), then -1.5 % (`upd-1c-1000`); worst CPU ratio 1.089 (`insert-4c-1000`, CPU spread 56 % to 173 %) |
| Resolution | Select and update: a change of about 10 % would show, a few percent would not. Insert: only a change of tens of percent |
| On the measured path and priced | The reader-lease registry (`LocalSnapshotBound` via `PublishCoreBounds`) and the `SubmitStatement` branch, together, at one non-empty bitmap word |
| Not priced | `C_TXN_BEGIN` access byte and `SET MAX_CONNECTIONS` (off the path), the handshake's atomic `max_connections` read (once per connection), the cancel kick and load placer changes (not entered), the registry with many readers or a full table, a statement ceiling set non-zero, the 200 and 10,000 row sizes (cut) |

No engine code was changed. Raw run JSONs are in `$HOME/bench-runs/fb-close/out/` (not archived into the tree: narrower measurement, `bench/README.md` rule 1b).
