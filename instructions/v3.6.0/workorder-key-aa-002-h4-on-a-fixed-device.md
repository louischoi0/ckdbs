# Work order KEY-AA-002 - KEY-AA-001's H4 read with the device held: the close's C02 A/B under `DEV-FIXED` `L100`

Status: **CLOSED NARROW 2026-12-05 before S0**, on the operator's word.
No stage was taken up: nothing was measured, built or run, H1, H2 and H3
are unread, and KG-524 stands as KEY-AA-001 left it (§8). Written
2026-12-05 by CLA in a Claude Code session on worktree `key-aa-002-order`
from `ba2a06fc8` (`origin/dev`), documents only.

**Follows KEY-AA-001** (`workorder-key-aa-001-key-rebound-and-updated.md`),
which closed on 2026-12-05 with H4 refuted rep by rep and no regression
detected on B's median at low power (its Q17 (b), adopted under auto gate
after the figures were read), and left to this order the reading its S6
proposed at its second session and could not run at its third (the rig's
`sudo` refused under auto gate): the close's A/B with the device held
(`known-gaps.md` KG-524; KEY-AA-001 §9, "S6 stopped a third time").

The operator's words of 2026-12-05, given in Korean and rendered here:
*"DEV-FIXED has to be measured."*; then, to CLA's questions: the level is
**`L100` only**; the budget is **the estimate plus 30 minutes**; and
*"write milestone 002 and hand it to the queue to work"*.

## 0. What KEY-AA-002 is

KEY-AA-001's close read C02 (`DBC-C02-ICR-KDS-0013`) under `DEV-GATED`.
Its p99 by type was above the opening commit's in some reps, and set 3
found three types' p99 following the device's write time rep by rep
(Spearman +0.89 to +0.94 over six reps of one binary), with the device's
write time moving 0.878 ms between two adjacent reps. On the drive, the
retire's cost and the drive's state cannot be told apart at six reps.

This order runs the same comparison on a device whose cost is fixed:
`DEV-FIXED` at `L100` (`bench/README.md`, "A measurement names its
method"). It builds nothing. It reads three arms on the binaries
KEY-AA-001's close compared, and says whether B's p99 is above A's once the
device is held.

- **A** = `863b0c2a5` (`v3.6.10-24-g863b0c2a5`), KEY-AA-001's opening
  commit: `~/bench-runs/key-aa-001-s6/run/kds_server.base`, sha256
  `960b07519cf14978...`.
- **B** = `5cd96b9d0` (`v3.6.11-45-g5cd96b9d0`), the close's head:
  `~/bench-runs/key-aa-001-s6/run/kds_server.head`, sha256
  `49d6ec24e70bec7c...`.
- **The harness** = the perf archive at `c3eac14`
  (`~/bench-runs/key-aa-001-s6/dpa`), `harness/run.py`, templates
  `mixed`, rampup 45 s, measure 210 s, idle 90 s, one attempt, as set 4
  ran (`~/bench-runs/key-aa-001-s6/bin/ab_cell4.sh`).
- **Arm M** is C02 as configured. **Arm P** is arm M with the `PURGE`
  side session every 10 s (`OLTPC_PURGE_EVERY_S=10`), on A only.

## 1. What was read `[source-read]`

- `/usr/local/sbin/kds-devfixed` (root-owned copy of
  `bench/v3.6.5/archive/wal-ab-002-s0/rig/devfixed.sh`): `up <L0|L100|L1000>
  <wt|wc>` makes a memory-backed `null_blk` of 8,192 MiB new, with XFS,
  mounted at `/mnt/kds-devfixed` and given to the caller; `down` unmounts
  and frees it; `status` prints the read-back. `sudo -n -l` on this host
  lists it `NOPASSWD` for the operator's user.
- `bench/README.md`: `DEV-FIXED`'s H1 (a level's A cells and probes within
  5 %) holds on this host at `L100` and `L1000`, `wt`, **4 cores**
  (WAL-AB-003-S0). C02 runs the server on 8 cores (`cpuset` `0-7`), which
  H1 has not been read at.
- `harness/run.py` at `c3eac14`: the KDS engine's data directory is the
  config's `container.data_dir` (`configs/KDS-0013.json`, today
  `~/bench-runs/dpa/KDS-0013`); the server's `data_file` and `log_dir` are
  both inside it. Set 4's last rep left 1.8 GiB there (a 1.4 GiB data
  file, a 64 MiB `kds.db.wal` and a 356 MiB server text log `kds.log`),
  inside the device's 8,192 MiB. Each rep restores the binary's base
  (`~/bench-runs/dpa/base/KDS-0013-<sha8>-W1`, 312 MiB, already loaded for
  both binaries) with `cp -a --reflink=auto`, a full copy across file
  systems. The collector reads the device named by `run.py --device`
  (default `nvme0n1`) from `/proc/diskstats`, and records `null` for a
  name it does not find.
- The orchestration runner's policy (`runner/policy.py`, `_ASK`) holds a
  Bash call **whose own text** contains `sudo` for the operator; it reads
  the call's text only, so `bash <script>` whose body runs `sudo` is
  allowed with no hold (`bash_decision`). **Under auto gate a held call is
  refused** (`runner/executor.py`, `auto_gate_allows`), which is how
  KEY-AA-001-S6's third session stopped. **With auto gate off it waits
  for the operator's approval** in the web UI, with no timeout.
- The host has 30 GiB of memory, 22 GiB available when this was written.
  The device allocates its memory as it is written, up to 8 GiB, and
  frees it at `down`; the server's scope `MemoryMax` is 8 GiB.

## 2. The hypotheses `[design]`, and what would refute each

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | `DEV-FIXED` `L100` `wt` holds C02 at 8 cores: A's arm M reps agree | NOPM and each type's p50 over A's four arm M reps; `status`'s read-back and the collector's `disk` for the device a rep | NOPM or any type's p50 spreading more than 5 % (highest over lowest), or a rep whose read-back is not `completion_nsec=100000`, whose `disk` is `null` (the wrong device read), or whose `write_ms / writes` is below 0.1 ms (the delay not applied) |
| H2 | With the device held, B costs C02 nothing it can read: KEY-AA-001's H4 on the held device | throughput, p50 and p99 by type, B's arm M against A's arm M, with ASH in every rep | any type's p99 or p50 above A's spread, read as Q1 is marked, or throughput below it |
| H3 | B's p99 shape, where it differs from A's, is Delivery keeping up and not the retire's code: A with arm P's `PURGE` reads it too | A's arm P against A's arm M and B's arm M, by type; Delivery completed / queued | A's arm P reads no type's p99 above A's arm M where B's is (then the difference is B's code, not the workload it keeps up with). Diagnostic: decides nothing alone |

## 3. Rules

- **R1. The method is `DEV-FIXED` at `L100`** `[operator]`, cache mode as
  Q3 is marked, **the device made new for every rep** (`up` before it,
  `down` after it). The results file's Stamp carries the row `Method:
  DEV-FIXED L100 <wt|wc>`. Every `run.py` call is given `--device` with
  the disk name `status` read back (`dev=`), never the default `nvme0n1`.
  **No figure of this order is compared with a
  `DEV-GATED` figure** (`bench/README.md`): KEY-AA-001's reps are cited,
  never set beside these.
- **R2. One approval a stage.** Every `sudo -n /usr/local/sbin/kds-devfixed`
  call of a stage is inside one launcher script under
  `~/bench-runs/key-aa-002/bin/`, written before it is started and not
  changed after. The policy does not see a `sudo` inside a script's body
  (§1), so the launcher is started only by one Bash call whose own text
  carries the rig's `sudo`, `sudo -n /usr/local/sbin/kds-devfixed status
  && <launcher>`, run in the background; the policy holds that call and
  the operator approves it, seeing the launcher's path. A launcher started
  any other way runs the rig unapproved and is a breach of this rule. No
  other command of the order uses `sudo`, and none calls the rig outside
  a launcher. **The run is queued with auto gate off**: a held call waits
  for the operator and is never refused unseen, and every other held call
  (a tag, a service) waits likewise.
- **R3. Nothing is built.** The binaries are KEY-AA-001-S6's, checked by
  their sha256 before the first rep; the harness is `c3eac14`, checked by
  `git rev-parse`. Both are **used in place** under
  `~/bench-runs/key-aa-001-s6/`, as set 4 used them: the harness tree is a
  git worktree whose built driver is untracked, so a `git worktree add`
  copy has no driver and a `cp -a` copy shares the original's index (R8).
  This order's own files go under `~/bench-runs/key-aa-002/` (on disk,
  never `/tmp`). The order
  lands documents and bench files only, so no suite is run (`CLAUDE.md`,
  Working Rules): no build input changed from `82c70f703`, where
  KEY-AA-001-S6's suite read 5,981 of 5,981 not failed, to `ba2a06fc8`,
  and that reading stands for every stage's commit.
- **R4. The budget** `[operator]`: the estimate plus 30 minutes, over the
  measuring stages. S0 is estimated at 10 minutes and S1's twelve reps at
  78 (6.5 minutes a rep: set 4 ran 2,959 s for its probe and eight reps,
  about 6.0 minutes a rep, rounded up for the rig's `up` and `down` and
  the base's full copy), so **S0 and S1 together hold 88 + 30 = 118
  minutes**, the rig included; S2's documents are outside it. A rep that
  would end past it is not started. Reps are
  cut from the end in whole blocks of §4's order, and the results file
  names what was cut. Time spent waiting for the operator's approval or
  for `mlock` is outside the budget and stated.
- **R5. The host is held.** Each launcher runs under `mlock measure`; no
  build, suite or other measurement runs on the host during a set. A 60 s
  watchdog polls the launcher's progress file. The harness's guard for
  foreign load stands, and a rep it discards is run again once at the end
  of its block, inside R4.
- **R6. Memory is checked before every `up`**: `MemAvailable` at or above
  18 GiB (the worst case is about 16: the server scope's 8 GiB
  `MemoryMax` and the device's 8 GiB, allocated as written), else the
  launcher stops before the device is made and says why.
- **R7. ASH in every rep**: `ash_interval_ms = 100` in the case's config,
  and after each rep `sys.ash`, `sys.meta` and `sys.commit_wait_spans` are
  read, as set 4 read them.
- **R8. The config is restored.** `configs/KDS-0013.json` is edited only by
  the launcher (the data directory onto the device, `ash_interval_ms`) and
  checked out again when it ends, however it ends.
- **R9. Landing** is `rule-dev-branch.md`'s: each stage merged into
  `origin/dev`, `main` untouched, no tag from `dev` (rule 6).

## 4. Items for the operator (KEY-AA-002-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0, the rig; (b) through the close | (b) | **(b)** `[operator]`, 2026-12-05: written and handed to the queue to work |
| Q1 `[quiet-wrong]` | How H2's bar is read over four reps an arm | (a) rep by rep, `bench/README.md`'s letter: any B rep above A's highest; (b) B's median rep against A's range, as KEY-AA-001's Q17 (b), with the per-rep crossings and a rank test beside it | Both are printed; the verdict line is (a), the letter of the bar in force, and (b) is printed beside it. Whether the bar's reading changes is the operator's (KEY-AA-001's close left `bench/README.md` unchanged) | open; **not adoptable by a run** - the close states both and waits |
| Q2 | H1 refuted at S1 | (a) the set's H2 and H3 are not read; the figures are kept as a diagnostic, and the close says why; (b) H2 read anyway, marked as on a rig that did not hold | (a): a device that does not hold C02 still at 8 cores is no better than the drive for this question | open until S1 |
| Q3 | The device's cache mode | (a) `wt`: no volatile cache, a sync waits on its writes alone; (b) `wc`: a 1 GiB volatile cache, flushes completed by the device | (a): `wt` is the mode H1 was read at (WAL-AB-003-S0) | open until S0 opens; the run asks it when S0 opens |
| Q4 | The rep order | (a) §5's balanced blocks; (b) arm by arm | (a): A's arm M and arm P each hold a block's first and last slot twice, and B's arm M, always the middle slot, stands beside A's arm M in every block | open until S1 opens |

## 5. Stages

Three stages: a small milestone, tagged at its close. Its `z` tag is due
when the operator merges `dev` into `main`; no tag is made from `dev` (R9).

| stage | what | gate |
|---|---|---|
| **S0** | The rig at C02's configuration: the binaries and harness checked in place (R3); one launcher (R2) that makes the device (`up L100 <Q3>`), reads `status` back, points the case's data directory at `/mnt/kds-devfixed/KDS-0013` and `run.py --device` at the read-back's disk (R1), runs **one A arm M smoke rep** (rampup 45 s, measure 60 s), reads the data file's and the log's size and the device's write time, then `down`. Documents: what the read-back said, and whether S1 can run | the launcher's approval; the smoke completes, the read-back is `L100` and the mode marked, the collector's `disk` not `null`, the directory under half the device |
| **S1** | The set: twelve reps, **AM BM AP / AP BM AM / AM BM AP / AP BM AM**, in one launcher (R2): each rep the device made new, R6 checked, the rep, ASH read (R7), `down`. H1 read first; H2 and H3 only if H1 holds (Q2) | the launcher's approval; H1; R4 |
| **S2** | The close: the results file `bench/v3.6.11/results-key-aa-002-s1-<describe>.md` (Stamp with R1's Method row; the full percentile table with p0 and p25; the waits by type from ASH; Q1's two readings; what R4 cut), `known-gaps.md` KG-524 restated or struck by H2's verdict, the register and this order's status | `critics-developer` review of every figure; no suite (R3) |

**Estimate**: S0 10 minutes, S1 78 minutes, S2 30 minutes (basis: set 4's
about 6.0 minutes a rep with the harness's 90 s idle, R4; confidence: medium. The
rig has not run this harness, and its 90 s idle is kept though a held
device does not need it).

## 6. What KEY-AA-002 does not do

- It changes no code, and builds and runs no suite (R3).
- It does not re-read H4's clause on a relation that deletes nothing, the
  600 s window, or H6: KEY-AA-001 left them open, and they are not this
  reading.
- It does not read `L0` (WAL-AB-003's Q3) or `L1000` (not the operator's
  level).
- It does not compare its figures with `DEV-GATED` ones (R1).
- It does not change `bench/README.md`'s bar (Q1).

## 7. What must be met first, and what waits for it

- **KEY-AA-001 is closed** on `dev` (`ba2a06fc8`). Met.
- **The binaries and the harness are on disk** at the paths of §0. Met
  when written; checked again by S0 (R3).
- **The operator approves each stage's launcher** in the web UI, on the
  call R2 names, whose text carries `sudo`. The run waits there and does
  not time out on its own.
- **Q3 is answered when S0 opens.** Q1 is answered at the close or after
  it; the close states both readings until then.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-05, not opened

- Written on the operator's words of 2026-12-05 (status header) in a
  Claude Code session on `key-aa-002-order` from `ba2a06fc8`, documents
  only. Read before writing: the rig's script and its sudoers line, the
  harness's data directory, the runner's policy for `sudo` and its
  behaviour under auto gate on and off, KEY-AA-001's S6 Stage log and set
  4's cell script.

### KEY-AA-002 closed narrow 2026-12-05, before S0

Recorded by CLA in a Claude Code session outside workflow mode, on
`wf-key-aa-002` at `b6e5f8dd8` (`origin/dev` fast-forwarded in; the branch
held no commit of its own). The operator's word of 2026-12-05, given in
Korean and rendered here: *"For now, push the work so far to dev, close it
narrow, and empty the queue."* `[operator]`

- [stopped] Runner run 1796439058021 (workflow mode, queue 0, auto gate
  off, R2) started on `wf-key-aa-002` at `2ad2b8c19` at 02:50:58 UTC. It
  read this order and `docs/rules/rule-workflow-mode.md`. No stage was
  taken up, the status header was not moved, and Q3 was not asked.
- [stopped] The run's first check of the rig waited for an approval that
  was neither given nor refused. The call was one Bash call: a listing of
  `~/bench-runs/key-aa-001-s6/run/` and `bin/`, the two binaries' sha256
  (R3), the harness's `git rev-parse` and `git status`, `MemAvailable`,
  and `sudo -n -l | grep -i devfixed`. Its text carries `sudo`, so the
  runner's policy held it for the operator (§1) as approval 3 at
  02:51:08 UTC. It is not R2's launcher call. The call waited
  3 h 32 min 36 s, to 06:23:44 UTC, when the run was stopped on the word
  above (the runner's status control: `written` to `closed-narrow`,
  queue 0's item taken out as done). The session's 2-hour handoff was
  signalled at 04:50:58 UTC and did not take place while the call was
  held.
- [stopped] What exists: nothing of this order's. No launcher was
  written and `~/bench-runs/key-aa-002/` was not made; no device was
  made, no rep ran, and there is no results file. The binaries and the
  harness under `~/bench-runs/key-aa-001-s6/` were not checked by this
  order. R4's budget was not started: the wait is outside it.
- [stopped] What is left: H1, H2 and H3 are unread. `known-gaps.md`
  KG-524 is unchanged and stands as KEY-AA-001 left it; the device-held
  reading it asks for is owed and no order holds it. Q1 to Q4 stay
  unmarked. The narrowing is the operator's word, not a reading of any
  figure.

Gates. This commit changes three documents (this order, its
`index.md` row, its `milestones.md` row). No suite was run and no
`critics-developer` review was run on it; no build input is changed, and
the pre-push hook is skipped as documentation only. No overhead A/B:
nothing was built. **No tag**: `rule-dev-branch.md` rule 6.
