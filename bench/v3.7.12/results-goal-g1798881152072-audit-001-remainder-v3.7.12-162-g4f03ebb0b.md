# Goal run G1798881152072: AUDIT_001's remaining findings, `v3.7.12-162-g4f03ebb0b` against its start and against the code before the audit

**No regression in C01, C02 or C04 against either base, by the rule written
before the first cell. Against the run's start NOPM reads +7.0 % in C01 (ranges
disjoint), +9.5 % in C04 (barely disjoint) and +5.8 % in C02 (overlapping). Two
cells an arm: the sizes are indicative, the absence of a loss is what the cells
were run for.** [measured]

## Stamp

| | |
|---|---|
| **Written** | 2027-01-03 (KST), by CLA, worktree `goal-1798881152065-r1` |
| **B** | `5d72a3a47`: `dev` before AUDIT_001's first 39 fixes and AUDIT_002 |
| **S** | `8451f9504`: this run's start, with both in |
| **N** | `4f03ebb0b`, `v3.7.12-162-g4f03ebb0b`: this run's last engine commit when the cells ran. `6cfc677ed` above it changes an error path of `sys.templates` only |
| **Method** | `DEV-ASIS`: the host's NVMe (`nvme0n1`, Sandisk Optimus 5100 500GB, XFS), run whatever the probe reads. Chosen by CLA under auto gate, not named by the operator |
| **Load** | `db-perf-archive`'s scenarios C01 (baseline mix, W10), C02 (one warehouse, 16 terminals) and C04 (one terminal), configuration `KDS-v3.7.0-JI`, driver mode `only-dlw`, its harness copied from goal run G1798640327858. 40 s ramp-up and 150 s measured, 60 s rest before a cell, seed 0 |
| **Order** | B S N N S B in each scenario; scenarios C02, C04, C01; 2027-01-03 00:24 to 01:43 (KST) |
| **Host** | Intel Core Ultra 7 270K Plus, Linux 7.3.11, scheduler `scx_bpfland`, governor `powersave`; server on CPUs 0-7, driver on 8-11 |
| **Lock** | every cell under `mlock measure`; the recorded wait is 0 s for all 18 |
| **Guard** | the harness's foreign-load guard stopped no cell |
| **Raw** | `~/bench-runs/g072/rig` (`RULE.md`, `queue.out`, `cells.txt`, `dpa-runs/`, `ash-*.txt`), outside the tree |
| **Not collected** | p0 and p25 (the driver writes p50 up); PostgreSQL; C03 |

## The rule

Written before the first cell (`RULE.md`): a regression is a rise of NewOrder
p99 or p99.9, in percent over ten, larger than p50's gain in percent, or a NOPM
loss outside both arms' ranges. One extension was allowed, two more cells an arm
if N against S read a regression. It did not, so none was added.

## Result

Geometric means of two cells, NewOrder in milliseconds.

| Scenario | Arm | NOPM [range] | p50 | p99 | p99.9 |
|---|---|---|---|---|---|
| C01 | B | 143,870 [131,431 to 157,486] | 1.513 | 31.01 | 94.84 |
| | S | 160,211 [159,005 to 161,427] | 1.142 | 27.95 | 88.76 |
| | N | 171,451 [169,028 to 173,910] | 1.064 | 22.20 | 67.59 |
| C02 | B | 184,378 [179,638 to 189,244] | 1.090 | 17.47 | 31.95 |
| | S | 174,442 [165,550 to 183,812] | 1.037 | 18.02 | 55.47 |
| | N | 184,624 [173,872 to 196,042] | 1.025 | 17.54 | 30.64 |
| C04 | B | 38,321 [35,060 to 41,884] | 0.569 | 11.80 | 15.88 |
| | S | 38,898 [35,889 to 42,159] | 0.564 | 12.16 | 15.30 |
| | N | 42,580 [42,307 to 42,854] | 0.553 | 11.35 | 13.75 |

| Scenario | Pair | NOPM | p50 | p99 | p99.9 | By the rule |
|---|---|---|---|---|---|---|
| C01 | N against S | +7.0 % | -6.8 % | -20.6 % | -23.9 % | no regression |
| | N against B | +19.2 % | -29.7 % | -28.4 % | -28.7 % | no regression |
| | S against B | +11.4 % | -24.6 % | -9.9 % | -6.4 % | no regression |
| C02 | N against S | +5.8 % | -1.1 % | -2.7 % | -44.8 % | no regression |
| | N against B | +0.1 % | -5.9 % | +0.4 % | -4.1 % | no regression |
| | S against B | -5.4 % | -4.9 % | +3.2 % | +73.6 % | **regression** |
| C04 | N against S | +9.5 % | -1.9 % | -6.6 % | -10.1 % | no regression |
| | N against B | +11.1 % | -2.8 % | -3.8 % | -13.4 % | no regression |
| | S against B | +1.5 % | -0.9 % | +3.0 % | -3.6 % | no regression |

**S against B in C02 is the one pair the rule marks.** It compares the two
earlier sessions' work, and N, which holds that work, does not show it. The
p99.9 behind it is one cell's 81.3 ms (S2); B's own two cells read 21.2 and
48.1. Whether this run's changes removed a loss or the cells drew one is not
decided by two cells.

**The gains over B are partly spread**: B's C01 cells stand 20 % apart and its
C04 cells 19 %. In C04 the first two cells of the block (B1, S2) read 35,060 and
35,889 and every later one 41,884 or more, in all three arms, so the block's
start explains most of N's gain there: N took cells 3 and 4.

## Every cell, in the order run

Probe: one 4,096 B write and sync at a time for 2 s, before the cell.

| Cell | NOPM | NewOrder p50 | p99 | p99.9 | Payment p50 | Server CPU, us a transaction | KiB written a transaction | Probe, syncs in 2 s |
|---|---|---|---|---|---|---|---|---|
| B1-C02 | 189,244 | 1.12 | 17.2 | 21.2 | 1.00 | 285 | 7.1 | 25,136 |
| S2-C02 | 165,550 | 1.04 | 18.7 | 81.3 | 1.00 | 273 | 8.0 | 21,763 |
| N3-C02 | 196,042 | 1.02 | 17.0 | 22.9 | 0.99 | 255 | 6.9 | 14,618 |
| N4-C02 | 173,872 | 1.03 | 18.1 | 41.1 | 0.99 | 262 | 7.1 | 12,370 |
| S5-C02 | 183,812 | 1.03 | 17.4 | 37.8 | 0.99 | 267 | 7.2 | 12,965 |
| B6-C02 | 179,638 | 1.06 | 17.7 | 48.1 | 1.00 | 281 | 7.5 | 12,897 |
| B1-C04 | 35,060 | 0.58 | 12.2 | 18.0 | 0.22 | 303 | 18.7 | 8,535 |
| S2-C04 | 35,889 | 0.58 | 13.0 | 16.9 | 0.22 | 303 | 18.6 | 12,822 |
| N3-C04 | 42,854 | 0.55 | 11.3 | 13.7 | 0.21 | 278 | 17.9 | 25,781 |
| N4-C04 | 42,307 | 0.56 | 11.4 | 13.8 | 0.21 | 277 | 18.0 | 25,450 |
| S5-C04 | 42,159 | 0.55 | 11.3 | 13.8 | 0.21 | 284 | 18.0 | 10,110 |
| B6-C04 | 41,884 | 0.56 | 11.4 | 14.0 | 0.22 | 284 | 18.0 | 11,093 |
| B1-C01 | 157,486 | 1.39 | 33.5 | 87.6 | 0.97 | 314 | 14.3 | 25,505 |
| S2-C01 | 161,427 | 1.12 | 32.6 | 84.9 | 0.96 | 298 | 14.3 | 22,009 |
| N3-C01 | 173,910 | 1.04 | 21.9 | 73.1 | 0.96 | 281 | 13.4 | 21,366 |
| N4-C01 | 169,028 | 1.09 | 22.5 | 62.5 | 0.96 | 282 | 13.9 | 25,984 |
| S5-C01 | 159,005 | 1.16 | 24.0 | 92.8 | 0.97 | 296 | 14.3 | 25,964 |
| B6-C01 | 131,431 | 1.64 | 28.7 | 102.7 | 0.97 | 323 | 15.1 | 11,619 |

Server CPU is reported and no bar (`bench/README.md`). N reads the lowest in
each scenario, in both of its cells.

## Waits

`sys.ash` at the end of the last cell of each arm, share of samples. C04 has
fewer than 300 samples a cell.

| Scenario | Arm | `commit.wal_flush` | `app.lock_wait` | Session CPU | Background CPU | `io.page_read` |
|---|---|---|---|---|---|---|
| C01 | B | 88.3 % | 0.2 % | 7.5 % | 3.1 % | 0.3 % |
| | S | 85.4 % | 0.3 % | 10.5 % | 2.8 % | 0.2 % |
| | N | 88.2 % | 0.2 % | 7.6 % | 3.0 % | 0.2 % |
| C02 | B | 78.9 % | 10.2 % | 7.5 % | 3.0 % | - |
| | S | 80.5 % | 9.4 % | 6.9 % | 3.0 % | 0.0 % |
| | N | 78.8 % | 11.8 % | 6.0 % | 3.0 % | 0.0 % |
| C04 | B | 55.4 % | - | 12.2 % | 31.1 % | 0.3 % |
| | S | 53.0 % | - | 10.6 % | 33.7 % | - |
| | N | 53.5 % | - | 13.5 % | 32.3 % | 0.4 % |

The log's sync bounds all three arms, and no change of this run shortens it.
What these scenarios can show of the run is therefore small by construction;
its larger effects are in the cells below, where the changed path is the load.

## Cells of single changes

Each change kept for speed has its figure, arms and repetitions in
`AUDIT/AUDIT_001_20270102_1143/verdicts/` (`p1.md`, `p2.md`, `p3.md`,
`parent.md`). `DEV-TMPFS` unless named: the log on tmpfs, no durability. Other
workers' servers ran on the host during part of `p3.md`'s cells, each cell under
the lock. The largest:

| Finding | Cell | Before | After | Ranges |
|---|---|---|---|---|
| 34-3, 19-5 | 500-row `UPDATE` walks, 8 cores, tps (p99, ms) | 2,454 (22.2) | 5,034 (8.6) | - |
| 20-5 | point-read misses, 8 cores, tps | 351,741; 293,969 | 406,369 (+15.5 %); 361,746 (+23.1 %) | disjoint in both |
| 19-3 | one transaction of 60,000 named inserts, s | 0.881 | 0.109 | - |
| 05-1 | point reads beside one long statement, 4 cores, p99, us | 872 [55 to 3,295,435] | 16 [15 to 16] | disjoint |
| 13-3 | another table's point read beside a heap's deletes, p99.9, ms | 2.20, 2.11, 2.59 | 0.49, 0.53, 0.50 | disjoint |
| 06-3 | reclaim of a 2,000-page chain, p99.9 of a read beside it, ms (data file `DEV-ASIS`) | 63 to 142 | about 0.5 | disjoint |
| 11-1 | query-layer join by `WHERE`, 2 x 2,000 rows | refused after 0.46 s, 1.35 GiB | about 5 ms, 75 MiB | - |
| 10-8 | join build, 20,000 keys `n << 32`, ms | 131 | 3.6 | - |

Eight changes were built, showed no effect and were taken out: 04-2, 12-3, 13-5,
20-1, 20-2, 20-8, 22-5, 24-3. Their figures are in the same files.
