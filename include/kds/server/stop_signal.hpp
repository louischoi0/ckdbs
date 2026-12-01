#pragma once

#include <cstdint>
#include <string>

#include "kds/base/status.hpp"

// `SIGTERM` / `SIGINT` as a file descriptor, so a process-manager stop reaches
// the same shutdown path a client's `STOP` does.
//
// ---- Why this exists ------------------------------------------------------
//
// Without it `systemctl stop`, a container stop and Ctrl-C would terminate the
// process mid-flight, so the final sync and the shutdown checkpoint would not
// run and the next mount would recover as if from a crash; `STOP` reaches
// `Expeditor::Serve`'s shutdown tail only from the debug text port.
//
// ---- Why a signalfd and not a handler ------------------------------------
//
// A signal handler may do almost nothing safely - set a `volatile
// sig_atomic_t`, `write()` a byte - so the usual shape is a flag plus something
// that polls it, which buys a wakeup latency and a second thing to get right.
// This reactor is already epoll-based and takes arbitrary fds
// (`sched::Scheduler::RegisterIoHandler`), so a `signalfd` is strictly better:
// the delivery becomes an ordinary readable event, handled *in the reactor* on
// the reactor's thread, with no async-signal-safety question anywhere and no
// polling interval to choose.
//
// ---- The ordering that makes it work -------------------------------------
//
// `Install()` **blocks both signals first**, and must be called before any other
// thread exists. Two reasons, and the first is the one that bites:
//
//   1. A signal is delivered to the *process*, and the kernel picks any thread
//      that does not block it. The WAL writer thread starts inside
//      `Expeditor::Open` - so installing this later would leave a thread that
//      still takes the default action, and the process would die anyway,
//      intermittently.
//   2. A blocked signal is what makes the signalfd the only consumer: unblocked,
//      the default disposition races the fd and usually wins.
//
// The mask is inherited, so blocking before the first thread covers every
// thread this process will ever have - the writer, the peer-core reactors, all
// of them.
//
// Platform layer (`docs/rules/rules.md` §4): this file is the only place in the engine
// that calls `sigprocmask` or `signalfd`, and the reactor above it only ever
// sees an fd.

namespace kds::server {

// One delivery of a stop signal, as the kernel reported it. `sender_pid` is 0
// where the kernel itself raised the signal (a terminal's Ctrl-C).
struct StopDelivery {
    std::uint32_t signo = 0;
    std::uint32_t sender_pid = 0;
    std::uint32_t sender_uid = 0;
};

// The sender's process name, as the kernel holds it at the moment of the call
// (its `comm`, 15 bytes at most): "(exited)" where the process is gone - a
// `kill(1)` usually is by the time its signal is read - and "(kernel)" for
// pid 0. The name and not the command line, whose arguments are another
// process's and may hold what a log must not. Read once a process life, on
// the stop path.
std::string DescribeSender(std::uint32_t pid);

class StopSignal {
public:
    // Blocks SIGTERM and SIGINT and returns a descriptor that becomes readable
    // when either is delivered. **Call before starting any thread.**
    //
    // Fails with whatever `errno` reports, and a caller that treats that as
    // fatal is right to: a server that cannot hear a stop is one that has to be
    // killed, and being killed is the thing this exists to stop.
    static StatusOr<StopSignal> Install();

    StopSignal() = default;
    StopSignal(const StopSignal&) = delete;
    StopSignal& operator=(const StopSignal&) = delete;
    StopSignal(StopSignal&& other) noexcept : fd_(other.fd_) { other.fd_ = -1; }
    StopSignal& operator=(StopSignal&& other) noexcept;
    ~StopSignal();

    // Readable exactly when a stop has been requested. -1 when nothing is
    // installed, which a caller may register nothing for.
    int fd() const noexcept { return fd_; }
    bool installed() const noexcept { return fd_ >= 0; }

    // Drains the delivery, so a level-triggered epoll does not report the same
    // stop forever. The delivery, or a zero one if nothing was pending.
    //
    // The caller does not need it to shut down - one readable event is the
    // whole message - and it is returned because "stopped on SIGINT" and
    // "stopped on SIGTERM" are different sentences in a log an operator reads,
    // and because a stop nobody asked for is found by who sent it (FN-S0).
    StopDelivery Consume() noexcept;

private:
    explicit StopSignal(int fd) noexcept : fd_(fd) {}

    int fd_ = -1;
};

}  // namespace kds::server
