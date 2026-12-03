#include "kds/sched/coro.hpp"

#include <cstdio>
#include <exception>
#include <new>
#include <string>

#include "kds/base/fail_stop.hpp"

namespace kds::sched {

void StopOnEscapedException() noexcept {
    // Named when it can be: the type of what escaped is most of the diagnosis
    // (`std::bad_alloc` is an allocator that refused). Rethrown only to be
    // caught - it is the one way to reach the in-flight exception's message.
    // The message lives in a fixed buffer: this may be the out-of-memory path.
    char what[160] = "unknown exception";
    try {
        throw;
    } catch (const std::exception& e) {
        std::snprintf(what, sizeof what, "%s", e.what());
    } catch (...) {
    }
    char message[256];
    std::snprintf(message, sizeof message, "exception escaped a coroutine (%s)", what);
    base::FailStop(message);
}

namespace {

// Core-local rather than atomic, for the reason step_vm.cpp's page-span
// guard gives about its own counters: a coroutine runs on one core, and an
// atomic here would suggest a cross-core protocol that does not exist.
thread_local SuspendAuditFn g_audit = nullptr;
thread_local bool g_audit_tripped = false;
thread_local std::string_view g_audit_reason;

}  // namespace

// ---- CoroFrameCache (the protocol is at its declaration) -----------------

#if defined(KDS_CORO_FRAME_CACHE)
#if defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
#define KDS_CORO_FRAME_CACHE_SANITIZED 1
#endif
#endif
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__) || \
    defined(KDS_CORO_FRAME_CACHE_SANITIZED)
#error "KDS_CORO_FRAME_CACHE under a sanitizer: a recycled frame hides a use after its destruction"
#endif
#endif

namespace {

// What stands before a cached frame. The owner is the address of the cache
// that made the block, compared and never followed.
struct FrameHeader {
    const void* owner;
};
static_assert(sizeof(FrameHeader) <= CoroFrameCache::kHeaderBytes);
static_assert(CoroFrameCache::kMaxIdleBytes == 1'130'496);

// An idle block's link, kept where its frame was.
struct IdleBlock {
    IdleBlock* next;
};
static_assert(sizeof(IdleBlock) <= CoroFrameCache::kClassStepBytes);

// Trivially destructible on purpose: the thread's storage for it outlives
// every thread-local destructor, so a frame freed late in a thread's end
// still finds `ended` rather than a destroyed object.
struct ThreadFrameCache {
    IdleBlock* idle[CoroFrameCache::kClassCount];
    std::uint32_t idle_count[CoroFrameCache::kClassCount];
    std::uint64_t recycled;
    std::uint64_t global_allocs;
    std::uint64_t foreign_frees;
    bool ended;
};
thread_local constinit ThreadFrameCache t_frames{};

// A frame is never 0 bytes: it holds its promise.
constexpr std::size_t ClassOf(std::size_t bytes) noexcept {
    return (bytes - 1) / CoroFrameCache::kClassStepBytes;
}
constexpr std::size_t BlockBytes(std::size_t cls) noexcept {
    return CoroFrameCache::kHeaderBytes + (cls + 1) * CoroFrameCache::kClassStepBytes;
}

FrameHeader* HeaderOf(void* frame) noexcept {
    return static_cast<FrameHeader*>(
        static_cast<void*>(static_cast<std::byte*>(frame) - CoroFrameCache::kHeaderBytes));
}

// Releases the thread's lists at its end and turns the cache off for
// whatever the thread still frees after that.
struct ReleaseAtThreadEnd {
    ~ReleaseAtThreadEnd() {
        CoroFrameCache::ReleaseIdleOnThisThread();
        t_frames.ended = true;
    }
};

// Constructed by the thread's first kept block, which is what registers
// its destructor.
void ArmReleaseAtThreadEnd() noexcept {
    thread_local ReleaseAtThreadEnd release;
    (void)release;
}

}  // namespace

void* CoroFrameCache::Allocate(std::size_t bytes) {
    ThreadFrameCache& c = t_frames;
    if (bytes > kMaxFrameBytes) {
        ++c.global_allocs;
        return ::operator new(bytes);
    }
    const std::size_t cls = ClassOf(bytes);
    if (IdleBlock* block = c.idle[cls]; block != nullptr) {
        c.idle[cls] = block->next;
        --c.idle_count[cls];
        ++c.recycled;
        return block;  // its header still names this cache
    }
    ++c.global_allocs;
    void* raw = ::operator new(BlockBytes(cls));
    // A thread past its end makes blocks no cache owns.
    ::new (raw) FrameHeader{c.ended ? nullptr : &c};
    return static_cast<std::byte*>(raw) + kHeaderBytes;
}

void CoroFrameCache::Free(void* frame, std::size_t bytes) noexcept {
    if (bytes > kMaxFrameBytes) {
        ::operator delete(frame);
        return;
    }
    ThreadFrameCache& c = t_frames;
    const std::size_t cls = ClassOf(bytes);
    FrameHeader* header = HeaderOf(frame);
    const void* owner = header->owner;
    if (owner == &c && !c.ended && c.idle_count[cls] < kMaxBlocksPerClass) {
        ArmReleaseAtThreadEnd();
        auto* block = ::new (frame) IdleBlock{c.idle[cls]};
        c.idle[cls] = block;
        ++c.idle_count[cls];
        return;
    }
    if (owner != &c && owner != nullptr) ++c.foreign_frees;
    ::operator delete(header);
}

CoroFrameCacheStats CoroFrameCache::StatsOfThisThread() noexcept {
    const ThreadFrameCache& c = t_frames;
    CoroFrameCacheStats stats;
    stats.recycled = c.recycled;
    stats.global_allocs = c.global_allocs;
    stats.foreign_frees = c.foreign_frees;
    for (std::size_t cls = 0; cls < kClassCount; ++cls) {
        stats.cached_blocks += c.idle_count[cls];
        stats.cached_bytes += c.idle_count[cls] * BlockBytes(cls);
    }
    return stats;
}

void CoroFrameCache::ReleaseIdleOnThisThread() noexcept {
    ThreadFrameCache& c = t_frames;
    for (std::size_t cls = 0; cls < kClassCount; ++cls) {
        while (IdleBlock* block = c.idle[cls]) {
            c.idle[cls] = block->next;
            ::operator delete(HeaderOf(block));
        }
        c.idle_count[cls] = 0;
    }
}

#if defined(KDS_CORO_FRAME_CACHE)
void* AllocateCoroFrame(std::size_t bytes) { return CoroFrameCache::Allocate(bytes); }
void FreeCoroFrame(void* frame, std::size_t bytes) noexcept { CoroFrameCache::Free(frame, bytes); }
bool CoroFramesAreCached() noexcept { return true; }
#else
void* AllocateCoroFrame(std::size_t bytes) { return ::operator new(bytes); }
void FreeCoroFrame(void* frame, std::size_t) noexcept { ::operator delete(frame); }
bool CoroFramesAreCached() noexcept { return false; }
#endif

void SetSuspendAudit(SuspendAuditFn fn) noexcept { g_audit = fn; }
SuspendAuditFn suspend_audit() noexcept { return g_audit; }

bool SuspendAuditTripped() noexcept { return g_audit_tripped; }
std::string_view SuspendAuditReason() noexcept { return g_audit_reason; }

void ResetSuspendAudit() noexcept {
    g_audit_tripped = false;
    g_audit_reason = {};
}

void NoteSuspension() noexcept {
    if (g_audit == nullptr) return;
    const std::string_view reason = g_audit();
    if (reason.empty()) return;
    // Recorded, not fatal. A suspension under a page span is a defect, and
    // the honest way to surface it is a test that reads this - aborting
    // would take out a server for a rule whose whole point is that it is
    // checkable before anything depends on it.
    g_audit_tripped = true;
    g_audit_reason = reason;
}

}  // namespace kds::sched
