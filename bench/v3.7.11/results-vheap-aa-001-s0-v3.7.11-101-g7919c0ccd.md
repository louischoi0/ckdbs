# VHEAP-AA-001-S0 - what releasing a spilled value costs, read off the retire that already does it

**H5 holds.** A release logs about 25 bytes. The first on a page that owes an
image logs the page's image too, which for random bytes is a page: 3,437.6 B a
value at two values a page, 8,239.6 B at one. Where the page has left the pool
it is read back, one read a page.

No engine code was changed: a premise, not an A/B of builds.

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-vheap-aa-001-superseded-values-given-back.md`, S0: H5; the census is `vheap-aa-001-s0-census.md` |
| Worktree | `wf-vheap-aa-001` at `7919c0ccd` (`v3.7.11-101-g7919c0ccd`); the probe uncommitted at the time, committed with this file |
| Server | `Release`, built at `c922fdb6b` by IO-AF-001-S2 and copied; `src`, `include`, `contrib` and `CMakeLists.txt` do not differ from `7919c0ccd`. sha256 `824bd486beab05f8...` |
| Method | **`DEV-ASIS`**. CLA's proposal, adopted under auto gate (runner run 1798757636160), not the operator's. The figures are log bytes and page counts, not times |
| Host | the ukjin workstation, load average 0.2 to 0.6; the server not pinned |
| Shape | `cores = 1`, `checkpoint_interval_ms = 0`, one client; `bytea` of random bytes; pool 65,536 frames, 384 in `evicted` |
| Window | 2027-01-01 07:58 to 08:01 (KST), four runs under `mlock measure` |
| Raw | `archive/vheap-aa-001-s0/`: `release_cost.py`, `release_cost-run2.txt` to `-run5.txt` |

## How it is read

Nothing releases a superseded value yet, so the retire of a deleted row stands
in. Two relations of the same rows, one whose value spills and one whose value
stays inline, are each deleted whole; the spilled one's log less the inline
one's, from before the `DELETE` until the driver is done, is the releases.

- `created`: just loaded, no var-heap page owes an image.
- `written`: after `SYNC`, every page owes one.
- `evicted`: after `SYNC` and a restart into 384 frames, for 1,000 pages.

## Figures

Log a value released. The runs agree to the tenth of a byte, but for `written`
at 200 B.

| value x rows | pages | created | written | images, written | evicted | images, evicted |
|---|---|---|---|---|---|---|
| 200 B x 8,000 | 206 | 24.8 B | 225.6 B (228.1 in run 4) | 205 | not run | - |
| 3,072 B x 2,000 | 1,000 | 24.8 B | 3,437.6 B | 999 | 3,448.6 B | 1,020 |
| 8,000 B x 1,000 | 1,000 | 26.3 B | 8,239.6 B | 999 | 8,253.0 B | 1,014 |

Beside it, the log of one `UPDATE` that assigns every value: 588.4 B a value
(2.94 times its bytes), 7,381.1 B (2.40) and 16,449.1 B (2.06). It was read on a
fresh relation, so a ratio against `written` or `evicted` is between two states.

Pages read, `evicted`: 1,027 and 1,015 misses after the `DELETE`'s reply in
run 4, for 1,000 pages. In run 5 the retire had begun before the reply, so the
same count read 0 and 7: it says nothing there, and one run of the four carries
the read.

## Limits

- **CPU is not read.** A value's share came out between -8 and +21 us, which is
  the noise of the subtraction; the lines stay in the raw files.
- `evicted` ran in two runs. **Runs 2 and 3 stopped there**: the probe asked for
  256 frames, under the volume's floor of 384. Their other cells are whole.
- **A first run is not kept.** The probe's first version read its window from
  the `DELETE`'s reply, which lost a retire that had begun before it (8,000 B
  after a restart read 0.0 B). The window was moved, its output removed, and
  these four runs replace it. Its other cells were within 5 % of these.
- One core, one client, random bytes: a compressible value's image packs
  smaller. Throughput and latency are not read; the overhead is the close's.
- ASH was not collected: no cell here is a scenario's.
