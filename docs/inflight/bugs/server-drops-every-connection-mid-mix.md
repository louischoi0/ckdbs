# Under the scenario 5 mix at 8 cores, the server stopped cleanly 3 s into the mix, closing every connection, with no line at `warn`

**What is wrong.** In one run of eqbench's scenario 5 mix (8 cores, 16
terminals, `durability = group`), the server process took its clean
shutdown path about 3 s into the 40 s mix, and with it every connection
closed: the 16 terminals' and the profiler's (eqbench's profiler holds a
connection of its own, `tools/eqbench/src/profile.rs:3`), 17 in all. In
eqbench's stderr, 12 terminals saw `KWP read: Connection reset by peer (os
error 104)` and 4 saw `KDS closed the connection`. The terminals then wrote
14,429,584 `KWP write: Broken pipe (os error 32)` lines (692,621,562 bytes)
until the mix's 40 s ran out. The profiler's end-of-phase snapshot then
failed (`profile snapshot: Other: KDS closed the connection`), and eqbench
panicked (`src/scenarios/mod.rs:167`) with rc 101, 67 s after the cell began.

What the timeline shows (cell start 05:59:12Z, all times UTC):

- The mix phase began at 05:59:39 (`status.cell`).
- The last `kds.log` line is stamped 05:59:41 (`1795931981`).
- The last write to the server's `stdout.log` was at 05:59:42.27. That
  write is its final line, `stopped; 37339 pages persisted`, which
  `src/server/main.cpp:484` writes with `"\n"`, not `std::endl`. Redirected
  to a file, that line reaches the file when the process exits, so the
  server had left `Serve()` without an error and exited by 05:59:42.
- `cell.sh` sent its `kill` at 06:00:19, after eqbench returned, 37 s after
  that exit.

`kds.log` at `log_level = warn` holds 1,582 lines: 1,573 `TXN_CONFLICT`
warnings, the kind every cell of the series logs, all between 05:59:39 and
05:59:41, and the setup's 9 `DROP TABLE` refusals. No line names a stop, a
close, a cancel, a timeout, a limit or a fault. A stop on SIGTERM or SIGINT
is logged at `Info` only (`src/server/expeditor.cpp:2251`, "stopping on
signal N"), so `warn` would not show one.

**Verified at** `4ca8ec4ea` (`v3.5.1-120-g4ca8ec4ea`), in the main checkout
on `main`, by the core-scaling baseline
(`bench/v3.5.1/results-core-scaling-v3.5.1-120-g4ca8ec4ea.md`, run A8b; its
`rc`, host samples and truncated stderr are in
`bench/v3.5.1/archive/core-scaling-v3.5.1-120-g4ca8ec4ea/A8b/`, and
`cell.sh`, which writes the `kds.conf`, is one level up). It happened in 1
run of 15. The same cell run again (A8c) finished within 0.3 % of A8's
throughput (3,530 against 3,540 tps), and no other cell of the series
failed.

**Smallest reproduction known.** Not reduced yet. The run used Release
`kds_server` with `cores = 8`, `durability = group`, `log_level = warn` and
`buffer_pool_frames = 262144`. Every other key was at its default, so
`idle_session_timeout_s = 0` (no timeout), `max_connections = 0` (no limit)
and `tcp_keepalive_s = 60` (`protocol.md` §10). The server was pinned to
CPUs 0 to 7. The client was
`eqbench --set terminals=16 warehouses=8 seconds=40 alone=50 warmup=10`
(scenario 5, seed 1), run through the archive's `cell.sh`.

**Candidates, each unverified.** The question is what made `Serve()`
return. The dropped connections follow from the shutdown.
1. A SIGTERM or SIGINT from outside the cell. In the harness, only
   `cell.sh` sends a signal, and it sends it after eqbench returns. Another
   process on the shared host would have to be found by name.
2. A stop path in the engine that returns `Serve()` OK without logging at
   `warn` (a `STOP` command, or a scheduler stop with no signal behind it).

Ruled out by the timeline: the TCP keepalive user timeout (about twice
`tcp_keepalive_s`, 120 s, and the connections were busy) and the idle
timeout, which is off. A client error alone does not make the process
exit. A client's `STOP` does: it sets `DispatchOutcome::should_stop`, which
stops the whole instance (`include/kds/server/tcp_server.hpp:133`), and the
stop is logged at `Info` only (`src/server/tcp_server.cpp:1180`). Over KWP,
`STOP` is an admin-classed statement. `tools/eqbench/src` contains no `STOP`,
and whether the binary run matches that source is unverified.

The check is to run the cell in a loop at `log_level = info`, so that a
signal stop leaves its "stopping on signal N" line, and to record the
sender with an audit rule on the `kill` and `tgkill` syscalls.

**What it costs.** A refusal, not a quiet wrong answer: every client's
connection fails, and every transaction it had open is rolled back as any
disconnect's is. All five consistency checks passed in every run that
finished. The failed run produced no JSON, so whether its committed state
was consistent was not checked. Until this is explained, an 8-core
throughput figure from this harness is read with the failed run named.

**FN-S0, 2026-12-01** (on `wf-fn` at `a25bdd434`, `v3.5.3-152-ga25bdd434`;
`instructions/v3.6.0/workorder-fn-scenario-5-above-one-core.md` §5,
`bench/v3.5.3/results-fn-s0-stop-loop-v3.5.3-152-ga25bdd434.md`).

- **Not reproduced in 12.** The cell above, run 12 times in a loop on the
  Release server of `a25bdd434`: every server was alive when eqbench
  returned, none logged a stop before the cell's own kill, and all 12 runs
  passed their five checks. With the baseline's three runs of the cell the
  incidence read so far is 1 in 15.
- **The candidates, narrowed by reading the source at `05a3e8c84`.** A
  server that writes its `stopped;` line left `Serve()` by a stop of core
  0's scheduler, and three things make one: a `SIGTERM` or `SIGINT`, a
  client's `STOP` over KWP (on any core; `admin`-classed, and the roles are
  off by default, so any connection to the port may send it), and a `STOP`
  on the debug text port, which the cell does not configure. Candidate 2's
  second half, a scheduler stop with nothing behind it, has no caller in
  `kds_server`. **A KWP `STOP` on core 0's listener logged nothing at any
  level** before FN-S0, so `log_level = info` alone would not have named it.
- **A recurrence now names itself.** At `warn`, the server logs `stopping
  on signal N from pid P uid U [name]` or `STOP from fd=N session=S
  peer=a.b.c.d:port`, and a stop with neither behind it says so. The sender
  is read from the signalfd's `siginfo`; no audit rule was set (`auditctl`
  needs root, which the session did not have).
- **Still open**: the cause of A8b's stop is not found. What would find it
  is a recurrence under a build at or after `a25bdd434`, whose log names
  the sender.

**FN-S1 to FN-S4, 2026-12-01** (the engine of `a25bdd434`): 16 more server
lives under scenario 5's mix - 4 and 8 cores at 8 and 32 terminals, and
the 16-core cell - each checked for a stop of its own before its cell's
kill (`bench/v3.5.3/archive/fn/cell.sh`, `stopcheck`). **None stopped.**
With FN-S0's 12 that is 28 clean lives since the line was built; the cause
of A8b's stop is still not found.

**FN-S3a and FN-S4a, 2026-12-01** (the engine of `a25bdd434`): 7 more lives
under the same check - five 4-core cells of the mix under an added round
trip of 0, 200 and 600 µs, the 16-core cell under `perf` and the idle
16-core server. **None stopped.** That is 35 clean lives; FN closed narrow
with this file open.
