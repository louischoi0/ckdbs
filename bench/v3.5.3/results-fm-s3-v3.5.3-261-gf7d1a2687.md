# FM-S3: writes - on DN's own twin, interleaved, a heap's one-row INSERT costs 25-39 % more than the btree's and logs 276 bytes more; two sessions racing one unique key at two cores lose no increment and keep one insert of each value

**Thesis.** On the opening commit's binary (`5bb512ce6`), driven from
`wf-fm` at `f7d1a2687` (`v3.5.3-261-gf7d1a2687`) plus this stage's cells,
every figure a statement's own `sys.statement_stats` row (`cpu_us` and
`log_bytes` a call), every pair of shapes interleaved on one server in one
round. **The verdicts rest on the second run (`s3b.json`, §0)**, taken after
the review fixed the driver's pinning; the first run (`s3.json`, §1-§4) is
kept and agrees in every direction. (1) **KG-395 reproduces on the twin DN
measured** - `tb` BTREE and `th` HEAP with `id` its PRIMARY KEY, both with an
index on `v`, the same 1,000 rows, named fresh keys - **a heap INSERT is +25 %
on A and +39 % on C, 8 of 8 rounds on each** (the first run: +29 %, +34 %),
twice DN's +15 % in proportion: the sign reproduces, the size does not. It
**logs 839.8 bytes a row against 563.1** (+276 bytes: the Keystone index's
entry, which DN's close already named; no counter places the CPU). The key
read through the Keystone index is +4 % and +9 % (6 and 5 of 8 rounds), the
UPDATE by key +10 % and +12 % (5 and 7 of 8): inside their rounds' spread;
DN's close read +5-10 % and +4 %. (2) **A walked `UPDATE` that matches no row
costs 1.98 and 2.57 times the `SELECT` walk of the same `WHERE`, 8 of 8 rounds
on each** (the first run: 1.44 and 1.65) - DT-S0's 2.7 times stands - and logs
64 bytes a statement, a begin and an end record and no leaf image: KG-090's
second item keeps its time half, cause not located. (3) **At `cores = 2`, two
sessions racing one unique key keep every committed increment and exactly
one insert of each value**: over 8 rounds of 300 statement pairs a session,
4,720 committed increments and the row's `w` 4,720 (the first run: 4,704 and
4,704); 80 increments refused `TxnConflict`, retryable and not retried;
2,400 values inserted of 4,800 attempts, the rest refused `AlreadyExists`.
(4) KG-175's upsert against a point UPDATE shows no direction (0.93 on A,
1.12 on C; the first run 1.05 and 0.91).

## 0. The second run, with both arms pinned at each round's start (`s3b.json`, 2026-12-01 16:56:47-16:58:08 UTC)

| cell: shape pair | A: ratio [rounds], above 1 | C: ratio [rounds], above 1 | C - A null on the two shapes |
|---|---|---|---|
| heap INSERT / btree INSERT | 1.25 [1.12-1.50], 8 of 8 | 1.39 [1.13-1.68], 8 of 8 | +9.0 %, +3.3 % |
| heap key read / btree key read | 1.04 [0.95-1.73], 6 of 8 | 1.09 [0.80-1.67], 5 of 8 | -3.4 %, -1.0 % |
| heap UPDATE by key / btree's | 1.10 [0.77-1.35], 5 of 8 | 1.12 [0.89-2.05], 7 of 8 | +20.6 %, +7.8 % |
| walked UPDATE, no match / SELECT walk | 1.98 [1.41-3.27], 8 of 8 | 2.57 [1.60-3.78], 8 of 8 | +3.5 %, -15.9 % |
| upsert / point UPDATE | 0.93 [0.88-1.14], 3 of 8 | 1.12 [0.86-1.29], 6 of 8 | +4.7 %, -8.7 % |

Medians in us, A / C: btree INSERT 106.8 / 110.4, heap INSERT 136.6 / 148.9,
btree key read 124.0 / 122.8, heap key read 133.0 / 128.5, btree UPDATE
118.0 / 127.2, heap UPDATE 116.6 / 140.6; SELECT walk 8,563.5 / 7,203.5,
walked UPDATE 21,522.5 / 22,270.7; upsert 128.5 / 134.5, point UPDATE 134.3 /
122.6. `log_bytes` floors as in the first run (563.1 / 839.8 / 248.3 / 264.3
and 264.6 / 64 B). Race: 4,720 committed increments, `w` 4,720, 80 refused
`TxnConflict`, 2,400 inserts standing. 0 blocks unsettled. The sections below
are the first run.

| field | value |
|---|---|
| date executed | 2026-12-01 16:48:21-16:49:43 UTC |
| worktree, branch | `wf-fm` at `f7d1a2687`, the driver's S3 cells and the delta-read `shape_cost` uncommitted at the run and committed with this file |
| binary | the opening commit's (FM-S0: `5bb512ce6` with the host's Android diff, `Release`, sha256 `2482280d...5666`) |
| arms | A, and C a byte copy of A; `cores = 1` (the race: one server of A's binary at `cores = 2`, reactors on CPUs 2 and 3); arms alternated and swapped between CPUs 2 and 3 a round; the shapes of a cell interleaved, their order reversed every other round; every block after a settle (0 blocks at its limit). **Defect in this run, fixed in the driver after it**: `paired()` pinned each arm only as its turn came, so from round 1 on the round's first arm ran on the CPU the idle other arm was still pinned to, its idle burn (FM-S1: 81-94 ms a second) able to preempt it inside the blocks and so inside `cpu_us`. Every shape of one arm and round shared that condition, so the within-round ratios were less exposed than the medians in us and the C-against-A null; the four cells were run again with the fix (§0) |
| work order | `instructions/v3.6.0/workorder-fm-costs-never-located.md` §4, FM-S3 |
| driver | `tools/fm_s0.py --rounds 8 --n 10000 --n-row 30000 --n-twin 1000 --k 200 --k-race 300 --cells heap_twin,walk_nomatch,onconflict,ukey_race` |
| device | `$HOME/bench-runs/fm/s3/` (`/dev/block/dm-60`, f2fs) |
| host | as FM-S0: aarch64 under PRoot, 4 CPUs in the affinity, no `perf`, no PMU, no valgrind |
| PostgreSQL floor | not measured: no PostgreSQL on this host |
| raw | `archive/fm-s3-v3.5.3-261-gf7d1a2687/s3.json` (the first run), `s3b.json` (the second, §0) |

## 1. The heap against its btree twin (KG-395; `cpu_us` a call, 200 statements a block, 8 rounds)

| shape | A: btree / heap, median us | heap / btree, A: median [rounds], rounds above 1 | C: btree / heap, median us | heap / btree, C | `log_bytes` a call, floor: btree / heap |
|---|---|---|---|---|---|
| INSERT, named key | 116.3 us / 142.9 us | 1.29 [1.09-1.38], 8 of 8 | 111.2 us / 143.2 us | 1.34 [0.95-1.79], 7 of 8 | 563.1 B / 839.8 B |
| key read | 112.3 us / 128.4 us | 1.12 [0.78-1.19], 7 of 8 | 123.0 us / 139.8 us | 1.16 [0.98-1.91], 7 of 8 | 0 B / 0 B |
| UPDATE by key | 128.3 us / 140.0 us | 1.08 [0.95-1.26], 5 of 8 | 126.6 us / 129.0 us | 1.06 [0.82-1.53], 5 of 8 | 248.3 B / 248.3 B |

Null, C against A on one relation: -7.9 % to +9.5 % on the six shapes (the
heap UPDATE's -7.9 % the widest).
`log_bytes` is each shape's floor, its lowest round (the INSERT 563.1 B
against 839.8 B, the UPDATE 248.3 B on both). Above the floor, 13 to 146
bytes a call more fell on the arm that ran first in its round - A in rounds
2, 4 and 6, C in rounds 1, 3, 5 and 7 - on the blocks it ran later in the
round, on both relation kinds and not the same amount on both (A's round 6:
the btree UPDATE +146 B, the heap's +84 B; A's heap INSERT +33 B in rounds
2, 4 and 6 where its btree INSERT has none); a page image taken where a
checkpoint fell inside the round is the candidate, not checked. The heap
INSERT's extra 276 bytes a row at the floor is consistent with what DN's
close named as KG-395's cost: an INSERT on a heap writes one more logged
entry, its Keystone index's. That places nothing DN had not; what it costs
in CPU beyond that record is not separated.

## 2. A walked UPDATE that matches no row (KG-090; `cpu_us` a call, 30,000 rows, 3 statements a block)

| arm | `SELECT * ... WHERE w < 0`: median [rounds] | `UPDATE ... SET g = 1 WHERE w < 0`: median [rounds] | UPDATE / SELECT: median [rounds], rounds above 1 | `log_bytes` a call: SELECT / UPDATE |
|---|---|---|---|---|
| A | 10,025.8 us [5,214.3-14,891.3] | 17,922.7 us [12,642.3-24,560.7] | 1.44 [1.05-4.71], 8 of 8 | 0 B / 64 B |
| C | 14,674.7 us [7,102.7-17,990.0] | 16,997.0 us [14,226.0-26,085.0] | 1.65 [0.97-2.08], 7 of 8 | 0 B / 64 B |

The 64 bytes are two header-only records of 32 bytes
(`wal/record.hpp`, `kRecordHeaderSize`): the statement's `TXN_BEGIN` and its
end record; no leaf was imaged. Which end the byte count cannot say. By the
code as read (not observed), it is a `TXN_COMMIT`, not `txn.md` §1's EQ end:
a walked write asks its relation's `IX` before every pause (`sched.md` §3)
and this walk of about 200 leaves pauses, and `Transaction::wrote_nothing()`
is false for a transaction holding any mode above `IS`/`S`
(`txn/manager.hpp`, `LockHoldings::HoldsOnlyReadModes`); at this rig's
`relaxed` durability no sync is waited for either way. The walk's time over
the read is **not located**: `sched.md` §3 has a write walk look at each leaf
under a shared hold and take none for writing where no row qualifies, so it
is not leaf images or write fetches; the candidates, none separated, are
`WriteWalk::Qualify` judging every row where the scan kernel rejects on the
cell's bytes, the pauses (each resume parses and compiles the statement
again and asks the `IX`), and the commit. The entry's 2.7 times was 128,960
pages at `6e43ec8c0` and this is 30,000 rows at `5bb512ce6`, so the two
ratios are not one figure.

## 3. Two sessions racing one unique key (KG-442; `cores = 2`)

`ur (id, u, w)` with `CREATE UNIQUE INDEX` on `u`, one row `u = 1`. Each
round, two sessions at once, 300 times each: `UPDATE ur SET w = w + 1 WHERE u
= 1` (the write by a unique key named whole), then an `INSERT` of a value of
`u` the other session inserts in the same step. Autocommit; refusals counted,
not retried.

| round | increments committed | refused `TxnConflict` | `w` after (cumulative) | inserts standing / refused `AlreadyExists` |
|---|---|---|---|---|
| 0 | 594 | 6 | 594 | 300 / 300 |
| 1 | 582 | 18 | 1,176 | 300 / 300 |
| 2 | 586 | 14 | 1,762 | 300 / 300 |
| 3 | 587 | 13 | 2,349 | 300 / 300 |
| 4 | 579 | 21 | 2,928 | 300 / 300 |
| 5 | 597 | 3 | 3,525 | 300 / 300 |
| 6 | 600 | 0 | 4,125 | 300 / 300 |
| 7 | 579 | 21 | 4,704 | 300 / 300 |

Every committed increment is in the row (each round's growth of `w` equals
its committed count) and no value of `u` was inserted twice. A refused
increment is most likely the autocommit refusal `txn.md` §5 keeps for a
session's first four such losses in a row - the row's writer committed after
the statement's view - the fifth run again once; the driver kept only the
code (`TxnConflict`, category 10), not the message, so the class is not
confirmed. None was retried here, so none is in the row. The insert pairs
share a step index, not a moment: one session may be ahead of the other, so
`AlreadyExists` shows the unique check, not that both inserts were
concurrent. Which core each session ran on was not recorded: the two
sessions may have shared one, and a race across two cores in every round is
not shown. The race server's reactors were on CPUs 2 and 3, shared with the
two idle arms pinned there.

## 4. The upsert against a point UPDATE (KG-175; `cpu_us` a call, 200 statements, 10,000 rows)

| arm | `INSERT ... ON CONFLICT (id) DO UPDATE SET w = <i>` | `UPDATE ... SET w = <i> WHERE id = <k>` | upsert / update: median [rounds], rounds above 1 |
|---|---|---|---|
| A | 137.9 us [111.2-149.1] | 126.4 us [91.2-146.2] | 1.05 [0.83-1.48], 5 of 8 |
| C | 122.1 us [88.7-162.5] | 131.1 us [99.9-206.7] | 0.91 [0.67-1.19], 2 of 8 |

No direction; both log 264.6 bytes a call. The entry's 5 us a row is inside
these rounds' spread.

## 5. Waits

None collected: the four cells are paired or raced, and the driver gives a
special cell no sampled last run (as FM-S1's `join_restart`). This file
carries no `Waits (last run)` section for that reason; it is a gap against
`bench/README.md`'s rule, named rather than filled.

## 6. What was cut

- KG-140, KG-174, KG-247, KG-435, KG-436: deltas between commits; no older
  binary built (FM-S0 §5).
- KG-330 (a pause every 64 descents in an indexed write on DU's and DT's
  joined tree): it needs a paused, resumed keyed write rig; not built.
- KG-090's first and third items: a p99 beside 2,000 point `UPDATE`s a second
  needs a second load at a rate this host gives no stable base for; a pool a
  quarter of its relation needs the memory limit DT-S0's cell ran under.
- Time: 1 min 22 s of the run, about 4 min of smoke runs, no build - inside
  the stage's 25 minutes.
