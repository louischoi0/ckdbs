// IO-AA-001-S0: can a kernel completion queue (io_uring) be created here,
// what does it report, and does one 8 KiB read complete through it with the
// ring's descriptor waited on by poll() - the readiness-set premise of
// B-ring (workorder-io-aa-001-completion-queue.md §2).
//
// Standalone, not in CMakeLists.txt and linked into nothing: raw system
// calls through <linux/io_uring.h>, no liburing, so the same binary runs on
// the host and inside a container image that has no library (R6: no
// dependency is taken by this probe). Built by hand:
//
//   g++ -std=c++20 -O2 -fno-exceptions -Wl,--as-needed -o <dir>/uring_probe
//       bench/io_aa_001_uring_probe.cpp
//
// It calls nothing from libstdc++; without `-fno-exceptions` the unwinder
// still pulls in libstdc++.so.6 and libgcc_s.so.1 (`objdump -p`: NEEDED),
// with it libc alone. It needs GLIBC_2.34 at most (`objdump -T`).
//
// Output: one `key=value` line each. It never exits non-zero for a refusal;
// a refusal is a result (`setup=refused errno=EPERM`).

#include <linux/io_uring.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/utsname.h>
#include <unistd.h>

namespace {

constexpr unsigned kEntries = 8;
constexpr unsigned kReadBytes = 8192;   // one engine page
constexpr unsigned kProbeOps = 256;     // IORING_REGISTER_PROBE's op table size
constexpr int kPollTimeoutMs = 2000;

// glibc 2.32's errno name; nullptr for a number it does not know.
const char* ErrName(int e) {
    const char* n = strerrorname_np(e);
    return n ? n : "unknown";
}

struct Ring {
    int fd = -1;
    io_uring_params p{};
    void* sq_ptr = nullptr;
    void* cq_ptr = nullptr;
    size_t sq_sz = 0, cq_sz = 0, sqes_sz = 0;
    io_uring_sqe* sqes = nullptr;

    ~Ring() {
        if (sqes) munmap(sqes, sqes_sz);
        if (cq_ptr && cq_ptr != sq_ptr) munmap(cq_ptr, cq_sz);
        if (sq_ptr) munmap(sq_ptr, sq_sz);
        if (fd >= 0) close(fd);
    }
    template <class T> T* At(void* base, uint32_t off) {
        return reinterpret_cast<T*>(static_cast<char*>(base) + off);
    }
};

// Maps the rings; returns 0 or an errno.
int MapRing(Ring& r) {
    r.sq_sz = r.p.sq_off.array + r.p.sq_entries * sizeof(uint32_t);
    r.cq_sz = r.p.cq_off.cqes + r.p.cq_entries * sizeof(io_uring_cqe);
    const bool single = (r.p.features & IORING_FEAT_SINGLE_MMAP) != 0;
    if (single && r.cq_sz > r.sq_sz) r.sq_sz = r.cq_sz;
    void* sq = mmap(nullptr, r.sq_sz, PROT_READ | PROT_WRITE,
                    MAP_SHARED | MAP_POPULATE, r.fd, IORING_OFF_SQ_RING);
    if (sq == MAP_FAILED) return errno;
    r.sq_ptr = sq;
    if (single) {
        r.cq_ptr = sq;
    } else {
        void* cq = mmap(nullptr, r.cq_sz, PROT_READ | PROT_WRITE,
                        MAP_SHARED | MAP_POPULATE, r.fd, IORING_OFF_CQ_RING);
        if (cq == MAP_FAILED) return errno;
        r.cq_ptr = cq;
    }
    r.sqes_sz = r.p.sq_entries * sizeof(io_uring_sqe);
    void* s = mmap(nullptr, r.sqes_sz, PROT_READ | PROT_WRITE,
                   MAP_SHARED | MAP_POPULATE, r.fd, IORING_OFF_SQES);
    if (s == MAP_FAILED) return errno;
    r.sqes = static_cast<io_uring_sqe*>(s);
    return 0;
}

// One IORING_OP_READ of kReadBytes at offset 0 of `path`, submitted with
// io_uring_enter(to_submit=1, min_complete=0) and waited on by poll() on the
// ring's descriptor. Prints `<key>=...`. `pre_poll_ready` says whether the
// completion was already posted before poll() was called: only a 0 there
// shows poll() blocking and being woken by the queue. Returns false when the
// ring may still hold this request (a refused submit, no completion), so the
// caller submits nothing more.
bool ReadThroughRing(Ring& r, const char* key, const char* path, bool direct) {
    const int fd = open(path, O_RDONLY | O_CLOEXEC | (direct ? O_DIRECT : 0));
    if (fd < 0) {
        std::printf("%s=open_refused errno=%s\n", key, ErrName(errno));
        return true;
    }
    void* buf = nullptr;
    if (posix_memalign(&buf, 4096, kReadBytes) != 0) {
        std::printf("%s=no_buffer\n", key);
        close(fd);
        return true;
    }
    auto* sq_tail = r.At<uint32_t>(r.sq_ptr, r.p.sq_off.tail);
    auto* sq_mask = r.At<uint32_t>(r.sq_ptr, r.p.sq_off.ring_mask);
    auto* sq_array = r.At<uint32_t>(r.sq_ptr, r.p.sq_off.array);
    const uint32_t tail = __atomic_load_n(sq_tail, __ATOMIC_ACQUIRE);
    const uint32_t idx = tail & *sq_mask;
    io_uring_sqe* sqe = &r.sqes[idx];
    std::memset(sqe, 0, sizeof(*sqe));
    sqe->opcode = IORING_OP_READ;
    sqe->fd = fd;
    sqe->addr = reinterpret_cast<uint64_t>(buf);
    sqe->len = kReadBytes;
    sqe->off = 0;
    const uint64_t tag = direct ? 2 : 1;   // a late cqe of the other read is not this one's
    sqe->user_data = tag;
    sq_array[idx] = idx;
    __atomic_store_n(sq_tail, tail + 1, __ATOMIC_RELEASE);

    const long sub = syscall(__NR_io_uring_enter, r.fd, 1u, 0u, 0u, nullptr, 0);
    if (sub != 1) {
        if (sub < 0) {
            std::printf("%s=enter_refused errno=%s\n", key, ErrName(errno));
        } else {
            std::printf("%s=enter_short ret=%ld\n", key, sub);
        }
        close(fd);
        return false;  // buf leaked on purpose: the SQE may still name it
    }
    auto* cq_head = r.At<uint32_t>(r.cq_ptr, r.p.cq_off.head);
    auto* cq_tail = r.At<uint32_t>(r.cq_ptr, r.p.cq_off.tail);
    auto* cq_mask = r.At<uint32_t>(r.cq_ptr, r.p.cq_off.ring_mask);
    auto* cqes = r.At<io_uring_cqe>(r.cq_ptr, r.p.cq_off.cqes);
    const uint32_t head = *cq_head;
    const bool pre_ready = head != __atomic_load_n(cq_tail, __ATOMIC_ACQUIRE);
    pollfd pfd{r.fd, POLLIN, 0};
    const int pr = poll(&pfd, 1, kPollTimeoutMs);
    if (head == __atomic_load_n(cq_tail, __ATOMIC_ACQUIRE)) {
        std::printf("%s=no_completion pre_poll_ready=0 poll=%d revents=0x%x\n", key, pr,
                    static_cast<unsigned>(pfd.revents));
        close(fd);
        return false;  // buf leaked on purpose: the kernel may still write into it
    }
    const io_uring_cqe& c = cqes[head & *cq_mask];
    const bool ok = c.user_data == tag && c.res == static_cast<int>(kReadBytes);
    std::printf("%s=%s res=%d pre_poll_ready=%d poll=%d revents=0x%x\n", key,
                ok ? "ok" : "failed", c.res, pre_ready ? 1 : 0, pr,
                static_cast<unsigned>(pfd.revents));
    __atomic_store_n(cq_head, head + 1, __ATOMIC_RELEASE);
    std::free(buf);
    close(fd);
    return true;
}

void PrintSysctl(const char* key, const char* path) {
    FILE* f = std::fopen(path, "r");
    if (!f) {
        std::printf("%s=unreadable\n", key);
        return;
    }
    char line[64] = {0};
    if (!std::fgets(line, sizeof line, f)) line[0] = '\0';
    std::fclose(f);
    line[std::strcspn(line, "\n")] = '\0';
    std::printf("%s=%s\n", key, line);
}

}  // namespace

int main(int argc, char** argv) {
    utsname u{};
    uname(&u);
    std::printf("kernel=%s\n", u.release);
    PrintSysctl("io_uring_disabled", "/proc/sys/kernel/io_uring_disabled");
    PrintSysctl("io_uring_group", "/proc/sys/kernel/io_uring_group");

    Ring r;
    const long fd = syscall(__NR_io_uring_setup, kEntries, &r.p);
    if (fd < 0) {
        std::printf("setup=refused errno=%s\n", ErrName(errno));
        return 0;
    }
    r.fd = static_cast<int>(fd);
    std::printf("setup=ok sq_entries=%u cq_entries=%u features=0x%x\n",
                r.p.sq_entries, r.p.cq_entries, r.p.features);

    const size_t probe_sz = sizeof(io_uring_probe) + kProbeOps * sizeof(io_uring_probe_op);
    auto* probe = static_cast<io_uring_probe*>(std::calloc(1, probe_sz));
    if (syscall(__NR_io_uring_register, r.fd, IORING_REGISTER_PROBE, probe, kProbeOps) < 0) {
        std::printf("probe=refused errno=%s\n", ErrName(errno));
    } else {
        auto sup = [&](unsigned op) {
            return op < probe->ops_len && (probe->ops[op].flags & IO_URING_OP_SUPPORTED) ? 1 : 0;
        };
        unsigned n = 0;
        for (unsigned i = 0; i < probe->ops_len; ++i) n += sup(i);
        std::printf("probe=ok last_op=%u supported=%u READ=%d WRITE=%d READV=%d WRITEV=%d "
                    "FSYNC=%d READ_FIXED=%d WRITE_FIXED=%d POLL_ADD=%d\n",
                    probe->last_op, n, sup(IORING_OP_READ), sup(IORING_OP_WRITE),
                    sup(IORING_OP_READV), sup(IORING_OP_WRITEV), sup(IORING_OP_FSYNC),
                    sup(IORING_OP_READ_FIXED), sup(IORING_OP_WRITE_FIXED),
                    sup(IORING_OP_POLL_ADD));
    }
    std::free(probe);

    if (const int e = MapRing(r); e != 0) {
        std::printf("mmap=refused errno=%s\n", ErrName(e));
        return 0;
    }
    // The file read: argv[1] if given, else this binary.
    const char* path = argc > 1 ? argv[1] : "/proc/self/exe";
    if (ReadThroughRing(r, "read8k_buffered", path, false)) {
        ReadThroughRing(r, "read8k_direct", path, true);
    }
    return 0;
}
