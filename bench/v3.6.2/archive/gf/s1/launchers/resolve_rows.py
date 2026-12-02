#!/usr/bin/env python3
"""GF-S1's opening merge of origin/dev: each conflict holds a GF row and a GE
row on both sides. Keep GF's row from ours (HEAD, wf-gf) and GE's from theirs
(origin/dev), in the order of the side that had them.
usage: resolve_rows.py <file> <gf-prefix> <ge-prefix>"""
import sys

path, gf, ge = sys.argv[1], sys.argv[2], sys.argv[3]
src = open(path).read()
out, ours, theirs, state = [], [], [], 0
n = 0
for line in src.splitlines(keepends=True):
    if line.startswith("<<<<<<< "):
        state, ours, theirs = 1, [], []
    elif line.startswith("=======") and state == 1:
        state = 2
    elif line.startswith(">>>>>>> ") and state == 2:
        g = [l for l in ours if l.startswith(gf)]
        e = [l for l in theirs if l.startswith(ge)]
        assert len(g) == 1 and len(e) == 1 and len(ours) == 2 and len(theirs) == 2, (ours, theirs)
        # keep the order the side had them in
        out += [g[0], e[0]] if ours[0].startswith(gf) else [e[0], g[0]]
        state = 0
        n += 1
    elif state == 1:
        ours.append(line)
    elif state == 2:
        theirs.append(line)
    else:
        out.append(line)
assert state == 0 and n == 1, n
open(path, "w").write("".join(out))
print(path, "resolved", n)
