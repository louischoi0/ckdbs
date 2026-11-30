# EZ close: the name resolution's borrow read and the refusal-exit changes are inside the spread on every cell measured

**One line.** At `7a4db7833` (`v3.5.3-82-g7a4db7833`) against the commit EZ opened from (`82af0e3f7`), interleaved on one host in one window, 10 rounds, 180 runs: **nothing is slower outside the spread.** On the compile path EZ touches (`ResolveNames` now takes the statement's `ReadBorrow`), the point `SELECT` differs by +1.5 %, +2.3 % and +3.8 % in rate and the point `UPDATE` by -0.9 %, +5.1 % and +4.4 %, with server CPU per statement 0.974 to 1.000 of OLD (spreads 5 % to 12 %). The insert cells (disjoint keys, 4 cores) differ by +7.8 %, +4.2 % and -3.2 % inside rate spreads of 22 % to 88 %; they resolve little (below). The refusal-exit changes (absent FK parents' locks given back, the exhausted-issue code, `UndecidedInsert`'s cycle guard) are off the path of every cell here and are not priced.

Measured by `ck-tester` on `wf-ez`.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-30, 19:18 to 19:32 UTC (builds 19:18 to 19:19; 180 runs 19:19 to 19:32) |
| Branch | `wf-ez`; tree clean at start |
| NEW | `7a4db7833` = `v3.5.3-82-g7a4db7833`; copy `kds_new` `sha256` `970993942975b118bfd3b5bf44e1503a05242fc423d260ddcbb05a2f346195c5`; source binary mtime 14:19:23 EST (19:19:23 UTC), 25 minutes after the commit's 13:54:49 EST timestamp (built from the commit's own tree, clean) |
| OLD | `82af0e3f7` (`v3.5.3-*`, the commit EZ opened from), built from `git archive` into `$HOME/bench-runs/ez-close/old-src`; copy `kds_old` `sha256` `c24ecccd32b3d7bc31fdaad4e2b94a86bcb30cb803c71adbf6eb0d853c0c080d`; source binary mtime 19:19:23 UTC |
| Diff measured | `git diff --stat 82af0e3f7 7a4db7833 -- src include`: `include/kds/server/read_borrow.hpp`, `src/server/command_dispatcher.cpp` and one more file, 119 insertions, 32 deletions |
| Build | Release both (`-DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF`, target `kds_server`), trees `$HOME/bench-runs/ez-close/build-{old,new}`; every server started from its copy in `.../bin/` |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`); data and WAL under `$HOME/bench-runs/ez-close/work/`, never tmpfs. Intel Core Ultra 7 270K Plus, 24 CPUs; **server pinned to CPUs 0-7, clients to 8-23** |
| Host load | Driver gate before every cell: no build or test process and at most 8 % busy over 2 s; recorded in `*.host.txt`. Builds had ended before round 1 |
| KDS configuration | `cores` and `durability` per cell, `buffer_pool_frames = 65536`, other keys default, a fresh server and data file per run |
| Driver | `tools/en_close.py` unchanged (docstring documents it): one KWP connection per client process, a named prepared statement, a fixed count of completed operations per client |
| Order | OLD then NEW in odd rounds, NEW then OLD in even rounds; 10 rounds |
| Rule | Rate = completed operations over wall time; every statistic is the median of 10 rounds. **Spread = (max - min) / median** of the arm's rounds; a delta smaller than the larger spread is not a finding. U = NEW rounds above OLD rounds over 100 pairs (50 = no order) |
| Verification | All 180 runs: return code 0, `verify_ok`, 0 failed |
| Suite | Not executed by this stage; it ran green before (reported by the caller) |
| Time | About 14 minutes from the first command, builds 1 minute, no quiet-gate hold beyond the driver's per-cell gate |

## What was measured, and what was cut

| Cell | Why | State |
|---|---|---|
| `select-1c-200 / 1000 / 10000` | `ResolveNames` reads the borrow mark before every name resolution on a `SELECT` compile | Measured, 10 rounds |
| `upd-1c-200 / 1000 / 10000` | the same on an `UPDATE` compile | Measured, 10 rounds |
| `insert-4c-200 / 1000 / 10000` | the insert path and its refusal exits | Measured, 10 rounds |

**Cut:** the contended hot cells (optional), `upd-4c-*`, `strict` cells, scenarios of `tools/eqbench`, PostgreSQL (a floor, not measured for these shapes). The baseline is OLD, interleaved; no earlier results file is compared. Cell definitions are `tools/en_close.py`'s: `select-1c-<rows>` 1 core, `group`, 1 client, `SELECT v FROM t WHERE id = ?`, 60,000 operations; `upd-1c-<rows>` 1 core, `relaxed`, `UPDATE t SET v = v + 1 WHERE id = ?`, 40,000 operations; `insert-4c-<rows>` 4 cores, `group`, 4 clients, `INSERT INTO t VALUES (?, 0)`, `<rows>` operations in all (50 to 2,500 a client). `t` is `(id int64, v int64) BTREE`. The client is one Python process per client, so rates compare arms and are not the engine's ceiling.

## Results

Operations per run: 60,000 (select), 40,000 (update), 200 / 1,000 / 10,000 (insert); 10 rounds per arm. Latencies are medians over rounds, microseconds; p0, p25, p95 are in the run JSONs.

| Cell | OLD rate /s | NEW rate /s | delta | spread OLD / NEW | p50 us OLD / NEW | p99 us OLD / NEW | CPU us/op OLD / NEW (ratio) | CPU spread OLD / NEW | U | n ok | verdict |
|---|---|---|---|---|---|---|---|---|---|---|---|
| select-1c-200 | 67,009 | 67,997 | +1.5 % | 34 % / 34 % | 14.2 / 14.0 | 16.2 / 16.1 | 5.00 / 4.87 (0.974) | 9.1 % / 10.2 % | 69 | 10/10 bad=0 | inside the spread |
| select-1c-1000 | 65,827 | 67,346 | +2.3 % | 32 % / 21 % | 14.3 / 14.0 | 18.9 / 16.4 | 5.12 / 4.99 (0.975) | 8.5 % / 7.1 % | 69 | 10/10 bad=0 | inside the spread |
| select-1c-10000 | 64,542 | 66,978 | +3.8 % | 10 % / 35 % | 14.2 / 14.2 | 22.6 / 16.2 | 5.11 / 5.06 (0.990) | 6.1 % / 10.8 % | 62 | 10/10 bad=0 | inside the spread |
| upd-1c-200 | 71,744 | 71,116 | -0.9 % | 20 % / 32 % | 13.2 / 13.2 | 16.4 / 18.0 | 5.85 / 5.82 (0.994) | 8.1 % / 10.0 % | 46 | 10/10 bad=0 | inside the spread |
| upd-1c-1000 | 66,766 | 70,150 | +5.1 % | 35 % / 30 % | 13.3 / 13.2 | 20.8 / 21.2 | 5.94 / 5.94 (1.000) | 11.6 % / 10.7 % | 65 | 10/10 bad=0 | inside the spread |
| upd-1c-10000 | 67,980 | 70,965 | +4.4 % | 33 % / 13 % | 13.3 / 13.1 | 18.9 / 19.9 | 5.94 / 5.87 (0.988) | 9.2 % / 4.9 % | 68 | 10/10 bad=0 | inside the spread |
| insert-4c-200 | 10,728 | 11,561 | +7.8 % | 88 % / 87 % | 268.8 / 244.2 | 1537.7 / 1417.2 | 64.31 / 37.35 (0.581) | 154.3 % / 195.7 % | 66 | 10/10 bad=0 | inside the spread |
| insert-4c-1000 | 14,382 | 14,988 | +4.2 % | 76 % / 22 % | 225.9 / 229.4 | 684.9 / 666.3 | 22.75 / 23.92 (1.051) | 87.6 % / 80.2 % | 64 | 10/10 bad=0 | inside the spread |
| insert-4c-10000 | 16,160 | 15,646 | -3.2 % | 66 % / 72 % | 223.0 / 226.6 | 444.5 / 504.7 | 16.43 / 17.12 (1.042) | 78.0 % / 180.4 % | 32 | 10/10 bad=0 | inside the spread |

**The compile path is unchanged.** The one added read on every `SELECT` and `UPDATE` compile does not show: server CPU per statement is 0.974 to 1.000 of OLD on the six cells, p50 moves at most 0.3 us (14.2 to 14.0 on the select) and every rate delta (-0.9 % to +5.1 %) is smaller than the arm's 10 % to 35 % spread, with NEW nominally the faster arm on five of six. That sign is not a finding (the spreads, and ranks of 62 to 69, do not order the arms), and no cost of the borrow read is resolved: the select CPU comparison (5.00 to 5.12 us) bounds it below the 6 % to 11 % CPU spread, so a cost under about 0.3 us a statement would not be seen. Point lookups and updates do not scale with rows and the three sizes agree.

**The insert cells resolve little.** A run is 50 ms to 0.7 s (200 to 10,000 inserts), the CPU spread is 78 % to 196 % and the rate spread 22 % to 88 %, so the 200-row cell's CPU ratio (0.581) and the others' 1.04 to 1.05 are the same noise, not a saving or a cost. The refusal exits (FK parents, exhausted issue) are not entered by these inserts; their code is unpriced here, and the only claim is that the success path is not visibly slower.

## Verdict

| Question | Answer |
|---|---|
| Is anything slower outside the spread? | **No.** Worst rate delta -3.2 % (`insert-4c-10000`, spreads 66 % / 72 %), then -0.9 % (`upd-1c-200`); worst CPU ratio 1.051 (`insert-4c-1000`, CPU spread 80 % to 88 %) |
| Resolution | Select and update: a CPU or rate change of about 10 % would show, a few percent would not. Insert: only a change of tens of percent |
| Unpriced | The refusal exits and `UndecidedInsert`'s guard (not entered by any cell); contended hot cells (cut) |

No engine code was changed. Raw run JSONs are in `$HOME/bench-runs/ez-close/out/` (not archived into the tree: narrower measurement, `bench/README.md` rule 1b).
