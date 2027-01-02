#include "kds/storage/ring_disk_queue.hpp"

// R1: the one file of the engine that names the kernel's completion queue.
#include <linux/io_uring.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>

#include "kds/base/file_descriptor.hpp"

namespace kds::storage {

namespace {

// A shared mapping of the ring's, unmapped with it.
class Mapping {
public:
    Mapping() = default;
    Mapping(void* base, std::size_t bytes) noexcept : base_(base), bytes_(bytes) {}
    ~Mapping() {
        if (base_ != nullptr) ::munmap(base_, bytes_);
    }
    Mapping(Mapping&& other) noexcept
        : base_(std::exchange(other.base_, nullptr)), bytes_(other.bytes_) {}
    Mapping& operator=(Mapping&& other) noexcept {
        if (this != &other) {
            if (base_ != nullptr) ::munmap(base_, bytes_);
            base_ = std::exchange(other.base_, nullptr);
            bytes_ = other.bytes_;
        }
        return *this;
    }
    Mapping(const Mapping&) = delete;
    Mapping& operator=(const Mapping&) = delete;

    template <class T>
    T* At(std::uint32_t offset) const noexcept {
        return reinterpret_cast<T*>(static_cast<char*>(base_) + offset);
    }
    void* base() const noexcept { return base_; }

private:
    void* base_ = nullptr;
    std::size_t bytes_ = 0;
};

StatusOr<Mapping> Map(int fd, std::size_t bytes, off_t what, const char* name) {
    void* base =
        ::mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd, what);
    if (base == MAP_FAILED) {
        const int err = errno;
        return Status::Unsupported(std::string("io_uring: mapping the ") + name + " refused: " +
                                   std::strerror(err));
    }
    return Mapping(base, bytes);
}

struct FreeBytes {
    void operator()(std::byte* p) const noexcept { std::free(p); }
};

// Each slot's buffer is a page of the core's one block, aligned to a page of
// memory, so the same slot serves a direct read once a file is opened direct
// (IO-AB-001).
constexpr std::size_t kSlotAlignment = 4096;
static_assert(kPageSize % kSlotAlignment == 0);

// `errno`'s name, or its number where the C library names none.
std::string ErrName(int err) {
    const char* name = ::strerrorname_np(err);
    return name != nullptr ? std::string(name) : "errno " + std::to_string(err);
}

// `io_uring_enter` with its widths stated: no signal mask.
long Enter(int fd, unsigned submit, unsigned min_complete, unsigned flags) noexcept {
    return ::syscall(__NR_io_uring_enter, fd, submit, min_complete, flags, nullptr,
                     std::size_t{0});
}

}  // namespace

struct RingDiskQueue::CoreRing {
    FileDescriptor fd;
    Mapping sq_ring;
    Mapping cq_ring;  // empty where the kernel maps both rings as one
    Mapping sqe_map;
    const std::uint32_t* sq_head = nullptr;  // the kernel's: entries it has taken
    std::uint32_t* sq_tail = nullptr;
    std::uint32_t sq_mask = 0;
    std::uint32_t* sq_array = nullptr;
    io_uring_sqe* sqes = nullptr;
    std::uint32_t* cq_head = nullptr;
    std::uint32_t* cq_tail = nullptr;
    std::uint32_t cq_mask = 0;
    io_uring_cqe* cqes = nullptr;

    // Slot `s`'s buffer is `buffers + s * kPageSize`; its request is set while
    // the slot is in flight. A slot queued and not yet taken by the kernel is
    // an entry between the submission queue's head and tail, whose
    // `user_data` is the slot - the queue itself is the pending list.
    std::unique_ptr<std::byte, FreeBytes> buffers;
    std::vector<std::shared_ptr<Request>> requests;
    std::vector<std::uint32_t> free;  // slots not in flight

    std::byte* buffer(std::uint32_t slot) const noexcept {
        return buffers.get() + static_cast<std::size_t>(slot) * kPageSize;
    }
    // Entries queued and not yet taken by the kernel.
    std::uint32_t untaken() const noexcept {
        return *sq_tail - __atomic_load_n(sq_head, __ATOMIC_ACQUIRE);
    }
    // The slot of the `i`-th untaken entry.
    std::uint32_t untaken_slot(std::uint32_t i) const noexcept {
        const std::uint32_t index = (__atomic_load_n(sq_head, __ATOMIC_ACQUIRE) + i) & sq_mask;
        return static_cast<std::uint32_t>(sqes[sq_array[index]].user_data);
    }
};

StatusOr<std::unique_ptr<RingDiskQueue>> RingDiskQueue::Create(PageDevice& device, unsigned cores,
                                                               unsigned depth) {
    if (cores == 0 || depth == 0) {
        return Status::InvalidArgument("RingDiskQueue: cores and depth must be positive");
    }
    std::unique_ptr<RingDiskQueue> queue(new RingDiskQueue(device));
    for (unsigned c = 0; c < cores; ++c) {
        auto ring = std::make_unique<CoreRing>();
        io_uring_params params{};
        // No kernel submission thread, no registered buffers or files (Q7 (a)).
        const long fd = ::syscall(__NR_io_uring_setup, depth, &params);
        if (fd < 0) {
            const int err = errno;
            return Status::Unsupported("io_uring: setup refused: " + ErrName(err) + " (" +
                                       std::strerror(err) + ")");
        }
        ring->fd = FileDescriptor(static_cast<int>(fd));

        // Q3 (a): what the kernel says it supports, not its version.
        constexpr unsigned kProbeOps = 256;
        std::vector<std::byte> probe_bytes(sizeof(io_uring_probe) +
                                           kProbeOps * sizeof(io_uring_probe_op));
        auto* probe = reinterpret_cast<io_uring_probe*>(probe_bytes.data());
        if (::syscall(__NR_io_uring_register, ring->fd.get(), IORING_REGISTER_PROBE, probe,
                      kProbeOps) < 0) {
            const int err = errno;
            return Status::Unsupported("io_uring: probe refused: " + ErrName(err));
        }
        if (probe->last_op < IORING_OP_READ ||
            (probe->ops[IORING_OP_READ].flags & IO_URING_OP_SUPPORTED) == 0) {
            return Status::Unsupported("io_uring: the kernel does not support IORING_OP_READ");
        }

        std::size_t sq_bytes = params.sq_off.array + params.sq_entries * sizeof(std::uint32_t);
        const std::size_t cq_bytes = params.cq_off.cqes + params.cq_entries * sizeof(io_uring_cqe);
        const bool single = (params.features & IORING_FEAT_SINGLE_MMAP) != 0;
        if (single && cq_bytes > sq_bytes) sq_bytes = cq_bytes;
        auto sq = Map(ring->fd.get(), sq_bytes, IORING_OFF_SQ_RING, "submission ring");
        if (!sq.ok()) return sq.status();
        ring->sq_ring = std::move(sq.value());
        if (!single) {
            auto cq = Map(ring->fd.get(), cq_bytes, IORING_OFF_CQ_RING, "completion ring");
            if (!cq.ok()) return cq.status();
            ring->cq_ring = std::move(cq.value());
        }
        auto sqes = Map(ring->fd.get(), params.sq_entries * sizeof(io_uring_sqe), IORING_OFF_SQES,
                        "submission entries");
        if (!sqes.ok()) return sqes.status();
        ring->sqe_map = std::move(sqes.value());

        const Mapping& cq_map = single ? ring->sq_ring : ring->cq_ring;
        ring->sq_head = ring->sq_ring.At<std::uint32_t>(params.sq_off.head);
        ring->sq_tail = ring->sq_ring.At<std::uint32_t>(params.sq_off.tail);
        ring->sq_mask = *ring->sq_ring.At<std::uint32_t>(params.sq_off.ring_mask);
        ring->sq_array = ring->sq_ring.At<std::uint32_t>(params.sq_off.array);
        ring->sqes = static_cast<io_uring_sqe*>(ring->sqe_map.base());
        ring->cq_head = cq_map.At<std::uint32_t>(params.cq_off.head);
        ring->cq_tail = cq_map.At<std::uint32_t>(params.cq_off.tail);
        ring->cq_mask = *cq_map.At<std::uint32_t>(params.cq_off.ring_mask);
        ring->cqes = cq_map.At<io_uring_cqe>(params.cq_off.cqes);

        // `depth` slots, never more than the submission queue holds, and the
        // completion queue (twice the submission queue's entries by default)
        // can hold every one: no completion is dropped.
        const unsigned slots = std::min(depth, params.sq_entries);
        ring->buffers.reset(static_cast<std::byte*>(
            std::aligned_alloc(kSlotAlignment, static_cast<std::size_t>(slots) * kPageSize)));
        if (ring->buffers == nullptr) return Status::ResourceExhausted("io_uring: slot buffers");
        ring->requests.resize(slots);
        ring->free.reserve(slots);
        for (unsigned s = 0; s < slots; ++s) ring->free.push_back(slots - 1 - s);
        queue->rings_.push_back(std::move(ring));
    }
    return queue;
}

RingDiskQueue::RingDiskQueue(PageDevice& device) noexcept : device_(device) {}

RingDiskQueue::~RingDiskQueue() { Stop(); }

sched::DiskQueue::Ticket RingDiskQueue::SubmitWarm(PageId page_id, std::uint32_t core) {
    int fd = -1;
    std::uint64_t offset = 0;
    if (stopped_.load(std::memory_order_relaxed) || core >= rings_.size() ||
        !device_.WarmTarget(page_id, &fd, &offset)) {
        device_.WarmPage(page_id);
        return Ticket();
    }
    CoreRing& ring = *rings_[core];
    if (ring.free.empty()) {
        full_.fetch_add(1, std::memory_order_relaxed);
        device_.WarmPage(page_id);
        return Ticket();
    }
    return Ticket(Queue(ring, fd, offset, page_id, core, /*hint=*/false));
}

std::shared_ptr<sched::DiskQueue::Request> RingDiskQueue::EnqueueHint(PageId page_id,
                                                                       std::uint32_t core) {
    int fd = -1;
    std::uint64_t offset = 0;
    if (stopped_.load(std::memory_order_relaxed) || core >= rings_.size() ||
        !device_.WarmTarget(page_id, &fd, &offset)) {
        return nullptr;
    }
    CoreRing& ring = *rings_[core];
    if (ring.free.size() <= HintReserve(static_cast<unsigned>(ring.requests.size()))) {
        return nullptr;
    }
    return Queue(ring, fd, offset, page_id, core, /*hint=*/true);
}

std::shared_ptr<sched::DiskQueue::Request> RingDiskQueue::Queue(CoreRing& ring, int fd,
                                                                 std::uint64_t offset,
                                                                 PageId page_id,
                                                                 std::uint32_t core, bool hint) {
    // The one allocation first, before any state moves: a throw here takes
    // no slot, which `Stop` would otherwise wait on forever.
    auto request = std::make_shared<Request>();
    request->page_id = page_id;
    request->core = core;
    request->hint = hint;
    const std::uint32_t slot = ring.free.back();
    ring.free.pop_back();
    ring.requests[slot] = request;

    // The core is the queue's only producer, and the kernel reads the tail
    // only inside `io_uring_enter` (no submission thread, Q7 (a)).
    const std::uint32_t tail = *ring.sq_tail;
    const std::uint32_t index = tail & ring.sq_mask;
    io_uring_sqe& sqe = ring.sqes[index];
    std::memset(&sqe, 0, sizeof sqe);
    sqe.opcode = IORING_OP_READ;
    sqe.fd = fd;
    sqe.addr = reinterpret_cast<std::uint64_t>(ring.buffer(slot));
    sqe.len = kPageSize;
    sqe.off = offset;
    sqe.user_data = slot;
    ring.sq_array[index] = index;
    __atomic_store_n(ring.sq_tail, tail + 1, __ATOMIC_RELEASE);
    submitted_.fetch_add(1, std::memory_order_relaxed);
    return request;
}

bool RingDiskQueue::SubmitPending(std::uint32_t core) noexcept {
    // After `Stop` an untaken entry's slot is free again: nothing submits it.
    if (core >= rings_.size() || stopped_.load(std::memory_order_relaxed)) return false;
    CoreRing& ring = *rings_[core];
    const std::uint32_t queued = ring.untaken();
    if (queued == 0) return false;  // R8: no call with nothing queued
    if (Enter(ring.fd.get(), queued, 0, 0) >= 0) return ring.untaken() != 0;
    if (errno == EINTR) return true;  // nothing taken; the next iteration retries
    // The kernel took none of them. Each not yet made is made here, its
    // ticket done; its entry stays in the submission queue, so its slot stays
    // in flight until a later phase 5's submission carries the entry and its
    // completion is drained. `false`: a refusal that lasts must not keep the
    // reactor from sleeping, and each request is read here once.
    const int err = errno;
    if (submit_failures_.fetch_add(1, std::memory_order_relaxed) == 0 && log_ != nullptr &&
        log_->enabled(LogLevel::kWarn)) {
        log_->Warn("disk_queue", "the kernel refused a submission (" + ErrName(err) +
                                     "); its reads are made on the reactor, which every session "
                                     "of the core waits for. Counted from here on as "
                                     "disk_queue_submit_failures");
    }
    for (std::uint32_t i = 0; i < queued; ++i) {
        const std::shared_ptr<Request>& request = ring.requests[ring.untaken_slot(i)];
        if (request->done.load(std::memory_order_relaxed)) continue;
        // A hint is dropped, not read: nothing waits for its page.
        if (!request->hint) device_.WarmPage(request->page_id);
        Finish(*request);
    }
    return false;
}

bool RingDiskQueue::Drain(std::uint32_t core) noexcept {
    if (core >= rings_.size()) return false;
    CoreRing& ring = *rings_[core];
    std::uint32_t head = *ring.cq_head;
    const std::uint32_t tail = __atomic_load_n(ring.cq_tail, __ATOMIC_ACQUIRE);
    if (head == tail) return false;
    for (; head != tail; ++head) {
        const io_uring_cqe& cqe = ring.cqes[head & ring.cq_mask];
        const auto slot = static_cast<std::uint32_t>(cqe.user_data);
        // The read's result is not kept: the asker's fetch reads the page
        // and its failure (Q5 (a)), as after B-thread's `WarmPage`.
        std::shared_ptr<Request> request = std::move(ring.requests[slot]);
        if (request != nullptr) Finish(*request);
        ring.free.push_back(slot);
        completed_.fetch_add(1, std::memory_order_relaxed);
    }
    __atomic_store_n(ring.cq_head, head, __ATOMIC_RELEASE);
    return true;
}

int RingDiskQueue::descriptor(std::uint32_t core) const noexcept {
    return core < rings_.size() ? rings_[core]->fd.get() : -1;
}

unsigned RingDiskQueue::in_flight(std::uint32_t core) const noexcept {
    if (core >= rings_.size()) return 0;
    const CoreRing& ring = *rings_[core];
    return static_cast<unsigned>(ring.requests.size() - ring.free.size());
}

void RingDiskQueue::Stop() noexcept {
    if (stopped_.exchange(true, std::memory_order_relaxed)) return;
    for (std::uint32_t core = 0; core < rings_.size(); ++core) {
        CoreRing& ring = *rings_[core];
        // What was queued and never taken goes now, so every slot in flight
        // has a completion coming. What the kernel still refuses stays
        // untaken - it holds no pointer into those buffers - and is freed.
        if (const std::uint32_t queued = ring.untaken(); queued != 0) {
            (void)Enter(ring.fd.get(), queued, 0, 0);
            for (std::uint32_t i = 0, left = ring.untaken(); i < left; ++i) {
                const std::uint32_t slot = ring.untaken_slot(i);
                if (ring.requests[slot] != nullptr) {
                    Finish(*ring.requests[slot]);
                    ring.requests[slot].reset();
                }
                ring.free.push_back(slot);
            }
        }
        // R3: no buffer goes while the kernel may still write it.
        while (ring.free.size() < ring.requests.size()) {
            if (Drain(core)) continue;
            if (Enter(ring.fd.get(), 0, 1, IORING_ENTER_GETEVENTS) < 0 && errno != EINTR) {
                // The wait itself failed: the buffers in flight are left
                // allocated rather than freed under the kernel.
                for (auto& request : ring.requests) {
                    if (request != nullptr) Finish(*request);
                }
                (void)ring.buffers.release();
                break;
            }
        }
    }
}

}  // namespace kds::storage
