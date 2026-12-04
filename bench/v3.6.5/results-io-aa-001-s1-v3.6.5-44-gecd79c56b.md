# IO-AA-001-S1 - one ring against four threads, 8 KiB random reads: H2 stands

`[measured]` **H2 stands at depths 8, 16 and 32, the depths it names; the
ring also leads at depths 1 and 4, which H2 does not test.**
At queue depth 8, 16 and 32, one `io_uring` completes 8 KiB random reads at
1.7x, 2.6x and 3.7x to 3.9x the rate of four threads. The ring's lowest run is
above the threads' highest run in every cell, so the gap is outside the spread.
The four threads stop at about 31,000 reads/s from depth 8 on, in both modes,
because only four reads are on the device at once. The ring keeps rising to
117,026 reads/s (direct) and 119,306 reads/s (buffered) at depth 32.

- Work order: `instructions/v3.6.0/workorder-io-aa-001-completion-queue.md`, §3 H2 and §6 S1.
- Spike: `bench/io_aa_001_s1_spike.cpp`.

## Stamp

| row | value |
|---|---|
| Method | **`DEV-GATED`** (the order's Q8, CLA's proposal, adopted under auto gate). The gate was read once, after the file's fill and a 90 s rest: 81,843 syncs / 6 s against a bar of 73,332 (`gate.txt`). No cell writes. Gating once for the grid departs from `bench/README.md`'s `DEV-GATED`, which gates every cell; Q8's mark records the departure, and these figures compare only with figures gated the same way. |
| Measured tree | `v3.6.5-44-gecd79c56b`, with the spike's source as committed in S1 (sha256 in `archive/io-aa-001-s1/source-sha256.txt`). No engine binary runs in this file, so `bench/README.md` rule 1 (release build) and rule 5 (port) bind nothing. |
| Binary | `s1_spike`, `g++ -std=c++20 -O2 -pthread`, run from `~/bench-runs/io-aa-001/s1/` (sha256 `4f8630b8...`, `binary-sha256.txt`) |
| Kernel | `7.3.6-300.fc45.x86_64`, 32,199,704 kB of RAM |
| Device | `nvme0n1`, a Sandisk Optimus 5100 500GB, scheduler `none` (read from sysfs after the run; not in the archive). The file system is XFS on `/dev/mapper/fedora-root` mounted at `/` (`df.txt`), the data file's device. |
| File | `~/bench-runs/io-aa-001/s1/data.dat`, 40 GiB (larger than RAM) of non-zero pseudo-random bytes, written `O_DIRECT` in 260 s |
| Grid | 3 reps x depth {1, 4, 8, 16, 32} x {buffered, direct} x {threads, ring}: 60 cells of 4 s each. The backend order is reversed on odd reps. The seed is `1000 + depth`, so all 12 cells of one depth (both backends, both modes, all three reps) read the same offset stream: the reps repeat the offsets, and their spread is the device's and the host's, not the offsets'. The run is pinned to CPUs 0-7. |
| Run | under `mlock measure`. The lock was requested and acquired at 2026-12-03 23:58:34 UTC, with no wait. The cells ran from 00:04:30 to 00:08:34 UTC on 2026-12-04. Run plus fill took 10 min. |
| Host load | `/proc/loadavg` and a scan for compilers and suites before every cell (`host-load.txt`). The 1-minute load was at most 2.07 (cell 56), the 5-minute load at most 1.66, and no build or suite ran. |
| Waits (last run) | none: no engine ran, so no `sys.ash` exists to read |
| Raw | `bench/v3.6.5/archive/io-aa-001-s1/`: `cells.jsonl` (60 lines), `aggregate.md`, `run.sh`, `agg.py` |

## 1. What each backend is `[source-read]` (`bench/io_aa_001_s1_spike.cpp`)

In both backends, one "core" thread keeps `depth` reads outstanding. A read's
latency runs from its submission to the moment the core sees its completion.

- **threads**: the page reader's shape (`kPageReadThreads = 4`). The core pushes requests onto a queue guarded by a mutex. Four threads `pread()` them and push the completions back. The core is woken by an `eventfd` write, the kick.
- **ring**: B-ring's shape under Q7 (a). One ring is used, with no SQPOLL and no registered buffers or files.
  - New requests leave in one `io_uring_enter(to_submit)`, phase 5.
  - When the completion queue is empty, the core `poll()`s the ring's descriptor, phase 1's readiness wait.
  - The core then drains the completion queue.
- **buffered**: the core calls `POSIX_FADV_DONTNEED` on the whole file before each cell, and sets `POSIX_FADV_RANDOM`.
- **direct**: the file is opened `O_DIRECT`.

## 2. Rate and latency `[measured]`

The rate range covers the three reps. Percentiles are the median, across the
three reps, of each rep's percentile; "max" and "CPU a read" are medians
the same way. "Device reads / read" comes from `/proc/diskstats` over the
cell, pooled over the three reps (the device's reads summed over the reads
summed).

| mode | qd | backend | rate min-max | rate median | p0 | p25 | p50 | p90 | p99 | p99.9 | max | CPU a read | device reads / read |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| buffered | 1 | threads | 5,665-5,732 reads/s | 5,692 reads/s | 4.9 µs | 127.0 µs | 156.0 µs | 271.1 µs | 345.1 µs | 1,090.0 µs | 1,887.9 µs | 13.38 µs | 0.998 reads |
| buffered | 1 | ring | 7,846-8,229 reads/s | 8,046 reads/s | 0.7 µs | 105.8 µs | 108.0 µs | 155.5 µs | 258.6 µs | 1,054.8 µs | 1,905.8 µs | 3.89 µs | 0.998 reads |
| buffered | 4 | threads | 26,222-27,026 reads/s | 26,512 reads/s | 1.8 µs | 111.2 µs | 127.5 µs | 218.8 µs | 351.5 µs | 1,354.1 µs | 4,474.9 µs | 8.02 µs | 0.990 reads |
| buffered | 4 | ring | 30,415-30,805 reads/s | 30,443 reads/s | 0.6 µs | 103.5 µs | 113.5 µs | 177.6 µs | 293.9 µs | 1,275.6 µs | 1,874.4 µs | 3.26 µs | 0.989 reads |
| buffered | 8 | threads | 30,065-30,983 reads/s | 30,633 reads/s | 3.5 µs | 217.0 µs | 242.7 µs | 315.6 µs | 852.1 µs | 1,789.3 µs | 10,927.8 µs | 5.13 µs | 0.988 reads |
| buffered | 8 | ring | 53,605-54,568 reads/s | 53,749 reads/s | 0.6 µs | 109.2 µs | 128.1 µs | 206.0 µs | 680.2 µs | 1,639.1 µs | 3,317.6 µs | 2.91 µs | 0.979 reads |
| buffered | 16 | threads | 30,632-30,947 reads/s | 30,668 reads/s | 165.2 µs | 460.0 µs | 496.2 µs | 584.0 µs | 1,477.9 µs | 2,097.7 µs | 5,901.6 µs | 5.01 µs | 0.988 reads |
| buffered | 16 | ring | 77,856-83,750 reads/s | 80,434 reads/s | 0.5 µs | 138.7 µs | 173.6 µs | 282.1 µs | 1,054.9 µs | 1,741.6 µs | 3,427.4 µs | 2.79 µs | 0.970 reads |
| buffered | 32 | threads | 30,642-31,977 reads/s | 30,993 reads/s | 341.9 µs | 949.8 µs | 994.6 µs | 1,096.9 µs | 2,320.4 µs | 2,718.2 µs | 13,486.5 µs | 4.98 µs | 0.988 reads |
| buffered | 32 | ring | 110,223-140,702 reads/s | 119,306 reads/s | 0.6 µs | 165.3 µs | 216.5 µs | 400.1 µs | 1,470.3 µs | 1,890.1 µs | 2,929.6 µs | 2.66 µs | 0.954 reads |
| direct | 1 | threads | 6,007-6,367 reads/s | 6,161 reads/s | 47.1 µs | 119.2 µs | 132.9 µs | 249.1 µs | 334.6 µs | 1,842.1 µs | 4,902.2 µs | 10.23 µs | 1.023 reads |
| direct | 1 | ring | 8,144-8,301 reads/s | 8,149 reads/s | 43.3 µs | 104.2 µs | 106.3 µs | 153.7 µs | 250.0 µs | 1,055.9 µs | 1,724.4 µs | 1.62 µs | 1.000 reads |
| direct | 4 | threads | 27,631-28,037 reads/s | 28,015 reads/s | 41.8 µs | 107.9 µs | 120.1 µs | 202.0 µs | 326.4 µs | 1,334.2 µs | 3,162.9 µs | 4.92 µs | 1.000 reads |
| direct | 4 | ring | 30,790-31,180 reads/s | 30,838 reads/s | 38.8 µs | 101.1 µs | 110.9 µs | 175.8 µs | 270.3 µs | 1,204.4 µs | 1,832.2 µs | 1.24 µs | 1.000 reads |
| direct | 8 | threads | 30,489-31,198 reads/s | 31,035 reads/s | 64.1 µs | 214.5 µs | 240.1 µs | 309.9 µs | 831.6 µs | 1,793.8 µs | 5,399.3 µs | 2.76 µs | 1.000 reads |
| direct | 8 | ring | 53,768-54,554 reads/s | 54,046 reads/s | 36.5 µs | 106.8 µs | 125.9 µs | 203.8 µs | 669.5 µs | 1,576.3 µs | 1,890.4 µs | 1.09 µs | 1.000 reads |
| direct | 16 | threads | 30,750-31,210 reads/s | 31,126 reads/s | 182.9 µs | 454.2 µs | 487.9 µs | 569.9 µs | 1,487.1 µs | 2,068.9 µs | 26,104.7 µs | 2.71 µs | 1.000 reads |
| direct | 16 | ring | 76,258-84,750 reads/s | 81,455 reads/s | 39.7 µs | 132.3 µs | 163.0 µs | 271.7 µs | 1,082.4 µs | 1,751.5 µs | 6,582.0 µs | 0.99 µs | 1.000 reads |
| direct | 32 | threads | 31,161-32,417 reads/s | 31,296 reads/s | 617.8 µs | 935.2 µs | 978.2 µs | 1,083.5 µs | 2,266.7 µs | 2,653.1 µs | 23,215.4 µs | 2.71 µs | 1.000 reads |
| direct | 32 | ring | 113,803-125,783 reads/s | 117,026 reads/s | 41.6 µs | 173.9 µs | 218.5 µs | 401.9 µs | 1,510.0 µs | 1,899.9 µs | 5,708.7 µs | 0.93 µs | 1.000 reads |

H2's test compares the ring's lowest run with the threads' highest run.

| mode | qd | threads rate max | ring rate min | ring / threads (medians) | outside the spread |
|---|---|---|---|---|---|
| buffered | 1 | 5,732 reads/s | 7,846 reads/s | 1.41x | ring above |
| buffered | 4 | 27,026 reads/s | 30,415 reads/s | 1.15x | ring above |
| buffered | 8 | 30,983 reads/s | 53,605 reads/s | 1.75x | ring above |
| buffered | 16 | 30,947 reads/s | 77,856 reads/s | 2.62x | ring above |
| buffered | 32 | 31,977 reads/s | 110,223 reads/s | 3.85x | ring above |
| direct | 1 | 6,367 reads/s | 8,144 reads/s | 1.32x | ring above |
| direct | 4 | 28,037 reads/s | 30,790 reads/s | 1.10x | ring above |
| direct | 8 | 31,198 reads/s | 53,768 reads/s | 1.74x | ring above |
| direct | 16 | 31,210 reads/s | 76,258 reads/s | 2.62x | ring above |
| direct | 32 | 32,417 reads/s | 113,803 reads/s | 3.74x | ring above |

0 short reads in 60 cells.

## 3. What this reads as

**Above depth 4, the gap is concurrency, not the cost of a call.**

- With four threads, at most four reads are on the device at once. Past depth 4, the threads' rate stays at 30,000 to 32,000 reads/s. Only the queueing in front of the threads grows: the median latency is 240 µs at depth 8, 490 µs at depth 16 and 980 µs at depth 32. That is about the device's 120 µs times depth / 4.
- The ring hands every request to the device, so the device's own parallelism sets the rate. On this drive, the median latency rises from 106 µs at depth 1 to 218 µs at depth 32 while the rate rises 14x.

**At depth 1 and 4, the ring also wins, by 10 % to 41 %.** That margin is the cost of the thread hop: a queue push, a condition-variable wake, a `pread`, then an `eventfd` kick and the core's wake. The ring's median at depth 1 is 106 µs to 108 µs against 133 µs to 156 µs for the threads.

**CPU per read: the threads cost 1.8 to 6.3 times the ring's CPU** for every thread in the process (buffered 1.8x to 3.4x, direct 2.5x to 6.3x, medians of the reps). Direct reads cost 0.93 µs to 1.62 µs a read through the ring and 2.71 µs to 10.23 µs through the threads. `getrusage(RUSAGE_SELF)` does not count interrupt time spent on the completions, which lands on whatever task the interrupt preempts, for either backend. This is H3's premise only. H3 itself is a server's per-miss CPU on DE's rig, which is S4's to measure.

**Buffered reads through the ring keep the direct rate, at more CPU.** In the buffered cells, the ring's CPU per read is 2.66 µs to 3.89 µs, against 0.93 µs to 1.62 µs for direct. Its rate is within 2 % of the direct rate at every depth (0.987x to 1.019x). Whether 7.3's async buffered read served them without an io-wq worker is unverified: the CPU difference fits a page-cache fill and copy as well as a worker's hop. `ps -L` or the `io_uring` tracepoints during a cell would read it.

**What the buffered cells are.** Device reads per read are 0.954 to 0.998. The remainder are page-cache hits on offsets repeated inside a cell: 480,000 uniform draws over 5.2 million pages. The ring's deeper cells draw more offsets, so they hit more often: 4.6 % at depth 32. A hit fraction h, read at almost no latency, raises a fixed-depth rate by 1 / (1 - h): about 5 % of the ring's 3.85x at depth 32, less the threads' own 1.2 %. Direct cells read 1.000 device reads per read, except threads depth 1 at 1.023: its rep 2 cell read 1.070 device reads per read at 12.7 KiB a device read, which reads as other traffic on `nvme0n1` (unverified).

## 4. Limits

- **Four threads is the page reader's count, not a tuned one.** A thread pool sized to the depth (for example, 32 threads) was not run. Such a pool could close the rate gap and still cost the CPU per read and the hop. `kPageReadThreads` stays `[provisional]` (R7). The rate above does not price another thread count.
- **One core, one ring, one file.** Several cores, each with its own ring on the same device (Q7 (a)), were not run.
- **No engine ran.** These are the transport's costs alone. A miss in the engine adds the park, the re-run from the statement's head and the pool's copy (S4).
- **4 s a cell.** The ring's buffered depth-32 cells spread from 110,223 to 140,702 reads/s, about 28 %; the other cells spread 11.1 % or less (direct depth-16 ring the widest). The verdict does not depend on that spread: the lowest ring run there is 3.4x the highest threads run.
- Overhead not measured; measured at the milestone's close.

## 5. What this decides under the order

**Q6's proposed bar (a) is met:** H2 stands at depth 8, 16 and 32, by 1.74x to 3.85x (medians), the ring's lowest run above the threads' highest at each. Q6 was marked (a) in the order at this stage's landing (CLA's proposal, adopted under auto gate), on this file's reading; this file itself decides nothing.

S2, the seam with B-sim and B-thread, comes first, as the order is written.
