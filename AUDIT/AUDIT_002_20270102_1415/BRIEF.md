# Brief for the hunters of AUDIT_002

Tree: this worktree, commit `08b0c1efe` (`v3.7.12`), C++20 OLTP storage engine.
`CLAUDE.md` is the map, `docs/spec/` the contract. AUDIT_001 (extracted at
`/tmp/claude-a1/AUDIT/AUDIT_001_20270102_1143/`, `INDEX.md` lists its 212
findings) read every line of the same commit slice by slice. AUDIT_002 hunts
what slice reading misses: WRONG ANSWERS WITH NO ERROR, across subsystems,
shown by running the server.

## Rules

- Do not repeat AUDIT_001: read `INDEX.md` first, and grep
  `docs/inflight/known-gaps.md`, `docs/inflight/bugs/`, `docs/pending/` before
  writing a finding up. A known defect met again is one line.
- Do not edit `src/`, `include/`, `tests/`. No commits, no git operations, no
  sub-agents. Write only your findings file, your scripts under `repro/`, and
  data under `$HOME/bench-runs/audit-002/<your name>/` (disk, never /tmp).
  Delete data directories at the end, keep scripts and short outputs.
- Server binaries of this commit exist already, do not build:
  `$HOME/bench-runs/audit-001/build/kds_server` (Debug) and the Release one
  beside it. Helper: AUDIT_001's `repro/srv.py` (copy it and change its base
  directory); wire client `tools/kwp.py`.
- Run every server-driving script as
  `/home/ukjin/workspaces/orchestration/bin/mlock build -- <command>`, each at
  most 5 minutes, at most 4 CPU-bound processes. Kill only pids the script
  started; never kill by name. Use your own port range (given in the prompt).
- A finding needs: a minimal reproduction, expected against actual output, the
  root cause as `path:line`, a control that passes, a fix proposal with its
  trade-off. A suspicion that did not reproduce goes under "Not reproduced",
  with what was tried.
- Spend: about 70 tool calls at most. Keep each tool output under 150 lines.
  Save the findings file as you go.
- All files in English, no mental-state words, no first person.

## Output

`findings/<name>.md`: `## Coverage` (what ran: counts, seeds, shapes; what was
read), `## Findings` (most severe first), `## Known defects met again`,
`## Not reproduced`, `## Checked and sound`. Final message: at most 20 lines.
