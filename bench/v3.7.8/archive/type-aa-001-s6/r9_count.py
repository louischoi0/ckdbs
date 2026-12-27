#!/usr/bin/env python3
"""`PLAN-AB-001-S4`'s count_ab.py (user instructions and cycles a statement, or
`perf record` with --record) over r9_ab.py's cells; `--cells a,b` keeps some."""
import multiprocessing as mp
import sys

import r9_ab
import count_ab

if __name__ == "__main__":
    if "--cells" in sys.argv:
        at = sys.argv.index("--cells")
        keep = sys.argv[at + 1].split(",")
        r9_ab.ab.CELLS = {c: f for c, f in r9_ab.ab.CELLS.items() if c in keep}
        del sys.argv[at:at + 2]
    mp.set_start_method("fork")
    count_ab.main()
