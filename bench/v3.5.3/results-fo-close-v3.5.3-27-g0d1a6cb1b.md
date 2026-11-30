# FO close: per-statement server CPU, no clause and a restating clause

Measured 2026-11-30 by CLA on `wf-fo`: A = `92c3b296d` (`v3.5.3-21-g92c3b296d`,
the commit FO opened from), B = `0d1a6cb1b` (`v3.5.3-27-g0d1a6cb1b`), both
`build-release`, `tools/fo_close.py`: one fresh server per arm and round
(`cores = 1`, `durability = relaxed`, 65,536 frames, data and WAL under
`$HOME/bench-runs/fo/close`), pinned to CPUs 0-7, a 20,000-row btree, 6,000
statements a cell over KWP, arms interleaved and their order alternated per
round, 8 rounds. Server CPU is every server thread's on-CPU time
(`/proc/<pid>/task/*/schedstat`) over a cell, per statement. No other
build or suite ran during the run. Time: about 5 minutes a run, 3 runs.

## Result (run 3, the tree landed)

| cell | A us/stmt (median) | B us/stmt (median) | B/A |
|---|---|---|---|
| read | 7.26 | 7.35 | 1.013 |
| update | 7.50 | 7.53 | 1.005 |
| insert | 5.94 | 6.04 | 1.017 |
| read, clause restating its plan (B) | 7.35 | 10.05 | 1.368 |
| update, clause restating its plan (B) | 7.53 | 8.37 | 1.112 |

rounds per cell: {('A', 'read'): [7.47, 7.3, 6.53, 6.81, 7.51, 7.21, 6.93, 7.3], ('A', 'update'): [7.42, 7.3, 7.5, 7.72, 7.49, 7.51, 7.32, 7.61], ('A', 'insert'): [5.93, 5.76, 6.18, 5.79, 5.95, 5.96, 5.83, 6.08], ('B', 'read'): [6.8, 7.53, 7.27, 7.55, 6.72, 7.35, 7.51, 7.34], ('B', 'update'): [7.45, 7.54, 7.63, 7.6, 7.53, 7.5, 7.58, 7.36], ('B', 'insert'): [5.9, 6.01, 6.12, 6.1, 6.07, 5.9, 6.08, 5.84], ('B', 'read+clause'): [9.94, 10.03, 10.42, 10.1, 10.17, 9.81, 10.07, 9.87], ('B', 'update+clause'): [8.36, 8.36, 8.51, 8.45, 8.75, 8.26, 8.38, 8.33]}

## Reading

- **FO-R6 holds within the noise**: a statement with no clause costs B
  +1.3 % (read), +0.5 % (update), +1.7 % (insert) at the median, each inside
  both arms' own round spread (A's read spans 6.53-7.51 us). CRUD weights
  (45/25/20/10) give about +1.1 %: a direction, not a gate.
- **Run 1 and 2 at `6a6788a5d`** put the read at +7.8 % (6 rounds) and +3.0 %
  (8 rounds), B never reaching A's lower mode (6.6-6.9 us). The clause
  section was then inline in `CompileBlock`; moving it to a `noinline, cold`
  lambda (`0d1a6cb1b`) returned B to both modes. Runs 1-2 are kept in
  `$HOME/bench-runs/fo/close/result-run{1,2}.txt`, not in the tree.
- **A clause's own cost**: a clause restating the plan the statement already
  runs costs +2.7 us a point read (+37 %) and +0.8 us a keyed update (+11 %).
  The read's clause compiles twice - the unpinned written order, the
  decline's fallback, and the pinned order (`step_compiler.cpp`, section
  1a0) - and resolves its bindings; the update builds a one-variant plan.
  Not optimized in FO: a clause is a per-execution choice, and FO-R6 covers
  the statement without one.
- **Not measured**: no delta against an earlier FO number (this is FO's
  first); no wait breakdown (one session, `relaxed`, no waits to break
  down); p0-p99 of single statements (the cell is CPU over a batch).
