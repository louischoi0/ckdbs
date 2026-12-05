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
`v3.6.12` (`90716c791`) or on `dev` at `2ad2b8c19`, whose `src/`,
`include/`, `sim/` and `tests/` differ from `v3.6.10` in 259 files. Not
yet run on an x86-64 Linux host.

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

**Smallest reproduction known.** It is deterministic: three runs gave the
same trace `8e8e91d5104e0891`.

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
