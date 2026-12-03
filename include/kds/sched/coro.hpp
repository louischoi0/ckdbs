#pragma once

#include <coroutine>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <utility>

#include "kds/base/status.hpp"
#include "kds/sched/task.hpp"
#include "kds/sched/wait_state.hpp"

// C++20 stackless coroutines as the engine's task representation
// (`docs/spec/sched.md` §3, settled 2026-08-05).
//
// ---- The decision, and what it costs ------------------------------------
//
// Chosen over callback/future chains (which would invert the executor) and
// stackful fibers (a stack per in-flight statement, which an engine sizing
// itself in pages cannot price), so that a wait is expressible without
// blocking the reactor or hand-writing a state machine.
//
// What coroutines cost:
//
//   - **A frame is a block of memory per coroutine, made at its call and
//     freed at its destruction.** Without `KDS_CORO_FRAME_CACHE` the block
//     is a heap allocation. With it, a frame of at most 2,048 bytes takes
//     an idle block of its size class from its thread's list
//     (`CoroFrameCache` below) and reaches the heap only when that list is
//     empty - the class's first frames on the thread, frames past 64 of a
//     class live at once, blocks freed on another thread - and a larger
//     frame is always a heap allocation. Either way the frame is
//     constructed, resumed and destroyed per call. **Priced at GD's close**
//     on one host (aarch64, Bionic's allocator; `bench/coro_frame_price_bench.cpp`,
//     one thread, a loop that is the allocator's best case; the commit and
//     the rest are the results file's, `results-gd-close-*.md` under
//     `bench/`): a frame that runs to its end at its first resume costs
//     46 ns with the cache and 201 ns without, where the same body as a
//     plain call costs 5 ns; its block alone 22 ns and 185 to 213 ns. So a
//     recycled frame is still about ten calls, and that is why this is for
//     *suspendable* work - a statement or a wait - and never for the
//     per-tuple path (`sched.md` §3; the rule stands). sched.md §2's "no
//     allocation in steady state" applies to the reactor loop, which this
//     does not touch.
//   - **A coroutine is not a task until it is submitted**, and the frame
//     lives until the handle is destroyed. `CoroTask` owns it, so a dropped
//     task destroys a suspended coroutine's frame rather than leaking it.
//   - **They compose badly with `Status`-returning code** unless the
//     coroutine returns one itself, which is why `Coro` carries a Status.
//
// ---- Why this needed no change to Scheduler -----------------------------
//
// `Task::Poll()` returning `kSuspended`/`kDone`, with the scheduler
// re-enqueueing on the former, is already a coroutine's resume protocol:
// `CoroTask::Poll()` resumes the handle and reports whether it finished.
//
// ---- Readiness, and the one thing to be careful about -------------------
//
// A suspended task is re-enqueued and polled again next iteration. For a
// coroutine waiting on something that has not happened, that is a **poll
// loop**: correct, bounded by the loop budget, and wasteful in proportion to
// how long the wait is. `WaitFor` below therefore checks a flag before
// resuming, so the coroutine body is entered only when its condition holds -
// the spin costs a predicate call per iteration, not a resume.
//
// An event-driven version (the resumer re-submits the task) is not built:
// it needs the waiter to be reachable from the resumer, a lifetime
// question. A parked task is re-polled; the reactor's idle policy keeps
// that from spinning (`scheduler.cpp`, sched.md §7).

namespace kds::sched {

// What `Coro::promise_type::unhandled_exception` does: names the exception on
// stderr and aborts the process. Called from inside the catch handler, which
// is how it reaches the in-flight exception.
[[noreturn]] void StopOnEscapedException() noexcept;

// ---- The frame cache (GD-S3) ----------------------------------------------
//
// Where a `Coro` frame's memory comes from. `AllocateCoroFrame` and
// `FreeCoroFrame` are what `Coro::promise_type`'s `operator new` and
// `operator delete` call, and no other type's: in a build with
// `KDS_CORO_FRAME_CACHE` (CMake's option of that name, by default on in a
// `Release` build with no sanitizer and off in every other) they are
// `CoroFrameCache`'s, and without it they are `::operator new` and
// `::operator delete`, so that a sanitizer sees each frame's own lifetime.
// `coro.cpp` refuses the option under ASan or TSan.
//
// **Protocol: one cache a thread, and no state any other thread reads.** No
// lock and no atomic. A block is always one whole `::operator new`
// allocation of its class's size plus a header naming the cache that made
// it, so any thread may hand any block to `::operator delete`:
//
//   - `Allocate(n)`: `n` above `kMaxFrameBytes` is `::operator new(n)`, as
//     before the cache. Otherwise the class is `n` rounded up to
//     `kClassStepBytes`; a block on that class's free list is taken, else
//     one is made by `::operator new` - under the process's new-handler, so
//     an allocation failure stops the process as it always did
//     (`fail_stop.hpp`).
//   - `Free(p, n)`: a block made by this thread's cache goes on its class's
//     list while the list is under `kMaxBlocksPerClass`, else to
//     `::operator delete`. **A block another thread's cache made goes to
//     `::operator delete` and is counted** (`foreign_frees`), never listed:
//     the cache does not assume a frame is freed where it was made. The
//     count is the freeing thread's, so `sys.meta` shows a core's and a
//     thread that is no reactor counts where nothing reads.
//   - A thread's lists are released when the thread ends. A frame made or
//     freed on the thread after that (a static's destructor) is never
//     kept: it goes to `::operator delete` when freed.
//
// The header's owner is compared, never followed, so a block that outlives
// its thread is safe to free anywhere; were a later thread's cache to stand
// at the dead one's address the block would be listed there, which is sound
// because a block is a whole allocation of its class's size.
//
// **The bound**: a thread keeps at most `kMaxIdleBytes` idle, 1,130,496
// bytes (`docs/spec/sched.md` §3). The cache holds no clock and no
// randomness, and chooses no statement's path: a run with it and without it
// is the same run.
struct CoroFrameCacheStats {
    std::uint64_t recycled = 0;       // allocations served from a list
    std::uint64_t global_allocs = 0;  // allocations that reached ::operator new
    std::uint64_t foreign_frees = 0;  // blocks freed here that another thread's cache made
    std::uint64_t cached_blocks = 0;  // blocks idle on this thread's lists now
    std::uint64_t cached_bytes = 0;   // their bytes, headers included
};

class CoroFrameCache {
public:
    // The classes are uniform steps so that a frame whose size moves with
    // the compiler or a local variable stays in a class: at `165faba7f` the
    // binary's coroutine frames run from 80 to 1,616 bytes and a point
    // `SELECT`'s four are 376, 416, 1,304 and 1,552
    // (`bench/v3.6.2/archive/gd/s1/frames.json`).
    static constexpr std::size_t kClassStepBytes = 128;
    static constexpr std::size_t kClassCount = 16;
    static constexpr std::size_t kMaxFrameBytes = kClassStepBytes * kClassCount;  // 2,048
    // What keeps the frame at the alignment `::operator new` gives.
    static constexpr std::size_t kHeaderBytes = __STDCPP_DEFAULT_NEW_ALIGNMENT__;
    // 64 statements suspended at once on one core recycle whole. What the
    // GD-S3 cells left idle on a core is in the stage's results file
    // (`results-gd-s3-cache-*.md` under `bench/`).
    static constexpr std::size_t kMaxBlocksPerClass = 64;
    // Every list full: 64 * (128 + 256 + ... + 2,048 + 16 * 16).
    static constexpr std::size_t kMaxIdleBytes =
        kMaxBlocksPerClass *
        (kClassStepBytes * (kClassCount * (kClassCount + 1) / 2) + kClassCount * kHeaderBytes);

    static void* Allocate(std::size_t bytes);
    static void Free(void* frame, std::size_t bytes) noexcept;

    // This thread's counters.
    static CoroFrameCacheStats StatsOfThisThread() noexcept;
    // Returns this thread's idle blocks to the global allocator. What a
    // thread's end runs; a test calls it to start from empty lists.
    static void ReleaseIdleOnThisThread() noexcept;
};

// A `Coro` frame's memory: the cache's in a build with it, the global
// allocator's without. Out of line so that no translation unit's promise
// depends on the option.
void* AllocateCoroFrame(std::size_t bytes);
void FreeCoroFrame(void* frame, std::size_t bytes) noexcept;
// Whether this build's `Coro` frames go through the cache.
bool CoroFramesAreCached() noexcept;

// A coroutine that runs on a reactor and finishes with a Status.
//
// Lazily started: `initial_suspend` suspends, so calling a `Coro` function
// creates the frame and runs nothing. The first `Poll()` runs it to its
// first suspension point. That is what makes submitting a coroutine and
// running it two separate acts, exactly as it is for any other task.
class Coro {
public:
    struct promise_type {
        Status result = Status::OK();

        // What this coroutine is waiting for, set by `WaitFor` as it
        // suspends and cleared by whoever resumes it.
        //
        // It lives on the promise rather than in the awaitable because the
        // *resumer* is the one that has to consult it: an awaitable's
        // `await_ready` runs once, at the `co_await`, so a condition that
        // was false then is never re-examined - the coroutine would suspend
        // once and resume on the next poll regardless. `CoroTask::Poll()`
        // reads this instead, which is what makes a wait actually wait.
        const bool* wait_flag = nullptr;

        // The predicate form of the same thing (see WaitUntil below): a
        // condition that is not a bool somebody sets, but a question worth
        // re-asking - "is my commit durable yet". Pointed at rather than
        // owned for the reason `wait_flag` is: the promise is polled from
        // outside the coroutine, and the object it points at lives in the
        // coroutine frame, which outlives every poll that can see it.
        const std::function<bool()>* wait_pred = nullptr;

        // The child this coroutine is co_awaiting, when it is (P4d-1). Set
        // by AwaitCoro as the parent suspends, cleared by await_resume when
        // the child's result is taken. It lives on the promise for
        // wait_flag's reason: the *poller* consults it - CoroTask::Poll
        // walks this chain to find the deepest pending coroutine, which is
        // the one a resume must enter. Non-owning: the awaiter object in
        // the parent's frame owns the child frame, and outlives every poll
        // that can see this handle by construction.
        std::coroutine_handle<promise_type> active_child{};

        // The frame's memory (the frame cache above). Declared here and on
        // no other type: only a `Coro` frame is recycled.
        static void* operator new(std::size_t bytes) { return AllocateCoroFrame(bytes); }
        static void operator delete(void* frame, std::size_t bytes) noexcept {
            FreeCoroFrame(frame, bytes);
        }

        Coro get_return_object() {
            return Coro(std::coroutine_handle<promise_type>::from_promise(*this));
        }

        // Lazy start (see above).
        std::suspend_always initial_suspend() noexcept { return {}; }

        // **Suspends at the end rather than self-destructing**, so the
        // handle stays valid for `done()` and for reading `result` after
        // the body has run. CoroTask destroys the frame; a coroutine that
        // destroyed itself here would leave that owner with a dangling
        // handle.
        std::suspend_always final_suspend() noexcept { return {}; }

        void return_value(Status s) { result = std::move(s); }

        // **An exception that escapes the body stops the process**
        // (`docs/spec/sched.md` §3): returning here would complete the
        // statement as `Status::OK()`.
        [[noreturn]] void unhandled_exception() noexcept { StopOnEscapedException(); }
    };

    Coro() noexcept = default;
    explicit Coro(std::coroutine_handle<promise_type> handle) noexcept : handle_(handle) {}

    Coro(const Coro&) = delete;
    Coro& operator=(const Coro&) = delete;
    Coro(Coro&& other) noexcept : handle_(std::exchange(other.handle_, {})) {}
    Coro& operator=(Coro&& other) noexcept {
        if (this != &other) {
            Destroy();
            handle_ = std::exchange(other.handle_, {});
        }
        return *this;
    }
    ~Coro() { Destroy(); }

    bool valid() const noexcept { return handle_ != nullptr; }
    bool done() const noexcept { return handle_ == nullptr || handle_.done(); }

    // The status the body returned. Meaningful only once `done()`.
    const Status& result() const noexcept { return handle_.promise().result; }

    // Runs to the next suspension point.
    void Resume() {
        if (handle_ != nullptr && !handle_.done()) handle_.resume();
    }

    // The deepest pending coroutine in a chain - the one a resume must
    // enter. A parent suspended on `co_await child` makes no progress until
    // the child finishes, and resuming it early re-enters the await (the
    // bug the first conversion shipped for one build); a finished child
    // stops the walk at its parent, whose resume runs await_resume and
    // takes the result. One walk, shared by CoroTask::Poll and
    // TryResumeDeepest, so the two cannot drift.
    static std::coroutine_handle<promise_type> DeepestPending(
        std::coroutine_handle<promise_type> from) noexcept {
        auto active = from;
        while (active.promise().active_child != nullptr &&
               !active.promise().active_child.done()) {
            active = active.promise().active_child;
        }
        return active;
    }

    // The wait check, shared by CoroTask::Poll and TryResumeDeepest for
    // DeepestPending's reason - a copy of six lines is a place for the
    // two to drift apart. True when the coroutine may be entered; a
    // satisfied wait is consumed on the way (each cleared as it passes,
    // so a later re-park never reads a stale one), an unsatisfied one
    // is left in place and answers false.
    static bool ConsumeWaitIfSatisfied(std::coroutine_handle<promise_type> h) {
        auto& p = h.promise();
        if (p.wait_flag != nullptr && !*p.wait_flag) return false;
        p.wait_flag = nullptr;
        if (p.wait_pred != nullptr && !(*p.wait_pred)()) return false;
        p.wait_pred = nullptr;
        return true;
    }

    // Resumes the deepest pending coroutine - unless it is parked on a
    // wait that does not currently hold, in which case nothing is resumed
    // and `false` comes back. The synchronous boundary drivers (P4d-2's
    // RunToCompletionAtWalkBoundary) run on this instead of a bare resume:
    // a synchronous caller cannot deliver what a wait waits for, and
    // resuming past an unsatisfied `WaitFor` acts as though the reply had
    // arrived.
    bool TryResumeDeepest() {
        if (handle_ == nullptr || handle_.done()) return true;
        auto active = DeepestPending(handle_);
        if (!ConsumeWaitIfSatisfied(active)) return false;
        active.resume();
        return true;
    }

    // Hands the frame to a new owner - CoroTask, in every intended use.
    std::coroutine_handle<promise_type> Release() noexcept {
        return std::exchange(handle_, {});
    }

    // The handle, still owned here - AwaitCoro links it into the parent's
    // promise while keeping ownership in the awaiter.
    std::coroutine_handle<promise_type> Handle() const noexcept { return handle_; }

private:
    void Destroy() noexcept {
        if (handle_ != nullptr) {
            handle_.destroy();
            handle_ = {};
        }
    }

    std::coroutine_handle<promise_type> handle_{};
};

// ---- Awaiting a child Coro (P4d-1) ---------------------------------------
//
// `co_await SomeCoroFn(...)` inside a Coro: the enabling primitive for the
// executor conversion, whose call graph is mutually recursive - a parent
// step cannot call a child step's coroutine without a way to wait for it.
//
// Poll-driven like everything here: suspending records the child on the
// parent's promise, and CoroTask::Poll resumes the *deepest* pending
// coroutine in that chain - so a grandchild parked on WaitFor costs the
// same one predicate check its flat equivalent would, and nothing resumes
// a parent whose child still runs. There is deliberately no symmetric
// transfer: the scheduler's unit is one Poll, and keeping every resume
// inside Poll is what keeps the suspend audit's placement (one call site)
// true.
//
// The awaiter owns the child frame (the Coro moves in) and lives in the
// parent's frame for exactly the span of the co_await expression - which is
// the lifetime argument in one sentence: the child cannot outlive the
// await that reads its result, and destroying the parent mid-await
// destroys the child with it, leak-free, exactly as CoroTask's owning
// destructor promises for the whole chain.
class AwaitCoro {
public:
    explicit AwaitCoro(Coro child) noexcept : child_(std::move(child)) {}

    // Never ready eagerly: the child is lazily started (initial_suspend
    // suspends), so it has not run a line yet, and running it here would
    // put a resume outside Poll.
    bool await_ready() const noexcept { return false; }

    void await_suspend(std::coroutine_handle<Coro::promise_type> parent) noexcept {
        parent_ = parent;
        parent.promise().active_child = child_.Handle();
    }

    Status await_resume() noexcept {
        if (parent_ != nullptr) parent_.promise().active_child = {};
        return child_.done() ? child_.result()
                             : Status::InvalidArgument(
                                   "co_await resumed before its child coroutine finished");
    }

private:
    Coro child_;
    std::coroutine_handle<Coro::promise_type> parent_{};
};

inline AwaitCoro operator co_await(Coro&& child) noexcept {
    return AwaitCoro(std::move(child));
}

// ---- Suspension safety --------------------------------------------------
//
// A hook a higher layer installs to answer one question: **is it safe for a
// coroutine to be suspended right now?** It returns a reason when it is
// not, and an empty view when it is.
//
// It exists because the executor is about to grow suspension points, and
// the thing it must never do is suspend while holding a **page span**. The
// existing rule (`docs/spec/parser-v2.md` I15's R1, enforced by
// `exec/step_vm.cpp`'s PageSpanGuard) already forbids a page *fetch* under
// a live span, because nothing pins the frame the span points into.
// Suspending under one is strictly worse: the span stays live not for the
// length of a nested call but for arbitrary wall time, across every other
// statement that runs on this core in between.
//
// A hook rather than a direct call because of layering - `sched/` sits
// below `exec/` and must not know what a page is. `exec` installs it.
//
// **Debug builds only** at the call site below, so release pays nothing.
using SuspendAuditFn = std::string_view (*)();

// Installs the audit. Null (the default) disables it.
void SetSuspendAudit(SuspendAuditFn fn) noexcept;
SuspendAuditFn suspend_audit() noexcept;

// Whether any audit has fired since the last reset, and what it said. A
// test reads these; nothing in the engine branches on them.
bool SuspendAuditTripped() noexcept;
std::string_view SuspendAuditReason() noexcept;
void ResetSuspendAudit() noexcept;

// Runs the audit, if one is installed, and records a failure. Called from
// CoroTask::Poll() in debug builds at the moment a coroutine suspends.
void NoteSuspension() noexcept;

// Runs a `Coro` on a scheduler. Owns the frame: dropping the task destroys
// a coroutine suspended anywhere, which is what makes a cancelled or
// abandoned statement leak nothing.
class CoroTask final : public Task {
public:
    using DoneFn = std::function<void(const Status&)>;

    // `on_done` is invoked once, with the coroutine's returned Status, when
    // it finishes. Optional.
    CoroTask(SchedulingGroup group, Coro coro, DoneFn on_done = {})
        : Task(group), handle_(coro.Release()), on_done_(std::move(on_done)) {
#ifndef KDS_WAIT_INSTRUMENTATION_OFF
        wait_.since_ns = WaitNow();  // RUNNABLE from submission (CJ WE02)
#endif
    }

    CoroTask(const CoroTask&) = delete;
    CoroTask& operator=(const CoroTask&) = delete;

    ~CoroTask() override {
        if (handle_ != nullptr) handle_.destroy();
    }

    PollResult Poll() override {
        if (handle_ == nullptr) return PollResult::kDone;

        // What the idle policy reads back (Task::advanced_in_last_poll).
        // A Poll that resumes nothing executed none of this coroutine's
        // code: it asked a predicate, got false, and returned. The reactor
        // may sleep on a queue of those; it may not sleep on a task that
        // ran. Counted from `resumes_` rather than a separate flag so the
        // two can never disagree.
        const std::uint64_t resumes_at_entry = resumes_;
        last_poll_advanced_ = true;
        bool entered = false;  // CJ WE02: the wait-state hooks bracket a resuming poll only

        // One Poll runs the chain until it genuinely parks or finishes -
        // the multi-resume loop is what a flat coroutine gets for free by
        // running through ready awaits in one resume, owed equally to a
        // chain whose child just finished: stopping after each level would
        // charge one scheduler round-trip per stack frame (P4d-1).
        while (!handle_.done()) {
            // The deepest pending coroutine is the one a resume must enter
            // (Coro::DeepestPending's rationale).
            auto active = Coro::DeepestPending(handle_);

            // The wait check, before the resume: a coroutine parked on a
            // condition that still does not hold costs one predicate call
            // this iteration and is not entered at all.
            if (!Coro::ConsumeWaitIfSatisfied(active)) {
                // The park. Advanced only if an earlier turn of this same
                // loop already resumed something - a chain that ran two
                // frames and then parked did work, and the reactor must
                // not sleep on it.
                last_poll_advanced_ = (resumes_ != resumes_at_entry);
                if (entered) WaitOnPollExit(wait_, /*parked=*/true, /*done=*/false);
                return PollResult::kSuspended;
            }

            if (!entered) {
                WaitOnPollEnter(wait_);
                entered = true;
            }
            ++resumes_;
            active.resume();

            // Parked mid-body (WaitFor/Yield set a wait, or a plain yield):
            // this Poll is over. A finished child instead loops: the walk
            // now stops at its parent, which resumes in this same Poll.
            if (!active.done() && active.promise().active_child == nullptr) break;
        }
        if (entered) WaitOnPollExit(wait_, ParkedOnAWait(), handle_.done());
        if (!handle_.done()) {
#ifndef NDEBUG
            // The coroutine gave the core back. Anything it is still
            // holding that only makes sense within a call is now held
            // across every other task on this core - see SuspendAuditFn.
            NoteSuspension();
#endif
            return PollResult::kSuspended;
        }

        if (on_done_) on_done_(handle_.promise().result);
        return PollResult::kDone;
    }

    // Resumes made. Diagnostics and tests - a coroutine that waits a long
    // time shows up here as a large number, which is the poll loop the
    // header describes.
    std::uint64_t resumes() const noexcept { return resumes_; }

    bool advanced_in_last_poll() const noexcept override { return last_poll_advanced_; }
    TaskWaitState* wait_state_for_sampling() noexcept override { return &wait_; }

    // The task's wait state (read by its own core only, I1).
    const TaskWaitState& wait_state() const noexcept { return wait_; }
    // The session a statement task books its waits to (CJ WE05), set by the
    // task's submitter before its first poll (`TcpServer::SubmitStatement`).
    TaskWaitState& wait_state_mut() noexcept { return wait_; }

private:
    std::coroutine_handle<Coro::promise_type> handle_;
    DoneFn on_done_;
    std::uint64_t resumes_ = 0;
    TaskWaitState wait_;  // the task's state for the wait-event model (wait_state.hpp)

    // Whether the coroutine, left suspended, is parked on a wait (as opposed
    // to having yielded).
    bool ParkedOnAWait() const noexcept {
        if (handle_.done()) return false;
        const auto& p = Coro::DeepestPending(handle_).promise();
        return p.wait_flag != nullptr || p.wait_pred != nullptr;
    }
    // Starts true: a task that has never been polled is not a parked one,
    // and the idle policy must not read "never ran" as "nothing to do".
    bool last_poll_advanced_ = true;
};

// Makes a submittable task out of a coroutine.
inline std::unique_ptr<CoroTask> MakeCoroTask(SchedulingGroup group, Coro coro,
                                              CoroTask::DoneFn on_done = {}) {
    return std::make_unique<CoroTask>(group, std::move(coro), std::move(on_done));
}

// ---- Awaitables ---------------------------------------------------------

// `co_await Yield{}` - give the core back and continue on a later
// iteration. This is `docs/spec/sched.md` §3's mandatory cooperative yield,
// which until now could only be spelled by returning `kSuspended` from a
// hand-written task and remembering where you were.
struct Yield {
    bool await_ready() const noexcept { return false; }
    void await_suspend(std::coroutine_handle<>) const noexcept {}
    void await_resume() const noexcept {}
};

// `co_await WaitFor{&flag}` - suspend until `flag` becomes true.
//
// For a condition something on this reactor sets. **The flag must outlive
// the wait**, which in practice means it lives in the state its setter
// reaches - not on the coroutine's own stack frame before a `co_await` that
// could outlive it. A condition another core changes is read by a
// `WaitUntil` predicate instead, since a plain `bool` written from another
// thread is a data race.
//
// It records the flag on the promise as it suspends, and `CoroTask::Poll()`
// is what re-tests it (see `promise_type::wait_flag` for why it cannot be
// `await_ready`'s job). A long wait therefore costs one predicate call per
// reactor turn and never a resumed frame.
// Parks until `pred()` answers true, re-tested once per poll.
//
// `WaitFor`'s sibling, and the difference is what the condition *is*. A flag
// is set by whoever satisfies it, which suits a request whose reply arrives.
// A predicate is asked, which suits a watermark that moves for reasons this
// coroutine has no hook into - a commit waiting on `durable_lsn` is the
// first of those: the sync that satisfies it covers every waiter at once and
// knows about none of them.
//
// The predicate must not fetch a page or touch anything a suspension is not
// allowed to hold (see SuspendAuditFn); asking whether a number has moved is
// the shape it is for.
struct WaitUntil {
    const std::function<bool()>* pred = nullptr;

    bool await_ready() const noexcept { return pred == nullptr || (*pred)(); }

    template <typename P>
    void await_suspend(std::coroutine_handle<P> h) const noexcept {
        h.promise().wait_pred = pred;
    }

    void await_resume() const noexcept {}
};

struct WaitFor {
    const bool* flag = nullptr;

    // Already true: no suspension at all, so a reply that arrived before
    // the wait began costs nothing.
    bool await_ready() const noexcept { return flag != nullptr && *flag; }

    // Templated on the promise so it can reach `wait_flag`; a plain
    // `coroutine_handle<>` has no promise to reach.
    template <typename P>
    void await_suspend(std::coroutine_handle<P> h) const noexcept {
        h.promise().wait_flag = flag;
    }

    void await_resume() const noexcept {}
};

}  // namespace kds::sched
