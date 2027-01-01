#pragma once

#include <array>
#include <functional>
#include <cstdint>
#include <memory>

#include "kds/sched/unit_stamps.hpp"

// The type-erased "runnable task handle" contract the scheduler needs
// (docs/spec/sched.md §3: a queue of runnable task handles). Scheduler only
// ever calls Task::Poll(). Two implementations: FunctionTask here, wrapping
// a plain callable, and `CoroTask` (`coro.hpp`) - C++20 stackless
// coroutines, the engine's chosen task representation (sched.md §3).

namespace kds::sched {

enum class SchedulingGroup : int {
    kForeground = 0,  // OLTP execution
    kMaintenance = 1,  // statistics, hint-index upkeep
    kSystem = 2,       // checkpoint/WAL housekeeping
};

inline constexpr int kNumSchedulingGroups = 3;
// The groups' names, indexed by the enum: `sys.meta`'s `sched_<group>_*`
// fields and `sys.run_queue_waits`' `poll.<group>` rows.
// Unsized, so a fourth group fails the assert rather than read a null name.
inline constexpr auto kSchedulingGroupNames =
    std::to_array<const char*>({"foreground", "maintenance", "system"});
static_assert(kSchedulingGroupNames.size() == kNumSchedulingGroups);

inline int SchedulingGroupIndex(SchedulingGroup group) noexcept {
    return static_cast<int>(group);
}

enum class PollResult {
    kSuspended,  // task yielded; not finished, re-enqueue for a later slice
    kDone,       // task finished; drop it, never call Poll() again
};

// Run-to-completion-until-yield unit of work. Every task belongs to
// exactly one scheduling group (sched.md section 4) for its whole
// lifetime. Poll() must return promptly (cooperative yield, docs/spec/sched.md
// section 3) - there is no preemption.
struct TaskWaitState;

class Task {
public:
    explicit Task(SchedulingGroup group) noexcept : group_(group) {}
    // Gives back the start stamp `Scheduler::Submit` took (`unit_stamps.hpp`,
    // gate 1), after a derived task's frame - and every id it held - is gone.
    virtual ~Task() {
        if (live_ != nullptr) live_->Leave(stamp_);
    }

    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    virtual PollResult Poll() = 0;

    // Did the last Poll() actually run any of this task's code?
    //
    // `kSuspended` answers two different questions with one word: a task
    // that ran and yielded, and a task that was asked whether its condition
    // holds, answered no, and executed nothing. The reactor's idle policy
    // needs them apart — a queue holding only the second kind has no work
    // in it, and treating it as runnable spins a reactor with any parked
    // coroutine at ~90% of a core re-asking a predicate
    // (`docs/spec/sched.md` §7).
    //
    // **The default is `true`, and the direction is the point.** A task
    // that does not track this is treated as having advanced, which costs
    // one wasted iteration and can never cost a missed wake. Only
    // `CoroTask` — the one place a park is a real, detectable state —
    // answers otherwise.
    virtual bool advanced_in_last_poll() const noexcept { return true; }

    // The task's wait state, for the ASH sampler (CJ WE07); null for a task that
    // keeps none.
    virtual TaskWaitState* wait_state_for_sampling() noexcept { return nullptr; }

    SchedulingGroup group() const noexcept { return group_; }

    // **Whether this task is a unit** (BTREE-AB-001 Q5 (a'), gate 1): one
    // that may hold a page id across its polls, stamped at `Submit`. A host
    // that loops over other work and holds no page id between iterations is
    // set false before its submit, and holds no gate; so is a checkpoint's
    // run, whose ids name frames to write back (`unit_stamps.hpp`).
    void set_unit(bool unit) noexcept { unit_ = unit; }
    bool unit() const noexcept { return unit_; }
    // Taken by `Scheduler::Submit` once: the stamp and the core's table it
    // is given back to.
    void TakeStamp(LiveStamps* live, std::uint64_t stamp) {
        if (!unit_ || live_ != nullptr) return;
        live->Enter(stamp);
        live_ = live;
        stamp_ = stamp;
    }

private:
    SchedulingGroup group_;
    bool unit_ = true;
    LiveStamps* live_ = nullptr;
    std::uint64_t stamp_ = 0;
};

using TaskPtr = std::unique_ptr<Task>;

// Phase-1 concrete Task: wraps a callable returning PollResult. Most call
// sites should use this instead of writing a new Task subclass; it is not
// re-entrant (a single FunctionTask instance is only ever driven by the
// scheduler that owns its queue: a task is core-local, rules.md §3).
class FunctionTask final : public Task {
public:
    using Fn = std::function<PollResult()>;

    FunctionTask(SchedulingGroup group, Fn fn) : Task(group), fn_(std::move(fn)) {}

    PollResult Poll() override { return fn_(); }

private:
    Fn fn_;
};

}  // namespace kds::sched
