# Work order TXN-AA-003 - `Reclaim` returns before the window latch when the floor cannot move: the window's hold that TXN-AA-001's spin cannot cover

Status: **WRITTEN 2026-12-05, not opened.** Written by CLA in a Claude
Code session on worktree `c02-milestone-orders` from `5a2715905`
(`origin/dev`, `v3.6.11-75-g5a2715905`), documents only, on the operator's
words of 2026-12-05, given in Korean and rendered here: *"Look at the C02
report on dev now and create milestones appropriately."* **Nothing was
built, run or measured.** Inside this file `S0`, `R1`, `Q1` are
`TXN-AA-003-S0`, `-R1`, `-Q1`.

**Follows TXN-AA-001** (`workorder-txn-aa-001-what-a-contended-row-waits-for.md`,
open, S0 landed, S1 not built at `v3.6.12`). TXN-AA-001's H1 reads the
window latch's wait as a reactor's sleep and wake, and names its own
refutation: *"the window's wait stays above 20 us (then the hold is long:
`Reclaim`)"*. The C02 research record found that hold long and frequent,
so TXN-AA-001-S1's spin gains nothing on the window unless the hold is
first made rare (`c02-engine-levers-2026-12-05.md` §4.3, LATCH-1 and
WINDOW-1). This order takes that next step on the same hypothesis; it does
not change TXN-AA-001's stages.

**Source**: the research record's lever WINDOW-1 (§4.3), verdict confirmed,
0.05 to 0.20 ms of the 5.25 ms cycle; "no spec decision was found"; nothing
owns `Reclaim`'s call rate.

Tags: as WAL-AD-002's; `[source-read]` at `5a2715905`, where every line
cited here reads as at `90716c791`.

## 0. What TXN-AA-003 is

The undo purge's horizon source runs `Reclaim()` and then reads `Floor()`
(`include/kds/txn/manager.hpp:340-343`), at every undo tail growth
(`src/txn/undo_log.cpp:68-79`, `:93-97`). `Reclaim` takes the window latch
(`src/txn/instance_visibility.cpp:375-382`) and walks the map twice while
a view is live (`:375-438`). `[measured]`, record §4.3: about 872,000
passes a 600 s window instance-wide, 1,450 a second, not the "few times a
second" TXN-AA-001-S0 assumed; 2,676,565 window waits of 108.8 µs each in
rep 1; the hold about 65 µs by the burst reading.

`[design]` `Reclaim` reads `FloorCandidate()` and returns, before the
latch, when the candidate is less than G ids above the current floor. G = 1
is exact and skips about three quarters of the passes; the record's
estimate needs G of 16 to 64. A floor lower than it could be is always
safe: it keeps more of the window, never less, and the pass itself is
unchanged.

## 1. What must be shown before it is built

- **The idle burn's termination** (`src/txn/manager.cpp:650-664`): the
  comment there says a burn terminates because `Reclaim` runs after it and
  drains the window. A skip that leaves the window undrained when the
  candidate rose by fewer than G ids would leave the gate open and every
  idle core burning again on its next tick - a superblock carve and a sync
  a tick. The burn's own call must reclaim unconditionally, or the
  argument restated for G.
- **Every caller of `Reclaim`** - `PublishCommit`, an attach, the burn, the
  horizon source - and which of them may skip.
- **`Floor()`'s readers**: a skipped pass leaves the floor where it was;
  every reader must already accept a floor older than the candidate
  (`docs/spec/txn.md` §4.1).

## 2. The hypotheses `[design]`

| | hypothesis | reading | refuted by |
|---|---|---|---|
| H1 | Under C02's load a G of 16 to 64 skips nine tenths or more of the horizon source's passes | a counter of passes taken and skipped, a spike (R2) | fewer than three quarters skipped at G = 64 |
| H2 | The window latch's waits a transaction fall by half or more | `contention_window_wait_us` and waits, `sys.meta` deltas, A/B | waits a transaction inside A's spread |
| H3 | No idle instance burns without end | the suite's idle cells; a cell that stops commits with cores attached and counts burns | burns past one an attached core after the commits stop |
| H4 | No reader's answer changes | the full suite, the simulator's corpus | any failure |

## 3. Rules

- **R1. Behind a setting that defaults to today's behaviour**, as
  TXN-AA-001's switches are: G = 0 is today's every-pass reclaim (Q1).
- **R2. A counter a stage needs** is landed only if it is a `sys` view
  column under `docs/rules/rules.md` §3a (no record waits, off collects
  nothing); otherwise it is a spike.
- **R3. The burn's argument is a proof before the build** (S0).
- **R4. The C02 A/B's method is the operator's** (`CLAUDE.md`), asked at
  the close; with TXN-AA-001-S1 built, the A/B reads WINDOW-1 alone and
  with LATCH-1 (the record: LATCH-1's window part is zero or negative
  without it).
- **R5. Landing** is `rule-dev-branch.md`'s; overhead measured once at the
  close.

## 4. Items for the operator (TXN-AA-003-Q), CLA's proposals

| | item | options | CLA's proposal | mark |
|---|---|---|---|---|
| Q0 | Whether the order is opened, and how far | (a) S0 only; (b) through the close | (b) | open |
| Q1 | G's form | (a) a setting, default 0 (today); (b) a constant | (a), until the close reads a value; a default moves only on the operator's word | open |
| Q2 | Which callers may skip | (a) the horizon source only; (b) every caller but the burn and an attach | (a): it is the 1,450-a-second caller the record measured; the others are rare and carry the termination and attach arguments | open |
| Q3 | The close's measurement | (a) C02 A/B, method the operator's; (b) the suite and the counters only | (a) | open; asked at the close |

## 5. Stages

Three stages: a small milestone, tagged at its close when `dev` is merged
into `main` (no tag from `dev`).

| stage | what | gate |
|---|---|---|
| **S0** | The census and the proof: every `Reclaim` caller, the burn's termination under Q2, `Floor()`'s readers; H1 read by a spike at C02 if the operator allows a run, else by the record's counters | documents only; review |
| **S1** | The skip behind the setting (Q1), the counter if R2 admits it, `txn.md` §4.1's reclamation text and `manager.hpp`'s comment restated, H3's idle cell | review; full suite |
| **S2** | The close: H2 by Q3, overhead A/B (`ck-tester`, `build-release`), KG entries | the close's suite |

## 6. What TXN-AA-003 does not do

- It does not build WINDOW-2's latch-free commit lookup (a spec change and
  AN-Q3, the operator's) or WINDOW-3's burn threshold.
- It does not build or change TXN-AA-001-S1's spin.
- It moves no default, hard invariant or superblock version.

## 7. What must be met first

- The operator opens the order. Nothing else precedes S0; S2's paired
  reading with LATCH-1 needs TXN-AA-001-S1 built, and without it reads
  WINDOW-1 alone.

## 8. Stage log (CLA, appended as stages land)

### Written 2026-12-05, not opened

- Written from `c02-engine-levers-2026-12-05.md` §4.3 on
  `c02-milestone-orders` from `5a2715905`, documents only; the cited lines
  re-read at `5a2715905`.
