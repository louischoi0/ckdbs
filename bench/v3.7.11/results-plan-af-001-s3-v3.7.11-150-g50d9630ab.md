# PLAN-AF-001-S3 - the native search by distance, its slice, and the session beside it

**Q4's gate opens S4: a point read's p99 beside a cold search of 1,000 rows is 4.7 to 4.9 ms, 3.0 to 4.2 times what it is beside a resident one.** The native search of 1,000 resident rows takes 1.17 ms where the layer takes 2.62, and of
100,000 holds 9.7 MiB where S0 read the layer at 1,065. **H2 is refuted at 1,000 rows**: a search there sets its neighbour's p99 at 1.8 to 2.4 times a filter's. No code came of it: the wait beside a cold search is past the slice's 2 ms and its last reads, but a cold `filter`, which reads no vector, makes a neighbour wait as long or longer (4.7 to 9.0 ms).

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-plan-af-001-the-nearest-rows-by-distance.md`, S3 |
| Engine | `wf-plan-af-001` at `50d9630ab` (`v3.7.11-150-g50d9630ab`), no engine change in the stage; release with frame pointers; `server-50d9630ab` `54fe09f159512d30...` |
| Method | **`DEV-TMPFS`**: the log on tmpfs, the data file on xfs over the NVMe (`/dev/mapper/fedora-root`). S0's, CLA's proposal, adopted under auto gate, not the operator's. No timed cell writes |
| Host | the ukjin workstation; the server on CPU 0, `cores = 1`; the reader on CPU 8, the probe on CPU 10. No build or suite beside a cell |
| Window | 2027-01-02 02:45 to 02:57 (KST), under `mlock measure`, no wait for the lock |
| Driver | `tools/plan_af_001_s3.py`, over `tools/plan_af_001_s0.py`'s cells and the volumes S0's run loaded |
| Raw | `archive/plan-af-001-s3/`: `rule.md`, written before any timed run; `run1.json.gz`; `run1.txt` with every percentile, wait and profile |

Arms as S0's file names them; `search` is now the step chain's, and `layer` is the same statement with `+ 0` in its distance. Two timed rounds and one under ASH; a figure is the median of the two. The probe is 50 point reads a
second at 10 to 30 ms apart by lot, where S0's was 200: **its p99 is not set beside S0's**. A p99 of it is over both rounds' samples together, some 600 beside `search` and `filter` of 1,000 rows and 300 to 420 elsewhere, so the fourth to seventh largest. A cold cell of 10,000 rows ran 2 or 3 statements a round.

## The gate and H2

p99 of a point read beside, and by round:

| at 1,000 rows | 384 | 768 | 1,536 |
|---|---|---|---|
| nobody, warm | 0.65 ms | 0.70 ms | 0.65 ms |
| `filter`, warm | 0.62 ms (0.61, 0.62) | 0.61 ms (0.64, 0.58) | 0.69 ms (0.69, 0.66) |
| `search`, warm | 1.11 ms (1.12, 1.09) | 1.36 ms (1.37, 1.35) | 1.65 ms (1.55, 1.73) |
| `search`, cold | 4.68 ms (4.63, 4.70) | 4.73 ms (5.20, 4.69) | 4.87 ms (4.87, 4.83) |
| `filter`, cold | 7.59 ms (8.16, 7.24) | 8.95 ms (8.01, 9.34) | 4.66 ms (4.65, 4.66) |
| `range`, cold | 1.78 ms | 2.47 ms | 2.87 ms |
| **Q4: cold search over warm** | **4.2** (4.2, 4.3) | **3.5** (3.8, 3.5) | **3.0** (3.1, 2.8) |
| **H2: `search` over `filter`, warm** | **1.8** | **2.2** | **2.4** |

- **Q4**: over 2 in both rounds at all three. S4 is opened.
- **H2 is refuted at 1,000 rows, at every N.** At 10,000, which decides nothing, it holds at 384 and 768 dimensions (1.02 and 1.16 ms against 1.12 and 1.14) and not at 1,536 (1.37 against 1.08). At 100,000 rows it is 6.1 to 7.6 ms against 3.6 to 4.2.
- **The cold `search` is not the worst neighbour: a cold `filter` of the same 1,000 rows, a statement the engine answered before this order, is worse at 384 and 768, and 4 % better at 1,536.** Why was not looked for. It reads no vector, so **this run does not show that S4, which batches vectors, brings a neighbour's p99 down**: S4's own cells have to.
- **A read waits for the rest of one slice and the whole of the next** `[source-read]`: a walk that yields goes to the back of its queue, the sockets are polled next, and the read that arrived during the slice is submitted as a task of the same
  group, behind the walk (`Scheduler::RunReadyTasks`, `RunOnce`, `src/sched/scheduler.cpp`; `TcpServer::SubmitStatement`, `src/server/tcp_server.cpp`). The samples have that shape: beside a cold search of 1,000 rows 2 to 5 of some 600 took
  1 to 2 ms and half took 2 to 5, spread evenly to about 4.5, where a wait of one slice would fill 0 to 2. Warm, the search is two slices (two `sched.run_queue` waits a statement, `filter` one), so the p99 is near the whole statement.

## One session, nobody beside it

Statement p50, warm:

| rows | 384 | 768 | 1,536 | `layer`, 768 |
|---|---|---|---|---|
| none | 46 µs | 75 µs | 137 µs | - |
| 100 | 144 µs | 200 µs | 300 µs | - |
| 1,000 | 0.93 ms | 1.17 ms | 1.50 ms | 2.62 ms |
| 10,000 | 7.58 ms | 9.08 ms | 11.3 ms | 42.6 ms |
| 100,000 | 52.7 ms | 63.3 ms | 80.5 ms | 422 ms (S0) |

| `search`, 768 | throughput | p0 / p25 / p50 / p95 / p99 | p50 / p99 by round | server CPU a row |
|---|---|---|---|---|
| 100 | 4,686 and 4,843 tps | 188 / 198 / 200 / 206 / 215 µs | 203 and 197 / 222 and 208 µs | 1.84 µs |
| 1,000 | 822 and 853 tps | 1,128 / 1,158 / 1,168 / 1,195 / 1,231 µs | 1,193 and 1,143 / 1,257 and 1,205 µs | 1.13 µs |
| 10,000 | 106 and 111 tps | 8.83 / 8.97 / 9.08 / 9.63 / 10.2 ms | 9.33 and 8.83 / 9.88 and 10.5 ms | 0.88 µs |
| 100,000 | 15.2 and 16.3 tps | 62.9 / 63.2 / 63.3 / 65.5 / 65.5 ms | 65.6 and 61.1 / 66.2 and 64.8 ms | 0.63 µs |

- **The layer's cells join the two runs** at 768 dimensions: 2.62 and 42.6 ms here, 2.63 and 42.2 in S0. Against it the native form is 2.2 times faster at 1,000 rows and 4.7 at 10,000.
- **What it holds over the walk**, 768 dimensions: 0.7, 1.5 and 9.7 MiB at 1,000, 10,000 and 100,000 rows, `dist`'s figures, where S0 read 11, 106 and 1,065.
- **Holding and ordering the rows costs little**: `search`'s p50 is 3 to 5 % over `dist`'s from 10,000 rows, its bound vector included.

**A bound vector is a fifth to two fifths of a search of 100 rows.** A `?` inside a call is not kept, so each bind writes the vector out as text and parses it: at a tenant with no row `search` is 31, 60 and 122 µs over `dist`'s 15, as much by server CPU, receiving the vector included, and that is 21, 30 and 41 % of a search of 100 rows. Its profile is mostly
`to_chars`, `from_chars`, the literal's check and the statement's hash over its text.

**S0's 0.45 µs a row at 1,000 rows of 1,536 did not come back**: `dist` less `seen` is 0.08 µs there by the clock and by server CPU, as at 10,000. What made it is not known.

Off the device:

| rows, cold | 384 | 768 | 1,536 | reads a row |
|---|---|---|---|---|
| 100 | 10.4 ms | 11.3 ms | 11.5 ms | 2.04 to 2.21 |
| 1,000 | 104 ms | 110 ms | 113 ms | 2.01 to 2.26 |
| 10,000 | 562 ms | 985 ms | 1,046 ms | 1.62 to 2.75 |

Within 4 % of the layer's in S0 at 384 and 768; at 1,536 the drive was slower this time (96 µs a vector against 76), and no delta is read there.

## Waits (last run)

Cold, 1,000 rows, a statement (`sys.wait_stats`):

| | 384 | 768 | 1,536 |
|---|---|---|---|
| `io.var_heap_read` | 990 in 90.2 ms, 91 µs each | 998 in 95.2 ms, 95 µs | 1,000 in 96.4 ms, 96 µs |
| `io.page_read` | 874 in 8.3 ms, 10 µs each | 873 in 9.1 ms, 10 µs | 873 in 10.6 ms, 12 µs |
| CPU | 5.0 ms | 5.3 ms | 5.5 ms |
| `sched.run_queue` | 47 in 0.07 ms | 50 in 0.07 ms | 51 in 0.07 ms |

**H4's first half holds of the native form**: 85 to 87 % of the statement is its vectors read one after another, on the reactor. ASH at 10 Hz reads those cells `cpu.on_cpu` alone, 14 to 37 samples: a read made on the reactor is no wait to the sampler, and
`sys.wait_stats` is the one to read. Warm: CPU 100 %. A search of 1,000 cold rows yields some 50 times, a slice being 2 ms and about 20 vectors.

## What it says of the engine

- **Beside a cold search the neighbour's wait is up to two slices, and the statement's is its reads in a row.** S4's batch is to take the vectors' reads off the core; what it can gain the search itself is bounded by their 85 to 87 %, 90 to 96 ms.
- **A cold `filter`'s 4.7 to 9.0 ms is older than this order** and stays after S4.
- Recommendation: a yielded walk that lets a newly arrived read run first would take one slice off a neighbour's wait, about half of the worst beside a search of 1,000 rows, warm and cold. Basis: the order of `RunOnce` and the samples, above; unbuilt and unmeasured. Trade-off: it changes the turn of every task of the engine, so it is an order of its own.
- Recommendation: a vector bound in binary kept so to the compile. Basis: 31 to 122 µs a statement. Trade-off: a second kind of constant in a parsed statement, which the kept parse and its hash must meet.

## What is not read

More than one core; a join; a vector in its row; 100,000 cold rows, the kernel's read-ahead (S0); a walk of scattered vectors (`range` reads neighbouring ones, 2 to 4 µs each); the drive's state, not gated.

**Budget**: the run 12.2 minutes, the smoke 1.6, the build 0.6: 14.4 of the stage's 25.
