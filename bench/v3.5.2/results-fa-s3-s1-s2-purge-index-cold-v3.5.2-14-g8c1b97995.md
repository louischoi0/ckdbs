# FA-S3, FA-S1 and FA-S2 - the purge, the index step and the cold walks: an interleaved A/B on the census's cells

Measured 2026-11-30 on worktree `fa-what-still-stops-a-core`, for
`instructions/v3.2.0/workorder-fa-what-still-stops-a-core.md` §4. Arm **A**
is the base, `eec5268ae` (`v3.5.2-6-geec5268ae`); arm **B** is `8c1b97995`
(`v3.5.2-14-g8c1b97995`), which holds FA-S4, FA-S3 (`4cb5287d3`) and FA-S1
with FA-S2 (`8c1b97995`). Driver `tools/fa_s0_census.py`, tables by
`tools/fa_ab_report.py`; records under
`archive/fa-s3-s1-s2-ab-v3.5.2-14-g8c1b97995/` and its `more/`.

**What this file is**: FA-S0's cells for the three stages, run on both
binaries in turn. **What it is not**: the milestone's overhead measurement,
taken at the close, nor a price for the yields - a cell reads a reactor's
longest hold and one co-located probe, not a statement's cost.

## 1. The run

| | |
|---|---|
| Binaries | `build-release/kds_server` built at each commit and copied: A sha256 `ca58a1c20d17840de9c11a68b9c19272e0d9671899b85554f45d4e21a1dee0c6`, B sha256 `52b233c76280d4a3f6b44a587dabc4a061039b59d05f1f8799aebb3009d5499e` |
| Host, pinning, device, volume, settings | as FA-S0's (`results-fa-s0-census-v3.5.2-6-geec5268ae.md` §1): one shared host and one shared NVMe, reactors on CPU 1 or CPUs 0-3, the probe on CPUs 6-7, the 400,000-row volume, `relaxed` |
| Design | **interleaved**: a round is one pass of arm A over every cell, then one of arm B. **Two sets of 3 rounds**: 04:50:53 to 04:57:17 UTC over 9 cells, then 04:57:58 to 05:01:53 UTC over the 6 the stages' claims rest on (`more/`). The 1-minute load was 0.59 to 2.35 before a cell; no build or suite ran |
| Cells | `purge_cols` (FA-S3), `index_walk` (FA-S1), `cold_rev`, `cold_fwd`, `cold_wupd` (FA-S2; the last is new - a walked `UPDATE` of a cold `fa_big` matching nothing), `upd_list` (KG-088), and `upd_index`, `cold_upd`, `floor` |
| Time | 10 min 19 s recorded, and about 6 min in three probes of uncommitted trees that are not reported: 16 min against three stages' 20 min each |

**The device was in its slow mode for most of both sets**: a WAL segment
roll that met the writer thread's sync waited for it at the sync gate for 245
ms to 2,079 ms, in either arm (FA-S0 §3.2; KG-040, KG-095 and KG-100, which
are DY's and outside FA). Every `purge_cols` row below gives its roll beside
its hold for that reason. The cold cells carry a second artifact, the
page-cache dropper: a read that stalls 20 ms to 27 ms lands on the reactor
in about one round of three, in either arm.

**What was cut**: 3 rounds a set; one relation size; `cores = 4` for the
purge and the index walk only (the cold cells are one-core cells).

## 2. Every round, the first set

`held, longest` is the longest reactor hold that grew over the cell and the
core it was read on (`<=`: none grew, with the bound); `longest roll` the
longest hold of the stream latch by a segment roll. The probe is one session
at 200 statements a second on the same core, its latency from the due
instant.

**`purge_cols-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 224.39 ms on core 0 | 1 holds | 0 statements | 0 syncs | 1 syncs | 0 carves | - | 39.23 ms | - | 13654 µs | 222.10 ms | 222.10 ms |
| 1 | B | 246.25 ms on core 0 | 2 holds | 0 statements | 0 syncs | 13 syncs | 0 carves | - | 245.40 ms | - | 54587 µs | 242.38 ms | 244.55 ms |
| 2 | A | 1470.52 ms on core 0 | 1 holds | 0 statements | 0 syncs | 1 syncs | 0 carves | - | 668.27 ms | - | 640775 µs | 1456.93 ms | 1471.56 ms |
| 2 | B | 719.14 ms on core 0 | 2 holds | 0 statements | 0 syncs | 10 syncs | 0 carves | - | 718.02 ms | - | 279576 µs | 717.86 ms | 727.33 ms |
| 3 | A | 766.17 ms on core 0 | 1 holds | 0 statements | 0 syncs | 1 syncs | 0 carves | - | 352.71 ms | - | 285021 µs | 757.53 ms | 762.11 ms |
| 3 | B | 708.46 ms on core 0 | 2 holds | 0 statements | 0 syncs | 11 syncs | 0 carves | - | 707.25 ms | - | 285536 µs | 705.84 ms | 710.09 ms |

Statements, B over A, by round: .

**`purge_cols-c4`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 1582.04 ms on core 3 | 3 holds | 0 statements | 0 syncs | 11 syncs | 0 carves | - | 752.69 ms | - | 697288 µs | 1568.09 ms | 1582.37 ms |
| 1 | B | 871.85 ms on core 3 | 4 holds | 0 statements | 0 syncs | 10 syncs | 0 carves | - | 871.49 ms | - | 200 µs | 0.90 ms | 2.39 ms |
| 2 | A | 1430.23 ms on core 3 | 3 holds | 0 statements | 0 syncs | 11 syncs | 0 carves | - | 618.82 ms | - | 620088 µs | 1416.06 ms | 1430.77 ms |
| 2 | B | 2078.76 ms on core 3 | 4 holds | 0 statements | 0 syncs | 10 syncs | 0 carves | - | 2078.39 ms | - | 211 µs | 0.54 ms | 1.02 ms |
| 3 | A | 1528.90 ms on core 3 | 3 holds | 0 statements | 0 syncs | 11 syncs | 0 carves | - | 668.21 ms | - | 663709 µs | 1509.92 ms | 1524.50 ms |
| 3 | B | 652.59 ms on core 3 | 4 holds | 0 statements | 0 syncs | 10 syncs | 0 carves | - | 652.23 ms | - | 233 µs | 0.56 ms | 1.61 ms |

Statements, B over A, by round: .

**`index_walk-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 20.39 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 206 µs | 17.50 ms | 17.50 ms |
| 1 | B | 3.46 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 197 µs | 0.36 ms | 0.36 ms |
| 2 | A | 19.19 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 284 µs | 18.62 ms | 18.62 ms |
| 2 | B | 3.35 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 222 µs | 2.52 ms | 2.52 ms |
| 3 | A | 19.74 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 327 µs | 19.16 ms | 19.16 ms |
| 3 | B | 3.40 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 310 µs | 0.92 ms | 0.92 ms |

Statements, B over A, by round: .

**`index_walk-c4`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 22.64 ms on core 3 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 265 µs | 22.80 ms | 22.80 ms |
| 1 | B | 1.45 ms on core 2 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 327 µs | 2.83 ms | 2.83 ms |
| 2 | A | 22.64 ms on core 3 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 347 µs | 18.01 ms | 18.01 ms |
| 2 | B | 3.31 ms on core 3 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 209 µs | 2.16 ms | 2.16 ms |
| 3 | A | 23.20 ms on core 3 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 360 µs | 19.62 ms | 19.62 ms |
| 3 | B | 3.42 ms on core 3 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 274 µs | 2.07 ms | 2.07 ms |

Statements, B over A, by round: .

**`cold_rev-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 31.81 ms on core 0 | 3 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 168755 µs | 373.58 ms | 377.22 ms |
| 1 | B | 1.31 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 68 µs | 1.33 ms | 1.81 ms |
| 2 | A | 13.03 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 97890 µs | 257.90 ms | 259.05 ms |
| 2 | B | 22.53 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 68 µs | 9.73 ms | 19.48 ms |
| 3 | A | 4.55 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 90941 µs | 248.20 ms | 249.35 ms |
| 3 | B | 1.24 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 203 µs | 0.33 ms | 0.42 ms |

Statements, B over A, by round: .

**`cold_fwd-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | <= 1.20 ms | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 286 µs | 0.55 ms | 0.55 ms |
| 1 | B | <= 3.00 ms | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 330 µs | 0.70 ms | 0.70 ms |
| 2 | A | <= 3.55 ms | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 329 µs | 0.53 ms | 0.53 ms |
| 2 | B | <= 0.69 ms | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 189 µs | 0.69 ms | 0.69 ms |
| 3 | A | <= 1.41 ms | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 217 µs | 0.57 ms | 0.57 ms |
| 3 | B | 25.31 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 267 µs | 21.06 ms | 21.06 ms |

Statements, B over A, by round: .

**`cold_wupd-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 2.46 ms on core 0 | 0 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 261 µs | 1.44 ms | 1.44 ms |
| 1 | B | 22.66 ms on core 0 | 1 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 291 µs | 22.86 ms | 22.86 ms |
| 2 | A | 5.58 ms on core 0 | 0 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 304 µs | 6.53 ms | 6.53 ms |
| 2 | B | <= 3.41 ms | 0 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 222 µs | 1.50 ms | 1.50 ms |
| 3 | A | 24.16 ms on core 0 | 1 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 248 µs | 22.63 ms | 22.63 ms |
| 3 | B | 25.28 ms on core 0 | 1 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 325 µs | 23.47 ms | 23.47 ms |

Statements, B over A, by round: .

**`upd_list-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 7.71 ms on core 0 | 0 holds | 0 statements | 0 syncs | 7 syncs | 0 carves | - | - | - | 328 µs | 12.93 ms | 12.93 ms |
| 1 | B | 8.68 ms on core 0 | 0 holds | 0 statements | 0 syncs | 7 syncs | 0 carves | - | - | - | 307 µs | 12.76 ms | 12.76 ms |
| 2 | A | 8.88 ms on core 0 | 0 holds | 0 statements | 0 syncs | 6 syncs | 0 carves | - | - | - | 362 µs | 13.67 ms | 13.67 ms |
| 2 | B | 8.45 ms on core 0 | 0 holds | 0 statements | 0 syncs | 7 syncs | 0 carves | - | - | - | 319 µs | 12.82 ms | 12.82 ms |
| 3 | A | 8.84 ms on core 0 | 0 holds | 0 statements | 0 syncs | 7 syncs | 0 carves | - | - | - | 323 µs | 12.51 ms | 12.51 ms |
| 3 | B | 351.26 ms on core 0 | 2 holds | 0 statements | 0 syncs | 6 syncs | 0 carves | - | - | - | 31639 µs | 382.03 ms | 382.81 ms |

Statements, B over A, by round: .

**`upd_list-c4`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 5.52 ms on core 3 | 0 holds | 0 statements | 0 syncs | 6 syncs | 0 carves | - | - | - | 260 µs | 4.22 ms | 4.22 ms |
| 1 | B | 6.78 ms on core 3 | 0 holds | 0 statements | 0 syncs | 10 syncs | 0 carves | - | - | - | 234 µs | 4.92 ms | 4.92 ms |
| 2 | A | 4.77 ms on core 3 | 0 holds | 0 statements | 0 syncs | 4 syncs | 0 carves | - | - | - | 314 µs | 4.87 ms | 4.87 ms |
| 2 | B | 4.72 ms on core 3 | 0 holds | 0 statements | 0 syncs | 13 syncs | 0 carves | - | - | - | 255 µs | 6.18 ms | 6.18 ms |
| 3 | A | 6.66 ms on core 3 | 0 holds | 0 statements | 0 syncs | 12 syncs | 0 carves | - | - | - | 317 µs | 4.73 ms | 4.73 ms |
| 3 | B | 5.17 ms on core 3 | 0 holds | 0 statements | 0 syncs | 6 syncs | 0 carves | - | - | - | 250 µs | 4.34 ms | 4.34 ms |

Statements, B over A, by round: .

## 3. Every round, the second set

**`purge_cols-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 193.46 ms on core 0 | 1 holds | 0 statements | 0 syncs | 1 syncs | 0 carves | - | 14.96 ms | - | 464 µs | 192.93 ms | 192.93 ms |
| 1 | B | 1706.87 ms on core 0 | 2 holds | 0 statements | 0 syncs | 13 syncs | 0 carves | - | 1706.08 ms | - | 766766 µs | 2023.80 ms | 2044.25 ms |
| 2 | A | 1563.32 ms on core 0 | 1 holds | 0 statements | 0 syncs | 1 syncs | 0 carves | - | 1004.48 ms | - | 684232 µs | 1545.34 ms | 1559.90 ms |
| 2 | B | 1004.55 ms on core 0 | 2 holds | 0 statements | 0 syncs | 11 syncs | 0 carves | - | 1003.46 ms | - | 609584 µs | 1340.76 ms | 1354.49 ms |
| 3 | A | 194.78 ms on core 0 | 1 holds | 0 statements | 0 syncs | 1 syncs | 0 carves | - | 13.41 ms | - | 1369 µs | 195.12 ms | 195.12 ms |
| 3 | B | 7.65 ms on core 0 | 0 holds | 0 statements | 0 syncs | 18 syncs | 0 carves | - | 7.36 ms | - | 368 µs | 5.77 ms | 5.77 ms |

Statements, B over A, by round: .

**`purge_cols-c4`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 1742.61 ms on core 3 | 3 holds | 0 statements | 0 syncs | 11 syncs | 0 carves | - | 764.61 ms | - | 777244 µs | 1727.29 ms | 1741.77 ms |
| 1 | B | 1682.59 ms on core 3 | 4 holds | 0 statements | 0 syncs | 11 syncs | 0 carves | - | 1681.60 ms | - | 852977 µs | 2140.14 ms | 2160.76 ms |
| 2 | A | 4175.31 ms on core 3 | 3 holds | 0 statements | 0 syncs | 13 syncs | 0 carves | - | 1986.23 ms | - | 2000098 µs | 4134.87 ms | 4173.96 ms |
| 2 | B | 617.10 ms on core 3 | 4 holds | 0 statements | 0 syncs | 10 syncs | 0 carves | - | 616.72 ms | - | 203 µs | 0.69 ms | 0.89 ms |
| 3 | A | 228.26 ms on core 3 | 1 holds | 0 statements | 0 syncs | 23 syncs | 0 carves | - | 1.45 ms | - | 16715 µs | 224.98 ms | 224.98 ms |
| 3 | B | 2.35 ms on core 3 | 0 holds | 0 statements | 0 syncs | 21 syncs | 0 carves | - | 1.50 ms | - | 224 µs | 0.96 ms | 0.96 ms |

Statements, B over A, by round: .

**`index_walk-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 19.49 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 350 µs | 17.86 ms | 17.86 ms |
| 1 | B | 3.26 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 296 µs | 1.97 ms | 1.97 ms |
| 2 | A | 18.99 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 320 µs | 14.46 ms | 14.46 ms |
| 2 | B | 3.67 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 322 µs | 3.25 ms | 3.25 ms |
| 3 | A | 19.22 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 248 µs | 17.73 ms | 17.73 ms |
| 3 | B | 4.36 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 212 µs | 1.85 ms | 1.85 ms |

Statements, B over A, by round: .

**`index_walk-c4`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 28.02 ms on core 3 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 214 µs | 26.28 ms | 26.28 ms |
| 1 | B | 3.42 ms on core 3 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 221 µs | 0.44 ms | 0.44 ms |
| 2 | A | 23.60 ms on core 3 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 82 µs | 20.25 ms | 20.25 ms |
| 2 | B | 3.44 ms on core 3 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 274 µs | 1.20 ms | 1.20 ms |
| 3 | A | 22.92 ms on core 3 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 298 µs | 20.84 ms | 20.84 ms |
| 3 | B | 3.54 ms on core 3 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 336 µs | 0.61 ms | 0.61 ms |

Statements, B over A, by round: .

**`cold_rev-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 70.57 ms on core 0 | 59 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 656887 µs | 1426.42 ms | 1443.18 ms |
| 1 | B | <= 1.23 ms | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 74 µs | 0.45 ms | 0.55 ms |
| 2 | A | 74.53 ms on core 0 | 7 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 174490 µs | 612.52 ms | 617.04 ms |
| 2 | B | 16.62 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 218 µs | 2.41 ms | 12.07 ms |
| 3 | A | 35.21 ms on core 0 | 2 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 148578 µs | 324.81 ms | 326.09 ms |
| 3 | B | 22.18 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 197 µs | 11.15 ms | 20.26 ms |

Statements, B over A, by round: .

**`cold_fwd-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 24.06 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 269 µs | 21.18 ms | 21.18 ms |
| 1 | B | 21.36 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 275 µs | 18.25 ms | 18.25 ms |
| 2 | A | 2.81 ms on core 0 | 0 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 278 µs | 2.82 ms | 2.82 ms |
| 2 | B | 27.38 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 268 µs | 24.18 ms | 24.18 ms |
| 3 | A | 26.93 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 217 µs | 24.61 ms | 24.61 ms |
| 3 | B | 22.14 ms on core 0 | 1 holds | 0 statements | 0 syncs | 0 syncs | 0 carves | - | - | - | 268 µs | 19.45 ms | 19.45 ms |

Statements, B over A, by round: .

**`cold_wupd-c1`**

| round | arm | held, longest | holds over 10 ms | statements | inline syncs | writer syncs | carves | longest carve | longest roll | mean commit wait | probe p50 | probe p99 | probe max |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | A | 4.88 ms on core 0 | 0 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 372 µs | 4.12 ms | 4.12 ms |
| 1 | B | 7.80 ms on core 0 | 0 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 243 µs | 6.29 ms | 6.29 ms |
| 2 | A | 6.76 ms on core 0 | 0 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 351 µs | 7.27 ms | 7.27 ms |
| 2 | B | 26.27 ms on core 0 | 1 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 323 µs | 22.25 ms | 22.25 ms |
| 3 | A | 25.11 ms on core 0 | 1 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 333 µs | 23.48 ms | 23.48 ms |
| 3 | B | 9.57 ms on core 0 | 0 holds | 0 statements | 0 syncs | 2 syncs | 0 carves | - | - | - | 321 µs | 9.04 ms | 9.04 ms |

Statements, B over A, by round: .

## 4. What the stages changed, read from the rounds

**`PURGE DROPPED COLUMNS` (FA-S3, KG-161).** In arm A the statement is one
hold: 193 ms to 1,563 ms at one core, of which its longest roll is 13 ms to
1,004 ms - **178 ms to 802 ms less that roll**, in six rounds of six. In arm
B **the longest hold is the longest roll in every round**, at either core
count, to within 1.2 ms (246.25 ms against 245.40 ms; 7.65 ms against 7.36
ms). In the two cells where B's rolls were short - the second set's round 3 -
no hold passed 10 ms: 7.65 ms at one core and 2.35 ms at four, where A held
194.78 ms and 228.26 ms.

- **What is left is the roll, and a sliced purge meets it more often.** In
  five rounds of six B's cell counts 2 holds over 10 ms at one core where A
  counts 1, and 4 at four cores where A counts 3 (none, and 1, in the
  sixth): its two segment rolls, each waiting at the sync gate
  (2 gate waits a cell, 483 ms to 1,308 ms in sum in the first set). A's walk
  flushes nothing until it ends, so its rolls met no sync in the round the
  device was fast (39 ms the longer). That wait is DY's subject and nothing
  here is built for it.
- **Beside it at four cores** the probe's p99 is 0.54 ms to 0.96 ms in five
  B rounds of six (2,140 ms in one) against 225 ms to 4,135 ms in A. **At one core** the roll stops the only core in both arms
  and the probe says so: p99 5.8 ms to 2,024 ms in B, 193 ms to 1,545 ms
  in A.

**The outermost index step (FA-S1, KG-087's index walk).** 50,000 rows
resolved through an index: arm A holds its reactor 19.0 ms to 20.4 ms at one
core and 22.6 ms to 28.0 ms at four, one hold over 10 ms a cell; arm B 3.3 ms
to 4.4 ms and 1.5 ms to 3.5 ms, none over 10 ms - **six rounds of six at
either core count**. The probe's p99 falls from 14.5 ms to 19.2 ms (one
core) and 18.0 ms to 26.3 ms (four) to 0.36 ms to 3.25 ms and 0.44 ms to 2.83
ms. **Estimate**: what B still holds is the step's collection of its range's
entries (basis: it is the one part of the step still read whole; no counter
here reads it apart; confidence: medium).

**The reverse walk of a cold relation (FA-S2, KG-340).** The probe beside
it waited a median 91 ms to 657 ms in arm A and **68 µs to 218 µs in arm B**,
six rounds of six; its longest wait is 249 ms to 1,443 ms in A and 0.42 ms
to 20.3 ms in B. A's reactor is held 4.6 ms to 74.5 ms with up to 59 holds
over 10 ms a cell; B's 1.2 ms to 22.5 ms, with one hold over 10 ms in three
rounds of six - the stalled read of the cold cells, which the descent after
a park makes where it stands.

**Not shown by any cell: the slice's time bound.** `cold_wupd`, the walked
write over a cold relation, holds its reactor 2.5 ms to 25.1 ms in A and up
to 26.3 ms in B, and `cold_fwd` up to 26.9 ms and 27.4 ms: the 20 ms to 27 ms
holds are single stalled reads and a slice's bound does not reach one read.
**They are counted more often in B**: 7 of the 12 `cold_fwd` and `cold_wupd`
cells against 4 of A's 12. Whether that is the change's or the device's is
not established by six rounds. What the rule does is pinned by
its unit cell alone (`WriteYieldTest.ASliceEndsAtItsTimeBeforeItsCount`).
**Estimate**: on this device a slice of 64 leaves the page cache answers is
well under the 2 ms (basis: the unrecorded probes' cold forward walk, some
11,450 pages in 39 ms to 66 ms; confidence: medium), so no slice here was old
enough to be cut.

**KG-088, the wait beside a sliced write.** `upd_list`: holds of 7.7 ms to
8.9 ms at one core and a probe that waited at most 12.5 ms to 13.7 ms, in
both arms in five passes of six (one B pass held 351 ms with no roll in it,
not located). FA-S0 read 19.3 ms to 25.6 ms for the same cell. The wait is
longer than a hold in every pass and not located beyond that: nothing here
separates a slice's poll from the hold outside a poll that follows it.

**Not changed, and read here for the record**: `upd_index` (a write found
through an index) is its rolls in every cell but arm A's first round, which
held 52.1 ms and 52.7 ms against rolls of 18.3 ms and 1.8 ms - the
collection, which FA built nothing for;
`cold_upd` (writes by one key over a cold relation) holds 8 ms to 131 ms in
either arm, not attributed.

## 5. Beside FA-S0's figures for the same cells

| cell | FA-S0, the base | here, arm A | here, arm B |
|---|---|---|---|
| `purge_cols`, 1 core, longest hold | 186.4 ms - 1,509.4 ms | 193.5 ms - 1,563.3 ms | 7.7 ms - 1,706.9 ms, the roll's in every round |
| `purge_cols`, 1 core, the hold less its longest roll | 171 ms - 261 ms | 178 ms - 802 ms | 0.3 ms - 1.2 ms |
| `index_walk`, 1 core, longest hold | 24.2 ms - 24.9 ms | 19.0 ms - 20.4 ms | 3.3 ms - 4.4 ms |
| `index_walk`, 4 cores, longest hold | 28.6 ms - 29.0 ms | 22.6 ms - 28.0 ms | 1.5 ms - 3.5 ms |
| `cold_rev`, the probe's median | 114.8 ms | 91 ms - 657 ms | 68 µs - 218 µs |
| `cold_rev`, longest hold | 26.8 ms - 30.4 ms | 4.6 ms - 74.5 ms | 1.2 ms - 22.5 ms |
| `cold_fwd`, longest hold | 2.5 ms | <= 1.2 ms - 26.9 ms | <= 0.7 ms - 27.4 ms |

`purge_cols`' "less its longest roll" is a subtraction of two maxima, not a
measured hold; it is given because the roll is not FA's and no counter here
reads a hold with the roll taken out.

## 6. What it says about the engine

**Three passes that held a core for their whole length now hold it for a
slice, and each of them is then bounded by something that was always there
and was hidden inside the long hold.** The purge is bounded by the log's
segment roll, the index step by its collection, the reverse walk by one
read. The roll is the large one - 245 ms to 2,079 ms here against a purge
that is otherwise a millisecond a slice - and a statement that yields meets
it more often than one that does not, because yielding is what lets the
writer's sync run beside it. **A slice's time bound is the one thing built
here that this host could not show**: where a read is fast the count ends
the slice first, and where a read stalls it is one read, which no slice
divides. It stands on its unit cell until a device with slow reads, not
stalled ones, is measured.
