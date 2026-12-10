# With no fault injected, a `READ ONLY` `REPEATABLE READ` transaction's tuple key read returns no row where the oracle holds one

**What is wrong.** `ckdbs-sim` seed `1000000015779` under profile
`colliding`, with no fault injected and no crash (`--mode clean --faults
none`), fails its oracle in iteration 1:

```
seed=1000000015779 iteration=1: op 1121 [SELECT id, v, name FROM t0 WHERE id = 1]:
  expected 1 row(s), got 0
```

`t0` is a heap with a declared `int64 PRIMARY KEY` (`CREATE TABLE t0 (id
int64 PRIMARY KEY, v int64, name varchar) SPARE 1 HEAP`). The oracle
expects the row keyed 1 and the engine returns none. The run had
injected no fault. Nothing between the statements that wrote the row and
the read is a crash or a reboot. The checkpoints the run took all
reported `ok`.

In the minimizer's reduced case the failing read is op 372. Ops 367 to
372 are, in order:

```
COMMIT
DELETE FROM t0 WHERE v = 1                         -- autocommit
INSERT INTO t0 (v, name) VALUES (2, '...')         -- autocommit
INSERT INTO t0 (id, v, name) VALUES (1, 0, '...')  -- autocommit, a named key 1
BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY
SELECT id, v, name FROM t0 WHERE id = 1            -- expected 1 row, got 0
```

So the read is the first statement of a `READ ONLY` `REPEATABLE READ`
transaction, right after an autocommit named `INSERT` of key 1. Earlier
in the case, key 1 was named by `INSERT` more than once (first at op 27)
and rows were deleted by `v`. The engine's answer to op 370's insert
matched the oracle's, or the sim would have failed there. Whether that
answer was a placement or `AlreadyExists`, so whether the row the oracle
expects is that insert's or an older one, is **not established**. Nor is
which row `DELETE ... WHERE v = 1` removed, or whether a `READ WRITE` or
autocommit read at the same point answers 1 row.

`txn.md` §1 makes every reader a commit-LSN snapshot over the instance
read view. A `READ ONLY` transaction's view is taken at its `BEGIN`, after
every statement above has committed. So unless the oracle is wrong about
key 1, this is a read that misses a committed row.

**Verified at** `v3.7.0` (`a0892a26e`), on the Termux (Android, aarch64)
host running `scripts/bs/sim-forever.sh`, with the local portability patch
`mc-crash-run-reads-an-aborted-append.md` describes. Nothing in that patch
touches the executor, MVCC or the heap. It failed once in 878 rounds
(7,024 one-core seeds, each in 27 cells) on `v3.7.0`, and in none of the
1,240 rounds on `v3.6.10`. The same seed passes under profiles `uniform`
and `zipfian`, whose histories differ. Not yet run on `v3.7.1`
(`97bcd6975`), which sim-forever runs from 2026-12-10, nor on an x86-64
Linux host.

**Smallest reproduction known.** It is deterministic.

```
ckdbs-sim --seed 1000000015779 --ops 1500 --iterations 2 --mode clean \
          --profile colliding --faults none --fault-rate 40
```

The minimizer reduced iteration 1 from 1,500 ops to 406 in 400 replays.
`--replay` of the reduced case fails at op 372 with the same line, under
toggles `waystone/-/access/-`. The 406 ops keep five relations, one
`CREATE INDEX`, one assertion, 17 explicit transactions, `PURGE INDEX`,
`ALTER TABLE ... ADD COLUMN` and keyed moves, so it is not yet small
enough to read by eye. The case file is
`~/sim-forever/failures/20261210T014432Z-seed-1000000015779_mode-clean_faults-none_profile-colliding/case.sim`
on that host. It is not committed, and the seed reproduces it.

**What it costs.** A quiet wrong answer: a read in a fresh snapshot does
not return a committed row. `[quiet-wrong]` until the cause is known.

**Fix.** Not known. The first steps: shrink the case further by hand
around ops 300 to 372 and `t0` alone; run the same read at the same point
as autocommit and as `READ WRITE` to tell the view from the access arm;
and read what the heap holds for key 1 (its Keystone index entries and
the slots they name, live and delete-marked).
