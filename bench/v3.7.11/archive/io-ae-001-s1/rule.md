# IO-AE-001-S1's reading rule, written at 03:42 on 2027-01-01 (KST), before run 1's first slice (server up 03:43:01). This line was corrected after run 3, which is why the file's own timestamp is later; the rules below are as first written

Q1 as marked (the order's §4a): 5 % of throughput or p99 in each of 3 interleaved
pairs, p50 no worse. A pair is an arm and its own round's base at the same
`cores` and K.

1. **p99, open arms**: `writer_late.p99(B)/p99(A) <= 0.95` in each of the three
   rounds. **Throughput, closed arms**: `batches_s(TB)/batches_s(TA) >= 1.05` in
   each. The point readers' p99 (`hot_late`) is read the same way and named
   apart: it is H1's "sessions on its core".
2. **p50 no worse**: the arm's median p50 over the rounds is not above the
   base's largest p50 of the three, for the writer and for the point readers.
   A closed cell's p50 is the writer's service time.
3. A pair where either side has `unsent` batches has a p99 that reads low: it is
   marked, and a cell passes only if the unmarked reading of rule 1 stands
   without it or the unsent are on the base's side.
4. One cell is enough for Q1. With 30 or so cells a cell that passes alone, its
   neighbours in gap not following, is named as possibly chance. Under no effect
   three independent ratios fall on one side one time in eight before the 5 %.
5. H2 is read over gaps 0, 1, 10, 100. H3 is O10 against B10: reads on a core
   and parks. C10 is a wrong ask's cost and is not a gate cell.
6. Errors or wrong replies void a slice.
