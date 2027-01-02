#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace kds::exec {

// Tuple keys, each with one word: what an index step has collected and the
// rowid its entry named. Open addressing in one vector, so a key costs no
// node, and `Clear` is one increment whatever the table holds - an inner
// step clears it once per outer row.
class TupleKeyMap {
public:
    void Clear() {
        size_ = 0;
        if (++live_ == 0) {  // wrapped: an old slot's mark could read as live
            slots_.assign(slots_.size(), Slot{});
            live_ = 1;
        }
    }

    // False, and the word kept, where `key` is already held.
    bool Insert(std::uint64_t key, std::uint64_t word = 0) {
        if ((size_ + 1) * 4 > slots_.size() * 3) Grow();
        Slot& slot = slots_[At(key)];
        if (slot.mark == live_) return false;
        slot = Slot{key, word, live_};
        ++size_;
        return true;
    }

    std::optional<std::uint64_t> Find(std::uint64_t key) const {
        if (size_ == 0) return std::nullopt;
        const Slot& slot = slots_[At(key)];
        if (slot.mark != live_) return std::nullopt;
        return slot.word;
    }

    std::size_t size() const noexcept { return size_; }

private:
    struct Slot {
        std::uint64_t key = 0;
        std::uint64_t word = 0;
        std::uint32_t mark = 0;  // live where it is `live_`
    };

    // Where `key` is, or the free slot it would take. Multiplied, and the
    // high bits used: keys of a stride, or equal low bits, still spread.
    std::size_t At(std::uint64_t key) const {
        const std::size_t mask = slots_.size() - 1;
        std::size_t i = static_cast<std::size_t>((key * 0x9E3779B97F4A7C15ull) >> 32) & mask;
        while (slots_[i].mark == live_ && slots_[i].key != key) i = (i + 1) & mask;
        return i;
    }

    void Grow() {
        std::vector<Slot> old(slots_.empty() ? 16 : slots_.size() * 2);
        old.swap(slots_);
        for (const Slot& slot : old) {
            if (slot.mark == live_) slots_[At(slot.key)] = slot;
        }
    }

    std::vector<Slot> slots_;  // a power of two long, or empty
    std::size_t size_ = 0;
    std::uint32_t live_ = 1;
};

}  // namespace kds::exec
