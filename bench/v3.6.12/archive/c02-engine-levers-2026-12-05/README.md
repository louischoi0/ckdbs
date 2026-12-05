# The raw material of the C02 engine-levers research, 2026-12-05

This directory holds what the agents of a read-only research run produced
on 2026-12-05: their structured outputs, two investigators' running notes,
the three workflow scripts as run, and the python files they wrote for
their arithmetic. The report that reads it is
`instructions/v3.6.0/c02-engine-levers-2026-12-05.md`; this file says only
what each file is.

- **Nothing here is a measurement of this research.** No server, benchmark
  or test was run and nothing was built. The figures the files quote were
  measured by the perf archive's case `DBC-C02-ICR-KDS-0015` (revision 2,
  the `v3.6.12` binary; run directory
  `~/bench-runs/dpa/runs/20261204-215506/`; archive repository
  `db-perf-archive` at `c59c530`) and by the other cases they name. Every
  gain in every file is an estimate.
- **The engine source the files cite** was read on the detached worktree
  `c02-engine-research` at `90716c791` (`v3.6.12`). A `path:line` in a
  file is at that commit.
- **The files are as the agents produced them.** No JSON file and no
  script was edited, re-run or recomputed when it was copied here on
  worktree `c02-engine-levers-report` from `c2581e94d`. The scripts read
  absolute paths under `~/bench-runs/dpa/` and under the session's scratch
  directory; they are kept as a record of the arithmetic, not as a
  runnable suite.
- **The directory sits under `bench/v3.6.12/`** because `v3.6.12` is the
  version whose binary the case measured and whose source was read. It is
  not a results file and carries no Stamp. The placement is CLA's choice
  and the operator's to change.
- **The directory decides nothing.** A lever named in a file is not
  opened by it.

## The structured outputs

Each `.json` file is one agent's final output in the schema its workflow
script gave it (`workflow/c02-engine-levers.js`: `FINDINGS`, `VERDICTS`,
`COMPOSE`). In a lever's range the unit is milliseconds cut from a terminal
transaction's 5.25 ms cycle. **Where a verdict corrects a finding, the
verdict's range is the one the report uses.**

| file | what it is |
|---|---|
| `compose-four-areas.json` | the composition agent's output over **four** areas (device-write-load, hot-row, latches, delivery): the baseline model, 22 ranked levers, packages A to D, 9 binding constraints, 16 contradictions with the reading kept, 18 gaps. reactor-cpu and commit-path are not in it |
| `device-write-load.findings.json` | the investigator: the device's byte account, 8 levers (CKPT-1, BODY-1, CKPT-2, CKPT-3, LOG-1, REC-1, SPLIT-1, LOGLVL-1), 13 rejected ideas, 12 unverified items |
| `device-write-load.verdict.json` | the adversarial verifier: 8 verdicts, 11 figure corrections, 6 missed levers |
| `hot-row.findings.json` | the investigator: the `oc_warehouse` and `oc_district` waits, 7 levers (HOT-1 to HOT-7), 11 rejected ideas, 9 unverified items |
| `hot-row.verdict.json` | the verifier: 7 verdicts, 10 figure corrections, 7 missed levers |
| `latches.findings.json` | the investigator: the frame-table, window, lock-partition and page latches, 6 levers (LATCH-1, WINDOW-1, WINDOW-2, FRAME-1, LOCKPART-1, WINDOW-3), 10 rejected ideas, 12 unverified items |
| `latches.verdict.json` | the verifier: 6 verdicts, 11 figure corrections, 6 missed levers |
| `delivery.findings.json` | the investigator: the Delivery pipeline and the oldest-order walk, 5 levers (DLV-1 to DLV-5), 12 rejected ideas, 12 unverified items |
| `delivery.verdict.json` | the verifier: 5 verdicts (2 refuted), 9 figure corrections, 5 missed levers |
| `reactor-cpu.findings.json` | the investigator of the **second** run (the first was stopped): 5 levers (REACT-HOL-1, REACT-PARK-1, LATCH-SYS-1, TXN-RO-1, WIRE-CALL-1), 9 rejected ideas, 11 unverified items |
| `reactor-cpu.verdict.json` | the verifier: 5 verdicts, 9 figure corrections, 6 missed levers. Verified, and outside the composition |

There is no `commit-path.findings.json` and no `commit-path.verdict.json`:
that area's investigator was stopped twice by the API's safeguards and
returned no structured output. The two verifiers started on its notes
(`workflow/c02-commit-verify.js`) were still running when the files were
copied here at 2026-12-05 05:25 UTC (`[measured]`, file times: their
output in the session's scratch directory is dated 05:26 UTC); nothing of
theirs is here.

## The running notes

| file | what it is |
|---|---|
| `commit-path.investigator-notes.md` | the stopped commit-path investigator's running notes: the commit protocol as read in the source, the wait spans and sync counts of the four runs, the per-second rate's two states, the sync gate sampled at the rolls, the checkpoint's share, the device bytes by writer, and the PostgreSQL case beside them. **No verifier has checked a line of it** |
| `reactor-cpu.investigator-notes.md` | the reactor-cpu investigator's running notes, behind `reactor-cpu.findings.json` |

The notes file `reactor-cpu.verdict.json` names for its verifier
(`notes-verify-reactor-cpu.md`) was not copied here.

## The workflow scripts

As run in the interactive session; each holds the prompts its agents were
given.

| file | what it is |
|---|---|
| `workflow/c02-engine-levers.js` | the first run: the task frame every agent received (with the figures later corrected - the report's §3.3), six areas each investigated and then verified, and the composition's prompt; 13 agents |
| `workflow/c02-engine-levers-rerun.js` | the second run of commit-path and reactor-cpu after the first investigators were stopped; adds the instruction to keep running notes |
| `workflow/c02-commit-verify.js` | two verifiers with different lenses (evidence and arithmetic; correctness, durability and prior work) on the commit path's notes and on five levers passed as arguments. The five levers are in no file here; the report's §5.2 records them |

## The scripts

`scripts/` holds 92 python files: the agents' arithmetic over the reps'
`driver.json`, `collect.json` and `engine.log`, as they stood in the
session's scratch directory when copied. A file that sat in a scratch
subdirectory carries that subdirectory's name as a prefix joined by `__`.
**The agent named for a prefix is the one the JSON files cite for it;
where no JSON file cites a group, the attribution is by the files' content
only and is `[assumed]`.**

| group | files | what it is |
|---|---|---|
| no prefix | 49: `a.py`, `a1.py` to `a7.py`, `b.py`, `bytes.py`, `c.py`, `c1.py` to `c4.py`, `d.py`, `e.py`, `ev.py`, `f.py`, `fin.py`, `g.py`, `gate.py`, `h.py`, `half.py`, `i.py`, `j.py`, `lw.py`, `m.py`, `meta.py`, `mva.py`, `os.py`, `p1.py` to `p6.py`, `rel.py`, `roll.py`, `rx_ss.py`, `rx_ss2.py`, `rx_w5.py`, `rx_ws.py`, `sim.py`, `ts.py`, `ts2.py` to `ts5.py` | the scratch directory's root, shared by several agents. The JSON files cite `ts5.py` (device-write-load) and `rel.py` and `sim.py` (hot-row). **A name here may be the last writer's file, not the citing agent's**: the hot-row investigator reports that another agent's file replaced its `sim.py`, and rebuilt its model as `hotrow__hr_model.py`. The `rx_` files read as the reactor-cpu area's `[assumed]` |
| `commit__` | 11: `attrib`, `ck`, `elastic`, `meta`, `phase`, `rel`, `rolls`, `rolls2`, `series`, `spans`, `timeline` | the commit-path investigator's, behind `commit-path.investigator-notes.md` |
| `compose__` | 8: `base`, `dlv`, `dlv2`, `dlv3`, `m2`, `need`, `pkg`, `pkg85` | the composition agent's: the cycle model, the Delivery fluid model, the packages (with the device term capped at 0.85 ms in `pkg85`) and what +40 % needs |
| `hotrow__` | 2: `hr_model`, `hr_model_g` | the hot-row investigator's discrete-event model of the two row queues |
| `verify-hotrow__` | 3: `m`, `mva`, `run1` | the hot-row verifier's: the re-run of the model with an all-or-nothing claim, and an independent MVA |
| `v__` | 3: `a`, `tl`, `ts` | a verifier's; cited by no JSON file, attribution `[assumed]` |
| `vc__` | 8: `eta`, `lat`, `os`, `pg`, `phase`, `rollstall`, `spans`, `ss` | cited by no JSON file; reads as verification work on the commit path's notes `[assumed]` |
| `vcp__` | 6: `body`, `bucket`, `ev1`, `gatex`, `phases`, `view` | as `vc__` `[assumed]` |
| `vreact__` | 2: `m`, `s1` | cited by no JSON file; reads as the reactor-cpu verifier's `[assumed]` |
