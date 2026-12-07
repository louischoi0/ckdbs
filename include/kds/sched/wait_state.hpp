#pragma once

#include <array>
#include <atomic>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "kds/sched/clock.hpp"
#include "kds/sched/task.hpp"
#include "kds/stats/commit_span.hpp"
#include "kds/stats/wait_event.hpp"

// **A task's wait state and the `WaitScope` that sets it**
// (`instructions/v3.4.0/workorder-cj-wait-events-ash.md` §2.1-§2.5, CJ's WE02;
// decisions WD3, WD9).
//
// ---- The protocol --------------------------------------------------------
//
// A wait is a coroutine suspended in the cooperative loop, not a blocked
// thread, so every suspension point records itself. Each `CoroTask` owns one
// `TaskWaitState`; the core thread that polls it is its only reader and
// writer (I1) - plain stores, no atomic. Which task is running is the
// core-local `CoreWaitContext::current`, set by `CoroTask::Poll` around the
// span it resumes the coroutine, so a `WaitScope` needs no task argument.
//
//   ON_CPU    the task is being polled.
//   RUNNABLE  `Poll` returned without a park: the task is re-queued, and the
//             time to its next resume is booked as `sched.run_queue` (WD9).
//   WAITING   a `WaitScope` is open, or `Poll` found a park with none: I2's
//             violation. Counted in `CoreWaitContext::unscoped_parks`, its
//             time booked to no event, and an `assert` where
//             `CoreWaitContext::strict_scopes` is set (the server's reactor
//             threads set it; a unit test's synthetic coroutine, which parks
//             on a bare `WaitFor`, does not).
//   IDLE      a `WaitScope` on an `idle.*` event: not DB time.
//
// The hooks fire only on a poll that resumes the coroutine: a poll that asks
// a predicate, hears no, and returns is neither an exit nor an enter.
//
// ---- Time ----------------------------------------------------------------
//
// Read through the core's `Clock` seam (WD3): `sched::SystemClock`
// (`steady_clock`, `CLOCK_MONOTONIC` through the vDSO) in production, a
// `ManualClock` in tests (`SetWaitClock`). Instrumentation never reads a
// system clock directly.
//
// ---- Cost ----------------------------------------------------------------
//
// `KDS_WAIT_INSTRUMENTATION_OFF` compiles every hook to nothing. It exists
// for the P1 overhead measurement (WD12) and is never set in a production
// build.

namespace kds::sched {

enum class TaskState : std::uint8_t { kOnCpu = 0, kRunnable, kWaiting, kIdle };

// A counter its core writes and any core may read (WE05's views are read on
// the session's core, the totals belong to every core). One writer, so an
// add is a relaxed load and store, not a read-modify-write: a plain `mov` on
// the targets we build for. Converts to its value so a test compares it as a
// number.
class RelaxedU64 {
public:
    RelaxedU64() noexcept = default;
    RelaxedU64(const RelaxedU64& o) noexcept : v_(o.get()) {}
    RelaxedU64& operator=(const RelaxedU64& o) noexcept {
        set(o.get());
        return *this;
    }
    std::uint64_t get() const noexcept { return v_.load(std::memory_order_relaxed); }
    void set(std::uint64_t v) noexcept { v_.store(v, std::memory_order_relaxed); }
    void add(std::uint64_t d) noexcept { set(get() + d); }
    void raise_to(std::uint64_t v) noexcept {
        if (v > get()) set(v);
    }
    operator std::uint64_t() const noexcept { return get(); }  // NOLINT: a number in a comparison

private:
    std::atomic<std::uint64_t> v_{0};
};

// Histogram bucket k is [2^k, 2^(k+1)) microseconds; 0 us falls in bucket 0
// and the last bucket takes everything above (WD5, §2.6).
inline constexpr std::size_t kWaitHistogramBuckets = 32;

constexpr std::size_t WaitBucketOf(std::uint64_t ns) noexcept {
    const std::size_t k = static_cast<std::size_t>(std::bit_width((ns / 1000) | 1)) - 1;
    return k < kWaitHistogramBuckets ? k : kWaitHistogramBuckets - 1;
}

// A core's cumulative wait time per event (WE05). Fixed size, no allocation.
struct EventTotals {
    RelaxedU64 count;
    RelaxedU64 total_ns;
    RelaxedU64 max_ns;
    std::array<RelaxedU64, kWaitHistogramBuckets> histogram;

    // One event of `ns`: the one writer's.
    void Record(std::uint64_t ns) noexcept {
        count.add(1);
        total_ns.add(ns);
        max_ns.raise_to(ns);
        histogram[WaitBucketOf(ns)].add(1);
    }
};

// What a session accumulates (§2.6): count and total per event, and its CPU
// time. Its RUNNABLE time is its `sched.run_queue` row. The `current_*` words
// publish the session's task state for `sys.session_state`, written by the
// core running the task and read by any.
struct SessionWaitStats {
    struct PerEvent {
        RelaxedU64 count;
        RelaxedU64 total_ns;
    };
    // 0 while the slot holds no session: what a reader of the registry
    // asks before and after it copies the words (`MakeSessionWaitStats`).
    RelaxedU64 session_id;
    std::array<PerEvent, stats::kWaitEventCount> events{};
    RelaxedU64 on_cpu_ns;
    RelaxedU64 current_state;   // `TaskState`
    RelaxedU64 current_event;   // `stats::WaitEvent`
    RelaxedU64 current_p1;
    RelaxedU64 current_p2;
    RelaxedU64 current_p3;
    RelaxedU64 current_since_ns;
    // The running statement, for ASH (WE07): its shape's fingerprint (the
    // `fetch_id` the pattern system keys on, 0 for a kind that has none) and,
    // when the statement has one, the argument hash (WD11's opt-in rides on it).
    RelaxedU64 fingerprint;
    RelaxedU64 arg_hash;
    // The statement's shape (`pattern_id`), which the Cabin controller counts
    // by (WE13); `fingerprint` is its `fetch_id`.
    RelaxedU64 pattern_id;
    // **The log the session's task appended** (DF-Q12 (a)): every record's
    // encoded bytes, booked where it is appended (`BookLogAppend`) to the
    // session of the task being polled, as a wait is - so a record a
    // statement appends under no transaction is its own. Read only through
    // `SampleSessionCost`; no view shows the pair.
    RelaxedU64 log_bytes;
    RelaxedU64 log_records;
    // **What the session holds open** (DF-Q8 (a)), for `sys.session_state`'s
    // `txn_age_us` and `view_age_us`: when its explicit transaction began,
    // and when the read view it holds was minted - its transaction's, or its
    // running autocommit statement's - each the head of the statement that
    // did it, on the instance's monotonic clock; 0 with none held, or with
    // no clock. Written by `server::Session` on the core the session runs on.
    RelaxedU64 txn_began_ns;
    RelaxedU64 view_minted_ns;
};

// **A session's statistics folded to what one statement's cost is read
// from** (DF-Q6 (a), `instructions/v3.4.0/workorder-df-statistics-coverage.md`
// §7): its CPU time, its wait time by class, its blocking page reads and the
// log it appended. Taken on the session's own task at a statement's head and
// again at its end, each after a `FlushOnCpu`; the difference is the
// statement's, because a session runs one statement at a time. Meaningful
// only where `RunningTaskBooksTo(session)` held at both.
struct SessionCostSample {
    std::uint64_t on_cpu_ns = 0;
    // By `stats::WaitClass`: the total of every event of the class. `kCpu`
    // stays 0 - ON_CPU is `on_cpu_ns` - and a counter event adds no time.
    std::array<std::uint64_t, stats::kWaitClassCount> class_ns{};
    // The counts of `io.page_read`, `io.var_heap_read` and
    // `io.scan_ring_read`: the session's own blocking reads.
    std::uint64_t page_reads = 0;
    std::uint64_t log_bytes = 0;
    std::uint64_t log_records = 0;

    // Field by field: a later sample less an earlier is what lay between,
    // and such differences add up to a shape's sums.
    SessionCostSample& operator+=(const SessionCostSample& o) noexcept {
        on_cpu_ns += o.on_cpu_ns;
        for (std::size_t i = 0; i < class_ns.size(); ++i) class_ns[i] += o.class_ns[i];
        page_reads += o.page_reads;
        log_bytes += o.log_bytes;
        log_records += o.log_records;
        return *this;
    }
    friend SessionCostSample operator-(SessionCostSample later,
                                       const SessionCostSample& earlier) noexcept {
        later.on_cpu_ns -= earlier.on_cpu_ns;
        for (std::size_t i = 0; i < later.class_ns.size(); ++i) {
            later.class_ns[i] -= earlier.class_ns[i];
        }
        later.page_reads -= earlier.page_reads;
        later.log_bytes -= earlier.log_bytes;
        later.log_records -= earlier.log_records;
        return later;
    }
};
SessionCostSample SampleSessionCost(const SessionWaitStats& session) noexcept;

struct TaskWaitState {
    TaskState state = TaskState::kRunnable;  // a task not yet polled waits its turn
    stats::WaitEvent event = stats::WaitEvent::kOnCpu;
    std::uint64_t p1 = 0;
    std::uint32_t p2 = 0;
    std::uint32_t p3 = 0;
    MonoTimeNs since_ns = 0;  // when `state` was entered; a scoped wait's is its scope's start
    bool scoped = false;      // a `WaitScope` (not `Poll`) opened the WAITING state
    // The session this task runs a statement for, set by the dispatcher; null
    // for a background task. Not owned: the session outlives its statement.
    SessionWaitStats* session = nullptr;
    // A background task's number in ASH records, given by the sampler on first
    // sight (0: not yet); a statement task is told by its session.
    std::uint32_t background_id = 0;
    // Whether a poll has entered the task: its next `sched.run_queue` wait is
    // a yield's, not its submission's (FZ-S1, `RunQueueTotals`).
    bool polled = false;
};

// **The run queue's wait by cause, and the length of a poll** (FZ-S1,
// `instructions/v3.6.0/workorder-fz-run-queue-wait.md` FZ-Q1 to FZ-Q3;
// `wait-events.md`, `sched.run_queue`; `sys.run_queue_waits`). Booked on the
// core, every task's - a background task's too, as the event's core row is.
enum class RunQueuePart : std::uint8_t {
    // `sched.run_queue`, cut in two: from the task's submission to its first
    // poll, and from a yield to the poll that resumes it.
    kSubmitted = 0,
    kYielded,
    // **Not in `sched.run_queue`**: a task parked inside a wait event's scope,
    // from the start of the scheduler round that resumed it to its resume - not
    // a bound of its wake-to-resume either way (`sys-views.md` §6.6b) - booked
    // beside the event it parked on
    // and never taken out of that event's total. A commit's whole
    // wake-to-resume is `sys.commit_wait_spans`' `w5_resume`.
    kResumed,
};
inline constexpr std::size_t kRunQueuePartCount = 3;
inline constexpr std::array<const char*, kRunQueuePartCount> kRunQueuePartNames = {
    "submitted", "yielded", "resumed"};
struct RunQueueTotals {
    std::array<EventTotals, kRunQueuePartCount> parts{};
    // Every poll's length a scheduling group, parked re-polls included.
    std::array<EventTotals, kNumSchedulingGroups> polls{};
};

// **A core's parked commits, by span** (GC-S1, `stats/commit_span.hpp`;
// `docs/spec/wait-events.md`, `commit.wal_flush`): what `commit.wal_flush`'s
// time was spent on, for the commits that parked on this core. Booked by the
// core's own thread when a commit resumes (`wal::WalManager::EndCommitWait`),
// so every word has one writer.
struct CommitSpanTotals {
    // Per span: the commits, the summed and the longest time, the histogram.
    std::array<EventTotals, stats::kCommitSpanCount> spans{};
    // The device write that carried the record, alone: inside `w2_flush`,
    // and booked only where that write is known (a record written before its
    // commit parked has none).
    EventTotals flush_write;
    RelaxedU64 commits;  // parked commits whose spans were booked
    // Parked commits with no spans booked: an event was written over before
    // the commit resumed, or the wait ended on the log's stop.
    RelaxedU64 unattributed;
    RelaxedU64 unattributed_ns;  // their whole waits
    // Commits whose record a flush that was not this core's drain began to
    // write first - another core's, a ring-full appender's, a roll's seal:
    // their `w1_drain` ends at that write's start.
    RelaxedU64 written_before_drain;
    // Commits whose wait overlapped a segment roll, and their whole waits
    // (the order's H5). Counted whether or not the spans were.
    RelaxedU64 roll_overlapped;
    RelaxedU64 roll_overlapped_ns;
    // Device syncs that released at least one of this core's commits: a
    // core's commits over this is its mean commits a sync released.
    RelaxedU64 releasing_syncs;
    // **How many device syncs a commit waited through** (GC-S2): of the
    // booked commits not durable at their park, by the syncs that ended from
    // the park to the durable point, the covering one included - 1 (no other
    // sync ended first), 2, 3, 4, and 5 or more. A 2 is a commit for which
    // one sync ended inside the wait without covering it; the count does not
    // say whether that sync was running at the park. A 1 also holds a commit
    // whose covering sync was noted before its park and published after.
    std::array<RelaxedU64, 5> syncs_waited{};
    // **A commit's wait on a log sync that began beside a data-file sync**
    // (WAL-AF-001-S1, `wal/commit_span_log.hpp`): of the booked commits not
    // durable at their park, `w4_sync` booked a second time where the sync
    // that covered the commit carried the flag, and `w3_sync_wait` a second
    // time where the sync noted just before it carried the flag, was called
    // before the covering one and ended inside or after that span - the one
    // the commit waited out. A sync two or more before the covering one is
    // not looked at: the row's miss. Parts of the two spans, never added to
    // them.
    EventTotals sync_wait_beside_data;
    EventTotals sync_beside_data;
};

// What a core accumulates and any core may read: a static slot per core id
// (`BindWaitContext`). Two threads bound to one slot lose counts and nothing
// else, because everything a thread mutates besides these counters is in its
// own `CoreWaitContext`.
struct CoreWaitTotals {
    std::array<EventTotals, stats::kWaitEventCount> totals{};
    RelaxedU64 on_cpu_ns;       // ON_CPU is a state, not an event: kept beside the table
    RelaxedU64 unscoped_parks;  // I2 violations: parks no WaitScope covered
    CommitSpanTotals commit_spans;
    RunQueueTotals run_queue;
    std::atomic<bool> bound{false};  // a reactor owns this slot
};

// The calling thread's own state, thread-local and constant-initialised.
struct CoreWaitContext {
    const Clock* clock = nullptr;      // null: the process's SystemClock
    TaskWaitState* current = nullptr;  // the task being polled, null between polls
    CoreWaitTotals* shared = nullptr;  // the bound core's slot; null: the thread's private one
    bool strict_scopes = false;  // an unscoped park is an `assert`, not just a count
    // Where the running task's current ON_CPU segment began. A segment ends
    // when a `WaitScope` opens (a blocking section or a suspension) and a new
    // one begins when it closes or the task is next resumed outside one, so
    // an interval is ON_CPU or an event's, never both (I4).
    MonoTimeNs cpu_since = 0;
    // When the scheduler's current round of polls began (`WaitOnRoundBegin`);
    // 0 until this thread's first round (nothing is then `resumed`), and never
    // cleared after one: only `Scheduler::RunReadyTasks` polls a task.
    MonoTimeNs round_start_ns = 0;
};

inline constexpr std::uint32_t kWaitCores = 64;  // `kMaxCores` (superblock.hpp)

// The instance's sessions that have run a statement, for the views. A session
// registers on its first statement and leaves with its last owner, so a
// session's statistics are dropped at its end (§2.6).
//
// **The registry takes no latch** (`docs/rules/rules.md` §3a; DL-S2,
// DL-Q14): a session's first statement and its end run on a reactor, and a
// wait of theirs would stop every statement on that core. A session's
// statistics live in a slot of chunks that are never moved or freed; a slot
// is taken from a free list or the next unused one and given back, each by
// a compare-exchange; its `session_id` is stored last when it is taken and
// zeroed first when it is given back. Past `kMaxRegisteredSessions` live at
// once - or where a chunk cannot be allocated - a session's statistics are
// its own heap object, kept and not listed.
std::shared_ptr<SessionWaitStats> MakeSessionWaitStats();
// Copies of every live session's statistics, each read as its words stand;
// a slot that changed hands under the copy is left out. Takes nothing.
std::vector<SessionWaitStats> SnapshotSessionWaits();
// The most sessions the registry lists at once.
inline constexpr std::uint32_t kMaxRegisteredSessions = 1u << 20;

// Binds the calling thread to core `core`'s context, so other cores can read
// its totals. Threads that never call it (tests, mount) keep a private one.
void BindWaitContext(std::uint32_t core) noexcept;
// A bound core's context, or null for a core never bound.
const CoreWaitTotals* WaitContextOfCore(std::uint32_t core) noexcept;

// The calling thread's context (one reactor thread per core).
CoreWaitContext& WaitContext() noexcept;
// The totals the calling thread books to.
CoreWaitTotals& WaitTotals() noexcept;

// Installs `clock` for the calling thread (null restores `SystemClock`).
void SetWaitClock(const Clock* clock) noexcept;
MonoTimeNs WaitNow() noexcept;

// Makes an unscoped park on the calling thread an `assert` (I2) rather than a
// count. Set by the server's reactor threads.
void SetStrictWaitScopes(bool strict) noexcept;

// Zeroes the calling thread's totals and violation count. Tests.
void ResetWaitContext() noexcept;

// `ANALYZE`'s DB-time line (CJ's WE10, the order's §2.8), from a session's
// statistics before and after a statement:
//   `DB time 4.21 ms = CPU 1.02 + run_queue 0.11 + commit.wal_flush 2.95`
// The total is the sum of the parts, and the parts are the session's deltas
// (`sys.session_waits`), so the two views of the same statement agree. Idle
// events and counters are not DB time (WD6) and are left out; events appear in
// registry order, those with no time omitted.
// Each part is rounded to 10 us and the total is the sum of the rounded parts,
// so the line adds up as printed.
std::string FormatDbTimeLine(const SessionWaitStats& before, const SessionWaitStats& after);
// True when the task being polled on this thread books to `session`: the only
// case in which a statement's own time is in the session's statistics.
bool RunningTaskBooksTo(const SessionWaitStats* session) noexcept;

#ifndef KDS_WAIT_INSTRUMENTATION_OFF

// `WaitScope w(Event, p1, p2, p3); co_await ...;` - the task is WAITING on
// the event from construction to destruction, which books the elapsed time to
// the core's totals. Nesting is forbidden (`assert`). A scope opened with no
// task being polled (a unit test, a synchronous caller) books to the totals
// and changes no task's state.
class WaitScope {
public:
    explicit WaitScope(stats::WaitEvent event, std::uint64_t p1 = 0, std::uint32_t p2 = 0,
                       std::uint32_t p3 = 0) noexcept;
    ~WaitScope();
    // Names the wait for what it turned out to be, once known (a page read
    // learns its page's kind from the bytes it read). The span and its start
    // are unchanged.
    void Reclassify(stats::WaitEvent event, std::uint32_t p2 = 0) noexcept;
    // **The wait did not happen**: the span is the task's ON_CPU time and
    // the event is not counted. For a scope opened before its caller knew
    // whether it would wait - a read asked for without waiting and refused
    // (DE-R9).
    void Abandon() noexcept { abandoned_ = true; }
    WaitScope(const WaitScope&) = delete;
    WaitScope& operator=(const WaitScope&) = delete;

private:
    stats::WaitEvent event_;
    MonoTimeNs start_ns_;
    TaskWaitState* task_;
    bool abandoned_ = false;
};

// A `counter` event (WD10): a conflict that did not wait. Raises the count;
// the time is 0.
void RecordCounterEvent(stats::WaitEvent event) noexcept;

// The `CoroTask::Poll` hooks. `Enter` runs when a poll is about to resume the
// coroutine; `Exit` when that poll ends. `parked`: the coroutine is left on a
// wait; `done`: it finished. Neither: it yielded.
void WaitOnPollEnter(TaskWaitState& task) noexcept;
void WaitOnPollExit(TaskWaitState& task, bool parked, bool done) noexcept;
// Books the running task's open ON_CPU segment to its session now and starts
// the next from here, so a statement can read its own CPU time before it
// ends. Segments are additive: this changes no total, only when it is booked.
// A no-op when no task is being polled.
void FlushOnCpu() noexcept;
// One log record of `bytes` encoded bytes, appended by the calling thread:
// booked to the session of the task being polled, and to nobody where no
// task is polled or the task has no session (a background task, the mount).
void BookLogAppend(std::uint64_t bytes) noexcept;
// The scheduler's hooks (FZ-S1): a round of polls begins, and a poll of a
// task of `group` took `ns`.
void WaitOnRoundBegin() noexcept;
void RecordPoll(SchedulingGroup group, MonoTimeNs ns) noexcept;

#else

class WaitScope {
public:
    explicit WaitScope(stats::WaitEvent, std::uint64_t = 0, std::uint32_t = 0,
                       std::uint32_t = 0) noexcept {}
    void Reclassify(stats::WaitEvent, std::uint32_t = 0) noexcept {}
    void Abandon() noexcept {}
};
inline void RecordCounterEvent(stats::WaitEvent) noexcept {}
inline void WaitOnPollEnter(TaskWaitState&) noexcept {}
inline void WaitOnPollExit(TaskWaitState&, bool, bool) noexcept {}
inline void FlushOnCpu() noexcept {}
inline void BookLogAppend(std::uint64_t) noexcept {}
inline void WaitOnRoundBegin() noexcept {}
inline void RecordPoll(SchedulingGroup, MonoTimeNs) noexcept {}

#endif

}  // namespace kds::sched
