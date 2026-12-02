### GF-S1 landed 2026-12-03

[opened] GF-S1 taken up on `wf-gf` at `0f75f372b` in workflow mode under
auto gate (runner run 1796223605364), by merging `origin/dev`
(`0b2ee1308`, GE closed narrow) at `8a5b2fb88`
(`v3.6.2-33-g8a5b2fb88`): GF's rows of `instructions/milestones.md` and
`instructions/v3.2.0/index.md` kept from `wf-gf`, GE's from `dev`.

[benchmark] One pass of 18 cells of the 22 planned, 2026-12-03 00:07 to
00:30 (KST): `bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`,
its cells, launchers, the rules written before the cells (`plan.md`) and
the spikes' diff in `bench/v3.6.2/archive/gf/s1/`. A is the base at
`8a5b2fb88`; the spikes are one binary on `gf-s1-spikes` at `36c60e45c`,
not merged and not pushed (GF-R9). **No build input changed on `wf-gf`.**
Overhead not measured; measured at the milestone's close.

What it found, each in the results file's "What was found":

- [measured] **P (an `fdatasync` after each 1 MiB of the body) took
  nothing off the two spans in four cells**: 3.9 % and 5.3 % against A's
  mean at 4 and 8 cores, and it is under a group's lowest A run only at
  one core, by 4.6 %. The syncs of 262 ms and over went from 6 to 10 a
  window to 0 to 2; a body's build took 0.25 to 3.2 s against 0.23 to
  0.87 s. H3: not determined by the rule (standing at 8 cores; at 4 the
  A/A spread is 156 %).
- [measured] **H1 is not determined** by the rules written before the
  pass - the arm's one-core rate, 1,913 tps against A's 2,299 and 2,690,
  is inside the 17.0 % spread by 0.2 points, and both "-w" cells are void
  by the plan's own test (8 and 22 inline syncs, not 0) - and refuted by
  §3's rule read alone (the arm-w 19.3 % under A's lowest), on one run.
  The plan's void test was wrong as written: the counter counts every
  owner-side sync. The arm's cell showed its whole signature with 26 of
  38,505 syncs inline.
- [measured] **At 4 and 8 cores the arm's spans are 64 to 79 % under each
  group's lowest A and its rate is inside the A/A spread**, with 531 to
  2,191 µs of flushes waited out a commit against 1 to 2 µs (KG-511) and
  server CPU an operation at 2.3 to 4.3 times A's. GE-S3's archive, read
  now: its 8-core arm cells waited out 192 and 0.8 µs and ran 56 % over
  A.
- [measured] H2: `strict` inside a band that shows only a move past
  60 %; `relaxed` cut. Not determined.
- [measured] GF-Q4: a step of `wal_segments_removed` a second held 1 to 3
  segments (47 steps, 10 cells), against 5 to 12 rolls a window.
- [error] **The pass did not meet GF-R8**: the device was probed and
  waited for before each group, not before every cell, and the 4-core A/A
  spread is 91 % of the rate and 156 % of the spans. The two waits it did
  make (165 s and 82 s) are what cut `relaxed`.
- [hypothesis] H1b (§5a): at one core the arm's cost is the hand-off to
  the writer's thread on the reactor's CPU; GF-S2 measures it.
- [implemented] KG-512 entered in `docs/inflight/known-gaps.md` and its
  register: GF-S0's fresh data file on a used log directory.

**Cut**: the `relaxed` group (four cells, by the time gate); P's
`sync_file_range` form; a second run of each arm; the body with no data
write.

**What the plan takes from it** (§5a, "Recorded at GF-S1"): P is not
built; nothing of FA-S4 is changed; GF-S2 keeps its proof and gains the
one-core measurement (H1b); R is not proposed for building while the
one-core fall has no cause; CLA recommends GF-Q7 (b).

**Suite**: not executed in this stage. No build input differs from
`a20f3c1cc` (`git diff a20f3c1cc 8a5b2fb88` outside `docs/`, `bench/`,
`instructions/` is empty), where GE's closing run read 5,852 of 5,852
(GE's order, its Stage log at GE-S6); the stage itself changes documents
and `bench/` only.

**Time**: 1,419 s of the stage's 1,500 - the pool 8.8 s, A's build 38 s,
the spikes' build 9 s, the smoke starts 7 s, the pass 1,356 s; waited 0 s
for the lock. The milestone: about 23.8 of its 80 minutes.

**Review** (`critics-developer`, the uncommitted stage against the tree
at `8a5b2fb88`; report only; every table regenerated from the archive
and found identical, a sample of cells recomputed from the raw files, the
spikes' diff read against `manager.cpp`). **Applied**: H1 restated from
"refuted" to "not determined by `plan.md`'s rules, refuted by §3 read
alone", with `s1_summ.py` made to apply the plan's void clause and the
bar table's one-core cell corrected (the arm's fall is inside the
spread here; the clause rests on GE-S3); GE-S3's flush wait-outs read
from its archive and set in the comparison, where the first draft said
they were not measured; "it is the flushes waited out" made "tracks",
with KG-511's line named as an extrapolation and its slope tried at 8
cores; the parked wait's fall (55 to 76 %) beside the two spans' (64 to
79 %); the steps of `wal_segments_removed` recounted (47 in 10 cells)
and said as steps, not reclaims; the wait before the 4-core group (165 s,
not 162 s); the CPU ratio's sentence; "no rate above A's" corrected to
"inside the A/A spread" (the 8-core arm is over both A runs by 1 %);
**GF-Q2 and GF-Q6 left unmarked** - each is conditional and its
condition did not hold, where the first draft marked both "(a)"; P's
`strict` cell read by the rule's band; the `getenv` count; the 16.4 to
262 ms class at 4 cores; `strict`'s band said as what it shows; GF-R7's
basis named as GE-S3; GF-S2's row in §6; the `Waits` table given its
units (`s1_waits.py`); `series()` made to refuse a missing key; the
index row shortened; H1b taken from the review's recommendation.
**Rejected in part**: keeping the probe-per-group caveat in the Stamp
only - it stays at the file's head, since it bounds every reading below
it, and in the device section, where the figures that show it are.

**Aspects**: correctness against the hard invariants - no engine source
changed on `wf-gf`; spec conformance - not applicable, nothing built;
crash and recovery - KG-512 entered from GF-S0's run, nothing run here,
and no spike binary's files were mounted by another binary (GF-R9);
concurrency - the one-core threads' table and the flush wait-out, read;
performance - the stage's subject; the doc trail - this entry, §5a, the
results file and its archive, `index.md`, `milestones.md`,
`known-gaps.md` and its register.
