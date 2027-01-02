#include "kds/sched/scheduler.hpp"

#include "kds/sched/checkpoint_census.hpp"
#include "kds/sched/core_load.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/base/current_core.hpp"

#include <atomic>

#include <algorithm>
#include <utility>

namespace kds::sched {

Scheduler::Scheduler(const Clock& clock, IoBackend& io_backend, SchedulerConfig config)
    : clock_(clock), io_backend_(io_backend), config_(config) {
    // RunReadyTasks' second floor - one poll per ready group per iteration -
    // needs a budget of at least one poll per group, or a small budget
    // would hand every iteration to group 0 and starve the rest outright.
    // Clamped here so the floor is a fact of the
    // scheduler, not of the configuration. Zero keeps its meaning - phase 4
    // runs nothing at all, which is how a test observes the drain alone.
    if (config_.max_tasks_per_iteration > 0 &&
        config_.max_tasks_per_iteration < kNumSchedulingGroups) {
        config_.max_tasks_per_iteration = kNumSchedulingGroups;
    }
}

Scheduler::~Scheduler() {
    if (registered_in_ != nullptr) registered_in_->Unregister(core_id_, &*waker_);
}

void Scheduler::Submit(TaskPtr task) {
    if (unit_stamps_ != nullptr) task->TakeStamp(&live_units_, unit_stamps_->Now());
    int idx = SchedulingGroupIndex(task->group());
    auto& queue = ready_queues_[static_cast<std::size_t>(idx)];
    // `sched.run_queue`'s parameters while the task waits (FZ-S1): its group,
    // and the tasks queued ahead of it there, parked ones included.
    if (TaskWaitState* w = task->wait_state_for_sampling()) {
        w->p1 = static_cast<std::uint64_t>(idx);
        w->p2 = static_cast<std::uint32_t>(queue.size());
    }
    queue.push_back(std::move(task));
    // Counted, not flagged: RunOnce compares the count across its whole
    // body, so a task queued by an io handler in phase 1 and one queued by
    // another task in phase 4 are both seen, and neither needs to know the
    // idle policy exists.
    ++submits_;
}

Status Scheduler::RegisterIoHandler(IoHandle handle, IoInterest interest, IoHandler handler) {
    Status s = io_backend_.Register(handle, interest);
    if (!s.ok()) return s;
    io_handlers_[handle] = std::move(handler);
    return Status::OK();
}

Status Scheduler::ModifyIoHandler(IoHandle handle, IoInterest interest) {
    return io_backend_.Modify(handle, interest);
}

Status Scheduler::UnregisterIoHandler(IoHandle handle) {
    io_handlers_.erase(handle);
    return io_backend_.Unregister(handle);
}

// **The wake path** (waker.hpp). Armed at the attach rather than at
// construction because that is the first moment a peer exists to be woken
// by, and because a single-core reactor must not pay for a handle it can
// never need. Idempotent.
Status Scheduler::ArmWaker() {
    if (waker_.has_value()) return Status::OK();

    auto waker = Waker::Create();
    if (!waker.ok()) return waker.status();
    waker_.emplace(std::move(waker.value()));

    if (Status s = io_backend_.Register(waker_->handle(), IoInterest::kReadable); !s.ok()) {
        waker_.reset();
        return s;
    }
    // Draining is all the handler does: a kick carries no data, and the
    // woken task re-checks the structure it parked on.
    io_handlers_[waker_->handle()] = [this](const IoEvent&) { waker_->Drain(); };
    return Status::OK();
}

Status Scheduler::AttachWakerTable(WakeRegistry* table, std::uint32_t core_id,
                                   bool publish_load) {
    core_id_ = core_id;
    ash_.set_core_id(core_id);
    wakers_ = table;
    publishes_load_ = table != nullptr && publish_load;
    if (table == nullptr) return Status::OK();
    // This reactor's slot from here on (core_load.hpp), where one is read.
    if (publish_load) CoreLoad::Reset(core_id_);
    if (Status s = ArmWaker(); !s.ok()) return s;
    // Published last, so no peer can find a half-registered entry. Safe
    // unsynchronised: this runs on the startup thread before this core's
    // worker exists, which is where every other per-core wiring in this
    // engine is done.
    table->Register(core_id_, &idle_word_, &*waker_);
    registered_in_ = table;
    return Status::OK();
}

TimerId Scheduler::ArmTimer(MonoTimeNs deadline, MonoTimeNs period_ns,
                            std::function<void()> fn) {
    const TimerId id = next_timer_id_++;
    timers_.push_back(Timer{deadline, period_ns, id, std::move(fn)});
    std::push_heap(timers_.begin(), timers_.end(), LaterDeadlineFirst{});
    return id;
}

TimerId Scheduler::SubmitAt(MonoTimeNs deadline, std::function<void()> fn) {
    return ArmTimer(deadline, /*period_ns=*/0, std::move(fn));
}

TimerId Scheduler::SubmitEvery(MonoTimeNs period_ns, std::function<void()> fn,
                               MonoTimeNs phase_ns) {
    // A zero period would re-arm for the same instant forever and starve
    // everything else in phase 2; one nanosecond is still effectively
    // "every iteration" but always makes progress.
    if (period_ns == 0) period_ns = 1;
    return ArmTimer(clock_.Now() + phase_ns + period_ns, period_ns, std::move(fn));
}

void Scheduler::CancelTimer(TimerId id) {
    if (id == kInvalidTimerId) return;
    // Tombstoned rather than removed: erasing from the middle of a heap
    // means a rebuild, and cancelling from inside a callback would
    // invalidate the entry phase 2 is holding. The tombstone is consumed
    // when the timer surfaces.
    cancelled_timers_.insert(id);
}

bool Scheduler::ExpireTimers() {
    bool fired_any = false;
    const MonoTimeNs now = clock_.Now();

    while (!timers_.empty()) {
        const Timer& top = timers_.front();

        if (cancelled_timers_.erase(top.id) > 0) {
            std::pop_heap(timers_.begin(), timers_.end(), LaterDeadlineFirst{});
            timers_.pop_back();
            continue;
        }
        if (top.deadline > now) break;  // heap is ordered; nothing else is due

        // Moved out before firing: the callback may arm or cancel timers,
        // which can reallocate the heap out from under a reference into it.
        std::pop_heap(timers_.begin(), timers_.end(), LaterDeadlineFirst{});
        Timer due = std::move(timers_.back());
        timers_.pop_back();

        if (due.period_ns != 0) {
            // Re-armed from the deadline, not from completion, so a slow
            // callback does not push the interval outward.
            //
            // Missed periods **coalesce**: the next deadline skips to the
            // first instant strictly after now, so a reactor that stalled
            // for ten periods fires once on recovery, not ten times. For
            // the work this carries - the checkpoint cadence - a burst of
            // back-to-back runs after a stall is the opposite of what the
            // cadence is for, and nothing here is a tick counter that a
            // caller could be counting on to be conserved.
            MonoTimeNs next = due.deadline + due.period_ns;
            if (next <= now) {
                const MonoTimeNs behind = now - next;
                next += ((behind / due.period_ns) + 1) * due.period_ns;
            }
            const TimerId id = due.id;
            std::function<void()> fn = due.fn;
            timers_.push_back(Timer{next, due.period_ns, id, std::move(fn)});
            std::push_heap(timers_.begin(), timers_.end(), LaterDeadlineFirst{});
        }

        due.fn();
        fired_any = true;
    }
    return fired_any;
}

bool Scheduler::HasReadyTask() const noexcept {
    for (const auto& queue : ready_queues_) {
        if (!queue.empty()) return true;
    }
    return false;
}

int Scheduler::IdleTimeoutMs() const noexcept {
    // **Anything runnable means do not sleep at all - and a parked
    // coroutine is not runnable** (sched.md §7).
    //
    // A task that suspends goes back on its queue, so a queue is a poor
    // test of whether there is work: a statement waiting for a peer's reply
    // sits in one for the whole wait, answering "still false" to a
    // predicate a few nanoseconds at a time. Reading that as runnable burns
    // ~90% of a core for a single parked waiter (v2.2: 3.1M polls/s).
    //
    // The test is therefore not "is a queue non-empty" but "did the last
    // full iteration change anything" - any I/O event, any timer, any
    // task that completed or executed a line, any
    // task newly submitted, or the post-task hook doing work. If none of
    // that happened, polling the same queue again cannot produce a
    // different answer, and only an outside event can: the three that
    // exist are an fd, the timer that caps this block, and a peer's wake.
    //
    // Conservative in the one direction that matters: anything unaccounted
    // reads as *advanced*, costing a wasted iteration, never a missed wake.
    if (HasReadyTask() && last_iteration_advanced_) return 0;

    int timeout = config_.max_idle_block_ms;
    if (timeout < 0) timeout = 0;
    // **The next ASH batch caps the block as a timer does** (FE-S2,
    // KG-259): an uncapped block made a batch read late by up to the cap,
    // the late threshold at the 100 ms minimum interval.
    // 0 is "no batch armed" for the sampler only; a timer's deadline may be
    // 0 (a `ManualClock` starts there) and is then due, never "none".
    const MonoTimeNs ash_due = ash_.NextDueNs();
    if (timers_.empty() && ash_due == 0) return timeout;
    MonoTimeNs deadline = ash_due;
    if (!timers_.empty() && (ash_due == 0 || timers_.front().deadline < ash_due)) {
        deadline = timers_.front().deadline;
    }

    const MonoTimeNs now = clock_.Now();
    if (deadline <= now) return 0;  // already due

    // Rounded up: sleeping slightly long is a late timer, sleeping short is
    // a spin. Late is the cheaper mistake.
    const MonoTimeNs remaining_ms = (deadline - now + 999'999) / 1'000'000;
    if (remaining_ms < static_cast<MonoTimeNs>(timeout)) {
        timeout = static_cast<int>(remaining_ms);
    }
    return timeout;
}

bool Scheduler::PickNextGroup(const std::array<std::size_t, kNumSchedulingGroups>& remaining,
                              SchedulingGroup& out) const {
    bool found = false;
    double best_ratio = 0.0;
    for (int i = 0; i < kNumSchedulingGroups; ++i) {
        const auto idx = static_cast<std::size_t>(i);
        if (remaining[idx] == 0) continue;
        double ratio = static_cast<double>(consumed_ns_[idx]) /
                       static_cast<double>(config_.group_shares[idx]);
        if (!found || ratio < best_ratio) {
            found = true;
            best_ratio = ratio;
            out = static_cast<SchedulingGroup>(i);
        }
    }
    return found;
}

void Scheduler::MaybeDecayConsumedRuntime() {
    std::uint64_t max_consumed = 0;
    for (std::uint64_t c : consumed_ns_) {
        if (c > max_consumed) max_consumed = c;
    }
    if (max_consumed <= config_.decay_threshold_ns) return;
    for (std::uint64_t& c : consumed_ns_) c /= 2;
}

bool Scheduler::RunReadyTasks(bool& advanced) {
    // The round's population is what was ready when it began: a task polled
    // this round that suspends goes to the back of its queue and is not
    // polled again until the next iteration - `remaining` counts it out,
    // and a task submitted by a poll waits for the next round too.
    //
    // Two floors under the share law, both forced by the lease-refill
    // trace of PW7 (sched.md §4 carries them).
    // A *parked* coroutine answers kSuspended in nanoseconds. Without the
    // first floor the loop budget re-polled one parked system task up to
    // 64 times an iteration and charged every poll to a group with share
    // 50, so the group ran up a debt the foreground (share 1000, and mostly
    // idle inside polls - a statement's time is the drain's fdatasync,
    // outside any group's account) took hundreds of iterations to match;
    // without the second, the next system task - the next relation's
    // refill - sat behind that debt for 395 iterations before its first
    // poll. The share law governs everything past one poll per group.
    std::array<std::size_t, kNumSchedulingGroups> remaining{};
    for (std::size_t i = 0; i < static_cast<std::size_t>(kNumSchedulingGroups); ++i) {
        remaining[i] = ready_queues_[i].size();
    }
    int polled = 0;
    bool ran_any = false;
    WaitOnRoundBegin();  // FZ-S1's `resumed` is measured from here
    const auto poll_one = [&](std::size_t idx) {
        TaskPtr task = std::move(ready_queues_[idx].front());
        ready_queues_[idx].pop_front();
        --remaining[idx];

        MonoTimeNs start = clock_.Now();
        PollResult result = task->Poll();
        const MonoTimeNs spent = clock_.Now() - start;
        consumed_ns_[idx] += spent;
        // The undecayed pair; scheduler.hpp's accessors say why.
        polled_ns_total_[idx] += spent;
        ++polls_total_[idx];
        if (spent > longest_poll_ns_[idx]) longest_poll_ns_[idx] = spent;
        RecordPoll(static_cast<SchedulingGroup>(idx), spent);  // FZ-S1's distribution
        if (spent > 10'000'000) ++polls_over_10ms_[idx];
        if (spent > 100'000'000) ++polls_over_100ms_[idx];
        iteration_polled_ns_ += spent;
        ran_any = true;
        ++polled;

        // **Did this poll do anything?** A completed task plainly did; a
        // suspended one only if it executed code rather than re-asking a
        // predicate that is still false (Task::advanced_in_last_poll). This
        // is the whole input to the idle policy's "parked is not ready",
        // and it is read before the task is moved back onto its queue.
        if (result == PollResult::kDone || task->advanced_in_last_poll()) advanced = true;

        if (result == PollResult::kSuspended) {
            // A yield waits again: its parameters, as `Submit` sets them.
            if (TaskWaitState* w = task->wait_state_for_sampling();
                w != nullptr && w->state == TaskState::kRunnable && !w->scoped) {
                w->p1 = idx;
                w->p2 = static_cast<std::uint32_t>(ready_queues_[idx].size());
            }
            ready_queues_[idx].push_back(std::move(task));
        }
        // kDone: task is dropped here (unique_ptr destructor runs).
    };

    // Floor two: one poll for every group with a task ready this round.
    for (std::size_t i = 0; i < static_cast<std::size_t>(kNumSchedulingGroups) &&
                            polled < config_.max_tasks_per_iteration;
         ++i) {
        if (remaining[i] > 0) poll_one(i);
    }
    // Then share-proportional picking over the rest of the round.
    while (polled < config_.max_tasks_per_iteration) {
        SchedulingGroup group;
        if (!PickNextGroup(remaining, group)) break;
        poll_one(static_cast<std::size_t>(SchedulingGroupIndex(group)));
    }
    if (ran_any) MaybeDecayConsumedRuntime();
    return ran_any;
}

bool Scheduler::RunOnce() {
    // **This thread is this reactor's core** (AM-S2 step 3,
    // `base/current_core.hpp`). Declared here rather than in `Run` so a
    // reactor driven by hand - which is most of the suite - is covered by
    // the same statement as one in the loop; a relaxed thread-local store
    // per iteration is not a cost anything here can measure. The shared
    // buffer pool needs it because the page latch records the core that
    // *asked*, and one store serving every core cannot answer that from a
    // member.
    SetCurrentCore(core_id_);
    ++iterations_;
    // Gate 1's word (`unit_stamps.hpp`): the counter now, or the oldest live
    // unit. Everything this iteration runs starts after the read.
    if (unit_stamps_ != nullptr) {
        unit_stamps_->PublishUnits(unit_core_,
                                   std::min(unit_stamps_->Now(), live_units_.Min()));
    }
    // BI-S1's hold measure (scheduler.hpp's `holds_inside_run`): this
    // iteration's span less its idle block, and whether a checkpoint run of
    // this core overlapped it.
    const MonoTimeNs iteration_start_ns = clock_.Now();
    const std::uint64_t run_edges_at_entry =
        CheckpointCensus::Of(core_id_).run_edges.load(std::memory_order_relaxed);
    MonoTimeNs iteration_block_ns = 0;
    iteration_polled_ns_ = 0;
    // The wall-clock origin for group accounting (scheduler.hpp's
    // run_wall_ns): the first iteration, not construction.
    if (!run_started_) {
        run_start_ns_ = iteration_start_ns;
        run_started_ = true;
    }
    bool did_work = false;
    // **Did this iteration change anything?** Stricter than `did_work` and
    // kept separate from it: `did_work` says the reactor was busy, this
    // says the world moved. A round of polls that all found their
    // predicates still false is `did_work == true` and `advanced == false`,
    // and it is exactly the round the reactor may sleep after. Read by the
    // *next* iteration's IdleTimeoutMs.
    //
    // A task submitted mid-iteration counts, wherever it came from - an io
    // handler, a timer, another task - which is why the count is taken
    // across the whole body rather than at any one phase.
    bool advanced = false;
    const std::uint64_t submits_at_entry = submits_;

    // Phase 1: drain I/O completions. The wait is phase 6's idle policy
    // pulled to the front, which is where a reactor can actually sleep: 0
    // when anything is runnable, otherwise up to the next timer deadline
    // (sched.md section 7).
    io_events_scratch_.clear();
    int timeout_ms = IdleTimeoutMs();

    // **Raise the sleeping bit before blocking, and do not block on a kick
    // already landed** (EN-S1, `waker_table.hpp`'s handshake). A kick that
    // landed since the word was last cleared may be an event for a task this
    // reactor polled false: the poll is then taken with timeout 0, and phase
    // 4 polls every parked task this turn, after the acquiring RMW.
    //
    // Only when this iteration would actually sleep. A timeout of 0 is a
    // reactor with work to do, and it neither needs waking nor may pay an
    // atomic to say so (EN-R2). What a reactor needs to be wakeable is its
    // own `Waker`, and nothing else (AU-S1).
    const bool raised = timeout_ms != 0 && waker_.has_value();
    bool may_sleep = raised;
    if (raised && (idle_word_.fetch_or(kIdleSleeping, std::memory_order_acq_rel) &
                   kIdlePending) != 0) {
        may_sleep = false;
        timeout_ms = 0;
    }
    // The block this iteration is about to take is one the reactor used to
    // spin through whenever a parked task was queued. Counted where the
    // decision is visible.
    if (timeout_ms != 0 && HasReadyTask()) {
        parked_idle_blocks_.fetch_add(1, std::memory_order_relaxed);
    }
    if (may_sleep) idle_blocks_.fetch_add(1, std::memory_order_relaxed);
    // The block itself, timed (D7). Two clock reads, and only on an
    // iteration that was about to sleep - the same "by construction there
    // is nothing to run" argument the counters above stand on.
    const MonoTimeNs block_entry_ns = timeout_ms != 0 ? clock_.Now() : 0;
    Status io_status = io_backend_.PollReady(timeout_ms, io_events_scratch_);
    MonoTimeNs turn_ns = iteration_start_ns;  // the turn's time, for the ASH sampler
    if (timeout_ms != 0) {
        const MonoTimeNs now = clock_.Now();
        turn_ns = now;
        if (now > block_entry_ns) iteration_block_ns = now - block_entry_ns;
        idle_block_ns_ += static_cast<std::uint64_t>(iteration_block_ns);
    }
    // Cleared once the poll returns, pending bit with it. A kick that found
    // the sleeping bit wrote the eventfd, drained below - wanted, or not
    // where the pending bit had already kept this turn from blocking. A
    // pending bit found here also marks the turn advanced, as a woken
    // reactor's io handler does, so the next turn does not block either.
    if (raised && (idle_word_.exchange(0, std::memory_order_acq_rel) & kIdlePending) != 0) {
        advanced = true;
    }
    // A poll failure here is not fatal to the reactor: the loop keeps
    // running and the next iteration may succeed. But it is the top of the
    // stack, so nothing else can report it - it goes to the log, and only
    // on the transitions, because a permanently broken backend fails on
    // every iteration and would otherwise write a line per spin.
    if (!io_status.ok()) {
        ++consecutive_io_failures_;
        if (consecutive_io_failures_ == 1 && log_ != nullptr && log_->enabled(LogLevel::kError)) {
            log_->Error("sched", "io backend poll failed: " + io_status.message());
        }
    } else if (consecutive_io_failures_ > 0) {
        if (log_ != nullptr && log_->enabled(LogLevel::kWarn)) {
            log_->Warn("sched", "io backend recovered after " +
                                    std::to_string(consecutive_io_failures_) +
                                    " failed poll(s)");
        }
        consecutive_io_failures_ = 0;
    }
    for (const IoEvent& ev : io_events_scratch_) {
        auto it = io_handlers_.find(ev.handle);
        if (it != io_handlers_.end()) {
            it->second(ev);
            did_work = true;
            // An outside event: whatever a parked task is waiting for, this
            // is one of the three things that can have changed it.
            advanced = true;
        }
    }

    // Phase 2: expire timers. Min-heap, not the hierarchical timing wheel
    // of sched.md section 6 - see SubmitAt()'s comment on why, and on what
    // replacing it would cost.
    if (ExpireTimers()) {
        did_work = true;
        advanced = true;
    }

    // Phase 3.9: the ASH sample (CJ WE07), before the polls so every task is
    // queued and none is mid-resume. A turn that is not due costs a relaxed
    // load and a compare.
    if (ash_.Due(turn_ns)) {
        ash_.Begin(turn_ns);
        for (std::size_t g = 0; g < ready_queues_.size(); ++g) {
            for (const TaskPtr& task : ready_queues_[g]) {
                ash_.Add(task->wait_state_for_sampling(), static_cast<std::uint8_t>(g));
            }
        }
    }

    // Phase 4: run ready tasks under the loop budget.
    if (RunReadyTasks(advanced)) did_work = true;

    // Phase 4.5: the post-task hook (see SetPostTaskHook). One call per
    // iteration, after every task that could stage work has had its turn -
    // which is what lets one device sync cover every commit staged this
    // iteration instead of one per commit.
    //
    // **Its answer feeds the idle policy**, and this is the one place the
    // "parked is not ready" rule could have broken a durability path: a
    // committing statement parks on `durable_lsn`, and the only thing that
    // moves it is this hook. A hook that synced and said nothing happened
    // would let the next iteration block before re-polling the waiter,
    // putting the drain interval on every commit.
    if (post_task_hook_ && post_task_hook_()) {
        did_work = true;
        advanced = true;
    }

    // Phase 5: submit pending I/O (SetSubmitHook): the disk requests this
    // iteration's tasks queued leave in one submission. Phase 1's
    // Register/Modify/Unregister calls take effect synchronously.
    if (submit_hook_ && submit_hook_()) advanced = true;

    // A task submitted at any point this iteration is work nobody has
    // looked at yet, whoever queued it.
    if (submits_ != submits_at_entry) advanced = true;
    last_iteration_advanced_ = advanced;

    // Phase 6: idle policy. Applied at phase 1's PollReady() rather than
    // as a separate sleep here - a reactor with an event loop already has
    // exactly one place it can block, and adding a second would be a
    // second source of latency.

    RecordIterationHold(iteration_start_ns, iteration_block_ns, run_edges_at_entry);
    return did_work;
}

void Scheduler::RecordIterationHold(MonoTimeNs start_ns, MonoTimeNs block_ns,
                                    std::uint64_t run_edges_at_entry) noexcept {
    const MonoTimeNs now = clock_.Now();
    const MonoTimeNs span = now > start_ns ? now - start_ns : 0;
    const std::uint64_t hold = span > block_ns ? span - block_ns : 0;
    // Inside a run: one was in flight at entry (an odd edge count) or one
    // began or ended during the iteration (the count moved).
    const std::uint64_t edges =
        CheckpointCensus::Of(core_id_).run_edges.load(std::memory_order_relaxed);
    IterationHolds& h = (run_edges_at_entry % 2 == 1 || edges != run_edges_at_entry)
                            ? holds_inside_run_
                            : holds_outside_run_;
    if (hold > h.longest_ns) h.longest_ns = hold;
    if (hold > 10'000'000) ++h.over_10ms;
    if (hold > 100'000'000) ++h.over_100ms;
    if (hold > 1'000'000'000) ++h.over_1s;
    // The part of the hold no task poll accounts for: timer callbacks, the
    // post-task drain, io handlers (BI-S5's attribution).
    const std::uint64_t unpolled = hold > iteration_polled_ns_ ? hold - iteration_polled_ns_ : 0;
    if (unpolled > longest_unpolled_ns_) longest_unpolled_ns_ = unpolled;
    if (unpolled > 100'000'000) ++unpolled_over_100ms_;

    // The load another core reads (core_load.hpp, BL-S1): no clock read of
    // its own, only the span and hold this function already has, and only
    // where another core exists to read it (BL-R9) - not a table attached
    // for the page reader alone at one core (DE-Q14).
    if (!publishes_load_) return;
    const auto kFg = static_cast<std::size_t>(SchedulingGroupIndex(SchedulingGroup::kForeground));
    CoreLoad::Slot& load = CoreLoad::Of(core_id_);
    load.queued_foreground.store(static_cast<std::uint32_t>(ready_queues_[kFg].size()),
                                 std::memory_order_relaxed);
    load_window_span_ns_ += span;
    load_window_hold_ns_ += hold;
    if (load_window_span_ns_ >= CoreLoad::kWindowNs) {
        const std::uint64_t fg = polled_ns_total_[kFg] - load_window_fg_mark_ns_;
        load.busy_ppm.store(
            static_cast<std::uint32_t>(load_window_hold_ns_ * 1'000'000 / load_window_span_ns_),
            std::memory_order_relaxed);
        load.foreground_ppm.store(
            static_cast<std::uint32_t>(std::min(fg, load_window_span_ns_) * 1'000'000 /
                                       load_window_span_ns_),
            std::memory_order_relaxed);
        load_window_fg_mark_ns_ = polled_ns_total_[kFg];
        load.window_end_ns.store(now, std::memory_order_relaxed);
        load.active_sessions.store(load.active_now.load(std::memory_order_relaxed),
                                   std::memory_order_relaxed);
        load.active_now.store(load.running.load(std::memory_order_relaxed),
                              std::memory_order_relaxed);
        load_window_span_ns_ = 0;
        load_window_hold_ns_ = 0;
    }
}

void Scheduler::Run() {
    // **No reset here since AU-S3, and the reset was the bug.** This began
    // `stopped_ = false`, which was harmless while a stop could only arrive
    // as a message - the handler runs *inside* the loop, so the flag could
    // not already be set on entry. With `Stop()` callable from another
    // thread, a stop that lands between the worker thread being spawned and
    // this line was silently erased and the reactor ran forever. Found by
    // hanging the suite rather than by reading.
    //
    // A stop is therefore **sticky**: a scheduler that has been stopped stays
    // stopped, and re-running one is not a supported shape (no caller does -
    // every `Run()` in the tree is a fresh scheduler on a fresh thread).
    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("sched", "reactor loop entered, " + std::to_string(timers_.size()) +
                                 " timer(s) armed");
    }
    while (!stopped_) {
        RunOnce();
    }
    if (log_ != nullptr && log_->enabled(LogLevel::kDebug)) {
        log_->Debug("sched", "reactor loop left on Stop()");
    }
}

}  // namespace kds::sched
