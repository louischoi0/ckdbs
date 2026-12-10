# A multi-core crash run's history holds a read of an element an aborted transaction appended (G1a)

**What is wrong.** `ckdbs-sim-mc` seed `1000000008717` at 4 cores and 8
sessions fails its history check with a G1a anomaly, a read of an element
an aborted transaction appended (`tests/bs/history.hpp`):

```
seed 1000000008717 FAILED trace=8e8e91d5104e0891 steps=924 committed=20 aborted=16
  in_flight=2 crashed=1 open=8 cores_open=4 checkpoints=6 last_run_core=0 rotated=1
  mount_cores=4 : history G1a: T21 read 35 of aborted T8 on key 3
```

T21 read key 3's list holding element 35, which T8 appended, and T8's
outcome in the harness is `kAborted`. After the mount, key 3's final list
does not hold 35: the final-list form of G1a (`history.hpp`, the
`final list holds` check) did not fire. So the element a reader saw is one
recovery or rollback took out. `txn.md` §1 rules out G1a at both levels.

The harness marks a transaction `kAborted` in two places
(`sim/mc_loop.cpp`): after its own `ROLLBACK`, and at the crash, for a
transaction that was open and had not yet sent `COMMIT`. Which of the two
made T8 aborted, and whether T21's read was before or after the mount, is
**not established**. Unless it is a harness misclassification, both readings
are a dirty read:

- if T21 read before the crash, it read T8's append while T8 was undecided
  or after T8 rolled back;
- if T21 read after the mount, recovery had not yet removed a loser's append.

Until the event order is read off a trace, a harness defect (an outcome
recorded wrongly) is not ruled out.

**Verified at** `v3.6.10` (`6d7bdcfcc`), on a Termux (Android, aarch64)
host running `scripts/bs/sim-forever.sh` from the runner checkout. The
Release build there carries only a local portability patch: an Android API
level target, `libandroid-execinfo`, a `const_cast` `atomic_ref` load in
`page_latch.hpp`, `sched_setaffinity` for `pthread_setaffinity_np`, an
`RWF_NOWAIT` define, and `errno N` for `strerrorname_np`. None of it touches
the transaction, lock, WAL or sim code. Not yet run on `v3.6.11`, on
`v3.6.12` (`90716c791`); run on `v3.7.0` (`a0892a26e`), below. Not yet
run on `v3.7.1` (`97bcd6975`), which sim-forever runs from 2026-12-10, nor
on an x86-64 Linux host.

It was found in sim-forever's round for mc seeds `1000000008680..` (the
`--cores 4 --sessions 8 --twice` job, 40 seeds), 1 of 40 there. Across the
first 82 rounds on `v3.6.10` (19,188 runs: 656 one-core seeds, each in
27 mode x faults x profile cells plus `--pair` and `--view-diff`, and
6,560 multi-core seeds in two shapes), it is the only failure.

**More seeds, same anomaly.** By 2026-12-05 04:37 UTC sim-forever had run
432 rounds on `v3.6.10` (101,088 runs; 34,560 multi-core seeds, half in
each shape). Five multi-core seeds failed, every one with G1a and every
one in a run with a crash. Each fails again run alone, with the trace
below:

| seed | shape | trace | anomaly | committed / aborted / in flight | checkpoints |
|---|---|---|---|---|---|
| `1000000008717` | 4 cores, 8 sessions | `8e8e91d5104e0891` | T21 read 35 of aborted T8 on key 3 | 20 / 16 / 2 | 6 |
| `1000000019555` | 2 cores, 4 sessions | `50d4abe0f0209661` | T18 read 17 of aborted T12 on key 2 | 14 / 8 / 2 | 5 |
| `1000000025034` | 4 cores, 8 sessions | `ed359ff7c9469b8f` | T11 read 3 of aborted T15 on key 5 | 6 / 7 / 2 | 1 |
| `1000000034062` | 4 cores, 8 sessions | `235ea2859a7204b7` | T8 read 16 of aborted T3 on key 5 | 14 / 11 / 3 | 3 |
| `1000000037022` | 4 cores, 8 sessions | `1c1ee066ac6c6775` | T20 read 27 of aborted T30 on key 2 | 19 / 13 / 3 | 3 |

So the defect is not tied to 4 cores: `1000000019555` fails at 2 cores
and 4 sessions. About 1 multi-core seed in 7,000 fails.

**On `v3.7.0` too, and the whole count.** sim-forever ran `v3.6.10` to
2026-12-06 09:09 UTC and `v3.7.0` (`a0892a26e`) from 2026-12-09 14:04 to
2026-12-10 04:40 UTC, with the same portability patch:

| binary | rounds | multi-core seeds | G1a seeds |
|---|---|---|---|
| `v3.6.10` | 1,240 | 99,200 | 22 |
| `v3.7.0` | 878 | 70,240 | 13 |

That is about 1 seed in 4,500 on `v3.6.10` and 1 in 5,400 on `v3.7.0`,
a rate no different within a count this small. Every failing seed failed
with G1a and nothing else, every one in a run with a crash, 7 of the 35
at 2 cores and 4 sessions. The seeds beyond the table above (seed, shape,
anomaly, committed / aborted / in flight, checkpoints):

- `v3.6.10`: `1000000045034` 4x8, T7 read 2 of aborted T8 on key 1, 0/5/4, 0;
  `1000000046924` 4x8, 15/18/2, 2; `1000000047752` 4x8, 21/19/2, 4;
  `1000000051667` 4x8, 23/16/2, 3; `1000000052603` 4x8, 14/13/5, 2;
  `1000000053549` 2x4, 6/2/3, 1; `1000000054692` 4x8, 25/19/2, 6;
  `1000000056042` 4x8, 17/18/3, 4; `1000000068697` 4x8, 9/10/5, 2;
  `1000000073729` 4x8, 23/14/2, 2; `1000000083892` 4x8, 33/11/3, 5;
  `1000000087151` 2x4, 7/5/2, 2; `1000000091954` 2x4, T4 read 1 of
  aborted T1 on key 4, 0/1/3, 0; `1000000091976` 4x8, 14/13/5, 4;
  `1000000094522` 4x8, 19/13/3, 6; `1000000096542` 4x8, 6/9/3, 1;
  `1000000098525` 4x8, T4 read 1 of aborted T6 on key 4, 0/6/2, 0.
- `v3.7.0`: `1000000103601` 2x4, T2 read 1 of aborted T3 on key 5, 1/1/2, 0;
  `1000000109226` 2x4, 10/4/2, 3; `1000000113836` 4x8, 13/16/2, 5;
  `1000000116229` 4x8, 15/12/3, 4; `1000000124254` 2x4, 10/7/2, 3;
  `1000000132872` 4x8, 8/8/3, 1; `1000000135338` 4x8, 17/9/3, 3;
  `1000000143890` 4x8, 7/8/3, 4; `1000000149909` 4x8, 23/17/2, 6;
  `1000000154395` 4x8, 18/12/3, 5; `1000000154860` 4x8, 7/6/3, 1;
  `1000000155587` 4x8, 16/16/2, 6; `1000000162313` 4x8, 19/11/4, 4.

**The smallest seeds take the checkpoint and every commit out.** Four
seeds fail with no checkpoint run before the crash, and three of them
with no transaction committed at all. `1000000091954` (2 cores, 4
sessions) is 82 steps: T1 is the one aborted transaction, the other three
are in flight with `COMMIT` sent, and T4, one of those, read T1's element
1 on key 4. Run on the `v3.7.0` binary, `1000000091954` and
`1000000045034` fail with the traces they had on `v3.6.10`
(`dab765c401374601`, `b007b77047ae2b8e`). So neither a checkpoint nor a
committed writer is needed, and the change from `v3.6.10` to `v3.7.0`
did not touch the cause. The reader is not always committed either, so the
checker's G1a here is every reader, committed or not, reading an element
whose writer the harness recorded aborted.

**Smallest reproduction known.** `1000000091954` (82 steps, above):

```
ckdbs-sim-mc --seed 1000000091954 --seeds 1 --cores 2 --sessions 4
```

The first seed is deterministic too: three runs gave the same trace
`8e8e91d5104e0891`.

```
ckdbs-sim-mc --seed 1000000008717 --seeds 1 --cores 4 --sessions 8
```

It fails without `--twice` and with `--mount-cores 1`, `2` or `4`, same
trace each time. So the defect is fixed before the mount's core count can
matter. It does not fail with `--mode clean` or `--mode between-runs` (no
crash, trace `0340062afcb478f2`), nor with `--cores 2` or `--sessions 4`.
Those change the schedule, so for this seed they say nothing about the
cause; `1000000019555` above fails at 2 cores. The mc
harness has no minimizer, so this is not reduced further.

**What it costs.** A quiet wrong answer: a committed reader can act on a
value that never committed. Until the cause is known its reach is unknown,
so it ranks as `[quiet-wrong]`.

**Fix.** Not known. The first step is to dump a failing seed's
schedule (each session's statements and responses, the crash step, the
cut kind) and place T8's `ROLLBACK` or the crash, and T21's read, on it.
