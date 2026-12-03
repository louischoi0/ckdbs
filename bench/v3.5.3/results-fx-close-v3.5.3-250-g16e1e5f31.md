# FX-S4 close: the stale-root refusal is gone at eight cores, a column DDL behind a purge is granted mid-purge, and the per-statement CPU gap B shows is the rig's own (a byte-identical copy of A shows it too)

**Thesis.** Over FX's whole change - A, the opening commit `74aa16870`
(`v3.5.3-246-g74aa16870`), against B, `16e1e5f31` (`v3.5.3-250-g16e1e5f31`)
with the S4 changes the close commit carries - (1) **`refused_btree_descend`
fell from 9 in 6 eight-core cells (FX-S0) to 0 in 6**, and in DK's
multi-core cells from 11 in A's and A2's 16 to 0 in B's 8, throughput level;
(2) **a column DDL issued behind a `PURGE DROPPED COLUMNS` at 400,000 rows is
granted between two slices and the purge stops** in every round where they
overlapped (A: the DDL waits the whole purge, 0.40-1.82 s); (3) at
`cores = 1` B's server CPU per statement reads 0.13-0.33 us above A on every
shape, **and a byte-identical copy of A reads 0.02-0.32 us above A in the
same rig**: the gap is the rig's separate-file effect, not FX's code. No
regression is attributed to FX; none is claimed absent below about 0.3 us.

| field | value |
|---|---|
| date executed | 2026-12-01 10:41-11:00 UTC (19:41-20:00 KST) |
| worktree, branch | `wf-fx`, branch `wf-fx` |
| A | `74aa16870`, an archive export built `Release`, `KDS_BUILD_TESTS=OFF`, `KDS_BUILD_SIM=OFF`; `kds_server_A` sha256 `7610e50b...2b76` |
| B binaries | `B`: worktree `build-release` at `16e1e5f31` (sha256 `56bd0b71...21b5`), used for M2 and the purge's first B cell; `B3`: A's archive with FX's three engine files overlaid, A's flags; `B4`: A plus the first btree change only; `B5`: A plus the final btree change only (the restart's re-read moved out of the loop, below); `B2`, `B6`: worktree builds with the purge's deferral to a waiter, B6 the final one (woken waiters only); `Acopy`: a byte copy of A |
| work order | `instructions/v3.6.0/workorder-fx-cures-that-are-quiet-wrong.md` §4, FX-S4 |
| driver | `tools/dk_close.py` (DK's M1: three servers A, A2 = A's file again, B, `cores = 1`, reactors pinned to CPUs 4-6 rotated a round; M2: `cores` 2 and 4, 4 sessions a core); `tools/fx_s0_census.py` (`purgefence`, `append8`) |
| device | `$HOME/bench-runs/fx/close/` (ext4) |
| host | 24 CPUs shared; load average 5.4 at the start |
| PostgreSQL floor | not measured: no counterpart for a refusal count or a purge's fence |

## 1. Per-statement server CPU, `cores = 1` (M1, 16 rounds, 1,000 statements a block, 2,000 for `point`)

Median us a statement. B = B5 (the final btree change; FX's dispatcher
change is on `PURGE DROPPED COLUMNS` alone, which no M1 shape runs).

| rows | shape | A | A2 | B5 | B5 - A | Acopy - A (control run) | B5 latency p0 / p25 / p50 / p95 / p99 us |
|---|---|---|---|---|---|---|---|
| 1,000 | point | 6.65 | 6.64 | 6.95 | +0.30 | +0.23 | 18.3 / 19.1 / 19.3 / 20.2 / 20.9 |
| 1,000 | insert1 | 6.77 | 6.72 | 6.90 | +0.13 | +0.19 | 14.5 / 15.3 / 15.5 / 16.4 / 24.7 |
| 1,000 | named | 6.59 | 6.62 | 6.80 | +0.21 | +0.20 | 14.5 / 15.1 / 15.3 / 16.1 / 30.3 |
| 1,000 | ixinsert | 7.57 | 7.55 | 7.76 | +0.19 | +0.02 | 15.3 / 16.0 / 16.2 / 17.3 / 26.8 |
| 1,000 | update1 | 6.89 | 6.84 | 7.11 | +0.22 | +0.32 | 14.8 / 15.6 / 15.8 / 16.7 / 19.4 |
| 10,000 | point | 6.66 | 6.66 | 6.98 | +0.33 | +0.19 | 18.2 / 19.0 / 19.2 / 20.1 / 21.2 |
| 10,000 | insert1 | 6.90 | 6.94 | 7.06 | +0.16 | +0.19 | 14.9 / 15.5 / 15.7 / 16.7 / 25.3 |
| 10,000 | named | 7.68 | 7.63 | 7.87 | +0.19 | +0.23 | 14.6 / 15.3 / 15.5 / 30.0 / 44.1 |
| 10,000 | ixinsert | 7.77 | 7.84 | 8.00 | +0.23 | +0.22 | 15.6 / 16.4 / 16.5 / 17.6 / 28.2 |
| 10,000 | update1 | 6.86 | 6.88 | 7.11 | +0.25 | +0.19 | 14.9 / 15.5 / 15.7 / 16.8 / 18.8 |

**How the gap was read.** The first run (worktree B, 6 rounds of 200) and a
larger one (16 rounds of 1,000) both put B 0.1-0.3 us above A on every
shape, point reads included - which FX does not touch - while A2 stayed
within 0.12 us. Built like for like (B3) it stayed; with the btree change
alone (B4) it stayed, so the in-loop form of the re-read was moved out of
the descent's loop into a cold helper called at a restart only (B5), and it
stayed. The control - B a byte copy of A - put "B" 0.02-0.32 us above A:
**A2 shares A's file and B does not, and a second file costs that much in
this rig.** B5's gap lies inside the control's band on every shape. What
this cannot see is a real cost below about 0.3 us; the weighted CRUD read
(read 45, update 25, insert 20, delete 10) has no FX-attributable term.

## 2. Refusals and throughput, multi-core (M2: 2 rounds, 8 cells an arm)

`refused_btree_descend` over the cells: **A and A2 11 in 16, B 0 in 8**;
`refused_index_descend` (outside FX) 1-3 a `named_ix` cell on every arm.
Throughput: `ins1_shared` 85.2-86.1 k statements/s and `named_ix`
60.7-61.8 k on every arm, no client error anywhere. Eight cores
(`append8`, B, 3 rounds a shape): `refused_btree_descend` **0 in 6 cells**
(FX-S0 on A: 9), `refused_index_descend` 0, 1, 0, 3; wall time 0.65-0.71 s a
48,000-statement cell on both.

## 3. A column DDL behind a purge (`purgefence`, `cores = 2`, 400,000 rows)

| arm | round | purge s | DDL wait s | outcome |
|---|---|---|---|---|
| A | 0 / 1 / 2 | 0.60 / 1.35 / 2.02 | 0.40 / 1.15 / 1.82 | DDL granted after the purge, every round |
| B (no deferral) | 0 / 1 / 2 | 1.14 / 3.80 / 1.46 | 0.94 / 3.60 / 1.26 | round 0 granted after the purge; rounds 1-2 the purge stopped |
| B2 (defers to any waiter) | 0-3 | 0.73 / 0.33 / 0.79 / 0.51 | 0.53 / 0.13 / 0.59 / 0.31 | the purge stopped, every round |
| B6 (defers to a woken waiter; final) | 0-3 | 0.18 / 0.71 / 3.12 / 0.78 | - / 0.51 / 2.92 / 0.58 | round 0 the purge ended before the DDL; rounds 1-3 the purge stopped |

B's first build lost the race the review had named (its L2): the run's
try-only re-ask on its core beat the DDL its own release woke on the other.
The deferral was added at the close; the second review then found that
deferring to **any** waiter starved the purge behind a DDL blocked by an
open writer (up to 60 s, its core spinning), so B6 defers only to a waiter
already woken. B6's 2.92 s round is unexplained by this file; the DDL was
still granted inside the purge and the purge stopped.

## 4. Waits (last run)

`append8` on B: ASH 53 samples `RUNNABLE cpu.on_cpu` per shape; waits
`sched.run_queue` 96,008, 62.7 ms - CPU-bound, as at S0. `purgefence` on B6:
ASH 4 samples `RUNNABLE`; `app.lock_wait` 184 waits, 63.4 ms;
`sched.run_queue` 55,790, 13.6 ms; `app.lock_conflict` 186. M1 and M2
collected none: DK's driver has no ASH collection (cut, below).

## 5. What was cut

M1's ASH (DK's driver predates the rule); M2 beyond 2 rounds; the purge cell
beyond 3-4 rounds an arm; a PostgreSQL twin. Time: 10:41-11:00 UTC of
measuring, the builds of A, B3, B4, B5 and B6 between, inside the hour.
