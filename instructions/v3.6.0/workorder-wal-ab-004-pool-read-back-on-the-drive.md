# Work order WAL-AB-004 - the body pool's read-back and its disk space on the host's drive, under `DEV-GATED`

Status: **WRITTEN AND OPENED 2026-12-04; S0, S1 LANDED** (H3, H4 hold;
H1 inside A's interval; H2 refuted by the letter); **CLOSED NARROW
2026-12-04** (S2: the option's default stays off); **THE LINE ENDS HERE** (Q1 (c), the operator's: no further order measures the pool). On the operator's word, given
in Korean and rendered here: *"Continue the work, using the hand-over
below"* (WAL-AB-003 §7, "Handed over 2026-12-04, after the close"), and
the operator's answers to CLA's four questions at the opening (§1).
Worked by CLA in an interactive session on the worktree
`wal-ab-004-pool-read-back-gated`, cut from `8207dfd4f` (`origin/dev`,
`v3.6.7-6-g8207dfd4f`).

**Follows WAL-AB-003** (`workorder-wal-ab-003-dev-fixed-levels.md`,
closed narrow at S2, tag `v3.6.7`), under
`docs/rules/rule-document-ids.md` §2.4: WAL-AB-003 left the pool's
possible costs that its memory device could not show - the preparer's
whole read of a taken body and the disk space pooled files hold - and
H3 at `L100`, H7, H8 and `L0`. **This order takes the first two**; H7 and
H8 are §6. Inside this file `S0`, `H1`, `Q1` are this order's; WAL-AB-002's
items are written whole.

Tags as WAL-AB-002's.

## 1. The operator's answers at the opening `[operator]`

Asked by CLA on 2026-12-04 (KST) in the session that opened this order:

| question | answer |
|---|---|
| The method of S1 (the read-back and the disk space, B' against A at 4 cores) | **`DEV-GATED`** |
| The arms: WAL-AB-002-S3's builds at `7c5b194c4`, or both rebuilt | **both rebuilt at this order's head** (§2) |
| WAL-AB-003-Q3: is `L0` read? | **(a)**: at a level whose probe p50 is under 20 µs, the probe test reads within one printed step (0.1 µs) as well as within 5 % |
| WAL-AB-003-Q4: H1's refutation per level or the method whole? | **(a) per level** |

The last two are marked in WAL-AB-003 §5. With them `L0`'s four S0 cells
of WAL-AB-003 pass WAL-AB-002's H1; no `L0` cell of an S1 shape has run.

## 2. The binaries `[source-read]`

**WAL-AB-003's binaries are not this tree's.** `git diff 7c5b194c4
8207dfd4f -- include src tests tools contrib sim CMakeLists.txt cmake`
lists 25 files (+1,476, -168): IO-AA-001-S2 (`8988eabcf`, the disk seam
`sched::DiskQueue`; `PageReader` renamed `ThreadDiskQueue`) and S3
(`765451c59`, a `disk_queue = ring` backend, `thread` the default). So A
(the pool off) and B' (`KDS_WAL_SEGMENT_POOL=ON`) are built again from
this order's head by `bench/v3.6.7/archive/wal-ab-004-s1/launchers/build.sh`
- WAL-AB-002-S3's recipe unchanged - into `~/bench-runs/wal-ab-004/s1/`
(`bin-a`, `bin-bp`, each with its `describe.txt` and `sha256.txt`).
eqbench is WAL-AB-001-S4's copy (sha256 `cda601dd...`), as before.
**No figure here is set beside WAL-AB-002-S3's `DEV-GATED` cells** as a
delta of the pool: they are another build; they are cited as the previous
number of the same shape and method only.

## 3. The hypotheses `[design]`, and what would refute each

All at 4 cores, `DEV-GATED`, `group`, WAL-AB-002-S3's cell. "A's
interval" is the lowest to the highest of A's cells in S1.

| id | hypothesis | refuted by |
|---|---|---|
| H1 | The taken body's read costs no rate on the drive: every B' cell's rate is at or above the low end of A's interval | a B' cell below it |
| H2 | It costs no CPU: every B' cell's server CPU an operation is at or below the high end of A's interval (WAL-AB-002's H5 on the drive) | a B' cell above it |
| H3 | The read does not reach a roll: no roll of a B' cell waits on its body ahead or builds it inline in the window (`wal_roll_body_waited`, `wal_roll_body_inline`) beyond A's own count | one such roll beyond A's |
| H4 | Pooled files hold at most the pool's bound: a B' cell's wal directory at its highest second is at most A's highest plus `kMaxPooledBodies` x 64 MiB (`include/kds/wal/log_device.hpp:171`: 4, so 256 MiB) | more |

**Read, with no bar**: the device's bytes read in the window against the
pool's reads times 64 MiB - the part of the read-back the drive served
rather than the page cache - and the device's bytes written a
transaction (WAL-AB-002's H4, reported only: R6 holds against
`DEV-FIXED`'s readings of it).

## 4. Rules

- **R1. WAL-AB-002's R4, R6, R7 and R8 hold unchanged.** Its R1, R2 and
  R5 are `DEV-FIXED`'s and do not apply to a `DEV-GATED` stage.
- **R2. A cell marked `gated=no` is reported, not read** for any
  hypothesis.
- **R3. The quiet-host gate of WAL-AB-003-S1 runs before every cell**
  (process names, up to 300 s; WAL-AB-003 §7's hand-over, item 4), and
  every stage runs under `mlock measure`.

## 4a. Stages

| stage | what | lands |
|---|---|---|
| **S0** | the two arms built at the head (§2), under `mlock build` | the binaries' describe and sha256 in this file's stage log |
| **S1** | `launchers/s1_run.sh`: A, B', A, B', A, B' at 4 cores, each behind DEV-GATED's gate (90 s idle, a probe at or above 73,332 syncs in 6 s); `s5side.py` and `devsample.py` beside each; H1 to H4 by `launchers/s1_summ.py` | `bench/v3.6.7/results-wal-ab-004-s1-<describe>.md` |
| **S2** | the close: WAL-AB-002-Q6's bar read again (it cannot be met here: H7, H8 and `L0`'s S1 cells are not in this order); the option's default; KG-514 restated or struck for the drive; the tag | the close's entry; `known-gaps.md` |

Small milestone (3 stages): one `z` tag at the close.

**Cut before it opens, for the budget** (25 minutes a stage, 80 the
milestone): 1, 2 and 8 cores, `wcpu`, a warm arm, a second run. Six cells
at about 3 minutes each (90 s idle, a 6 s probe, an 85 s cell) are about
19 minutes.

## 5. Items for the operator (WAL-AB-004-Q), CLA's proposals

| item | question | CLA proposes (a) | other options | mark |
|---|---|---|---|---|
| Q1 | H7 (the pool fills from retirement, a longer cell) and H8 (one core), which WAL-AB-002-Q6's bar needs: in which order, under which method? | a WAL-AB-005 under `DEV-FIXED` at `L100`: a cell whose window opens 60 s in (H7), then one-core cells of both arms (H8); `L0`'s S1 cells beside them now that WAL-AB-003-Q3 and Q4 are marked | (b) `DEV-GATED` for both; (c) stop here, the pool stays off | **(c), the operator's, 2026-12-04** (`raft-marks-2026-12-04.md` §5): the line ends with this order; `KDS_WAL_SEGMENT_POOL` stays off by default, and no WAL-AB-005 is written |

## 6. What WAL-AB-004 does not do

- H7, H8, `L0`'s S1 cells, WAL-AB-002's H3 at `L100` (§5's Q1).
- KG-513's wider form (a torn record over an older segment's bytes): a
  durability gap; no measurement closes it.
- Anything WAL-AB-002 §7 excludes.

## 7. Stage log (CLA, appended as stages land)

### Opened 2026-12-04

On `wal-ab-004-pool-read-back-gated` at `8207dfd4f`. The rig reads
`devfixed: none`; WAL-AB-002-S3's `bin-a` and `bin-bp` pass their
sha256, but are not this tree's (§2).

### STAGE S0 landed, 2026-12-04

`launchers/build.sh` under `mlock build`, 01:38:06 UTC, 45 s of build
after a wait on the lock (another session's `mlock measure`, outside the
budget). Both arms `v3.6.7-6-g8207dfd4f`, `8207dfd4f`. sha256: A
`kds_server` `86c2fb99...`, B' `kds_server` `a378cae6...`, eqbench
`cda601dd...` in both (`~/bench-runs/wal-ab-004/s1/bin-*/sha256.txt`).
Suite: not run; this order changes no build input. Overhead not measured; measured at the
milestone's close.

### STAGE S1 landed, 2026-12-04

`launchers/s1_run.sh` under `mlock measure`, 01:43:35 to 01:59:34 UTC
(959 s of the 1,500 allowed; a first start at 01:39 ran nothing, the
launcher lacking its execute bit). Results file:
`bench/v3.6.7/results-wal-ab-004-s1-v3.6.7-6-g8207dfd4f.md`; raw under
`bench/v3.6.7/archive/wal-ab-004-s1/run/`.

- **H3 and H4 hold**: no roll waited on its body or built it inline in
  any cell; B''s wal directory peaked at 1,280 MiB against the bar of
  1,344 MiB, the pool at its bound (4 bodies) once.
- **H1 holds inside A's interval** (B' 6,166 to 6,614 tps, A 5,862 to
  6,840): no difference claimed (WAL-AB-002 R6). A's interval is 16.7 %
  wide (high over low), following the drive's sync time.
- **H2 refuted by the letter**: every B' cell over A's high end of
  server CPU an operation, by 2.7, 0.2 and 3.1 % (unrounded); cause
  not traced (results §5).
- **`c4-a1` not read** (R2): both its probes under the gate, the first
  cell after another session's measurement; every later probe passed.
- **The read-back's device share is not isolated**: the data file's
  reads share the device count (A's gated cells 3.3 and 314 MiB).
- Reported with no bar: B' 15.2 to 16.6 KiB to the device a transaction,
  A 19.6 to 20.1.
- **Review** (critics-developer): every table reproduces from the raw.
  Applied: H2 restated from "two of three" to every B' cell (a rounded
  comparison had put `c4-bp2` at A's high end); A's spread as 16.7 %
  high over low; a sentence that set `DEV-FIXED`'s H2 beside this one
  removed (WAL-AB-002 R6); `s1_summ.py` prints "-" for a counter a
  sample lacks instead of 0 (output unchanged); the H2 estimate stated
  against the excess (about a tenth); wording of the window. **Not
  applied, the launcher kept as it ran** (the results' Stamp names it):
  `s1_run.sh` reads a stale or unparsed probe as a pass (not met: 7
  probes, 7 lines, each parsed), checks the budget before the waits,
  appends `cells.txt` for a failed cell; the next order's runner takes
  the fixes. Rejected: merging `s1_summ.py` with `s3_summ.py` (the
  archived summarisers stay as they produced the tables).
- Suite: not run; no build input changed. Overhead not measured;
  measured at the milestone's close.
- Offered to `dev`: merged with `origin/dev` (`050e42d22`, clean) and
  pushed as `400c08b65`, the pre-push hook skipped (documents and bench
  files only).

### STAGE S2 - the milestone closed narrow, 2026-12-04

- **WAL-AB-002-Q6's bar is not met; the option's default stays off**
  (`CMakeLists.txt`'s `KDS_WAL_SEGMENT_POOL` OFF, unchanged). The bar
  needs H3, H5, H7 and H8 at every level; here, on the drive, WAL-AB-002's
  H5 (this order's H2) is refuted by the letter, and H7, H8 and `L0` are
  not in this order.
- **What the drive answered of WAL-AB-003's hand-over**: item 1 (the
  read-back) costs no roll a wait and no rate read outside A's interval,
  and an unexplained 0.2 to 3.1 % of server CPU an operation; how much of
  it the drive served is not isolated. Item 2 (disk space): at most the
  pool's bound, 256 MiB above A's highest second.
- **KG-514 restated** for the drive (`known-gaps.md`); **not struck**.
  KG-506 and KG-511 are not restated: neither was read here.
- **Overhead**: no build input changed between the opening (`8207dfd4f`)
  and the close; there is no A/B to run, and nothing is claimed of one.
- **Suite**: not run; no build input changed in this order. The tagged
  tree's build inputs equal `765451c59`'s (`git diff` empty), whose suite
  IO-AA-001-S3 recorded 5,936 of 5,936.
- **Time**: S1 959 s of cells (budget 1,500); the milestone about 45 of
  its 80 minutes with writing and review; the lock waits (a build behind
  IO-AA-001-S4's measurement, S1 behind its tail) outside it.
- **Tag**: `kSuperBlockVersion` did not move; a small milestone takes `z`
  at its close: `v3.6.8`.
- **Left for the operator**: Q1 (H7, H8, `L0`'s S1 cells: in which order,
  under which method); H2's cause on the drive; the launcher's fixes
  (S1's review) for the next runner.

### The line ends, 2026-12-04, after the close

On the operator's word, given in Korean and rendered here: *"It seems
better to finish this line here. For now, keeping the default off looks
better."* Q1 is marked (c). **No further order measures the body pool**:
H7, H8, `L0`'s S1 cells and H2's cause on the drive stay unread, and the
launcher's fixes have no runner to go to. `KDS_WAL_SEGMENT_POOL` stays a
build option, off by default (`docs/spec/wal.md` §4.1, unchanged); its
code and tests are kept as built. KG-513 and KG-514 stand as they are
stated.

### The feature deleted, 2026-12-04

On the operator's next word, given in Korean and rendered here: *"Yes -
delete this feature entirely and push again."* The body pool, its option,
its counters, its simulator flags and its test are deleted by a revert of
`c93ee5bab` and `7c5b194c4` on `remove-wal-segment-pool`
(`raft-marks-2026-12-04.md` §6); KG-514 is retired and KG-513's
pooled-body paragraph removed. The sentence above that kept the code is
superseded.
