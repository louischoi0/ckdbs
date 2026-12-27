# Goal run G1798346882535: overhead A/B of four quiet-wrong cures, base `7526aea18` against `9e509236e`

## Conclusion

**No loss is resolved, and none is excluded below the device's own swing.**
At C02 the tip's three cells read 167,592 / 149,229 / 169,916 NOPM (mean
162,246) against the base's 185,168 / 111,372 / 140,194 (mean 145,578). The
base's own cells span 111,372 to 185,168, which is wider than any arm
difference. At C01 one tip cell reads 98,292 against the base's 119,312 and
100,959; the second tip cell was discarded by the harness's guard.

The insight is about the method, not the engine: under `DEV-ASIS` with 20 s
between cells the drive's probe fell from 26,258 syncs / 2 s before the first
cell to 5,636 to 13,128 before every later one, and each cell's rate follows
its place in the run order, not its arm. The first cell of the window (base)
is the highest of all. A delta of a few percent cannot be read from these
cells; the changes' success-path cost is one branch each by reading (below).

## Cells, in the order run

NOPM; p50 / p99 / p99.9 in ms per transaction type; server CPU in µs a
transaction (usr + sys); probe in syncs / 2 s before the cell.

| cell | arm | probe | NOPM | NewOrder | Payment | OrderStatus | StockLevel | Delivery | CPU |
|---|---|---|---|---|---|---|---|---|---|
| B1-C2 | base | 26,258 | 185,168 | 1.34 / 16.9 / 24.8 | 1.04 / 16.9 / 24.0 | 0.95 / 14.4 / 17.8 | 0.94 / 14.4 / 18.3 | 1.38 / 16.9 / 24.5 | 303 |
| T1-C2 | tip | 5,636 | 167,592 | 1.42 / 17.8 / 37.6 | 1.05 / 17.8 / 38.0 | 0.95 / 15.9 / 24.8 | 0.94 / 15.3 / 24.3 | 1.41 / 17.6 / 38.5 | 310 |
| T2-C2 | tip | 8,851 | 149,229 | 1.51 / 20.1 / 67.0 | 1.15 / 19.1 / 52.3 | 0.95 / 16.9 / 46.4 | 0.94 / 16.6 / 35.5 | 1.51 / 19.4 / 72.6 | 355 |
| B2-C2 | base | 8,555 | 111,372 | 1.73 / 32.4 / 60.4 | 1.32 / 31.7 / 51.2 | 0.95 / 21.7 / 41.7 | 0.94 / 21.8 / 44.4 | 1.72 / 28.5 / 58.0 | 333 |
| B1-C1 | base | 5,626 | 119,312 | 1.77 / 31.6 / 92.4 | 0.97 / 18.1 / 76.2 | 0.97 / 18.0 / 73.3 | 0.96 / 17.6 / 57.0 | 1.97 / 32.5 / 91.7 | 366 |
| T1-C1 | tip | 13,101 | 98,292 | 1.81 / 50.5 / 159.3 | 0.98 / 35.5 / 131.0 | 0.98 / 41.6 / 134.7 | 0.97 / 31.5 / 91.1 | 2.00 / 50.6 / 221.9 | 395 |
| T2-C1 | tip | 9,344 | discarded | - | - | - | - | - | - |
| B2-C1 | base | 9,316 | 100,959 | 1.79 / 45.1 / 189.7 | 0.98 / 31.9 / 146.8 | 0.98 / 33.1 / 167.3 | 0.97 / 25.5 / 92.5 | 1.98 / 46.4 / 168.3 | 380 |
| T3-C2 | tip | 13,128 | 169,916 | 1.42 / 17.5 / 37.9 | 1.07 / 17.4 / 38.3 | 0.95 / 14.8 / 24.7 | 0.95 / 14.7 / 24.7 | 1.43 / 17.6 / 39.6 | 314 |
| B3-C2 | base | 9,259 | 140,194 | 1.56 / 21.8 / 53.0 | 1.12 / 21.1 / 52.1 | 0.95 / 17.2 / 40.0 | 0.94 / 16.6 / 35.7 | 1.56 / 22.0 / 57.6 | 316 |

T2-C1 was stopped at 106 s by the guard: foreign writes of 465 MiB by a
`bash` process of another session (limit 256 MiB).

## Waits

`sys.wait_stats` over each window, ms summed over the sessions.

| cell | arm | `commit.wal_flush` ms (count) | `app.lock_wait` ms (count) |
|---|---|---|---|
| B1-C2 | base | 1,360,358 (812,388) | 244,111 (434,601) |
| T1-C2 | tip | 1,409,577 (735,413) | 226,696 (394,428) |
| T2-C2 | tip | 1,442,410 (654,908) | 214,934 (346,823) |
| B2-C2 | base | 1,564,974 (489,528) | 158,438 (249,560) |
| T3-C2 | tip | 1,405,666 (745,644) | 227,099 (398,544) |
| B3-C2 | base | 1,496,149 (615,330) | 188,964 (323,866) |
| B1-C1 | base | 1,671,249 (525,702) | not in the top entries read |
| T1-C1 | tip | 1,725,619 (432,969) | not in the top entries read |
| B2-C1 | base | 1,717,367 (444,648) | not in the top entries read |

Every cell is bound by the log's flush: the wait a flush grows as the rate
falls, in both arms alike, which is the drive's state and not an arm's.

## Against this engine's previous number

`bench/v3.7.5/results-goal-g1798165042035-four-scenarios.md` reads dev's C02
at 152,828 to 159,232 over 120 + 600 s cells; this file's base cells read
111,372 to 185,168 over 30 + 120 s. The windows differ, so the figures are
not compared further.

## By reading: what each change adds to a path that succeeds

- Assertion admission: one `lowered_.empty()` under the directory latch the
  admission already holds; no assertion is declared in these scenarios.
- `VerifyTupleAt` and `ResolveIndexedRow`: one branch on a tuple header
  already read, on heap relations.
- Rollback and commit: one flag test each.

## Stamp

| | |
|---|---|
| Date | 2026-12-27, 05:41 to 06:13 UTC |
| Version | tip `v3.7.6-41-g9e509236e`; base `v3.7.6-37-g7526aea18` |
| Method | **`DEV-ASIS`**: a device probe a cell, 20 s between cells (90 s before T3-C2), no gate. Adopted by CLA under the auto gate; the operator named none |
| Cells | one rep, 30 s ramp-up + 120 s; order B T T B at C02, B T T B at C01, then T B at C02 |
| Rig | the copy of `db-perf-archive`'s harness at `~/bench-runs/g1798165042035/dpa`, config `KDS-v3.7.0-JI` (templates `only-dlw`, layout `mixed`), `--binary` per arm |
| Binaries | base sha256 `e137ff82...`, tip `00092753...`, release, `-DKDS_EXTENSIONS=bucket` |
| Lock | every cell ran under `mlock measure`; the first crossing waited 3 min 12 s for this run's own suite (queued 05:38:28, started 05:41:40) |
| Cut | C03 and C04 not run; one rep a cell; ASH, p0 and p25 not collected (the time limit of the run) |
| Raw | `~/bench-runs/g1798346882535/` (`cells.txt` names each cell's directory) |
