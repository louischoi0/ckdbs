# A `SELECT` pinned to `SCAN` ran 120.6 s beside three writers, until its client gave up

Registered as `KG-551` on the operator's word of 2026-12-31. **The cause is unverified, and so is
whether the engine or the host is at fault.**

**What is wrong.** In one run of a review's harness, one statement of one session did not return within
the client's 120 s timeout. The server's log has it still in the server when the client left:

    SELECT id, i32, b, d, c FROM w WHERE i32 <= -2147483648 AND id < 7050 AND s = 'a'
    PLAN STRICT (ACCESS w SCAN)   -> ERR cancelled by request in 120604931us

It began about 02:51:56 UTC and was cancelled at 02:53:57. The server stayed up, the writers went on
through those two minutes, and it stopped cleanly afterwards. The relation was loaded with 20,000 rows and
grew as the writers inserted; other `SCAN`s of the same run returned, and no more is known of their times,
since only refused statements are logged.

**Verified at** `794d4fe1d` on `wf-plan-ag-001`, a Release build, by the review of PLAN-AG-001-S4,
2026-12-31. It ran once, in one run of six. The statement is pinned to a walk and uses none of that stage's
code (`INDEX (SKIP)`), though other sessions of the run did. Whether an earlier build does it was not tried.

**The run.** `diff.py`, seed 3, `BTREE`, 20,000 rows, 90 s, `cores = 4`: `buffer_pool_frames = 16384`,
`durability = relaxed`, `index_purge_driver = on`, 32 indexes on the relation. Beside each other: three
writers, one session of `PURGE INDEX`, and four readers in `REPEATABLE READ`, two of them under
`SET PRIORITY ANALYTIC`; which of the four stalled is not known.

**Evidence.** `bench/v3.7.10/archive/plan-ag-001-s4-stall/`: the run's `kdb.log.xz` (16 MB unpacked), its
`k.conf` and `out`, the harness (`diff.py`), the driver script and the runs' output (`runs.sh`, `runs.log`).
On the host, `~/bench-runs/plan-ag-001-s4/review/run-3-BTREE/` also keeps the data file and the log
segments. The binary of that run was not kept: `review/build/` was built again after it.

**How to run it again.** Not reduced; one run in six is all the incidence there is.

    # Release build of 794d4fe1d; a source tree of it at ~/bench-runs/plan-ag-001-s4/review/src
    python3 diff.py <kds_server> 3 BTREE 20000 90 4

**Change `W` in the script first**: it deletes `run-<seed>-<form>` before it starts, which is the evidence
above. A seed fixes the statements each session draws and not how they interleave.

**The one attempt that did not show it says little.** `scanonly.py` pins every read to `SCAN`; it was run once,
with seed 31 and a pool of 4,096 frames, a quarter of the first run's, and the server stopped itself
after about 84 s on the no-refuse window's own stop (BE-Q11, `scanonly-out`), before its readers were done.

**Candidates, each unverified.** A park that nothing woke; a slice's yield never taken up again; a walk that
kept being overtaken by the leaves the inserts made; version chains grown long under the readers' views;
the host. What would tell them apart is `sys.ash` and `sys.wait_stats` read from another session while the
statement stands, and the counts of its pages, which the run did not collect.

**What it costs.** A slow answer, two minutes and no reply, with nothing at `warn` until the client left. No
wrong answer was seen: the run's 6,868 comparisons agreed. `txn_lifetime_ceiling_ms` (60 s) did not end the
statement inside its transaction; whether it should have was not read.
