#!/usr/bin/env python3
"""mkresults.py <template.md> <run-root> <out.md>: a results file from its template.

`@@COMPARE@@` becomes compare.py's tables and `@@SUMMARY@@` summ.py's, both
from <run-root>; everything else is the template's text.
"""
import subprocess, sys
F = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-fn/bench/v3.5.3/archive/fn/"
tpl, root, out = sys.argv[1:4]
summ = subprocess.run(["python3", F + "summ.py", root, "--json", root + "/summ.json"], capture_output=True, text=True, check=True).stdout
comp = subprocess.run(["python3", F + "compare.py", root + "/summ.json"], capture_output=True, text=True, check=True).stdout
with open(tpl) as f:
    text = f.read()
assert "@@COMPARE@@" in text and "@@SUMMARY@@" in text
with open(out, "w") as f:
    f.write(text.replace("@@COMPARE@@", comp.strip()).replace("@@SUMMARY@@", summ.strip()))
print("wrote", out)
