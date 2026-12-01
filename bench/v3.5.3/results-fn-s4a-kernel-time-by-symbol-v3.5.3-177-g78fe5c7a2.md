# FN-S4a: the 16-core server's kernel time by system call, read by `perf`

Measured on `wf-fn` at `78fe5c7a2` (`v3.5.3-177-g78fe5c7a2`), 2026-12-01
05:15 to 05:17 UTC (2 minutes), for
`instructions/v3.2.0/workorder-fn-scenario-5-above-one-core.md` FN-S4a: the
one reading FN-S4 asked - what the kernel time of rA16's cell is - which
its `strace` counts
(`bench/v3.5.3/results-fn-s4-kernel-time-16-cores-v3.5.3-155-g2646468ef.md`)
answered by call count and could not divide by CPU. `perf` was installed
on the bench host by the operator during this run. The engine is
`a25bdd434`'s. **A diagnostic** (FN-R1): a 16-core server on this host has
eight reactors on E-cores; no comparison is made and no bar is set, and no
delta is taken - the cell's rate under the sampler is given for scale only.

## The run

| | |
|---|---|
| KDS | Release `kds_server` built at `a25bdd434`, a copy (sha256 `aebaa33cfb339ac6…`), not stripped; `cores = 16` on CPUs 0 to 15 (8 P-cores, 8 E-cores), `durability = relaxed`, `buffer_pool_frames = 262144`, `log_level = warn`; a fresh data file on `/dev/mapper/fedora-root`, xfs |
| `rA16-perf` | eqbench scenario 5 (sha256 `6c7714235929633d…`), 8 warehouses, 8 terminals, a 40 s mix, on CPUs 16 to 23; `perf record -F 999 -g -p <server>` for 25 s from 3 s into the mix, `perf` itself on CPUs 16 to 23: 101,804 samples, none lost |
| `idle16-perf` | the same server with no client, `perf record -F 999 --call-graph dwarf` for 10 s: 2,050 samples, none lost |
| Reading | `perf report --stdio -g none --percent-limit 0.4`, by object, by symbol, and by symbol with what it called (`--children`: a system call's entry carries its whole kernel time). `perf` reports the two core types as two events, `cpu_core` (P) and `cpu_atom` (E), each a share of its own cycles; `perf.data` is not kept |
| Host | the shared workstation, governor `powersave`; load average 2.5 at the start; no build or test process; the harness used 0.41 of its 8 CPUs (5.2 %) |
| Not measured | which latch the `futex` and `sched_yield` calls belong to (no call chains were printed: the build has no frame pointers, and `-g none` reports none; the driver's 400-line cap, removed after the run, cut the P-core section of `rA16-perf/perf.children.txt` at 0.61 %, below every figure used here); a second run; the cell without the sampler in this stage |

`rA16-perf` read 4,596 tps under the sampler at 715 µs of server CPU an
operation and passed its five checks; the server was alive at eqbench's
return and logged no stop of its own. Per-thread CPU over 30 s of the mix
(`/proc`): 1.84 CPUs user and 1.59 CPUs system, 46 % system - the figure
the sync split read as 44 %.

## What it shows

1. **The kernel time is the reply's send before anything else.** Of the
   server's cycles on the E-cores, 40.6 % are inside a system call:

   | system call | E-cores, of all cycles | of the system-call time | P-cores, of all cycles | of the system-call time |
   |---|---|---|---|---|
   | `sendto` | 16.8 % | 41 % | 12.6 % | 34 % |
   | `futex` | 8.0 % | 20 % | 9.2 % | 25 % |
   | `epoll_wait` | 6.2 % | 15 % | 6.9 % | 19 % |
   | `sched_yield` | 6.1 % | 15 % | 2.2 % | 6 % |
   | `pwrite64` | below 0.4 % | - | 2.1 % | 6 % |
   | reading the request (`sock_read_iter`) | 1.6 % | 4 % | 1.7 % | 5 % |
   | all system calls (`entry_SYSCALL_64_after_hwframe`) | 40.6 % | 100 % | 36.7 % | 100 % |

   The send costs ten times the read on the E-cores and 7.5 times on the
   P-cores. Soft-interrupt work is 8.9 % and 8.0 %
   of all cycles and the host's packet filter (`nf_hook_slow` with what it calls)
   4.7 % on the E-cores, both counted where they run; that they run inside
   the send is how loopback delivers, and is not shown by this report
   (`-g none`).
2. **About a third of the system-call time is `futex` and `sched_yield`**:
   together they are 14.1 % of the E-cores' cycles (35 % of their
   system-call time) and 11.4 % of the P-cores' (31 %), with `relaxed`
   durability, 8 terminals on 16 cores and 4 row lock waits in the mix
   (1.1 ms in all). The engine has its own `sched_yield` spin paths
   (`std::this_thread::yield` in `include/kds/storage/page_latch.hpp:163`,
   `src/wal/stream.cpp:579`, `src/server/command_dispatcher.cpp:1835` and
   four more sites; `include/kds/base/latch.hpp:29` says why the latch
   sleeps on a futex instead). Which caller - those sites, a mutex, a
   condition variable or a library - is hot is not read here.
3. **Seven of the eight busy reactors ran on E-cores.** 87 thousand of the
   102 thousand samples are `cpu_atom`'s, and the eight threads that carry
   the load were last on CPUs 8, 9, 10, 11, 12, 14, 15 and 2. One run: that
   8 sessions on a 16-core server land on its E-core reactors as a rule is
   not shown, but in this run rA16's cell is mostly a cell on E-cores,
   which is a reading of "16 cores buy nothing" that FN-S4 did not have.
4. **The idle server's wake is the scheduler's own loop; the WAL drain runs in it.**
   2,050 samples in 10 s over 16 reactors is about 21 % of one CPU at
   999 Hz (`/proc` reads 23 % over the 10.4 s with `perf` attached; FN-S4
   read 17.9 % with no tracer). 59 % (E) and 47 % (P) of it is
   kernel, `epoll_wait` 45.2 % and 39.3 %; in user code
   `Scheduler::RunOnce` with `Scheduler::ExpireTimers` (10.9 % and 16.4 %
   with what it calls), and beside them `wal::WalManager::DrainOnce` (0.8 % and
   1.5 % self) and `txn::InstanceVisibility::PinsFloor` (1.7 % and 2.5 %
   self). So the WAL drain runs on the idle wakes; that a timer's callback
   is what calls it (what KG-479 left unverified) is not shown, since the
   report prints no call chains (`-g none`), nor that it is the only
   millisecond timer.

## Percentiles and waits

`rA16-perf`'s latency, all kinds: the JSON under the archive carries p0,
p25, p50, p95 and p99; they are not tabled, since the cell ran under a
sampler and is no rate. **Waits (last run)**: the cell ran once, with
`perf` as its instrument and without `FN_ASH`; `sys.ash` was not read, and
eqbench's `sys.session_waits` delta for the mix is in `out.json`.

Raw text: `bench/v3.5.3/archive/fn/s4a/<cell>/perf.dso.txt`,
`perf.self.txt`, `perf.children.txt`, `threads.a.json`, `threads.b.json`,
`window.json`, `out.json`.
