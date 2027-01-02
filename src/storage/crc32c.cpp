#include "kds/storage/crc32c.hpp"

#include <array>
#include <cstring>

#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
#define KDS_CRC32C_X86 1
#include <nmmintrin.h>
#include <wmmintrin.h>
#else
#define KDS_CRC32C_X86 0
#endif

namespace kds::storage {
namespace {

// Castagnoli polynomial 0x1EDC6F41, bit-reflected for the right-shifting
// (LSB-first) table algorithm - the same convention the SSE4.2 crc32
// instruction implements in hardware, which is why the two paths agree.
constexpr std::uint32_t kCastagnoliReflected = 0x82F63B78u;

// One CRC per possible byte value, so the inner loop is a lookup, an xor
// and a shift. 256 entries chosen over the 8 x 256 "slicing-by-8" variant
// because the hardware path already covers the throughput case; this one
// only has to be obviously correct.
constexpr std::array<std::uint32_t, 256> MakeTable() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t crc = i;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 1u) != 0 ? (kCastagnoliReflected ^ (crc >> 1)) : (crc >> 1);
        }
        table[i] = crc;
    }
    return table;
}

constexpr std::array<std::uint32_t, 256> kTable = MakeTable();

#if KDS_CRC32C_X86
// Probed once; __builtin_cpu_supports compiles to a load from the GCC
// runtime's already-initialized feature word, but caching keeps the
// per-page cost at a predictable branch.
const bool kHasSse42 = __builtin_cpu_supports("sse4.2");
const bool kHasClmul = kHasSse42 && __builtin_cpu_supports("pclmul");

// x^n mod P, reflected (x^0 is the top bit).
constexpr std::uint32_t XPowModP(std::size_t n) {
    std::uint32_t r = 0x80000000u;
    while (n-- > 0) r = (r & 1u) != 0 ? (kCastagnoliReflected ^ (r >> 1)) : (r >> 1);
    return r;
}

// `state` moved over `kBytes` zero bytes: state * x^(8 * kBytes) mod P. The
// instruction over 64 bits multiplies by x^32 and the reflected carry-less
// product carries one x more, so the factor is x^(8 * kBytes - 33).
template <std::size_t kBytes>
__attribute__((target("sse4.2,pclmul"))) inline std::uint64_t ShiftState(std::uint64_t state) {
    constexpr std::uint32_t kFactor = XPowModP(8 * kBytes - 33);
    const __m128i product = _mm_clmulepi64_si128(
        _mm_cvtsi64_si128(static_cast<long long>(state)), _mm_cvtsi64_si128(kFactor), 0);
    return _mm_crc32_u64(0, static_cast<std::uint64_t>(_mm_cvtsi128_si64(product)));
}

// Three lanes of `kLane` bytes at once. The instruction takes three cycles
// and one starts every cycle, so one dependent chain leaves two thirds of it
// idle; the lanes' states are joined by `ShiftState`.
template <std::size_t kLane>
__attribute__((target("sse4.2,pclmul"))) std::uint64_t ThreeLanes(std::uint64_t state,
                                                                  const std::byte*& data,
                                                                  std::size_t& size) {
    static_assert(kLane % sizeof(std::uint64_t) == 0);
    while (size >= 3 * kLane) {
        std::uint64_t second = 0;
        std::uint64_t third = 0;
        for (std::size_t i = 0; i < kLane; i += sizeof(std::uint64_t)) {
            std::uint64_t chunk[3];
            std::memcpy(&chunk[0], data + i, sizeof(std::uint64_t));
            std::memcpy(&chunk[1], data + kLane + i, sizeof(std::uint64_t));
            std::memcpy(&chunk[2], data + 2 * kLane + i, sizeof(std::uint64_t));
            state = _mm_crc32_u64(state, chunk[0]);
            second = _mm_crc32_u64(second, chunk[1]);
            third = _mm_crc32_u64(third, chunk[2]);
        }
        state = ShiftState<2 * kLane>(state) ^ ShiftState<kLane>(second) ^ third;
        data += 3 * kLane;
        size -= 3 * kLane;
    }
    return state;
}

// A page's lanes, three of which are 8,064 of its 8,192 bytes, and the lanes
// of what is shorter.
constexpr std::size_t kPageLane = 2688;
constexpr std::size_t kShortLane = 256;

__attribute__((target("sse4.2"))) std::uint32_t HardwareExtend(std::uint32_t crc,
                                                               const std::byte* data,
                                                               std::size_t size) {
    // The instruction consumes the register value in native (little-endian
    // on x86-64) byte order, matching the byte-at-a-time table loop.
    std::uint64_t wide = ~crc;
    if (size >= 3 * kShortLane && kHasClmul) {
        wide = ThreeLanes<kPageLane>(wide, data, size);
        wide = ThreeLanes<kShortLane>(wide, data, size);
    }
    while (size >= sizeof(std::uint64_t)) {
        std::uint64_t chunk;
        std::memcpy(&chunk, data, sizeof(chunk));
        wide = _mm_crc32_u64(wide, chunk);
        data += sizeof(chunk);
        size -= sizeof(chunk);
    }
    // crc32 q-form leaves the result zero-extended in the low 32 bits.
    std::uint32_t narrow = static_cast<std::uint32_t>(wide);
    while (size > 0) {
        narrow = _mm_crc32_u8(narrow, std::to_integer<std::uint8_t>(*data));
        ++data;
        --size;
    }
    return ~narrow;
}
#endif

}  // namespace

std::uint32_t Crc32cExtendSoftware(std::uint32_t crc, std::span<const std::byte> data) {
    std::uint32_t state = ~crc;
    for (std::byte b : data) {
        state = kTable[(state ^ std::to_integer<std::uint8_t>(b)) & 0xFFu] ^ (state >> 8);
    }
    return ~state;
}

bool Crc32cHardwareAvailable() noexcept {
#if KDS_CRC32C_X86
    return kHasSse42;
#else
    return false;
#endif
}

std::uint32_t Crc32cExtendHardware(std::uint32_t crc, std::span<const std::byte> data) {
#if KDS_CRC32C_X86
    if (kHasSse42) {
        return HardwareExtend(crc, data.data(), data.size());
    }
#endif
    return Crc32cExtendSoftware(crc, data);
}

std::uint32_t Crc32cExtend(std::uint32_t crc, std::span<const std::byte> data) {
#if KDS_CRC32C_X86
    if (kHasSse42) {
        return HardwareExtend(crc, data.data(), data.size());
    }
#endif
    return Crc32cExtendSoftware(crc, data);
}

}  // namespace kds::storage
