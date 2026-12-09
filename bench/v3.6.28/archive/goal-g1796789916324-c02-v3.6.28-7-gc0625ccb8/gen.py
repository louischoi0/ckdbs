#!/usr/bin/env python3
"""results-src.md -> the results file: expands @@T:kind:cells@@ through tables2.py and the named placeholders from argv (KEY=VALUE or KEY=@file)."""
import re, subprocess, sys
from pathlib import Path
R = Path.home() / "bench-runs/g1796789916324"
s = (R / "results-src.md").read_text()
s = re.sub(r"@@T:(\w+):([^@]+)@@", lambda m: subprocess.run(["python3", str(R / "tables2.py"), m.group(1), *m.group(2).split()], capture_output=True, text=True, check=True).stdout.rstrip(), s)
for kv in sys.argv[2:]:
    k, v = kv.split("=", 1)
    if v.startswith("@"):
        v = Path(v[1:]).read_text().rstrip()
    s = s.replace(f"@@{k}@@", v)
left = re.findall(r"@@\w+@@", s)
if left:
    raise SystemExit(f"unfilled: {left}")
Path(sys.argv[1]).write_text(s)
