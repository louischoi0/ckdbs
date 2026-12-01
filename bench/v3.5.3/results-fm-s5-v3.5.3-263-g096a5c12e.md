# FM-S5: what no measurement explained - the unasked purge's two-core pass rate does not fall on this host, it runs at one pass in about nine seconds from the start; the other two entries need binaries this run did not build

**Thesis.** On the opening commit's binary (`5bb512ce6`), driven from
`wf-fm` at `096a5c12e` (`v3.5.3-263-g096a5c12e`): **KG-425 is not reproduced**.
DW's own two-core mix (`tools/dw_close.py part2 --mixes D-rec-2c`, 50,000
rows, two writers inserting and deleting, 120 s a cell) with
`index_purge_driver = on` ran **13 passes in 120 s - one or two between samples 7 to 12 s
apart, from the first sample on**, each reading about 60,000 entries; the
entry's fall, from one pass a second to one every two after 20 s to 40 s,
cannot show where the rate starts at one in about nine seconds. Its
candidate - a relation not offered while its own pass runs, so a pass longer
than the 1 s between offers waits for the offer after next - predicts a rate
set by the pass's own length, which this host's figures do not contradict and
do not test. KG-013 (DH's controls, A against B) and KG-053 (an AT-era
`update-disjoint` stall of about 0.4 s) are not run: each is a comparison of
two older binaries, and this run built one.

| field | value |
|---|---|
| date executed | 2026-12-01 17:06:03-17:10:26 UTC (a first attempt at 17:04:43 refused: the driver pinned its writers to CPUs 9 and 10, outside the session's affinity) |
| worktree, branch | `wf-fm` at `096a5c12e`; `tools/dw_close.py` given `--server-cpus` and `--writer-cpu-base` (defaults unchanged), uncommitted at the run and committed with this file |
| binary | the opening commit's (FM-S0: `5bb512ce6` with the host's Android diff, `Release`, sha256 `2482280d...5666`), as DW's `B` arm; no `A` arm |
| placement | the server on CPUs 2-3 at `cores = 2`, the two writers on CPUs 0 and 1 (DW's close: the server on 0-3, the writers on 9 and 10, a 24-CPU host) |
| work order | `instructions/v3.2.0/workorder-fm-costs-never-located.md` §4, FM-S5 |
| driver | `tools/dw_close.py part2 --bin-b <B> --mixes D-rec-2c --mix-seconds 120 --sample-s 10 --server-cpus 2-3 --writer-cpu-base 0` |
| device | `$HOME/bench-runs/fm/s5/` (`/dev/block/dm-60`, f2fs) |
| host | as FM-S0: aarch64 under PRoot, 4 CPUs in the affinity, no `perf`, no PMU |
| PostgreSQL floor | not measured: no counterpart for the purge driver |
| raw | `archive/fm-s5-v3.5.3-263-g096a5c12e/00-D-rec-2c-B-off.json`, `01-D-rec-2c-B-on.json`, `part2-meta.json` |

## 1. The two-core mix, the driver off and on

| arm | statements/s | server CPU a statement | writers' p99 | passes in 120 s | index entries at 120 s | pages allocated at 120 s |
|---|---|---|---|---|---|---|
| B-off | 2,471.5 | 310.6 us | 4,733.5 us / 4,317.7 us | 0 | 185,600 | 2,373 |
| B-on | 2,521.4 | 322.3 us | 4,755.7 us / 3,750.3 us | 13 | 53,541 | 2,049 |

Passes by sample, the driver on (cumulative; entries read; entries removed):

| t s | 10.0 | 21.4 | 33.1 | 44.8 | 56.2 | 67.5 | 78.8 | 90.5 | 101.7 | 113.0 | 120.0 |
|---|---|---|---|---|---|---|---|---|---|---|---|
| passes | 1 | 3 | 4 | 5 | 6 | 7 | 8 | 10 | 11 | 12 | 13 |
| read | 55,070 | 176,393 | 237,532 | 298,563 | 359,976 | 420,262 | 481,674 | 602,955 | 663,321 | 724,599 | 786,052 |
| removed | 5,008 | 26,084 | 37,059 | 47,924 | 59,125 | 69,249 | 80,462 | 101,352 | 111,514 | 122,594 | 133,859 |

The rate is flat from the first sample to the last: no fall. Each pass removed about
10,300 entries (133,859 over 13), a fifth of the 50,000 to 60,000 live ones,
the share at which the driver offers a relation (`index.md` §2.3, as the
review read it): at about 2,500 statements a second the writes set the pass
rate here, and a pass is never queued behind a running one, so the
candidate's regime - DW's close ran about 84,000 statements a second and 19
passes by 20 s - is never entered. That is why the run cannot test it. The index the
driver kept stays at 50,000 to 61,000 entries where the off arm's grew to
185,600. The driver's cost on this mix is +3.8 % server CPU a statement and
+2.0 % throughput, one cell each, no control: not a figure.

## 2. Waits

Not collected: DW's driver collects none, and the cell ran once an arm.
A gap against `bench/README.md`'s rule, named.

## 3. What was cut

- KG-013 and KG-053: two older binaries each (DH's A and B; AT's
  `f6f2073` and `df8cc5f`), at about 641 s a build here with the Android diff
  re-fitted to each, and their cells (eight cores, scenario 2, `update-disjoint`)
  beyond this host's four CPUs.
- KG-425 at DW's placement and on a host where a pass takes under a second:
  this host does not have it.
- Time: 4 min 23 s of the run, no build.
