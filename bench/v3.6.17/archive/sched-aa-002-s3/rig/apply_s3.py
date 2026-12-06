#!/usr/bin/env python3
"""SCHED-AA-002-S3: `call_yields_to_durable_commit` from a flag file each core polls (Q6 (b)), and the explicit
transaction types' server histograms (sched_aa_s3.hpp), on top of S0's counter spike, P5's and S1's, to a copy of the
tree (never to the worktree). NOT LANDED (SCHED-AA-002-R1). Run after apply_spike.py, apply_p5.py and apply_s1.py on
the same copy: the anchors are their output. Neither P5's kick rule nor S1's self-ask is switched on in S3 (their flag
files stay absent), so both arms run today's kick.
Usage: apply_s3.py <copied tree>. Every anchor must occur the stated number of times, or nothing is written."""
import shutil
import sys
from pathlib import Path

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent
S3 = '#include "kds/sched/sched_aa_s3.hpp"\n'

# (file, old, new, occurrences)
EDITS = [
    ("src/server/command_dispatcher.cpp", '#include "kds/sched/sched_aa_p5.hpp"\n',
     '#include "kds/sched/sched_aa_p5.hpp"\n' + S3, 1),
    # the switch: every statement's head (both dispatch paths) sets this core's member from the flag file
    ("src/server/command_dispatcher.cpp",
     "CommandDispatcher::StatementHead CommandDispatcher::BeginStatement(Session* session) {\n    StatementHead head;\n",
     "CommandDispatcher::StatementHead CommandDispatcher::BeginStatement(Session* session) {\n"
     "    call_yields_to_durable_commit_ = sched::spike::s3::CallYieldOn(core_id_);\n"
     "    StatementHead head;\n", 1),
    # the explicit transactions' latency, at each statement's end
    ("src/server/command_dispatcher.cpp",
     "    sched::spike::p5::OnStatement(core_id_, line, refused, elapsed_us);\n",
     "    sched::spike::p5::OnStatement(core_id_, line, refused, elapsed_us);\n"
     "    sched::spike::s3::OnStatement(core_id_, line, refused, elapsed_us, session);\n", 1),
    ("src/server/command_dispatcher.cpp",
     "    os << sched::spike::p5::Dump();\n",
     "    os << sched::spike::p5::Dump();\n"
     "    os << sched::spike::s3::Dump();\n", 1),
]

texts = {}
for f, old, new, n in EDITS:
    p = root / f
    if f not in texts:
        texts[f] = p.read_text()
    got = texts[f].count(old)
    if got != n:
        sys.exit(f"{f}: anchor occurs {got} times, wanted {n}: {old[:70]!r}")
    texts[f] = texts[f].replace(old, new)
shutil.copy(here / "sched_aa_s3.hpp", root / "include/kds/sched/sched_aa_s3.hpp")
for f, t in texts.items():
    (root / f).write_text(t)
print(f"applied {len(EDITS)} edits to {len(texts)} files under {root}")
