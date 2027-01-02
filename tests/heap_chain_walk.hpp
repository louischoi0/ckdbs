#pragma once

#include <cstdint>

#include "kds/storage/heap/heap_chain.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/visit.hpp"

// A heap chain's last page and its length, for a test's assertions. No
// production code asks for either.

namespace kds::heap {

struct ChainEnds {
    PageId tail = kInvalidPageId;
    std::uint32_t pages = 0;
};

inline StatusOr<ChainEnds> WalkChain(storage::PageStore& store, PageId head) {
    ChainEnds ends{head, 1};
    for (;; ++ends.pages) {
        if (Status s = storage::CheckPageWalkBudget(ends.pages - 1, head, "heap chain"); !s.ok()) {
            return s;
        }
        auto page = store.GetForRead(ends.tail);
        if (!page.ok()) return page.status();
        const PageId next = PageView(page.value().bytes()).next_page_id();
        if (next == kInvalidPageId) return ends;
        ends.tail = next;
    }
}

}  // namespace kds::heap
