#pragma once

#include <sys/random.h>
#include <sys/types.h>

#include <cerrno>
#include <cstddef>
#include <cstring>
#include <span>
#include <string>
#include <string_view>

#include "kds/base/status.hpp"

// Bytes from the kernel's random source (`getrandom(2)`), for a value that
// must be a function of nothing a client can know: a WAL segment's key
// (`wal::FileLogDevice::DrawRecordKey`) and a volume's identity
// (`server::DrawVolumeId`).
//
// No lock, no state.

namespace kds {

// The most bytes one call asks for: `getrandom(2)` returns a read of up to
// 256 bytes whole once the pool is initialised, and is not interrupted
// inside it.
inline constexpr std::size_t kKernelRandomMaxBytes = 256;

// Fills `out` whole, or fails with `IoError` and leaves no partial value to
// use: a failed or a short read is never a shorter secret. `what` names the
// value in the error ("a segment's key"). `out` is at most
// `kKernelRandomMaxBytes` long.
inline Status KernelRandom(std::span<std::byte> out, std::string_view what) {
    if (out.size() > kKernelRandomMaxBytes) {
        return Status::InvalidArgument("KernelRandom: " + std::to_string(out.size()) +
                                       " bytes asked at once, above " +
                                       std::to_string(kKernelRandomMaxBytes));
    }
    ssize_t got;
    do {
        got = ::getrandom(out.data(), out.size(), 0);
    } while (got < 0 && errno == EINTR);
    if (got != static_cast<ssize_t>(out.size())) {
        return Status::IoError("no random bytes for " + std::string(what) + ": " +
                               (got < 0 ? std::strerror(errno) : "short read"));
    }
    return Status::OK();
}

}  // namespace kds
