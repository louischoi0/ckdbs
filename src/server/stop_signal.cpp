#include "kds/server/stop_signal.hpp"

#include <signal.h>
#include <sys/signalfd.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>

namespace kds::server {
namespace {

Status Errno(const char* what) {
    return Status::IoError(std::string("stop signal: ") + what + " failed: " +
                           std::strerror(errno));
}

}  // namespace

StatusOr<StopSignal> StopSignal::Install() {
    sigset_t mask;
    if (sigemptyset(&mask) != 0) {
        return Errno("sigemptyset");
    }
    if (sigaddset(&mask, SIGTERM) != 0 || sigaddset(&mask, SIGINT) != 0) {
        return Errno("sigaddset");
    }

    // Blocked before the fd exists, and before any thread does. An unblocked
    // signal races the default disposition and wins often enough to look
    // intermittent (the header says why this ordering is not a preference).
    if (int err = pthread_sigmask(SIG_BLOCK, &mask, nullptr); err != 0) {
        errno = err;
        return Errno("pthread_sigmask");
    }

    // SFD_CLOEXEC so the descriptor does not survive into anything this process
    // execs. Not non-blocking: the reactor only ever reads it after epoll has
    // said it is readable, and a blocking read of a ready signalfd returns
    // immediately.
    const int fd = signalfd(-1, &mask, SFD_CLOEXEC);
    if (fd < 0) {
        return Errno("signalfd");
    }
    return StopSignal(fd);
}

StopSignal& StopSignal::operator=(StopSignal&& other) noexcept {
    if (this != &other) {
        if (fd_ >= 0) ::close(fd_);
        fd_ = other.fd_;
        other.fd_ = -1;
    }
    return *this;
}

StopSignal::~StopSignal() {
    if (fd_ >= 0) ::close(fd_);
}

StopDelivery StopSignal::Consume() noexcept {
    if (fd_ < 0) return {};

    struct signalfd_siginfo info{};
    const ssize_t n = ::read(fd_, &info, sizeof(info));
    // A short or failed read is not worth a Status: the caller is shutting down
    // either way, and the only thing lost is which signal to name in the log.
    if (n != static_cast<ssize_t>(sizeof(info))) return {};
    return StopDelivery{info.ssi_signo, info.ssi_pid, info.ssi_uid};
}

std::string DescribeSender(std::uint32_t pid) {
    if (pid == 0) return "(kernel)";
    std::ifstream in("/proc/" + std::to_string(pid) + "/comm");
    std::string name;
    if (!std::getline(in, name) || name.empty()) return "(exited)";
    // The name is the sender's to set (`prctl(PR_SET_NAME)`), and it goes into
    // a log line: anything but printable ASCII is written `?`.
    for (char& c : name) {
        if (c < 0x20 || c > 0x7e) c = '?';
    }
    return name;
}

}  // namespace kds::server
