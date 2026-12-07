#!/usr/bin/env python3
"""SCHED-AA-002-S1: the writer's self-ask (arms `B+flushask`, `A+ask`) and H6's `no_round` breakdown, on top of
S0's counter spike and P5's spike, to a copy of the tree (never to the worktree). NOT LANDED (SCHED-AA-002-R1).
Run after apply_spike.py and apply_p5.py on the same copy: the anchors are their output. Replaces the copy's
sched_aa_p5.hpp with S1's (P5's plus the ask and the breakdown).
Usage: apply_s1.py <copied tree>. Every anchor must occur the stated number of times, or nothing is written."""
import shutil
import sys
from pathlib import Path

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent

# (file, old, new, occurrences)
EDITS = [
    # the writer's published mark, under the writer's mutex after a successful sync
    ("src/wal/writer.cpp",
     "            syncs_.fetch_add(1, std::memory_order_relaxed);\n",
     "            syncs_.fetch_add(1, std::memory_order_relaxed);\n"
     "            sched::spike::p5::g_writer_published.store(durable_.load(std::memory_order_relaxed),\n"
     "                                                       std::memory_order_release);\n", 1),
    # the self-ask, after the kick round of a pass whose sync succeeded
    ("src/wal/writer.cpp",
     "    KickDurableWaiters();\n",
     "    KickDurableWaiters();\n"
     "    if (synced.ok()) {\n"
     "        const Lsn ask = sched::spike::p5::FlushAsk(durable_.load(std::memory_order_acquire));\n"
     "        if (ask != 0) RequestSync(ask);\n"
     "    }\n", 1),
    # the tried flush and the flushed point, for the writer - on a shared stream only: an unshared one
    # (`core_count() == 1`) has no latch, so a flush from the writer's thread would race the reactor's
    # appends on the ring (stream.hpp). Left null there, `ask_passes` stays 0 with `ask_on` 1.
    ("src/wal/manager.cpp",
     "    sched::spike::p5::g_stream = stream_;\n",
     "    sched::spike::p5::g_stream = stream_;\n"
     "    if (stream_->shared()) {\n"
     "        sched::spike::p5::g_flush_ask = [](const void* s, bool* busy, bool* ok) -> std::uint64_t {\n"
     "            auto* stream = const_cast<WalStream*>(static_cast<const WalStream*>(s));\n"
     "            *ok = stream->TryFlush(busy).ok();\n"
     "            return stream->flushed_lsn();\n"
     "        };\n"
     "    }\n", 1),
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
