# FN-S0: the A8 cell in a loop, looking for the server stop mid-mix - not reproduced in 12

Measured on `wf-fn` at `a25bdd434` (`v3.5.3-152-ga25bdd434`), 2026-12-01
02:42 to 02:55 UTC, for `instructions/v3.6.0/workorder-fn-scenario-5-above-one-core.md`
FN-S0. **This is a reproduction loop, not a throughput measurement**: its
one reading is whether the server stops on its own, and the rates below are
listed so that a reader can see the cells ran the mix. No delta is taken
against the core-scaling baseline (FN-R3).

## What was asked

`docs/inflight/bugs/server-drops-every-connection-mid-mix.md`: in one run
of 15 of the core-scaling baseline (A8b, `4ca8ec4ea`), the server took its
clean stop path 3 s into the mix with no line at `warn`. FN-S0's bar (G0):
the count, and the cause or "not reproduced in N".

## The run

| | |
|---|---|
| Engine | KDS Release, `kds_server` built at `a25bdd434`, a copy under `~/bench-runs/fn/bin` (sha256 `aebaa33cfb339ac6…`); it carries FN-Q2 (a)'s `warn` line |
| Client | `eqbench` built from `05a3e8c84`'s `tools/eqbench` (sha256 `d0d1921a599a9cb9…`), before FN-S1's change |
| Cell | the baseline's A8: `cores = 8` on CPUs 0 to 7, `durability = group`, `log_level = warn`, `buffer_pool_frames = 262144`, every other key at its default; `eqbench --scenario s5 --seed 1 --set terminals=16 warehouses=8 seconds=40 alone=50 warmup=10` on CPUs 16 to 23; a fresh data file an iteration, on xfs (`~/bench-runs/fn/s0`) |
| Loop | `archive/fn/s0/s0-loop.sh`, 12 iterations, under a 60 s watchdog (`watch.sh`); the watchdog relaunched the driver once, at the start, because the run directory did not exist yet - no iteration was lost |
| Host | the shared workstation: load average 1.25 at the first iteration; a PostgreSQL 17, a SQL Server and an Oracle container and three other KDS servers were up throughout, none on this cell's port (15811) |
| Sender recording | the server's own line: a signal's sender is read from the signalfd's `siginfo`. No audit rule on `kill` and `tgkill` - `auditctl` needs root, which the session did not have |
| Cut to fit the 20-minute stage budget | the loop ran 14 minutes, which is 12 iterations; no more were run |

## Result

| iteration | ended (UTC) | cell s | eqbench rc | server alive when eqbench returned | stop lines before the cell's kill | mix tps | failed transactions | checks |
|---|---|---|---|---|---|---|---|---|
| 1 | 02:43:42 | 73 | 0 | yes | 0 | 2,723 | 0 | 5/5 |
| 2 | 02:44:48 | 65 | 0 | yes | 0 | 3,843 | 0 | 5/5 |
| 3 | 02:45:54 | 65 | 0 | yes | 0 | 4,286 | 0 | 5/5 |
| 4 | 02:46:59 | 64 | 0 | yes | 0 | 4,129 | 0 | 5/5 |
| 5 | 02:48:03 | 63 | 0 | yes | 0 | 3,844 | 0 | 5/5 |
| 6 | 02:49:08 | 65 | 0 | yes | 0 | 3,622 | 0 | 5/5 |
| 7 | 02:50:19 | 70 | 0 | yes | 0 | 3,968 | 0 | 5/5 |
| 8 | 02:51:23 | 64 | 0 | yes | 0 | 3,960 | 0 | 5/5 |
| 9 | 02:52:27 | 63 | 0 | yes | 0 | 4,018 | 0 | 5/5 |
| 10 | 02:53:31 | 63 | 0 | yes | 0 | 3,899 | 0 | 5/5 |
| 11 | 02:54:36 | 65 | 0 | yes | 0 | 3,765 | 0 | 5/5 |
| 12 | 02:55:41 | 65 | 0 | yes | 0 | 4,334 | 0 | 5/5 |

**Not reproduced in 12.** The rates run from 2,723 to 4,334 tps (median
3,929, a spread of 41 % of the median, 18 % without the first iteration);
no percentile table, wait breakdown or delta is given, because nothing here
is a throughput claim and the per-iteration JSON was not kept.

**The new line named every stop the loop itself made.** Each iteration's
server log, after the cell's own `kill`, holds one line of this form
(iteration 1's, `archive/fn/s0/stopline-run1.txt`):

```
1796093022 WARN [expeditor] stopping on signal 15 from pid 1521143 uid 1000 [s0-loop.sh]; the shutdown sync and checkpoint follow
```

pid 1521143 is the loop driver, whose `kill` builtin sent it.

## What this says about the engine

A stop with no cause in the log was, before `a25bdd434`, something the
engine could not rule in or out: three of its four stop sites logged at
`Info` and the KWP `STOP` on core 0 logged nothing. With the line in place
a stop is attributable at any log level, and 12 clean iterations beside the
baseline's 2 clean and 1 stopped put the incidence of this cell at 1 in 15.
The reading that is left - a signal or a `STOP` from another process on the
shared host - is consistent with that incidence and is not shown. Every
later FN cell records `server_alive_at_return` and the stop lines
(`archive/fn/cell.sh`, `stopcheck`), so a recurrence in S2 to S4 names its
sender.
