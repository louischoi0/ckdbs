#!/usr/bin/env python3
"""SCHED-AA-001-S3: applies P4's spike on top of S0's counter spike and S2's (P5's), to a copy of the tree (never to
the worktree). Run after apply_spike.py and apply_p5.py on the same copy: the anchors are those scripts' output.
Usage: apply_p4.py <copied tree>. Every anchor must occur the stated number of times, or nothing is written."""
import shutil
import sys
from pathlib import Path

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent
SPK = '#include "kds/sched/sched_aa_spike.hpp"\n'
P4 = '#include "kds/sched/sched_aa_p4.hpp"\n'

# (file, old, new, occurrences)
EDITS = [
    # ---- the kick: what a destination that was not sleeping was running ----
    ("include/kds/sched/waker_table.hpp", SPK, SPK + P4, 1),
    ("include/kds/sched/waker_table.hpp",
     "        spike::OnKick(core, spike_t, (was & kIdleSleeping) != 0);\n",
     "        spike::OnKick(core, spike_t, (was & kIdleSleeping) != 0);\n"
     "        spike::p4::OnKick(core, (was & kIdleSleeping) != 0);\n", 1),
    # ---- the reactor: a poll's start and end ----
    ("src/sched/scheduler.cpp", SPK, SPK + P4, 1),
    ("src/sched/scheduler.cpp",
     "        spike::OnPollBegin(core_id_);\n",
     "        spike::OnPollBegin(core_id_);\n"
     "        spike::p4::OnPollBegin(core_id_);\n", 1),
    ("src/sched/scheduler.cpp",
     "                         result == PollResult::kDone || task->advanced_in_last_poll());\n",
     "                         result == PollResult::kDone || task->advanced_in_last_poll());\n"
     "        spike::p4::OnPollEnd(core_id_);\n", 1),
    # ---- a parked task's resume, counted for a pause that served nothing ----
    ("src/sched/wait_state.cpp", SPK, SPK + P4, 1),
    ("src/sched/wait_state.cpp",
     "        spike::OnResume(CurrentCore(), SpikeCauseOf(task.event));\n",
     "        spike::OnResume(CurrentCore(), SpikeCauseOf(task.event));\n"
     "        spike::p4::OnResume(CurrentCore());\n", 1),
    # ---- the arm, polled where P5's is ----
    ("src/wal/writer.cpp", '#include "kds/sched/sched_aa_p5.hpp"\n', '#include "kds/sched/sched_aa_p5.hpp"\n' + P4, 1),
    ("src/wal/writer.cpp",
     "    const bool p5_on = sched::spike::p5::PollMode();\n",
     "    const bool p5_on = sched::spike::p5::PollMode();\n"
     "    sched::spike::p4::PollMode();\n", 1),
    # ---- a call's own state ----
    ("include/kds/server/session.hpp", "#pragma once\n", "#pragma once\n" + P4, 1),
    ("include/kds/server/session.hpp",
     "        std::vector<std::uint64_t> rows;  // per statement run, its row count\n",
     "        std::vector<std::uint64_t> rows;  // per statement run, its row count\n"
     "        sched::spike::p4::CallState spike_p4;\n", 1),
    # ---- HandleCall: the call's begin, each entry, each statement boundary (the pause), the body's end ----
    ("src/server/command_dispatcher.cpp",
     "        session.set_template_call(std::move(fresh));\n"
     "        run = session.template_call();\n",
     "        session.set_template_call(std::move(fresh));\n"
     "        run = session.template_call();\n"
     "        sched::spike::p4::OnCallBegin(line, run->spike_p4);\n", 1),
    ("src/server/command_dispatcher.cpp",
     "    std::string rows_reply;  // the last statement's rows, where it is a SELECT\n",
     "    sched::spike::p4::OnCallEnter(core_id_, run->spike_p4);\n"
     "    std::string rows_reply;  // the last statement's rows, where it is a SELECT\n", 1),
    ("src/server/command_dispatcher.cpp",
     "    while (run->next < run->def().statements.size()) {\n",
     "    while (run->next < run->def().statements.size()) {\n"
     "        // P4 (1), the spike: the body gives its core back between two statements, as a walk's pause\n"
     "        // does (`PausedWalk`, `AwaitWalkPause`), and the `CALL` is dispatched again from `run->next`.\n"
     "        // Not where this dispatch holds a statement's rows for the reply: they are this stack's.\n"
     "        if (sched::spike::p4::AtBoundary(core_id_, run->spike_p4, run->next == 0,\n"
     "                                         may_park_ && rows_reply.empty() && rows_returned == 0)) {\n"
     "            ClearBlocker();\n"
     "            if (lock_wait_.has_value()) {\n"
     "                if (locks_ != nullptr) locks_->DropWake(lock_wait_->key, lock_wait_->slot);\n"
     "                lock_wait_.reset();\n"
     "            }\n"
     "            DispatchOutcome paused;\n"
     "            paused.walk_pause = true;\n"
     "            return paused;\n"
     "        }\n", 1),
    ("src/server/command_dispatcher.cpp",
     "    DispatchOutcome committed = HandleCommit(session);\n"
     "    if (!succeeded(committed)) {\n",
     "    sched::spike::p4::OnBodyEnd(core_id_, done->spike_p4);\n"
     "    DispatchOutcome committed = HandleCommit(session);\n"
     "    sched::spike::p4::OnCommitStaged(core_id_, done->spike_p4, succeeded(committed));\n"
     "    if (!succeeded(committed)) {\n", 1),
    # ---- sys.meta ----
    ("src/server/command_dispatcher.cpp",
     "    os << sched::spike::p5::Dump();\n",
     "    os << sched::spike::p5::Dump();\n"
     "    os << sched::spike::p4::Dump();\n", 1),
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
shutil.copy(here / "sched_aa_p4.hpp", root / "include/kds/sched/sched_aa_p4.hpp")
for f, t in texts.items():
    (root / f).write_text(t)
print(f"applied {len(EDITS)} edits to {len(texts)} files under {root}")
