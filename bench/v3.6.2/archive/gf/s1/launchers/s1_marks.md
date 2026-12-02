Recorded at GF-S1 (2026-12-03), each **CLA's proposal, adopted under auto
gate (runner run 1796223605364)**, on `wf-gf` at `8a5b2fb88`; no word of
the operator's exists on any of them. The figures are
`bench/v3.6.2/results-gf-s1-one-core-strict-paced-body-v3.6.2-33-g8a5b2fb88.md`'s:
one pass, one run of each arm a group, the device probed before each
group and not before every cell.

- **GF-Q6: its condition did not arise, and P is not built.** GF-Q6 asks
  what follows "if P alone clears the bar". P as `fdatasync` after each
  1 MiB took 3.9 % and 5.3 % off the two spans at 4 and 8 cores against
  A's mean, under no group's lowest A run but the one-core group's (by
  4.6 %, inside its spread), so the bar's first clause fails for it. GF is
  not on the path "P is the form" (§6), and GF-Q6 keeps no mark.
  **Passed over**: running P's `sync_file_range` form before saying so -
  it was cut from the pass for time, and GE-S2's `syncbench` read it no
  better than the form run (0.6 s of syncs of 262 ms and over against
  0.4 s); that it would read as the run form did is `[assumed]`.
- **GF-Q2: its condition did not arise either, and nothing in GF changes
  FA-S4's policy.** GF-Q2 asks what follows "if H1 stands". H1 is **not
  determined** by the rules written before the pass - both "-w" cells are
  void by a test of the plan's that was wrong as written, and the arm's
  one-core fall, 16.8 % against A's lowest run, is inside the 17.0 %
  spread by 0.2 points - and refuted by §3 read alone, on one run of
  each. Beside the rules: the arm's one-core cell showed its whole
  signature (p50 1.9 times, `app.lock_wait` 8 times, `sched.run_queue`
  2.7 times A's) with 26 of its 38,505 syncs inline, so in this pass that
  signature did not need the inline sync; GE-S3's arm cells had 3,196 and
  7,632 inline, and this pass says nothing of them. KG-499 stands as
  written, and GF-Q2 keeps no mark. **Passed over**: (b) the policy in
  scope; an order of its own for the policy.
- **The plan re-formed on that reading** (`rule-workflow-mode.md`,
  "Hypothesis, verification, and the plan that follows").
  - **GF-R7 stands as a bar, on GE-S3's figures**: the arm's one-core
    rate fell 26 % there on two pairs, both arm runs under every A run of
    any pass; this pass's one run is inside its spread. **R is not
    proposed for building while that fall has no cause.**
  - **[hypothesis] H1b, for GF-S2's measurement** (the stage's review
    recommended it): at one core the arm's cost is the hand-off - every
    sync a wake-up of the writer's thread on the reactor's one CPU
    (KG-499): 77,020 timeslices of the writer in the arm's cell against
    8,372 to 10,451, for 38,505 syncs against 4,188 to 5,219. **Refuted
    if**, with the writer's thread on a CPU of its own in both arms
    (`bench/v3.6.2/archive/ge/cell.sh`'s mode `wcpu`), the arm's one-core
    rate is still under A's lowest run by more than that group's A/A
    spread. The runs an arm, and the probe before every cell, are written
    in GF-S2's plan before its cells.
  - **GF-S2 keeps its proof and gains that measurement**, inside its own
    25 minutes (§6's row), so that GF-Q7 is answered with a cause in hand
    or with "not found" said.
  - **GF-S3 and GF-S4 do not begin on GF-Q7 (a) alone**: a session that
    reaches GF-S2's stop reads the one-core cause first, and where none
    is found adopts GF-Q7 (b) - GF ends at the proof - as CLA's proposal.
  - **A second finding bears on GF-Q7 and is recorded for that stop, not
    marked here**: at 4 and 8 cores the arm's two spans fell and its rate
    stayed inside the A/A spread in every group, while it waited out 531
    to 2,191 µs of flushes a commit (KG-511) against 1 to 2 µs, at 2.3 to
    4.3 times A's server CPU an operation. GE-S3's archive, read at this
    stage: its two 8-core arm cells waited out 192 and 0.8 µs and ran
    56 % over A; its 4-core ones 522 and 634 µs and ran inside A's runs.
    What makes the arm wait flushes out is not read, so whether a form of
    R would is not known. **CLA's recommendation for GF-Q7, as things
    read now**: (b), the build an order of its own that takes KG-511 and
    the one-core cause before R - R is `[quiet-wrong]` in nine places,
    and in this pass its ceiling bought a shorter longest transaction and
    no rate.
  - **Owed by any later measurement of GF**: the probe before every cell
    as GF-R8 says (this pass probed before each group, and its 4-core A/A
    spread of 91 % of the rate is the result); `relaxed`, which was cut;
    `strict` and 4 cores again for H2 and H3.
- **GF-Q1 and GF-Q4 carry no mark from this stage**: the bar is read in
  the results file as written, and a step of `wal_segments_removed`
  between samples a second apart held 1 to 3 segments where the field was
  read.
- **No tag**: §6's paths wait on GF-Q7, and on the operator's word on a
  `z` tag taken on `dev`.
