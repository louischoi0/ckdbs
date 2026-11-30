# CR close: off the refusal path the engine is unchanged, and on it CR's ceiling wait never fired in 90 NEW runs (70, then 20 at `strict` in the addendum)

**One line.** At `258b7c606` (`v3.5.3-75-g258b7c606`) against the commit CR opened from (`f82cbb11d`, `v3.5.3-72-gf82cbb11d`), interleaved on one host in one window, 10 rounds: **nothing is slower outside the spread.** The uncontended point `UPDATE` (`upd-1c`, 200 / 1,000 / 10,000 rows) differs by +1.8 %, -5.6 % and +0.3 % in rate with server CPU per statement 0.994 to 1.019 of OLD, all inside the spread. The four contended cells (hot row, 2 to 8 cores) differ by +12.1 %, +0.8 %, -1.1 % and -5.0 %, all inside rate spreads of 21 % to 69 %. **The path CR changes (the wait for the snapshot ceiling) was not reached:** `contention_ceiling_waits` is 0 in all 70 NEW runs, so this run prices CR's off-path cost and its re-run counter, and says nothing about the wait's own cost.

Measured by `ck-tester` on `wf-cr`.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-30, 18:32 to 18:45 UTC (builds 18:33; cells 18:33 to 18:39 for rounds 1 to 5, 18:40 to 18:44 for rounds 6 to 10) |
| Branch | `wf-cr`; tree clean at start (`git status` empty) |
| NEW | `258b7c606` = `v3.5.3-75-g258b7c606`; copy `kds_new` `sha256` `e7c853781be2c14c166766cab7182a9a18ecb0d3d24a8075fcbbe065177368ee`. Source binary mtime 13:33:23 EST (18:33:23 UTC), 1 minute after the commit's 13:32:17 EST timestamp; no file under `src/` or `include/` newer than it |
| OLD | `f82cbb11d` = `v3.5.3-72-gf82cbb11d`, built from `git archive` into `$HOME/bench-runs/cr-close/old-src`; copy `kds_old` `sha256` `e9b3acb54cc4c8ee5c0cfed7c90505aa2b20a83ff65ff2c802aaf0002618728b`; source binary mtime 18:33:23 UTC, 32 minutes after the commit's 13:01:53 EST timestamp (built from that commit's own tree) |
| Diff measured | `git diff --stat f82cbb11d HEAD -- src include`: `include/kds/base/contention.hpp`, `include/kds/server/command_dispatcher.hpp`, `src/server/command_dispatcher.cpp`, 60 insertions, 19 deletions |
| Build | Release both (`-DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF`, target `kds_server`), trees `$HOME/bench-runs/cr-close/build-{old,new}`; every server started from its copy in `.../bin/` |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T` at run time); data and WAL under `$HOME/bench-runs/cr-close/work/`, never tmpfs. Intel Core Ultra 7 270K Plus, 24 CPUs; **server pinned to CPUs 0-7, clients to 8-23** (hybrid host) |
| Host load | Gate before every cell (driver): no build or test process and at most 8 % busy over 2 s; recorded busy 0.6 to 1.1 %. The first cell waited one gate round on a `pgrep` of CLA's own shell. Builds had ended 10 s before round 1 (1-minute load 7.7 at that moment, the builds'); `*.host.txt` kept in the run directory |
| KDS configuration | `cores` and `durability` per cell, `buffer_pool_frames = 65536`, every other key default (`lock_wait_fault_net_ms` 1,000), a fresh server and data file per run |
| Driver | `tools/en_close.py` (docstring documents it; `bench/docs/` stays closed): one KWP connection per client process, a named prepared statement, a fixed count of completed operations per client |
| Order | Each cell, each round: OLD then NEW in odd rounds, NEW then OLD in even rounds; 10 rounds |
| Rule | Rate = completed operations over wall time. Every statistic is the median over 10 rounds. **Spread = (max - min) / median** of the arm's rounds; a delta smaller than the larger of the two spreads is not a finding. Rank statistic U (NEW rounds above OLD rounds, ties 0.5, of 100 pairs; 50 = no order) is added where the spread is wide |
| Verification | All 140 runs: return code 0, final `v` equals completed increments (hot cells), 0 failed |
| Suite | Not executed by this stage |
| Time | About 13 minutes from the first command: builds under 1 minute (both, parallel), 140 runs 11 minutes. No quiet-gate hold |

## What was measured, and what was cut

| Cell | Why | State |
|---|---|---|
| `upd-1c-200 / 1000 / 10000` | CR-R5: off the refusal path nothing changes; rule 9's three sizes (point update does not scale with rows) | Measured, 10 rounds |
| `hot-2c-relaxed`, `hot-4c-relaxed`, `hot-8c-relaxed`, `hot-4c-group` | The refusal and its claim-first re-run happen here | Measured, 10 rounds |

**Cut:** `select-1c`, `upd-4c-*`, `insert-4c-*` (CR touches no path they take; not run); 16 or more clients (`strict` durability was cut here and then measured, see the addendum); scenarios 1 to 5 of `tools/eqbench`; PostgreSQL (a floor, not measured for these shapes). The baseline here is OLD, interleaved; the prior series `bench/v3.5.1/results-en-close-v3.5.1-99-g02acbe1f2.md` ran other binaries and is not compared.

Cell definitions (`tools/en_close.py`): `upd-1c-<rows>`: 1 core, `relaxed`, 1 client, `UPDATE t SET v = v + 1 WHERE id = ?` on a random row of `<rows>`, 40,000 operations; `hot-<k>c-*`: `k` cores and clients, the same statement on `id = 1`, a retryable refusal retried at once, 15,000 completed increments a client (8,000 at 8 cores). `t` is `(id int64, v int64) BTREE`.

## The uncontended point UPDATE: unchanged

The refusal path is never entered (0 refusals in 20 runs of each size), and every number is inside its spread. The client is one Python process, so the rate is a comparison between arms, not the engine's ceiling.

| Cell (rows) | OLD rate /s | NEW rate /s | delta | spread OLD / NEW | p50 us OLD / NEW | p99 us OLD / NEW | p99 spread OLD / NEW | server CPU us/op OLD / NEW (ratio) | CPU spread OLD / NEW | verdict |
|---|---|---|---|---|---|---|---|---|---|---|
| upd-1c-200 | 70,390 | 71,691 | +1.8 % | 28 % / 10 % | 13.3 / 13.2 | 19.9 / 16.4 | 46 % / 74 % | 5.95 / 5.91 (0.994) | 3.2 % / 3.4 % | inside the spread |
| upd-1c-1000 | 71,215 | 67,211 | -5.6 % | 13 % / 27 % | 13.2 / 13.3 | 16.8 / 21.4 | 71 % / 44 % | 5.90 / 6.01 (1.019) | 4.8 % / 6.3 % | inside the spread (U = 28 of 100) |
| upd-1c-10000 | 70,525 | 70,735 | +0.3 % | 15 % / 9 % | 13.2 / 13.3 | 16.7 / 16.1 | 68 % / 32 % | 5.91 / 5.95 (1.007) | 5.9 % / 2.0 % | inside the spread |

Operations per run: 40,000 (400,000 per arm per size). p0, p25, p95 and the longest operation (657 to 841 us, both arms) are in the run JSONs, not tabled. The p50 is identical to 0.1 us and the median server CPU per statement moves 0.7 % to 1.9 % against a 2 % to 6 % spread. `upd-1c-1000` carries the largest rate delta (-5.6 %) and also NEW's widest spread (27 %, one round at 54,695 /s against a 72,004 /s best); its p50 and CPU do not move, so it is a slow round in the arm, not a slower statement. By rank 28 of 100 pairs is the nearest any cell comes to ordering the arms, and it is inside the spread.

## The contended hot row: inside the spread, CR's wait did not fire

On a hot row CR's re-run does fire in NEW. What CR adds there (one commit LSN lookup per refusal, then a wait for the snapshot ceiling) is not visible in the rate, and the wait itself never ran.

| Cell | OLD rate /s | NEW rate /s | delta | spread OLD / NEW | p99 us OLD / NEW | p99 spread OLD / NEW | server CPU us/op OLD / NEW (ratio) | verdict |
|---|---|---|---|---|---|---|---|---|
| hot-2c-relaxed | 89,435 | 100,255 | +12.1 % | 27 % / 54 % | 51.8 / 39.7 | 42 % / 66 % | 7.74 / 6.75 (0.873) | inside the spread (U = 68) |
| hot-4c-relaxed | 136,049 | 137,109 | +0.8 % | 33 % / 21 % | 91.6 / 93.7 | 18 % / 14 % | 10.57 / 11.16 (1.056) | inside the spread |
| hot-8c-relaxed | 125,344 | 123,969 | -1.1 % | 22 % / 28 % | 259.1 / 264.6 | 22 % / 26 % | 20.41 / 22.51 (1.103) | inside the spread; CPU spread 143 % / 140 % |
| hot-4c-group | 15,077 | 14,322 | -5.0 % | 56 % / 69 % | 527.1 / 539.9 | 2,525 % / 2,051 % | 18.93 / 16.41 (0.867) | inside the spread (bimodal in both arms, below) |

Operations per run: 30,000 at 2 cores, 60,000 at 4, 64,000 at 8, completed increments (10 rounds per arm). The p99 of `hot-4c-group` is a median over a bimodal distribution of rounds and its spread is that, not noise to be shrunk: OLD has 3 of 10 rounds in the slow mode (7.1 to 7.8 k/s, p99 11.2 to 13.8 ms), NEW has 4 of 10 (5.6 to 9.9 k/s, p99 11.0 to 11.5 ms); the fast mode is 14.5 to 15.6 k/s with p99 0.45 to 0.56 ms in both. The same two modes in both arms put the cell's rate delta (-5.0 %) inside its spread, and rank (U = 43) shows no order. The rates and p99 columns do not separate the arms; CPU per statement at 8 cores is +10 % but its spread is 140 % in each arm (OLD's immediate retries are statements the server also runs), so it is not a finding either.

### The path CR changes

| Quantity (NEW; read from `SHOW META` after each run, 10 rounds summed) | hot-2c | hot-4c | hot-8c | hot-4c-group |
|---|---|---|---|---|
| `contention_claim_first_reruns` | 13 | 664 | 31,044 | 0 |
| `contention_ceiling_waits` (CR's wait) | 0 | 0 | 0 | 0 |
| `contention_ceiling_wait_us` | 0 | 0 | 0 | 0 |
| retryable refusals the client retried, OLD / NEW | 21,793 / 8,907 | 143,863 / 149,092 | 431,732 / 476,507 | 74,033 / 46,503 |
| longest single lock wait in any run (`sys.wait_stats` `max_us`), OLD / NEW | 134 / 9 us | 138 / 200 us | 274 / 203 us | 117 / 29 us |

The re-run counter is read from NEW only: OLD carries no `contention_claim_first_reruns` field (the counter CR moved into the contention tally), so there is no OLD figure and no delta. Every run's longest lock wait is under 0.3 ms in both arms; none approaches the 1 s fault net.

What this teaches. Under `relaxed` durability the claim-first re-run is exercised at scale (31,044 re-runs at 8 cores) and CR's ceiling wait is never entered (0 in 70 NEW runs), so the lookup CR adds on each refusal sits in the rate noise and the wait's own cost is unpriced. Unverified: why the wait is not entered (CLA did not read the code path for this); one candidate is that the snapshot ceiling already covers the loser's commit when the re-run claims. `hot-4c-group` recorded 0 claim-first re-runs although its clients were refused 46,503 times in NEW; why was not examined. Recommendation: a premise check that finds a cell where `contention_ceiling_waits` moves (candidates: `strict` hot row at 8 or more clients) before reading CR's wait against anything. Basis: 0 of 70 runs. Trade-off: one more cell set inside the stage's budget.

## Verdict

| Question | Answer |
|---|---|
| Is anything slower outside the spread? | **No.** Worst rate delta -5.6 % (`upd-1c-1000`, spreads 13 % / 27 %), then -5.0 % (`hot-4c-group`, bimodal in both arms); no p99 or CPU delta exceeds its spread |
| Is CR-R5 (off the refusal path nothing changes) met? | On what this run resolves, yes: server CPU per statement 0.994 to 1.019 on the uncontended update against a 2 % to 6 % spread |
| Is CR's wait priced? | **No**, it was not entered (`contention_ceiling_waits` = 0, 70 NEW runs). Its cost is unmeasured, not zero |
| Resolution | A rate delta under about 10 % to 25 % is not resolvable on the contended cells (rate spreads 21 % to 69 %), so a smaller real cost on a hot row would not be seen; the uncontended cells resolve about 5 % |

No engine code was changed. Raw run JSONs and timeline are in `$HOME/bench-runs/cr-close/out/` (not archived into the tree: narrower measurement, `bench/README.md` rule 1b); the driver and its flags are `tools/en_close.py`'s docstring.

## Addendum: a hot row at `strict` durability

Run 18:46 to 18:49 UTC, same binaries (`kds_old` / `kds_new` of the stamp), same pinning, same interleaving, 10 rounds, 40 runs, all verified, 0 failed. `tools/en_close.py` had no `strict` cell, so **two entries were added to its `CELLS` table and its docstring** (`hot-4c-strict`: 4 cores, `strict`, 4 clients, 1,500 increments each; `hot-8c-strict`: 8 cores, 8 clients, 800 each; the statement and the retry rule are `hot-*`'s). The operation counts are small because a `strict` commit syncs; a run lasts 1 to 3 s.

| Cell | OLD rate /s | NEW rate /s | delta | spread OLD / NEW | p50 us OLD / NEW | p99 us OLD / NEW | p99 spread OLD / NEW | server CPU us/op OLD / NEW | verdict |
|---|---|---|---|---|---|---|---|---|---|
| hot-4c-strict | 5,652 | 5,403 | -4.4 % | 79 % / 79 % | 523 / 591 | 1,738 / 1,817 | 665 % / 949 % | 44.3 / 43.3 | inside the spread (U = 35 of 100) |
| hot-8c-strict | 5,406 | 5,578 | +3.2 % | 66 % / 67 % | 953 / 958 | 5,081 / 4,890 | 256 % / 291 % | 77.5 / 72.8 | inside the spread (U = 61 of 100) |

Operations per run 6,000 and 6,400 completed increments (10 rounds per arm). Rates are bimodal in rounds in both arms (2.2 to 2.4 k/s to 5.8 to 6.8 k/s), which is the spread.

| Counter, 10 rounds summed (`SHOW META`) | hot-4c-strict OLD / NEW | hot-8c-strict OLD / NEW |
|---|---|---|
| `contention_claim_first_reruns` | no field / 1 | no field / 0 |
| `contention_ceiling_waits` | 0 / 0 | 0 / 0 |
| `contention_ceiling_wait_us` | 0 / 0 | 0 / 0 |
| retryable refusals retried by clients | 244 / 441 | 361 / 641 |
| longest lock wait in any run (`max_us`) | 11,664 / 31,195 | 28,518 / 30,076 |

**The ceiling wait did not fire at `strict` either** (0 of 20 NEW runs here, 0 of 90 NEW runs in the document), and OLD's `contention_ceiling_waits` is 0 too, so the statement-head wait OLD counts was not entered. Its cost is therefore still unmeasured. The claim-first re-run itself barely fires at `strict` (1 re-run in 10 rounds at 4 cores, 0 at 8), because a refusal is rare here (441 and 641 across 10 rounds, against 143,863 to 476,507 under `relaxed`): a client holds each commit through a sync and the clients seldom meet a row whose writer committed after their view. A hot row at `strict` is therefore not a cell that reaches CR's path; unverified whether any cell does (a measurement that forces the ceiling to lag, or a test, is what would enter it). The longest lock wait is 31 ms at most in both arms, nowhere near the 1 s fault net.

Verdict: **nothing slower outside the spread** at `strict` (-4.4 % and +3.2 % against spreads of 66 % to 79 %), and the resolution here is poor (rate spreads of 66 % to 79 % mean only a change of that order would show).
