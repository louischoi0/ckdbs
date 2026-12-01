# FD's close - the interleaved A/B over FD's code change

Measured 2026-11-30 on `wf-fd`: **A** the opening commit `b4a5e983c`
(`v3.5.3-97-gb4a5e983c`), **B** FD's last commit before the close's sync with
`origin/dev`, `8620282c9` (`v3.5.3-103-g8620282c9`), so the A/B holds FD's
change alone and none of the 20 commits the sync brought. Each a release
build (`CMAKE_BUILD_TYPE=Release`) of a `git archive` of its commit under
`$HOME/bench-runs/fd/src-{A,B}`, the binaries copied. Driver
`tools/db_close.py` (DB's, unmodified): per cell a fresh server and data
file, A then B, round after round, 3 s warm-up and a 15 s window, 4 clients,
port 27533, the driver and every server it starts pinned to CPUs 0-7
(`taskset -c 0-7`; the clients share those CPUs with the server). xfs.

**What FD's change is.** Memory-only counters: two array adds per WAL
append (`WalStats::kind_records`, `kind_bytes`), one compare per published
in-flight id, three counters per id window and burn, and the `SHOW META`
fields printing them; and two deletions (FD-S2). Nothing on a read's path.

**Cut, to fit the hour**: three rounds, two core counts, three cells (the
four CRUD axes less delete: no delete workload exists in
`tools/db_s0_premise.py`), no recovery cell (FD-S1 measured the mount). Time:
two release builds about 8 min, the A/B 15 min.

## Results (medians of three rounds; latency client-side, us)

| cell | A stmt/s | B stmt/s | A server CPU us/stmt | B server CPU us/stmt | A p0 / p25 / p50 / p90 / p99 | B p0 / p25 / p50 / p90 / p99 |
|---|---|---|---|---|---|---|
| select-pk 10K, 1 core | 106,059 | 106,139 | 6.16 | 6.14 | 13.4 / 27.0 / 34.7 / 56.4 / 83.8 | 13.5 / 26.9 / 34.6 / 56.4 / 83.5 |
| select-pk 10K, 4 cores | 105,749 | 105,452 | 7.48 | 7.41 | 15.0 / 27.1 / 35.0 / 56.8 / 84.5 | 14.9 / 27.1 / 35.1 / 56.9 / 84.6 |
| update-lit 10K, 1 core | 7,724 | 10,625 | 9.84 | 10.73 | 129.4 / 257.3 / 271.1 / 371.8 / 599.3 | 128.1 / 256.5 / 270.1 / 387.8 / 1009.2 |
| update-lit 10K, 4 cores | 15,263 | 15,372 | 15.69 | 15.40 | 132.5 / 218.4 / 229.3 / 298.0 / 470.3 | 130.4 / 218.2 / 227.0 / 299.1 / 464.0 |
| insert, 1 core | 10,988 | 10,312 | 9.17 | 8.07 | 125.6 / 255.1 / 269.1 / 381.7 / 806.7 | 126.9 / 254.7 / 267.0 / 367.7 / 593.0 |
| insert, 4 cores | 15,003 | 15,155 | 15.88 | 14.91 | 132.2 / 218.8 / 228.9 / 303.1 / 512.2 | 128.0 / 218.5 / 227.6 / 301.3 / 488.2 |

`bad` (a reply other than the cell's tag): 0 everywhere but update-lit at 4
cores, 2 of A's rounds and 1 a round of B's. Host load at each run's end
1.56 to 4.76 (`loadavg` per line in `ab.jsonl`).

**Waits.** Not broken down here: no cell changed a p50 by more than 1 %,
so no wait moved enough to attribute; each line of `ab.jsonl` carries its
`sys.wait_stats` deltas.

## Reading

**No regression is shown, and the floor is the one-core write cells'.**
The reads, every axis at four cores and every cell's p25 and p50 are
within 1 % between A and B. The one-core write cells' throughput and server
CPU per statement swing round to round with either sign and more than any
difference between A and B - update-lit at one core ran 4,305 / 7,724 /
13,046 statements a second under A and 6,952 / 10,625 / 13,125 under B,
with p50 constant near 270 us, so the clients (on the server's CPUs) set
the rate, not the server - and server CPU a statement went +9 % and +1 %
on update-lit's second and third rounds and -18 % and -5 % on insert's.
Estimate: FD's added cost is two adds per log append and one compare per
`BEGIN`, below 1 % of a write's server CPU (basis: the change's code;
confidence: medium), and below this run's one-core floor (about +/-10 %).
Against this engine's own previous number: FB's close
(`results-fb-close-v3.5.3-91-g8a471bcc9.md`) measured other cells; no
same-shape figure is compared here.
