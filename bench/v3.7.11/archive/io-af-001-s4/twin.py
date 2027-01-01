#!/usr/bin/env python3
"""tools/io_af_s2_window.py with the arm `o` (--bin-open, no key written) added to the part `close`."""
import sys
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-af-001/tools")
import io_af_s2_window as w  # noqa: E402
w.PARTS["close"] = ["o"] + w.PARTS["close"]
w.main()
