#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "kds/base/log.hpp"
#include "kds/sched/ash_sampler.hpp"
#include "kds/sched/clock.hpp"
#include "kds/sched/io_backend.hpp"
#include "kds/sched/waker.hpp"
#include "kds/sched/waker_table.hpp"
#include "kds/sched/task.hpp"
#include "kds/sched/unit_stamps.hpp"

// The reactor (docs/spec/sched.md sections 2-4). One Scheduler runs on the
// calling thread. Still missing from sched.md's blueprint: the hierarchical
// timing wheel and the SLO-feedback controller. **No cross-core inbox**: a
// peer reaches this reactor only by writing shared state and kicking it
// through the wake registry (AR0-6-R1, `waker_table.hpp`). The ring
// transport retired (AT-S10d); its history is at cf889b63.
//
// Concurrency protocol: a Scheduler is core-local by construction - all of
// Submit()/RegisterIoHandler()/RunOnce()/Run() must be called from the
// single thread that owns this reactor. There is nothing to lock: the ready
// queues, the handler table and the consumed-runtime counters are plain
// (non-atomic) fields. The atomics on this class are the sleep flag, the
// stop flag and two wake counters, each of which says at its member why
// another thread reads it.
//
// **The read-only accessors are covered by that same rule**, and it has to
// be said because a getter reads as safe: iterations() and the
// group-accounting block below all read plain fields the reactor's
// thread writes without synchronization, so calling one from another thread
// while Run() proceeds is a data race. Every caller today reaches them from
// the reactor's own thread (`SHOW META` runs as a task on it) or after a
// join; a future off-core reader needs its own answer, not a getter.
//
// **`stopped()` is the one exception, and only it** (AU-S3). Its flag is
// atomic, so `Stop()` and `stopped()` are safe from any thread. Nothing else in this block became safe
// alongside it, and the next accessor to need cross-thread reads has to
// earn it the same way rather than by pointing here.

namespace kds::sched {

struct SchedulerConfig {
    // Max tasks drained from ready queues per RunOnce() (sched.md phase 4
    // loop budget) - keeps I/O-completion draining latency bounded under
    // load. Tunable; not a hard invariant.
    int max_tasks_per_iteration = 64;

    // Share weight per scheduling group (sched.md section 4's share-
    // proportional picking), indexed by SchedulingGroupIndex().
    std::array<std::uint32_t, kNumSchedulingGroups> group_shares{1000, 100, 50};

    // Consumed-runtime counters are halved (all groups at once, so
    // relative shares are preserved) once the largest counter exceeds this
    // many nanoseconds - sched.md section 4's "consumption counters decay
    // periodically so history does not dominate." The decay law itself is
    // Phase 2+ tuning; this is a simple placeholder that satisfies the
    // invariant without needing the SLO controller.
    std::uint64_t decay_threshold_ns = 1'000'000'000;  // 1 second

    // Longest the reactor will block in PollReady() when it has nothing
    // ready to run (sched.md section 7's idle policy). It is a *cap*, not
    // the sleep itself: a pending timer shortens it to that timer's
    // deadline, and a non-empty ready queue drops it to 0. The cap exists
    // so Stop() and anything that arrives outside the io backend are still
    // noticed promptly, rather than requiring a socket event to wake the
    // loop.
    int max_idle_block_ms = 10;
};

using IoHandler = std::function<void(const IoEvent&)>;

// Identifies an armed timer, for cancellation. Never reused, so cancelling
// an already-fired one-shot is a harmless no-op rather than a way to kill
// somebody else's timer.
using TimerId = std::uint64_t;
inline constexpr TimerId kInvalidTimerId = 0;

class Scheduler {
public:
    // One reactor's iteration holds (`holds_inside_run`, BI-S1).
    struct IterationHolds {
        std::uint64_t longest_ns = 0;
        std::uint64_t over_10ms = 0;
        std::uint64_t over_100ms = 0;
        std::uint64_t over_1s = 0;
    };

    Scheduler(const Clock& clock, IoBackend& io_backend, SchedulerConfig config = {});
    // Takes this core's entry out of the waker table it registered in
    // (`WakeRegistry::Unregister` says why).
    ~Scheduler();

    // This core's ASH sampler: its settings and its ring (CJ WE07).
    AshSampler& ash() noexcept { return ash_; }

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    // Enqueues a ready task into its scheduling group's run queue. Never
    // fails (rules.md #1: void-returning functions must be infallible) -
    // the queue is an unbounded std::deque in Phase 1; sched.md's fixed-
    // capacity/preallocated queue requirement is Phase 2+ work.
    void Submit(TaskPtr task);

    // Registers `handle` with the io backend for `interest`; any ready
    // event on it during phase 1 of a later RunOnce() invokes `handler`
    // (the handler is expected to Submit() a Task to actually do the work,
    // keeping phase-1 completion draining itself cheap and bounded).
    Status RegisterIoHandler(IoHandle handle, IoInterest interest, IoHandler handler);
    Status ModifyIoHandler(IoHandle handle, IoInterest interest);
    Status UnregisterIoHandler(IoHandle handle);

    // ---- The wake (sched.md §5 and §7, AR0-6-R1) ------------------------

    // Registers this reactor in the instance's wake registry as `core_id`,
    // and **arms the wake path** (waker.hpp): an eventfd registered with
    // this reactor's backend, so a peer that wrote shared state this core
    // parks on can end the block it is sitting in.
    //
    // **This is where a reactor becomes wakeable at all** - a lock-table
    // decide, a connection handoff and a stop all kick through the table.
    // Null registers nothing and arms nothing, which is every single-core
    // build: no fd, no flag stores, no syscalls (G2).
    //
    // Fallible: creating the eventfd and registering it can fail. A failure
    // is returned rather than swallowed because the consequence is silent -
    // every kick to this core would pay the idle block, which is a
    // millisecond nobody would think to look for.
    //
    // `publish_load`: this reactor writes its `CoreLoad` slot each iteration,
    // for the cores that read it (BL-S1). True wherever another core exists.
    // False for the one table a single-core instance attaches - the page
    // reader's (DE-Q14) - where nothing reads a load word and BL-R9 says
    // none is written.
    Status AttachWakerTable(WakeRegistry* table, std::uint32_t core_id, bool publish_load = true);

    std::uint32_t core_id() const noexcept { return core_id_; }

    // **The instance's start stamps** (`unit_stamps.hpp`, gate 1): from here
    // every submitted unit is stamped, and every iteration publishes this
    // core's word as `core`. Called on the startup thread before the first
    // submit; null stamps nothing, which is a reactor driven by hand.
    void AttachUnitStamps(UnitStamps* stamps, std::uint32_t core) noexcept {
        unit_stamps_ = stamps;
        unit_core_ = core;
    }

    // The clock this reactor was built on - what a task or handler stamps
    // time with, so nothing threads a second clock pointer beside it.
    const Clock& clock() const noexcept { return clock_; }
    // RunOnce() calls so far: a stamp for "did the loop iterate between two
    // events, or was it blocked" (`SHOW META`'s `sched_iterations`).
    std::uint64_t iterations() const noexcept { return iterations_; }

    // ---- Timers (sched.md section 6, phase 2) ---------------------------
    //
    // Backed by a binary min-heap keyed on deadline, *not* the hierarchical
    // timing wheel sched.md section 6 specifies - the wheel's win is O(1)
    // insertion at very high timer counts, and this reactor arms a handful
    // (checkpoint cadence, D3 flush interval). The wheel replaces this
    // without touching these signatures.
    //
    // A fired timer runs its callback directly in phase 2 rather than
    // submitting a task, so a timer callback must be as short as a phase-1
    // io handler: the thing it should do is Submit() the work.

    // Runs `fn` once, at the first RunOnce() whose clock reading is at or
    // past `deadline`. A deadline already in the past fires on the next
    // iteration, never retroactively.
    TimerId SubmitAt(MonoTimeNs deadline, std::function<void()> fn);

    // Runs `fn` every `period_ns`, first firing one period from now.
    // Re-armed from the *deadline* rather than from completion time, so a
    // slow callback does not make the interval drift outward; a callback
    // that overruns its period simply fires again immediately rather than
    // stacking up.
    //
    // **Each firing runs a copy of `fn`**: what a callback keeps from one
    // firing to the next lives outside it, never in a by-value capture.
    //
    // `phase_ns` delays the first firing, and with it every later one: the
    // re-arm keeps a timer's offset from the others armed beside it, so two
    // of one period and different phases never fall due together.
    TimerId SubmitEvery(MonoTimeNs period_ns, std::function<void()> fn, MonoTimeNs phase_ns = 0);

    // Disarms a timer. Safe for an id that has already fired or was never
    // valid; safe to call from inside the timer's own callback.
    void CancelTimer(TimerId id);

    std::size_t armed_timers() const noexcept { return timers_.size(); }

    // ---- Group accounting, read from outside (sched.md §4) --------------
    //
    // What makes §4's gap measurable: *"reactor time spent outside task
    // polls (the drain, the idle block) is charged to no group"*.
    //
    // Two counters per group, because one cannot answer the question:
    //
    // * `consumed_ns()` is the **scheduling** quantity - the share law's
    //   input - and it is *periodically halved* (MaybeDecayConsumedRuntime),
    //   so history does not dominate the pick. It says what the next pick
    //   will weigh, never how much time a group has had.
    // * `polled_ns_total()` and `polls_total()` are cumulative and never
    //   decay. `sum(polled_ns_total) / run_wall_ns()` is the fraction of
    //   reactor wall time spent inside task polls; one minus it is the time
    //   charged to no group, which is the number §4 owes.
    //
    // Reading these costs nothing; keeping them costs two integer adds per
    // poll, on the poll path, stated rather than hidden.
    std::uint64_t consumed_ns(SchedulingGroup group) const noexcept {
        return consumed_ns_[static_cast<std::size_t>(SchedulingGroupIndex(group))];
    }
    std::uint64_t polled_ns_total(SchedulingGroup group) const noexcept {
        return polled_ns_total_[static_cast<std::size_t>(SchedulingGroupIndex(group))];
    }
    // Tasks of the group queued now, parked ones included, on this reactor's
    // own thread: for `foreground`, the statements in progress on the core.
    std::size_t queued(SchedulingGroup group) const noexcept {
        return ready_queues_[static_cast<std::size_t>(SchedulingGroupIndex(group))].size();
    }
    std::uint64_t polls_total(SchedulingGroup group) const noexcept {
        return polls_total_[static_cast<std::size_t>(SchedulingGroupIndex(group))];
    }
    // Wall time since this reactor's first RunOnce(), by the injected clock.
    // Zero before the first iteration - never a negative or a made-up span,
    // which is what a construction-time origin would give a scheduler that
    // was built and not yet run.
    std::uint64_t run_wall_ns() const noexcept {
        if (!run_started_) return 0;
        const MonoTimeNs now = clock_.Now();
        return now > run_start_ns_ ? now - run_start_ns_ : 0;
    }

    // Runs one iteration of the fixed-order phase loop (sched.md section
    // 2). Returns true if any task ran, any I/O event was drained or any
    // timer fired.
    // Work to do once per loop iteration, **after** the ready tasks have
    // run and before the reactor blocks again.
    //
    // It exists for group commit, and the position is the whole of it. A
    // committing statement stages its commit record and parks; every other
    // runnable statement does the same in the same iteration; then this runs
    // once and makes all of them durable with one device sync. Put on a
    // timer instead, it would add that timer's period to every commit's
    // latency; run inside the task, it would sync per commit, which is the
    // batch-of-one this exists to end.
    //
    // Cheap when there is nothing to do - the WAL's drain returns
    // immediately when nothing is staged - so it is called unconditionally
    // rather than gated on whether a task ran.
    //
    // **It returns whether it did anything, and that is load-bearing.** The
    // idle policy (§7, `IdleTimeoutMs`) lets the reactor sleep on an
    // iteration where nothing advanced, and this hook is the one source of
    // progress that is neither a task poll nor an event: a statement parks
    // on `durable_lsn` and at one core it is *this* that moves it (above one
    // core the WAL writer kicks the parked core instead, BA-R4 part 1). A hook that answered
    // "nothing happened" while it was syncing would let the reactor block
    // between the staging and the wake-up, adding the drain interval to
    // every commit - the one regression this whole change must not cause.
    // `false` is for a tick that found nothing staged and did no I/O.
    void SetPostTaskHook(std::function<bool()> hook) { post_task_hook_ = std::move(hook); }

    // **Phase 5: submit pending I/O** (IO-AA-001-S3, `sched.md` §2). One call
    // per iteration, after the post-task hook, for a disk queue that batches
    // what this iteration's tasks asked for into one submission (B-ring,
    // `storage/ring_disk_queue.hpp`); unset, phase 5 is an empty test. It
    // answers whether anything is still waiting to be submitted - a
    // submission the kernel took only part of - and a `true` keeps the next
    // iteration from blocking, so the rest leaves at once. A request it did
    // submit completes through a descriptor in this reactor's readiness set,
    // which ends the block itself.
    void SetSubmitHook(std::function<bool()> hook) { submit_hook_ = std::move(hook); }

    bool RunOnce();

    // Runs RunOnce() until Stop() is called (from within a task, e.g. one
    // handling a shutdown command). Idle iterations block in the io backend
    // for up to `max_idle_block_ms`, or until the next timer is due,
    // whichever is sooner - so an idle reactor costs no CPU.
    void Run();

    // Diagnostic log, null (discard) by default; `log` must outlive the
    // scheduler. The reactor has no caller to return a Status to - Run()
    // is the top of the stack - so an io-backend failure has nowhere else
    // to go.
    void SetLogger(Logger* log) noexcept { log_ = log; }

    // Requests Run() to return after the current iteration. Idempotent.
    // **Callable from any thread** (AU-S3). Pair it with
    // `WakerTable::Kick` on the stopped core: the flag ends the loop, the
    // kick ends the block the loop is sitting in - write-then-kick, as every
    // cross-core signal is now (AR0-6-R1).
    void Stop() noexcept { stopped_.store(true, std::memory_order_relaxed); }

    // Destroys every queued task now, suspended frames and all. For an
    // owner whose tasks borrow objects it destroys before this scheduler:
    // a statement parked or between slices (BA-S15) reaches its dispatcher,
    // catalog and transaction manager from its frame's destructors. The
    // reactor's own thread, or none, after `Run` has returned.
    void DiscardTasks() noexcept {
        for (auto& queue : ready_queues_) queue.clear();
    }
    bool stopped() const noexcept { return stopped_.load(std::memory_order_relaxed); }

private:
    struct Timer {
        MonoTimeNs deadline;
        MonoTimeNs period_ns;  // 0 = one-shot
        TimerId id;
        std::function<void()> fn;
    };

    // Min-heap order: std::push_heap/pop_heap build a max-heap, so "less"
    // is the later deadline. Ties break on id, keeping firing order stable
    // for timers armed for the same instant.
    struct LaterDeadlineFirst {
        bool operator()(const Timer& a, const Timer& b) const noexcept {
            if (a.deadline != b.deadline) return a.deadline > b.deadline;
            return a.id > b.id;
        }
    };

    // Runs phase 4. `advanced` is set when any polled task actually ran
    // code - a task that completed, or one that suspended having executed
    // something (Task::advanced_in_last_poll). A round in which every poll
    // found a predicate still false leaves it alone, and that is what lets
    // the reactor sleep instead of re-asking forever.
    bool RunReadyTasks(bool& advanced);
    // Creates and registers this reactor's eventfd (AU-S1).
    Status ArmWaker();
    // The share-proportional pick over the groups with tasks still unpolled
    // this round (`remaining`, RunReadyTasks' count-down).
    bool PickNextGroup(const std::array<std::size_t, kNumSchedulingGroups>& remaining,
                       SchedulingGroup& out) const;
    void MaybeDecayConsumedRuntime();
    bool ExpireTimers();
    bool HasReadyTask() const noexcept;
    int IdleTimeoutMs() const noexcept;
    TimerId ArmTimer(MonoTimeNs deadline, MonoTimeNs period_ns, std::function<void()> fn);

    const Clock& clock_;
    IoBackend& io_backend_;
    SchedulerConfig config_;
    Logger* log_ = nullptr;
    // Consecutive failing PollReady() calls. A reactor whose backend is
    // broken fails every iteration, and one line per iteration would bury
    // the log - so only the transitions are reported (see RunOnce()).
    std::uint64_t consecutive_io_failures_ = 0;

    // Declared ahead of the queues, so it outlives every task they hold:
    // a task gives its stamp back here as it is destroyed.
    LiveStamps live_units_;
    std::array<std::deque<TaskPtr>, kNumSchedulingGroups> ready_queues_;
    // This core's ASH sampler (CJ WE07), asked once per turn.
    AshSampler ash_;
    std::array<std::uint64_t, kNumSchedulingGroups> consumed_ns_{};
    // The undecayed pair; the accessors above say why.
    std::array<std::uint64_t, kNumSchedulingGroups> polled_ns_total_{};
    std::array<std::uint64_t, kNumSchedulingGroups> polls_total_{};
    // Set on the first RunOnce(), so run_wall_ns() spans iterations rather
    // than a lifetime that may have begun long before the reactor started.
    // The flag rather than a zero sentinel: an injected test clock legally
    // reads 0 at its first tick, and a sentinel would then report a
    // never-started reactor forever.
    MonoTimeNs run_start_ns_ = 0;
    bool run_started_ = false;
    std::unordered_map<IoHandle, IoHandler> io_handlers_;
    std::vector<IoEvent> io_events_scratch_;

    // The instance's wake registry, borrowed. Held for one reason beyond
    // registering into it: `wakes_sent()` reads its counter, and after
    // AU-S1b that counter is the only one there is.
    const WakeRegistry* wakers_ = nullptr;
    bool publishes_load_ = false;  // `AttachWakerTable`'s `publish_load`
    // The table this reactor registered in, to unregister from.
    WakeRegistry* registered_in_ = nullptr;

    // **The wake path** (waker.hpp), armed at `AttachWakerTable` and absent
    // on every single-core build.
    //
    // `idle_word_` is written by *other cores' threads*, which is the one
    // place in this reactor where that is true and why it is atomic: the
    // kick's half of `waker_table.hpp`'s handshake sets its pending bit,
    // this reactor's half its sleeping bit, each by a read-modify-write
    // (EN-S1).
    std::optional<Waker> waker_;
    std::atomic<std::uint8_t> idle_word_{0};
    // Iterations that blocked with the flag raised.
    //
    // **Atomic, unlike every other counter on this class**, and the
    // exception is deliberate: "is that reactor asleep yet" is a question
    // only another thread can usefully ask, so its accessor is one the
    // class-level "reactor thread only" rule does not cover. Relaxed, and
    // free: it is touched only on an iteration that was about to block,
    // which by construction is an iteration with nothing ready to run.
    std::atomic<std::uint64_t> idle_blocks_{0};
    // Idle blocks taken with tasks still sitting in the ready queues - all
    // of them parked (§7's "parked is not ready"): each is an iteration a
    // reactor that treated parked as ready would have spun through.
    std::atomic<std::uint64_t> parked_idle_blocks_{0};
    // How long this reactor has actually spent inside the block (D7 of the
    // v2.3.0 order). A plain integer, unlike the two counters above: nothing
    // outside this reactor's own thread has a use for it. Touched only on
    // an iteration that was about to block, which is by construction an
    // iteration with nothing to run.
    //
    // It is what makes the reactor's wall clock add up:
    // `run_wall_ns - sum(polled_ns_total) - idle_block_ns` is the time
    // charged to no group *and* spent doing something (sched.md §4's gap),
    // where before it was that plus the sleep in one lump.
    std::uint64_t idle_block_ns_ = 0;
    IterationHolds holds_inside_run_;
    IterationHolds holds_outside_run_;
    std::array<std::uint64_t, kNumSchedulingGroups> longest_poll_ns_{};
    std::array<std::uint64_t, kNumSchedulingGroups> polls_over_10ms_{};
    std::array<std::uint64_t, kNumSchedulingGroups> polls_over_100ms_{};
    std::uint64_t iteration_polled_ns_ = 0;
    std::uint64_t longest_unpolled_ns_ = 0;
    std::uint64_t unpolled_over_100ms_ = 0;
    // The current `CoreLoad` window (core_load.hpp): its wall span, the part
    // of it the reactor held, and `foreground`'s polled total at its start.
    std::uint64_t load_window_span_ns_ = 0;
    std::uint64_t load_window_hold_ns_ = 0;
    std::uint64_t load_window_fg_mark_ns_ = 0;
    void RecordIterationHold(MonoTimeNs start_ns, MonoTimeNs block_ns,
                             std::uint64_t run_edges_at_entry) noexcept;

public:
    // The wake path, from this reactor's side: iterations that actually
    // blocked with the flag raised. Diagnostics and tests, and - with
    // `parked_idle_blocks()` and `wakes_received()` below, which reads the
    // `Waker`'s own atomic and a `waker_` engaged at attach before any
    // worker exists - one of the three accessors on this class that may be
    // read from another thread (see the members).
    std::uint64_t idle_blocks() const noexcept {
        return idle_blocks_.load(std::memory_order_relaxed);
    }
    // Blocks taken while parked tasks were queued - the spin that used to
    // happen instead. See the member.
    std::uint64_t parked_idle_blocks() const noexcept {
        return parked_idle_blocks_.load(std::memory_order_relaxed);
    }
    // Wall time inside a `PollReady` this reactor was **allowed** to block
    // in - its sleep, plus the syscall around it. An iteration with
    // anything runnable passes a timeout of 0 and is not counted, so this
    // is the idle policy's own time and never a busy reactor's. The
    // denominator `run_wall_ns()` already provides.
    std::uint64_t idle_block_ns() const noexcept { return idle_block_ns_; }

    // **How long one iteration held this reactor** (BI-S1): its span less
    // its idle block, so a turn that slept 10 ms waiting for work is not a
    // 10 ms stall. Split by whether a checkpoint run of this core
    // overlapped the iteration (`sched/checkpoint_census.hpp`), because the
    // question BI asks is what a run does to the turn and the answer needs
    // its own baseline. Reactor-thread only, like every plain field here.
    const IterationHolds& holds_inside_run() const noexcept { return holds_inside_run_; }
    const IterationHolds& holds_outside_run() const noexcept { return holds_outside_run_; }
    // **Who held it** (BI-S5): one task poll's longest, per group, and the
    // longest stretch of one iteration no poll accounts for - timer
    // callbacks, the post-task drain, io handlers - with how many passed
    // 100 ms. Reactor-thread only.
    std::uint64_t longest_poll_ns(SchedulingGroup group) const noexcept {
        return longest_poll_ns_[static_cast<std::size_t>(SchedulingGroupIndex(group))];
    }
    std::uint64_t polls_over_10ms(SchedulingGroup group) const noexcept {
        return polls_over_10ms_[static_cast<std::size_t>(SchedulingGroupIndex(group))];
    }
    std::uint64_t polls_over_100ms(SchedulingGroup group) const noexcept {
        return polls_over_100ms_[static_cast<std::size_t>(SchedulingGroupIndex(group))];
    }
    std::uint64_t longest_unpolled_ns() const noexcept { return longest_unpolled_ns_; }
    std::uint64_t unpolled_over_100ms() const noexcept { return unpolled_over_100ms_; }
    // Wakes written to **this** reactor's eventfd, by any sender. Zero
    // where the wake path is not armed.
    std::uint64_t wakes_received() const noexcept {
        return waker_.has_value() ? waker_->wakes() : 0;
    }
    // Wakes this instance has written to *every* destination, so the same
    // number on every core and equal to the sum of every core's
    // `wakes_received()`. Instance-wide because the counter is the waker
    // table's: one object serves all N reactors, and a stop, a lock-table
    // decide and a connection handoff are all counted there.
    std::uint64_t wakes_sent() const noexcept {
        return wakers_ != nullptr ? wakers_->kicks() : 0;
    }
    // Whether this reactor can be woken at all: true once it attached to a
    // wake table, which a served instance's every core does - core 0 of a
    // one-core instance to its table of one entry (DE-Q14, FA-S4). False on
    // a reactor driven by hand with none.
    bool wake_armed() const noexcept { return waker_.has_value(); }

private:
    UnitStamps* unit_stamps_ = nullptr;
    std::uint32_t unit_core_ = 0;
    std::uint32_t core_id_ = 0;
    std::uint64_t iterations_ = 0;
    // Tasks ever queued (Submit). Only ever compared across one RunOnce, to
    // notice work that appeared mid-iteration; the absolute value is not
    // meaningful and it is allowed to wrap.
    std::uint64_t submits_ = 0;
    // Whether the previous full iteration changed anything - the input to
    // "parked is not ready" (IdleTimeoutMs). **Starts true**: a reactor
    // that has never iterated has not established that there is nothing to
    // do, and must not open by sleeping on a queue it has not looked at.
    bool last_iteration_advanced_ = true;

    std::vector<Timer> timers_;                  // heap, LaterDeadlineFirst
    std::unordered_set<TimerId> cancelled_timers_;
    TimerId next_timer_id_ = kInvalidTimerId + 1;

    // **Atomic** (AU-S3): `Stop()` is callable from another thread, so a
    // stop crosses cores directly.
    //
    // Relaxed on both sides: nothing is published through this flag. It says
    // only "leave the loop", and everything the stopping core needs to see is
    // ordered by the join that follows.
    std::atomic<bool> stopped_{false};
    std::function<bool()> post_task_hook_;
    std::function<bool()> submit_hook_;  // phase 5; see SetSubmitHook
};

}  // namespace kds::sched
