#pragma once

#include <cerrno>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>

#include "kds/base/log.hpp"
#include "kds/sched/scheduler.hpp"

// **What a listener does when `accept` has no descriptor to give**
// (AUDIT_001 07-1).
//
// The io backend is level-triggered, so a connection left in the accept
// queue keeps its listener readable: a handler that only returned would be
// called again at once, and its reactor would turn without end and in
// silence for as long as the shortage lasts. The listener leaves the
// readiness set instead and is put back after `kRetryNs`, by when a
// descriptor may be free. The connections wait in the kernel's queue.
//
// Reactor-thread state, one per listener. Its address is captured by the
// timer, so it does not move while one is armed: a listener moves only
// detached, and `Detach` cancels.

namespace kds::server {

class AcceptBackoff {
public:
    // Long against a turn and short against a client's connect timeout.
    static constexpr sched::MonoTimeNs kRetryNs = 100'000'000;

    // The errnos that say the process or the host is short of something, so
    // the next `accept` fails as this one did.
    static bool Short(int err) noexcept {
        return err == EMFILE || err == ENFILE || err == ENOBUFS || err == ENOMEM;
    }

    // Called in `listen_fd`'s own handler, which must return at once after:
    // its registration is gone. `on_readable` is what it is registered with
    // again. Logged once, until `CaughtUp`.
    void Pause(sched::Scheduler& scheduler, int listen_fd, int err, Logger* log,
               std::string_view component, sched::IoHandler on_readable) {
        if (!logged_ && log != nullptr && log->enabled(LogLevel::kWarn)) {
            log->Warn(component, std::string("accept failed: ") + std::strerror(err) +
                                     "; new connections wait and are tried every " +
                                     std::to_string(kRetryNs / 1'000'000) + " ms");
        }
        logged_ = true;
        (void)scheduler.UnregisterIoHandler(listen_fd);
        Arm(scheduler, listen_fd, std::move(on_readable));
    }

    // The accept queue was read to its end.
    void CaughtUp() noexcept { logged_ = false; }

    void Cancel(sched::Scheduler& scheduler) {
        scheduler.CancelTimer(timer_);
        timer_ = sched::kInvalidTimerId;
    }

private:
    void Arm(sched::Scheduler& scheduler, int listen_fd, sched::IoHandler on_readable) {
        timer_ = scheduler.SubmitAt(
            scheduler.clock().Now() + kRetryNs,
            [this, &scheduler, listen_fd, on_readable = std::move(on_readable)] {
                timer_ = sched::kInvalidTimerId;
                // The kernel may be short of this too.
                if (!scheduler
                         .RegisterIoHandler(listen_fd, sched::IoInterest::kReadable, on_readable)
                         .ok()) {
                    Arm(scheduler, listen_fd, on_readable);
                }
            });
    }

    sched::TimerId timer_ = sched::kInvalidTimerId;
    bool logged_ = false;
};

}  // namespace kds::server
