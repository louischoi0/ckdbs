#pragma once

#include <pthread.h>

#include <cstddef>
#include <cstdint>

// How much of its stack the calling thread has left, for a recursion whose
// depth the statement decides and no constant bounds: what a level costs
// differs by build, and how many fit by the thread. No locks or atomics: each
// thread reads its own bounds once and keeps them.

namespace kds::base {

// Bytes between the caller's frame and the low end of the thread's stack;
// everything there is where the bounds cannot be read.
inline std::size_t StackRoom() noexcept {
    thread_local const std::uintptr_t low = []() noexcept -> std::uintptr_t {
        pthread_attr_t attr;
        if (pthread_getattr_np(pthread_self(), &attr) != 0) return 0;
        void* base = nullptr;
        std::size_t size = 0;
        const int rc = pthread_attr_getstack(&attr, &base, &size);
        pthread_attr_destroy(&attr);
        return rc == 0 ? reinterpret_cast<std::uintptr_t>(base) : 0;
    }();
    return reinterpret_cast<std::uintptr_t>(__builtin_frame_address(0)) - low;
}

}  // namespace kds::base
