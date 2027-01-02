#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

// **The window's entries, transaction id to commit LSN, read with no latch**
// (`instance_visibility.hpp` owns the latch and the rules of what may go).
//
// ---- Concurrency (`[quiet-wrong]`) ----------------------------------------
//
// One writer at a time, under the window latch; readers on every core beside
// it. What a reader must never do is miss an entry that is there, or pair a
// miss with a floor from before the pass that dropped the entry (AN-R12).
//
// - **An insert only fills an empty slot**: the LSN, then the id with
//   `release`. A reader that finds the id (`acquire`) finds its LSN. A reader
//   that meets the empty slot answers as it would have a moment earlier under
//   a latch. And a commit a reader is *owed* is never missed: the reader
//   learned of it - the ceiling, the writer's retirement, its released lock -
//   from a store made after the insert, so the insert happens before its probe.
// - **Everything else happens in a new table.** `Rebuild` and a growth fill a
//   table no reader is sent to, then, between two steps of `version_`, name
//   it and raise the floor. A reader takes an even `version_` before it reads
//   the table's name, the floor and the slots, every one with `acquire`, and
//   reads `version_` again after: equal, it read one state. If anything it
//   read was stored by a later change, that store came after that change's
//   first step, so the second read sees a version past the first.
// - **No table is freed while the window lives**: a reader late by any time
//   reads memory that is there, and a reused table's stores come after
//   later steps of `version_`, which the same test refuses. Two tables a
//   power of two, so what is kept is at most four times the largest in use.
//
// A reader whose test fails asks again, and after `kTries` under the latch,
// where no change runs.

namespace kds::txn {

class CommitWindow {
public:
    CommitWindow() { table_.store(Spare(kMinSlots), std::memory_order_release); }

    // ---- The writer, under the window latch -------------------------------

    std::size_t size() const noexcept { return size_; }

    // Keeps the first LSN of an id.
    void Insert(std::uint64_t id, std::uint64_t lsn) {
        assert(id != 0);
        if ((size_ + 1) * 2 > Live().slots()) {
            Table* const grown = Spare(Live().slots() * 2);
            ForEach([&](std::uint64_t i, std::uint64_t l) { grown->Put(i, l); });
            Install(grown, [] {});
        }
        if (Live().Put(id, lsn)) ++size_;
    }

    template <typename Fn>
    void ForEach(Fn&& fn) const {
        for (const Entry& e : Live().entries) fn(e.id, e.lsn);
    }

    // Drops every id below `reachable` and runs `raise_floor` in the same
    // step; answers how many went. Costs the entries there are, whatever the
    // tables' sizes: an undo growth runs a pass (`HorizonReclaim`), which is
    // often and finds few.
    template <typename Fn>
    std::size_t Rebuild(std::uint64_t reachable, Fn&& raise_floor) {
        std::size_t kept = 0;
        ForEach([&](std::uint64_t id, std::uint64_t) { kept += id >= reachable; });
        const std::size_t dropped = size_ - kept;
        if (dropped == 0) {
            raise_floor();  // no entry goes, so no miss can pair with the old one
            return 0;
        }
        const std::size_t slots = std::bit_ceil(std::max(kMinSlots, kept * 5));
        Table* const next = Spare(slots);
        ForEach([&](std::uint64_t id, std::uint64_t lsn) {
            if (id >= reachable) next->Put(id, lsn);
        });
        Install(next, raise_floor);
        size_ = kept;
        return dropped;
    }

    // ---- The readers ------------------------------------------------------

    template <typename Fn>
    auto ReadLatched(Fn&& fn) const {
        const Table* const table = table_.load(std::memory_order_acquire);
        return fn([table](std::uint64_t id) { return table->Find(id); });
    }

    // `fn(find)` over one state, `find(id)` the id's LSN or 0; `nullopt`
    // after `kTries` changes ran across it, for the caller to ask under the
    // latch with `ReadLatched`. `fn` may run more than once.
    template <typename Fn>
    auto Read(Fn&& fn) const {
        using Answer = std::optional<decltype(ReadLatched(fn))>;
        for (int i = 0; i < kTries; ++i) {
            const std::uint64_t before = version_.load(std::memory_order_acquire);
            if (before % 2 != 0) continue;
            auto answer = ReadLatched(fn);
            if (version_.load(std::memory_order_relaxed) == before) return Answer(answer);
        }
        return Answer();
    }

private:
    static constexpr std::size_t kMinSlots = 4096;  // 64 KiB
    static constexpr int kTries = 16;

    struct alignas(16) Slot {
        std::atomic<std::uint64_t> id{0};  // 0 is empty
        std::atomic<std::uint64_t> lsn{0};
    };
    struct Entry {
        std::uint64_t id;
        std::uint64_t lsn;
        std::size_t at;  // its slot
    };
    struct Table {
        explicit Table(std::size_t n) : slot(std::make_unique<Slot[]>(n)), mask(n - 1) {
            entries.reserve(n / 2);
        }
        std::size_t slots() const noexcept { return mask + 1; }
        // Cores draw ids from windows of their own, so ids are runs at equal
        // offsets: taken modulo the table they would fill one stretch of it.
        // Four consecutive ids, one core's, share a line.
        std::size_t First(std::uint64_t id) const noexcept {
            const std::uint64_t line = ((id >> 2) * 0x9E3779B97F4A7C15ULL) >> 32;
            return static_cast<std::size_t>(line << 2 | (id & 3)) & mask;
        }
        // At most half full, so an empty slot ends every probe; bounded all
        // the same for a reader of a table being filled again.
        std::uint64_t Find(std::uint64_t id) const noexcept {
            std::size_t i = First(id);
            for (std::size_t n = 0; n <= mask; ++n, i = (i + 1) & mask) {
                const std::uint64_t at = slot[i].id.load(std::memory_order_acquire);
                if (at == 0) return 0;
                if (at == id) return slot[i].lsn.load(std::memory_order_acquire);
            }
            return 0;
        }
        bool Put(std::uint64_t id, std::uint64_t lsn) {
            std::size_t i = First(id);
            for (;; i = (i + 1) & mask) {
                const std::uint64_t at = slot[i].id.load(std::memory_order_relaxed);
                if (at == id) return false;
                if (at == 0) break;
            }
            slot[i].lsn.store(lsn, std::memory_order_release);
            slot[i].id.store(id, std::memory_order_release);
            entries.push_back(Entry{id, lsn, i});
            return true;
        }
        std::unique_ptr<Slot[]> slot;
        std::size_t mask;
        // The writer's own copy, which a pass reads in place of the slots:
        // those are lines the committing cores hold.
        std::vector<Entry> entries;
    };

    const Table& Live() const noexcept { return *table_.load(std::memory_order_relaxed); }
    Table& Live() noexcept { return *table_.load(std::memory_order_relaxed); }

    // An empty table of `slots` slots that is not the live one.
    Table* Spare(std::size_t slots) {
        auto& pair = tables_[static_cast<std::size_t>(std::countr_zero(slots))];
        for (std::unique_ptr<Table>& table : pair) {
            if (table == nullptr) {
                table = std::make_unique<Table>(slots);
                return table.get();
            }
            if (table.get() == table_.load(std::memory_order_relaxed)) continue;
            for (const Entry& e : table->entries) {
                table->slot[e.at].id.store(0, std::memory_order_release);
            }
            table->entries.clear();
            return table.get();
        }
        assert(false && "two tables of a size and neither is spare");
        return nullptr;
    }

    template <typename Fn>
    void Install(Table* next, Fn&& with) {
        const std::uint64_t version = version_.load(std::memory_order_relaxed);
        version_.store(version + 1, std::memory_order_release);
        table_.store(next, std::memory_order_release);
        with();
        version_.store(version + 2, std::memory_order_release);
    }

    std::atomic<Table*> table_{nullptr};
    std::atomic<std::uint64_t> version_{0};
    std::size_t size_ = 0;
    std::array<std::array<std::unique_ptr<Table>, 2>, 64> tables_{};
};

}  // namespace kds::txn
