# AUDIT_002 - whole-engine audit by running, measuring and building

Opened 2027-01-02 14:15 (KST), closed 15:50 (KST). Worktree
`goal-1798804801506-r2`, base `08b0c1efe` (`v3.7.12`), code at `f68271e6b`.

**Result**: the audit's scaling list was half right and is now priced; four
shared writes, one data-file sync and one dead page cache are out of the
engine; no new wrong answer was found in about 630,000 checked executions,
with the hunt cut short by the budget.

## 1. What was read, and by whom

`AUDIT_001` (branch `audit-whole-engine` at `a8d406cad`, another session) read
all 203,106 lines of `src/`, `include/` and `contrib/` at the same commit,
hours before this run, and left 212 findings, no measurement and no suite run.
This audit does not repeat that reading: **it did not read every line itself.**
It read `AUDIT_001`'s findings, checked in the code those it used, and did the
three things missing: ran the engine against oracles, measured the list, and
built what the measurements supported. `AUDIT_001`'s high findings are being
fixed on `audit-001-*` by that session and are not touched here.

## 2. Dead paths and components

| Item | Verdict | Action |
|---|---|---|
| `storage::BufferPool` (`page_mgr`), G47 | Dead: no production caller, two suites of its own, and `wal.md` named it as the gate's holder | **Removed** (`7d55167d0`); its four checkpoint cells ported to `DevicePageStore` |
| The transaction-id lead, staged persist, early carve, `PersistPage`, core 0's maintenance tick | Used, and better gone: section 4 | **Removed** (`e38fe66d8`) |
| `SysObjectRegistry::GetByName` (on `AUDIT_001`'s dead list) | **Live**: the catalog's name check calls it | Kept |
| `Aggregator::Merge` (on the same list) | No caller, but `aggregate.md` states it as an invariant with tests | Kept; removing it is a spec decision |
| The pin high-water gauge in a release build | Written by every fetch on every core, read by tests only | Debug builds only (`f618e96ee`) |

`src/` and `include/` are 1,227 lines shorter over the run.

## 3. Quiet-wrong

Three hunts ran the server against oracles. All were stopped at the run's
85 % line; what was not reached is in each file and is not a pass.

| Hunt | Ran | Wrong answers |
|---|---|---|
| 41: typed, prepared and DML shapes against an oracle | about 90,000 queries, 540,000 rebinding executions | 0 |
| 42: isolation, constraints and `CALL` under concurrent sessions | 5 scenarios at 2 and 4 cores | 0; one misleading refusal text (42-1, low) |
| 43: space reuse, version chains, `kill -9`, power cut | 175 kill, stop or power-cut rounds, 7,707 snapshots compared row by row | 0 |

- One server of hunt 41 reached 13.7 GB resident and the kernel killed it.
  **Cause unverified**: the harness's configuration was not separated from a
  leak. Check: repeat `repro/h41_kept.py` with a fixed `buffer_pool_frames`
  and sample resident memory.
- `txn.md` §4.2 said a mount refuses a log naming an id above the persisted
  ceiling. False: the mount raises the ceiling (`src/server/expeditor.cpp`,
  `src/wal/high_water.cpp`). Corrected.
- **Constraint**: `AUDIT_001`'s 18-2 (media damage in an unsealed log segment
  read as a torn tail) now also decides which ids a mount knows of. Effect:
  a mount that loses those commits may reissue their ids. Its fix closes both.

## 4. Optimisation

| Change | Basis | Measured |
|---|---|---|
| No persist before a transaction id is issued | The mount already learns every id from the log; page 0 covers the rest | 0 stalls in 16 update repetitions, against 6 in 16 before, each 0.18 s to 1.52 s |
| A decide asks the assertion latch only once something was reserved | One latch for the instance, taken by every commit | In armA |
| A release wakes only a unit somebody waits on | The partition latch was taken twice a release | In armA |
| A relation intention already held is not asked again | One partition hold a statement | In armA |

ArmA's four parts were measured together; the share of each is unverified.

## 5. Core scaling

Figures: `bench/v3.7.12/results-goal-g1798859459282-shared-words-and-ceiling-v3.7.12-5-gf68271e6b.md`.

- At `08b0c1efe`, 8 cores read 4.4x one core over one relation and 6.2x over a
  relation a session.
- ArmA removes the words every read of every core wrote - the pin gauge, the
  hit counter, a second partition hold a release: 8 cores then read **+20.6 %** over one
  relation and +8.3 % over separate ones; 4 cores +2.6 %. With the layout, which
  the branch keeps, the three are +18.1 %, +8.8 % and +1.6 %.
- Updates at 8 cores **+15.6 %**, 4 cores +5.9 %; inserts at 8 cores +4.8 %.
- The cache-line layout adds +2.5 % to updates at 8 cores and nothing
  measurable elsewhere.
- What is left at 8 cores is the lock partition, the window latch and the
  stripe latch of a shared root page (KG-133).

## 6. Recommendations

1. Recommendation: fix 18-2 next. / Basis: section 3's constraint. /
   Trade-off: a volume with a damaged middle segment refuses to mount.
2. Recommendation: a latch-free read hit for index root pages. / Basis: one
   relation still reads 22 % below separate relations at 8 cores. /
   Trade-off: a validation protocol on every read hit, `[quiet-wrong]` class.
3. Recommendation: resume hunts 41 to 43 from `repro/`. / Basis: cut by the
   budget. / Trade-off: host time.
