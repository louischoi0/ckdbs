# A btree root-growth refusal reached a client's INSERT in a four-connection bulk load, one second in, with no sign of a re-run

**What is wrong.** Four KWP connections were loading a fresh 100-warehouse
OLTP-C database into a `cores = 8` server. One second into the load, one
connection's single-row `INSERT INTO oc_stock` was refused:

```
TXN_CONFLICT retryable=1 btree insert of key 1000017 would grow a level over page 159,
which is no longer the root: another core grew one over it after this core read it.
Nothing was written
```

That is `SecureParents`' grown-over refusal (`src/storage/btree/btree.cpp:625-631`
at `522fd8c4a`). The statement had written nothing, so it is the kind
BA-S14 re-runs inside the engine. `DispatchAsync`
(`src/server/command_dispatcher.cpp:1315`) and the blocking `Dispatch`
(`:1952`) both call `StructuralRerunDue`, and KG-057 records that since
BA-S14 such a refusal "no longer reaches the client". This one reached the
client, and `kds.log` timed the statement at **35 us**. A re-run that kept
being refused would loop until the statement's deadline
(`RerunAdmitted`), so 35 us reads as no re-run at all. That is an
inference from the time. The `contention_structural_reruns` tally was not read, so
it is not verified.

The client's loader does not retry refusals, so the load stopped there.
The other three connections went on to warehouse 100 before the client
reported the failure.

**Verified at** `522fd8c4a` (tag `v3.6.22`), reading the code. A
Release build of that tag was run, configured with
`-DKDS_WAL_SEGMENT_POOL=ON`, the tag's default. `git diff 522fd8c4a
origin/dev` (`14f83fc19`, `v3.6.22-3-g14f83fc19`) is empty for
`src/storage/btree/`, `src/server/command_dispatcher.cpp` and
`src/server/kwp_session.cpp`, so dev carries the same code. Seen once,
in the db-perf-archive harness's load for config KDS-0025, scenario C03,
on 2026-12-07. The refusal was at 21:29:27 KST (`kds.log` stamp
`1796646567`), one second after the load's first statement
(`1796646566`).

`kds.log` at `log_level = warn` holds 1,021 lines. It holds the setup's
nine `DROP TABLE` refusals, this one `[btree]` warning, and this one
`[query]` error. No other statement was refused during the 19 minutes
of the load.

**Smallest reproduction known.** Not reduced. The run was:

- Server `kds_server` v3.6.22 Release. Its `kds.conf`: `cores = 8`,
  `reactor_cpus = 0,1,2,3,4,5,6,7`, `buffer_pool_frames = 131072`,
  `durability = group`, `checkpoint_interval_ms = 15000`,
  `checkpoint_spread_percent = 50`, `checkpoint_backlog = datasync`,
  `checkpoint_publish = needed`, `inline_cell_width = 64`,
  `disk_queue = ring`, `pass_emptied_leaves = on`,
  `unlink_emptied_leaves = on`, `reclaim_skip_ids = 64`,
  `call_yields_to_durable_commit = on`, `latch_spin_us = 20`,
  `lock_wake = first`. The server ran under `taskset -c 0-7`.
- Client: db-perf-archive `harness/oltpc` (Rust, its KWP client copied
  from `tools/eqbench` at `0868f4032`), run as
  `oltpc load --engine kds --warehouses 100 --threads 4 --seed 1`.
  - One connection creates the nine tables, every one BTREE except
    `oc_history` (HEAP), and loads `oc_item`.
  - Then four connections each take the next warehouse number and load
    its rows. Each connection uses named prepared single-row
    `INSERT ... VALUES (?, ...)` statements (Parse once, then
    Bind/Execute per row), in explicit transactions of 1,000 rows
    (`BEGIN`, 1,000 executes, `COMMIT`).
  - `oc_stock`'s key is `w * 10^6 + i`, so the four connections append
    to four disjoint key ranges of one fresh tree at the same moment.
    Key 1000017 is warehouse 1, item 17: the very start of the load,
    while the tree's root was still being grown.
- The same client loading **one** warehouse never met it. All 22 such
  base loads completed: configs KDS-0013 to KDS-0026, their exploration
  variants included, all at `cores = 8` except KDS-0026 at `cores = 4`. With one
  warehouse, a single connection loads all of `oc_stock`, so no two
  connections grow one tree together.

A rig that should reach it: two or more sessions, each in an explicit
transaction, inserting ascending keys from disjoint ranges into one
freshly created BTREE table on different cores, while reading
`contention_structural_reruns` and `contention_refused_btree_secure` from
`sys.meta` (`Tally::kStructuralReruns`, `Tally::kRefusalBtreeSecure`;
`include/kds/base/contention.hpp`).

**What it costs.** A refusal, `retryable=1`, with nothing written. Not a
quiet wrong answer. But a bulk load through plain `INSERT` fails unless
the client retries. BA-S14 exists so that the client does not have to,
and the load is the case where a refusal is most likely: several
connections growing the roots of fresh trees at once.

**Candidates, each unverified.** The question is why `StructuralRerunDue`
did not re-run the statement.

1. **The note was cleared before the dispatcher asked.** `EndWrite` keeps
   the note only when `(may_park_ || reruns_structural_)` and the trail
   did not move (`command_dispatcher.cpp:19863-19867`). An execute
   reaching `EndWrite` with neither flag set (a path not under
   `MayParkScope` or `RerunScope`) would clear it, and the refusal would
   be answered as before BA-S14. The comment there names
   `ExecuteInsert` (the KWP load stream, `kwp_load_server.cpp:534`) as
   one caller that re-runs nothing. Whether a KWP extended-protocol
   Execute reaches the same kind of path was not traced.
2. **The re-run was not admitted.** `RerunAdmitted` refuses once a row
   has streamed (none can have, for an `INSERT`) or once the statement's
   deadline has passed. The deadline is set from
   `lock_wait_fault_net_ns_`, and its value in this configuration was not
   read.
3. **The statement was re-run and refused again** within 35 us, and the
   loop ended for a reason other than the deadline. This is the least
   consistent with the time.

Reading `contention_structural_reruns` across one such refusal separates candidate 3
from 1 and 2.

**The client side, for the record.** db-perf-archive's loader does not
retry a `Conflict`-class refusal (`harness/oltpc/src/oltpc.rs`,
`Loader::put`). Its measured transactions do retry. That gap is the
harness's, and it is tracked there, not here.

**The cause, read by BTREE-AC-001-S0** (worktree `wf-btree-ac-001` at
`91d6d77b4`, measured in a Debug build). Every `oc_stock` row spills:
its `varchar(24)` cells have a 21-byte capacity and the loader writes
24-byte words. The encode, which spills, runs before the descent, so each
spill is a trail entry written before `SecureParents` refuses. `EndWrite`
then sees the trail moved and clears the note, and the refusal is
answered. Candidates 1 and 2 above are both out. The rig
`tests/btree_ac_root_growth_rerun_rig_test.cpp` reproduces it in every
run: two cores growing one fresh tree with spilled rows met 25 secure
refusals in 10 runs, re-ran none and answered all 25. The same race with
inline rows met 29 and re-ran all 29. Reproduction now: that rig's
`TwoCoresGrowingOneFreshTreeWithSpilledRows`, or its forced cells
(`storage::ForceGrownOverForTest`). The pool re-run applies the same trail
test, so the same thing happens to it. The cure, for S1: release the
statement's spills before the re-run when they are the only entries it
wrote (order §4a, Q2; §8a).

**Owned by** BTREE-AC-001
(`instructions/v3.6.0/workorder-btree-ac-001-a-root-growth-refusal-answered-with-no-re-run.md`,
opened 2026-12-07, S0 landed). Its §1 reads further at `057d9e02a`: the
35 us above is one run's time, not the statement's, so it does not by
itself show "no re-run"; `kds.log`'s one `[btree]` and one `[query]` line
do, each being written once a refused run. That leaves candidate 3 out and
narrows candidate 1 to the note being false when `StructuralRerunDue` read
it (the trail moved before the refusal, or the note cleared across a
park), both unverified.
