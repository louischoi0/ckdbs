// bench/gd_alloc_census.cpp - GD-S0's counting allocator
// (`instructions/v3.2.0/workorder-gd-coroutine-frame-cost.md`, GD-Q1).
//
// Linked with `src/server/main.cpp` into `kds_alloc_census`: the server
// itself, unchanged, with the global `operator new`/`operator delete`
// replaced by a pair that records **every allocation by its call stack, its
// size and the thread that made it, and every free by whether the freeing
// thread is the one that allocated**. No engine source knows about it: a
// coroutine frame is recognised afterwards, from the stack's innermost
// caller (`tools/gd_census.py`), so the binary measured is the engine as it
// ships plus this file.
//
// ---- What is counted, and what is not ------------------------------------
//
// Every `operator new` form (plain, array, nothrow, aligned). **Not** a
// direct `malloc`/`posix_memalign`/`mmap` (the buffer pool's frames, libc's
// own, OpenSSL's): those never were coroutine frames or C++ objects.
//
// ---- Protocol -------------------------------------------------------------
//
// A block is laid out `[pad][Header][user bytes]`; the header names the
// site's slot, the allocating thread's index, the window (epoch) it was
// counted in and its own pad. A free counts against its site only when the
// header's epoch is the current one, so a block that outlives a `reset` is
// not attributed to the next window.
//
// The site table is a fixed open-addressing array, inserted by CAS on the
// key hash and never resized; a site is its hash (two stacks that collide in
// 64 bits would be one site). Counters are relaxed atomics. Nothing here
// takes a lock. A thread-local guard stops the unwinder's own allocations,
// if it ever makes one, from recursing.
//
// **A window's edge waits for the recorders.** A thread raises `g_inflight`
// before it reads `g_armed` and lowers it when its record is written; `reset`
// and `dump` clear `g_armed` and then wait for `g_inflight` to reach zero
// before they touch the table. Both sides are sequentially consistent, so
// either the recorder sees the window closed or the edge sees the recorder.
//
// Control is a FIFO named by `KDS_ALLOC_CENSUS_FIFO`, read by a thread this
// file starts before `main` with every signal blocked (so the server's stop
// signal still reaches the thread that waits for it). One command a line:
//
//     reset <ack-path>    clear the table, open a new window, arm; touch ack
//     dump <path>         disarm, write the window's sites to <path>
//
// Without the variable nothing is ever armed and the binary is the server
// with a 16-byte header a block.

#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <unwind.h>

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

constexpr std::size_t kStackDepth = 12;
constexpr std::size_t kSlots = std::size_t{1} << 17;  // 131,072 sites a window
constexpr std::uint32_t kNoSlot = 0xFFFFFFFFu;
constexpr std::size_t kMaxThreads = 256;

// 16 bytes, so the user pointer keeps `malloc`'s 16-byte alignment.
struct Header {
    std::uint32_t slot;
    std::uint16_t thread;
    std::uint16_t epoch;
    std::uint64_t pad;  // user pointer minus the block `free` takes
};
static_assert(sizeof(Header) == 16);

struct Site {
    std::atomic<std::uint64_t> key{0};  // 0 = empty
    std::atomic<std::uint64_t> allocs{0};
    std::atomic<std::uint64_t> frees_same_thread{0};
    std::atomic<std::uint64_t> frees_other_thread{0};
    std::uint64_t size = 0;
    std::uint32_t thread = 0;
    std::uint32_t depth = 0;
    std::uintptr_t stack[kStackDepth] = {};
};

Site g_sites[kSlots];
std::atomic<bool> g_armed{false};
std::atomic<std::uint32_t> g_inflight{0};
std::atomic<std::uint16_t> g_epoch{1};
std::atomic<std::uint64_t> g_dropped{0};  // table full
std::atomic<std::uint32_t> g_thread_count{0};
std::atomic<pid_t> g_thread_tid[kMaxThreads];

thread_local std::uint32_t t_thread = kNoSlot;
thread_local bool t_inside = false;

// Threads past `kMaxThreads` share the last index (and its name).
std::uint32_t ThreadIndex() noexcept {
    if (t_thread == kNoSlot) {
        const std::uint32_t next = g_thread_count.fetch_add(1, std::memory_order_relaxed);
        t_thread = next < kMaxThreads ? next : kMaxThreads - 1;
        g_thread_tid[t_thread].store(static_cast<pid_t>(::syscall(SYS_gettid)),
                                     std::memory_order_relaxed);
    }
    return t_thread;
}

// True while this thread may record into the current window; the caller
// lowers `g_inflight` when it is done either way.
bool EnterWindow() noexcept {
    g_inflight.fetch_add(1);
    return g_armed.load();
}
void LeaveWindow() noexcept { g_inflight.fetch_sub(1); }

void CloseWindow() noexcept {
    g_armed.store(false);
    while (g_inflight.load() != 0) ::sched_yield();
}

struct Walk {
    std::uintptr_t* pcs;
    std::uint32_t depth;
};

_Unwind_Reason_Code OnFrame(_Unwind_Context* context, void* arg) {
    auto* walk = static_cast<Walk*>(arg);
    if (walk->depth == kStackDepth) return _URC_END_OF_STACK;
    walk->pcs[walk->depth++] = static_cast<std::uintptr_t>(_Unwind_GetIP(context));
    return _URC_NO_REASON;
}

std::uint32_t RecordSite(std::size_t size, std::uint32_t thread) noexcept {
    std::uintptr_t pcs[kStackDepth] = {};
    Walk walk{pcs, 0};
    _Unwind_Backtrace(&OnFrame, &walk);

    std::uint64_t h = 1469598103934665603ull;  // an FNV-style mix of the stack, the size, the thread
    const auto mix = [&h](std::uint64_t v) {
        h ^= v;
        h *= 1099511628211ull;
        h ^= h >> 29;
    };
    for (std::uint32_t i = 0; i < walk.depth; ++i) mix(pcs[i]);
    mix(size);
    mix(thread);
    if (h == 0) h = 1;

    for (std::size_t probe = 0; probe < kSlots; ++probe) {
        const std::size_t slot = (h + probe) & (kSlots - 1);
        Site& site = g_sites[slot];
        std::uint64_t seen = site.key.load(std::memory_order_acquire);
        if (seen == 0) {
            if (site.key.compare_exchange_strong(seen, h, std::memory_order_acq_rel)) {
                site.size = size;
                site.thread = thread;
                site.depth = walk.depth;
                std::memcpy(site.stack, pcs, sizeof(pcs));
                seen = h;
            }
        }
        if (seen == h) {
            site.allocs.fetch_add(1, std::memory_order_relaxed);
            return static_cast<std::uint32_t>(slot);
        }
    }
    g_dropped.fetch_add(1, std::memory_order_relaxed);
    return kNoSlot;
}

inline std::size_t PadFor(std::size_t align) noexcept {
    return align <= sizeof(Header) ? sizeof(Header) : align;
}

void* Allocate(std::size_t size, std::size_t align) {
    const std::size_t pad = PadFor(align);
    if (size > SIZE_MAX - pad) throw std::bad_alloc();
    void* base = nullptr;
    for (;;) {
        if (align <= 16) {
            base = std::malloc(pad + size);
        } else if (::posix_memalign(&base, align, pad + size) != 0) {
            base = nullptr;
        }
        if (base != nullptr) break;
        // As the standard's allocation loop does: the new-handler, and only
        // without one `std::bad_alloc` (the engine installs one that stops).
        if (const std::new_handler handler = std::get_new_handler()) {
            handler();
        } else {
            throw std::bad_alloc();
        }
    }
    auto* header = reinterpret_cast<Header*>(static_cast<char*>(base) + pad - sizeof(Header));
    header->slot = kNoSlot;
    header->thread = 0;
    header->epoch = 0;
    header->pad = pad;
    if (!t_inside) {
        t_inside = true;
        if (EnterWindow()) {
            const std::uint32_t thread = ThreadIndex();
            header->thread = static_cast<std::uint16_t>(thread);
            header->epoch = g_epoch.load();
            header->slot = RecordSite(size, thread);
        }
        LeaveWindow();
        t_inside = false;
    }
    return static_cast<char*>(base) + pad;
}

void Release(void* p) noexcept {
    if (p == nullptr) return;
    auto* header = reinterpret_cast<Header*>(static_cast<char*>(p) - sizeof(Header));
    if (header->slot != kNoSlot) {
        if (EnterWindow() && header->epoch == g_epoch.load()) {
            Site& site = g_sites[header->slot];
            if (static_cast<std::uint16_t>(ThreadIndex()) == header->thread) {
                site.frees_same_thread.fetch_add(1, std::memory_order_relaxed);
            } else {
                site.frees_other_thread.fetch_add(1, std::memory_order_relaxed);
            }
        }
        LeaveWindow();
    }
    std::free(static_cast<char*>(p) - header->pad);
}

void Touch(const char* path) {
    const int fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) ::close(fd);
}

void Reset(const char* ack) {
    CloseWindow();
    g_epoch.fetch_add(1);
    for (Site& site : g_sites) {
        site.allocs.store(0, std::memory_order_relaxed);
        site.frees_same_thread.store(0, std::memory_order_relaxed);
        site.frees_other_thread.store(0, std::memory_order_relaxed);
        site.key.store(0, std::memory_order_release);
    }
    g_dropped.store(0, std::memory_order_relaxed);
    g_armed.store(true);
    Touch(ack);
}

void Dump(const char* path) {
    CloseWindow();
    char tmp[512];
    std::snprintf(tmp, sizeof tmp, "%s.tmp", path);
    std::FILE* out = std::fopen(tmp, "w");
    if (out == nullptr) return;
    std::fprintf(out, "dropped %llu\n",
                 static_cast<unsigned long long>(g_dropped.load(std::memory_order_relaxed)));
    const std::uint32_t threads = g_thread_count.load(std::memory_order_relaxed);
    for (std::uint32_t i = 0; i < threads && i < kMaxThreads; ++i) {
        const pid_t tid = g_thread_tid[i].load(std::memory_order_relaxed);
        char comm_path[64];
        char comm[64] = "?";
        std::snprintf(comm_path, sizeof comm_path, "/proc/self/task/%d/comm", static_cast<int>(tid));
        if (std::FILE* f = std::fopen(comm_path, "r")) {
            if (std::fgets(comm, sizeof comm, f) != nullptr) comm[std::strcspn(comm, "\n")] = '\0';
            std::fclose(f);
        }
        std::fprintf(out, "thread %u %d %s\n", i, static_cast<int>(tid), comm);
    }
    for (const Site& site : g_sites) {
        if (site.key.load(std::memory_order_acquire) == 0) continue;
        std::fprintf(out, "site %u %llu %llu %llu %llu", site.thread,
                     static_cast<unsigned long long>(site.size),
                     static_cast<unsigned long long>(site.allocs.load(std::memory_order_relaxed)),
                     static_cast<unsigned long long>(
                         site.frees_same_thread.load(std::memory_order_relaxed)),
                     static_cast<unsigned long long>(
                         site.frees_other_thread.load(std::memory_order_relaxed)));
        for (std::uint32_t i = 0; i < site.depth; ++i) {
            std::fprintf(out, " %llx", static_cast<unsigned long long>(site.stack[i]));
        }
        std::fputc('\n', out);
    }
    if (std::FILE* maps = std::fopen("/proc/self/maps", "r")) {
        char line[1024];
        while (std::fgets(line, sizeof line, maps) != nullptr) std::fprintf(out, "map %s", line);
        std::fclose(maps);
    }
    std::fclose(out);
    std::rename(tmp, path);
}

void* Control(void* arg) {
    const char* fifo = static_cast<const char*>(arg);
    for (;;) {
        std::FILE* in = std::fopen(fifo, "r");  // blocks until a writer opens it
        if (in == nullptr) return nullptr;
        char line[600];
        while (std::fgets(line, sizeof line, in) != nullptr) {
            line[std::strcspn(line, "\n")] = '\0';
            if (std::strncmp(line, "reset ", 6) == 0) Reset(line + 6);
            if (std::strncmp(line, "dump ", 5) == 0) Dump(line + 5);
        }
        std::fclose(in);
    }
}

struct Starter {
    Starter() {
        const char* fifo = std::getenv("KDS_ALLOC_CENSUS_FIFO");
        if (fifo == nullptr) return;
        // Every signal blocked in the control thread: the server waits for
        // its stop signal on a thread of its own.
        sigset_t all;
        sigset_t old;
        ::sigfillset(&all);
        ::pthread_sigmask(SIG_BLOCK, &all, &old);
        pthread_t thread;
        if (::pthread_create(&thread, nullptr, &Control, const_cast<char*>(fifo)) == 0) {
            ::pthread_detach(thread);
        }
        ::pthread_sigmask(SIG_SETMASK, &old, nullptr);
    }
} g_starter;

}  // namespace

void* operator new(std::size_t size) { return Allocate(size, 16); }
void* operator new[](std::size_t size) { return Allocate(size, 16); }
void* operator new(std::size_t size, std::align_val_t align) {
    return Allocate(size, static_cast<std::size_t>(align));
}
void* operator new[](std::size_t size, std::align_val_t align) {
    return Allocate(size, static_cast<std::size_t>(align));
}
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    try {
        return Allocate(size, 16);
    } catch (const std::bad_alloc&) {
        return nullptr;
    }
}
void* operator new[](std::size_t size, const std::nothrow_t&) noexcept {
    return ::operator new(size, std::nothrow);
}
void* operator new(std::size_t size, std::align_val_t align, const std::nothrow_t&) noexcept {
    try {
        return Allocate(size, static_cast<std::size_t>(align));
    } catch (const std::bad_alloc&) {
        return nullptr;
    }
}
void* operator new[](std::size_t size, std::align_val_t align, const std::nothrow_t& tag) noexcept {
    return ::operator new(size, align, tag);
}

void operator delete(void* p) noexcept { Release(p); }
void operator delete[](void* p) noexcept { Release(p); }
void operator delete(void* p, std::size_t) noexcept { Release(p); }
void operator delete[](void* p, std::size_t) noexcept { Release(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { Release(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { Release(p); }
void operator delete(void* p, std::align_val_t) noexcept { Release(p); }
void operator delete[](void* p, std::align_val_t) noexcept { Release(p); }
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { Release(p); }
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { Release(p); }
void operator delete(void* p, std::align_val_t, const std::nothrow_t&) noexcept { Release(p); }
void operator delete[](void* p, std::align_val_t, const std::nothrow_t&) noexcept { Release(p); }
