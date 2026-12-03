# FA close - what the milestone's changes cost a statement that never waits

Measured 2026-11-30, 05:07 to 06:28 UTC (the matrix 05:07-05:25 on `8c1b97995`; sections 11 to 13 after), on worktree `fa-what-still-stops-a-core`
(branch `worktree-fa-what-still-stops-a-core`, HEAD `a7e1b2b0b`, tree clean of
tracked changes; untracked: this file, its archive and `tools/fa_close*.py`). The
question is the one `instructions/v3.5.0/workorder-fa-what-still-stops-a-core.md`
sets as FA-R3: a slice costs work that never waits nothing a same-binary control
can show. FA's own stage files price the stalls it removed
(`results-fa-s4-commit-and-carve-v3.5.2-10-ged0ffce03.md`,
`results-fa-s3-s1-s2-purge-index-cold-v3.5.2-14-g8c1b97995.md`); this file does
not repeat them. **No earlier number exists for this shape of measurement; this
file is the baseline a later run is read against.** PostgreSQL was not measured
for this shape.

## Finding

**Final state, read this first.** FA's closing code is **`b9ccf671a` (`v3.5.2-17-gb9ccf671a`)**. The binary measured as E in section 13 (sha256 `981a5ef8c4b2a7dbd2eafc3b93a019c101b0866e1f7349ce0d5fab5f33297ee6`) was built from the tree that commit holds, before the commit was made; no source changed between. It is not a build of the commit itself.

**How the file got there.**
- **The matrix of sections 3 to 8** was measured on `8c1b97995` (`v3.5.2-14-g8c1b97995`), not on the closing code. It found two costs on a statement that never waits: at `cores = 1` an index range of about 2,000 rows, +1.8 % server CPU (+3.0 % in a later 7-round run, 11.10); and at `cores = 4` a walked `UPDATE` that matches nothing, +19 % in section 4's mixture.
- **Section 11** located and bisected them. The `cores = 4` cost is **+12 % to +14 % on a peer core only**; core 0 and the base `eec5268ae` have none. It is absent at `ed0ffce03` (all of FA-S4) and at `4cb5287d3` (plus FA-S3), present at `8c1b97995` (plus FA-S1 and FA-S2), and still present with the write walks' time check taken out (11.8). Nothing in `sys.meta` moves differently but the time inside the poll (11.6), and the commit-order floor is not the whole cause (11.2). A candidate that moves the write slice's clock into the dispatcher and yields the outermost index step every 1,024 descents instead of 256 removed both costs (11.10).
- **`8cc42322c` (`v3.5.2-16-g8cc42322c`)** is that first remedy, committed. **Section 12** is what was measured at it: the peer-core walked `UPDATE` equal to core 0 and to A; at one core no cost outside the same-binary control's spread for the 2,000-row range (D/A median 0.976 and 1.014), the 50,000-row range (0.947 and 0.982, with 1.545 times A's statements/s kept), the 100-row range, the full walk and the walked `UPDATE`; and **one reading that stayed**: the autocommit `INSERT` at one core about +3 % above its control (D/A 1.050 and 1.065, A2/A 1.022, above A in 14 of 14 rounds; about +0.2 us on 6.3 us).
- **`b9ccf671a`** is `8cc42322c` with the dispatcher's new member (the write slice's clock) declared last, so no other member's offset moves. **Section 13** is what was measured at it (as E, 9 interleaved rounds of A, A2, D, E at one core): the point shapes are **inside the same-binary control's spread** (INSERT E/A 0.998 against D/A 1.031, point `UPDATE` 1.014 against 1.060, point `DELETE` 1.004 against 1.039, the 64-key list `UPDATE` 1.000 against 1.032; the point `SELECT` control 0.999), and **the peer-core cost is still zero** (peer cells 1,966 to 1,992 us against core 0's 1,973 to 1,977).
- **Section 13 cannot separate the member's place from copy-to-copy placement.** A2 is the same bytes as A and reads above A in 9 of 9 rounds on the point shapes (1.013 to 1.041), the size of the difference between D and E, and E reads below A2 on every short shape. That the member order removed the `INSERT` reading is a hypothesis consistent with the data, not shown; it would take a second copy each of D and E.

**What was NOT measured at `b9ccf671a`**: everything but section 13's shapes. Section 13 covers the point `SELECT`, `INSERT`, point `UPDATE`, point `DELETE`, the 64-key list `UPDATE`, the walked `UPDATE` and the 2,000-row range at `cores = 1`, and the walked `UPDATE` at `cores = 4`. Not measured: the 100-row and 50,000-row ranges (including the 50,000-row range's statements/s gain, 1.545 times A's at `8cc42322c`), the full walk, the `cores = 4` matrix of section 4 (so the `cores = 4` `INSERT`, range and point reads are B's numbers only), the `group`-durability cell (the one-core group commit change is not priced; it is dominated by the device's sync modes, section 5), `strict`, heap relations, a second session, the 200 / 1K / 10K relation sizes. The shapes of section 12 other than those of section 13 are `8cc42322c`'s numbers.

**What remains unexplained**:
- The mechanism of the peer-core cost is a **hypothesis** (the walk's scratch placement on the thread's stack); the first candidate changed two things at once and no run says which removed the cost or why it hit peer cores only.
- The `cores = 4` `INSERT` reading of section 4 (+6.6 % and +7.0 %, 18 of 18 rounds) **did not reproduce** in the by-core harness (11.4) and is unlocated.
- The one-core `INSERT` reading of section 12 is unattributed (no profile) and its removal at `b9ccf671a` is not separated from copy placement (above).
- The one-core walked `UPDATE` reads **+0.7 % (D/A 1.007, 9 of 9 rounds) and +0.8 % (E/A 1.008, 9 of 9)** over A against A2/A 1.002 (6 of 9): about +15 us on 2,039 us, equal in both candidates, so not changed by the member's place; small and not attributed.

**What FA bought shows in the other column**: a 50,000-row index range reaches the client at 43 to 47 statements/s on B against 28 to 30 on A (B/A 1.52 to 1.60 in 15 of 15 rounds) at the same 15.8 ms of server CPU, because the rows leave at each yield boundary and the client decodes while the server walks (client p50 21.4 ms against 33.4 ms); 1.545 times A's at `8cc42322c`, not measured at `b9ccf671a`. That is overlap, not saved work. Sections 1 to 13 below are the record as measured and keep their conclusions; the tables of sections 3 to 8 are `8c1b97995`'s.

## 1. Stamp

| | |
|---|---|
| Executed | 2026-11-30 05:07-05:25 UTC: pilot 05:07:34 (not reported, archived), cores = 1 set 05:09:23-05:15:28, cores = 4 set 1 05:15:40-05:19:29, set 2 05:21:02-05:24:52. Wall 18 min of the 45 min budget, building none, holding none |
| Branch / worktree | `worktree-fa-what-still-stops-a-core`, worktree `fa-what-still-stops-a-core`, HEAD `a7e1b2b0b` (documents and a Python tool only after `8c1b97995`) |
| Binary B (the commit sections 3 to 8 measured; **not** the closing code, which is `b9ccf671a`; `8cc42322c` is the first remedy, sections 12 and 13) | `8c1b97995`, **`git describe --tags` = `v3.5.2-14-g8c1b97995`** (commit 2026-11-29 23:50:18 -0500). Source copy `/home/ukjin/bench-runs/fa/bin/kds_server-8c1b97995`, mtime 2026-11-29 23:50:46 -0500 (after the commit). Measured from `/home/ukjin/bench-runs/fa/close/bin/kds_server.B`, **sha256 `52b233c76280d4a3f6b44a587dabc4a061039b59d05f1f8799aebb3009d5499e`**, verified before the first run and recorded by every round's JSON |
| Binary A (base) | `eec5268ae`, **`v3.5.2-6-geec5268ae`** (commit 2026-11-29 19:44:15 -0500), source copy mtime 2026-11-29 20:02:52 -0500 (after the commit). Measured from `.../close/bin/kds_server.A`, **sha256 `ca58a1c20d17840de9c11a68b9c19272e0d9671899b85554f45d4e21a1dee0c6`**, verified, recorded by every JSON |
| Control A2 | `.../close/bin/kds_server.A2`, a second copy of A (another inode, the same sha256 `ca58a1c2...`): the noise floor from inside the run |
| Version of record | `v3.5.2`; both describe strings count from it. Release builds (`build-release`, at each commit, built by the session before this run); nothing was built here |
| Host | Intel Core Ultra 7 270K Plus, 24 logical CPUs, P-cores 0-7, Linux 7.3.6-300.fc45. 1-minute load before a server start 0.9 to 2.8 (no `cc1plus`, no build, no suite by this run); recorded per round in the tables |
| Pinning | cores = 1: server `taskset -c 2`, driver CPU 4. cores = 4: `taskset -c 1,2,3,5` and `reactor_cpus = 1,2,3,5`, driver CPU 4 |
| Device | data files and WAL under `/home/ukjin/bench-runs/fa/close/work/`, `/dev/mapper/fedora-root`, **xfs**, on the NVMe (`df -T`); not tmpfs. Binaries on the same disk |
| Server configuration | `cores` 1 or 4, `durability = relaxed` (the `group` cell: session `SET DURABILITY group`, accepted), `buffer_pool_frames = 65536`, `log_level = warn`, `checkpoint_interval_ms` default; a fresh data file and WAL and a fresh server per arm and round |
| Driver | `tools/fa_close.py` (new, untracked), tables by `tools/fa_close_report.py`, `fa_close_matrix.py`, `fa_close_modes.py`; `bench/docs/` not extended (the drivers are documented by their docstrings, and the commit that lands them should add the entry per rule 7) |
| Archive | `bench/v3.5.2/archive/fa-close-v3.5.2-14-g8c1b97995/`: `fa-close-c1.json`, `fa-close-c4.json`, `fa-close-c4b.json` (every round, arm, cell: CPU, statements/s, wall, latency percentiles, sha256, load), `driver-*.log`, `report-*.md`, `matrix-*.md`, `pilot/` (a 7-round, half-size run taken first, not reported), `walkupd-poll-probe.py` |
| Tests | no engine code changed and no test suite was run by this measurement; the suite is the milestone's, not this file's |

## 2. Method

**Interleaved.** A round runs each arm once on its own fresh server, the arm order
rotating by round (A B A2, B A2 A, A2 A B), 15 rounds at cores = 1 and 9 + 9
at cores = 4 (the second set, rounds 10-18, repeats the first without change). A
server loads relation `t (id int64, k int64, w int64) BTREE` with **60,000 rows**
(`k` a permutation of 0..59,999, `CREATE INDEX xk ON t (k)`), waits 1 s, then runs
the twelve shapes in a fixed order. **Server CPU per statement** is the on-CPU
time of every server thread (`/proc/<pid>/task/*/schedstat`, so the WAL writer and
data-sync threads count) over the shape's loop, divided by its statement count;
**statements per second** is the client-observed rate over the same loop, and
is client-bound for the large reads. A relaxed `UPDATE` or `INSERT` is one
autocommit statement, prepared (`C_BIND` of a named parse) except the walks and
the list `UPDATE`, which send their text.

| shape (`cell`) | statement | rows | statements per arm per round |
|---|---|---|---|
| point `SELECT` (`sel`) | `SELECT * FROM t WHERE id = ?` | 1 | 40,000 |
| index range (`rng4`, `rng100`, `rng2000`, `rng50000`) | `SELECT * FROM t WHERE k >= ? AND k < ?` | 4 / 100 / 2,000 / 50,000 | 20,000 / 4,000 / 400 / 40 |
| full walk (`walk`) | `SELECT * FROM t WHERE w = -1` (no index on `w`) | 0 of 60,000 | 600 |
| `INSERT` (`ins`) | `INSERT INTO t VALUES (?, ?, ?)`, ids 1,000,000+ | 1 | 20,000 |
| point `UPDATE` (`upd`) | `UPDATE t SET w = w + 1 WHERE id = ?` | 1 | 40,000 |
| point `DELETE` (`del`) | `DELETE FROM t WHERE id = ?`, the rows `ins` placed | 1 | 20,000 |
| list `UPDATE` (`updlist`) | `... WHERE id IN (64 literal keys)` | 64 | 2,000 |
| walked `UPDATE` (`walkupd`) | `UPDATE t SET w = w WHERE w = -1` | 0 of 60,000 | 600 |
| `group` point `UPDATE` (`grp`) | as `upd`, session `SET DURABILITY group` | 1 | 1,000 |

Every statement's tag and row count is checked as it returns (a wrong one aborts
the run); none did. **Row-set sweep (rule 9)**: the range axis is the sweep
(4, 100, 2,000, 50,000 rows, and the two walks over 60,000); the point shapes do
not scale with rows. 200, 1K and 10K relation sizes were not run (cut: one
relation, 60,000 rows).

**Noise floor, from inside the run.** A2 is the same binary as A, a different
file. Any B/A inside A2/A's range is not a finding. A2 sits **1 to 4 % above A on
the five 5 to 10 us shapes** (A2/A median 1.017 to 1.043, ranges 1.000 to 1.051)
and on both A and A2 the 2,000-row range and the list `UPDATE` come in two modes
(753 to 762 us or 779 to 796 us; 77 to 78 us or 79 to 81 us). So **a difference under
about 4 % on a 5 us statement is not a result**; B/A below is read against that
and against B/A2 where it matters. B is a third file and could carry the same
placement artifact in either direction.

## 3. Results at cores = 1 (15 rounds)

CPU per statement, microseconds; B/A is a ratio of one round's pair. "B above
A" counts rounds. The per-round ratios are in section 6, the per-round
microseconds and statements/s in section 7.

| shape | A, us (min..max) | B, us (min..max) | B/A median (min..max) | B above A | A2/A median (min..max) | reading |
|---|---|---|---|---|---|---|
| point `SELECT` | 5.2..5.3 | 5.1..5.3 | 1.000 (0.985..1.009) | 6 of 15 | 1.017 (1.001..1.030) | no cost (the control path) |
| range, 4 rows | 9.1..9.3 | 9.1..9.3 | 1.003 (0.980..1.014) | 9 | 1.024 (1.013..1.049) | no cost |
| range, 100 rows | 45.0..47.1 | 44.8..46.5 | 0.998 (0.966..1.028) | 6 | 0.999 (0.967..1.033) | no cost |
| range, 2,000 rows | 753.5..796.3 | 768.2..809.2 | 1.018 (0.971..1.060) | 12 | 0.998 (0.949..1.037) | **+1.8 %, about +14 us**: low mode B 768-773 against A 753-762 and A2 754-766, outside the control; B/A of medians 1.028 |
| range, 50,000 rows | 15,610..16,938 | 15,465..16,764 | 0.991 (0.922..1.060) | 5 | 0.995 (0.925..1.038) | no cost; statements/s 1.52 to 1.60 times A's (table below) |
| full walk, 0 rows | 621.6..632.6 | 620.1..631.8 | 0.997 (0.981..1.013) | 4 | 1.001 (0.984..1.008) | no cost |
| `INSERT` | 6.2..6.4 | 6.2..6.6 | 1.001 (0.981..1.049) | 8 | 1.027 (1.015..1.044) | no cost |
| point `UPDATE` | 5.9..6.1 | 5.9..6.2 | 1.013 (0.964..1.032) | 12 | 1.043 (1.025..1.051) | inside the control: not a result |
| point `DELETE` | 5.3..5.4 | 5.3..5.4 | 0.999 (0.984..1.021) | 7 | 1.028 (1.015..1.044) | no cost |
| 64-key list `UPDATE` | 77.0..80.2 | 77.8..79.3 | 0.997 (0.980..1.018) | 7 | 1.016 (0.998..1.043) | no cost |
| walked `UPDATE`, 0 rows | 2,027.6..2,055.2 | 2,035.4..2,067.4 | 1.001 (0.992..1.014) | 10 | 1.001 (0.988..1.011) | no cost |

The 50,000-row range, the one shape FA-S1 changed visibly, in statements per
second (client-observed, derived per round as the driver's count over its wall;
each arm's 40 statements a round):

| | A | A2 | B | B/A, 15 rounds |
|---|---|---|---|---|
| statements/s, 15 rounds | 28 to 30 | 29 to 30 | 43 to 47 | 1.52 to 1.60 |
| client latency p50, p0..p99 | 33.4 ms (32.8..37.4) | 33.2 ms (32.7..38.0) | 21.4 ms (20.8..24.1) | |

Client latency percentiles, medians across the 15 rounds of each round's
percentile, microseconds; the full table with every shape and arm is in section 8
(point statements: p0 12 to 16, p99 15 to 24 for all three arms, indistinguishable;
`group` below).

| shape | arm | n a round | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|---|
| point `SELECT` | A / B | 40,000 | 16 / 16 | 16 / 16 | 16 / 16 | 17 / 17 | 18 / 18 |
| range, 2,000 rows | A / B | 400 | 1,428 / 1,426 | 1,588 / 1,616 | 1,672 / 1,701 | 1,819 / 1,846 | 1,872 / 1,889 |
| range, 50,000 rows | A / B | 40 | 32,788 / 20,839 | 33,178 / 21,238 | 33,369 / 21,393 | 35,945 / 23,595 | 37,418 / 24,122 |
| walked `UPDATE`, 0 rows | A / B | 600 | 2,064 / 2,060 | 2,193 / 2,203 | 2,215 / 2,223 | 2,285 / 2,293 | 2,342 / 2,354 |

**Where the time goes (rule 3)**: this is a CPU-cost A/B of statements that do not
wait, so there is no wait decomposition to give. The client round trip is the
difference between a statement's latency (13 to 16 us for a point statement) and
its server CPU (5 to 7 us); no lock, conflict, read or durability wait is in a
`relaxed` cell.

## 4. Results at cores = 4 (9 + 9 rounds)

One session on a 4-reactor server (the placer chose the core; which one was not
recorded). CPU per statement, microseconds; B/A medians of the two sets.

| shape | A, us (min..max, both sets) | B, us | B/A median, set 1 / set 2 | B above A, of 18 | A2/A median, set 1 / set 2 | reading |
|---|---|---|---|---|---|---|
| point `SELECT` | 5.9..6.1 | 5.8..6.0 | 0.991 / 0.980 | 4 | 1.019 / 1.020 | no cost |
| range, 4 rows | 10.1..10.5 | 10.0..10.4 | 0.989 / 0.994 | 4 | 1.019 / 1.027 | no cost |
| range, 100 rows | 51.1..55.5 | 50.9..53.4 | 0.996 / 0.996 | 6 | 1.007 / 1.011 | no cost |
| range, 2,000 rows | 881..967 | 895..959 | 1.017 / 1.007 | 13 | 1.010 / 1.006 | +0.7 to +1.7 %: inside the spread here (it was outside at cores = 1) |
| range, 50,000 rows | 18,607..20,656 | 18,313..19,659 | 0.972 / 0.973 | 1 | 1.004 / 0.999 | **-2.7 % CPU**, outside the control in both sets |
| full walk, 0 rows | 661..674 | 650..661 | 0.981 / 0.978 | 0 | 1.007 / 1.003 | **-2 %**, 18 of 18 rounds B below A |
| `INSERT` | 7.2..7.4 | 7.6..7.9 | 1.066 / 1.070 | 18 | 1.029 / 1.021 | **+6.6 to +7.0 %** (+0.5 us); the control copy is +2 to +3 % above A, so B is about +3 to +4 % above it |
| point `UPDATE` | 6.8..7.1 | 6.7..6.9 | 0.986 / 0.989 | 2 | 1.030 / 1.031 | no cost |
| point `DELETE` | 6.1..6.3 | 6.0..6.2 | 0.995 / 0.997 | 5 | 1.023 / 1.026 | no cost |
| 64-key list `UPDATE` | 92.6..104.7 | 91.6..101.4 | 0.887 / 0.976 | 3 | 0.955 / 0.985 | both arms two-moded (93 / 104 us); not shown |
| walked `UPDATE`, 0 rows | 2,372..2,427 | 2,399..2,861 | 1.187 / 1.192 | 18 | 1.000 / 1.003 | **+19 %** in 15 of 18 rounds (+0.44 to +0.49 ms, 2.83 to 2.86 ms against 2.37 to 2.43); the other 3 rounds 2.40 ms, equal to A |

Walked `UPDATE`, statements/s: A 389 to 397, A2 385 to 396, B 334 to 337 in the 15
affected rounds (0.848 to 0.860 of A) and 393 to 394 in the other three. Client
p50 of that cell: A 2,525 us, A2 2,525 us, B 2,969 us (set 1 medians).
A probe afterwards (`walkupd-poll-probe.py`, one server per binary, 200 such
statements, `sys.meta` before and after) reads the same count of foreground polls
on A and B at both core counts (1,201 more each), and **foreground polled time
higher on B at cores = 4 only** (A 541 ms, B 618 ms over the 200; at cores = 1
A 380 ms, B 381 ms). So the extra is time inside polls, not extra yields. Which
code it is, and why 3 of 18 rounds and no round at cores = 1 miss it, was not
found: **unexplained, unverified**. A hypothesis, not tested: at cores = 4 the
statement's walk (2.4 ms) crosses the 2 ms slice that cores = 1's (1.95 ms) does
not.

## 5. The `group` cell is a device reading, not a cost reading

One-core `group` point `UPDATE` (FA's change 2) ran in two modes in every arm,
whatever the binary: about 10 us and 6,400 to 6,600 statements/s, or about 24 us
and 2,500 statements/s (the device's sync in its fast or slow state; FA-S4's file
and the host rule above). The interleave does not hold the mode: B was in the
fast mode in 9 of 15 rounds, A in 5, A2 in 7.

| arm | rounds fast mode (CPU < 15 us) | fast mode CPU us, median (min..max) | fast mode statements/s | rounds slow mode | slow mode CPU us, median (min..max) | slow mode statements/s |
|---|---|---|---|---|---|---|
| A | 5 | 10.5 (9.0..11.2) | 6,587 (6,433..7,286) | 10 | 24.5 (18.1..28.5) | 2,525 (2,251..2,790) |
| B | 9 | 10.8 (9.6..13.2) | 6,560 (4,382..6,911) | 6 | 27.5 (25.0..33.6) | 2,511 (2,079..2,799) |
| A2 | 7 | 11.0 (9.6..11.2) | 6,418 (6,049..6,960) | 8 | 24.5 (21.6..28.9) | 2,522 (2,025..2,808) |

Fast mode: B 10.8 against A 10.5 and A2 11.0, no difference. **Slow mode: B's
median CPU is 12 % above A's and A2's** (27.5 against 24.5) with overlapping
ranges, 6 rounds of B against 10 and 8; the pilot (half-size, archived) shows the
same sign (B 21.1, A 16.5, A2 18.7, 4 / 2 / 4 rounds). Statements/s are equal in
the slow mode. **A tendency of about +3 us in the writer-sync mode at one core,
not established** by 6 rounds in a mode the device chooses. Percentiles over
all 15 rounds, microseconds: p99 A 10,958, A2 10,726, B **421**, p95 A 431, B 293
(the p99 is the slow device mode's tail and its share of rounds differs by arm,
so it is not a finding about B). At cores = 4 the cell's modes (statements/s about
2,100 to 2,500 or 6,300 to 6,900) are also the device's and are not read; its
rows are in section 8.

## 6. Per-round B/A ratios

### Cores = 1, rounds 1-15



| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1.005 | 1.014 | 1.028 | 1.058 | 1.060 | 0.997 | 1.022 | 1.002 | 0.995 | 0.988 | 1.001 | 2.686 |
| 2 | 1.000 | 1.008 | 0.997 | 1.016 | 0.990 | 0.995 | 1.049 | 0.995 | 1.007 | 1.006 | 1.000 | 0.501 |
| 3 | 0.990 | 1.001 | 0.966 | 0.982 | 0.931 | 1.005 | 0.989 | 1.013 | 0.988 | 0.988 | 1.004 | 1.146 |
| 4 | 0.985 | 0.987 | 0.991 | 1.018 | 0.991 | 0.997 | 1.005 | 1.022 | 0.986 | 1.018 | 1.000 | 1.187 |
| 5 | 1.007 | 1.005 | 1.028 | 1.060 | 1.041 | 1.000 | 1.001 | 1.012 | 1.008 | 1.004 | 1.004 | 0.446 |
| 6 | 1.000 | 1.003 | 0.998 | 1.019 | 0.989 | 0.995 | 1.024 | 0.994 | 0.994 | 0.992 | 1.010 | 0.386 |
| 7 | 0.999 | 0.989 | 0.994 | 1.018 | 0.985 | 0.999 | 1.014 | 1.032 | 1.021 | 0.988 | 1.001 | 0.994 |
| 8 | 1.003 | 1.009 | 1.000 | 1.026 | 0.995 | 0.997 | 0.994 | 1.023 | 1.008 | 0.980 | 1.010 | 2.879 |
| 9 | 0.988 | 0.995 | 1.024 | 1.056 | 1.031 | 1.006 | 0.993 | 0.964 | 0.986 | 0.994 | 0.999 | 0.960 |
| 10 | 1.007 | 0.994 | 0.997 | 1.018 | 0.993 | 0.993 | 1.004 | 1.019 | 1.011 | 0.992 | 1.012 | 0.387 |
| 11 | 1.008 | 1.011 | 1.000 | 1.015 | 0.985 | 1.001 | 0.994 | 1.028 | 1.002 | 1.017 | 1.001 | 3.210 |
| 12 | 1.009 | 1.012 | 1.015 | 1.047 | 1.021 | 0.999 | 0.997 | 1.004 | 0.999 | 1.000 | 0.999 | 0.400 |
| 13 | 0.998 | 1.014 | 1.003 | 1.026 | 1.031 | 0.981 | 0.982 | 1.015 | 0.984 | 1.016 | 0.992 | 0.439 |
| 14 | 0.993 | 0.993 | 0.966 | 0.971 | 0.922 | 1.013 | 0.981 | 1.011 | 0.996 | 0.997 | 1.005 | 0.602 |
| 15 | 0.996 | 0.980 | 0.967 | 0.988 | 0.955 | 0.995 | 1.007 | 1.024 | 1.003 | 1.009 | 1.014 | 1.188 |

**A2/A server CPU per statement (same-binary control)**, one row a round (no unit: a ratio)

| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1.010 | 1.035 | 1.002 | 1.002 | 0.998 | 0.997 | 1.025 | 1.035 | 1.023 | 1.007 | 1.004 | 2.570 |
| 2 | 1.027 | 1.024 | 0.967 | 0.949 | 0.925 | 1.001 | 1.033 | 1.040 | 1.044 | 1.016 | 1.004 | 0.990 |
| 3 | 1.001 | 1.031 | 0.986 | 0.985 | 0.960 | 1.008 | 1.030 | 1.033 | 1.022 | 1.003 | 1.002 | 0.482 |
| 4 | 1.029 | 1.013 | 0.994 | 0.998 | 0.996 | 1.004 | 1.027 | 1.051 | 1.025 | 1.041 | 0.998 | 1.000 |
| 5 | 1.009 | 1.023 | 1.003 | 1.011 | 1.008 | 0.999 | 1.023 | 1.050 | 1.035 | 1.031 | 1.004 | 1.078 |
| 6 | 1.001 | 1.033 | 1.033 | 1.031 | 1.029 | 1.001 | 1.017 | 1.040 | 1.028 | 1.016 | 1.011 | 0.910 |
| 7 | 1.018 | 1.037 | 0.999 | 0.997 | 0.994 | 1.001 | 1.041 | 1.043 | 1.038 | 1.023 | 0.988 | 0.860 |
| 8 | 1.025 | 1.029 | 1.005 | 1.009 | 1.010 | 1.002 | 1.035 | 1.046 | 1.039 | 0.998 | 1.002 | 1.054 |
| 9 | 1.010 | 1.019 | 1.031 | 1.037 | 1.038 | 1.006 | 1.015 | 1.025 | 1.015 | 1.010 | 0.999 | 2.206 |
| 10 | 1.030 | 1.019 | 0.999 | 1.004 | 1.002 | 1.008 | 1.030 | 1.042 | 1.028 | 1.011 | 1.003 | 0.381 |
| 11 | 1.024 | 1.024 | 1.007 | 1.006 | 0.995 | 0.999 | 1.023 | 1.040 | 1.028 | 1.032 | 1.001 | 1.056 |
| 12 | 1.017 | 1.049 | 0.990 | 0.992 | 0.991 | 0.998 | 1.032 | 1.044 | 1.035 | 1.013 | 0.996 | 0.455 |
| 13 | 1.029 | 1.017 | 0.980 | 0.965 | 0.964 | 0.984 | 1.017 | 1.050 | 1.020 | 1.028 | 0.994 | 1.186 |
| 14 | 1.005 | 1.025 | 0.971 | 0.955 | 0.935 | 1.001 | 1.022 | 1.048 | 1.028 | 1.036 | 0.997 | 0.607 |
| 15 | 1.017 | 1.015 | 0.973 | 0.983 | 0.974 | 0.997 | 1.044 | 1.046 | 1.031 | 1.043 | 0.996 | 1.064 |

**B/A statements per second**, one row a round (no unit: a ratio)

| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1.013 | 0.994 | 0.988 | 0.971 | 1.517 | 1.024 | 1.001 | 1.008 | 1.020 | 1.026 | 1.015 | 0.402 |
| 2 | 0.993 | 0.994 | 1.009 | 1.001 | 1.585 | 0.999 | 0.978 | 1.058 | 1.005 | 1.050 | 1.002 | 1.865 |
| 3 | 1.005 | 0.997 | 1.029 | 1.013 | 1.601 | 0.999 | 1.044 | 1.027 | 1.007 | 1.001 | 0.997 | 1.002 |
| 4 | 1.001 | 1.010 | 1.030 | 0.988 | 1.533 | 0.997 | 1.011 | 1.009 | 1.019 | 0.976 | 0.995 | 0.947 |
| 5 | 0.995 | 0.998 | 0.986 | 0.972 | 1.537 | 1.002 | 1.036 | 1.017 | 1.022 | 1.025 | 0.993 | 2.334 |
| 6 | 0.995 | 1.000 | 0.999 | 0.983 | 1.523 | 1.001 | 1.029 | 1.016 | 1.003 | 1.003 | 0.991 | 3.047 |
| 7 | 1.002 | 1.004 | 1.013 | 0.993 | 1.552 | 1.012 | 1.034 | 1.000 | 0.995 | 1.074 | 0.996 | 1.057 |
| 8 | 0.988 | 0.991 | 1.002 | 0.979 | 1.524 | 1.002 | 1.006 | 0.997 | 0.991 | 1.015 | 0.993 | 0.360 |
| 9 | 1.005 | 1.008 | 0.985 | 0.962 | 1.529 | 0.989 | 1.009 | 1.034 | 1.006 | 1.011 | 1.004 | 1.020 |
| 10 | 0.998 | 1.001 | 1.003 | 0.991 | 1.555 | 1.000 | 1.045 | 0.997 | 1.025 | 1.082 | 0.986 | 2.771 |
| 11 | 0.989 | 0.996 | 0.996 | 0.988 | 1.587 | 1.002 | 1.008 | 0.991 | 1.000 | 0.918 | 1.000 | 0.316 |
| 12 | 0.986 | 0.991 | 0.999 | 0.964 | 1.557 | 0.992 | 1.006 | 1.035 | 0.998 | 1.066 | 1.005 | 2.920 |
| 13 | 1.002 | 0.971 | 1.005 | 0.982 | 1.555 | 1.019 | 1.043 | 1.011 | 1.043 | 1.035 | 1.012 | 2.568 |
| 14 | 0.996 | 1.005 | 1.022 | 1.014 | 1.595 | 0.982 | 1.048 | 1.021 | 1.017 | 1.044 | 0.991 | 2.309 |
| 15 | 0.999 | 1.017 | 1.027 | 1.004 | 1.558 | 0.987 | 1.002 | 0.977 | 1.010 | 1.004 | 0.986 | 0.934 |

### Cores = 4, set 1 (rounds 1-9)
**B/A server CPU per statement**, one row a round (no unit: a ratio)

| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 0.975 | 0.981 | 0.995 | 1.023 | 0.971 | 0.983 | 1.057 | 0.980 | 0.989 | 0.884 | 1.197 | 0.290 |
| 2 | 0.991 | 0.991 | 0.991 | 1.011 | 0.971 | 0.977 | 1.073 | 0.996 | 0.994 | 0.982 | 1.192 | 0.476 |
| 3 | 0.979 | 0.976 | 0.991 | 1.008 | 0.975 | 0.971 | 1.057 | 0.961 | 0.982 | 0.893 | 1.187 | 0.400 |
| 4 | 0.982 | 0.983 | 1.001 | 1.018 | 0.968 | 0.973 | 1.066 | 0.987 | 0.997 | 0.882 | 1.184 | 0.376 |
| 5 | 1.004 | 0.989 | 0.996 | 1.017 | 0.977 | 0.986 | 1.071 | 0.995 | 1.006 | 0.883 | 1.193 | 2.830 |
| 6 | 0.992 | 1.001 | 0.999 | 1.008 | 0.972 | 0.979 | 1.064 | 0.981 | 0.995 | 0.881 | 1.198 | 1.008 |
| 7 | 1.015 | 1.009 | 1.011 | 1.030 | 0.997 | 0.985 | 1.085 | 0.986 | 0.996 | 0.887 | 1.005 | 2.535 |
| 8 | 0.996 | 1.012 | 1.027 | 1.051 | 1.027 | 0.981 | 1.072 | 0.995 | 1.000 | 1.007 | 1.001 | 1.023 |
| 9 | 0.976 | 0.972 | 0.928 | 0.947 | 0.896 | 0.991 | 1.034 | 0.958 | 0.966 | 0.907 | 1.177 | 1.202 |

**A2/A server CPU per statement (same-binary control)**, one row a round (no unit: a ratio)

| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1.020 | 1.017 | 1.011 | 1.016 | 1.013 | 1.008 | 1.025 | 1.023 | 1.013 | 0.908 | 1.013 | 0.813 |
| 2 | 1.024 | 1.029 | 1.029 | 1.031 | 1.078 | 0.982 | 1.029 | 1.039 | 1.027 | 0.988 | 0.999 | 0.436 |
| 3 | 1.018 | 1.029 | 1.010 | 1.001 | 1.004 | 1.007 | 1.043 | 1.009 | 1.020 | 0.914 | 1.000 | 0.401 |
| 4 | 1.019 | 1.010 | 1.003 | 1.014 | 0.998 | 1.000 | 1.029 | 1.058 | 1.053 | 0.986 | 1.001 | 0.409 |
| 5 | 1.029 | 1.022 | 1.008 | 1.010 | 1.011 | 1.009 | 1.032 | 1.043 | 1.036 | 0.909 | 1.007 | 0.961 |
| 6 | 1.015 | 1.022 | 1.001 | 0.994 | 0.995 | 1.089 | 1.027 | 1.027 | 1.023 | 1.004 | 0.998 | 2.858 |
| 7 | 1.032 | 1.019 | 1.007 | 1.015 | 1.021 | 1.000 | 1.034 | 1.042 | 1.027 | 0.904 | 1.000 | 0.941 |
| 8 | 1.001 | 1.006 | 0.998 | 0.994 | 0.997 | 0.989 | 1.000 | 1.030 | 1.016 | 1.119 | 0.995 | 1.173 |
| 9 | 1.001 | 0.993 | 0.934 | 0.927 | 0.917 | 1.011 | 1.006 | 1.003 | 0.989 | 0.955 | 1.005 | 1.278 |

**B/A statements per second**, one row a round (no unit: a ratio)

| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1.010 | 1.000 | 0.991 | 0.974 | 1.649 | 1.016 | 0.995 | 0.998 | 0.997 | 1.170 | 0.848 | 3.072 |
| 2 | 1.018 | 1.013 | 1.003 | 0.993 | 1.651 | 1.005 | 1.006 | 1.029 | 1.031 | 1.079 | 0.854 | 2.554 |
| 3 | 1.018 | 1.018 | 1.006 | 0.995 | 1.628 | 1.029 | 1.017 | 1.056 | 1.028 | 1.163 | 0.852 | 2.565 |
| 4 | 1.027 | 1.011 | 0.998 | 0.992 | 1.643 | 1.021 | 0.989 | 1.015 | 1.008 | 1.122 | 0.856 | 2.655 |
| 5 | 1.000 | 1.020 | 1.008 | 0.995 | 1.614 | 1.014 | 0.989 | 1.006 | 0.998 | 1.125 | 0.848 | 0.344 |
| 6 | 1.008 | 1.000 | 1.000 | 0.997 | 1.641 | 1.006 | 0.990 | 1.015 | 1.040 | 1.120 | 0.848 | 0.985 |
| 7 | 0.984 | 0.991 | 0.996 | 0.996 | 1.620 | 0.999 | 0.972 | 1.000 | 1.011 | 1.047 | 1.002 | 0.375 |
| 8 | 1.011 | 0.995 | 0.977 | 0.982 | 1.658 | 1.018 | 0.988 | 1.007 | 1.004 | 1.001 | 0.999 | 1.017 |
| 9 | 1.011 | 1.009 | 1.044 | 1.027 | 1.720 | 1.008 | 1.053 | 1.088 | 1.013 | 1.107 | 0.860 | 0.930 |

### Cores = 4, set 2 (rounds 10-18)
**B/A server CPU per statement**, one row a round (no unit: a ratio)

| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 1.004 | 0.996 | 0.999 | 1.007 | 0.978 | 0.984 | 1.079 | 1.004 | 1.012 | 0.976 | 1.197 | 2.953 |
| 11 | 0.979 | 0.983 | 0.996 | 0.996 | 0.974 | 0.968 | 1.046 | 0.985 | 0.989 | 1.069 | 1.183 | 0.475 |
| 12 | 0.997 | 0.998 | 1.001 | 1.007 | 0.967 | 0.977 | 1.080 | 0.991 | 1.002 | 0.883 | 1.192 | 0.600 |
| 13 | 0.994 | 0.994 | 1.005 | 1.015 | 0.973 | 0.985 | 1.065 | 0.999 | 1.000 | 0.974 | 1.193 | 0.909 |
| 14 | 1.014 | 1.005 | 1.007 | 1.028 | 0.973 | 0.988 | 1.070 | 1.003 | 1.009 | 0.969 | 1.006 | 0.648 |
| 15 | 0.979 | 0.979 | 0.984 | 0.995 | 0.979 | 0.968 | 1.031 | 0.989 | 0.975 | 0.977 | 1.181 | 1.229 |
| 16 | 0.980 | 0.996 | 0.996 | 0.999 | 0.973 | 0.971 | 1.070 | 0.970 | 0.986 | 0.985 | 1.201 | 0.468 |
| 17 | 0.972 | 0.970 | 0.956 | 0.968 | 0.909 | 0.987 | 1.051 | 0.986 | 0.978 | 1.001 | 1.197 | 0.464 |
| 18 | 0.979 | 0.973 | 0.994 | 1.014 | 0.963 | 0.978 | 1.073 | 0.987 | 0.997 | 0.890 | 1.192 | 0.393 |

**A2/A server CPU per statement (same-binary control)**, one row a round (no unit: a ratio)

| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 1.036 | 1.029 | 1.013 | 1.008 | 0.996 | 1.006 | 1.037 | 1.045 | 1.050 | 0.972 | 1.006 | 1.032 |
| 11 | 1.005 | 1.006 | 1.001 | 0.999 | 1.009 | 0.996 | 1.018 | 1.042 | 1.023 | 1.108 | 0.997 | 1.259 |
| 12 | 1.041 | 1.043 | 1.012 | 1.010 | 0.996 | 1.010 | 1.027 | 1.027 | 1.040 | 0.894 | 1.009 | 1.641 |
| 13 | 1.024 | 1.042 | 1.012 | 1.003 | 0.999 | 1.003 | 1.021 | 1.036 | 1.033 | 0.999 | 1.000 | 0.728 |
| 14 | 1.037 | 1.021 | 1.011 | 1.008 | 1.001 | 1.011 | 1.027 | 1.048 | 1.035 | 0.998 | 1.011 | 0.403 |
| 15 | 1.015 | 1.027 | 0.992 | 0.999 | 1.002 | 0.996 | 1.021 | 1.031 | 1.021 | 0.985 | 1.001 | 0.454 |
| 16 | 1.000 | 1.027 | 1.013 | 1.006 | 1.008 | 0.992 | 1.021 | 1.024 | 1.023 | 0.920 | 1.007 | 1.092 |
| 17 | 1.015 | 1.004 | 0.961 | 0.954 | 0.936 | 1.001 | 1.015 | 1.030 | 1.009 | 1.115 | 1.000 | 0.508 |
| 18 | 1.020 | 1.024 | 1.011 | 1.015 | 0.993 | 1.006 | 1.040 | 1.025 | 1.026 | 0.891 | 1.003 | 0.389 |

**B/A statements per second**, one row a round (no unit: a ratio)

| round | sel | rng4 | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd | grp |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 0.995 | 1.000 | 1.005 | 1.011 | 1.596 | 1.000 | 0.995 | 1.005 | 0.997 | 1.037 | 0.852 | 0.352 |
| 11 | 1.025 | 1.017 | 1.006 | 1.003 | 1.623 | 1.028 | 1.045 | 1.027 | 1.024 | 1.000 | 0.860 | 2.370 |
| 12 | 0.991 | 0.990 | 0.979 | 0.997 | 1.643 | 1.010 | 0.984 | 0.999 | 0.995 | 1.132 | 0.851 | 1.905 |
| 13 | 0.998 | 1.003 | 0.994 | 0.993 | 1.642 | 1.020 | 0.953 | 0.999 | 0.993 | 0.992 | 0.854 | 1.117 |
| 14 | 0.992 | 0.990 | 1.005 | 0.975 | 1.619 | 0.984 | 0.978 | 0.990 | 0.984 | 0.997 | 0.999 | 1.218 |
| 15 | 1.016 | 1.018 | 1.035 | 1.010 | 1.623 | 1.032 | 1.025 | 1.055 | 1.025 | 1.018 | 0.862 | 0.900 |
| 16 | 1.022 | 1.002 | 1.004 | 1.005 | 1.638 | 1.012 | 0.982 | 1.018 | 1.044 | 0.994 | 0.846 | 1.738 |
| 17 | 1.007 | 1.018 | 1.044 | 1.020 | 1.691 | 0.991 | 1.036 | 1.049 | 1.035 | 1.046 | 0.846 | 2.583 |
| 18 | 1.003 | 1.012 | 1.011 | 0.991 | 1.656 | 1.002 | 0.985 | 0.996 | 0.995 | 1.128 | 0.853 | 2.648 |

## 7. Every round: CPU per statement, statements per second, by arm

Units: CPU in microseconds of server on-CPU time per statement; statements/s client-observed. The load column is the 1-minute load before each server start.

### Cores = 1, rounds 1-15

##### point SELECT by tuple key (`sel`)

40,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 5.19 | 5.22 | 5.24 | 1.005 | 1.010 | 58,764 | 59,502 | 60,207 | 1.013 | 1.12 / 1.02 / 1.50 |
| 2 | 5.25 | 5.24 | 5.39 | 1.000 | 1.027 | 59,649 | 59,216 | 57,849 | 0.993 | 1.25 / 1.42 / 1.28 |
| 3 | 5.29 | 5.24 | 5.29 | 0.990 | 1.001 | 59,262 | 59,533 | 59,324 | 1.005 | 1.31 / 1.82 / 1.36 |
| 4 | 5.23 | 5.15 | 5.38 | 0.985 | 1.029 | 59,747 | 59,825 | 58,543 | 1.001 | 1.91 / 1.85 / 1.65 |
| 5 | 5.24 | 5.28 | 5.29 | 1.007 | 1.009 | 59,356 | 59,081 | 59,457 | 0.995 | 1.28 / 1.68 / 1.42 |
| 6 | 5.21 | 5.21 | 5.21 | 1.000 | 1.001 | 59,693 | 59,397 | 59,675 | 0.995 | 1.50 / 1.50 / 1.34 |
| 7 | 5.23 | 5.23 | 5.33 | 0.999 | 1.018 | 59,575 | 59,692 | 58,823 | 1.002 | 1.46 / 1.47 / 1.39 |
| 8 | 5.19 | 5.20 | 5.31 | 1.003 | 1.025 | 59,824 | 59,105 | 59,250 | 0.988 | 2.21 / 1.36 / 2.25 |
| 9 | 5.29 | 5.22 | 5.34 | 0.988 | 1.010 | 58,880 | 59,158 | 59,398 | 1.005 | 2.02 / 1.79 / 2.11 |
| 10 | 5.22 | 5.26 | 5.38 | 1.007 | 1.030 | 59,294 | 59,175 | 58,747 | 0.998 | 1.72 / 1.77 / 2.75 |
| 11 | 5.19 | 5.23 | 5.31 | 1.008 | 1.024 | 59,971 | 59,324 | 59,257 | 0.989 | 2.10 / 2.41 / 2.19 |
| 12 | 5.25 | 5.30 | 5.34 | 1.009 | 1.017 | 59,066 | 58,237 | 59,126 | 0.986 | 1.85 / 2.04 / 1.93 |
| 13 | 5.19 | 5.18 | 5.34 | 0.998 | 1.029 | 59,650 | 59,757 | 59,356 | 1.002 | 2.32 / 2.14 / 1.96 |
| 14 | 5.26 | 5.23 | 5.29 | 0.993 | 1.005 | 59,198 | 58,983 | 59,413 | 0.996 | 1.62 / 1.89 / 1.82 |
| 15 | 5.22 | 5.20 | 5.31 | 0.996 | 1.017 | 59,389 | 59,347 | 58,827 | 0.999 | 2.29 / 2.09 / 2.31 |

##### index range, 4 rows (`rng4`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 9.11 | 9.24 | 9.43 | 1.014 | 1.035 | 45,977 | 45,691 | 45,329 | 0.994 | 1.12 / 1.02 / 1.50 |
| 2 | 9.22 | 9.30 | 9.43 | 1.008 | 1.024 | 45,655 | 45,398 | 45,073 | 0.994 | 1.25 / 1.42 / 1.28 |
| 3 | 9.22 | 9.23 | 9.51 | 1.001 | 1.031 | 45,619 | 45,473 | 44,968 | 0.997 | 1.31 / 1.82 / 1.36 |
| 4 | 9.23 | 9.11 | 9.34 | 0.987 | 1.013 | 45,535 | 45,998 | 45,375 | 1.010 | 1.91 / 1.85 / 1.65 |
| 5 | 9.26 | 9.30 | 9.47 | 1.005 | 1.023 | 45,506 | 45,411 | 44,675 | 0.998 | 1.28 / 1.68 / 1.42 |
| 6 | 9.19 | 9.22 | 9.49 | 1.003 | 1.033 | 45,615 | 45,615 | 44,979 | 1.000 | 1.50 / 1.50 / 1.34 |
| 7 | 9.19 | 9.10 | 9.53 | 0.989 | 1.037 | 45,785 | 45,970 | 44,983 | 1.004 | 1.46 / 1.47 / 1.39 |
| 8 | 9.15 | 9.23 | 9.41 | 1.009 | 1.029 | 45,867 | 45,440 | 45,253 | 0.991 | 2.21 / 1.36 / 2.25 |
| 9 | 9.31 | 9.27 | 9.49 | 0.995 | 1.019 | 45,192 | 45,573 | 45,115 | 1.008 | 2.02 / 1.79 / 2.11 |
| 10 | 9.26 | 9.20 | 9.43 | 0.994 | 1.019 | 45,618 | 45,672 | 45,415 | 1.001 | 1.72 / 1.77 / 2.75 |
| 11 | 9.17 | 9.27 | 9.39 | 1.011 | 1.024 | 45,781 | 45,611 | 45,258 | 0.996 | 2.10 / 2.41 / 2.19 |
| 12 | 9.10 | 9.21 | 9.55 | 1.012 | 1.049 | 45,856 | 45,447 | 44,663 | 0.991 | 1.85 / 2.04 / 1.93 |
| 13 | 9.18 | 9.31 | 9.34 | 1.014 | 1.017 | 45,732 | 44,410 | 45,446 | 0.971 | 2.32 / 2.14 / 1.96 |
| 14 | 9.21 | 9.15 | 9.44 | 0.993 | 1.025 | 45,638 | 45,884 | 45,248 | 1.005 | 1.62 / 1.89 / 1.82 |
| 15 | 9.28 | 9.10 | 9.42 | 0.980 | 1.015 | 44,997 | 45,777 | 45,008 | 1.017 | 2.29 / 2.09 / 2.31 |

##### index range, 100 rows (`rng100`)

4,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 45.11 | 46.39 | 45.22 | 1.028 | 1.002 | 11,220 | 11,085 | 11,231 | 0.988 | 1.12 / 1.02 / 1.50 |
| 2 | 46.63 | 46.50 | 45.09 | 0.997 | 0.967 | 11,032 | 11,130 | 11,299 | 1.009 | 1.25 / 1.42 / 1.28 |
| 3 | 47.06 | 45.45 | 46.40 | 0.966 | 0.986 | 10,891 | 11,211 | 11,127 | 1.029 | 1.31 / 1.82 / 1.36 |
| 4 | 45.54 | 45.12 | 45.26 | 0.991 | 0.994 | 10,925 | 11,249 | 11,243 | 1.030 | 1.91 / 1.85 / 1.65 |
| 5 | 45.19 | 46.44 | 45.33 | 1.028 | 1.003 | 11,280 | 11,121 | 11,284 | 0.986 | 1.28 / 1.68 / 1.42 |
| 6 | 44.97 | 44.87 | 46.45 | 0.998 | 1.033 | 11,285 | 11,271 | 11,171 | 0.999 | 1.50 / 1.50 / 1.34 |
| 7 | 45.14 | 44.85 | 45.09 | 0.994 | 0.999 | 11,197 | 11,340 | 11,336 | 1.013 | 1.46 / 1.47 / 1.39 |
| 8 | 44.98 | 44.99 | 45.19 | 1.000 | 1.005 | 11,254 | 11,281 | 11,173 | 1.002 | 2.21 / 1.36 / 2.25 |
| 9 | 45.06 | 46.14 | 46.44 | 1.024 | 1.031 | 11,334 | 11,162 | 11,096 | 0.985 | 2.02 / 1.79 / 2.11 |
| 10 | 45.08 | 44.94 | 45.03 | 0.997 | 0.999 | 11,234 | 11,270 | 11,252 | 1.003 | 1.72 / 1.77 / 2.75 |
| 11 | 46.15 | 46.15 | 46.47 | 1.000 | 1.007 | 11,143 | 11,096 | 11,065 | 0.996 | 2.10 / 2.41 / 2.19 |
| 12 | 45.58 | 46.25 | 45.12 | 1.015 | 0.990 | 11,153 | 11,141 | 11,252 | 0.999 | 1.85 / 2.04 / 1.93 |
| 13 | 46.11 | 46.26 | 45.17 | 1.003 | 0.980 | 11,066 | 11,123 | 11,280 | 1.005 | 2.32 / 2.14 / 1.96 |
| 14 | 46.42 | 44.82 | 45.07 | 0.966 | 0.971 | 11,070 | 11,308 | 11,273 | 1.022 | 1.62 / 1.89 / 1.82 |
| 15 | 46.42 | 44.88 | 45.16 | 0.967 | 0.973 | 11,003 | 11,297 | 11,238 | 1.027 | 2.29 / 2.09 / 2.31 |

##### index range, 2,000 rows (`rng2000`)

400 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 757.06 | 801.09 | 758.34 | 1.058 | 1.002 | 602 | 584 | 605 | 0.971 | 1.12 / 1.02 / 1.50 |
| 2 | 796.30 | 809.19 | 756.03 | 1.016 | 0.949 | 581 | 582 | 606 | 1.001 | 1.25 / 1.42 / 1.28 |
| 3 | 793.83 | 779.18 | 781.93 | 0.982 | 0.985 | 584 | 592 | 589 | 1.013 | 1.31 / 1.82 / 1.36 |
| 4 | 755.69 | 769.08 | 754.47 | 1.018 | 0.998 | 605 | 598 | 604 | 0.988 | 1.91 / 1.85 / 1.65 |
| 5 | 755.10 | 800.61 | 763.36 | 1.060 | 1.011 | 602 | 585 | 599 | 0.972 | 1.28 / 1.68 / 1.42 |
| 6 | 756.36 | 770.75 | 779.76 | 1.019 | 1.031 | 607 | 597 | 594 | 0.983 | 1.50 / 1.50 / 1.34 |
| 7 | 758.16 | 771.81 | 755.93 | 1.018 | 0.997 | 598 | 594 | 610 | 0.993 | 1.46 / 1.47 / 1.39 |
| 8 | 753.49 | 772.77 | 760.07 | 1.026 | 1.009 | 603 | 590 | 607 | 0.979 | 2.21 / 1.36 / 2.25 |
| 9 | 755.73 | 798.34 | 783.95 | 1.056 | 1.037 | 604 | 581 | 592 | 0.962 | 2.02 / 1.79 / 2.11 |
| 10 | 756.51 | 770.24 | 759.40 | 1.018 | 1.004 | 605 | 599 | 597 | 0.991 | 1.72 / 1.77 / 2.75 |
| 11 | 780.77 | 792.64 | 785.22 | 1.015 | 1.006 | 593 | 587 | 588 | 0.988 | 2.10 / 2.41 / 2.19 |
| 12 | 761.57 | 797.35 | 755.53 | 1.047 | 0.992 | 602 | 581 | 605 | 0.964 | 1.85 / 2.04 / 1.93 |
| 13 | 785.09 | 805.56 | 757.63 | 1.026 | 0.965 | 588 | 577 | 602 | 0.982 | 2.32 / 2.14 / 1.96 |
| 14 | 790.86 | 768.24 | 755.66 | 0.971 | 0.955 | 587 | 596 | 604 | 1.014 | 1.62 / 1.89 / 1.82 |
| 15 | 779.30 | 770.20 | 765.95 | 0.988 | 0.983 | 593 | 595 | 594 | 1.004 | 2.29 / 2.09 / 2.31 |

##### index range, 50,000 rows (`rng50000`)

40 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 15781.40 | 16721.42 | 15747.58 | 1.060 | 0.998 | 28 | 43 | 29 | 1.517 | 1.12 / 1.02 / 1.50 |
| 2 | 16937.69 | 16763.98 | 15669.50 | 0.990 | 0.925 | 28 | 45 | 29 | 1.585 | 1.25 / 1.42 / 1.28 |
| 3 | 16898.16 | 15736.05 | 16216.02 | 0.931 | 0.960 | 28 | 45 | 29 | 1.601 | 1.31 / 1.82 / 1.36 |
| 4 | 15687.64 | 15552.17 | 15620.38 | 0.991 | 0.996 | 30 | 45 | 30 | 1.533 | 1.91 / 1.85 / 1.65 |
| 5 | 15715.69 | 16357.16 | 15844.12 | 1.041 | 1.008 | 29 | 45 | 30 | 1.537 | 1.28 / 1.68 / 1.42 |
| 6 | 15758.17 | 15586.16 | 16217.75 | 0.989 | 1.029 | 30 | 45 | 29 | 1.523 | 1.50 / 1.50 / 1.34 |
| 7 | 15770.41 | 15531.65 | 15683.65 | 0.985 | 0.994 | 30 | 46 | 30 | 1.552 | 1.46 / 1.47 / 1.39 |
| 8 | 15610.46 | 15524.67 | 15770.75 | 0.995 | 1.010 | 30 | 46 | 30 | 1.524 | 2.21 / 1.36 / 2.25 |
| 9 | 15659.36 | 16141.99 | 16261.55 | 1.031 | 1.038 | 30 | 46 | 29 | 1.529 | 2.02 / 1.79 / 2.11 |
| 10 | 15627.82 | 15516.27 | 15664.61 | 0.993 | 1.002 | 30 | 47 | 30 | 1.555 | 1.72 / 1.77 / 2.75 |
| 11 | 16265.99 | 16019.77 | 16185.14 | 0.985 | 0.995 | 30 | 47 | 30 | 1.587 | 2.10 / 2.41 / 2.19 |
| 12 | 15833.74 | 16159.12 | 15692.85 | 1.021 | 0.991 | 30 | 47 | 30 | 1.557 | 1.85 / 2.04 / 1.93 |
| 13 | 16196.32 | 16700.27 | 15615.02 | 1.031 | 0.964 | 30 | 46 | 30 | 1.555 | 2.32 / 2.14 / 1.96 |
| 14 | 16768.27 | 15464.95 | 15673.04 | 0.922 | 0.935 | 29 | 47 | 30 | 1.595 | 1.62 / 1.89 / 1.82 |
| 15 | 16236.58 | 15498.04 | 15813.87 | 0.955 | 0.974 | 30 | 46 | 30 | 1.558 | 2.29 / 2.09 / 2.31 |

##### full walk SELECT, 0 rows (`walk`)

600 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 625.68 | 623.58 | 623.52 | 0.997 | 0.997 | 1,312 | 1,344 | 1,348 | 1.024 | 1.12 / 1.02 / 1.50 |
| 2 | 623.40 | 620.11 | 624.24 | 0.995 | 1.001 | 1,343 | 1,341 | 1,347 | 0.999 | 1.25 / 1.42 / 1.28 |
| 3 | 623.15 | 625.98 | 627.92 | 1.005 | 1.008 | 1,335 | 1,333 | 1,320 | 0.999 | 1.31 / 1.82 / 1.36 |
| 4 | 624.00 | 622.37 | 626.45 | 0.997 | 1.004 | 1,345 | 1,342 | 1,305 | 0.997 | 1.91 / 1.85 / 1.65 |
| 5 | 624.70 | 624.48 | 623.93 | 1.000 | 0.999 | 1,344 | 1,347 | 1,343 | 1.002 | 1.28 / 1.68 / 1.42 |
| 6 | 624.46 | 621.65 | 625.34 | 0.995 | 1.001 | 1,343 | 1,345 | 1,335 | 1.001 | 1.50 / 1.50 / 1.34 |
| 7 | 624.90 | 623.99 | 625.76 | 0.999 | 1.001 | 1,325 | 1,341 | 1,328 | 1.012 | 1.46 / 1.47 / 1.39 |
| 8 | 622.71 | 621.00 | 623.73 | 0.997 | 1.002 | 1,341 | 1,344 | 1,340 | 1.002 | 2.21 / 1.36 / 2.25 |
| 9 | 621.63 | 625.11 | 625.42 | 1.006 | 1.006 | 1,348 | 1,333 | 1,340 | 0.989 | 2.02 / 1.79 / 2.11 |
| 10 | 625.58 | 620.94 | 630.40 | 0.993 | 1.008 | 1,343 | 1,342 | 1,322 | 1.000 | 1.72 / 1.77 / 2.75 |
| 11 | 624.81 | 625.59 | 624.24 | 1.001 | 0.999 | 1,334 | 1,337 | 1,350 | 1.002 | 2.10 / 2.41 / 2.19 |
| 12 | 625.29 | 624.79 | 624.06 | 0.999 | 0.998 | 1,350 | 1,339 | 1,344 | 0.992 | 1.85 / 2.04 / 1.93 |
| 13 | 632.58 | 620.55 | 622.48 | 0.981 | 0.984 | 1,324 | 1,349 | 1,350 | 1.019 | 2.32 / 2.14 / 1.96 |
| 14 | 623.73 | 631.80 | 624.21 | 1.013 | 1.001 | 1,345 | 1,320 | 1,356 | 0.982 | 1.62 / 1.89 / 1.82 |
| 15 | 626.17 | 623.24 | 624.48 | 0.995 | 0.997 | 1,336 | 1,320 | 1,342 | 0.987 | 2.29 / 2.09 / 2.31 |

##### autocommit INSERT (`ins`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 6.32 | 6.46 | 6.48 | 1.022 | 1.025 | 66,326 | 66,383 | 65,712 | 1.001 | 1.12 / 1.02 / 1.50 |
| 2 | 6.28 | 6.59 | 6.49 | 1.049 | 1.033 | 66,879 | 65,423 | 64,137 | 0.978 | 1.25 / 1.42 / 1.28 |
| 3 | 6.36 | 6.29 | 6.55 | 0.989 | 1.030 | 63,979 | 66,773 | 64,389 | 1.044 | 1.31 / 1.82 / 1.36 |
| 4 | 6.31 | 6.34 | 6.48 | 1.005 | 1.027 | 64,435 | 65,118 | 63,983 | 1.011 | 1.91 / 1.85 / 1.65 |
| 5 | 6.34 | 6.34 | 6.48 | 1.001 | 1.023 | 64,277 | 66,579 | 63,159 | 1.036 | 1.28 / 1.68 / 1.42 |
| 6 | 6.38 | 6.53 | 6.48 | 1.024 | 1.017 | 63,704 | 65,568 | 65,676 | 1.029 | 1.50 / 1.50 / 1.34 |
| 7 | 6.25 | 6.34 | 6.51 | 1.014 | 1.041 | 64,279 | 66,491 | 64,073 | 1.034 | 1.46 / 1.47 / 1.39 |
| 8 | 6.30 | 6.26 | 6.51 | 0.994 | 1.035 | 66,617 | 67,018 | 65,579 | 1.006 | 2.21 / 1.36 / 2.25 |
| 9 | 6.41 | 6.37 | 6.51 | 0.993 | 1.015 | 66,007 | 66,625 | 64,466 | 1.009 | 2.02 / 1.79 / 2.11 |
| 10 | 6.31 | 6.33 | 6.50 | 1.004 | 1.030 | 63,792 | 66,690 | 65,898 | 1.045 | 1.72 / 1.77 / 2.75 |
| 11 | 6.34 | 6.30 | 6.49 | 0.994 | 1.023 | 66,243 | 66,759 | 65,818 | 1.008 | 2.10 / 2.41 / 2.19 |
| 12 | 6.30 | 6.27 | 6.50 | 0.997 | 1.032 | 66,641 | 67,024 | 65,854 | 1.006 | 1.85 / 2.04 / 1.93 |
| 13 | 6.36 | 6.24 | 6.46 | 0.982 | 1.017 | 64,359 | 67,126 | 65,926 | 1.043 | 2.32 / 2.14 / 1.96 |
| 14 | 6.39 | 6.28 | 6.54 | 0.981 | 1.022 | 63,760 | 66,830 | 64,874 | 1.048 | 1.62 / 1.89 / 1.82 |
| 15 | 6.26 | 6.31 | 6.54 | 1.007 | 1.044 | 66,679 | 66,809 | 64,571 | 1.002 | 2.29 / 2.09 / 2.31 |

##### autocommit point UPDATE (`upd`)

40,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 6.01 | 6.03 | 6.22 | 1.002 | 1.035 | 70,814 | 71,346 | 69,748 | 1.008 | 1.12 / 1.02 / 1.50 |
| 2 | 5.97 | 5.94 | 6.21 | 0.995 | 1.040 | 67,485 | 71,433 | 66,031 | 1.058 | 1.25 / 1.42 / 1.28 |
| 3 | 6.02 | 6.10 | 6.22 | 1.013 | 1.033 | 69,038 | 70,902 | 69,763 | 1.027 | 1.31 / 1.82 / 1.36 |
| 4 | 5.97 | 6.10 | 6.27 | 1.022 | 1.051 | 70,447 | 71,061 | 66,919 | 1.009 | 1.91 / 1.85 / 1.65 |
| 5 | 5.97 | 6.04 | 6.27 | 1.012 | 1.050 | 69,837 | 71,000 | 67,801 | 1.017 | 1.28 / 1.68 / 1.42 |
| 6 | 5.99 | 5.95 | 6.23 | 0.994 | 1.040 | 69,710 | 70,841 | 67,258 | 1.016 | 1.50 / 1.50 / 1.34 |
| 7 | 5.97 | 6.16 | 6.23 | 1.032 | 1.043 | 70,415 | 70,442 | 67,503 | 1.000 | 1.46 / 1.47 / 1.39 |
| 8 | 5.93 | 6.07 | 6.20 | 1.023 | 1.046 | 71,110 | 70,881 | 70,132 | 0.997 | 2.21 / 1.36 / 2.25 |
| 9 | 6.11 | 5.89 | 6.26 | 0.964 | 1.025 | 69,307 | 71,675 | 68,467 | 1.034 | 2.02 / 1.79 / 2.11 |
| 10 | 5.94 | 6.05 | 6.19 | 1.019 | 1.042 | 71,237 | 71,043 | 70,193 | 0.997 | 1.72 / 1.77 / 2.75 |
| 11 | 5.99 | 6.15 | 6.23 | 1.028 | 1.040 | 71,080 | 70,433 | 70,023 | 0.991 | 2.10 / 2.41 / 2.19 |
| 12 | 5.96 | 5.98 | 6.22 | 1.004 | 1.044 | 69,041 | 71,486 | 69,976 | 1.035 | 1.85 / 2.04 / 1.93 |
| 13 | 5.96 | 6.05 | 6.25 | 1.015 | 1.050 | 70,033 | 70,775 | 67,913 | 1.011 | 2.32 / 2.14 / 1.96 |
| 14 | 5.95 | 6.02 | 6.24 | 1.011 | 1.048 | 69,524 | 70,993 | 69,760 | 1.021 | 1.62 / 1.89 / 1.82 |
| 15 | 5.94 | 6.08 | 6.22 | 1.024 | 1.046 | 71,091 | 69,468 | 70,050 | 0.977 | 2.29 / 2.09 / 2.31 |

##### autocommit point DELETE (`del`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 5.32 | 5.30 | 5.45 | 0.995 | 1.023 | 74,471 | 75,928 | 74,757 | 1.020 | 1.12 / 1.02 / 1.50 |
| 2 | 5.29 | 5.33 | 5.52 | 1.007 | 1.044 | 75,300 | 75,678 | 68,949 | 1.005 | 1.25 / 1.42 / 1.28 |
| 3 | 5.35 | 5.28 | 5.47 | 0.988 | 1.022 | 75,303 | 75,847 | 74,309 | 1.007 | 1.31 / 1.82 / 1.36 |
| 4 | 5.36 | 5.29 | 5.49 | 0.986 | 1.025 | 74,566 | 75,947 | 68,564 | 1.019 | 1.91 / 1.85 / 1.65 |
| 5 | 5.30 | 5.34 | 5.49 | 1.008 | 1.035 | 73,475 | 75,073 | 68,371 | 1.022 | 1.28 / 1.68 / 1.42 |
| 6 | 5.35 | 5.31 | 5.49 | 0.994 | 1.028 | 74,147 | 74,381 | 73,181 | 1.003 | 1.50 / 1.50 / 1.34 |
| 7 | 5.26 | 5.37 | 5.46 | 1.021 | 1.038 | 75,467 | 75,090 | 74,836 | 0.995 | 1.46 / 1.47 / 1.39 |
| 8 | 5.26 | 5.31 | 5.47 | 1.008 | 1.039 | 75,789 | 75,132 | 74,724 | 0.991 | 2.21 / 1.36 / 2.25 |
| 9 | 5.37 | 5.29 | 5.45 | 0.986 | 1.015 | 75,361 | 75,810 | 74,465 | 1.006 | 2.02 / 1.79 / 2.11 |
| 10 | 5.30 | 5.36 | 5.45 | 1.011 | 1.028 | 73,727 | 75,551 | 74,783 | 1.025 | 1.72 / 1.77 / 2.75 |
| 11 | 5.32 | 5.33 | 5.47 | 1.002 | 1.028 | 75,407 | 75,433 | 74,675 | 1.000 | 2.10 / 2.41 / 2.19 |
| 12 | 5.28 | 5.27 | 5.47 | 0.999 | 1.035 | 75,648 | 75,461 | 74,587 | 0.998 | 1.85 / 2.04 / 1.93 |
| 13 | 5.35 | 5.26 | 5.45 | 0.984 | 1.020 | 73,035 | 76,193 | 74,542 | 1.043 | 2.32 / 2.14 / 1.96 |
| 14 | 5.30 | 5.28 | 5.45 | 0.996 | 1.028 | 74,514 | 75,760 | 74,783 | 1.017 | 1.62 / 1.89 / 1.82 |
| 15 | 5.28 | 5.30 | 5.45 | 1.003 | 1.031 | 75,073 | 75,815 | 74,450 | 1.010 | 2.29 / 2.09 / 2.31 |

##### UPDATE by 64-key list (`updlist`)

2,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 80.22 | 79.26 | 80.77 | 0.988 | 1.007 | 10,114 | 10,379 | 9,601 | 1.026 | 1.12 / 1.02 / 1.50 |
| 2 | 78.39 | 78.84 | 79.68 | 1.006 | 1.016 | 9,905 | 10,401 | 9,909 | 1.050 | 1.25 / 1.42 / 1.28 |
| 3 | 79.29 | 78.35 | 79.49 | 0.988 | 1.003 | 9,820 | 9,831 | 10,402 | 1.001 | 1.31 / 1.82 / 1.36 |
| 4 | 77.69 | 79.09 | 80.88 | 1.018 | 1.041 | 10,403 | 10,158 | 9,871 | 0.976 | 1.91 / 1.85 / 1.65 |
| 5 | 78.07 | 78.35 | 80.48 | 1.004 | 1.031 | 10,253 | 10,506 | 9,605 | 1.025 | 1.28 / 1.68 / 1.42 |
| 6 | 78.76 | 78.14 | 80.03 | 0.992 | 1.016 | 10,393 | 10,427 | 10,015 | 1.003 | 1.50 / 1.50 / 1.34 |
| 7 | 79.34 | 78.37 | 81.14 | 0.988 | 1.023 | 9,780 | 10,501 | 9,647 | 1.074 | 1.46 / 1.47 / 1.39 |
| 8 | 79.57 | 77.94 | 79.44 | 0.980 | 0.998 | 10,343 | 10,494 | 10,566 | 1.015 | 2.21 / 1.36 / 2.25 |
| 9 | 78.61 | 78.11 | 79.43 | 0.994 | 1.010 | 10,474 | 10,586 | 9,862 | 1.011 | 2.02 / 1.79 / 2.11 |
| 10 | 78.71 | 78.10 | 79.60 | 0.992 | 1.011 | 9,833 | 10,642 | 10,396 | 1.082 | 1.72 / 1.77 / 2.75 |
| 11 | 77.04 | 78.34 | 79.53 | 1.017 | 1.032 | 10,729 | 9,850 | 10,334 | 0.918 | 2.10 / 2.41 / 2.19 |
| 12 | 77.83 | 77.86 | 78.83 | 1.000 | 1.013 | 9,944 | 10,604 | 10,415 | 1.066 | 1.85 / 2.04 / 1.93 |
| 13 | 77.88 | 79.16 | 80.07 | 1.016 | 1.028 | 10,162 | 10,519 | 9,636 | 1.035 | 2.32 / 2.14 / 1.96 |
| 14 | 78.03 | 77.78 | 80.84 | 0.997 | 1.036 | 10,184 | 10,629 | 10,225 | 1.044 | 1.62 / 1.89 / 1.82 |
| 15 | 77.47 | 78.19 | 80.83 | 1.009 | 1.043 | 10,608 | 10,646 | 10,234 | 1.004 | 2.29 / 2.09 / 2.31 |

##### walked UPDATE, 0 rows (`walkupd`)

600 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 2034.47 | 2036.38 | 2042.15 | 1.001 | 1.004 | 450 | 457 | 452 | 1.015 | 1.12 / 1.02 / 1.50 |
| 2 | 2036.33 | 2035.41 | 2045.34 | 1.000 | 1.004 | 452 | 452 | 449 | 1.002 | 1.25 / 1.42 / 1.28 |
| 3 | 2040.66 | 2047.87 | 2043.93 | 1.004 | 1.002 | 449 | 448 | 449 | 0.997 | 1.31 / 1.82 / 1.36 |
| 4 | 2044.75 | 2044.68 | 2039.74 | 1.000 | 0.998 | 452 | 450 | 451 | 0.995 | 1.91 / 1.85 / 1.65 |
| 5 | 2032.85 | 2040.49 | 2041.53 | 1.004 | 1.004 | 454 | 451 | 450 | 0.993 | 1.28 / 1.68 / 1.42 |
| 6 | 2031.60 | 2051.45 | 2054.77 | 1.010 | 1.011 | 452 | 448 | 449 | 0.991 | 1.50 / 1.50 / 1.34 |
| 7 | 2055.18 | 2056.25 | 2030.01 | 1.001 | 0.988 | 449 | 447 | 452 | 0.996 | 1.46 / 1.47 / 1.39 |
| 8 | 2027.57 | 2047.08 | 2030.91 | 1.010 | 1.002 | 452 | 449 | 458 | 0.993 | 2.21 / 1.36 / 2.25 |
| 9 | 2043.49 | 2040.74 | 2041.70 | 0.999 | 0.999 | 449 | 451 | 450 | 1.004 | 2.02 / 1.79 / 2.11 |
| 10 | 2031.20 | 2054.56 | 2037.86 | 1.012 | 1.003 | 452 | 446 | 452 | 0.986 | 1.72 / 1.77 / 2.75 |
| 11 | 2045.35 | 2047.88 | 2047.58 | 1.001 | 1.001 | 449 | 449 | 451 | 1.000 | 2.10 / 2.41 / 2.19 |
| 12 | 2041.65 | 2039.67 | 2033.29 | 0.999 | 0.996 | 450 | 453 | 452 | 1.005 | 1.85 / 2.04 / 1.93 |
| 13 | 2053.81 | 2038.08 | 2042.29 | 0.992 | 0.994 | 447 | 452 | 450 | 1.012 | 2.32 / 2.14 / 1.96 |
| 14 | 2038.60 | 2049.28 | 2032.45 | 1.005 | 0.997 | 452 | 448 | 453 | 0.991 | 1.62 / 1.89 / 1.82 |
| 15 | 2039.52 | 2067.43 | 2031.87 | 1.014 | 0.996 | 451 | 444 | 451 | 0.986 | 2.29 / 2.09 / 2.31 |

##### `group` point UPDATE (`grp`)

1,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 9.41 | 25.27 | 24.18 | 2.686 | 2.570 | 6,966 | 2,799 | 2,397 | 0.402 | 1.12 / 1.02 / 1.50 |
| 2 | 26.38 | 13.20 | 26.11 | 0.501 | 0.990 | 2,350 | 4,382 | 2,526 | 1.865 | 1.25 / 1.42 / 1.28 |
| 3 | 23.16 | 26.55 | 11.16 | 1.146 | 0.482 | 2,640 | 2,647 | 6,049 | 1.002 | 1.31 / 1.82 / 1.36 |
| 4 | 23.99 | 28.47 | 23.99 | 1.187 | 1.000 | 2,509 | 2,375 | 2,719 | 0.947 | 1.91 / 1.85 / 1.65 |
| 5 | 24.53 | 10.95 | 26.45 | 0.446 | 1.078 | 2,725 | 6,361 | 2,319 | 2.334 | 1.28 / 1.68 / 1.42 |
| 6 | 26.74 | 10.33 | 24.33 | 0.386 | 0.910 | 2,254 | 6,868 | 2,688 | 3.047 | 1.50 / 1.50 / 1.34 |
| 7 | 25.15 | 25.00 | 21.63 | 0.994 | 0.860 | 2,541 | 2,686 | 2,808 | 1.057 | 1.46 / 1.47 / 1.39 |
| 8 | 10.60 | 30.51 | 11.16 | 2.879 | 1.054 | 6,446 | 2,322 | 6,248 | 0.360 | 2.21 / 1.36 / 2.25 |
| 9 | 11.21 | 10.76 | 24.74 | 0.960 | 2.206 | 6,433 | 6,560 | 2,518 | 1.020 | 2.02 / 1.79 / 2.11 |
| 10 | 28.46 | 11.01 | 10.83 | 0.387 | 0.381 | 2,251 | 6,237 | 6,282 | 2.771 | 1.72 / 1.77 / 2.75 |
| 11 | 10.46 | 33.59 | 11.05 | 3.210 | 1.056 | 6,587 | 2,079 | 6,496 | 0.316 | 2.10 / 2.41 / 2.19 |
| 12 | 24.05 | 9.61 | 10.95 | 0.400 | 0.455 | 2,367 | 6,911 | 6,591 | 2.920 | 1.85 / 2.04 / 1.93 |
| 13 | 24.41 | 10.71 | 28.94 | 0.439 | 1.186 | 2,561 | 6,577 | 2,025 | 2.568 | 2.32 / 2.14 / 1.96 |
| 14 | 18.14 | 10.92 | 11.02 | 0.602 | 0.607 | 2,790 | 6,443 | 6,418 | 2.309 | 1.62 / 1.89 / 1.82 |
| 15 | 8.99 | 10.67 | 9.57 | 1.188 | 1.064 | 7,286 | 6,804 | 6,960 | 0.934 | 2.29 / 2.09 / 2.31 |


### Cores = 4, set 1, rounds 1-9

##### point SELECT by tuple key (`sel`)

40,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 5.98 | 5.83 | 6.10 | 0.975 | 1.020 | 58,608 | 59,196 | 57,976 | 1.010 | 1.77 / 1.66 / 1.62 |
| 2 | 5.98 | 5.93 | 6.13 | 0.991 | 1.024 | 57,938 | 59,001 | 57,249 | 1.018 | 2.20 / 2.55 / 2.50 |
| 3 | 6.04 | 5.91 | 6.15 | 0.979 | 1.018 | 57,864 | 58,881 | 57,762 | 1.018 | 2.16 / 2.07 / 2.10 |
| 4 | 5.98 | 5.87 | 6.09 | 0.982 | 1.019 | 57,611 | 59,176 | 58,200 | 1.027 | 1.90 / 2.14 / 2.12 |
| 5 | 5.88 | 5.90 | 6.05 | 1.004 | 1.029 | 58,977 | 58,964 | 58,256 | 1.000 | 1.73 / 2.03 / 1.87 |
| 6 | 5.98 | 5.93 | 6.07 | 0.992 | 1.015 | 58,278 | 58,745 | 57,899 | 1.008 | 1.81 / 1.76 / 1.70 |
| 7 | 5.87 | 5.95 | 6.05 | 1.015 | 1.032 | 59,316 | 58,369 | 58,123 | 0.984 | 1.80 / 1.82 / 1.85 |
| 8 | 6.02 | 5.99 | 6.02 | 0.996 | 1.001 | 57,751 | 58,370 | 58,751 | 1.011 | 2.09 / 1.95 / 2.19 |
| 9 | 6.07 | 5.92 | 6.07 | 0.976 | 1.001 | 57,746 | 58,399 | 58,008 | 1.011 | 1.91 / 1.93 / 2.08 |

##### index range, 4 rows (`rng4`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 10.26 | 10.06 | 10.43 | 0.981 | 1.017 | 45,055 | 45,035 | 44,463 | 1.000 | 1.77 / 1.66 / 1.62 |
| 2 | 10.20 | 10.11 | 10.50 | 0.991 | 1.029 | 44,701 | 45,282 | 44,110 | 1.013 | 2.20 / 2.55 / 2.50 |
| 3 | 10.28 | 10.03 | 10.57 | 0.976 | 1.029 | 44,563 | 45,376 | 43,993 | 1.018 | 2.16 / 2.07 / 2.10 |
| 4 | 10.17 | 10.00 | 10.27 | 0.983 | 1.010 | 44,800 | 45,299 | 44,719 | 1.011 | 1.90 / 2.14 / 2.12 |
| 5 | 10.17 | 10.06 | 10.39 | 0.989 | 1.022 | 44,383 | 45,270 | 44,669 | 1.020 | 1.73 / 2.03 / 1.87 |
| 6 | 10.11 | 10.12 | 10.33 | 1.001 | 1.022 | 45,142 | 45,129 | 44,542 | 1.000 | 1.81 / 1.76 / 1.70 |
| 7 | 10.05 | 10.14 | 10.24 | 1.009 | 1.019 | 45,135 | 44,708 | 44,830 | 0.991 | 1.80 / 1.82 / 1.85 |
| 8 | 10.23 | 10.36 | 10.29 | 1.012 | 1.006 | 44,444 | 44,232 | 44,866 | 0.995 | 2.09 / 1.95 / 2.19 |
| 9 | 10.45 | 10.16 | 10.38 | 0.972 | 0.993 | 44,223 | 44,640 | 44,764 | 1.009 | 1.91 / 1.93 / 2.08 |

##### index range, 100 rows (`rng100`)

4,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 51.27 | 51.03 | 51.81 | 0.995 | 1.011 | 10,803 | 10,706 | 10,668 | 0.991 | 1.77 / 1.66 / 1.62 |
| 2 | 51.97 | 51.50 | 53.46 | 0.991 | 1.029 | 10,758 | 10,794 | 10,599 | 1.003 | 2.20 / 2.55 / 2.50 |
| 3 | 51.69 | 51.23 | 52.21 | 0.991 | 1.010 | 10,762 | 10,823 | 10,756 | 1.006 | 2.16 / 2.07 / 2.10 |
| 4 | 51.34 | 51.39 | 51.51 | 1.001 | 1.003 | 10,799 | 10,778 | 10,757 | 0.998 | 1.90 / 2.14 / 2.12 |
| 5 | 51.13 | 50.92 | 51.52 | 0.996 | 1.008 | 10,763 | 10,852 | 10,787 | 1.008 | 1.73 / 2.03 / 1.87 |
| 6 | 51.51 | 51.46 | 51.57 | 0.999 | 1.001 | 10,735 | 10,732 | 10,786 | 1.000 | 1.81 / 1.76 / 1.70 |
| 7 | 51.16 | 51.74 | 51.53 | 1.011 | 1.007 | 10,821 | 10,775 | 10,742 | 0.996 | 1.80 / 1.82 / 1.85 |
| 8 | 51.97 | 53.40 | 51.86 | 1.027 | 0.998 | 10,700 | 10,457 | 10,633 | 0.977 | 2.09 / 1.95 / 2.19 |
| 9 | 55.53 | 51.51 | 51.89 | 0.928 | 0.934 | 10,382 | 10,838 | 10,569 | 1.044 | 1.91 / 1.93 / 2.08 |

##### index range, 2,000 rows (`rng2000`)

400 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 881.21 | 901.58 | 894.99 | 1.023 | 1.016 | 570 | 556 | 562 | 0.974 | 1.77 / 1.66 / 1.62 |
| 2 | 913.02 | 922.76 | 941.19 | 1.011 | 1.031 | 552 | 548 | 546 | 0.993 | 2.20 / 2.55 / 2.50 |
| 3 | 899.41 | 906.58 | 900.54 | 1.008 | 1.001 | 557 | 555 | 558 | 0.995 | 2.16 / 2.07 / 2.10 |
| 4 | 889.29 | 905.06 | 902.14 | 1.018 | 1.014 | 564 | 559 | 558 | 0.992 | 1.90 / 2.14 / 2.12 |
| 5 | 885.35 | 900.23 | 893.82 | 1.017 | 1.010 | 563 | 561 | 561 | 0.995 | 1.73 / 2.03 / 1.87 |
| 6 | 902.94 | 909.95 | 897.62 | 1.008 | 0.994 | 557 | 555 | 557 | 0.997 | 1.81 / 1.76 / 1.70 |
| 7 | 893.84 | 920.70 | 907.15 | 1.030 | 1.015 | 556 | 554 | 551 | 0.996 | 1.80 / 1.82 / 1.85 |
| 8 | 912.46 | 959.17 | 906.63 | 1.051 | 0.994 | 550 | 540 | 554 | 0.982 | 2.09 / 1.95 / 2.19 |
| 9 | 967.44 | 916.29 | 896.43 | 0.947 | 0.927 | 538 | 553 | 558 | 1.027 | 1.91 / 1.93 / 2.08 |

##### index range, 50,000 rows (`rng50000`)

40 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 18872.68 | 18327.82 | 19123.24 | 0.971 | 1.013 | 27 | 44 | 27 | 1.649 | 1.77 / 1.66 / 1.62 |
| 2 | 19017.40 | 18469.32 | 20499.93 | 0.971 | 1.078 | 27 | 44 | 26 | 1.651 | 2.20 / 2.55 / 2.50 |
| 3 | 18829.56 | 18357.35 | 18899.67 | 0.975 | 1.004 | 27 | 44 | 27 | 1.628 | 2.16 / 2.07 / 2.10 |
| 4 | 18936.05 | 18335.70 | 18891.45 | 0.968 | 0.998 | 27 | 45 | 27 | 1.643 | 1.90 / 2.14 / 2.12 |
| 5 | 18780.96 | 18343.02 | 18984.08 | 0.977 | 1.011 | 28 | 45 | 28 | 1.614 | 1.73 / 2.03 / 1.87 |
| 6 | 19029.45 | 18489.33 | 18935.59 | 0.972 | 0.995 | 28 | 45 | 28 | 1.641 | 1.81 / 1.76 / 1.70 |
| 7 | 18607.27 | 18546.33 | 19003.70 | 0.997 | 1.021 | 28 | 46 | 28 | 1.620 | 1.80 / 1.82 / 1.85 |
| 8 | 19134.25 | 19658.87 | 19085.87 | 1.027 | 0.997 | 28 | 46 | 28 | 1.658 | 2.09 / 1.95 / 2.19 |
| 9 | 20655.70 | 18517.10 | 18931.71 | 0.896 | 0.917 | 27 | 46 | 28 | 1.720 | 1.91 / 1.93 / 2.08 |

##### full walk SELECT, 0 rows (`walk`)

600 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 661.46 | 650.21 | 666.64 | 0.983 | 1.008 | 1,305 | 1,325 | 1,295 | 1.016 | 1.77 / 1.66 / 1.62 |
| 2 | 674.03 | 658.69 | 661.99 | 0.977 | 0.982 | 1,272 | 1,279 | 1,276 | 1.005 | 2.20 / 2.55 / 2.50 |
| 3 | 670.76 | 651.35 | 675.75 | 0.971 | 1.007 | 1,272 | 1,309 | 1,262 | 1.029 | 2.16 / 2.07 / 2.10 |
| 4 | 668.45 | 650.21 | 668.41 | 0.973 | 1.000 | 1,283 | 1,311 | 1,292 | 1.021 | 1.90 / 2.14 / 2.12 |
| 5 | 661.25 | 652.24 | 666.90 | 0.986 | 1.009 | 1,297 | 1,315 | 1,301 | 1.014 | 1.73 / 2.03 / 1.87 |
| 6 | 670.75 | 656.54 | 730.20 | 0.979 | 1.089 | 1,276 | 1,284 | 1,181 | 1.006 | 1.81 / 1.76 / 1.70 |
| 7 | 667.83 | 657.49 | 667.55 | 0.985 | 1.000 | 1,301 | 1,300 | 1,295 | 0.999 | 1.80 / 1.82 / 1.85 |
| 8 | 673.96 | 660.93 | 666.58 | 0.981 | 0.989 | 1,263 | 1,286 | 1,310 | 1.018 | 2.09 / 1.95 / 2.19 |
| 9 | 665.96 | 659.98 | 673.23 | 0.991 | 1.011 | 1,268 | 1,279 | 1,259 | 1.008 | 1.91 / 1.93 / 2.08 |

##### autocommit INSERT (`ins`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 7.27 | 7.68 | 7.45 | 1.057 | 1.025 | 64,309 | 63,976 | 64,141 | 0.995 | 1.77 / 1.66 / 1.62 |
| 2 | 7.25 | 7.78 | 7.46 | 1.073 | 1.029 | 63,549 | 63,950 | 62,655 | 1.006 | 2.20 / 2.55 / 2.50 |
| 3 | 7.27 | 7.69 | 7.58 | 1.057 | 1.043 | 62,892 | 63,950 | 60,020 | 1.017 | 2.16 / 2.07 / 2.10 |
| 4 | 7.23 | 7.71 | 7.44 | 1.066 | 1.029 | 64,722 | 64,021 | 63,960 | 0.989 | 1.90 / 2.14 / 2.12 |
| 5 | 7.21 | 7.72 | 7.44 | 1.071 | 1.032 | 64,693 | 63,976 | 62,379 | 0.989 | 1.73 / 2.03 / 1.87 |
| 6 | 7.23 | 7.70 | 7.42 | 1.064 | 1.027 | 64,843 | 64,199 | 63,865 | 0.990 | 1.81 / 1.76 / 1.70 |
| 7 | 7.23 | 7.84 | 7.48 | 1.085 | 1.034 | 64,693 | 62,870 | 62,826 | 0.972 | 1.80 / 1.82 / 1.85 |
| 8 | 7.37 | 7.90 | 7.37 | 1.072 | 1.000 | 63,010 | 62,280 | 64,345 | 0.988 | 2.09 / 1.95 / 2.19 |
| 9 | 7.35 | 7.60 | 7.39 | 1.034 | 1.006 | 61,328 | 64,549 | 64,431 | 1.053 | 1.91 / 1.93 / 2.08 |

##### autocommit point UPDATE (`upd`)

40,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 7.00 | 6.86 | 7.16 | 0.980 | 1.023 | 67,959 | 67,853 | 67,521 | 0.998 | 1.77 / 1.66 / 1.62 |
| 2 | 6.89 | 6.86 | 7.16 | 0.996 | 1.039 | 67,446 | 69,391 | 66,649 | 1.029 | 2.20 / 2.55 / 2.50 |
| 3 | 7.09 | 6.81 | 7.15 | 0.961 | 1.009 | 65,546 | 69,190 | 66,717 | 1.056 | 2.16 / 2.07 / 2.10 |
| 4 | 6.84 | 6.75 | 7.24 | 0.987 | 1.058 | 68,844 | 69,853 | 66,225 | 1.015 | 1.90 / 2.14 / 2.12 |
| 5 | 6.82 | 6.79 | 7.11 | 0.995 | 1.043 | 68,981 | 69,413 | 67,852 | 1.006 | 1.73 / 2.03 / 1.87 |
| 6 | 6.98 | 6.85 | 7.17 | 0.981 | 1.027 | 68,238 | 69,282 | 67,445 | 1.015 | 1.81 / 1.76 / 1.70 |
| 7 | 6.89 | 6.79 | 7.18 | 0.986 | 1.042 | 68,352 | 68,352 | 66,671 | 1.000 | 1.80 / 1.82 / 1.85 |
| 8 | 6.93 | 6.89 | 7.14 | 0.995 | 1.030 | 67,504 | 67,976 | 67,978 | 1.007 | 2.09 / 1.95 / 2.19 |
| 9 | 7.11 | 6.81 | 7.13 | 0.958 | 1.003 | 63,910 | 69,513 | 67,774 | 1.088 | 1.91 / 1.93 / 2.08 |

##### autocommit point DELETE (`del`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 6.19 | 6.12 | 6.27 | 0.989 | 1.013 | 72,310 | 72,115 | 72,256 | 0.997 | 1.77 / 1.66 / 1.62 |
| 2 | 6.17 | 6.13 | 6.33 | 0.994 | 1.027 | 70,884 | 73,077 | 70,735 | 1.031 | 2.20 / 2.55 / 2.50 |
| 3 | 6.25 | 6.14 | 6.37 | 0.982 | 1.020 | 71,072 | 73,037 | 70,198 | 1.028 | 2.16 / 2.07 / 2.10 |
| 4 | 6.09 | 6.07 | 6.41 | 0.997 | 1.053 | 73,098 | 73,671 | 71,725 | 1.008 | 1.90 / 2.14 / 2.12 |
| 5 | 6.07 | 6.10 | 6.29 | 1.006 | 1.036 | 73,063 | 72,945 | 72,517 | 0.998 | 1.73 / 2.03 / 1.87 |
| 6 | 6.18 | 6.15 | 6.32 | 0.995 | 1.023 | 70,164 | 73,002 | 71,990 | 1.040 | 1.81 / 1.76 / 1.70 |
| 7 | 6.13 | 6.11 | 6.30 | 0.996 | 1.027 | 71,460 | 72,244 | 71,446 | 1.011 | 1.80 / 1.82 / 1.85 |
| 8 | 6.20 | 6.21 | 6.30 | 1.000 | 1.016 | 71,333 | 71,620 | 72,327 | 1.004 | 2.09 / 1.95 / 2.19 |
| 9 | 6.34 | 6.12 | 6.27 | 0.966 | 0.989 | 70,329 | 71,233 | 72,555 | 1.013 | 1.91 / 1.93 / 2.08 |

##### UPDATE by 64-key list (`updlist`)

2,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 103.68 | 91.64 | 94.15 | 0.884 | 0.908 | 7,894 | 9,238 | 8,770 | 1.170 | 1.77 / 1.66 / 1.62 |
| 2 | 93.68 | 92.02 | 92.58 | 0.982 | 0.988 | 8,736 | 9,427 | 9,223 | 1.079 | 2.20 / 2.55 / 2.50 |
| 3 | 102.64 | 91.69 | 93.84 | 0.893 | 0.914 | 8,117 | 9,439 | 9,089 | 1.163 | 2.16 / 2.07 / 2.10 |
| 4 | 104.67 | 92.34 | 103.25 | 0.882 | 0.986 | 8,228 | 9,231 | 8,230 | 1.122 | 1.90 / 2.14 / 2.12 |
| 5 | 104.39 | 92.15 | 94.86 | 0.883 | 0.909 | 8,322 | 9,361 | 9,043 | 1.125 | 1.73 / 2.03 / 1.87 |
| 6 | 104.36 | 91.93 | 104.75 | 0.881 | 1.004 | 8,251 | 9,238 | 8,057 | 1.120 | 1.81 / 1.76 / 1.70 |
| 7 | 104.05 | 92.30 | 94.04 | 0.887 | 0.904 | 8,320 | 8,711 | 8,927 | 1.047 | 1.80 / 1.82 / 1.85 |
| 8 | 93.02 | 93.71 | 104.10 | 1.007 | 1.119 | 8,728 | 8,740 | 8,167 | 1.001 | 2.09 / 1.95 / 2.19 |
| 9 | 101.44 | 92.01 | 96.88 | 0.907 | 0.955 | 8,026 | 8,887 | 7,434 | 1.107 | 1.91 / 1.93 / 2.08 |

##### walked UPDATE, 0 rows (`walkupd`)

600 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 2372.17 | 2839.83 | 2402.02 | 1.197 | 1.013 | 397 | 337 | 392 | 0.848 | 1.77 / 1.66 / 1.62 |
| 2 | 2396.58 | 2855.99 | 2394.78 | 1.192 | 0.999 | 394 | 336 | 393 | 0.854 | 2.20 / 2.55 / 2.50 |
| 3 | 2394.87 | 2842.06 | 2394.83 | 1.187 | 1.000 | 395 | 336 | 394 | 0.852 | 2.16 / 2.07 / 2.10 |
| 4 | 2387.54 | 2827.99 | 2389.15 | 1.184 | 1.001 | 394 | 337 | 393 | 0.856 | 1.90 / 2.14 / 2.12 |
| 5 | 2378.44 | 2838.35 | 2394.66 | 1.193 | 1.007 | 397 | 337 | 394 | 0.848 | 1.73 / 2.03 / 1.87 |
| 6 | 2387.00 | 2860.76 | 2381.36 | 1.198 | 0.998 | 394 | 334 | 396 | 0.848 | 1.81 / 1.76 / 1.70 |
| 7 | 2387.02 | 2398.63 | 2387.33 | 1.005 | 1.000 | 393 | 394 | 394 | 1.002 | 1.80 / 1.82 / 1.85 |
| 8 | 2396.63 | 2400.17 | 2383.92 | 1.001 | 0.995 | 393 | 393 | 394 | 0.999 | 2.09 / 1.95 / 2.19 |
| 9 | 2426.50 | 2856.76 | 2439.53 | 1.177 | 1.005 | 389 | 334 | 385 | 0.860 | 1.91 / 1.93 / 2.08 |

##### `group` point UPDATE (`grp`)

1,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 59.11 | 17.11 | 48.05 | 0.290 | 0.813 | 2,061 | 6,332 | 2,362 | 3.072 | 1.77 / 1.66 / 1.62 |
| 2 | 38.50 | 18.32 | 16.78 | 0.476 | 0.436 | 2,538 | 6,483 | 6,895 | 2.554 | 2.20 / 2.55 / 2.50 |
| 3 | 43.90 | 17.54 | 17.62 | 0.400 | 0.401 | 2,444 | 6,269 | 6,479 | 2.565 | 2.16 / 2.07 / 2.10 |
| 4 | 45.29 | 17.05 | 18.53 | 0.376 | 0.409 | 2,494 | 6,623 | 6,397 | 2.655 | 1.90 / 2.14 / 2.12 |
| 5 | 17.80 | 50.38 | 17.11 | 2.830 | 0.961 | 6,692 | 2,302 | 6,583 | 0.344 | 1.73 / 2.03 / 1.87 |
| 6 | 17.29 | 17.42 | 49.40 | 1.008 | 2.858 | 6,466 | 6,367 | 2,415 | 0.985 | 1.81 / 1.76 / 1.70 |
| 7 | 17.92 | 45.42 | 16.86 | 2.535 | 0.941 | 6,363 | 2,388 | 6,623 | 0.375 | 1.80 / 1.82 / 1.85 |
| 8 | 42.05 | 43.01 | 49.32 | 1.023 | 1.173 | 2,493 | 2,534 | 2,332 | 1.017 | 2.09 / 1.95 / 2.19 |
| 9 | 43.58 | 52.37 | 55.70 | 1.202 | 1.278 | 2,494 | 2,320 | 2,086 | 0.930 | 1.91 / 1.93 / 2.08 |


### Cores = 4, set 2, rounds 10-18

##### point SELECT by tuple key (`sel`)

40,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 5.91 | 5.93 | 6.12 | 1.004 | 1.036 | 58,538 | 58,264 | 57,122 | 0.995 | 1.09 / 1.16 / 1.38 |
| 11 | 6.03 | 5.91 | 6.06 | 0.979 | 1.005 | 57,245 | 58,700 | 58,506 | 1.025 | 1.32 / 1.40 / 1.34 |
| 12 | 5.90 | 5.88 | 6.14 | 0.997 | 1.041 | 58,944 | 58,438 | 57,669 | 0.991 | 1.42 / 1.35 / 1.50 |
| 13 | 5.98 | 5.94 | 6.12 | 0.994 | 1.024 | 58,477 | 58,343 | 58,075 | 0.998 | 1.23 / 1.21 / 1.40 |
| 14 | 5.93 | 6.01 | 6.15 | 1.014 | 1.037 | 58,484 | 58,005 | 56,894 | 0.992 | 1.40 / 1.42 / 1.35 |
| 15 | 6.07 | 5.94 | 6.16 | 0.979 | 1.015 | 57,707 | 58,641 | 57,431 | 1.016 | 1.23 / 1.43 / 1.27 |
| 16 | 5.98 | 5.86 | 5.98 | 0.980 | 1.000 | 57,726 | 58,967 | 58,504 | 1.022 | 1.45 / 1.74 / 1.86 |
| 17 | 6.02 | 5.85 | 6.11 | 0.972 | 1.015 | 58,033 | 58,454 | 57,757 | 1.007 | 1.70 / 1.72 / 1.76 |
| 18 | 6.02 | 5.89 | 6.13 | 0.979 | 1.020 | 57,735 | 57,933 | 57,336 | 1.003 | 1.59 / 1.42 / 1.59 |

##### index range, 4 rows (`rng4`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 10.20 | 10.16 | 10.50 | 0.996 | 1.029 | 44,806 | 44,824 | 43,775 | 1.000 | 1.09 / 1.16 / 1.38 |
| 11 | 10.29 | 10.11 | 10.35 | 0.983 | 1.006 | 44,167 | 44,913 | 44,541 | 1.017 | 1.32 / 1.40 / 1.34 |
| 12 | 10.08 | 10.06 | 10.51 | 0.998 | 1.043 | 45,009 | 44,549 | 43,932 | 0.990 | 1.42 / 1.35 / 1.50 |
| 13 | 10.12 | 10.06 | 10.54 | 0.994 | 1.042 | 44,977 | 45,100 | 44,133 | 1.003 | 1.23 / 1.21 / 1.40 |
| 14 | 10.16 | 10.21 | 10.37 | 1.005 | 1.021 | 44,803 | 44,344 | 44,240 | 0.990 | 1.40 / 1.42 / 1.35 |
| 15 | 10.28 | 10.06 | 10.55 | 0.979 | 1.027 | 44,243 | 45,056 | 43,710 | 1.018 | 1.23 / 1.43 / 1.27 |
| 16 | 10.08 | 10.04 | 10.35 | 0.996 | 1.027 | 45,028 | 45,111 | 44,204 | 1.002 | 1.45 / 1.74 / 1.86 |
| 17 | 10.40 | 10.09 | 10.44 | 0.970 | 1.004 | 44,180 | 44,981 | 44,326 | 1.018 | 1.70 / 1.72 / 1.76 |
| 18 | 10.26 | 9.98 | 10.51 | 0.973 | 1.024 | 44,437 | 44,973 | 43,964 | 1.012 | 1.59 / 1.42 / 1.59 |

##### index range, 100 rows (`rng100`)

4,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 51.46 | 51.42 | 52.15 | 0.999 | 1.013 | 10,714 | 10,765 | 10,648 | 1.005 | 1.09 / 1.16 / 1.38 |
| 11 | 51.56 | 51.37 | 51.59 | 0.996 | 1.001 | 10,710 | 10,771 | 10,800 | 1.006 | 1.32 / 1.40 / 1.34 |
| 12 | 51.39 | 51.43 | 52.01 | 1.001 | 1.012 | 10,811 | 10,583 | 10,745 | 0.979 | 1.42 / 1.35 / 1.50 |
| 13 | 51.29 | 51.56 | 51.92 | 1.005 | 1.012 | 10,842 | 10,773 | 10,476 | 0.994 | 1.23 / 1.21 / 1.40 |
| 14 | 51.53 | 51.88 | 52.09 | 1.007 | 1.011 | 10,705 | 10,764 | 10,746 | 1.005 | 1.40 / 1.42 / 1.35 |
| 15 | 52.41 | 51.55 | 52.01 | 0.984 | 0.992 | 10,343 | 10,708 | 10,716 | 1.035 | 1.23 / 1.43 / 1.27 |
| 16 | 51.16 | 50.94 | 51.81 | 0.996 | 1.013 | 10,820 | 10,862 | 10,711 | 1.004 | 1.45 / 1.74 / 1.86 |
| 17 | 53.72 | 51.35 | 51.61 | 0.956 | 0.961 | 10,344 | 10,796 | 10,748 | 1.044 | 1.70 / 1.72 / 1.76 |
| 18 | 51.55 | 51.26 | 52.11 | 0.994 | 1.011 | 10,666 | 10,781 | 10,688 | 1.011 | 1.59 / 1.42 / 1.59 |

##### index range, 2,000 rows (`rng2000`)

400 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 902.20 | 908.86 | 909.20 | 1.007 | 1.008 | 554 | 560 | 553 | 1.011 | 1.09 / 1.16 / 1.38 |
| 11 | 901.79 | 898.25 | 901.28 | 0.996 | 0.999 | 556 | 558 | 559 | 1.003 | 1.32 / 1.40 / 1.34 |
| 12 | 895.46 | 901.85 | 904.68 | 1.007 | 1.010 | 559 | 558 | 559 | 0.997 | 1.42 / 1.35 / 1.50 |
| 13 | 896.74 | 910.48 | 899.82 | 1.015 | 1.003 | 559 | 555 | 556 | 0.993 | 1.23 / 1.21 / 1.40 |
| 14 | 897.35 | 922.77 | 904.54 | 1.028 | 1.008 | 559 | 545 | 556 | 0.975 | 1.40 / 1.42 / 1.35 |
| 15 | 909.57 | 905.35 | 909.04 | 0.995 | 0.999 | 552 | 557 | 554 | 1.010 | 1.23 / 1.43 / 1.27 |
| 16 | 896.26 | 895.22 | 901.36 | 0.999 | 1.006 | 560 | 562 | 556 | 1.005 | 1.45 / 1.74 / 1.86 |
| 17 | 945.36 | 915.44 | 901.89 | 0.968 | 0.954 | 540 | 551 | 555 | 1.020 | 1.70 / 1.72 / 1.76 |
| 18 | 895.13 | 907.66 | 908.35 | 1.014 | 1.015 | 558 | 553 | 557 | 0.991 | 1.59 / 1.42 / 1.59 |

##### index range, 50,000 rows (`rng50000`)

40 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 19017.86 | 18594.68 | 18942.15 | 0.978 | 0.996 | 27 | 43 | 27 | 1.596 | 1.09 / 1.16 / 1.38 |
| 11 | 18809.55 | 18327.65 | 18987.79 | 0.974 | 1.009 | 27 | 44 | 27 | 1.623 | 1.32 / 1.40 / 1.34 |
| 12 | 19015.61 | 18381.29 | 18942.81 | 0.967 | 0.996 | 27 | 45 | 27 | 1.643 | 1.42 / 1.35 / 1.50 |
| 13 | 18999.51 | 18487.63 | 18982.22 | 0.973 | 0.999 | 27 | 45 | 27 | 1.642 | 1.23 / 1.21 / 1.40 |
| 14 | 18981.22 | 18478.10 | 19002.68 | 0.973 | 1.001 | 27 | 44 | 27 | 1.619 | 1.40 / 1.42 / 1.35 |
| 15 | 18933.15 | 18531.37 | 18971.95 | 0.979 | 1.002 | 28 | 45 | 28 | 1.623 | 1.23 / 1.43 / 1.27 |
| 16 | 18855.47 | 18349.83 | 19006.52 | 0.973 | 1.008 | 28 | 46 | 28 | 1.638 | 1.45 / 1.74 / 1.86 |
| 17 | 20330.13 | 18472.44 | 19037.86 | 0.909 | 0.936 | 27 | 46 | 28 | 1.691 | 1.70 / 1.72 / 1.76 |
| 18 | 19024.98 | 18313.14 | 18885.87 | 0.963 | 0.993 | 28 | 46 | 28 | 1.656 | 1.59 / 1.42 / 1.59 |

##### full walk SELECT, 0 rows (`walk`)

600 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 668.73 | 658.11 | 673.00 | 0.984 | 1.006 | 1,271 | 1,272 | 1,261 | 1.000 | 1.09 / 1.16 / 1.38 |
| 11 | 672.92 | 651.27 | 670.35 | 0.968 | 0.996 | 1,277 | 1,313 | 1,279 | 1.028 | 1.32 / 1.40 / 1.34 |
| 12 | 666.32 | 650.94 | 673.02 | 0.977 | 1.010 | 1,298 | 1,310 | 1,275 | 1.010 | 1.42 / 1.35 / 1.50 |
| 13 | 667.61 | 657.44 | 669.60 | 0.985 | 1.003 | 1,271 | 1,296 | 1,279 | 1.020 | 1.23 / 1.21 / 1.40 |
| 14 | 667.24 | 659.25 | 674.82 | 0.988 | 1.011 | 1,297 | 1,276 | 1,272 | 0.984 | 1.40 / 1.42 / 1.35 |
| 15 | 672.46 | 650.79 | 669.51 | 0.968 | 0.996 | 1,262 | 1,302 | 1,291 | 1.032 | 1.23 / 1.43 / 1.27 |
| 16 | 673.51 | 653.73 | 667.88 | 0.971 | 0.992 | 1,280 | 1,295 | 1,286 | 1.012 | 1.45 / 1.74 / 1.86 |
| 17 | 668.42 | 660.03 | 669.05 | 0.987 | 1.001 | 1,290 | 1,279 | 1,274 | 0.991 | 1.70 / 1.72 / 1.76 |
| 18 | 667.03 | 652.12 | 670.77 | 0.978 | 1.006 | 1,295 | 1,298 | 1,287 | 1.002 | 1.59 / 1.42 / 1.59 |

##### autocommit INSERT (`ins`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 7.21 | 7.78 | 7.48 | 1.079 | 1.037 | 64,038 | 63,704 | 62,630 | 0.995 | 1.09 / 1.16 / 1.38 |
| 11 | 7.34 | 7.68 | 7.47 | 1.046 | 1.018 | 61,260 | 64,027 | 61,832 | 1.045 | 1.32 / 1.40 / 1.34 |
| 12 | 7.24 | 7.82 | 7.44 | 1.080 | 1.027 | 64,663 | 63,613 | 61,906 | 0.984 | 1.42 / 1.35 / 1.50 |
| 13 | 7.26 | 7.73 | 7.41 | 1.065 | 1.021 | 64,619 | 61,560 | 64,149 | 0.953 | 1.23 / 1.21 / 1.40 |
| 14 | 7.26 | 7.77 | 7.45 | 1.070 | 1.027 | 64,318 | 62,895 | 62,841 | 0.978 | 1.40 / 1.42 / 1.35 |
| 15 | 7.38 | 7.61 | 7.54 | 1.031 | 1.021 | 62,705 | 64,275 | 61,698 | 1.025 | 1.23 / 1.43 / 1.27 |
| 16 | 7.23 | 7.73 | 7.38 | 1.070 | 1.021 | 64,485 | 63,306 | 64,005 | 0.982 | 1.45 / 1.74 / 1.86 |
| 17 | 7.27 | 7.65 | 7.39 | 1.051 | 1.015 | 62,285 | 64,498 | 64,054 | 1.036 | 1.70 / 1.72 / 1.76 |
| 18 | 7.22 | 7.74 | 7.51 | 1.073 | 1.040 | 64,414 | 63,423 | 61,623 | 0.985 | 1.59 / 1.42 / 1.59 |

##### autocommit point UPDATE (`upd`)

40,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 6.82 | 6.84 | 7.12 | 1.004 | 1.045 | 68,780 | 69,101 | 66,037 | 1.005 | 1.09 / 1.16 / 1.38 |
| 11 | 6.89 | 6.79 | 7.18 | 0.985 | 1.042 | 67,560 | 69,401 | 67,600 | 1.027 | 1.32 / 1.40 / 1.34 |
| 12 | 6.90 | 6.83 | 7.08 | 0.991 | 1.027 | 68,857 | 68,758 | 66,850 | 0.999 | 1.42 / 1.35 / 1.50 |
| 13 | 6.88 | 6.88 | 7.13 | 0.999 | 1.036 | 68,790 | 68,755 | 67,819 | 0.999 | 1.23 / 1.21 / 1.40 |
| 14 | 6.84 | 6.86 | 7.17 | 1.003 | 1.048 | 68,814 | 68,130 | 66,499 | 0.990 | 1.40 / 1.42 / 1.35 |
| 15 | 6.98 | 6.91 | 7.20 | 0.989 | 1.031 | 65,308 | 68,880 | 66,128 | 1.055 | 1.23 / 1.43 / 1.27 |
| 16 | 7.00 | 6.79 | 7.17 | 0.970 | 1.024 | 67,835 | 69,050 | 66,808 | 1.018 | 1.45 / 1.74 / 1.86 |
| 17 | 6.89 | 6.79 | 7.09 | 0.986 | 1.030 | 66,439 | 69,712 | 67,736 | 1.049 | 1.70 / 1.72 / 1.76 |
| 18 | 6.95 | 6.85 | 7.12 | 0.987 | 1.025 | 68,209 | 67,928 | 66,354 | 0.996 | 1.59 / 1.42 / 1.59 |

##### autocommit point DELETE (`del`)

20,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 6.09 | 6.16 | 6.39 | 1.012 | 1.050 | 72,953 | 72,717 | 69,996 | 0.997 | 1.09 / 1.16 / 1.38 |
| 11 | 6.18 | 6.11 | 6.32 | 0.989 | 1.023 | 71,380 | 73,093 | 72,068 | 1.024 | 1.32 / 1.40 / 1.34 |
| 12 | 6.10 | 6.11 | 6.34 | 1.002 | 1.040 | 73,121 | 72,737 | 70,552 | 0.995 | 1.42 / 1.35 / 1.50 |
| 13 | 6.12 | 6.12 | 6.32 | 1.000 | 1.033 | 72,736 | 72,205 | 71,981 | 0.993 | 1.23 / 1.21 / 1.40 |
| 14 | 6.13 | 6.18 | 6.34 | 1.009 | 1.035 | 72,842 | 71,702 | 70,030 | 0.984 | 1.40 / 1.42 / 1.35 |
| 15 | 6.22 | 6.06 | 6.35 | 0.975 | 1.021 | 70,948 | 72,696 | 70,398 | 1.025 | 1.23 / 1.43 / 1.27 |
| 16 | 6.20 | 6.11 | 6.34 | 0.986 | 1.023 | 69,532 | 72,595 | 71,705 | 1.044 | 1.45 / 1.74 / 1.86 |
| 17 | 6.19 | 6.05 | 6.24 | 0.978 | 1.009 | 71,155 | 73,673 | 72,232 | 1.035 | 1.70 / 1.72 / 1.76 |
| 18 | 6.16 | 6.14 | 6.32 | 0.997 | 1.026 | 72,732 | 72,342 | 70,222 | 0.995 | 1.59 / 1.42 / 1.59 |

##### UPDATE by 64-key list (`updlist`)

2,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 94.65 | 92.33 | 91.98 | 0.976 | 0.972 | 8,942 | 9,270 | 9,096 | 1.037 | 1.09 / 1.16 / 1.38 |
| 11 | 93.57 | 100.05 | 103.71 | 1.069 | 1.108 | 8,635 | 8,639 | 8,268 | 1.000 | 1.32 / 1.40 / 1.34 |
| 12 | 104.11 | 91.90 | 93.08 | 0.883 | 0.894 | 8,216 | 9,300 | 8,781 | 1.132 | 1.42 / 1.35 / 1.50 |
| 13 | 94.45 | 92.00 | 94.33 | 0.974 | 0.999 | 8,951 | 8,882 | 9,127 | 0.992 | 1.23 / 1.21 / 1.40 |
| 14 | 94.51 | 91.60 | 94.32 | 0.969 | 0.998 | 8,857 | 8,831 | 9,016 | 0.997 | 1.40 / 1.42 / 1.35 |
| 15 | 93.72 | 91.61 | 92.29 | 0.977 | 0.985 | 8,572 | 8,724 | 9,110 | 1.018 | 1.23 / 1.43 / 1.27 |
| 16 | 103.00 | 101.42 | 94.71 | 0.985 | 0.920 | 8,426 | 8,379 | 8,841 | 0.994 | 1.45 / 1.74 / 1.86 |
| 17 | 92.56 | 92.61 | 103.22 | 1.001 | 1.115 | 8,809 | 9,217 | 8,381 | 1.046 | 1.70 / 1.72 / 1.76 |
| 18 | 103.51 | 92.12 | 92.19 | 0.890 | 0.891 | 8,153 | 9,195 | 9,116 | 1.128 | 1.59 / 1.42 / 1.59 |

##### walked UPDATE, 0 rows (`walkupd`)

600 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 2386.37 | 2857.52 | 2399.61 | 1.197 | 1.006 | 394 | 336 | 394 | 0.852 | 1.09 / 1.16 / 1.38 |
| 11 | 2400.08 | 2839.63 | 2392.86 | 1.183 | 0.997 | 393 | 338 | 394 | 0.860 | 1.32 / 1.40 / 1.34 |
| 12 | 2380.93 | 2837.12 | 2402.92 | 1.192 | 1.009 | 396 | 337 | 392 | 0.851 | 1.42 / 1.35 / 1.50 |
| 13 | 2392.55 | 2855.49 | 2393.74 | 1.193 | 1.000 | 392 | 335 | 393 | 0.854 | 1.23 / 1.21 / 1.40 |
| 14 | 2384.60 | 2399.58 | 2411.61 | 1.006 | 1.011 | 395 | 394 | 391 | 0.999 | 1.40 / 1.42 / 1.35 |
| 15 | 2395.08 | 2829.17 | 2397.14 | 1.181 | 1.001 | 392 | 338 | 392 | 0.862 | 1.23 / 1.43 / 1.27 |
| 16 | 2376.87 | 2855.63 | 2394.16 | 1.201 | 1.007 | 396 | 335 | 392 | 0.846 | 1.45 / 1.74 / 1.86 |
| 17 | 2390.02 | 2861.17 | 2389.74 | 1.197 | 1.000 | 395 | 334 | 394 | 0.846 | 1.70 / 1.72 / 1.76 |
| 18 | 2389.09 | 2846.89 | 2397.20 | 1.192 | 1.003 | 393 | 336 | 394 | 0.853 | 1.59 / 1.42 / 1.59 |

##### `group` point UPDATE (`grp`)

1,000 statements per arm per round. CPU per statement in microseconds of server on-CPU time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the client-observed rate.

| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |
|---|---|---|---|---|---|---|---|---|---|---|
| 10 | 18.15 | 53.61 | 18.73 | 2.953 | 1.032 | 6,475 | 2,279 | 6,247 | 0.352 | 1.09 / 1.16 / 1.38 |
| 11 | 39.90 | 18.94 | 50.25 | 0.475 | 1.259 | 2,674 | 6,340 | 2,330 | 2.370 | 1.32 / 1.40 / 1.34 |
| 12 | 27.16 | 16.29 | 44.58 | 0.600 | 1.641 | 3,524 | 6,711 | 2,451 | 1.905 | 1.42 / 1.35 / 1.50 |
| 13 | 57.61 | 52.35 | 41.95 | 0.909 | 0.728 | 2,086 | 2,331 | 2,492 | 1.117 | 1.23 / 1.21 / 1.40 |
| 14 | 43.92 | 28.44 | 17.69 | 0.648 | 0.403 | 2,510 | 3,056 | 6,377 | 1.218 | 1.40 / 1.42 / 1.35 |
| 15 | 40.85 | 50.22 | 18.53 | 1.229 | 0.454 | 2,576 | 2,319 | 6,555 | 0.900 | 1.23 / 1.43 / 1.27 |
| 16 | 47.53 | 22.25 | 51.92 | 0.468 | 1.092 | 2,433 | 4,228 | 2,335 | 1.738 | 1.45 / 1.74 / 1.86 |
| 17 | 36.57 | 16.98 | 18.56 | 0.464 | 0.508 | 2,561 | 6,614 | 6,374 | 2.583 | 1.70 / 1.72 / 1.76 |
| 18 | 47.37 | 18.62 | 18.42 | 0.393 | 0.389 | 2,389 | 6,327 | 6,350 | 2.648 | 1.59 / 1.42 / 1.59 |


## 8. Latency percentiles, every shape and arm

### Cores = 1

Medians across rounds of each round's percentile, microseconds, client side.

| shape | arm | n per round | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|---|
| point SELECT by tuple key | A | 40,000 | 16 | 16 | 16 | 17 | 18 |
| point SELECT by tuple key | A2 | 40,000 | 16 | 16 | 17 | 17 | 18 |
| point SELECT by tuple key | B | 40,000 | 16 | 16 | 16 | 17 | 18 |
| index range, 4 rows | A | 20,000 | 20 | 21 | 22 | 23 | 24 |
| index range, 4 rows | A2 | 20,000 | 20 | 21 | 22 | 23 | 24 |
| index range, 4 rows | B | 20,000 | 20 | 21 | 22 | 23 | 24 |
| index range, 100 rows | A | 4,000 | 84 | 87 | 88 | 92 | 95 |
| index range, 100 rows | A2 | 4,000 | 84 | 87 | 88 | 92 | 94 |
| index range, 100 rows | B | 4,000 | 84 | 87 | 88 | 92 | 94 |
| index range, 2,000 rows | A | 400 | 1428 | 1588 | 1672 | 1819 | 1872 |
| index range, 2,000 rows | A2 | 400 | 1413 | 1582 | 1674 | 1809 | 1868 |
| index range, 2,000 rows | B | 400 | 1426 | 1616 | 1701 | 1846 | 1889 |
| index range, 50,000 rows | A | 40 | 32788 | 33178 | 33369 | 35945 | 37418 |
| index range, 50,000 rows | A2 | 40 | 32749 | 33047 | 33221 | 35779 | 38010 |
| index range, 50,000 rows | B | 40 | 20839 | 21238 | 21393 | 23595 | 24122 |
| full walk SELECT, 0 rows | A | 600 | 625 | 729 | 750 | 839 | 972 |
| full walk SELECT, 0 rows | A2 | 600 | 623 | 728 | 750 | 834 | 968 |
| full walk SELECT, 0 rows | B | 600 | 625 | 728 | 751 | 823 | 952 |
| autocommit INSERT | A | 20,000 | 14 | 14 | 15 | 16 | 23 |
| autocommit INSERT | A2 | 20,000 | 14 | 15 | 15 | 16 | 23 |
| autocommit INSERT | B | 20,000 | 14 | 14 | 15 | 16 | 23 |
| autocommit point UPDATE | A | 40,000 | 13 | 14 | 14 | 15 | 17 |
| autocommit point UPDATE | A2 | 40,000 | 13 | 14 | 14 | 15 | 17 |
| autocommit point UPDATE | B | 40,000 | 13 | 14 | 14 | 15 | 17 |
| autocommit point DELETE | A | 20,000 | 12 | 13 | 13 | 14 | 15 |
| autocommit point DELETE | A2 | 20,000 | 12 | 13 | 13 | 14 | 15 |
| autocommit point DELETE | B | 20,000 | 12 | 13 | 13 | 14 | 16 |
| UPDATE by 64-key list | A | 2,000 | 88 | 90 | 91 | 97 | 223 |
| UPDATE by 64-key list | A2 | 2,000 | 90 | 92 | 93 | 99 | 228 |
| UPDATE by 64-key list | B | 2,000 | 88 | 90 | 91 | 97 | 223 |
| walked UPDATE, 0 rows | A | 600 | 2064 | 2193 | 2215 | 2285 | 2342 |
| walked UPDATE, 0 rows | A2 | 600 | 2073 | 2193 | 2214 | 2284 | 2351 |
| walked UPDATE, 0 rows | B | 600 | 2060 | 2203 | 2223 | 2293 | 2354 |
| `group` point UPDATE | A | 1,000 | 122 | 144 | 157 | 431 | 10958 |
| `group` point UPDATE | A2 | 1,000 | 122 | 140 | 153 | 404 | 10726 |
| `group` point UPDATE | B | 1,000 | 122 | 130 | 136 | 293 | 421 |

### Cores = 4, set 1

Medians across rounds of each round's percentile, microseconds, client side.

| shape | arm | n per round | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|---|
| point SELECT by tuple key | A | 40,000 | 16 | 17 | 17 | 18 | 19 |
| point SELECT by tuple key | A2 | 40,000 | 16 | 17 | 17 | 18 | 18 |
| point SELECT by tuple key | B | 40,000 | 16 | 16 | 17 | 18 | 18 |
| index range, 4 rows | A | 20,000 | 20 | 22 | 22 | 24 | 24 |
| index range, 4 rows | A2 | 20,000 | 20 | 22 | 22 | 24 | 24 |
| index range, 4 rows | B | 20,000 | 20 | 22 | 22 | 23 | 24 |
| index range, 100 rows | A | 4,000 | 88 | 91 | 92 | 96 | 99 |
| index range, 100 rows | A2 | 4,000 | 88 | 91 | 92 | 96 | 99 |
| index range, 100 rows | B | 4,000 | 88 | 91 | 92 | 96 | 98 |
| index range, 2,000 rows | A | 400 | 1464 | 1734 | 1799 | 1936 | 1989 |
| index range, 2,000 rows | A2 | 400 | 1486 | 1737 | 1796 | 1941 | 1992 |
| index range, 2,000 rows | B | 400 | 1507 | 1739 | 1803 | 1951 | 2017 |
| index range, 50,000 rows | A | 40 | 35540 | 35935 | 36150 | 38405 | 40823 |
| index range, 50,000 rows | A2 | 40 | 35317 | 35574 | 35767 | 38485 | 40951 |
| index range, 50,000 rows | B | 40 | 21645 | 21831 | 21950 | 23987 | 24398 |
| full walk SELECT, 0 rows | A | 600 | 642 | 756 | 778 | 914 | 1063 |
| full walk SELECT, 0 rows | A2 | 600 | 642 | 753 | 776 | 906 | 1087 |
| full walk SELECT, 0 rows | B | 600 | 642 | 740 | 770 | 865 | 1042 |
| autocommit INSERT | A | 20,000 | 14 | 15 | 15 | 16 | 24 |
| autocommit INSERT | A2 | 20,000 | 14 | 15 | 15 | 16 | 24 |
| autocommit INSERT | B | 20,000 | 14 | 15 | 15 | 16 | 24 |
| autocommit point UPDATE | A | 40,000 | 14 | 14 | 14 | 15 | 18 |
| autocommit point UPDATE | A2 | 40,000 | 14 | 14 | 15 | 15 | 18 |
| autocommit point UPDATE | B | 40,000 | 13 | 14 | 14 | 15 | 17 |
| autocommit point DELETE | A | 20,000 | 13 | 14 | 14 | 14 | 16 |
| autocommit point DELETE | A2 | 20,000 | 13 | 14 | 14 | 14 | 15 |
| autocommit point DELETE | B | 20,000 | 13 | 13 | 14 | 14 | 16 |
| UPDATE by 64-key list | A | 2,000 | 102 | 106 | 116 | 140 | 267 |
| UPDATE by 64-key list | A2 | 2,000 | 102 | 104 | 105 | 130 | 258 |
| UPDATE by 64-key list | B | 2,000 | 99 | 101 | 102 | 111 | 250 |
| walked UPDATE, 0 rows | A | 600 | 2356 | 2497 | 2525 | 2698 | 2802 |
| walked UPDATE, 0 rows | A2 | 600 | 2348 | 2502 | 2525 | 2703 | 2786 |
| walked UPDATE, 0 rows | B | 600 | 2796 | 2940 | 2969 | 3059 | 3125 |
| `group` point UPDATE | A | 1,000 | 130 | 144 | 169 | 506 | 10797 |
| `group` point UPDATE | A2 | 1,000 | 130 | 137 | 140 | 280 | 370 |
| `group` point UPDATE | B | 1,000 | 129 | 134 | 140 | 292 | 380 |

### Cores = 4, set 2

Medians across rounds of each round's percentile, microseconds, client side.

| shape | arm | n per round | p0 | p25 | p50 | p95 | p99 |
|---|---|---|---|---|---|---|---|
| point SELECT by tuple key | A | 40,000 | 16 | 17 | 17 | 18 | 18 |
| point SELECT by tuple key | A2 | 40,000 | 16 | 17 | 17 | 18 | 19 |
| point SELECT by tuple key | B | 40,000 | 16 | 16 | 17 | 18 | 18 |
| index range, 4 rows | A | 20,000 | 20 | 22 | 22 | 24 | 24 |
| index range, 4 rows | A2 | 20,000 | 21 | 22 | 22 | 24 | 24 |
| index range, 4 rows | B | 20,000 | 20 | 22 | 22 | 23 | 24 |
| index range, 100 rows | A | 4,000 | 88 | 91 | 92 | 96 | 99 |
| index range, 100 rows | A2 | 4,000 | 88 | 92 | 93 | 96 | 99 |
| index range, 100 rows | B | 4,000 | 87 | 91 | 92 | 96 | 98 |
| index range, 2,000 rows | A | 400 | 1479 | 1731 | 1796 | 1944 | 2005 |
| index range, 2,000 rows | A2 | 400 | 1480 | 1739 | 1798 | 1948 | 2004 |
| index range, 2,000 rows | B | 400 | 1488 | 1739 | 1796 | 1945 | 2025 |
| index range, 50,000 rows | A | 40 | 35782 | 36017 | 36297 | 38502 | 40085 |
| index range, 50,000 rows | A2 | 40 | 35229 | 35813 | 36148 | 38402 | 41039 |
| index range, 50,000 rows | B | 40 | 21597 | 21845 | 22019 | 24171 | 24522 |
| full walk SELECT, 0 rows | A | 600 | 644 | 755 | 780 | 910 | 1070 |
| full walk SELECT, 0 rows | A2 | 600 | 643 | 754 | 779 | 931 | 1072 |
| full walk SELECT, 0 rows | B | 600 | 639 | 746 | 775 | 887 | 1022 |
| autocommit INSERT | A | 20,000 | 14 | 15 | 15 | 16 | 24 |
| autocommit INSERT | A2 | 20,000 | 15 | 15 | 16 | 16 | 24 |
| autocommit INSERT | B | 20,000 | 14 | 15 | 15 | 16 | 24 |
| autocommit point UPDATE | A | 40,000 | 14 | 14 | 14 | 15 | 18 |
| autocommit point UPDATE | A2 | 40,000 | 14 | 14 | 15 | 16 | 18 |
| autocommit point UPDATE | B | 40,000 | 13 | 14 | 14 | 15 | 18 |
| autocommit point DELETE | A | 20,000 | 13 | 13 | 14 | 14 | 15 |
| autocommit point DELETE | A2 | 20,000 | 13 | 14 | 14 | 15 | 16 |
| autocommit point DELETE | B | 20,000 | 13 | 13 | 14 | 14 | 16 |
| UPDATE by 64-key list | A | 2,000 | 102 | 104 | 104 | 132 | 261 |
| UPDATE by 64-key list | A2 | 2,000 | 102 | 104 | 105 | 129 | 264 |
| UPDATE by 64-key list | B | 2,000 | 100 | 102 | 102 | 115 | 258 |
| walked UPDATE, 0 rows | A | 600 | 2353 | 2501 | 2523 | 2695 | 2776 |
| walked UPDATE, 0 rows | A2 | 600 | 2356 | 2510 | 2534 | 2700 | 2772 |
| walked UPDATE, 0 rows | B | 600 | 2794 | 2946 | 2976 | 3057 | 3151 |
| `group` point UPDATE | A | 1,000 | 130 | 142 | 169 | 619 | 10884 |
| `group` point UPDATE | A2 | 1,000 | 127 | 136 | 141 | 288 | 371 |
| `group` point UPDATE | B | 1,000 | 130 | 137 | 144 | 634 | 2138 |

## 9. What this says about the engine

- **FA-R3 holds at one core, to the resolution of a 4 % copy-to-copy floor.**
  The yields, the clock asks and the id lead add nothing a same-binary copy
  does not show to the point statements (5 to 6 us), the short and 100-row
  ranges, the walk, the list `UPDATE` and the walked `UPDATE`. The one cost is the
  2,000-row range, +14 us: that is the shape that reads the clock (8 or more
  descents) and does not yield (under 256), and 14 us over 2,000 rows is
  7 ns a row, which is the size of a clock read per 8 descents. Read as
  consistent with that, **not attributed** - no profile was taken. The
  50,000-row range, which also reads the clock and does yield, shows no CPU
  cost, so the clock's price is either small or paid back by the flushes.
- **The 256-descent yield turns a large index range into a pipeline**: same
  server CPU, 1.5 times the client-observed rate and 36 % lower p50 for the
  50,000-row range, because rows leave at each boundary. This is the user-visible
  side of FA-S1 beside the stall it removed.
- **At cores = 4 the story is less clean and this run did not close it.** A
  walked `UPDATE` of 60,000 rows is 19 % dearer in 15 of 18 rounds, an `INSERT`
  about 3 to 4 % dearer, and both walking reads 2 to 3 % cheaper. The probe
  puts the walked `UPDATE`'s extra in poll time, not in yields. Nothing at
  cores = 1 reproduces it, so a cause that depends on `cores > 1` (the id
  lead's per-core windows for the `INSERT`; whichever core the session was on
  for the walk) is the first place to look; none was tested. FA-R3 as stated
  is **not shown to hold at cores = 4** for those two shapes.
- **A same-binary copy of the server is up to 4 % dearer than the original on
  a 5 us statement.** A per-statement cost under that is below what this
  harness can attribute to a change, whichever way it points.
- **The `group` cell cannot price change 2** on this device: the sync's fast and
  slow modes move a statement from 10 to 24 us and are not balanced between arms.
  The only difference read is B's slow-mode median about 3 us above A's and A2's,
  with overlapping ranges. A cell that holds the device's mode (or reads the
  inline and writer sync counts per round, as `fa_s0_census.py` does) is what
  would settle it.

## 10. What was cut, what was not run

- **Relation size**: one (60,000 rows); the 200 / 1K / 10K sweep of rule 9 was
  not run. The range axis spans 4 to 50,000 rows.
- **`strict` and `group` at more than one core**: `strict` not run. `group` ran at
  cores = 1 and cores = 4 and is read only as above.
- **Heap relations, `PURGE DROPPED COLUMNS` (a run, not priced), a prepared
  chain's reuse (EU) and any shape with a second session**: not run.
- **Cores = 4 with a placed session**: the core the session ran on was not
  recorded; 18 rounds, one session, no concurrency.
- **Attribution**: no profile; the mechanisms named above are hypotheses.
- **Pilot**: a first 7-round, half-size, cores = 1 run (05:07:34-05:09:09) is
  archived under `pilot/` and not reported; its direction agrees with section 3.
- **Time**: 18 minutes of the 45 minute budget; no hold for another session.

## 11. Follow-up: the four-core cost, by core (taken 05:29-05:36 UTC)

(Numbered 11 because sections 7 to 10 above are taken. Findings only: sections 1 to 10 keep the conclusions they had. Same binaries `ca58a1c2...` (A) and `52b233c7...` (B), same pinning (`taskset` and `reactor_cpus` 1,2,3,5, driver CPU 4), `cores = 4`, `relaxed`, a fresh server per run on `/home/ukjin/bench-runs/fa/close/work/`. Scripts and outputs: `archive/fa-close-v3.5.2-14-g8c1b97995/followup/`.)

**Finding.** The walked-`UPDATE` cost is real, **B-only and peer-core-only**: on core 0 B equals A, on a peer core (reactor 1, 2 or 3) B costs +14 % in one state of the relation and +12 % in the other. The `INSERT` cost did not reproduce in this harness. The +19 % of section 4 was the mixture of those states and of which core the session landed on.

### 11.1 The walked UPDATE by core

Statement `UPDATE t SET w = w WHERE w = -1` over 60,000 rows (relation freshly loaded, no inserts), one connection, `core` read from `sys.meta` (`volume` section) at the head of each loop. Two states appear in **both** binaries on every core: a **slow state** where every row judged takes the instance's commit-window lookup (`contention_visibility_window_lookups` rises by exactly 60,000 a statement, one per row, the latch and map find of `InstanceVisibility::LookupCommit`) and a **fast state** where that counter does not move. The relation passes from slow to fast once, about 11 to 13 s after the load, and never back. Three runs a binary, 100-statement loops (about 0.3 s) until 14 s after the load, CPU in microseconds per statement of server on-CPU time:

| binary | core | slow state, loops, CPU us/stmt | first fast loop, s after load | fast state, loops, CPU us/stmt |
|---|---|---|---|---|
| A | 2 | 39, 2,713..2,774 | 11.4 | 12, 1,954..1,983 |
| A | 0 | 39, 2,726..2,795 | 11.5 | 12, 1,956..1,971 |
| A | 2 | 39, 2,715..2,793 | 11.5 | 12, 1,958..1,986 |
| B | **1** | 39, **3,105..3,192** | **13.1** | 4, **2,194..2,208** |
| B | **1** | 39, **3,105..3,201** | **13.1** | 4, **2,198..2,216** |
| B | 0 | 39, 2,758..2,831 | 11.6 | 12, 1,948..1,963 |

A first harness (300-statement loops, one server a binary, reconnecting until a wanted core, `fa-close-*/followup/core2-{A,B}.json`) gave the same split with fewer, noisier loops: slow state A core 0 2,744, core 1 2,818, core 2 2,734; B core 0 2,722, **core 1 3,134, core 2 3,141, core 3 3,151**; fast state A 1,954 to 1,977 (cores 0, 2), B core 0 2,000 and **a peer core 2,210**. About a quarter of the loops there ended on another core than they began on (the placer re-decides at each autocommit statement's head), and those loops are in the file but not in this table. In the 3-run table the core is the one read at the start of the first loop; the CPU of each run stayed within a 3 % band, which a move would not have, but a move inside a run was not checked loop by loop.

| (binary, core) | slow state, us/stmt | fast state, us/stmt | window lookups per statement in the slow state |
|---|---|---|---|
| A, core 0 | 2,726..2,795 | 1,956..1,971 | 60,000 |
| A, peer core (2) | 2,713..2,793 | 1,954..1,986 | 60,000 |
| B, core 0 | 2,758..2,831 | 1,948..1,963 | 60,000 |
| **B, peer core (1; 1, 2, 3 in the first harness)** | **3,105..3,201 (+14 %)** | **2,194..2,216 (+12 %)** | 60,000 |

- **The hypothesis "B is slower only on a peer core" is kept**: A has no peer-core penalty (core 0 and core 2 within 1 %), B has none on core 0, and B has +0.4 ms (slow state) and +0.25 ms (fast state) on cores 1 to 3, in every B peer-core slow-state loop of the first harness (four, two of which ended on another core than they began on) and in both peer runs here.
- **Why section 4 read "+19 %, 15 of 18 rounds and equal in 3"** (a hypothesis built on 11.1, not measured round by round, since those rounds did not record the core): the section's cell ran at 5 to 9 s of a run (slow state in both arms) and the session sat on core 0 in some rounds (equal) and a peer core in the rest (+14 %, plus the 13.1 s against 11.5 s transition landing inside some cells).
- **A lookup per row is not the whole cost**: the window-lookup count per statement is identical on A and B (60,000), and the peer-core penalty persists in the fast state where there are no lookups, +0.25 ms or about 4 ns a row. So the per-row price on a peer core in B is **not** the commit-window lookup count; the lookup path's own cost is also higher there (+0.4 ms against +0.25 ms), which would fit a dearer latch or map on a peer core, **hypothesis, not measured**.

### 11.2 The commit-order floor

`sys.meta` has **no** field for the floor, the cores' transaction-id cursors, the window or the in-flight table. Its `txn` section is `read_only_begins`, `read_only_write_refusals`, `commits`, `rollbacks`, `ceiling_rollbacks`, `close_rollbacks`, `aborts`, `wait_aborts`, `read_horizon_lsn`, `read_horizon_core`, `read_horizon_age_us`; the nearest others are the `contention` counters (`contention_carves`, `contention_window_waits`, `contention_window_wait_us`, `contention_visibility_window_lookups`) and `load_cN_visibility_window_lookups` / `load_cN_waited_window_us`. Read on a fresh server of each binary before any write, after the 60,000-row load, and after the loops:

| field | A fresh | B fresh | reading |
|---|---|---|---|
| every `txn` field | equal but `read_horizon_core` (0 in A, 1 in B) and `read_horizon_age_us` (28, 109) | | the horizon's core is the one the first session was placed on |
| `contention_carves` | 4 | 1 | B cuts fewer id windows: the durable lead (FA-S4) at work, as designed |
| `contention_window_waits` | 0 | 5 | B waited on the window latch five times before any write; microseconds, 0 and 1 |

After the load both stay equal to within the same orders. After the loops the counters differ by the work done and not in kind (window lookups 21.9 M in A against 20.0 M in B; carves 42 against 2, B's again fewer). **The cursors and the floor cannot be read from `sys.meta` on either binary, so "the floor sits lower in B at four cores" is not tested as stated.** What the run does show about it: (a) the slow state is a state in which each judged row's writer is at or above the floor (every row takes `LookupCommit`) and the fast state is the floor having passed them; (b) B on a peer core leaves the slow state **1.5 to 1.7 s later** than A (13.1 s against 11.4 to 11.5 s after the load, in both peer-core runs; B on core 0, 11.6 s), so the floor passes the loaded rows later in B when the session is on a peer core. **That is consistent with the floor hypothesis for the transition, not for the cost in the fast state, where the floor is not consulted**, and what delays the floor (a core's cursor held by the lead, the `Reclaim` pass's timing) is **hypothesis**. The floor itself would need a counter or a debug read; not built here.

### 11.3 The profile

Not possible: `perf` is not installed on this host (`which perf` finds nothing), and `/proc/sys/kernel/perf_event_paranoid` is 2. Nothing was installed or raised. No symbol is attributed; the cost of 11.1 is located only by core, by state and by the lookup counter.

### 11.4 The INSERT

Autocommit prepared `INSERT` (10,000 a loop, after a loop of the above), CPU us/stmt by core as read before and after each loop, loops whose core did not move: A core 0 6.4, 6.4, 6.5 and peer 6.4, 6.3, 6.4; B core 0 6.9 (first, cold), 6.3, 6.4 and peer 6.2, 6.2, 6.3. **No B penalty on either core class here** (B 0 to 3 % *below* A on the peer cores), against +6.6 % / +7.0 % in section 4 in 18 of 18 rounds. The two harnesses differ in what ran before the insert loop (here a walk loop, there the full list of shapes), so **the section 4 INSERT cost is not located and not reproduced**; the first thing to vary is the history before it. Stays open, **hypothesis only**.

### 11.5 What each hypothesis became

| hypothesis | result |
|---|---|
| B is slower only on a peer core | **kept** for the walked `UPDATE` (A flat across cores, B +12 % to +14 % on cores 1 to 3, equal on core 0); no claim for the INSERT, which did not reproduce |
| the commit-order floor sits lower in B, so each judged row takes a slower path | **not testable** from `sys.meta` (no floor or cursor field); **kept in part**: the transition out of the per-row window lookup comes 1.5 to 1.7 s later on B's peer core; **killed as the whole cause**: the +12 % remains in the fast state, with zero lookups, and the lookup count per statement is the same in A and B |
| a profile names the symbols | not possible (no `perf`) |

### 11.6 Counters per statement, by placement (taken 05:36-05:37 UTC)

(Numbered 11.6 because 11.4 and 11.5 above are taken.) The fast state of the walked `UPDATE` (the relation past the slow-to-fast transition, 16 s after the load; `contention_visibility_window_lookups` did not move in any loop), `cores = 4`, a fresh server a placement, three loops of 200 `UPDATE t SET w = w WHERE w = -1` each, over the 60,000-row relation. `SELECT * FROM sys.meta` was read on the serving core right before and after each loop; a loop whose core moved was discarded and repeated (none was kept that moved). For B on a peer core a second session parked on core 0 read core 0's meta at the same two instants. Every numeric field's delta over 200 is in the archive (`followup/cnt-*.json`); the table gives the median of the three loops. Driver `followup/cnt.py`, report `followup/cntrep.py`.

| placement | serving core of the 3 loops | server CPU, us/stmt | wall, ms/stmt | foreground polls/stmt | foreground polled time, us/stmt |
|---|---|---|---|---|---|
| A, peer core | 1, 3, 1 | 1,954 / 1,976 / 1,956 | 2.136 / 2.166 / 2.140 | 6.005 | 1,903 |
| B, core 0 | 0, 0, 0 | 1,965 / 1,970 / 1,965 | 2.117 / 2.113 / 2.117 | 6.005 | 1,919 |
| **B, peer core** | 2, 1, 3 | **2,216 / 2,194 / 2,270** | **2.370 / 2.348 / 2.392** | 6.005 | **2,157** |

**The one counter that moves differently is `sched_foreground_polled_us` (and its twin `sched_foreground_consumed_us`): the time inside polls, +240 us a statement on B's peer core, the whole of the CPU difference** (A peer 1,903 and B core 0 1,919 against B peer 2,157, +12 %). Everything that *counts* an event is the same in all three placements to the last digit: foreground polls 6.005 a statement, `pool_hits` 374.0 (the same in core 0's view), `contention_visibility_window_lookups` 0, and no yield, pause, resume or slice counter exists in `sys.meta` (the only `rerun` and `retry` fields, `contention_structural_reruns` and `contention_miss_reruns`, moved by 0 in every placement). 322 numeric fields did not move in any placement.

Fields that differ between B peer and either other placement by more than 1 % or 0.5 a statement (per statement, median of 3 loops; the `load_c*` and `ash_recorded` rows and `read_horizon_age_us` only reflect which core was serving and the meta reads themselves; `wal_*` and `sched_idle*`/`wall` reflect core 0's tick and a loop's own duration):

| field | A peer | B core 0 | B peer | core 0's meta, B peer (parked session) |
|---|---|---|---|---|
| `sched_foreground_polled_us` | 1,902.8 | 1,918.7 | **2,157.4** | 0.7 |
| `sched_foreground_consumed_us` | -578.1 (negative: the cause was not investigated) | 1,917.2 | **2,157.4** | 0.7 |
| `sched_wall_us` | 2,143.7 | 2,119.9 | 2,376.5 | 2,376.5 |
| `sched_foreground_longest_poll_us` | 0.0 | 0.06 | 0.16 | 0.0 |
| `sched_iterations`, `sched_system_polls` | 7.41 | 7.20 | 7.32 | 4.34 |
| `sched_system_polled_us`, `_consumed_us` | 0.27 | 0.22 | 0.24 | 0.95 |
| `sched_idle_block_us` | 233.7 | 195.6 | 210.8 | 2,366.1 |
| `contention_syncs_writer` | 0.200 | 0.205 | 0.220 | 0.215 |
| `wal_syncs`, `wal_interval_syncs` (serving core's view) | 0 | 0.205 | 0 | 0.215 |
| `wal_durable_lsn` | 64.0 | 62.9 | 64.0 | 63.8 |
| `load_c*_busy_ppm`, `_foreground_ppm`, `_heads`, `_active_sessions` | the serving core's share | | | |

**Which sections are per core**: `sched_*` and `load_c*` are read from the session's core (core 0's view of `sched_wall_us` equals the peer's 2,376.5 because both are the loop's duration, but its `sched_foreground_polled_us` is 0.7, and its `sched_idle_block_us` 2,366 shows core 0 idle for the loop). `pool_*` and `contention_*` read the same on the serving core and on core 0 (`pool_hits` 374.0 on both); `wal_syncs` and `wal_interval_syncs` are core 0's tick's syncs, which a peer's view shows as 0 and core 0's view (and B core 0's own session) shows as about 0.2 a statement. **Core 0 does no extra work for the peer's walked `UPDATE`**: its meta for the B-peer loop moves only by its own tick (4.3 iterations, 0.215 syncs and the 2.2 idle blocks a statement), the same as B core 0's own tick, with 0 foreground polls (0.005) and 0.7 us of foreground time.

**Reading.** The extra 240 us a statement on B's peer core is **inside the poll, executed by the peer's own reactor, with no counted event behind it**: polls, pool hits, window lookups, reruns, syncs and core 0's work are equal. The exact thing it is is **not measured** (no counter in `sys.meta` names it, and there is no `perf` on this host, 11.3). **Hypotheses, not measured:** a per-row cost in B's walk that runs only where the session's reactor is not core 0 (a peer's cache or memory placement of a structure core 0 allocated; a per-core copy that core 0 holds warm), and the `SliceSpent` clock read, which is asked every 8 leaves on every core and so would be paid on core 0 too and is not the difference. The 4 ns a row of 11.1 (60,000 rows, 240 us) is the size to look for.

### 11.7 The cost across FA's stage binaries (taken 05:39-05:41 UTC)

Same method as 11.6 (fast state, 16 s after load, `cores = 4`, `reactor_cpus` 1,2,3,5, a loop is 200 walked `UPDATE t SET w = w WHERE w = -1` over 60,000 rows, a loop that moved core or touched a window lookup discarded; two kept loops a cell). One fresh server a binary, peer and core 0 sessions taken by reconnecting on that server. Copies in `.../close/bin/`: `kds_server.S4a` (`491564dfb`, sha256 `d53a68ab...`: FA-S4 step A and step B), `kds_server.S4` (`ed0ffce03`, sha256 `125faca5...`: all of FA-S4), reference B (`8c1b97995`). Driver `followup/cnt3.py`. Server CPU in us/statement, serving core in brackets; foreground polls were 6.0 a statement in every cell.

| binary | peer core, loop 1 / loop 2 | core 0, loop 1 / loop 2 | peer minus core 0 |
|---|---|---|---|
| `491564dfb` (FA-S4 steps A, B) | 1,972 (3) / 1,964 (2) | 1,962 / 1,966 | +5 us (+0.3 %) |
| `ed0ffce03` (all of FA-S4) | 1,963 (1) / 1,981 (2) | 1,972 / 1,967 | +3 us (+0.2 %) |
| `8c1b97995` (B, reference) | **2,199 (1) / 2,197 (1)** | 1,954 / 1,963 | **+240 us (+12 %)** |
| `8c1b97995`, second server | 2,204 (2) / 2,195 (1); again 2,216 (3) / 2,199 (1) | 1,969 / 1,968 | +230 to +250 us |
| `eec5268ae` (A, base), second server | 1,974 (3) / 1,956 (1); again 1,977 (3) / 1,970 (2) | 1,962 / 1,957 | +5 us (+0.3 %) |

**Only `8c1b97995` shows the peer-core penalty.** Neither FA-S4 binary has it (peer within 0.3 % of core 0, as A is), so **it did not enter with FA-S4**; it entered between `ed0ffce03` and `8c1b97995`, that is with FA-S3 (`4cb5287d3`, `PURGE DROPPED COLUMNS` as a run), FA-S1 or FA-S2 (`8c1b97995`, the outermost index step yields, a slice ends at its time, the reverse walk parks at a wait, and the write walk's clock asks of `command_dispatcher.cpp`). Which of those three is **not bisected** (no binary at `4cb5287d3` was used). The write walk's every-8-leaves clock ask is in `8c1b97995` and is the only change on this statement's path named in the work description; that is a hypothesis, not tested here, and 11.6 notes that a clock ask would be paid on core 0 as well.

**The priority discriminator could not be run on a peer core.** `SET PRIORITY analytic` places the session on the batch core, which is core 0 here (`max(1, cores / 4) = 1`, core 0 first): in 100 connects asked for a peer core after the `SET`, none landed there on A or on B. On core 0 the pause every 16 leaves is visible (foreground polls **23.0 a statement against 6.0**, about four times) and costs the same on both:

| binary, core 0 | normal priority, us/stmt, polls/stmt | analytic priority, us/stmt, polls/stmt |
|---|---|---|
| A | 1,962 / 1,957, 6.0 | 2,024 / 2,026, 23.0 |
| B | 1,954 / 1,963 (1,969 / 1,968), 6.0 | 2,040 / 2,037, 23.0 |

B is 13 us (+0.6 %) above A at analytic priority on core 0, against +0 to +12 us at normal priority: **the four-fold resumes add no B-over-A cost on core 0**, but core 0 never had the penalty, so this does not say whether the peer's cost is per resume. **Per resume versus per row or leaf on a peer core: not measured**; a way to run it would be a priority placement that puts the batch core on a peer (not available: core 0 is always the first batch core) or a build with a slice-length setting.

### 11.8 A variant without the write walk's time check (taken 05:42-05:46 UTC)

Diagnostic build, not a candidate: `8c1b97995` with the write walks' slice-clock ask taken out of `WalkBtreeLeaves` and `WalkHeapPages`. Copy `.../close/bin/kds_server.V`, sha256 `92b10e3b79e38f29...`. Cell as 11.7 (`cores = 4`, fast state, 200 walked `UPDATE t SET w = w WHERE w = -1`, two kept loops a cell, a loop that moved core discarded), V and B in the same sitting, driver `followup/cnt3.py` (extended to read `pool_hits`). Server CPU, us/statement, serving core in brackets; foreground polls 6.0 a statement and `pool_hits` 374 a statement in every cell.

| binary | peer core | core 0 | peer minus core 0 |
|---|---|---|---|
| V (no write-walk clock), sitting 2 | 2,244 (3) / 2,243 (3) | 1,967 / 1,965 | +277 us (+14 %) |
| V, sitting 3 | 2,218 (1) / 2,234 (2) | 1,966 / 1,971 | +257 us (+13 %) |
| B (`8c1b97995`), sitting 2 | 2,204 (1) / 2,206 (1) | 1,960 / 1,969 | +241 us (+12 %) |

**V keeps the peer-core penalty: taking the write walk's time check out does not remove it.** V is not cheaper than B on a peer core (2,218-2,244 against 2,204-2,241) and equals B on core 0. So the clock ask of the write walks is **not** the cause; the hypothesis of 11.7 is killed. What remains between `ed0ffce03` and `8c1b97995` is FA-S3, FA-S1 and FA-S2's other changes on this statement's path (the `SliceSpent`/`SliceClock` code in `step_vm`, anything those stages changed in the dispatcher or the walk), **not bisected**.

**A discarded sitting**: the first V and B sitting (V peer 2,637 / 2,666, V core 0 2,407 / 2,419, B peer 2,241 / 2,223, B core 0 1,964 / 1,963) ran while another session loaded the host (1-minute load 17.3, 0.9 before); V's cells there have foreground polled time (2.8 to 3.2 ms) above their CPU, so the process was descheduled, and they are not reported as a reading. The sittings above began at load 17 falling to 9 and 6 (`/proc/loadavg` at the end: 8.8) and their CPU cells are within 1 % of each other, but the load was not quiet; read them with that stated.

**The cell's table**: `CREATE TABLE t (id int64, k int64, w int64) BTREE`, a **btree** relation (clustered B+ tree), 60,000 rows, three `int64` columns. Row width: 24 bytes of columns and the 20-byte MVCC header, so about 44 bytes plus the null-free layout, **derived from the spec's row layout, not read from the running engine**. Leaves a statement: `pool_hits` is 374 per statement, which for 60,000 rows is about 160 rows per hit, so the walk touches on the order of 374 leaf fetches a statement (`pool_hits` counts every pool hit, which includes the descent and the maps and may be above the leaf count; the leaf count itself was **not measured**).

### 11.9 A binary at FA-S3's commit (taken 05:49-05:51 UTC)

`kds_server.S3` is the copy of `/home/ukjin/bench-runs/fa/bin/kds_server-4cb5287d3` (sha256 `b26746fa0e95ef4a...`): all of FA-S4 and FA-S3, without FA-S1 and FA-S2. The 1-minute load was 1.93 when the run began (3.94 five minutes earlier, waited for it to fall under 2; 4.9 before that) and 2.23 at its end; not fully quiet. Cell as 11.7 (`cores = 4`, fast state, 200 walked `UPDATE t SET w = w WHERE w = -1` over the 60,000-row btree, two kept loops a cell, a loop that moved core discarded), S3 and B in the same sitting, run twice (S3, B, S3, B). Driver `followup/cnt3.py`. Server CPU, us/statement, serving core in brackets; foreground polls 6.0 and `pool_hits` 374 a statement in every cell.

| binary | sitting | peer core | core 0 | peer minus core 0 |
|---|---|---|---|---|
| `4cb5287d3` (FA-S4, FA-S3) | 1 | 1,973 (3) / 1,983 (2) | 1,971 / 1,972 | +6 us (+0.3 %) |
| `4cb5287d3` | 2 | 1,988 (2) / 1,973 (3) | 1,970 / 1,977 | +7 us (+0.4 %) |
| `8c1b97995` (B) | 1 | **2,213 (2) / 2,210 (3)** | 1,963 / 1,963 | **+248 us (+12.6 %)** |
| `8c1b97995` (B) | 2 | **2,217 (2) / 2,213 (3)** | 1,962 / 1,963 | **+253 us (+12.9 %)** |

**`4cb5287d3` does not show the peer-core penalty and B does, in the same sittings, so the cost did not enter with FA-S3: it entered with FA-S1 or FA-S2 (the commit `8c1b97995`).** With 11.7 (absent at `ed0ffce03`) and 11.8 (still present with the write walks' clock ask removed), what is left is FA-S1 and FA-S2's changes other than the write-walk clock: the outermost index step's yield and the `SliceSpent` / `SliceClock` in `step_vm`, the reverse walk's park, and whatever those commits changed in the shared walk or dispatcher code that a btree write walk runs. That is **not bisected further** (no binary exists at FA-S1's own commit apart from `8c1b97995`, which holds both) and the mechanism is **not measured**.

### 11.10 A remedy candidate (taken 05:53-06:01 UTC)

Candidate C: `/home/ukjin/bench-runs/fa/bin/kds_server-c1-candidate`, copy `.../close/bin/kds_server.C`, sha256 `0541ff7f8627b3fe...`, uncommitted tree over `a7e1b2b0b`: the closing code with the write slice's clock a member of the dispatcher (the `WalkSlice` record on a write walk's stack back to base size) and the outermost index step yielding every 1,024 descents instead of 256. A is `eec5268ae`, B `8c1b97995` (the copies of section 1). **Load**: 1.96 (1-minute) when (a) began and 2.32 at its end; 2.30 when (b) began and 1.90 at its end, so (b) began slightly above the 2 asked for. Not a quiet host in the strict sense; every arm of a cell ran within seconds of the others.

**(a) The 11.7 cell, `cores = 4`**: fast state, 200 walked `UPDATE t SET w = w WHERE w = -1` over the 60,000-row btree, two kept loops, a loop that moved core discarded; each binary was run twice, in the order C B A C B A. Server CPU, us/statement, serving core in brackets; foreground polls 6.0 and `pool_hits` 374 a statement everywhere. Driver `followup/cnt3.py`.

| binary | sitting | peer core | core 0 | peer minus core 0 |
|---|---|---|---|---|
| C (candidate) | 1 | 1,982 (2) / 1,987 (2) | 1,983 / 1,979 | +3 us (+0.2 %) |
| C | 2 | 1,969 (1) / 1,979 (2) | 1,981 / 1,984 | -9 us (-0.5 %) |
| B (`8c1b97995`) | 1 | **2,219 (3) / 2,207 (1)** | 1,962 / 1,961 | **+251 us (+12.8 %)** |
| B | 2 | **2,201 (1) / 2,201 (1)** | 1,956 / 1,959 | **+244 us (+12.5 %)** |
| A (`eec5268ae`) | 1 | 1,976 (3) / 1,953 (1) | 1,957 / 1,958 | +7 us (+0.4 %) |
| A | 2 | 1,958 (2) / 1,973 (3) | 1,961 / 1,957 | +7 us (+0.4 %) |

**C removes the peer-core cost of the walked `UPDATE`**: its peer cells (1,969 to 1,987) equal its own core 0 and A's peer cells (1,953 to 1,976). On core 0 C is about 1 % above A and B (1,979 to 1,984 against 1,956 to 1,962), which is a small cost of C's own and the size of the placement floor of section 2, so it is **not read as a finding**. The stack-placement hypothesis (the +12 % is where the write walk's scratch sits on the thread's stack, not an instruction) is **consistent with this and not proven**: C changed two things, and this cell does not separate the frame's size from the clock's move to the dispatcher. The yield interval (change 2) is on the index step and does not run in a write walk; so the walk's frame or the clock member is what moved the cost, **which of the two is not measured**.

**(b) `cores = 1`**, interleaved A, B, C (the order rotating by round), 7 rounds, one fresh server an arm and round, the section 2 method (`tools/fa_close.py`, scale 2: 40,000 point `SELECT`s, 400 range statements of 2,000 rows, 40 of 50,000 rows an arm per round); the same run measured every other shape and is in `followup/fa-close-c1-cand.json`, not read here. Server CPU per statement, us:

Point `SELECT` (control; the code path of the three is the same)

| round | A | B | C | B/A | C/A |
|---|---|---|---|---|---|
| 1 | 5.2 | 5.3 | 5.3 | 1.011 | 1.006 |
| 2 | 5.2 | 5.3 | 5.2 | 1.006 | 0.999 |
| 3 | 5.2 | 5.2 | 5.4 | 0.995 | 1.037 |
| 4 | 5.2 | 5.2 | 5.3 | 1.000 | 1.008 |
| 5 | 5.2 | 5.1 | 5.3 | 0.988 | 1.008 |
| 6 | 5.3 | 5.2 | 5.2 | 0.983 | 0.993 |
| 7 | 5.2 | 5.2 | 5.2 | 0.989 | 0.993 |
| median (min..max) | 5.2 | 5.2 | 5.3 | 0.995 (0.983..1.011) | 1.006 (0.993..1.037) |

Index range, 2,000 rows

| round | A | B | C | B/A | C/A |
|---|---|---|---|---|---|
| 1 | 762.0 | 782.8 | 768.5 | 1.027 | 1.008 |
| 2 | 797.7 | 789.6 | 792.4 | 0.990 | 0.993 |
| 3 | 761.9 | 798.5 | 768.5 | 1.048 | 1.009 |
| 4 | 794.9 | 801.7 | 774.6 | 1.009 | 0.975 |
| 5 | 795.8 | 820.0 | 767.3 | 1.030 | 0.964 |
| 6 | 764.6 | 803.2 | 798.1 | 1.051 | 1.044 |
| 7 | 760.6 | 809.6 | 761.5 | 1.064 | 1.001 |
| median (min..max) | 764.6 (760.6..797.7) | 801.7 (782.8..820.0) | 768.5 (761.5..798.1) | **1.030** (0.990..1.064) | **1.001** (0.964..1.044) |

Index range, 50,000 rows

| round | A | B | C | B/A | C/A |
|---|---|---|---|---|---|
| 1 | 16,151 | 16,002 | 15,731 | 0.991 | 0.974 |
| 2 | 16,817 | 16,001 | 16,356 | 0.951 | 0.973 |
| 3 | 16,314 | 16,190 | 15,612 | 0.992 | 0.957 |
| 4 | 16,674 | 16,241 | 15,489 | 0.974 | 0.929 |
| 5 | 16,632 | 16,882 | 15,471 | 1.015 | 0.930 |
| 6 | 15,874 | 16,766 | 16,205 | 1.056 | 1.021 |
| 7 | 15,767 | 16,756 | 15,530 | 1.063 | 0.985 |
| median (min..max) | 16,314 | 16,241 | 15,612 | 0.992 (0.951..1.063) | 0.973 (0.929..1.021) |

Statements per second, median of the 7 rounds, for the 50,000-row range: A 28.4, B 45.0, C 45.3 (the pipelining of the rows' flush is kept at a 1,024-descent boundary); for the 2,000-row range: A 599, B 582, C 598.

**Does C remove each cost.** The peer-core walked `UPDATE` cost: **yes** (+12.6 % to about 0, (a)). The 2,000-row range's cost: **yes** at the medians (B/A 1.030 over these 7 rounds, with B above A in 6 of 7; C/A 1.001, C above A in 4 of 7, spread 0.964 to 1.044, so C is within the spread; the section 3 figure for B was +1.8 %, and B is +3.0 % here, the 3-arm run's own variation). The 50,000-row range shows no cost for B or C; C's median is 2.7 % below A, a gain inside the 0.929 to 1.021 spread, **not read as a finding**. The control moves by up to 3.7 % in one round (C/A 1.037), which is the floor.

## 12. The closing commit, `8cc42322c`

Measured 2026-11-30 06:11-06:25 UTC. **D** is the release server built at `8cc42322c` (**`git describe --tags` = `v3.5.2-16-g8cc42322c`**, FA's closing code: the remedy candidate of 11.10 committed, differing from it by comments only), source `/home/ukjin/bench-runs/fa/bin/kds_server-8cc42322c`, measured from `/home/ukjin/bench-runs/fa/close/bin/kds_server.D`, **sha256 `49ce6c46c4e3ffc3f4c877dfb407a4cb3ccb7389dc996142a5b6b8d023e404eb`** (verified before use). A is `eec5268ae` as before, A2 its second copy. Same host, device, pinning and drivers as sections 1 and 11. **Load** (1-minute): 3.2 when asked, waited until 1.98 (06:11); (a) began at 1.90 and ended at 1.79; (b) sitting 1 began at 1.79 and ended at 1.76; (b) sitting 2 began at 1.31 and ended at 1.06. Under 2 throughout, after the wait.

### 12.1 The walked `UPDATE` at `cores = 4` (the 11.7 cell)

Fast state, 200 walked `UPDATE t SET w = w WHERE w = -1` over the 60,000-row btree, two kept loops a cell, a loop that moved core discarded, order D A D A. Server CPU, us/statement, serving core in brackets; foreground polls 6.0 and `pool_hits` 374 a statement in every cell. Driver `followup/cnt3.py`.

| binary | sitting | peer core | core 0 | peer minus core 0 |
|---|---|---|---|---|
| D (`8cc42322c`) | 1 | 1,975 (3) / 1,964 (1) | 1,978 / 1,977 | -8 us (-0.4 %) |
| D | 2 | 1,982 (3) / 1,977 (2) | 1,975 / 1,969 | +8 us (+0.4 %) |
| A (`eec5268ae`) | 1 | 1,948 (1) / 1,962 (3) | 1,957 / 1,961 | -4 us (-0.2 %) |
| A | 2 | 1,978 (3) / 1,965 (1) | 1,960 / 1,959 | +12 us (+0.6 %) |

**The peer-core cost is absent at `8cc42322c`**: D's peer cells equal D's core 0 and A's peer cells to within 1 %. (B, `8c1b97995`, read +12.5 % to +12.9 % in 11.6 to 11.10.)

### 12.2 `cores = 1`, the `relaxed` shapes of section 3

Two sittings of 7 interleaved rounds, one fresh server an arm and round (the section 2 method, `tools/fa_close.py`, scale 2, statement counts as in section 2): **sitting 1** A and D (`followup/fa-close-c1-D.json`); **sitting 2** A, D and A2 (`followup/fa-close-c1-D3.json`), so the same-binary control is in a sitting of its own too. Server CPU per statement; statements/s is client-observed. The `group` cell was skipped. Cut: `cores = 4` for every shape but the walked `UPDATE`.

**Sitting 1: D/A, per round** (ratios; the columns are the section 2 cells)

| round | sel | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1.013 | 0.969 | 0.976 | 0.954 | 0.991 | 1.057 | 1.053 | 1.029 | 1.026 | 1.003 |
| 2 | 1.019 | 1.004 | 1.023 | 0.989 | 0.998 | 1.077 | 1.054 | 1.027 | 1.026 | 1.008 |
| 3 | 1.023 | 0.975 | 0.974 | 0.946 | 0.991 | 1.042 | 1.066 | 1.026 | 1.047 | 1.005 |
| 4 | 1.013 | 0.962 | 0.962 | 0.923 | 1.006 | 1.050 | 1.060 | 1.033 | 1.037 | 1.005 |
| 5 | 1.027 | 1.024 | 1.019 | 0.995 | 0.986 | 1.034 | 1.050 | 1.026 | 1.018 | 1.007 |
| 6 | 1.008 | 0.974 | 0.978 | 0.947 | 0.995 | 1.063 | 1.058 | 1.037 | 1.065 | 1.003 |
| 7 | 1.014 | 0.974 | 0.975 | 0.922 | 1.004 | 1.046 | 1.062 | 1.050 | 1.036 | 1.008 |

| shape | A us, median (min..max) | D us, median (min..max) | D/A median (min..max) | D above A | D/A statements/s median | A2/A, section 3 (min..max) |
|---|---|---|---|---|---|---|
| point SELECT (control) | 5.2 (5.2..5.3) | 5.3 (5.3..5.3) | **1.014** (1.008..1.027) | 7 of 7 | 1.000 | 1.017 (1.001..1.030) |
| range 100 rows | 46.5 (45.0..46.8) | 45.1 (44.9..46.7) | **0.974** (0.962..1.024) | 2 of 7 | 1.009 | 0.999 (0.967..1.033) |
| range 2,000 rows | 782.4 (754.2..791.2) | 765.6 (760.2..803.3) | **0.976** (0.962..1.023) | 2 of 7 | 1.010 | 0.998 (0.949..1.037) |
| range 50,000 rows | 16284.8 (15675.1..16803.4) | 15478.1 (15410.6..16594.4) | **0.947** (0.922..0.995) | 0 of 7 | 1.545 | 0.995 (0.925..1.038) |
| full walk, 0 rows | 625.8 (622.1..632.6) | 623.4 (619.9..626.1) | **0.995** (0.986..1.006) | 2 of 7 | 1.012 | 1.001 (0.984..1.008) |
| INSERT | 6.3 (6.3..6.4) | 6.7 (6.6..6.8) | **1.050** (1.034..1.077) | 7 of 7 | 0.987 | 1.027 (1.015..1.044) |
| point UPDATE | 6.0 (5.9..6.0) | 6.3 (6.3..6.4) | **1.058** (1.050..1.066) | 7 of 7 | 0.980 | 1.043 (1.025..1.051) |
| point DELETE | 5.3 (5.3..5.4) | 5.5 (5.4..5.5) | **1.029** (1.026..1.050) | 7 of 7 | 0.992 | 1.028 (1.015..1.044) |
| 64-key list UPDATE | 78.2 (77.0..79.1) | 80.8 (79.8..82.0) | **1.036** (1.018..1.065) | 7 of 7 | 0.956 | 1.016 (0.998..1.043) |
| walked UPDATE, 0 rows | 2041.0 (2036.2..2047.8) | 2053.5 (2050.0..2054.8) | **1.005** (1.003..1.008) | 7 of 7 | 0.993 | 1.001 (0.988..1.011) |

**Sitting 2 (A, D, A2 in one sitting): D/A and A2/A, per round, then the summary** (CPU us/statement medians)

D/A per round:

| round | sel | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1.005 | 0.977 | 0.982 | 0.947 | 0.996 | 1.076 | 1.058 | 1.035 | 1.026 | 1.002 |
| 2 | 1.023 | 0.963 | 0.957 | 0.913 | 0.994 | 1.068 | 1.062 | 1.046 | 1.025 | 1.009 |
| 3 | 1.034 | 1.027 | 1.055 | 1.061 | 0.996 | 1.065 | 1.058 | 1.043 | 1.031 | 1.005 |
| 4 | 1.024 | 0.999 | 1.012 | 0.982 | 0.999 | 1.066 | 1.066 | 1.064 | 1.014 | 1.005 |
| 5 | 1.004 | 1.000 | 1.019 | 0.982 | 1.002 | 1.053 | 1.046 | 1.044 | 1.015 | 1.010 |
| 6 | 1.020 | 0.999 | 1.018 | 1.020 | 0.994 | 1.050 | 1.045 | 1.028 | 1.023 | 1.000 |
| 7 | 1.008 | 0.994 | 1.014 | 0.991 | 0.997 | 1.033 | 1.076 | 1.045 | 1.036 | 1.006 |

A2/A per round (same sitting):

| round | sel | rng100 | rng2000 | rng50000 | walk | ins | upd | del | updlist | walkupd |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 1.009 | 1.005 | 1.005 | 1.000 | 1.001 | 1.021 | 1.045 | 1.028 | 1.032 | 0.997 |
| 2 | 1.031 | 0.960 | 0.951 | 0.932 | 1.000 | 1.036 | 1.046 | 1.034 | 1.019 | 1.001 |
| 3 | 1.034 | 1.001 | 1.004 | 1.003 | 0.998 | 1.021 | 1.047 | 1.037 | 1.039 | 0.999 |
| 4 | 1.022 | 0.999 | 0.999 | 0.996 | 0.998 | 1.030 | 1.055 | 1.045 | 1.011 | 1.000 |
| 5 | 0.995 | 1.003 | 1.003 | 0.997 | 1.001 | 1.022 | 1.043 | 1.029 | 1.027 | 0.999 |
| 6 | 1.031 | 0.979 | 0.975 | 0.972 | 0.996 | 1.015 | 1.031 | 1.015 | 1.026 | 0.997 |
| 7 | 1.006 | 0.989 | 0.991 | 0.971 | 1.002 | 1.025 | 1.044 | 1.027 | 1.032 | 1.000 |

| shape | A us median | D us median | D/A median (min..max) | D above A | A2/A median (min..max) | A2 above A | D/A2 median |
|---|---|---|---|---|---|---|---|
| point SELECT (control) | 5.2 | 5.3 | **1.020** (1.004..1.034) | 7 of 7 | 1.022 (0.995..1.034) | 6 of 7 | 1.000 |
| range 100 rows | 46.1 | 45.2 | **0.999** (0.963..1.027) | 1 of 7 | 0.999 (0.960..1.005) | 3 of 7 | 1.003 |
| range 2,000 rows | 778.6 | 769.9 | **1.014** (0.957..1.055) | 5 of 7 | 0.999 (0.951..1.005) | 3 of 7 | 1.016 |
| range 50,000 rows | 16262.6 | 15527.1 | **0.982** (0.913..1.061) | 2 of 7 | 0.996 (0.932..1.003) | 1 of 7 | 0.985 |
| full walk, 0 rows | 624.6 | 622.4 | **0.996** (0.994..1.002) | 1 of 7 | 1.000 (0.996..1.002) | 4 of 7 | 0.997 |
| INSERT | 6.3 | 6.7 | **1.065** (1.033..1.076) | 7 of 7 | 1.022 (1.015..1.036) | 7 of 7 | 1.034 |
| point UPDATE | 6.0 | 6.3 | **1.058** (1.045..1.076) | 7 of 7 | 1.045 (1.031..1.055) | 7 of 7 | 1.013 |
| point DELETE | 5.3 | 5.5 | **1.044** (1.028..1.064) | 7 of 7 | 1.029 (1.015..1.045) | 7 of 7 | 1.013 |
| 64-key list UPDATE | 78.1 | 80.0 | **1.025** (1.014..1.036) | 7 of 7 | 1.027 (1.011..1.039) | 7 of 7 | 0.996 |
| walked UPDATE, 0 rows | 2038.2 | 2050.0 | **1.005** (1.000..1.010) | 6 of 7 | 0.999 (0.997..1.001) | 2 of 7 | 1.005 |

### 12.3 Reading

- **The peer-core walked `UPDATE` cost is gone at `8cc42322c`** (12.1), the one cost the matrix found that was outside every control and large (+12.5 %).
- **The 2,000-row range shows no cost**: D/A median 0.976 (sitting 1) and 1.014 (sitting 2), D above A in 2 of 7 and 5 of 7 rounds, both inside the spread of the same-binary control (A2/A 0.951 to 1.005 in sitting 2). The 50,000-row range shows none (0.947 and 0.982, inside its spread of 0.913 to 1.061), and its statements per second stay at 1.545 times A's (the rows still leave at each yield boundary). Range 100, the full walk and the walked `UPDATE` at one core: no cost (D/A 0.999 to 1.005 in sitting 2, A2/A 0.999 to 1.000).
- **The 5 to 80 us write shapes read above A in 7 of 7 rounds in both sittings, and so does the control**: point `SELECT` +1.4 % and +2.0 % (A2/A +2.2 % in sitting 2), point `UPDATE` +5.8 % and +5.8 % (A2/A +4.5 %), point `DELETE` +2.9 % and +4.4 % (A2/A +2.9 %), 64-key list `UPDATE` +3.6 % and +2.5 % (A2/A +2.7 %). These are inside or at the edge of the copy-to-copy floor of section 2 and are not findings. **The `INSERT` is the one shape that stays above its control**: D/A 1.050 and 1.065 against A2/A 1.022 in the same sitting, D/A2 1.034, D above A in 14 of 14 rounds and its per-round minimum (1.033) at the control's maximum (1.036). About +3 % (about +0.2 us on 6.3 us) at one core, `relaxed`; **not seen on B at one core in section 3 (1.001) and not attributed**: no profile, one relation, two sittings; it may be D's file placement (a third file could carry its own placement shift, section 2) and this run cannot tell the two apart.
- **Not re-measured at `8cc42322c`**: the `cores = 4` matrix of section 4 (every shape but the walked `UPDATE` of 12.1, including the `cores = 4` `INSERT`), the `group` cell, `strict`, heap relations, a second session, the 200 / 1K / 10K relation sizes.

## 13. A second candidate: the member declared last

Measured 2026-11-30 06:20-06:28 UTC. **E** is `/home/ukjin/bench-runs/fa/bin/kds_server-c2-candidate`, copy `.../close/bin/kds_server.E`, sha256 `981a5ef8c4b2a7db...`, an uncommitted tree over `8cc42322c`: D with one change, the dispatcher's new member (the write slice's clock) declared last in the class so no other member's offset moves. The hypothesis tested: D's +3 % on the autocommit `INSERT` is the 16-byte shift of every dispatcher member declared after the new one. A is `eec5268ae`, A2 its second copy, D is `8cc42322c`. **Load** (1-minute): 0.78 when (b) began (06:20), 1.06 when it ended (06:25); 1.06 when the `cores = 4` cell began and 1.42 when it ended. Quiet by the under-2 rule.

### 13.1 `cores = 1`, `relaxed`, 9 interleaved rounds of A, A2, D, E

One fresh server an arm and round, the order rotating by round (four rotations over 9 rounds), `tools/fa_close.py`, scale 2, statement counts as section 2; raw `followup/fa-close-c1-E.json`. Server CPU per statement, us. Ratios are medians (min..max) over the 9 rounds, `[n/9]` the rounds in which the first binary is above the second.

| shape | A us (min..max) | A2 us | D us | E us | A2/A med (min..max) [above] | D/A | E/A | D/A2 med | E/A2 med (min..max) [above A2] |
|---|---|---|---|---|---|---|---|---|---|
| point SELECT (control) | 5.2 (5.2..5.3) | 5.3 | 5.3 | 5.2 | 1.013 (1.007..1.034) [9/9] | 1.020 (1.002..1.036) [9/9] | 0.999 (0.985..1.017) [2/9] | 1.002 | 0.982 (0.968..1.001) [1/9] |
| INSERT | 6.3 (6.3..6.4) | 6.5 | 6.5 | 6.3 | 1.026 (1.004..1.033) [9/9] | 1.031 (1.001..1.071) [9/9] | 0.998 (0.980..1.040) [3/9] | 1.010 | 0.975 (0.968..1.013) [3/9] |
| point UPDATE | 6.0 (5.9..6.0) | 6.2 | 6.3 | 6.1 | 1.041 (1.037..1.051) [9/9] | 1.060 (1.046..1.075) [9/9] | 1.014 (0.999..1.041) [8/9] | 1.015 | 0.974 (0.951..0.991) [0/9] |
| point DELETE | 5.3 (5.2..5.4) | 5.4 | 5.5 | 5.3 | 1.029 (1.012..1.044) [9/9] | 1.039 (1.025..1.051) [9/9] | 1.004 (0.987..1.018) [5/9] | 1.010 | 0.979 (0.955..0.988) [0/9] |
| 64-key list UPDATE | 78.4 (77.5..78.7) | 80.7 | 80.8 | 77.9 | 1.031 (1.003..1.059) [9/9] | 1.032 (1.019..1.051) [9/9] | 1.000 (0.981..1.031) [5/9] | 1.003 | 0.969 (0.926..1.000) [0/9] |
| walked UPDATE, 0 rows | 2039.2 (2032.4..2043.9) | 2037.5 | 2054.7 | 2056.3 | 1.002 (0.994..1.006) [6/9] | 1.007 (1.003..1.017) [9/9] | 1.008 (1.001..1.014) [9/9] | 1.008 | 1.007 (1.004..1.014) [9/9] |
| range 2,000 rows | 757.5 (754.1..791.2) | 780.5 | 788.1 | 787.7 | 1.006 (0.953..1.049) [5/9] | 1.010 (0.955..1.059) [5/9] | 1.007 (0.962..1.065) [6/9] | 1.010 | 1.017 (0.956..1.066) [6/9] |

per-round ratios, INSERT and point UPDATE:

| round | order | ins A2/A | ins D/A | ins E/A | upd A2/A | upd D/A | upd E/A |
|---|---|---|---|---|---|---|---|
| 1 | rotated | 1.026 | 1.063 | 1.031 | 1.051 | 1.046 | 0.999 |
| 2 | rotated | 1.014 | 1.050 | 1.027 | 1.039 | 1.049 | 1.012 |
| 3 | rotated | 1.023 | 1.064 | 0.998 | 1.051 | 1.060 | 1.041 |
| 4 | rotated | 1.033 | 1.071 | 1.040 | 1.048 | 1.057 | 1.003 |
| 5 | rotated | 1.004 | 1.001 | 0.980 | 1.039 | 1.054 | 1.012 |
| 6 | rotated | 1.031 | 1.031 | 0.998 | 1.041 | 1.064 | 1.014 |
| 7 | rotated | 1.032 | 1.028 | 0.999 | 1.037 | 1.064 | 1.015 |
| 8 | rotated | 1.019 | 1.029 | 0.992 | 1.039 | 1.075 | 1.020 |
| 9 | rotated | 1.027 | 1.020 | 0.997 | 1.045 | 1.068 | 1.020 |

### 13.2 The walked `UPDATE` at `cores = 4`, E alone (the 11.7 cell)

Fast state, two kept loops of 200 a cell, two sittings; CPU us/statement, serving core in brackets; foreground polls 6.0 and `pool_hits` 374 a statement.

| binary | sitting | peer core | core 0 | peer minus core 0 |
|---|---|---|---|---|
| E | 1 | 1,966 (1) / 1,990 (3) | 1,973 / 1,977 | +3 us (+0.2 %) |
| E | 2 | 1,992 (3) / 1,980 (2) | 1,973 / 1,976 | +12 us (+0.6 %) |

### 13.3 Reading

- **E keeps the peer-core cost at zero**: peer cells 1,966 to 1,992 against core 0's 1,973 to 1,977, within 1 % (B read +12.5 %).
- **E brings the `INSERT` inside the A2 control's spread**: E/A 0.998 (0.980..1.040), above A in 3 of 9 rounds, against D/A 1.031 above A in 9 of 9; E/A2 0.975, below its control in 6 of 9 rounds. Point `UPDATE` (E/A 1.014 against D/A 1.060), point `DELETE` (1.004 against 1.039) and the list `UPDATE` (1.000 against 1.032) move the same way. In this sitting D's `INSERT` over the control is D/A2 1.010 (1.034 in section 12), so the reading is smaller here than there.
- **This does not confirm the offset hypothesis, and the control says why.** A2 is the same bytes as A and reads above A in 9 of 9 rounds on the point shapes (A2/A 1.013 to 1.041), the same size as D against E (D/E about 1.03 to 1.05 on `INSERT`, `UPDATE`, `DELETE`). Three differently placed files of one binary differ by as much as the effect. What the run shows: E is not above the control on any short shape and D is; **that the cause is the member order is a hypothesis consistent with it, not separated from file placement**, and the same run cannot do it (it would take a second copy of E and a second copy of D).
- **The walked `UPDATE` at one core reads +0.7 % (D/A 1.007, 9 of 9) and +0.8 % (E/A 1.008, 9 of 9) against A2/A 1.002 (6 of 9)**: about +15 us on 2,039 us in both candidates, equal in D and E, so not changed by the member order; small, and not attributed. The 2,000-row range: E/A 1.007 (0.962..1.065), D/A 1.010, A2/A 1.006: no cost outside the spread.
- The Finding at the head of the file is **not** rewritten by this section.
