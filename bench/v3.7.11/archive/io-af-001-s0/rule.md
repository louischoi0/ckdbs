# IO-AF-001-S0: how the run is read, written before it

Written after the smoke run (one round of 0.5 s slices, which set the rig) and
before the run that counts.

1. **Pairs.** A pair is one round's `cold` against the same round's `warm`, one
   shape and one slice kind. Three rounds, three pairs; a claim holds only if it
   holds in each.
2. **H1, H2**, a shape at a time. The step's part: `read_share` of the `cold`
   closed slice (`io.page_read` and `io.var_heap_read` over the statements' own
   time; the write's, open only, from its open slice). Refuted where it is below a third in every
   round. The neighbours' part: the never-miss sessions' p99 in the open slice,
   `cold` against `pool`; it stands where every `cold` round is above the
   highest `pool` round.
3. **Q1 (a)**, S1's to apply: `cold` over `warm` at the statement's p50 (closed)
   or at the never-miss sessions' p99 (open), 1.30 or more in each pair.
4. **`ask` is a hint at the room, not a forecast.** It is reported beside `cold`
   and decides nothing.
5. A slice with an error or a wrong row count is void and named. A p99 over fewer
   than 100 statements is a slice's slowest or near it and is marked so.
6. The last round's ASH and `sys.wait_stats` deltas are the waits.
