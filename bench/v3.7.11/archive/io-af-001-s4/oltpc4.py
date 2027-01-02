#!/usr/bin/env python3
"""`oltpc.py` with a fourth arm, `F`: B's binary with the window off, which splits a cost of the
window from one of the build. `--report` prints B against A and A2, then F against them, then B against F."""
import json
import os
import sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-af-001/tools")
import key_ab_001_close as ka  # noqa: E402
if "--report" in sys.argv:
    rows = json.load(open(sys.argv[-1]))
    tx = [r for r in rows if r["part"] == "oltpc"]
    for title, base, new in (("B (16 pages)", ("A", "A2"), "B"), ("F (off)", ("A", "A2"), "F"), ("B, F as the base", ("F",), "B")):
        for c in dict.fromkeys(r["config"] for r in tx):
            mine = [dict(r, arm="B" if r["arm"] == new else r["arm"]) for r in tx if r["config"] == c and r["arm"] in base + (new,)]
            if base == ("F",):
                mine = [dict(r, arm="A" if r["arm"] == "F" else r["arm"]) for r in mine] + [dict(r, arm="A2") for r in mine if r["arm"] == "F"]
            print(f"\n######## {title}", end="")
            ka.compare(mine, c, ka.outside)
    sys.exit()
ka.ARMS = ("A", "A2", "B", "F")
ka.turned = lambda r: ka.ARMS[r % 4:] + ka.ARMS[:r % 4]
ka.binary = lambda args, arm: args.b if arm in ("B", "F") else args.a
plain = ka.server
ka.server = lambda args, arm, base, cores, frames, extra="": plain(
    args, arm, base, cores, frames, extra + ("read_ahead_pages = 0\n" if arm == "F" else ""))
import vheap_aa_001_close as v  # noqa: E402
v.main()
