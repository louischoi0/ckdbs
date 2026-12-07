#!/usr/bin/env python3
"""SCHED-AA-001-S2: applies P5's spike on top of S0's counter spike, to a copy of the tree (never to the worktree).
Run after apply_spike.py on the same copy: the anchors are that script's output.
Usage: apply_p5.py <copied tree>. Every anchor must occur the stated number of times, or nothing is written."""
import shutil
import sys
from pathlib import Path

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent
P5 = '#include "kds/sched/sched_aa_p5.hpp"\n'

# (file, old, new, occurrences)
EDITS = [
    # ---- the writer's kick round: the arm, the higher of the two durable marks, the rule a core ----
    ("src/wal/writer.cpp", '#include "kds/sched/sched_aa_spike.hpp"\n', '#include "kds/sched/sched_aa_spike.hpp"\n' + P5, 1),
    ("src/wal/writer.cpp",
     "static thread_local std::uint64_t tl_spike_before = 0;  // the watermark before this pass's sync\n",
     "static thread_local std::uint64_t tl_spike_before = 0;  // the watermark before this pass's sync\n"
     "static thread_local bool tl_p5_failed = false;  // this pass's sync failed\n", 1),
    ("src/wal/writer.cpp",
     "    const Status synced = sync_(target);\n",
     "    const Status synced = sync_(target);\n"
     "    tl_p5_failed = !synced.ok();\n", 1),
    ("src/wal/writer.cpp",
     "    bool spike_kicked = false;\n",
     "    // After the fence: the mark `IsDurable` reads is the higher of the writer's and the stream's.\n"
     "    const std::uint64_t p5_mark = std::max<std::uint64_t>(spike_after, sched::spike::p5::StreamMark());\n"
     "    const bool p5_on = sched::spike::p5::PollMode();\n"
     "    sched::spike::Bump(sched::spike::p5::g.rounds[p5_on ? 1 : 0]);\n"
     "    if (tl_p5_failed) sched::spike::Bump(sched::spike::p5::g.rounds_failed[p5_on ? 1 : 0]);\n"
     "    bool spike_kicked = false;\n", 1),
    ("src/wal/writer.cpp",
     "        if (durable_waiters_[core].load(std::memory_order_relaxed) > 0) {\n"
     "            const sched::spike::KickScope spike_scope(\n",
     "        if (sched::spike::p5::Decide(p5_on, core,\n"
     "                                     durable_waiters_[core].load(std::memory_order_relaxed) > 0,\n"
     "                                     spike_after, p5_mark, tl_p5_failed)) {\n"
     "            const sched::spike::KickScope spike_scope(\n", 1),
    ("src/wal/writer.cpp",
     "    if (spike_kicked) sched::spike::g_writer.passes_kicking.fetch_add(1, std::memory_order_relaxed);\n",
     "    if (spike_kicked) sched::spike::g_writer.passes_kicking.fetch_add(1, std::memory_order_relaxed);\n"
     "    sched::spike::p5::RecordRound(p5_mark, p5_on);\n", 1),
    # ---- SCHED-AA-002-S0: H6's check as a durable wait ends ----
    ("include/kds/wal/manager.hpp", '#include "kds/sched/sched_aa_spike.hpp"\n',
     '#include "kds/sched/sched_aa_spike.hpp"\n' + P5, 1),
    ("include/kds/wal/manager.hpp",
     "                sched::spike::OnDurableLeave(core_, spike_lsn_);\n",
     "                sched::spike::p5::OnDurableLeaveH6(core_, spike_lsn_, spike_h6_head_);\n"
     "                sched::spike::OnDurableLeave(core_, spike_lsn_);\n", 1),
    ("include/kds/wal/manager.hpp",
     "                writer_->EnterDurableWait(core_);\n",
     "                writer_->EnterDurableWait(core_);\n"
     "                spike_h6_head_ = sched::spike::p5::g_ring_head.load(std::memory_order_acquire);\n", 1),
    ("include/kds/wal/manager.hpp",
     "        Lsn spike_lsn_;\n    };\n",
     "        Lsn spike_lsn_;\n        std::uint64_t spike_h6_head_ = 0;\n    };\n", 1),
    # ---- the stream's mark, for the writer ----
    ("src/wal/manager.cpp", '#include "kds/wal/manager.hpp"\n', '#include "kds/wal/manager.hpp"\n' + P5, 1),
    ("src/wal/manager.cpp",
     "    owned_writer_ = std::make_unique<WalWriter>(\n",
     "    sched::spike::p5::g_stream = stream_;\n"
     "    sched::spike::p5::g_stream_mark = [](const void* s) -> std::uint64_t {\n"
     "        return static_cast<const WalStream*>(s)->durable_lsn();\n"
     "    };\n"
     "    owned_writer_ = std::make_unique<WalWriter>(\n", 1),
    # ---- a statement's latency by transaction type, and sys.meta ----
    ("src/server/command_dispatcher.cpp",
     "    stats::StatementStats::Record(core_id_, out.fetch_id, line, refused, elapsed_us, now_us,\n",
     "    sched::spike::p5::OnStatement(core_id_, line, refused, elapsed_us);\n"
     "    stats::StatementStats::Record(core_id_, out.fetch_id, line, refused, elapsed_us, now_us,\n", 1),
    ("src/server/command_dispatcher.cpp",
     "    os << sched::spike::Dump();\n",
     "    os << sched::spike::Dump();\n"
     "    os << sched::spike::p5::Dump();\n", 1),
    ("src/server/command_dispatcher.cpp", '#include "kds/server/command_dispatcher.hpp"\n',
     '#include "kds/server/command_dispatcher.hpp"\n' + P5, 1),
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
shutil.copy(here / "sched_aa_p5.hpp", root / "include/kds/sched/sched_aa_p5.hpp")
for f, t in texts.items():
    (root / f).write_text(t)
print(f"applied {len(EDITS)} edits to {len(texts)} files under {root}")
