# Commit-path verdicts - arrived after the report was written

2026-12-05 05:50 UTC (corrected 05:54 UTC: the line first read 05:52, a time not read from the clock)

`commit-path.verdict-evidence.json` and `commit-path.verdict-correctness.json`
are the structured outputs of the two verifiers that attacked the commit-path
investigator's notes (`commit-path.investigator-notes.md`) and the five levers
the coordinator drew from them (COMMIT-1 to COMMIT-5). Their output was written at
05:26 UTC on 2026-12-05 (first written here as 05:24), after
`instructions/v3.6.0/c02-engine-levers-2026-12-05.md` was begun, and **nothing
of theirs is in that report or in `compose-four-areas.json`**. The verifiers'
own running notes are `commit-path.verifier-evidence-notes.md` and
`commit-path.verifier-correctness-notes.md`; `reactor-cpu.verifier-notes.md`
is the reactor-cpu verifier's.

Read on worktree `c02-engine-research` at `90716c791` (`v3.6.12`), nothing
built, run or measured. Each lever's verdict and corrected cut of the 5.25 ms
terminal cycle, evidence lens / correctness lens:

| lever | evidence lens | correctness lens |
|---|---|---|
| COMMIT-1 `checkpoint_interval_ms` 5,000 to 30,000 | confirmed, 0.25 to 0.8 ms | confirmed, 0.15 to 0.45 ms |
| COMMIT-2 a checkpoint run paced and synced once | weakened, 0.1 to 0.4 ms | weakened, 0.1 to 0.35 ms |
| COMMIT-3 the next segment's body not zero-filled on the log's device | weakened, 0 to 0.6 ms | weakened, 0 to 0.5 ms |
| COMMIT-4 the log written direct and write-through (WAL-AA-001) | confirmed, 0 to 0.8 ms | confirmed, 0 to 0.3 ms |
| COMMIT-5 the data file written direct (IO-AB-001) | weakened, 0 to 0.15 ms | weakened, 0 to 0.2 ms |

One citation of the coordinator's was wrong: the switch `KDS_WAL_SEGMENT_POOL`
named in COMMIT-3 has no hit in `src/`, `include/`, CMake or `kds.conf.sample`
at `90716c791` (both verifiers).

A composition over all six areas had not been run when this file was written.
