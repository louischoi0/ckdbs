# notes-reactor (area: reactor, scheduling, wire, CPU per call) - running notes

## Data (rep1, collect.json end-start, [measured])
- OS: usage 1622.8 s (user 1165.2, sys 457.6); 12 threads; vol ctx switches 129,353,140 (70.8 per terminal txn; 215.6k/s); invol 50,846; runq_ns 15.95 s total (123 ns per vol switch -> OS wake delay is NOT a cycle item: 8.7 us/txn)
- rep2: usage 1633.5 sys 463.6 vol 127.1M; rep3: 1579.1/452.5/127.3M; set-aside: 1416.0/431.0/104.2M
- statement_stats rep1: CALL 1,597,418 calls mean 4900.9us cpu 667.3us (1065.9 s total!). item select 8.58M x 9.3us; warehouse sel 857,567 x 43.3us (!); customer sel 933,707 x 14.8; cust-by-name 536,451 x 62.7; oldest-order 757,722 x 468us cpu (354.7 s); StockLevel 76,136 x 1150us; o_last 76,140 x 345us.
- explicit NewOrder (15 lines; 16-param template bound): 78,062 = 9.1 % of NewOrders: UPDATE oc_district 390us mean (lock wait), 15x(item sel, stock sel, stock upd, ol ins) + ...; ~66 round trips holding the district row X.
- statement_stats sum cpu_us = 1888.8 s > process CPU 1622.8 s -> cpu_us is NOT thread CPU; need def (source).
- one core's sched section: iterations 6.48M/600s; idle_blocks 2.387M; idle_block_us 339.2 s (56.5%); fg polled 249.8 s; fg polls 13.49M; system polls 6.56M; wakes_sent (instance) 3.21M; wakes_received (this core) 395,952; rq_submitted 2.758M/29.4s (10.7us), rq_yielded 372k/7.75s (20.8us), rq_resumed 770k/27.5s (35.7us)
- rollup sched.run_queue 24.81M / 314.5 s = 12.7us; = 172 us per terminal txn if all terminals'
- contention: frame_table_waits 341.1M / 402.1 s (1.18us each); window 2.68M / 291.3 s (108.8us); page_latch_waits 4.69M, spin turns 768M; wal_stream 1.95M / 6.8 s; lock_partition 2.09M / 0.6 s
- load section: sessions per core at end c0 3, c1 3, c2 5, c3 5, c4 1, c5 2 ...; heads ~1.44M/core; moves_out ~1.8k/core
- driver: NO mean 4.961 ms p50 2.716; PAY mean 6.132 p50 3.466; OS p50 0.656; SL p50 1.485; client cpu 35.7us/tx; pre_reads 9,454,655 (5.92 per CALL); explicit_fallback 78,063
- NewOrder CALL is sent UNNAMED each time (C_PARSE+C_BIND+C_EXECUTE+C_SYNC in one write) - 100 templates > 64 named statements (IMP-003); Payment CALL is a named statement.

## Findings batch 2
- [source-read] Latch = std::mutex try-then-lock, no spin, at v3.6.12: include/kds/base/latch.hpp:71-92 (reason :26-33: WAL roll syncs under stream latch). 341M contended frame-table acquisitions -> futex syscalls; vol ctx switches 129M. => bulk of 458 s sys CPU plausibly futex (est.), to verify by perf/strace -c.
- [source-read] reactor: no busy-poll (docs/spec/sched.md:137-140 "There is no busy-poll mode"); block in epoll_wait(ms granularity) src/sched/epoll_io_backend.cpp:85-90; idle policy src/sched/scheduler.cpp:190-236; RunOnce 331-470; max_idle_block_ms 10 ms; 1 poll/task/iteration (sched.md §4).
- [source-read] round trip syscalls: epoll_wait + read (tcp_server.cpp:562, 4096-byte chunk) + send (tcp_server.cpp:925) ; reply at completion in one write (BN-R7 :632-645).
- [host] cpuidle on this host (intel_idle, menu): POLL 0us, C1_ACPI lat 1us res 1us, C2_ACPI lat 127us res 381us, C3_ACPI lat 1048us res 3144us. (read /sys/devices/system/cpu/cpu0/cpuidle now; not from the run). Core Ultra 7 270K Plus, 24 CPUs, kernel 7.3.6.
  -> hypothesis: reactor wake from epoll block > 381 us predicted idle costs +127us (C2). w5_resume 120-125us all cores all reps; set-aside rep (less busy: on_cpu 192 s/core vs 237) has HIGHER w5 (125.1 vs 121.9) -> not purely residual-of-busy-reactor.
- OS runq_ns excludes idle-exit when wake goes through ttwu wakelist (enqueue stamped on target CPU after it exits idle) [assumed from kernel knowledge] so 123ns/switch does not bound wake latency.
- [source-read] read-only explicit txn COMMIT parks until log durable to last view's snapshot_lsn: command_dispatcher.cpp:18590-18608 (AwaitSeenDurable), :18575-18582, :18622-18636; txn.md:244-256. Autocommit SELECT not covered (txn.md:257-259). => OrderStatus/StockLevel pay a sync wait: OS mean 2.06 ms vs p50 0.656; SL mean 2.26 vs p50 1.485.
- per-core (rep1) w5 = 118-126us; on_cpu 233-241 s/core (39.5% of wall); run_queue 12-13.7us/turn x ~3.1M/core; lock waits ~550k/core x 840us.
- ON_CPU is wall inside polls minus scoped waits (sys-views.md:367-373) -> includes futex sleeps on latches (window 291 s, frame table part of 402 s).
- ON_CPU split rep1: CALL 1065.9 s (56%), oldest-order read 354.7 (19%), pre-reads item 79.7 + w 37.2 + c 13.9 + by-name 33.6 = 164 (8.7%), explicit NewOrder ~107, StockLevel 87.6, o_last 26.3, Delivery other ~80.
- terminal cycle 9600 s = booked statements 8222 s + COMMIT_terminal (398..724 s) + unbooked 654..980 s -> unbooked 38-57us per terminal round trip (17.2M round trips: CALL 1.6M + pre-reads 9.45M + explicit NO 5.3M + OS/SL 0.8M), i.e. 0.36-0.54 ms per cycle outside booked statement time (client 36us cpu/tx, loopback, reactor read/send, arrival wait KG-502).

## Findings batch 3 (derived)
- solve for unbooked per-round-trip u from driver means + statement means (rep1): u = 57 us; CALL(pay)=6.00 ms, CALL(no)=3.74 ms, templated NO total 4.60 ms, explicit NO (15 lines, 67 round trips) 8.5 ms; round trips per terminal txn = 17.2M/1.83M = 9.4 -> 0.54 ms of the 5.25 ms cycle is unbooked round-trip overhead.
- explicit NewOrder = 78,062 (9.1% of NO, 4.27% of terminal txns) holds its district row over 64 round trips x (57+19.5 us) = 4.9 ms vs ~0.9 ms for a CALL NO. lock_waits ring (rep1): warehouse wait p50 173us p75 559 p90 1584 p99 4900 mean 567; district p50 697 p90 2288 p99 6554 mean 1065. top 10% of W episodes ~47% of W wait time => Payment holding W blocked on a district held by an explicit NO (convoy).
- head-of-line residual: time-weighted residual of polls ~140-200us; P(core busy with another session) ~0.2-0.33 -> 30-40us per notice event (bounded by u=57). events per terminal txn: 9.4 arrivals + 0.97 commit resumes + 2.43 lock handoffs = 12.8.
- CALL body runs in one poll: HandleCall loop command_dispatcher.cpp:4798-4893 has no yield; NewOrder ~22 statements ~900us poll, Payment ~250us.
- CALL ON_CPU 667us ~= work ~380 (13.3 stmts x ~25us + head) + lock-wait re-runs 2.66 x 35 = 93 + latch sleeps ~190. GB-S0 uncontended: D 13-21us per 4-6 statement call (~4-5us/statement) => C02 per-statement cost is 5x uncontended: contention/cold, not parse/compile. IMP-003 head ~8-9% of D => ~10us/CALL at 22 statements, outside the hold: CPU-only.
- WAL writer kicks every core with any durable waiter after each sync (src/wal/writer.cpp:185-196): spurious kicks; wakes_sent 3.21M total.
- sessions per core snapshots: [3,3,5,5,1,2,1,1],[4,3,3,2,2,2,2,3],[2,2,2,3,3,3,4,2]; 21 sessions; moves ~14.8k/600s. LoadPlacer margin 200,000 ppm, dwell 500 ms (include/kds/server/load_placer.hpp:61,67 region).
- /dev/cpu_dma_latency is root-only on host -> PM QoS not available to the server; spin or sub-ms block ceiling are the unprivileged options. epoll_wait ms granularity: scheduler.cpp:231-235 rounds up to ms.
- C01 v3.6.1 cases (DEV-ASIS, not comparable): cores1 44.7k NOPM, cores2 29-36k, cores4 16-26k, cores8 13-20k. No C02 cell at cores<8.

## Findings batch 4 (final shape)
- W wait tail (ring, rep1/2/3): episodes >=1 ms are 17.4/16.3/16.1 % of episodes and 68.7/66.5/65.1 % of W wait time; >=2.5 ms: 4.8/4.3/4.0 % and 34.2/32.6/29.4 %. District: >=2.5 ms 8.8 % of episodes, 35.6 % of time.
  -> a W holder stalled >=2.5 ms = Payment blocked on a district held by an explicit NewOrder (hold 4.95 ms = 65 gaps x 57us + 1.25 ms booked). With uniform residual, explicit-caused share of W wait ~46 % (946 s, 0.52 ms/cycle), of district wait ~48 % (0.14 ms/cycle), own extra latency 0.17 ms/cycle. Upper estimate 0.83 ms/cycle (15.8 %).
- send syscall ~4.6us/statement: per-core fg polled 249.8 s - ON_CPU 237 s = 12.6 s/core -> 100 s instance / 21.8M statements.
- loop time outside polls on the answering core: 600 - 339.2 - 249.8 - 1.45 = 9.55 s (1.6 %) ; 6.48M iterations -> 1.47us/iteration.
- sys CPU 457.6 s est. split: sends ~100 s; loop (read, epoll, timers, drain) <=76 s wall; WAL writer+checkpoint ~20-40 s; residual futex ~250-290 s. vol switches: idle blocks ~19M + writer ~4.5M + window 2.7M + other ~1M => ~102M from frame-table futex sleeps (30 % of 341M contended).
- commits per writer sync = 1,774,019 / 1,522,723 = 1.165 (rep1).
- levers: REACT-HOL-1 (bounded slices for CALL bodies / holder-first), REACT-PARK-1 (spin before park; sub-ms block), LATCH-SYS-1 (spin before futex; waker-side syscalls unbooked ~50us/txn), TXN-RO-1 (read-only COMMIT seen-durable wait 0.09 ms/cycle), WIRE-CALL-1 (IMP-003, CPU-only).
- rejected: IMP-001 bound (needs driver MAX_LINES), cores<8 (sign unknown), placer constants (FZ L1 ~0), precise kicks (CPU-only), PM QoS (/dev/cpu_dma_latency root-only), wal_drain_interval_us (ms-granular epoll), IMP-003 as NOPM lever.
