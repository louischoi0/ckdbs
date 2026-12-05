# notes-verify-reactor-cpu (adversarial verification of area reactor-cpu; v3.6.12 / 90716c791; case KDS-0015)

## Recomputed [measured] (rep1/2/3 collect.json end-start, driver.json)
- process CPU 1622.8/1633.5/1579.1 s; sys 457.6/463.6/452.5; vol switches 129.35M/127.13M/127.32M; terminal commits 1,827,702/1,850,136/1,802,771; cycle 5.252/5.189/5.325 ms. OK with investigator.
- CALL cpu_us 667.3/682.1/657.5; calls 1,597,418; mean 4900.9 us. OK.
- wait_stats rollup rep1: cpu.on_cpu 1904.0 s, commit.wal_flush 5109.7 s (1,774,676), sched.run_queue 314.5 s (24.81M), app.lock_wait 3739.1 s (4,448,320), io 4.6 s. DB time 11,071.9 s; session wall 20 x 600 = 12,000 s -> truly unbooked 928 s / 21.81M statements = 42.5 us a round trip (all sessions).
- Sum statement total_us 10,794.3 s -> outside statement total 1,205.7 s = 55.3 us a statement; the 277.6 s between is booked sched.run_queue (rq_submitted 10.7 us x 2.758M on the answering core). So investigator's '57 us unbooked' = ~43-46 us unbooked + ~11 us booked submitted run-queue wait.
- sched (answering core, rep1): idle blocks 2,387,009 / 339.2 s = 142 us mean block (< C2 residency 381 us); wakes_received 395,952 (17 % of block ends); rq_resumed 770,104 / 27.46 s = 35.7 us; rq_submitted 10.7 us; rq_yielded 20.8 us.
- commit spans all cores: w5 121.9/123.7/119.1 us; set-aside 125.1. commits/releasing sync 1.154.
- lock ring: warehouse >=1 ms 17.4/16.3/16.1 % eps, 68.7/66.5/65.1 % time; >=2.5 ms 34.2/32.6/29.4 % time. OK.
- pool_hits 695.9M; oldest-order read 213.9M logical pages (30.7 %) -> about a third of frame-table traffic is the Delivery workers', not the terminal cycle. rows_examined 64.1 x 757,722 = 48.6M vs 72.1M window lookups.
- Writing commits in window 1,737,900; commit.wal_flush waits 1,774,676 -> 36,776 read-only COMMIT parks of 152,277 (24 %).
- COMMIT statement 929.9 s / 292,111. RO part 167.5 s (OS 1.33 ms, SL 0.87 ms mean by subtraction); writing explicit 762 s / 139,834 = 5.45 ms mean vs CALL commit 2.6 ms (4900.9 - 667.3 - 1616 lock). Delivery cycle 38.4 ms - 26.3 booked - 4.0 gaps = 8.1 ms COMMIT. Unread anywhere.
- Host cpuidle since boot: cpu0 C2 9.3 % of idle entries, cpu3 12.0 %, cpu7 8.4 %; menu governor; driver on E-cores 8-11 (configs/KDS-0015.json) -> client turn-around on E-cores is in the unbooked gap.

## Citations checked: all cited path:line hold (command_dispatcher.cpp 4702/4799/4802/4812/4871/4877/18581/18590/18635; scheduler.cpp 190-236, 265-323, 418; epoll_io_backend.cpp:88; scheduler.hpp:78; core_runtime.cpp:433-435; waker_table.hpp:136-147; latch.hpp:71-92; writer.cpp:184-196; sched.md:47,58,148; sys-views.md:367-373; txn.md:244-259; template_catalog.hpp:87; kwp_session.hpp:106; tmpl.rs:37).

## Verdicts
- REACT-HOL-1 weakened: a plain yield does not reorder (yielded task re-queued before phase 1 reads arrivals; FZ L6 'reorders nothing ahead'); needs FIFO change (FZ-R6). Cost (d) understated: 4,540 statements/s a core x 0.7 ms body = 3.2 arrivals x ~50 us = +160 us a NewOrder CALL (+23 % district hold), not +8 %. Out-of-hold cuts absorbed ~half by the warehouse queue. 0.00-0.30.
- REACT-PARK-1 weakened: 142 us mean block; no C2 evidence; w5 explained by busy-reactor residual without C2; spin starves unpinned WAL writer (KG-499). 0.00-0.06.
- LATCH-SYS-1 weakened: is TXN-AA-001-S1 (F2 (a)), planned; 0.37 ms overcounts terminal share (~0.22); window 108.8 us is not a sleep cost (frame-table sleeps on same CPUs ~3 us) so spin gains 0 there; new in this area only releaser side ~0.03. whole 0.07-0.20.
- TXN-RO-1 confirmed (mechanism, arithmetic); absorbed part; [quiet-wrong] incl. reclaimed slots / window floor; EQ-Q2 decided (a) vs (b) only. 0.02-0.07.
- WIRE-CALL-1 confirmed CPU-only 0-0.01.
