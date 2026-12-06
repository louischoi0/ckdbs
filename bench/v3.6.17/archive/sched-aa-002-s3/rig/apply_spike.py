#!/usr/bin/env python3
"""SCHED-AA-001-S0: applies the counter spike to a copy of the tree at 694c0c395 (never to the worktree).
Usage: apply_spike.py <copied tree>. Every anchor must occur the stated number of times, or nothing is written."""
import shutil
import sys
from pathlib import Path

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent
SPK = '#include "kds/sched/sched_aa_spike.hpp"\n'

# (file, old, new, occurrences)
EDITS = [
    # ---- the kick: stamp before the idle word's RMW ----
    ("include/kds/sched/waker_table.hpp", '#include "kds/sched/waker.hpp"\n', '#include "kds/sched/waker.hpp"\n' + SPK, 1),
    ("include/kds/sched/waker_table.hpp",
     "        const std::uint8_t was = entry.idle_word->fetch_or(kIdlePending, std::memory_order_acq_rel);\n",
     "        const std::uint64_t spike_t = spike::NowNs();\n"
     "        const std::uint8_t was = entry.idle_word->fetch_or(kIdlePending, std::memory_order_acq_rel);\n"
     "        spike::OnKick(core, spike_t, (was & kIdleSleeping) != 0);\n", 1),
    ("include/kds/sched/waker_table.hpp",
     "        if (entry.waker == nullptr) return;\n        entry.waker->Wake();\n",
     "        if (entry.waker == nullptr) return;\n"
     "        spike::OnKick(core, spike::NowNs(),\n"
     "                      entry.idle_word != nullptr &&\n"
     "                          (entry.idle_word->load(std::memory_order_relaxed) & kIdleSleeping) != 0);\n"
     "        entry.waker->Wake();\n", 1),
    # ---- the reactor ----
    ("src/sched/scheduler.cpp", '#include "kds/sched/wait_state.hpp"\n', '#include "kds/sched/wait_state.hpp"\n' + SPK, 1),
    ("src/sched/scheduler.cpp",
     "    if (raised && (idle_word_.exchange(0, std::memory_order_acq_rel) & kIdlePending) != 0) {\n"
     "        advanced = true;\n"
     "    }\n",
     "    if (raised && (idle_word_.exchange(0, std::memory_order_acq_rel) & kIdlePending) != 0) {\n"
     "        advanced = true;\n"
     "    }\n"
     "    {\n"
     "        bool spike_waker = false;\n"
     "        std::size_t spike_fds = 0;\n"
     "        for (const IoEvent& ev : io_events_scratch_) {\n"
     "            if (waker_.has_value() && ev.handle == waker_->handle()) {\n"
     "                spike_waker = true;\n"
     "            } else {\n"
     "                ++spike_fds;\n"
     "            }\n"
     "        }\n"
     "        spike::OnPollReturn(core_id_, may_sleep && timeout_ms != 0, timeout_ms,\n"
     "                            static_cast<std::uint64_t>(iteration_block_ns), spike_waker, spike_fds);\n"
     "    }\n", 1),
    ("src/sched/scheduler.cpp",
     "    WaitOnRoundBegin();  // FZ-S1's `resumed` is measured from here\n",
     "    WaitOnRoundBegin();  // FZ-S1's `resumed` is measured from here\n"
     "    spike::OnRoundBegin(core_id_);\n", 1),
    ("src/sched/scheduler.cpp",
     "        MonoTimeNs start = clock_.Now();\n"
     "        PollResult result = task->Poll();\n"
     "        const MonoTimeNs spent = clock_.Now() - start;\n",
     "        spike::OnPollBegin(core_id_);\n"
     "        MonoTimeNs start = clock_.Now();\n"
     "        PollResult result = task->Poll();\n"
     "        const MonoTimeNs spent = clock_.Now() - start;\n"
     "        spike::OnPollEnd(core_id_, static_cast<std::uint64_t>(spent),\n"
     "                         result == PollResult::kDone || task->advanced_in_last_poll());\n", 1),
    ("src/sched/scheduler.cpp",
     "    if (ran_any) MaybeDecayConsumedRuntime();\n    return ran_any;\n",
     "    {\n"
     "        bool spike_left = false;\n"
     "        for (const std::size_t r : remaining) spike_left = spike_left || r != 0;\n"
     "        spike::OnRoundEnd(core_id_, spike_left && polled >= config_.max_tasks_per_iteration);\n"
     "    }\n"
     "    if (ran_any) MaybeDecayConsumedRuntime();\n    return ran_any;\n", 1),
    # ---- a parked task's resume ----
    ("src/sched/wait_state.cpp", '#include "kds/sched/wait_state.hpp"\n',
     '#include "kds/sched/wait_state.hpp"\n' + SPK + '#include "kds/base/current_core.hpp"\n', 1),
    ("src/sched/wait_state.cpp",
     "void WaitOnPollEnter(TaskWaitState& task) noexcept {\n"
     "    CoreWaitContext& c = Ctx();\n"
     "    c.current = &task;\n"
     "    if (task.scoped) {\n",
     "static spike::Cause SpikeCauseOf(stats::WaitEvent e) noexcept {\n"
     "    switch (e) {\n"
     "        case stats::WaitEvent::kCommitWalFlush:\n"
     "        case stats::WaitEvent::kSysioWalWrite:\n"
     "            return spike::kDurable;\n"
     "        case stats::WaitEvent::kAppLockWait:\n"
     "            return spike::kLock;\n"
     "        case stats::WaitEvent::kIoPageRead:\n"
     "        case stats::WaitEvent::kIoVarHeapRead:\n"
     "        case stats::WaitEvent::kIoScanRingRead:\n"
     "            return spike::kPageRead;\n"
     "        case stats::WaitEvent::kCommitCeilingWait:\n"
     "            return spike::kCeiling;\n"
     "        default:\n"
     "            return spike::kOther;\n"
     "    }\n"
     "}\n\n"
     "void WaitOnPollEnter(TaskWaitState& task) noexcept {\n"
     "    CoreWaitContext& c = Ctx();\n"
     "    c.current = &task;\n"
     "    if (task.scoped) {\n"
     "        spike::OnResume(CurrentCore(), SpikeCauseOf(task.event));\n", 1),
    # ---- the lock table: the slot's flip, and the kick's cause ----
    ("include/kds/txn/lock_table.hpp", "#pragma once\n", "#pragma once\n" + SPK, 1),
    ("include/kds/txn/lock_table.hpp",
     "    std::atomic<bool> ready{false};\n};\n",
     "    std::atomic<bool> ready{false};\n"
     "    mutable std::atomic<std::uint64_t> spike_flip_ns{0};\n"
     "    mutable std::atomic<std::uint32_t> spike_flip_core{0};\n};\n", 1),
    ("src/txn/lock_table.cpp",
     "    w.slot->ready.store(true, std::memory_order_release);\n",
     "    if (w.slot->spike_flip_ns.load(std::memory_order_relaxed) == 0) {\n"
     "        w.slot->spike_flip_core.store(CurrentCore(), std::memory_order_relaxed);\n"
     "        w.slot->spike_flip_ns.store(sched::spike::NowNs(), std::memory_order_relaxed);\n"
     "    }\n"
     "    w.slot->ready.store(true, std::memory_order_release);\n", 1),
    ("src/txn/lock_table.cpp",
     "    for (const std::uint32_t core : cores) wake_->Kick(core);\n",
     "    const sched::spike::KickScope spike_scope(sched::spike::kLock);\n"
     "    for (const std::uint32_t core : cores) wake_->Kick(core);\n", 1),
    # ---- the ceiling lift's and the page reader's kicks ----
    ("src/txn/instance_visibility.cpp", '#include "kds/sched/waker_table.hpp"\n', '#include "kds/sched/waker_table.hpp"\n' + SPK, 1),
    ("src/txn/instance_visibility.cpp",
     "        if (slots_[waiter].ceiling_waiters.load() != 0) wake_->Kick(waiter);\n",
     "        if (slots_[waiter].ceiling_waiters.load() != 0) {\n"
     "            const sched::spike::KickScope spike_scope(sched::spike::kCeiling);\n"
     "            wake_->Kick(waiter);\n"
     "        }\n", 1),
    ("src/storage/thread_disk_queue.cpp", '#include "kds/storage/thread_disk_queue.hpp"\n',
     '#include "kds/storage/thread_disk_queue.hpp"\n' + SPK, 1),
    ("src/storage/thread_disk_queue.cpp",
     "        if (wake_ != nullptr) wake_->Wake(request->core);\n",
     "        if (wake_ != nullptr) {\n"
     "            const sched::spike::KickScope spike_scope(sched::spike::kPageRead);\n"
     "            wake_->Wake(request->core);\n"
     "        }\n", 1),
    # ---- the WAL writer's kick, classed by the core's lowest waited LSN ----
    ("src/wal/writer.cpp", '#include "kds/wal/writer.hpp"\n', '#include "kds/wal/writer.hpp"\n' + SPK, 1),
    ("src/wal/writer.cpp", "namespace kds::wal {\n",
     "namespace kds::wal {\n\nstatic thread_local std::uint64_t tl_spike_before = 0;  // the watermark before this pass's sync\n", 1),
    ("src/wal/writer.cpp",
     "    const Status synced = sync_(target);\n",
     "    tl_spike_before = durable_.load(std::memory_order_acquire);\n"
     "    const Status synced = sync_(target);\n", 1),
    ("src/wal/writer.cpp",
     "    for (std::uint32_t core = 0; core < kWaitSlots; ++core) {\n"
     "        if (durable_waiters_[core].load(std::memory_order_relaxed) > 0) wake->Kick(core);\n"
     "    }\n",
     "    const std::uint64_t spike_after = durable_.load(std::memory_order_acquire);\n"
     "    sched::spike::g_writer.passes.fetch_add(1, std::memory_order_relaxed);\n"
     "    bool spike_kicked = false;\n"
     "    for (std::uint32_t core = 0; core < kWaitSlots; ++core) {\n"
     "        if (durable_waiters_[core].load(std::memory_order_relaxed) > 0) {\n"
     "            const sched::spike::KickScope spike_scope(\n"
     "                sched::spike::kDurable,\n"
     "                sched::spike::ClassOfDurableKick(core, tl_spike_before, spike_after));\n"
     "            wake->Kick(core);\n"
     "            spike_kicked = true;\n"
     "        }\n"
     "    }\n"
     "    if (spike_kicked) sched::spike::g_writer.passes_kicking.fetch_add(1, std::memory_order_relaxed);\n", 1),
    # ---- a durability wait registers its LSN ----
    ("include/kds/wal/manager.hpp", "#pragma once\n", "#pragma once\n" + SPK, 1),
    ("include/kds/wal/manager.hpp",
     "        DurableWait(const WalManager& manager, std::uint32_t core) noexcept\n"
     "            : writer_(manager.writer_), core_(core) {\n"
     "            if (writer_ != nullptr) writer_->EnterDurableWait(core_);\n"
     "        }\n"
     "        ~DurableWait() {\n"
     "            if (writer_ != nullptr) writer_->LeaveDurableWait(core_);\n"
     "        }\n",
     "        DurableWait(const WalManager& manager, std::uint32_t core, Lsn lsn) noexcept\n"
     "            : writer_(manager.writer_), core_(core), spike_lsn_(lsn) {\n"
     "            if (writer_ != nullptr) {\n"
     "                sched::spike::OnDurableEnter(core_, spike_lsn_);\n"
     "                writer_->EnterDurableWait(core_);\n"
     "            }\n"
     "        }\n"
     "        ~DurableWait() {\n"
     "            if (writer_ != nullptr) {\n"
     "                writer_->LeaveDurableWait(core_);\n"
     "                sched::spike::OnDurableLeave(core_, spike_lsn_);\n"
     "            }\n"
     "        }\n", 1),
    ("include/kds/wal/manager.hpp",
     "        WalWriter* writer_;\n        std::uint32_t core_;\n    };\n",
     "        WalWriter* writer_;\n        std::uint32_t core_;\n        Lsn spike_lsn_;\n    };\n", 1),
    ("src/wal/checkpointer.cpp",
     "const WalManager::DurableWait waiting(wal_, core_id);", "const WalManager::DurableWait waiting(wal_, core_id, lsn);", 2),
    ("src/server/command_dispatcher.cpp",
     "const wal::WalManager::DurableWait waiting(*wal_, core_id_);",
     "const wal::WalManager::DurableWait waiting(*wal_, core_id_, lsn);", 1),
    # ---- a lock waiter's resume on its slot ----
    ("src/server/command_dispatcher.cpp",
     "                co_await sched::WaitUntil{&released};\n"
     "            }\n"
     "            const bool settled = freed();\n",
     "                co_await sched::WaitUntil{&released};\n"
     "                if (!on_ceiling && block.slot != nullptr) {\n"
     "                    sched::spike::OnLockResume(\n"
     "                        core_id_, block.slot->spike_flip_ns.exchange(0, std::memory_order_relaxed),\n"
     "                        block.slot->spike_flip_core.load(std::memory_order_relaxed));\n"
     "                }\n"
     "            }\n"
     "            const bool settled = freed();\n", 1),
    # ---- sys.meta's section ----
    ("src/server/command_dispatcher.cpp",
     '           << " sched_coro_frame_cached_bytes=" << frames.cached_bytes;\n    }\n',
     '           << " sched_coro_frame_cached_bytes=" << frames.cached_bytes;\n    }\n'
     '    section("sched_aa_spike");\n'
     "    os << sched::spike::Dump();\n", 1),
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
shutil.copy(here / "sched_aa_spike.hpp", root / "include/kds/sched/sched_aa_spike.hpp")
for f, t in texts.items():
    (root / f).write_text(t)
print(f"applied {len(EDITS)} edits to {len(texts)} files under {root}")
