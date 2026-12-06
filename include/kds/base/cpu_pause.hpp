#pragma once

namespace kds {

// The spin-wait hint a busy loop issues between two tries: `pause` on x86-64,
// nothing elsewhere. Shared by the page latch's word (`storage/page_latch.hpp`)
// and the `Latch`'s bounded spin (`base/latch.hpp`).
inline void CpuPause() noexcept {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    __builtin_ia32_pause();
#endif
}

}  // namespace kds
