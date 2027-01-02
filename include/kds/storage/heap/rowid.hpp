#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <optional>
#include <utility>

#include "kds/base/common.hpp"

// A heap relation's rowid (DN-D2, DN-Q4 (a); `docs/spec/heap-and-tuple.md`
// §3.1b): where a row is - its data page and its slot - packed into 48 bits
// and unpacked in one step. Not a tuple key and not visible to SQL: a row's
// identity is its Keystone, and a rowid is bound to many rows over a
// relation's life, one at a time, as a released slot is taken again
// (DN-D1, DN-R2).
//
// Layout, explicit shift and mask (invariant 6's rule for a persisted
// format): `page_id << 16 | slot`. A page id is 32 bits and a slot index 16,
// so every rowid fits a Keystone id's bits, and the upper 16 bits of
// the stored word are 0 (invariant 7's zero-extension).
namespace kds::heap {

inline constexpr unsigned kRowidSlotBits = 16;
inline constexpr std::uint64_t kRowidSlotMask = (std::uint64_t{1} << kRowidSlotBits) - 1;

struct Rowid {
    PageId page_id = kInvalidPageId;
    std::uint16_t slot = 0;
    friend bool operator==(const Rowid&, const Rowid&) = default;
};

inline constexpr std::uint64_t EncodeRowid(Rowid r) noexcept {
    return (static_cast<std::uint64_t>(r.page_id) << kRowidSlotBits) | r.slot;
}

inline constexpr Rowid DecodeRowid(std::uint64_t word) noexcept {
    return Rowid{static_cast<PageId>(word >> kRowidSlotBits),
                 static_cast<std::uint16_t>(word & kRowidSlotMask)};
}

// Every heap data page's `min_key` (DN-Q16 (a), DN-Q11 (b)): the lowest valid
// Keystone id, so a page with room admits every key.
inline constexpr std::uint64_t kHeapPageMinKey = 1;

static_assert(DecodeRowid(EncodeRowid(Rowid{0xFFFFFFFEu, 0xFFFFu})) ==
              Rowid{0xFFFFFFFEu, 0xFFFFu});
static_assert(EncodeRowid(Rowid{0xFFFFFFFFu, 0xFFFFu}) < (std::uint64_t{1} << 48));

// **Where a heap's keys were last found**: a direct-mapped table from tuple
// key to rowid, so a key access skips the Keystone index's descent. A hint is
// never an answer: the row at the rowid is asked whether it holds the key
// undeleted (`exec::LocateRow`). A key has one undeleted tuple at most, so that
// one is its row; a deleted one is not evidence, since a dead tuple outlives
// its index entry and the key may be another slot's by then. One thread's.
//
// A word is the rowid under 16 more bits of the key's hash; 0 is empty, since
// no heap page is page 0. The table starts at 4 KiB and grows eightfold, up to
// 1 MiB, each time half its words are used, so a heap of few rows keeps a
// small one; a growth starts empty.
class RowidHints {
public:
    static constexpr unsigned kMinSlotBits = 9;   // 4 KiB
    static constexpr unsigned kMaxSlotBits = 17;  // 1 MiB

    RowidHints() : words_(Table(kMinSlotBits)) {
        if (words_ == nullptr) throw std::bad_alloc();
    }

    std::size_t bytes() const noexcept { return (std::size_t{1} << slot_bits_) * sizeof(std::uint64_t); }

    std::optional<std::uint64_t> Find(std::uint64_t tuple_key) const noexcept {
        const std::uint64_t hash = Hash(tuple_key);
        const std::uint64_t word = words_.get()[hash >> (64 - slot_bits_)];
        if (word == 0 || (word >> kRowidBits) != Tag(hash)) return std::nullopt;
        return word & ((std::uint64_t{1} << kRowidBits) - 1);
    }
    void Set(std::uint64_t tuple_key, std::uint64_t rowid) noexcept {
        const std::uint64_t hash = Hash(tuple_key);
        if (words_.get()[hash >> (64 - slot_bits_)] == 0 &&
            ++used_ > (std::size_t{1} << slot_bits_) / 2 && slot_bits_ < kMaxSlotBits) {
            Grow();
        }
        words_.get()[hash >> (64 - slot_bits_)] = Tag(hash) << kRowidBits | rowid;
    }

private:
    static constexpr unsigned kRowidBits = 48;
    static constexpr std::uint64_t Hash(std::uint64_t key) noexcept {
        return key * 0x9E3779B97F4A7C15u;
    }
    static constexpr std::uint64_t Tag(std::uint64_t hash) noexcept {
        return (hash >> (64 - kMaxSlotBits - 16)) & 0xFFFF;  // below every size's slot bits
    }
    struct Free {
        void operator()(std::uint64_t* p) const noexcept { std::free(p); }
    };
    using Words = std::unique_ptr<std::uint64_t, Free>;
    static Words Table(unsigned slot_bits) noexcept {
        return Words(static_cast<std::uint64_t*>(
            std::calloc(std::size_t{1} << slot_bits, sizeof(std::uint64_t))));
    }
    void Grow() noexcept {
        const unsigned bits = std::min(slot_bits_ + 3, kMaxSlotBits);
        Words grown = Table(bits);
        if (grown == nullptr) return;  // the table it has serves on
        words_ = std::move(grown);
        slot_bits_ = bits;
        used_ = 1;  // the word the caller sets
    }
    Words words_;
    unsigned slot_bits_ = kMinSlotBits;
    std::size_t used_ = 0;  // words not empty
};

}  // namespace kds::heap
