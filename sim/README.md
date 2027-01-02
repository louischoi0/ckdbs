# `sim/` - the simulation harnesses

Two harnesses over the engine's own code on crashable in-memory devices
(`MemoryPageDevice`, `MemoryLogDevice`). Every random choice comes from one
seed; neither links a test framework.

## The one-core loop - `ckdbs-sim`

`instance.*`, `loop.*`, `workload.*`, `oracle.*`, `faults.*`, `integrity.*`,
`minimize.*`, `view_diff.*`, `sim_main.cpp`. One `CommandDispatcher` and one
session: a generated statement stream, crashed at a seed-chosen op, restarted
and reconciled against an oracle; torn and reordered power cuts, swept I/O
failures, paired runs with the advisory features on and off.
`scripts/sim.sh` runs its corpus; `tests/sim_loop_test.cpp` pins it.

The stream holds no statement that retires a deleted row; none exists.
**`--heap`** makes every relation a heap with a named `int64 PRIMARY KEY`,
gives every seed a lock table (a heap's slot release runs under one only),
deletes more, names deleted keys again, indexes `(v)` or `(v, name)`, and
reads a queue's oldest rows (`ORDER BY id LIMIT n`). One key at a time is hot:
read, deleted, named again and read by key and by `v`, mostly over again. The
slot release steps after every op, one in 4 or one in 12 by the seed, so a
tombstone can lose its index entries to a job that did not retire it. The verdict's
`slots_reused` counts rows placed where an earlier one was.

After each op that answered, the loop steps what core 0's tick steps
(`SimInstance::ReclaimStep`): the dropped-relation reclaim, the purge of
deleted heap keys' entries ahead of the slot release (runs of 1 or 3 keys by the
seed; the verdict's `head_entries_purged`), the heap slot release, the tombstone retire's driver (`heap-and-tuple.md` §4.1e; a seed
with a lock table only), the superseded values' release (`heap-and-tuple.md`
§3.4a; the same seeds, the stamps published as a reactor's iteration would)
with the emptied var-heap pages' set-back (§3.4b) and, where the seed runs one,
the unasked index purge. The rows the driver
retired are the verdict's `unasked_retired_rows`, the values released its
`owed_released`, the pages its `varheap_set_back`, and the
released slots filled again its `varheap_filled`, and those of them a superseded value handed over its `varheap_handed`.

**`--conversions`** adds `ALTER COLUMN v TYPE`, to `int32` or `int64` by the
seed, over tables made with `SPARE
3`; each one that answers is followed, fault-free, by a read of the whole
relation. The last line's `conversions` and `conversions_refused` count them.
Without it a seed's stream is what it was.

**`--vectors`** makes `name` a `vector(256)` in every relation, in the row in
the even-numbered ones and out of it in the odd, each name a vector its letters
derive. The ops are the ones the seed draws without it, less the reads ordered
by `name` and the indexes over it, which a vector refuses. With `--conversions`
`name` is converted too, to a `varchar` and back to a vector out of the row.

**`--warm`** puts `WARM`s between the ops (`docs/spec/page.md` §12.3), drawn
from a fork of their own over every relation the stream has named, dropped ones
among them. The instance then has a reactor of its own and a disk queue that
completes a read when the loop says so, a drawn number between two ops or
never, and its pool is emptied now and then so that a warm has pages to ask
for. A run fails if a warm answers anything but `WARM` or a refusal, or if a
turn of the reactor reads a page in place. With `--pair` the second instance
alone has them, so a warm that changed an answer would diverge the pair. The
last line's `warms`, `warm_keys_read`, `warm_pages`, `warm_pages_used` and
`warm_relation_drops` say what they met.

## The multi-core harness - `ckdbs-sim-mc`

`mc_instance.*`, `mc_loop.*`, `mc_main.cpp`
(`instructions/v3.6.0/workorder-ec-multi-core-crash-harness.md`).

**What it is.** N `CoreRuntime`s over one store, one WAL stream, one lock
table, one visibility state, one assertion registry and one checkpoint
gate - a server's arrangement above one core - **on one thread**. No core
has a thread (`CoreRuntime::Turn` is one scheduler iteration), the WAL
writer has none (`WalWriter::Threading::kManual`), and every clock is one
`ManualClock`. A seeded schedule picks, a step, one actor - a core's turn,
the writer's pass, or a client sending its next statement - and moves the
clock. At a seed-chosen step the devices are cut and the instance is
mounted, at the same core count or another; a second phase runs on the
mounted instance.

**The verdict.** The list-append history checker (`tests/bs/history.hpp`)
over every transaction of both phases; every row of a committed
transaction present, of an aborted one absent, of one whose `COMMIT` was in
flight all there or all gone (and a read of such a commit that the cut lost
is no G1a for a reader whose own `COMMIT` was never answered: a `group`
commit is published at its append, `docs/spec/txn.md` §1, EQ-R2); no
assertion group over its bound; and the
assertion registry agreeing with the table to the unit.

**A seed is a run**: the same seed, binary and configuration give the same
schedule, cut and verdict, in one process or two.

```
ckdbs-sim-mc --seed 1 --seeds 1000 --twice --quiet        # two cores, every seed run twice
ckdbs-sim-mc --seed 1 --seeds 300 --cores 4 --sessions 8 --mount-cores 0
ckdbs-sim-mc --seed 1 --seeds 120 --cores 3 --sessions 6 --txns 8 --after-runs 2
ckdbs-sim-mc --seed 9 --cores 3 --sessions 6 --txns 8 \
             --after-runs 8 --checkpoint-us 3000 --holder-think 40
```

`--mode crash` (the default) cuts at a seed-chosen step, `--mode clean` never
cuts, and `--mode between-runs` is `--after-runs 1` where no count is given.
`--after-runs K` cuts where exactly K cadence checkpoint runs have
completed and every core has a transaction open. `--holder-think N` keeps
one transaction a core open and idle across runs. **`--churn`** adds
sessions that fill and empty blocks of one relation (whole or in an explicit
transaction, some rolled back) and create and drop relations, with the
unlinked leaves and dropped relations freed on core 0's tick, so a cut lands
among the frees that the durable redo start gates; the last line's
`bounded_landings`, `leaves_freed` and `relations_reclaimed` say what was
reached. **`--heap`** makes every relation a heap and adds sessions over TPC-C's
shapes: `ord` (keys deleted and named again, an index probe), `q` (a queue
read in key order and deleted from) and `cust` (updated by key under
contention, a three-column index probe). One `REPEATABLE READ READ ONLY`
transaction in four reads each relation by scan, by key and by index and
holds the three to one another; the verdict holds the relations to the
acknowledged transactions and, whole, to those cut in flight. The heap slot
release then runs on core 0's tick, one page a step, at every tick or one in
4, 16 or 64 by the seed; half the rounds stay on the session's hot key. The last line's
`slots_reused`, `keys_rebound`, `reads_compared` and `rows_delivered` say what was reached.
`--no-assertion` declares none, and only then does a run land on
the cores' bound (`docs/spec/wal.md` §3). One line a seed: verdict,
trace, what the run reached. **`--pool`** runs the log's device with its
body pool on (`docs/spec/wal.md` §4.1), at two cores and above as a mount
does: a retired segment's bytes lie under later segments, the last line's
`bodies_taken` counts the segments laid so, and a pooled pass that took
none exits 1 - at the default `--txns` a run retires no segment, so a
pooled pass names a larger one. `ckdbs-sim --pool` is the one-core
harness's switch, the device's mechanics only, for the backup and its
restore.

**A standby** (HA-AA-001, `sim/standby.hpp`). A one-core run with `--backup`
also lays a standby out from each backup, feeds it the segments the instance
archived after it, and starts it again after power losses at two device
operations the seed draws. Its pages are held to a mount's own analysis and
redo of the same log, and an instance booted on it to a crash mount's answers. The standby is then
promoted, and the promotion crashed at every operation of its last restart
point and at two of the mount that follows: what is left is a standby that
promotes again, or a volume whose crash mount gives the same answers.
`standbys_checked` and `standby_segments` say what was reached: at 0 segments
the standby only replayed the backup. At one core every checkpoint run names
every transaction and assertion, so what a run of another core leaves out is
`tests/standby_replay_test.cpp`'s, by `SimInstance::RunPeerCheckpoint`.

**Where it runs.** `tests/sim_mc_test.cpp` (five cells, in the suite);
`scripts/sim.sh` (20 seeds twice, and 8 seeds twice with `--pool` at two
cores and at four); `scripts/bs/nightly.sh`'s `mc-sim` and
`mc-sim-n` steps; `scripts/bs/mutants.sh` (three corpora a round).

**What it cannot produce, by construction.**

- An interleaving inside one turn: two threads in one latch's critical
  section. That is `tsan`'s and the two-core rig's.
- A lost wake: its reactors never block (`max_idle_block_ms = 0`), every
  turn polls every parked task, so a kick that never arrives costs nothing
  and shows nowhere.
- Core 0's tick: the unasked index purge, the plan capture writer, the
  transaction-id lead (the dropped-relation reclaim under `--churn` or
  `--heap` only, the heap slot release likewise).
  Core 0 is a `CoreRuntime` here and an `Expeditor` in a server.
- A torn page, a log cut scattered within its unsynced run, a second
  pending image a page.
