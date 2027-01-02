# 42-concurrency: isolation and declared invariants under multi-session stress

Tree `08b0c1efe` (`v3.7.12`), worktree `goal-1798804801506-r2`. STATUS: in progress.

## Coverage

Ran so far (Release binary): `s42_cas.py` 2 cores btree, `s42_bank.py` 2 cores btree,
`s42_call.py` 2 cores btree, `s42_ddl.py` 2 cores btree, `s42_uni.py` 4 cores heap. No violation.

## Findings

### 42-1 (risk, low, confirmed): a wait on a key window or a unique key is refused in the name of a bound assertion that does not exist

Repro `repro/r42_1_waitname.py`. The refusal names "a bound assertion's
group" for every key unit that is not a row's (`src/server/command_dispatcher.cpp:548`),
so an `UPDATE` that waits on a key window or on a unique key is told of an
assertion on a relation that has none. The answer is right; the text misleads
an operator. Proposal: name the unit's kind. Not built.

## Known defects met again

## Not reproduced

## Checked and sound


**Stopped at 2027-01-02 15:28 (KST)** by the run's 85 % budget line, before the
hunter's own close. Empty sections above were not reached; they are not a pass.
