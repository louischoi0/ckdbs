# PLAN-AG-001-S2 - an index entry judged by its whole key

**Where a conjunct on a key column past the prefix drops entries, p50 falls by 40
to 97 %**: 702 to 28 µs over 1,983 entries that all fail, 829 to 26 for an
`UPDATE`, 64.2 to 2.6 ms for an `EXISTS` of 2,000 outer rows. **Where it drops
none, H4 is not refuted at the median of any cell and not shown either**: the
cells read -2.8 to +3.6 %, and single server loads break the 5 % bar, among them
loads of cells with no such conjunct. The old binary against itself spreads as
widely. S5 repeats these cells with longer blocks.

Stage S2 of
`instructions/v3.7.0/workorder-plan-ag-001-an-index-step-reads-what-it-needs.md`;
`H4`, `Q1`, `S4`, `S5` are that order's.

## Stamp

| | |
|---|---|
| Date | 2026-12-31, 00:52:02 to 00:53:40 UTC (the table); the control 01:12:59 to 01:14:52 |
| Branch, commit | `wf-plan-ag-001` at `a299e0db6` (`v3.7.10-62-ga299e0db6`) |
| Binaries | Release: old, the engine after S1, `e44c5cd2d` (`v3.7.10-55-ge44c5cd2d`), sha256 `11312c372237...`; new, `7ce06de20c6e...` |
| Method | **`DEV-ASIS`** (CLA's proposal, adopted under auto gate). The relations are in memory; the `UPDATE` cells change no row |
| Host | ukjin workstation; the server on CPU 2, the client on CPU 4; the server not being read is stopped (`SIGSTOP`) |
| Lock | every run under `mlock measure`; the wait for it was not recorded. Load average 3.88 at the table's start |
| Configuration | `cores = 1`, `durability = relaxed`, one session |
| Data | `t` of 200,000 rows, S0's probe's (`archive/plan-ag-001-s0/index_step_probe.py`) |
| Shape | 5 loads (both servers started and loaded anew) of 3 interleaved pairs, a block of at least 0.1 s a side |
| Baseline | the engine before the stage. `db-perf-archive` holds no case of these statements; PostgreSQL was not run |
| Raw | `archive/plan-ag-001-s2/`: `entry_ab.py`, `final3.txt` (the table), `summary.py` and `perload.py` (which read it), and the runs named below |

## The cells

Client time in µs, median over the 15 pairs. The change is the median of the
pairs' changes, its range in brackets. Every reply was equal between the two.

| cell | old, p50 (p99) | new, p50 (p99) | p50 change | p99 change |
|---|---|---|---|---|
| a conjunct drops all | 702.5 (776.6) | 28.2 (29.8) | -96.0 % (-96.3 to -95.9) | -96.2 % (-96.8 to -96.1) |
| a conjunct keeps a tenth | 793.0 (934.5) | 146.7 (272.8) | -82.2 % (-83.0 to -80.3) | -74.6 % (-86.4 to -66.8) |
| a conjunct keeps all | 1,497.9 (1,663.0) | 1,558.9 (1,703.3) | +2.1 % (-0.1 to +6.6) | +2.4 % (-1.7 to +7.1) |
| three conjuncts keep all | 1,552.3 (1,691.8) | 1,605.8 (1,769.4) | +2.5 % (-0.2 to +7.6) | +3.8 % (-1.6 to +57.5) |
| no conjunct on the key | 1,467.7 (1,623.5) | 1,533.2 (1,679.1) | +3.4 % (+0.7 to +7.3) | +2.4 % (-3.5 to +72.4) |
| no conjunct on the key, no row passes | 699.8 (776.4) | 760.7 (827.8) | +1.9 % (-0.2 to +11.7) | +2.3 % (-18.0 to +13.2) |
| a union, a conjunct drops all of a branch | 794.7 (869.6) | 31.6 (33.3) | -96.0 % (-96.4 to -96.0) | -96.2 % (-97.0 to -96.1) |
| ordered, a conjunct drops all | 628.9 (716.3) | 35.9 (39.8) | -94.3 % (-94.4 to -93.7) | -94.4 % (-95.4 to -94.1) |
| ordered, a conjunct keeps all | 74.4 (79.6) | 74.8 (80.3) | +0.5 % (-0.2 to +1.4) | +1.1 % (-1.6 to +3.1) |
| an UPDATE, a conjunct drops all | 828.6 (892.3) | 25.5 (27.4) | -96.9 % (-97.0 to -96.8) | -96.9 % (-97.1 to -95.7) |
| an UPDATE, a conjunct keeps all, no row passes | 853.3 (915.3) | 834.9 (901.0) | -2.8 % (-4.1 to +2.2) | -1.8 % (-5.7 to +3.9) |
| an UPDATE, none on the key, no row passes | 823.2 (892.8) | 805.2 (876.8) | -2.2 % (-5.6 to +2.4) | -0.6 % (-7.5 to +6.7) |
| covered: a conjunct drops all | 119.3 (239.9) | 41.2 (43.2) | -65.6 % (-66.0 to -65.0) | -82.0 % (-84.3 to -79.0) |
| covered: a conjunct keeps a tenth | 270.7 (441.4) | 164.0 (318.5) | -39.5 % (-57.0 to -36.1) | -29.2 % (-60.4 to -21.6) |
| covered: a conjunct keeps all | 1,515.1 (1,660.1) | 1,580.0 (1,698.1) | +1.8 % (-1.0 to +6.4) | +3.0 % (-1.4 to +12.6) |
| covered: no conjunct on the key | 1,459.3 (1,626.5) | 1,537.0 (1,674.4) | +3.6 % (+0.1 to +6.9) | +2.9 % (-4.8 to +15.2) |
| one entry, no conjunct on the key | 18.2 (19.7) | 17.9 (19.2) | -2.2 % (-3.0 to -0.6) | -2.6 % (-4.9 to +2.3) |
| one entry, a conjunct keeps it | 19.0 (20.3) | 18.7 (20.0) | -1.7 % (-2.0 to -0.7) | -2.0 % (-2.9 to -0.7) |
| EXISTS 2000 x 100, a conjunct drops all | 64,157.7 (64,157.7) | 2,574.7 (2,764.1) | -96.0 % (-96.4 to -95.9) | -95.7 % (-96.1 to -95.3) |
| EXISTS 2000 x 100, a conjunct keeps all | 2,852.6 (2,996.7) | 2,963.8 (3,090.3) | +2.6 % (-0.8 to +8.6) | +1.2 % (-0.1 to +52.1) |

The first group reads 1,983 entries of `(acct, kd, grp)`; "covered" is an index with
`COVERING` columns; `2000 x 100` is 2,000 outer rows with 100 inner entries each. A
slow cell's block holds few statements, so its p99 is its slowest and no percentile.

- **An entry that fails costs no descent.** 1,983 are counted in
  `index_filtered` and none in `index_resolved`, which counted them all.
- **A covering clause already dropped such entries**, so its cells gain less, 40 to
  66 %: the key is compared as bytes where the covered value was decoded.
- **The `EXISTS` cell that keeps all** stops at its first passing row (S1), so its
  2,000 outer rows read 8 entries each and test every one.

## H4: where nothing is dropped

p50 change by load, the median of its three pairs; `*` where all three pairs are 5 %
or more worse, H4's bar inside one load.

| cell | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| a conjunct keeps all | +1.7 | +6.0 | +1.4 | +1.2 | +5.1 |
| three conjuncts keep all | +1.5 | +5.5 | +0.6 | +2.5 | +5.9* |
| no conjunct on the key | +0.9 | +4.3 | +1.0 | +2.1 | +6.8* |
| no conjunct on the key, no row passes | +0.1 | +9.8* | +1.4 | +1.0 | +9.0* |
| covered: a conjunct keeps all | +0.2 | +5.3* | +1.1 | +1.3 | +6.0 |
| covered: no conjunct on the key | +0.6 | +6.1 | +3.0 | +2.6 | +6.0* |
| EXISTS 2000 x 100, a conjunct keeps all | +1.8 | +1.5 | +5.3 | +1.3 | +6.3 |

Loads 2 and 5 are slower in every long cell together, so the lift belongs to the
server process and not to a statement. **The control**, 6 loads of the cells with no
conjunct on the key, run the one after the other:

| cell | old against old (`aa-nc.txt`), by load | median | old against new (`ab-nc.txt`), by load | median |
|---|---|---|---|---|
| no conjunct on the key | +1.5 -5.7 +7.6 +3.1 +0.0 -1.1 | +0.2 % | -3.6 +0.3 +1.1 +5.4 -1.0 +5.6 | +0.7 % |
| the same, no row passes | -2.1 -8.7 +0.9 +0.2 -0.6 +0.1 | -0.7 % | -9.2 +0.6 +1.3 +9.5* +1.4 +8.9* | +1.4 % |
| covered: no conjunct on the key | -1.0 -4.8 -1.0 -1.0 +1.4 -0.1 | -0.7 % | -6.1 +1.1 +1.3 +5.2 +0.1 +4.9 | +1.2 % |
| one entry, no conjunct on the key | +0.4 +0.1 +0.5 +0.1 +0.1 -0.1 | +0.2 % | -0.2 -0.2 -0.4 -0.3 -0.8 -0.5 | -0.5 % |

- One binary against itself differs by -8.7 to +7.6 % a load, the new one by -9.2 to
  +9.5 %. A load is no evidence at 5 %.
- **A loss of 1 to 2 % on a long run of entries is possible and not excluded**: the
  control's medians lie on both sides of zero, the new binary's three long cells all
  above it.
- **Q1 (a) stands on this reading**, B always on: a loss of that size against 40 to
  97 % where a conjunct drops entries.

## What the reading changed

The `EXISTS` cell that keeps all is the one that measures the test itself. Each form
answers alike; p50 change against the same old binary:

| form of the test | commit | p50 change |
|---|---|---|
| a `switch` over the operator | `fff0e195a` | +13.5 % (`switch.txt`) |
| a mask of admitted orders | not committed alone | +2.6 % (`mask.txt`) |
| the mask, asked outside the fallible path | `0a122a48b` | -0.6 % (`split.txt`), then +6.1 % (`final.txt`, `47c82fe95`, the same source) |
| no branch on the compare's result | `885c91b78` | +1.6 % (`flat.txt`), then +9.5 % (`final2.txt`), 3 loads of 5 past the bar |
| nine bytes compared without `memcmp` | `a299e0db6` | +2.6 % (`final3.txt`), no load past it |
| old against old | `e44c5cd2d` | +0.3 % (`aa.txt`) |

**The last form is kept for what the CPU counts, not for its time alone**
(`diagw.txt`, `diag.py`; two server loads, a statement):

| | old | `885c91b78` | nine-byte compare |
|---|---|---|---|
| branch misses, load 1 | 55,789 | 67,634 | 57,037 |
| branch misses, load 2 | 55,021 | 63,237 | 55,736 |
| cycles, load 1 | 12.67 M | 13.33 M | 13.23 M |
| cycles, load 2 | 12.65 M | 13.12 M | 12.63 M |
| p50, load 1 | 2,882 to 2,898 µs | 2,970 to 2,980 | 2,976 to 3,021 |
| p50, load 2 | 2,869 to 2,913 µs | 2,999 to 3,022 | 2,887 to 2,912 |

`memcmp` branches on where the two values first differ. The compare in its place
gives back those misses in both loads, and the time in one of the two.

## What S2 leaves for `CAP` and `SKIP`

`left.txt` (`left.py`), one server at `0a122a48b`, p50. Q0 asked for it.

| statement | by the index | by the walk |
|---|---|---|
| `st = 1`, 40,107 rows, index `(st)` | 14,299 µs | **10,672** |
| `st = 1 AND acct < 10`, index `(st, acct)` | **2,549** (36,120 of 40,107 entries dropped) | 3,665 |
| 100 rows by a range of `ts`, index `(st, ts)`, 5 values of `st`: every value by a range on it | 2,145 | 3,132 |
| the same, every value listed | **74** | - |
| the same range, index `(grp, ts)`, 2,000 values: every value by a range on it | 2,239 | 3,212 |

- **`CAP` keeps a use only where no conjunct drops entries**: a common value read
  whole costs a third more by its index than by the walk.
- **`SKIP`'s bar falls from the walk's 3.1 ms to about 2.1**, since a range that names
  every leading value now reads the whole index and resolves 100 rows. The list at 74
  µs is what a skip over 5 values can reach. No cell here estimates one over 2,000.

## Not measured, and cut

- **The overhead on C01 to C04**: measured at the milestone's close (S5).
- p25, server CPU and waits were not collected. One session on one core has no row
  lock and no commit to wait for.
- A string key's test, and pages not in memory.
- One control run was cut off by a time limit before its first reading and was run
  again whole.
- The stage's measurement took about 15 minutes in all, estimated from the runs' own
  times; its builds and three suite runs are not in that.
