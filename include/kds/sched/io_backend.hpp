#pragma once

#include <cstdint>
#include <vector>

#include "kds/base/status.hpp"

// Injectable readiness-polling interface consumed by the reactor's "drain
// I/O completions" phase (docs/spec/sched.md phase 1). rules.md #4 requires
// file/disk I/O to be injectable so engine logic can run under
// deterministic simulation; this is the socket-readiness analog of that
// rule, scoped to what TcpServer needs today (level-triggered readiness,
// not a completion queue). Disk I/O is not this: a disk request goes
// through its own seam (`sched/disk_queue.hpp`, IO-AA-001 Q1 (a)), whose
// backends are threads (`storage/thread_disk_queue.hpp`), one kernel
// completion queue a core (`storage/ring_disk_queue.hpp`, whose descriptor
// is registered here as readable and drained by its handler) and the
// simulator's queue (`storage/sim_disk_queue.hpp`); `O_DIRECT` for the data
// file is not built (`docs/spec/page.md` §12).

namespace kds::sched {

using IoHandle = int;  // a POSIX fd on the real backend

enum class IoInterest : std::uint8_t {
    kReadable = 1,
    kWritable = 2,
    // The peer's close, without its bytes: what a handle whose reader has
    // stopped taking input still asks for. Reported as readable.
    kPeerClosed = 4,
};

constexpr IoInterest operator|(IoInterest a, IoInterest b) noexcept {
    return static_cast<IoInterest>(static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

struct IoEvent {
    IoHandle handle;
    bool readable = false;
    bool writable = false;
};

class IoBackend {
public:
    virtual ~IoBackend() = default;

    virtual Status Register(IoHandle handle, IoInterest interest) = 0;
    virtual Status Modify(IoHandle handle, IoInterest interest) = 0;
    virtual Status Unregister(IoHandle handle) = 0;

    // Waits up to timeout_ms for at least one event (0 = return
    // immediately without blocking, negative = block indefinitely),
    // appending ready events to *out*. *out* is not cleared by this call -
    // callers own that so they can control scratch-buffer reuse.
    virtual Status PollReady(int timeout_ms, std::vector<IoEvent>& out) = 0;
};

// Trivial backend that never registers anything and never reports events.
// Used by scheduler unit tests (and anything else) that only care about
// task/group behavior and don't want a real fd or epoll instance.
class NullIoBackend final : public IoBackend {
public:
    Status Register(IoHandle, IoInterest) override { return Status::OK(); }
    Status Modify(IoHandle, IoInterest) override { return Status::OK(); }
    Status Unregister(IoHandle) override { return Status::OK(); }
    Status PollReady(int, std::vector<IoEvent>&) override { return Status::OK(); }
};

}  // namespace kds::sched
