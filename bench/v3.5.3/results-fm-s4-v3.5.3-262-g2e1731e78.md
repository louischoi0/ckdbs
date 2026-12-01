# FM-S4: strings and keyed deletes - an insert by a string primary key grows about linearly with the keys sharing its first 32 bytes, a read by it barely; a DELETE by key reads level with an UPDATE by key

**Thesis.** On the opening commit's binary (`5bb512ce6`), driven from
`wf-fm` at `2e1731e78` (`v3.5.3-262-g2e1731e78`) plus this stage's two
cells, every figure a statement's own `sys.statement_stats` row (`cpu_us`
and `log_bytes` a call), the shapes of a cell interleaved on one server and
both arms pinned at each round's head: (1) **KG-441's insert stands**: a
btree whose primary key is one `varchar(64)` column (the hashed key form),
its keys sharing a 40-byte prefix, takes an insert **+434 us (A) and +481 us
(C) above the same table with distinct leading bytes at a run of 256 keys,
and +2,561 and +2,708 us at 2,048** (6 of 6 rounds at each size and arm):
eight times the run, 5.6 to 5.9 times the cost, about 1.3 to 1.9 us a key of
the run here. **A read by the whole key barely moves**: +31 us and -13 us at
256, +70 us and +19 us at 2,048 (5 of 6 rounds at 2,048, rounds 0.75 to 2.23)
- an autocommit read naming the whole key descends to its hashed home first
and reads the index only where the home does not answer (`heap-and-tuple.md`
§3.1c), which is the candidate for why, not checked. (2) **KG-321's DELETE
on its own**: by the tuple key it is 0.83 (A) and 1.05 (C) times the `UPDATE`
by the same key, and by a list of ten keys 2.03 and 2.16 times one point
`UPDATE` (6 of 6 rounds), about a quarter of a point `DELETE` a row.

| field | value |
|---|---|
| date executed | 2026-12-01 16:59:42-17:01:00 UTC |
| worktree, branch | `wf-fm` at `2e1731e78`, the two cells uncommitted at the run and committed with this file |
| binary | the opening commit's (FM-S0: `5bb512ce6` with the host's Android diff, `Release`, sha256 `2482280d...5666`) |
| arms | A, and C a byte copy of A; `cores = 1`; both arms pinned at each round's head, CPUs 2 and 3 swapped a round; shapes interleaved, their order reversed every other round; 0 blocks unsettled |
| work order | `instructions/v3.2.0/workorder-fm-costs-never-located.md` §4, FM-S4 |
| driver | `tools/fm_s0.py --rounds 6 --n 10000 --k 100 --n-str 256 --cells str_key,delete_key`, then `--n-str 2048 --cells str_key` |
| device | `$HOME/bench-runs/fm/s4/` (`/dev/block/dm-60`, f2fs) |
| host | as FM-S0: aarch64 under PRoot, 4 CPUs in the affinity, no `perf`, no PMU, no valgrind |
| PostgreSQL floor | not measured: no PostgreSQL on this host |
| raw | `archive/fm-s4-v3.5.3-262-g2e1731e78/s4_256.json`, `s4_2048.json` |

## 1. A string primary key (KG-441; `cpu_us` a call, 100 statements a block, 6 rounds)

`ts`: `k = 'p' x 40 || <8 digits>`; `td`: `k = <8 digits> || 'p' x 40`; the
same N rows each, `CREATE TABLE <t> (k varchar(64) PRIMARY KEY, w int64)
BTREE`. A read names a present key; an insert a new key of the same pattern.

| run (N) | shape | A: shared / distinct, median us | shared / distinct, A: [rounds], above 1 | C: shared / distinct, median us | shared / distinct, C | `log_bytes` floor: shared / distinct |
|---|---|---|---|---|---|---|
| 256 | read | 139.6 us / 115.6 us | 1.27 [0.96-1.57], 5 of 6 | 113.7 us / 124.0 us | 0.91 [0.70-1.75], 3 of 6 | 0 B / 0 B |
| 256 | insert | 617.3 us / 144.1 us | 4.16 [3.15-5.34], 6 of 6 | 662.4 us / 133.7 us | 4.72 [3.17-6.27], 6 of 6 | 1,340.2 B / 1,340.7 B |
| 2,048 | read | 192.1 us / 121.8 us | 1.52 [0.77-2.23], 5 of 6 | 132.9 us / 110.5 us | 1.15 [0.75-1.45], 5 of 6 | 0 B / 0 B |
| 2,048 | insert | 2,752.2 us / 154.2 us | 17.5 [9.38-22.35], 6 of 6 | 2,859.5 us / 150.2 us | 19.3 [16.86-23.66], 6 of 6 | 605.0 B / 1,096.2 B |

The insert's excess, median of the per-round differences: 433.5 us and
480.9 us at 256, 2,561.4 us and 2,708.3 us at 2,048. The entry's own host read
0.66 us a key of the run on an insert (2.7 ms at 4,096) and 0.25 us on a read;
this host's insert is 1.3 to 1.9 us a key, and its read shows no per-key
figure. Read as the slope between the two sizes, the insert's excess is 1.19
(A) and 1.24 (C) us a key, 130 and 163 us left at no run, which is why eight
times the run is 5.6 to 5.9 times the excess; an insert block runs while its
own 100 keys join the run (N to N + 99), the same at either size, so the slope
carries none of it. Null, C against A: -18.5 % and -30.8 % on the shared-prefix
read (256, 2,048), -7.2 % to +7.3 % on the other three shapes; the read's
differences above sit inside that null. The insert's `log_bytes` floor at 2,048 differs by kind (605.0 B
against 1,096.2 B) where at 256 it does not; not explained, not chased.

## 2. A DELETE by key, on its own (KG-321; `cpu_us` a call, 10,000 rows, 6 rounds)

| shape | A: median [rounds] | C: median [rounds] | against the point UPDATE: A, C (above 1) | `log_bytes` floor |
|---|---|---|---|---|
| `UPDATE ... SET w = <i> WHERE id = <k>` (100) | 118.0 us [93.9-188.4] | 103.2 us [94.3-132.6] | - | 264.6 B |
| `DELETE ... WHERE id = <k>` (100) | 104.0 us [75.4-152.0] | 101.1 us [84.3-190.6] | 0.83 (2 of 6), 1.05 (4 of 6) | 192.0 B |
| `DELETE ... WHERE id IN (<ten keys>)` (50) | 270.1 us [184.4-335.1] | 239.8 us [184.9-410.8] | 2.03 (6 of 6), 2.16 (6 of 6) | 1,346.2 B |

Null, C against A: -12.6 % on the `UPDATE`, -2.7 % on the point `DELETE`,
-11.2 % on the list. KG-321 named a `DELETE` by key or by list as unmeasured
apart from the `INSERT` that fed it; this is it on its own, at one core. A
Cabin set, a set on a join's inner step and `cores` above 1, the entry's other
gaps, were not run.

## 3. Waits

None collected: both cells are paired, and the driver gives a paired cell no
sampled last run (FM-S3 §5). A gap against `bench/README.md`'s rule, named.

## 4. What was cut

- KG-048 (a cabined join after DQ) and KG-362 (every core's open-DDL
  resolution during an online build): the first a delta between commits, the
  second a two-core rig with a build running on one core and statements timed
  on the other; neither built.
- KG-182: the costs BU's close measured and left are a list of designs (a
  layer statement holding its rows, copying a row per stage, a linear `IN
  (subquery)` probe), with no figure to re-take; no cell named.
- KG-167: FM-S0's reading stands (n^1.93).
- Time: 1 min 18 s of runs and about 1 min of smoke runs, no build.
