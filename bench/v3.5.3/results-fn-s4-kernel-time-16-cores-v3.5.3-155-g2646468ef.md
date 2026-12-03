# FN-S4: what a 16-core server's kernel time is made of - the syscalls of rA16's cell and of the same server idle

Measured on `wf-fn` at `2646468ef` (`v3.5.3-155-g2646468ef`), 2026-12-01
03:56 to 04:01 UTC (5 minutes), for
`instructions/v3.6.0/workorder-fn-scenario-5-above-one-core.md` FN-S4. The
engine is `a25bdd434`'s. **A diagnostic**: no comparison, no bar, and no
rate here is a throughput figure - `strace` slows every syscall it counts.
The one reading asked: what the 44 % of kernel time the sync split found
in rA16 is (`bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md`).

## The run

| | |
|---|---|
| Server | Release `kds_server` built at `a25bdd434` (sha256 `aebaa33cfb339ac6…`), `cores = 16` on CPUs 0 to 15 (eight of them E-cores, FN-R1), `durability = relaxed`, `log_level = warn`, `buffer_pool_frames = 262144` |
| rA16-strace | the sync split's rA16 cell - 8 terminals, 8 warehouses, a 40 s mix, eqbench (`6c7714235929633d…`) on CPUs 16 to 23 - with the server under `strace -c -f` for its whole life: the load, the warm-up and the mix |
| idle16-strace | the same server with no client and no sampler, 40 s under `strace -c -f` |
| idle16-poll | the same server idle, 6 s under `strace -f -e trace=epoll_wait`, every call's timeout and return counted (`archive/fn/idle-poll.sh`) |
| idle-cpu | an idle server with **no tracer**, 5 s between two per-thread CPU snapshots, at 16, 4 and 1 cores (`archive/fn/idle-cpu.sh`) |
| Per-thread CPU | `/proc/<pid>/task/*/stat`, two snapshots 30 s apart in the mix. **The build names no thread**: all 24 read `kds_server`, so threads are told apart by their CPU alone |
| Not available | `perf` is not installed on the host, so kernel CPU is not attributed to a function or a syscall: `strace -c` counts calls and wall time in them, and its tracer inflates system time |

## Result

**rA16 under strace**, 19,380,681 syscalls over the server's 79 s (5/5
checks, no failed transaction; 3,391 tps under the tracer):

| syscall | calls | a statement (calls / `read`) | errors |
|---|---|---|---|
| `epoll_wait` | 6,733,660 | 1.33 | |
| `read` | 5,071,221 | 1.00 | |
| `sendto` | 5,069,999 | 1.00 | |
| `futex` | 2,285,061 | 0.45 | 711,911 (31 %) |
| `sched_yield` | 136,834 | 0.03 | |
| `pwrite64` | 70,136 | | |
| `fdatasync` | 8,043 | | |
| `fsync` | 1,350 | | |

Per-thread CPU over 30 s of the mix, under the tracer: 8 threads at 10 to
14 % user and 13 to 17 % system each - the reactors holding the 8
sessions - and every other thread at 1 % or less. In sum 100 % user and
131 % system of one CPU.

**The idle server**:

| reading | value |
|---|---|
| idle16-strace, 40 s | 1,181,786 `epoll_wait` and 1,083 `futex` calls; nothing else above 200 |
| idle16-poll, 6 s | 175,688 completed `epoll_wait` calls: 89,852 with a 0 ms timeout returning nothing, 85,821 with a 1 ms timeout returning nothing, 15 with a 1 ms timeout returning one event; no other timeout was asked |
| idle CPU, no tracer, `cores = 16`, `relaxed` | 7.8 % user + 10.1 % system of one CPU over 23 threads, about 0.5 % user and 0.6 % system a reactor |
| idle CPU, no tracer, `cores = 16`, `group` | 7.2 % + 10.1 % |
| idle CPU, no tracer, `cores = 4`, `group` | 3.0 % + 2.8 % over 11 threads |
| idle CPU, no tracer, `cores = 1`, `group` | 0.8 % + 1.2 % over 8 threads |

## What this says about the engine

1. **By call count, the loaded server's syscalls are its statements' own,
   on the reactors that hold sessions.** Taking one `read` as one
   statement (a premise, not a measurement), a statement is one `read`,
   one `sendto`, 1.33 `epoll_wait` and 0.45 `futex`: about 3.8 syscalls,
   and scenario 5's transactions are tens of statements each. The 8
   reactors with sessions carry the CPU; the 8 without carry 1 % each. So
   the 44 % is not the price of the cores that have nothing to do (item
   4). Counts are not CPU: which of the calls the kernel time is in is
   item 5's open question.
2. **`futex` is the part that is cross-thread**: 0.45 a statement, and 31 %
   of the calls return an error. `strace -c` gives no error code and does
   not say which latch or wake they are, and no CPU share is given for
   them.
3. **An idle reactor never blocks for longer than 1 ms.** Every idle
   `epoll_wait` asks 1 ms or 0: about 890 calls a second a reactor with
   the 1 ms timeout and 940 with 0, 1,850 in all (29,500 a second over the
   16-core server). The scheduler's idle block is 10 ms by
   default (`include/kds/sched/scheduler.hpp:78`) and is capped by the next
   timer (`src/sched/scheduler.cpp:204-225`), so a timer is due within 1 ms
   on every reactor at every wake. `[source-read]` every core arms a
   `wal_drain_interval_ns` timer (`src/server/core_runtime.cpp:434`, `:442`,
   `src/server/expeditor.cpp:2550`). **Unverified** that it is the 1 ms
   timer: the check is its default and a count of timer firings by owner.
4. **That idle poll costs about 0.5 % user and 0.6 % system of a CPU a
   reactor** with no tracer (at most 1 % each on the busiest thread): 18 %
   of one CPU for an idle 16-core server, 5.8 % at 4 cores, 2 % at 1. In
   rA16 the 8 reactors without sessions would add about a tenth of a CPU
   to a server the sync split measured at 2.49 CPUs, 1.1 of them kernel
   (`bench/v3.5.1/results-core-scaling-sync-v3.5.1-121-g46d7334b4.md:186`):
   under 4 % of its CPU and about 5 % of its kernel time, not the 44 %.
5. **Not answered**: how the kernel CPU divides between the socket calls,
   the poll and the `futex` calls. That needs a sampling profiler (`perf
   record -g` on the server's threads), which the host does not have.
