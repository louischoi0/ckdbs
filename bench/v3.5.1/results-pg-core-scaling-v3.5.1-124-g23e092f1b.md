# PostgreSQL 18 on the core-scaling shape: the same mix reaches 3.5k tps at 4 terminals and 7.8k at 32, bound by the WAL flush up to 16 terminals and by the flush plus hot-row locks at 32

**One line.** At `23e092f1b` (`v3.5.1-124-g23e092f1b`), PostgreSQL 18.7 at its
defaults, on **8 P-cores at every cell**, runs eqbench scenario 5's mix
(8 warehouses, seed 1, the shape of
`bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md`) at **3,512 tps
with 4 terminals (3 runs), 4,776 tps with 8 (3 runs), 6,052 tps with 16 (2
runs) and 7,814 tps with 32 (2 runs)**. Unlike the KDS series it does not
plateau in this range: 16 to 32 terminals still adds 29 %. **The 4- and
8-terminal cells are noisy (spread 39 % and 73 % across three runs); the 16-
and 32-terminal cells are not (5 % and 1 %).** A sampler of
`pg_stat_activity` at 10 Hz says the sessions' server-side time is **71 to 91 %
WAL flush wait at 4 and 8 terminals, 79 % at 16, and 60 % flush plus 34 %
row-lock wait at 32**: PostgreSQL's curve is bound by the commit sync up to 16
terminals and picks up the hot warehouse and district rows only at 32, and
even then it is still rising. This is the PostgreSQL floor for the KDS file,
nothing finer (`bench/README.md` rule 4): PostgreSQL has 8 CPUs at every cell
while KDS's cores vary from 2 to 16.

Measured by `ck-tester` in the worktree `agent-acfdcde6a78208da6` on branch
`worktree-agent-acfdcde6a78208da6`. No engine code and no harness source
changed; **the KDS test suite was not executed here** (no KDS binary is in
this measurement). Nothing in the tree under test is a KDS server: the
commit stamps the harness and the documents.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-29, 07:47 to 08:00 UTC (10 measured cells at about 1 minute each, one collided start discarded, see "What was cut") |
| Branch, commit | `worktree-agent-acfdcde6a78208da6`, `23e092f1b` = `v3.5.1-124-g23e092f1b` (`git describe --tags`); tree clean at the start (this file and its archive are the only additions) |
| Server under test | PostgreSQL 18.7 (Debian 18.7-1.pgdg13+5), image `docker.io/library/postgres:18` (id `71351f08f4be`), run by `tools/eqbench/servers.sh pg-up 15802` (no `profile`): **defaults** (`shared_buffers` 128 MB, `max_wal_size` 1 GB, `synchronous_commit = on`, `fsync = on`, `wal_sync_method = fdatasync`, `max_connections` 100, `io_method` default), `--encoding=UTF8 --locale=C`, host networking, trust auth. `nondefault-settings.txt` per run in the archive lists only paths, the port and the listen address. **A fresh container and a fresh database a cell** (`pg-down` then `pg-up`) |
| Harness | `eqbench` copy at `~/bench-runs/core-scaling/bin/eqbench`, `sha256` `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50` = the KDS file's stamp; `git diff 7328873d0 HEAD -- tools/eqbench/src` is empty. Not rebuilt. `--engine pg --scenario s5 --seed 1 --set terminals=<t> warehouses=8 seconds=40 alone=50 warmup=10`; terminal `t` homes on warehouse `1 + t mod 8`; the KDS file's flags, one for one |
| CPU placement | Host: Intel Core Ultra 7 270K Plus, 24 CPUs, **CPUs 0 to 7 P-cores, 8 to 23 E-cores**, governor `powersave`. **Every PostgreSQL process on CPUs 0-7** (`servers.sh pin eq-pg 0-7` after `pg-up`, so the backends forked later inherit it), the harness on CPUs 16-23 (as in the KDS cells), **the sampler's `psql`s on CPUs 8-15** (`taskset` inside the container). `--server-cpu cgroup:<container scope>` counts server CPU |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T $HOME`; the container's `/var/lib/postgresql` is an anonymous volume on the same device, confirmed by `df -T` inside it). The KDS cells' data files are on the same device. Never tmpfs |
| Build type | Not applicable: a stock PostgreSQL image. The harness is the Release copy the KDS file used |
| Port | 15802 (chosen; free before each cell; the other projects' containers on this host were not touched and were idle) |
| Host load, per run | `host.txt` in the archive: 1-minute load 0.60 to 7.53 at each run's start (the earlier cell's tail, my own), **no build or test process in any cell**. No quiet-gate hold |
| Order | P4, P8, P16, P32, then P4b, P8b, P16b, P32b, then P8c and P4c (`status` in the archive). Not interleaved: the order is in the cell names, and it matters (see "Noise") |
| Verification | **Every run (10 of 10) returned 0 and passed all five of scenario 5's consistency checks** (`warehouse-ytd`, `district-next-order`, `order-line-count`, `stock-ytd`, `customer-balance`). `transactions_failed` 0 in all 10 runs, `errors {}` in every phase, deadlocks 0 in the mix window of every run (`pg_stat_database.deadlocks`) |
| Rule | Throughput is the mix phase's `throughput_ops` over 40 s (a transaction a count, all five kinds); a run's percentiles are the mix's all-kinds latency; spread = (max - min) / mean over a cell's runs. A difference smaller than the spread of the cell it is read against is not a finding |
| Time | 13 minutes from the first cell to the last, inside the 20-minute stage budget; the analysis is outside it |

## The finding: PostgreSQL scales on this mix where KDS stops, and is 1.4 to 2.5 times the KDS cell it is matched to

Series A of the KDS file gives each KDS core two terminals; PostgreSQL has
8 CPUs throughout, so the matched cells compare *terminals*, not cores. The
KDS columns are copied from `results-core-scaling-v3.5.1-120-g4ca8ec4ea.md`
(cited, not re-measured here).

| terminals | PostgreSQL runs, tps | PG mean tps | PG mean new orders/min | PG spread | KDS cell (cores), mean tps | KDS new orders/min | PG / KDS |
|---|---|---|---|---|---|---|---|
| 4 | 4,360, 2,985, 3,192 | 3,512 tps | 93,889 | 39 % | 2 cores: 1,966 | 52,413 | 1.79x |
| 8 | 6,565, 3,083, 4,679 | 4,776 tps | 127,900 | 73 % | 4 cores: 3,376 | 90,208 | 1.41x |
| 16 | 6,204, 5,900 | 6,052 tps | 161,563 | 5 % | 8 cores: 3,535 | 94,419 | 1.71x |
| 32 | 7,776, 7,852 | 7,814 tps | 208,515 | 1 % | 16 cores: 3,575 | 95,567 | 2.19x |

The 32-terminal series of the KDS file puts the same offered load on 2, 4, 8
and 16 cores. PostgreSQL's 7,814 tps on 8 CPUs against them:

| KDS cores at 32 terminals | KDS mean tps | KDS spread | PostgreSQL 7,814 tps / KDS |
|---|---|---|---|
| 2 | 3,170 tps | 18 % | 2.47x |
| 4 | 3,650 tps | 27 % | 2.14x |
| 8 | 3,561 tps | 4 % | 2.19x |
| 16 | 3,514 tps | 21 % | 2.22x |

Read as the floor and nothing finer: PostgreSQL is in the same league and
then some, and **the KDS plateau at about 3.5k tps is not a property of the
mix**: the same 8 warehouses, 10 districts each and the same 32 terminals
let PostgreSQL commit 7.5k transactions a second (7,504 and 7,559 commits a
second in the `pg_stat_database` counter over the mix window, which also
counts the harness's reads). A cell where PostgreSQL's spread (39 %, 73 %)
exceeds its distance from KDS's cell (1.41x at 8 terminals) is not a
finding; the 16- and 32-terminal ratios are, the spreads being 5 % and 1 %.

### Noise

The floor from inside the run is **39 % at 4 terminals and 73 % at 8**, and
it is not Gaussian: at 8 terminals the three runs read 6,565, 4,679 and
3,083 tps, and the order of the runs matters (the first cell of each
count, run in the first four minutes of the session, was the fastest; the
runs after were slower). The counter that moves with it is the WAL fsync
rate: **3,686, 2,634 and 1,724 fsyncs a second** at 8 terminals, **3,510,
2,495, 2,358** at 4, against a flat commits-per-fsync ratio inside a cell
(1.75 at 8 terminals in all three, 1.22 to 1.27 at 4). **So at 4 and 8
terminals the throughput is the device's fsync rate times a fixed
group size, and the fsync rate drifted by up to 2.1x between runs of one
configuration on one device.** Why it drifts (the device's write cache, the
filesystem journal, a checkpoint falling inside the window under
`max_wal_size` = 1 GB at 15 to 30 MB/s of WAL) is **not isolated**: the
check is a run of `fio --fsync=1` interleaved with the cells. At 16 and 32
terminals the groups are larger (2.8 and 3.4 commits per fsync), more
sessions are waiting on the same flush, and two runs agree to 5 % and 1 %.
The KDS file's run order and device state were different; no cross-engine
difference smaller than these floors is claimed.

## Where PostgreSQL's time goes: the flush to 16 terminals, then the flush and the row locks together

The harness's own wait sampler needs `pg_stat_statements` (the `profile`
pass) and the timed pass has none (`tools/eqbench/README.md`), so the cells
were sampled from outside: one `psql` per cell inside the container,
pinned to CPUs 8-15, running `pg_stat_activity` (client backends only,
grouped by state and wait event) every 100 ms through `\watch 0.1` into
`waits.txt`, and a second one reading `pg_stat_io` (WAL writes and fsyncs),
`pg_stat_database` and `pg_stat_wal` every second into `counters.txt`. The
window of each run is its mix phase, the 40 s ending at the last sample with
at least `terminals + 1` client sessions (401 samples a window, so 10 Hz
held). A share is the fraction of **session-time samples**: every client
backend of the harness counted once a sample, in whatever state it was.

| run | terminals | tps | commit flush | row lock | CPU (no wait event) | client read | idle in transaction | idle | active | **flush, of active** | **row lock, of active** | CPU, of active | fsyncs a second | commits per fsync |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| P4 | 4 | 4,360 tps | 28.4 % | 0.0 % | 8.2 % | 3.5 % | 25.3 % | 34.6 % | 40.1 % | 71 % | 0 % | 20 % | 3,510 | 1.22 |
| P4b | 4 | 2,985 tps | 36.2 % | 0.0 % | 6.7 % | 3.2 % | 18.5 % | 35.4 % | 46.1 % | 78 % | 0 % | 15 % | 2,358 | 1.27 |
| P4c | 4 | 3,192 tps | 36.6 % | 0.0 % | 6.2 % | 2.2 % | 19.5 % | 35.4 % | 45.1 % | 81 % | 0 % | 14 % | 2,495 | 1.25 |
| P8 | 8 | 6,565 tps | 42.5 % | 0.0 % | 6.4 % | 5.9 % | 22.9 % | 22.1 % | 55.0 % | 77 % | 0 % | 12 % | 3,686 | 1.75 |
| P8b | 8 | 3,083 tps | 59.0 % | 0.0 % | 3.7 % | 2.2 % | 13.1 % | 21.9 % | 65.0 % | 91 % | 0 % | 6 % | 1,724 | 1.76 |
| P8c | 8 | 4,679 tps | 47.0 % | 0.0 % | 5.6 % | 4.8 % | 19.2 % | 22.8 % | 58.0 % | 81 % | 0 % | 10 % | 2,634 | 1.75 |
| P16 | 16 | 6,204 tps | 54.5 % | 6.8 % | 4.2 % | 2.9 % | 14.2 % | 16.7 % | 69.2 % | 79 % | 10 % | 6 % | 1,962 | 2.82 |
| P16b | 16 | 5,900 tps | 56.7 % | 8.1 % | 4.1 % | 2.6 % | 14.6 % | 13.8 % | 71.6 % | 79 % | 11 % | 6 % | 2,040 | 2.83 |
| P32 | 32 | 7,776 tps | 46.4 % | 26.3 % | 2.0 % | 2.4 % | 13.8 % | 8.6 % | 77.6 % | 60 % | 34 % | 3 % | 2,177 | 3.45 |
| P32b | 32 | 7,852 tps | 44.8 % | 25.3 % | 2.3 % | 3.0 % | 15.6 % | 9.0 % | 75.5 % | 59 % | 33 % | 3 % | 2,204 | 3.43 |

"Commit flush" is `LWLock:WALWrite` plus `IO:WalSync`, `IO:WalWrite`,
`IO:WalInitSync` and `IO:WalInitWrite`: a backend waiting for the WAL write
lock is waiting for another backend's `fdatasync` to cover its commit record,
so both are one wait, the durability wait. "Row lock" is
`Lock:transactionid` plus `Lock:tuple`. "Active" is every session sample in
state `active`; "idle in transaction" is a session between two statements of
one transaction (the client's and the socket's time), "idle" a session
between transactions (the harness's own work: the terminals have no think
time).

Four readings.

1. **At 4 to 16 terminals the flush is 71 to 91 % of a session's server-side
   time and nothing else comes close.** At 32 terminals it is still 59 to
   60 %. `LWLock:WALWrite` alone is the larger part of it from 8 terminals on
   (34 % of session time at 8, 50 % at 16, 43 % at 32): the backends queue on
   the single WAL write lock while one of them flushes, which is PostgreSQL's
   group commit.
2. **PostgreSQL's group commit is what scales it.** Commits per fsync rise
   1.25, 1.75, 2.8, 3.4 as terminals go 4, 8, 16, 32, while fsyncs a second
   stay in 1.7k to 3.7k: throughput goes 2.2x between 4 and 32 terminals
   (the means, 3,512 to 7,814 tps) because each flush carries more commits,
   not because more flushes happen. The KDS file's ranked candidate for its
   plateau is the single sync gate; **KDS's `wal_syncs` was not read in that
   run, so what group size KDS reached is not known.** This file does not
   say KDS's group is smaller, only that PostgreSQL's grows to 3.4 and its
   throughput follows.
3. **Hot-row locks enter at 16 terminals and are a third of server time at
   32.** `Lock:transactionid` is 6.8 to 8.1 % of session time at 16
   terminals and 25 to 26 % at 32, with `Lock:tuple` another 3 %: terminals
   homed on the same warehouse (32 terminals on 8 warehouses is 4 each) and
   the same district meet on `w_ytd` and `d_next_o_id`. At 4 and 8 terminals
   (at most one terminal a warehouse) the samples saw none. The row lock and the
   flush are not independent: a session waiting on `transactionid` waits for
   the holder's transaction to end, and the holder is, a large part of the
   time, in its own commit flush. At 32 terminals the commit share fell from
   79 % of active time to 60 % because the lock wait displaced it, and
   throughput still rose 29 %, so the **hot rows slow each session but did
   not stop the flush from carrying more commits**.
4. **The CPU is not the bound.** The server's cgroup used 0.74 to 1.02 cores
   at 4 terminals, 0.88 to 1.66 at 8, 2.0 to 2.1 at 16 and **3.05 of 8 at
   32** (derived: server CPU per operation x tps; 235 to 392 us an
   operation; includes the sampler's `psql`s), 38 % of the CPUs granted.
   The harness used 138 to 190 us an operation, 1.5 CPUs of its 8 at 32
   terminals.

**The key question, answered for PostgreSQL**: it is bound by the commit
sync at every cell up to 16 terminals (71 to 91 % of active time) and by the
commit sync together with hot-row locks at 32 (60 % and 34 %), and it does
not flatten in the range measured because its group commit absorbs a larger
population per flush. Whether it flattens past 32 terminals was not run.

**What this says about the KDS plateau, bounded**: the KDS file measured
commit wait at 57 to 70 % of the mean transaction at every cell and lock
wait at 0 to 8 %, and ranked the single sync gate first and the hot rows
second. PostgreSQL on the same device and mix shows the same *ordering* of
the two (flush first, row locks second and only from 16 terminals) and
**does not show a plateau**; with the hot rows being the same rows in both
engines, a plateau from row contention alone is not what the PostgreSQL data
suggest, and the KDS file's first hypothesis (the shared sync path) is the
one this run leaves standing. It does not test it: only the `wal_syncs`
delta over a KDS cell and the KDS cells at `durability = relaxed` do (the
KDS file's own next measurements, 1 and 2).

**Caveats on the split.** (1) 10 Hz sampling of 401 windows a run;
`pg_stat_activity` is read without a snapshot lock, so a sample is a
consistent-enough instant but not exact. (2) The sampler runs in the server's
cgroup, so the server CPU figure carries it, and **its perturbation of
throughput was not measured**: no cell was run without it (the cut below).
(3) A wait in `Client:ClientRead` inside an `active` session (2 to 6 %) is
the backend waiting for the next protocol message of a pipelined statement,
the client's time, and is counted in "active" here. (4) The shares are of
session-time, a count of states and not of microseconds; a transaction's
latency is not decomposed per kind.

## Latency, every run

Mix phase, all five transaction kinds, 40 s a run, closed loop. p0 is the
fastest transaction (an order-status read, 80 to 96 us at every cell, the
same as the KDS cells' 73 to 136 us); the body and tail grow with the
terminal count.

| run | terminals | tps | ops | p0 | p25 | p50 | p95 | p99 | failed | harness CPU a transaction |
|---|---|---|---|---|---|---|---|---|---|---|
| P4 | 4 | 4,360 tps | 174,419 | 83 us | 277 us | 554 us | 1,669 us | 11,177 us | 0 | 138 us |
| P4b | 4 | 2,985 tps | 119,384 | 81 us | 287 us | 648 us | 3,400 us | 12,688 us | 0 | 150 us |
| P4c | 4 | 3,192 tps | 127,717 | 80 us | 285 us | 624 us | 2,929 us | 12,552 us | 0 | 143 us |
| P8 | 8 | 6,565 tps | 262,627 | 81 us | 352 us | 637 us | 3,044 us | 12,298 us | 0 | 144 us |
| P8b | 8 | 3,083 tps | 123,344 | 85 us | 364 us | 779 us | 12,568 us | 16,581 us | 0 | 184 us |
| P8c | 8 | 4,679 tps | 187,152 | 83 us | 359 us | 701 us | 11,064 us | 13,302 us | 0 | 155 us |
| P16 | 16 | 6,204 tps | 248,243 | 94 us | 451 us | 963 us | 11,961 us | 15,786 us | 0 | 173 us |
| P16b | 16 | 5,900 tps | 236,007 | 93 us | 455 us | 988 us | 12,560 us | 17,293 us | 0 | 173 us |
| P32 | 32 | 7,776 tps | 311,041 | 92 us | 917 us | 1,645 us | 13,835 us | 20,501 us | 0 | 190 us |
| P32b | 32 | 7,852 tps | 314,142 | 96 us | 918 us | 1,640 us | 13,816 us | 19,600 us | 0 | 190 us |

PostgreSQL's p99 is 11 to 13 ms at 4 and 8 terminals and 16 to 21 ms at 16
and 32, against the KDS file's 44 to 91 ms at 32 terminals. The p95 jumps
from 1.7 to 3.4 ms (4 terminals, and P8) to 11 to 14 ms (P8b, P8c and 16
terminals up); a commit that waits behind a slow flush would explain it, and
the slow-fsync runs P8b and P8c are the ones carrying it at 8 terminals, but
**the tail's cause was not isolated** (a checkpoint inside the window is the
other candidate). Little's law
checks: 32 terminals / 7,800 tps = 4.1 ms, the measured mean 4,075 to
4,115 us.

## Per-kind latency, every run

Mean / p50 / p99 in microseconds, mix phase. `new-order-rollback` is the
1 % of new orders the scenario rolls back on an invalid item.

| run | new-order | payment | order-status | delivery | stock-level | new-order-rollback |
|---|---|---|---|---|---|---|
| P4 | 1,298 / 909 / 11,701 | 523 / 279 / 4,059 | 127 / 107 / 829 | 2,260 / 1,652 / 12,935 | 368 / 342 / 1,048 | 694 / 673 / 1,650 |
| P4b | 1,907 / 989 / 13,496 | 774 / 290 / 11,488 | 155 / 109 / 1,211 | 3,266 / 1,700 / 14,631 | 415 / 362 / 1,453 | 759 / 687 / 2,568 |
| P4c | 1,750 / 964 / 13,293 | 730 / 287 / 11,465 | 162 / 109 / 1,177 | 3,318 / 1,680 / 14,745 | 403 / 353 / 1,374 | 743 / 678 / 2,175 |
| P8 | 1,714 / 987 / 13,022 | 701 / 358 / 11,341 | 152 / 117 / 1,148 | 3,147 / 1,761 / 14,540 | 411 / 372 / 1,408 | 762 / 707 / 2,625 |
| P8b | 3,562 / 1,124 / 17,550 | 1,638 / 368 / 14,075 | 224 / 123 / 1,557 | 6,661 / 2,008 / 23,063 | 502 / 411 / 1,712 | 960 / 804 / 3,361 |
| P8c | 2,397 / 1,038 / 13,928 | 1,010 / 362 / 11,717 | 240 / 129 / 1,686 | 4,336 / 1,836 / 17,980 | 451 / 389 / 1,621 | 796 / 743 / 2,554 |
| P16 | 3,497 / 1,397 / 17,896 | 1,672 / 477 / 13,986 | 185 / 148 / 876 | 6,742 / 2,508 / 34,081 | 445 / 418 / 1,106 | 1,130 / 999 / 5,400 |
| P16b | 3,722 / 1,429 / 17,954 | 1,797 / 485 / 15,179 | 185 / 149 / 809 | 6,204 / 2,653 / 24,926 | 445 / 413 / 1,079 | 1,314 / 993 / 4,681 |
| P32 | 4,870 / 2,143 / 22,141 | 3,432 / 1,121 / 17,867 | 309 / 188 / 2,462 | 10,405 / 6,681 / 93,440 | 796 / 509 / 3,451 | 2,108 / 1,403 / 13,971 |
| P32b | 4,829 / 2,123 / 20,495 | 3,342 / 1,126 / 17,366 | 275 / 179 / 1,931 | 10,868 / 6,653 / 73,324 | 794 / 512 / 3,457 | 1,922 / 1,414 / 13,786 |

The read-only kinds (`order-status`, `stock-level`) barely move with the
terminal count (p50 107 to 188 us and 342 to 512 us); the three writers
that touch the district and warehouse rows (`new-order`, `payment`,
`delivery`) carry the queue, and **`delivery` is the worst at 32 terminals**
(p99 73 to 93 ms); it walks all ten districts of a warehouse in one
transaction, which would make it the longest holder of row locks (the
sampler does not split waits by kind, so this is unverified). The KDS file gives
`payment` p50 393 us at A2 and 2.1 to 3.3 ms at 32 terminals, and
`new-order` p50 1.3 ms at A2 and 5.3 to 7.9 ms at 32; PostgreSQL's are 0.3
to 1.1 ms and 0.9 to 2.1 ms at the same terminal counts.

## What was cut

- **Three runs of the 4- and 8-terminal cells and two of the 16- and
  32-terminal cells** (the 20-minute budget held with 10 cells; the other
  cells' noise is 5 % and 1 %, so a third run was spent where the spread
  was 39 % and 73 %). Not run: a cell without the sampler to measure its
  perturbation (the only check that the wait split costs nothing in
  throughput), a cell past 32 terminals (so whether PostgreSQL flattens
  is open), an interleaved `fio --fsync=1` to explain the 2.1x fsync drift,
  **rule 9's size sweep** (the scenario has one scale; the KDS file did not
  vary it either, and the warehouse count is what the lock wait scales with),
  and PostgreSQL with `synchronous_commit = off` (the KDS file's `relaxed`
  analogue, unrun there too).
- **One start discarded.** The first attempt at the second repeat of the
  4-terminal cell (`P4c`) ran while a second copy of the orchestrator
  (started by a watchdog restart racing the first, both mine) was starting
  the same container name: each `pg-down` removed the other's container,
  the harness panicked at the load (`57P01: terminating connection due to
  administrator command`, rc 101, 0 s) and no number was taken from it; the
  directory was deleted and `P4c` re-run alone, after `P8c`. The other nine
  cells ran one at a time (`status` in the archive; `P8c` ran alone: one
  `start` line, one `eqbench` process, rc 0). The collision touched no
  measured cell.
- **Not like for like with the KDS file** (named, not corrected): PostgreSQL
  has 8 P-cores at every cell and KDS 2 to 16 (the 16-core KDS cells had 8
  reactors on E-cores); PostgreSQL's durability is `synchronous_commit = on`
  (a commit returns after its record is flushed), KDS's is `durability =
  group`, and the KDS file's commit wait is its own accounting of
  `commit.wal_flush` where this file's is a sampled share; PostgreSQL's
  client is `postgres` 0.19 on the extended protocol and KDS's is `kwp.rs`
  (`tools/eqbench/README.md`'s table of the three clients); PostgreSQL's
  buffer pool is its 128 MB default (the read wait is small, `IO:DataFileRead`
  at most 0.4 % of session time in every run) and KDS's is 262,144 frames; the KDS cells took the clean-run order A then B
  and PostgreSQL's order is above.
- **The KDS file's baseline** is the only kdbs number cited; there is no
  prior PostgreSQL core-scaling run, so this file is the baseline the next
  one is read against (rule 4).

## What the run teaches

- **The mix itself does not cap at 3.5k tps.** The same 8 warehouses and
  terminals reach 7.8k tps on a durable engine at its defaults: the KDS
  plateau is the engine's, not the workload's. This is the first data point
  on that question and it narrows the KDS file's two candidates: the hot rows
  are shared and PostgreSQL still scales through them, which leaves the KDS
  commit path as the one to isolate (`wal_syncs`, `relaxed`).
- **Group commit is the lever, and it is visible in one counter.**
  PostgreSQL turns 1.25 commits per fsync at 4 terminals into 3.45 at 32 and
  its tps follows, at a constant 2.2k fsyncs a second at 16 and 32. The
  counter to read on KDS is the same one (`wal_syncs` against commits).
- **Device fsync rate is a noisy input of its own.** At 4 and 8 terminals
  one PostgreSQL configuration read 3.1k to 6.6k tps over three runs because
  the fsync rate drifted 2.1x; any KDS-vs-PostgreSQL ratio at those cells
  carries that. The 16- and 32-terminal cells (5 % and 1 %) are the usable
  ones.
- **Row-lock waits start at 16 terminals and are a third of active time at
  32**, and PostgreSQL absorbs them: throughput still rises 29 % from 16 to
  32 terminals. The decision for KDS they bear on is `docs/spec/sched.md` §3's
  "one reactor per core, share nothing" expectation for independent
  warehouses: the PostgreSQL data support the reading that warehouses are
  independent enough to scale on, and that KDS's flatness comes from
  something it shares.

## Reproduce

```
tools/eqbench/servers.sh pg-up 15802 && tools/eqbench/servers.sh pin eq-pg 0-7
taskset -c 16-23 ~/bench-runs/core-scaling/bin/eqbench --engine pg \
  --pg "host=127.0.0.1 port=15802 user=postgres dbname=bench" --scenario s5 --seed 1 \
  --server-cpu cgroup:$(tools/eqbench/servers.sh cgroup eq-pg) \
  --set terminals=<t> --set warehouses=8 --set seconds=40 --set alone=50 --set warmup=10 \
  --json out.json
```

`cell.sh <tag> <terminals>` in the archive does the whole cell (fresh
container, pin, the two samplers, the harness, teardown); `runall.sh`
queues the eight first cells, `runall3.sh` the last two, `watchdog.sh` is
the 60 s watchdog (`watchdog.log`), `analyze.py <runs> <tag>...` makes
`analysis.json` from `out.json`, `waits.txt` and `counters.txt`, and
`tables.py` prints the tables above.

Raw files: `bench/v3.5.1/archive/pg-core-scaling-v3.5.1-124-g23e092f1b/<run>/`
(`out.json`, `host.txt`, `rc`, `stderr`, `pg-version.txt`,
`nondefault-settings.txt`, `tables.txt`, `waits.txt`, `counters.txt`).
