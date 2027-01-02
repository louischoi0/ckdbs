#!/usr/bin/env python3
"""IO-AF-001-S4's overhead: `tools/vheap_aa_001_close.py`'s `oltpc` part over this milestone's two
binaries, and C03 in a form that repeats: 10 warehouses under a pool of 32,768 frames (256 MiB) with the
volume read into the operating system's cache once the server is up, so a pool miss is a copy, the
case the window taxes (its read is first asked without waiting)."""
import contextlib
import os
import sys
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-af-001/tools")
import key_ab_001_close as ka  # noqa: E402
import vheap_aa_001_close as v  # noqa: E402
plain = ka.server


@contextlib.contextmanager
def server(args, arm, base, cores, frames, extra=""):
    with plain(args, arm, base, cores, frames, extra) as s:
        if frames == 32768:
            with open(f"{args.workdir}/run/kds.db", "rb", buffering=0) as f:
                while f.read(1 << 22):
                    pass
        yield s

ka.server = server
v.main()
