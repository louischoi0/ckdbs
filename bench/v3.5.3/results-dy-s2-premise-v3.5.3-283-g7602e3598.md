# DY-S2 premise: a roll that switches into a prepared segment still holds the append latch for 67-71 % of the window, because it waits for the body instead of the sync

**Thesis.** On `wf-dy`, two states of DY-S2's stream change, each run once in BQ-S1's `relaxed` bulk cell (`tools/bl_mixed.py`, 4 cores, 30 s window), **miss DY-R6's bar on both of its halves**, and the stall is the same size as the base's: the roll's hold summed over the window is **23.1 s of 29.8 s (77 %) on the base `v3.5.3-280-ge6205c898`, 22.7 s of 31.8 s (71 %) with the first stream change, 20.1 s of 30.1 s (67 %) with the second** (`v3.5.3-283-g7602e3598`). What changed is *what the roll waits for*, not *whether it waits*: the base waits for the WAL writer thread's `fdatasync` already in flight (93 % of its hold), the first change adopts a prepared body in 6 of 31 in-window rolls and for the other 25 is the old creating roll with the same gate wait (96.6 % of its hold), and the second adopts **24 of 24** and waits for the body's build in all of them: **no gate, no own sync, no header, rename or directory sync under the latch, and 100.0 % of the hold is the body wait.**

| arm (one run each) | rolls in window | hold p50 | hold p99 (= max, n <= 31) | bar 10 ms | co-located reader, schedule p99 | alone, schedule p99 | ratio (bar 2x) |
|---|---|---|---|---|---|---|---|
| A: base `e6205c898` | 21 | 800.5 ms | 3,234.6 ms | missed, 323x | 2,489,158.6 us | 613.9 us | 4,055x |
| B1: `79d1bf365` + uncommitted stream change | 31 | 458.8 ms | 2,491.8 ms | missed, 249x | 1,661,650.7 us | 613.9 us | 2,707x |
| B2: `7602e3598` | 24 | 680.0 ms | 2,779.1 ms | missed, 278x | 2,099,395.8 us | 613.9 us | 3,420x |

(The "alone" denominator is one isolated run, taken on B1's binary: readers only, no bulk writer, no roll. It is the same for all three rows because it is the only one taken. Every p99 here is of n <= 31 rolls, so it is the maximum, not a tail estimate.)

Findings, each in its section:

- **(a) The bar is missed by 249-323x on the hold and 2,707-4,055x on the reader, in all three arms, in one run each.** The gaps are two orders of magnitude over any spread a single run could hide, but no spread was measured (section 7), and the arms' differences in rows/s (104,221 / 143,811 / 115,383) are **not established** as differences.
- **(b) B1 shows the mechanism working and then not being used.** Rolls 1-12 all adopted (hold 5-52 us, no wait of any kind); from segment 13 on, 25 of 26 rolls were creating rolls, and each paid the gate again (21.9 s of its 22.7 s). The roll lines do not record why a body that was `hit` (ready) was not adopted (section 2).
- **(c) B2 never fell back, and the wait it kept is the body's.** 20 of 24 in-window rolls waited more than 10 ms for the body (p50 680.0 ms, max 2,779.1 ms; 7 rolls >= 1 s). The writer, unheld, fills a 64 MiB segment in 283-292 ms (rolls 2-9); a body that was not ready took at least 342 ms to 3,082 ms to appear (median 1,123 ms, n = 20), 1.2x to 10.7x that fill (section 3).
- **(d) DY-Q7's count is 0.** `wal_roll_bound` is 0 in B1 and B2's windows and every roll line carries `bound=0`: the bound of two unnamed segments latched no roll, so it is not what the bar was missed for.
- **(e) Where the stall is, as measured and as inferred, is section 8**: the limiting rate in this cell is the body preparer's, not the latch's, so a mechanism that keeps the body wait under the append latch cannot meet a 10 ms bar here (inference, marked).

**Baseline.** This engine's own earlier number for the shape is DY-S0's, `bench/v3.5.0/results-dy-s0-premise-v3.4.17-178-g630ecc359.md` (`relaxed` hold p50 574.42 ms, p99 3,001.34 ms, 2 runs, 60 rolls), and BQ-S1's at `v2.7.0-909-g4cf30270` (hold p50 331 ms, p99 788 ms, max 1.21 s; `git show e571ae574:bench/v3.0.0/results-bq-s1-segment-roll-v2.7.0-909-g4cf30270.md`; it is deleted from the tree and held at `e571ae574`). **Neither is like-for-like** (other commits, other days; BQ's host was an 8-vCPU Azure VM on ext4); section 6 sets them beside A. PostgreSQL's floor was not measured for this shape.

## 0. Stamp

| Item | Value |
|---|---|
| Executed | Premise 1 (three cells: B1 mixed, A mixed, B1 isolated): **2026-12-02 02:55:25-02:57:24 UTC (11:55-11:57 KST)**, 119 s wall for the three cells (`premise1/beat`). Premise 2 (one cell: B2 mixed): **2026-12-02 03:07:27-03:08:07 UTC (12:07-12:08 KST)**, 40 s of cell (`premise2/beat`). Written 2026-12-02 03:22 UTC (12:22 KST) from the existing files |
| Lock wait | Every run was started through `/home/ukjin/workspaces/orchestration/bin/mlock measure`. The premise-2 cell's wall time was **238 s for a cell of about 40 s, so it waited about 198 s for the measure lock** (an estimate from the wall time, not a lock log). The three premise-1 cells took 119 s wall together; their lock wait was not separated |
| Worktree / branch | `wf-dy`; A and B1 on `wf-dy`; B2 on `wf-dy-s2-unlanded` (a side branch, **not landed**) |
| Commits | **A**: base `e6205c898`, `git describe --tags` = **`v3.5.3-280-ge6205c898`**. **B1**: HEAD `79d1bf365` = **`v3.5.3-282-g79d1bf365` plus DY-S2's first stream change, uncommitted** (no commit names that tree; a shared stream's roll switches into a prepared segment when the body is ready, else it is the creating roll; the next body asked for at half a segment). **B2**: **`v3.5.3-283-g7602e3598`** (the same plus the next body asked for right after a roll and an adoption that waits out a body build in progress) |
| Tree | A: the base commit; whether the tree was clean when its binary was built is not recorded. B1: dirty by construction (the uncommitted change above); the file records no diff of it. B2: a commit; whether the tree was clean when its binary was built is not recorded |
| Binaries | Measured copies, not the build tree's: `/home/ukjin/bench-runs/wf-dy/bin-ab/kds_server_A` sha256 prefix **`79a944361d2bf882`**, `kds_server_B_premise1` **`3dccfaddc78f8d9d`**, `kds_server_B_premise2` **`c53c015936bd2080`** (each run's JSON carries `bin_sha256`; the three prefixes match the JSONs). The copies' mtimes: A 2026-12-01 21:21:11 -0500, B1 21:55:02 -0500, B2 22:04:09 -0500. **The source binary's own mtime was not recorded** (this worktree holds no `build-release/kds_server` now), so a copy's mtime is the only provenance. A's copy is 56 min after its commit (20:25:04 -0500); B1's is 19 min after HEAD `79d1bf365` (21:36:04 -0500), consistent with an uncommitted change built on it; **B2's copy is 10 min 45 s *before* its commit's timestamp (22:14:54 -0500)**: the commit message says it records the tree the premise run measured, and this file cannot verify that the binary was built from exactly that tree. Build type: `build-release` per the task, **not re-verified from the binary** |
| Device | Data file and WAL directory under `/home/ukjin/bench-runs/wf-dy/`, on `/dev/mapper/fedora-root`, **xfs** (`df -T` and `mount` read in this session; the runs' JSONs carry `data_device` `/dev/mapper/fedora-root xfs`). Not tmpfs |
| Host | Server reactors pinned to CPUs 0-3, the driver (and so the server's other threads) under `taskset -c 0-7`, clients on CPUs 8-23 (`premise.sh`). Load average at each cell's start: B1 mixed 2.73, A mixed 3.69, B1 isolated 4.09, **B2 mixed 3.87 (5-min 6.00)**; `pgrep` found no `cc1plus`, `cmake --build`, `ctest` or `ninja` before any cell. **At B2's end `host_after` lists one `mlock build` wrapper of another session (`wf-gc`, a `cmake --build` and `ctest` command line); whether it was waiting for the lock or had started building during the window is not shown**, so B2's host was not proven quiet to its last second |
| Server configuration | `cores = 4`, `durability = relaxed`, `buffer_pool_frames = 131072`, `log_level = info`, 64 MiB segments, checkpoint cadence 5,000 ms, session balancer live, every other key default. One fresh server and data file per run |
| Driver | `tools/bl_mixed.py`, BQ-S1's cell C1; the exact command is `/home/ukjin/bench-runs/wf-dy/bin/premise.sh`: `--cores 4 --seconds 30 --warmup 2 --runs 1 --max-wait 0 --max-load 4 --server-cpus 0,1,2,3 --client-cpus 8-23 --frames 131072 --log-level info --ctl-core 0 --durability relaxed --arm mixed|isolated --readers 6 --rate 400 --placement spread`. `errors` and `refusals` are 0 in all four runs |
| Runs | **One per cell. Not the repeated design**: cut to fit the operator's 25-minute stage budget (2026-12-01). So **no run-to-run spread is known**, and no difference between arms in rows/s is established |
| Waits collection | **Not collected through ASH.** These are single runs, none a repeated cell's last run, and the server was not started with `ash_interval_ms = 100`; no `sys.ash` read was taken. The wait breakdown this file has is the roll lines' components and the `meta_delta` counters (SHOW META deltas over the window), section 5 |
| Archive | The raw files are **not archived** under `bench/v3.5.3/archive/`: the task limited this stage to writing this one file. They stay at `/home/ukjin/bench-runs/wf-dy/premise1/{A,B_premise1}/out/` and `.../premise2/B_premise2/out/` (one JSON and one `.s.log` per run), consoles beside them |
| Suite | **Not executed for this file** (analysis of existing runs). The B2 commit's own message states: no review, no mutant run and no full suite ran on that tree; 61 roll and simulator cells passed in Debug. Nothing is stated for B1's uncommitted tree |
| Percentiles | Hold percentiles are nearest-rank over the in-window rolls (a roll is in the window when its `start_ns` lies in `[m0_mono_ns, m1_mono_ns]`); reader percentiles are the driver's own, as its JSON carries them (no p75 or p90) |

## 1. What the three arms are

| arm | binary | roll |
|---|---|---|
| **A** | base `e6205c898` (`v3.5.3-280`) | the latched roll: the roll waits for the writer thread's sync in flight (the gate), makes its own sync, creates the segment (header, rename, directory sync), all under the latch |
| **B1** | `79d1bf365` + uncommitted stream change | switches into a prepared segment if the body is ready; else is the creating roll of A. Next body asked for at half a segment |
| **B2** | `7602e3598` | as B1 with the next body asked for right after a roll, and an adoption that **waits out a body build in progress** instead of falling to the creating roll |
| iso | B1's binary | the isolated arm: the 6 readers alone, no bulk writer, so no roll (0 rolls, `wal_rolls` delta 0) |

A and the B arms also differ by DY-S1's device half (the adoption and naming contract), which the base lacks and which nothing calls but the B arms' stream. The cell is BQ-S1's C1: 6 open-loop point readers at 400/s in total, a 10,000-row unindexed walker, and a 1,024-row bulk `INSERT` closed loop; `--placement spread`. **The load placer moved sessions during the window** (`moves_in_window` 2-3), and `per_core_valid` is false, so no per-core reading of the readers is claimed. Row-set sweep (200 / 1K / 10K): does not apply; a roll's cost is a function of log bytes and the device, as in DY-S0 and BQ-S1, and the inserter's relation grows by 3-4 million rows a window here.

## 2. The roll's hold, per arm

The window sum is the figure that says how much of the run the append latch was held; it is the sum over in-window rolls, so a roll that straddles the window's end is counted whole.

| arm | rolls in window | adopted | creating, body `hit` | creating, body `waited` | rolls at the bound | window | sum of hold | share of window |
|---|---|---|---|---|---|---|---|---|
| A | 21 | n/a (no adoption) | 14 | 7 | n/a (no such counter) | 29.84 s | 23.105 s | **77.4 %** |
| B1 | 31 | 6 | 13 | 12 | **0** | 31.78 s | 22.673 s | **71.3 %** |
| B2 | 24 | **24** | 0 | 0 | **0** | 30.10 s | 20.128 s | **66.9 %** |

(B1's window is 31.78 s because the driver's `m1` was taken after its stop; the share uses each run's own bounds.)

The hold's distribution, per roll, in milliseconds:

| arm | n | p0 | p25 | p50 | p75 | p90 | p99 | max |
|---|---|---|---|---|---|---|---|---|
| A | 21 | 68.411 ms | 593.767 ms | 800.536 ms | 950.284 ms | 2,819.380 ms | 3,234.627 ms | 3,234.627 ms |
| B1 | 31 | 0.005 ms | 18.332 ms | 458.801 ms | 1,395.785 ms | 1,823.484 ms | 2,491.817 ms | 2,491.817 ms |
| B2 | 24 | 0.041 ms | 56.038 ms | 679.963 ms | 1,039.120 ms | 2,195.004 ms | 2,779.144 ms | 2,779.144 ms |

Rolls over the 10 ms bar: A 21 of 21 (smallest 68.4 ms), B1 25 of 31 (smallest 17.9 ms), B2 20 of 24 (smallest 21.2 ms). The rolls under the bar are all adopted rolls that found the body ready: B1's six hold 5-52 us, B2's four hold 41-65 us.

What each hold is made of, summed over the window's rolls (the roll lines' components, in microseconds; `create` is shown without its body wait, which the log counts inside it for A and B1):

| arm | sum of hold | seal | flush | sync gate (wait on the writer's sync in flight) | roll's own sync | create, header + rename + dirsync | body wait | unaccounted |
|---|---|---|---|---|---|---|---|---|
| A | 23,105,416 us | 699 us | 0 us | **21,523,645 us (93.2 %)** | 36 us | 504,384 us (2.2 %) | 1,076,560 us (4.7 %) | 92 us |
| B1 | 22,672,848 us | 1,073 us | 0 us | **21,902,058 us (96.6 %)** | 11,570 us | 237,322 us (1.0 %) | 520,718 us (2.3 %) | 107 us |
| B2 | 20,128,357 us | 881 us | 0 us | 0 us | 0 us | 0 us | **20,127,452 us (100.0 %)** | 24 us |

B1 by roll class: the 6 adopted rolls sum to 148 us of hold; the 13 `hit` creating rolls sum to 5.82 s (gate 5.68 s); the 12 `waited` creating rolls sum to 16.85 s (gate 16.23 s, body wait 0.52 s). **In B1 the roll log shows the first 12 segments adopted (holds 5-52 us), then adoption in one more roll (segment 24, 23 us) and creating rolls in the other 25 of 26.** The lines say `body=hit` for 13 of them, i.e. the body was ready, and they do not say why a ready body was not adopted (`bound` is 0 in every one, so not the bound); the reason is not determinable from the files and this file does not guess.

## 3. B2, every roll: how fast the writer fills a segment, and how long a body takes to appear

B2's log holds 31 roll lines: seven in the load phase before the window (rolls on core 0), 24 inside it (on core 1, where the balancer had put the inserter). "Fill time" is the interval from the previous roll's end to this roll's start, so it contains no hold. The body is asked for right after a roll, so for a roll that waited, **fill + wait is the time the body took to appear** (a lower bound if the ask came after the previous roll's end; for a roll with no wait it is only an upper bound on the build).

| seg | rolled on core | in window | start (from window start) | fill time | body wait | fill + wait | hold |
|---|---|---|---|---|---|---|---|
| 1 | 0 | no (load) | -1.80 s | - | 0.000 ms | - | 0.027 ms |
| 2 | 0 | no (load) | -1.50 s | 291.8 ms | 0.001 ms | 291.8 ms | 0.024 ms |
| 3 | 0 | no (load) | -1.22 s | 287.2 ms | 0.001 ms | 287.2 ms | 0.057 ms |
| 4 | 0 | no (load) | -0.93 s | 287.2 ms | 0.001 ms | 287.2 ms | 0.051 ms |
| 5 | 0 | no (load) | -0.64 s | 291.2 ms | 0.001 ms | 291.2 ms | 0.011 ms |
| 6 | 0 | no (load) | -0.35 s | 284.1 ms | 0.001 ms | 284.1 ms | 0.045 ms |
| 7 | 0 | no (load) | -0.07 s | 287.3 ms | 0.001 ms | 287.3 ms | 0.036 ms |
| 8 | 1 | yes | +0.22 s | 286.9 ms | 0.001 ms | 286.9 ms | 0.065 ms |
| 9 | 1 | yes | +0.50 s | 282.7 ms | 0.001 ms | 282.7 ms | 0.041 ms |
| 10 | 1 | yes | +0.79 s | 285.6 ms | 679.937 ms | 965.5 ms | 679.963 ms |
| 11 | 1 | yes | +1.77 s | 300.4 ms | 154.657 ms | 455.1 ms | 154.690 ms |
| 12 | 1 | yes | +2.23 s | 302.0 ms | 981.961 ms | 1,284.0 ms | 982.022 ms |
| 13 | 1 | yes | +3.50 s | 292.3 ms | 720.006 ms | 1,012.3 ms | 720.063 ms |
| 14 | 1 | yes | +4.52 s | 303.0 ms | 551.368 ms | 854.3 ms | 551.409 ms |
| 15 | 1 | yes | +5.36 s | 286.6 ms | 146.871 ms | 433.5 ms | 146.912 ms |
| 16 | 1 | yes | +6.22 s | 717.0 ms | 576.491 ms | 1,293.5 ms | 576.500 ms |
| 17 | 1 | yes | +7.09 s | 289.7 ms | 1,039.116 ms | 1,328.8 ms | 1,039.120 ms |
| 18 | 1 | yes | +9.47 s | 1,341.4 ms | 0.001 ms | 1,341.4 ms | 0.058 ms |
| 19 | 1 | yes | +9.77 s | 303.3 ms | 2,779.135 ms | 3,082.5 ms | 2,779.144 ms |
| 20 | 1 | yes | +12.89 s | 334.0 ms | 2,194.947 ms | 2,529.0 ms | 2,195.004 ms |
| 21 | 1 | yes | +15.38 s | 299.9 ms | 773.369 ms | 1,073.3 ms | 773.377 ms |
| 22 | 1 | yes | +16.47 s | 309.9 ms | 842.672 ms | 1,152.5 ms | 842.725 ms |
| 23 | 1 | yes | +17.66 s | 346.7 ms | 1,766.630 ms | 2,113.4 ms | 1,766.661 ms |
| 24 | 1 | yes | +19.74 s | 314.2 ms | 779.731 ms | 1,093.9 ms | 779.737 ms |
| 25 | 1 | yes | +21.44 s | 924.7 ms | 21.226 ms | 946.0 ms | 21.241 ms |
| 26 | 1 | yes | +21.78 s | 313.1 ms | 1,489.079 ms | 1,802.2 ms | 1,489.141 ms |
| 27 | 1 | yes | +23.58 s | 315.6 ms | 2,491.672 ms | 2,807.2 ms | 2,491.726 ms |
| 28 | 1 | yes | +26.39 s | 315.3 ms | 1,768.262 ms | 2,083.6 ms | 1,768.272 ms |
| 29 | 1 | yes | +28.45 s | 298.9 ms | 0.001 ms | 298.9 ms | 0.062 ms |
| 30 | 1 | yes | +28.74 s | 286.2 ms | 55.977 ms | 342.2 ms | 56.038 ms |
| 31 | 1 | yes | +29.07 s | 268.8 ms | 314.341 ms | 583.1 ms | 314.386 ms |

What it shows (measured):

- **Unheld, the writer fills a segment in 283-292 ms** (rolls 2-9, eight consecutive; median 287 ms). At the 64 MiB segment size that is about 223 MiB/s (estimate: segment size over fill time, confidence medium; the log's own byte counter is the window's 51.4 MiB/s, which includes the holds). The cycle in the window is a fill of about 0.39 s (mean over the 24, long fills included) plus a mean hold of 0.84 s, i.e. 64 MiB per about 1.2 s, which agrees with the 51.4 MiB/s measured.
- **Early, the body is ready inside one fill; later it is not.** Rolls 2-9 waited 1 us: the body took no more than about 285 ms. From roll 10 on, **20 of the 22 rolls waited 21 ms to 2,779 ms**; for them the body took at least **342 ms, 1,123 ms at the median, 3,082 ms at the worst** (n = 20; 1.2x to 10.7x the 287 ms early fill). The first long wait began at +0.79 s, **before** the first core-0 checkpoint run of the window (+1.69 s to +19.43 s, 17,221 pages, per the server log), so the checkpoint is not the first cause here; what else was on the device is not measured.
- **The two exceptions are rolls that followed a long fill**: roll 18 (fill 1,341 ms, wait 1 us) and roll 29 (fill 299 ms, wait 1 us); roll 25 (fill 925 ms) waited 21 ms and roll 16 (fill 717 ms) waited 576 ms. Three fills (717, 925 and 1,341 ms) contain no hold; why the appenders were slow to fill them is not attributed by these runs.
- **Seven of 24 holds are over one second; the largest, 2,779 ms (roll 19), is a body that took at least 3,082 ms.**

## 4. The co-located point reader

The reader's service time is from the send; its schedule latency is from the open-loop due instant and charges a stalled session for the wait it could not start in (the reading DY-S0 used for the bar). Microseconds; n is the sample count.

| arm | metric | n | p0 | p25 | p50 | p95 | p99 | p99.9 | max |
|---|---|---|---|---|---|---|---|---|---|
| alone (iso) | service | 12,006 | 61.0 us | 185.7 us | 250.6 us | 382.2 us | 439.4 us | 523.6 us | 1,876.8 us |
| alone (iso) | from schedule | 12,006 | 80.8 us | 302.6 us | 395.3 us | 550.5 us | **613.9 us** | 1,170.2 us | 1,973.9 us |
| A | service | 11,933 | 27.9 us | 140.7 us | 226.7 us | 357.2 us | 416.5 us | 792,917.5 us | 3,226,733.4 us |
| A | from schedule | 11,933 | 74.1 us | 305.7 us | 398.4 us | 863,686.3 us | **2,489,158.6 us** | 3,138,059.4 us | 3,226,882.7 us |
| B1 | service | 12,000 | 28.8 us | 98.5 us | 217.9 us | 364.1 us | 439.4 us | 586,325.4 us | 2,484,474.9 us |
| B1 | from schedule | 12,000 | 43.2 us | 273.7 us | 383.6 us | 751,983.4 us | **1,661,650.7 us** | 2,306,222.4 us | 2,484,613.2 us |
| B2 | service | 12,006 | 29.1 us | 160.9 us | 238.7 us | 379.1 us | 458.7 us | 679,295.8 us | 2,894,700.3 us |
| B2 | from schedule | 12,006 | 69.6 us | 325.4 us | 405.6 us | 907,502.2 us | **2,099,395.8 us** | 2,716,783.5 us | 2,894,753.5 us |

**The bar's reading** (schedule p99 against twice the isolated p99 = 1,227.8 us): A 4,055x, B1 2,707x, B2 3,420x, all outside. **Even p95 is a stall in every arm** (752-908 ms against 551 us alone): more than 5 % of reader statements were charged a roll's wait. **The service p99 alone is inside 2x** (A 416.5 us, B1 439.4 us, B2 458.7 us against 439.4 us alone: 0.95x, 1.00x, 1.04x), which is expected and says nothing about the roll: the service time starts at the send, after the stalled session was able to start. The spread of the service p99 across the four runs, 416.5-458.7 us (10 %), is the only floor these runs offer (it is not a designed control); a delta under it is not a finding. The mixed arms' reader p50 (218-239 us) is below the isolated one's (250.6 us) by 5-13 %, of the order of that 10 % spread, and is not claimed as a finding.

**The stalled samples are the rolls' samples.** A slow sample is a reader statement more than 1,000 us late from its schedule; it overlaps a roll if `[due, due + latency]` intersects the roll's `[start_ns, end_ns]` (both CLOCK_MONOTONIC), every roll line of the server log counted, load phase included.

| run | slow samples | overlapping a roll | slow over 10 ms | of them overlapping a roll | longest slow sample outside every roll |
|---|---|---|---|---|---|
| iso | 18 | 0 | 0 | n/a | 1,974 us |
| A | 1,667 | 1,582 (94.9 %) | 1,637 | 1,569 (95.8 %) | 212,098 us |
| B1 | 1,551 | 1,545 (99.6 %) | 1,523 | 1,523 (100 %) | 6,295 us |
| B2 | 1,486 | 1,456 (98.0 %) | 1,446 | 1,444 (99.9 %) | 16,531 us |

Essentially every reader sample over 10 ms lies inside a roll, in B1 and B2; in A 68 samples over 10 ms (up to 212 ms) lie outside every roll, which these runs do not attribute (A's server log shows checkpoint runs with 3.6-4.2 s log-park or latch-flush-park times in the window).

## 5. Waits

DY-R6 and the stage ask for the wait breakdown of the measured unit. **Not collected through ASH** (section 0); the figures below are the roll lines' components (section 2) and SHOW META deltas over each window, in microseconds. A roll's hold is a sum of waits; the whole hold is a wait (seal and flush are under 1.1 ms in total per run).

| wait | A | B1 | B2 | what it is |
|---|---|---|---|---|
| roll hold (sum, `wal_roll_hold_us`) | 23,105,425 us | 22,672,867 us | 20,128,370 us | the append latch held across a roll |
| of it: writer-sync gate | 21,523,657 us | 21,902,069 us | 0 us | the roll waiting for the WAL writer thread's `fdatasync` in flight |
| of it: body wait | 1,076,563 us | 520,723 us | 20,127,464 us | the roll waiting for the next segment's body |
| of it: create (header, rename, dirsync), own sync | 504,392 us (create less body wait) + 46 us | 237,330 us + 11,581 us | 0 us + 0 us | the creating roll's own device calls |
| core 0's wait on the stream latch (`contention_wal_stream_wait_us`) | 23,002,064 us | 22,526,675 us | 19,794,333 us | core 0 (the log's owner, its drain) behind the roll |
| core 0's wait on the sync gate, outside a roll | 0 us | 11,890 us | **1,090,797 us** (1 wait) | not part of any roll hold |
| frame-table wait, all cores | 984,061 us | 1,648,278 us | 1,123,094 us | not a roll's |
| writer-thread syncs (`wal_syncs`) | 250 | 500 | 107 | calls in the window |
| segments named by a sync (`wal_sync_named`, `wal_sync_name_us`) | n/a | 6 (6,015 us) | 22 (1,051,915 us) | the naming of adopted segments, off the latch |
| segments removed in the window / `wal_first_segment` at end | 0 / 0 | 14 / 14 | 0 / 0 | log retention |

Core 0's latch wait equals the hold sum to within 4 % in every arm (23.0 s against 23.1 s, 22.5 against 22.7, 19.8 against 20.1): **core 0 stood behind the latch for the roll's whole hold.** That a read statement on the rolling core or on core 0 waits for it is the measured overlap of section 4; the path by which a point read waits on an append latch is not separated by these runs.

The share of each wait in the *window*: A 77.4 % held, 71.3 % B1, 66.9 % B2 (section 2). The other waits in the table are each under 6 % of a window (the frame-table figure is summed over cores).

## 6. This engine's earlier numbers for the shape

Read as same-direction evidence only. DY-S0's file ran `relaxed` twice on `v3.4.17-178-g630ecc359` on 2026-11-27, BQ-S1's three times on `v2.7.0-909-g4cf30270`; this file has one run of A on `v3.5.3-280-ge6205c898` on 2026-12-02. A is the like-for-like row (no adoption in any of them).

| quantity | BQ-S1 (`v2.7.0-909-g4cf30270`, Azure VM, ext4) | DY-S0 (`v3.4.17-178-g630ecc359`, 2 runs) | A (`v3.5.3-280-ge6205c898`, 1 run) |
|---|---|---|---|
| hold p50 | 331 ms | 574.42 ms | 800.5 ms |
| hold p99 | 788 ms | 3,001.34 ms | 3,234.6 ms |
| hold max | 1.21 s | 3,001.34 ms | 3,234.6 ms |
| share of the window under a hold | 35-46 % | about 70 % (21.3-21.8 s of 30.6-30.7 s) | 77.4 % |
| step that is the hold | writer-sync gate, 95.6 % | writer-sync gate, 95.2 % | writer-sync gate, 93.2 % |
| body outcome | not the finding | `hit` in 60 of 60 | `hit` 14, **`waited` 7** of 21 |
| rows/s, bulk inserter | not carried here | 140,437 and 155,733 | 104,221 |
| log rate | 75-82 MiB/s | 61.3 and 62.7 MiB/s | 45.1 MiB/s |
| reader schedule p99, with bulk | 288-659 ms | 1,892,781 us and 1,477,422 us | 2,489,158.6 us |
| reader schedule p99, alone | 0.23-0.47 ms | 1,118 us and 1,129 us | 613.9 us (on B1's binary) |

**Reading.** The hold is hundreds of milliseconds to seconds at all three points and its step is the writer-sync gate at all three; A's median is 1.4x DY-S0's and 2.4x BQ's, with the caveats above (one run, other commits, other hosts), and the 26-33 % lower rows/s and the log rate 26-28 % under DY-S0's are in the same direction as the longer hold, not separate findings. **The ratio in section 4 depends on the isolated denominator**: it is 613.9 us here and 1,118-1,129 us in DY-S0 (where the isolated reader's p50 was 680 us against 251 us here, and DY-S0 attributed the difference to the host's idle cores sleeping); against DY-S0's 1,129 us the B2 row would be 1,860x rather than 3,420x. Either way it is far over 2x. **DY-S0's expectation is contradicted where it was explicit** (`workorder-dy-segment-roll-off-the-latch.md` §7 and DY-S0's file §8 point 4): it measured the residual under the latch as at most 74 us because the body was a `hit` in all 122 rolls, and named the body term as unexercised and "the premise's blind spot"; B2 exercises it, and it is 20.1 s of a 30 s window.

## 7. DY-R6's verdict, DY-Q7's count, and what the noise floor allows

| arm | hold p99 (bar: under 10 ms) | reader schedule p99 (bar: within 2x of 613.9 us = 1,227.8 us) | DY-R6 |
|---|---|---|---|
| A (base, for reference) | 3,234.6 ms, 323x over | 2,489,158.6 us, 4,055x | not the mechanism |
| **B1** | **2,491.8 ms, 249x over** (n = 31) | **1,661,650.7 us, 2,707x** | **missed, both halves** |
| **B2** | **2,779.1 ms, 278x over** (n = 24) | **2,099,395.8 us, 3,420x** | **missed, both halves** |

DY-R6: "Missed, DY reports the miss and does not land." This file reports the miss; **whether DY lands is the operator's and the order's**, and nothing here lands anything. **DY-Q7 (a)'s count**: rolls the bound latched, `wal_roll_bound` = **0 of 31 in B1's window and 0 of 24 in B2's** (0 of all 38 and 31 lines in the two logs); the bound of two unnamed segments was never reached, so **the bar was not missed because of it**, and the price DY-Q7 (a) names ("every roll that meets the bound holds the latch as today") was not paid in this cell. (B2 named 22 segments, 1,051,915 us in all, off the latch; at most two unnamed at a time was enough.)

**Noise floor.** None was established from inside the run: no cell was repeated and no control was run. The only floor available is the 10 % spread of the reader's service p99 across the four runs (section 4). Every finding of this file is two or more orders of magnitude outside it, **except the comparisons between arms of the hold's share of the window (77 %, 71 %, 67 %) and of rows/s (104,221, 143,811, 115,383), which are not established as differences** (the share of A against B2 is 10 points, the rows/s 38 % between the extreme arms, from one run each).

## 8. What the three arms say about the engine

1. **[measured] The stall is the same size in all three arms because the roll waits for something it cannot make faster, and the thing it waits for changed name.** Hold sums of 23.1 s, 22.7 s and 20.1 s of about 30 s; the waits are the writer-sync gate (A, B1) and the body (B2). Taking the sync, the header, the rename and the directory sync out of the latch removed those components (zero in B2) and added no hold of its own (seal 881 us in all of B2's 24 rolls), and the wait reappeared as the body wait, 20,127,452 us.
2. **[measured] The adopting roll is cheap when it finds the body ready: 5 to 65 us in 24 rolls across the two logs (13 in B1's, 11 in B2's, load phase included).** The mechanism of the roll works; what fails the bar is how often the body is not ready.
3. **[measured] In this cell the writer outruns the preparer.** Unheld it fills a segment in about 287 ms (about 223 MiB/s); a body not ready at the roll took 342-3,082 ms to appear (median 1,123 ms), and 20 of the last 22 rolls found it not ready. The log rate the cell sustains, 51.4 MiB/s (B2), is 64 MiB per 1.2 s, **the body's rate, not the appenders'**.
4. **[inference] So a mechanism that keeps the wait for the body under the append latch cannot meet a 10 ms bar in this cell.** B2 is that mechanism, and it holds the latch a median 680 ms. A deeper queue of bodies helps a burst but not a sustained rate: if the body takes about 1.1 s (the measured median) to build and the appenders consume one every 0.29 s, a queue of any depth empties within a few segments. The bar would be reachable only if (a) the roll never waits for a body under the latch (the appender waits for it *off* the latch, parked, so no reactor is blocked and core 0's drain is not behind a held latch), at the price that the bulk writer is throttled to the body's rate, or (b) the body is built faster than 64 MiB per 0.29 s. Neither was run here; (a) is `[design]`, unbuilt and unmeasured. **What would remove the dependence on a body altogether is outside what these runs measured** (recycling a retired segment's file rather than building a new body: B1 recycled 14 segments in its window and B2 and A none, and neither run says whether that is why B1's early rolls were adopted, which is not claimed).
5. **[inference, low confidence] What slows the body is on the device, not in the engine's latch.** The body is written and `fdatasync`ed on the writer thread's own stream of device work (DG measured a 35-50 ms fill and a 287-503 ms `fsync` for it in DY-S0's account). The first slow body came at +0.79 s, before the checkpoint's writeback, so the checkpoint is not the first cause; no `iostat`, no per-call time for the body's own `fdatasync` was taken, so the device-versus-thread split is not separable here.
6. **[measured, last sentence inference] The core on which the roll waits is a reactor that does nothing else for the hold's duration, and core 0 stands behind it** (core 0's drain latch wait 19.8-23.0 s). That is the path by which a stall in an append becomes a reader's 2 s p99: 12.4 % of B2's reader samples (1,486 of 12,006) were over 1 ms late and 98 % of those overlap a roll. The p99 therefore sits in the stalled population, whatever the hold's shape inside it: **the reader's half of the bar is a statement about how many statements meet a roll, and one roll in 1.2 s that blocks a core for 0.84 s on average meets more than 1 % of them.**
7. **Open decision with its first data point: DY-Q7.** The bound of two unnamed segments latched nothing in B1 or B2 (0 of 55 rolls); the open question of DY-S0's §4 (can one writer thread keep up with the syncs) is, in this cell, not the one that decides: B2 named 22 segments in 1.05 s of off-latch work. What decides is the preparer.

## 9. What was not measured

- **`group` and `strict`**: no cell was run. DY-R7's A/B (a `group` or `strict` commit's cost and its survival at a kill) is the close's, and the milestone did not reach it.
- **A repeat of any cell.** One run each; no spread, no noise floor from inside the run, no confidence interval for any difference between arms.
- **ASH.** Waits were not collected through it; the isolated arm has no roll to profile.
- **The cause of the slow body**: no `iostat`, no timing of the preparer's `fdatasync` alone, no run with the checkpoint pinned out of the window; the device, the writer thread's queue and the checkpoint are not separated (section 8, point 5).
- **Why a ready body (`hit`) was not adopted in 13 of B1's rolls**, and why three fills in B2 were 0.7-1.3 s with no hold in them.
- **B1's uncommitted diff** is not recorded in this file; **B2's binary is not proven built from its commit** (section 0).
- **PostgreSQL**: not measured for this shape (a floor, not a hole; rule 4).
- **The correctness suites, the simulators and `--verify`**: not executed for this file. `errors` and `refusals` are 0 in the four runs, which is not a verification of the log.
- **Overhead of the instruments** (the roll line's own cost): not measured.
- **Other placements, other cores counts, C2 and C3 of BQ-S1**: not run; the row-set sweep does not apply (section 1).
- **Time budget**: the runs fit the operator's 25-minute stage budget by running one cell each; this file's writing was not counted against it. The measure-lock wait is outside the budget and is stated in section 0.

## Addendum: two items the session that ran the cells can state

Added on `wf-dy` by the session that built the binaries and ran the four
cells, after this file was written from their output.

- **B2's binary and its commit** (section 0, "Tree"; the "not measured"
  list). `[measured]` Before `7602e3598` was committed from the working
  tree, `find src include sim tests scripts -newer
  /home/ukjin/bench-runs/wf-dy/bin-ab/kds_server_B_premise2 -type f` listed
  no file: no build input was modified after the measured copy was made, so
  the commit is the tree that binary was built from. The commit is later
  than the binary because the tree was committed only to keep it. A's tree
  was a clean checkout of `e6205c898`; this is the session's statement and
  no file records it.
- **Why B1's `hit` rolls were not adopted** (finding (b)). `[source-read]`
  In B1's form the device's `AdoptPrepared` takes the preparer's mutex with
  `std::try_to_lock` (`src/wal/file_log_device.cpp` at `79d1bf365`) and
  answers "not ready" while a build holds it, and the stream then runs the
  creating roll. That roll waits for the sync in flight first; by the time
  it reaches the creation the build has ended, and the creation records the
  body as `hit`. So a `hit` creating roll in B1 is a body that was still
  being built when the roll asked, not one that was ready and passed over.
  B2 replaced the try with a wait, which is why its rolls show the same
  time as `body_wait_us`.
