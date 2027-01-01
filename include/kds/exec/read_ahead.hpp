#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "kds/base/common.hpp"
#include "kds/catalog/schema.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/rowid.hpp"
#include "kds/storage/page_store.hpp"

// **The window over rows a step has collected** (IO-AF-001, `docs/spec/page.md`
// §12.1): the pages of the rows after the one just resolved, asked for before
// the step reaches them. An index step's rows, a key set's values and a write's
// key loops keep one each.
//
// **No answer depends on it** `[quiet-wrong]`: a page id computed here starts a
// read whose bytes nobody keeps, no fetch is skipped, shortened or re-ordered for
// it, and each row is then found as it would have been.
//
// **It starts at a read that waited for the device** and moves on as the rows it
// asked for are reached, so a step whose pages are in the pool or in the operating
// system's cache names nothing.
//
// Lock protocol: none of its own; a window is one statement's. The step
// that calls `TopUp` holds no page of its own there; an outer step's leaf may be
// held shared, as it is across the inner descent. `TopUp` pins one inner page at a
// time, shared, as that descent does (`page.md` §6).

namespace kds::exec {

struct AheadCounts {
    std::uint64_t asked = 0;     // pages asked for ahead
    std::uint64_t resident = 0;  // pages looked at and found in the pool
};

struct AheadWindow {
    bool waited = false;           // the last row's own fetch waited
    bool opened = false;           // a page has been asked for
    std::size_t next = 0;          // the first row not looked at yet
    btree::ColdPage named;         // a btree's: the last page looked at
    bool below_unknown = false;    // it is an inner page asked for: what its rows
                                   // are on is named once the step has read it
    PageId page = kInvalidPageId;  // a heap's: the last page looked at
    std::vector<std::size_t> asked;  // the row each page was asked for, ascending

    // Tops the window up behind row `at` of `n`: at most `width` pages asked for
    // and not reached, and at most as many looked at a call. `row_at(k)` is row
    // k's tuple key and rowid; a heap's row with no rowid (0) is not named.
    // True at the window's first asks.
    template <typename RowAt>
    bool TopUp(storage::PageStore& store, const catalog::TableAccess& access, std::size_t width,
               std::size_t at, std::size_t n, const RowAt& row_at, AheadCounts& counts) {
        const auto reached = std::upper_bound(asked.begin(), asked.end(), at);
        if (!waited && reached == asked.begin()) return false;
        asked.erase(asked.begin(), reached);
        if (next <= at) {
            next = at + 1;
            below_unknown = false;
        }
        if (below_unknown) return false;
        const bool tree = !access.heap();
        for (std::size_t looked = asked.size(); next < n && looked < width; ++next) {
            const auto [tuple_key, rowid] = row_at(next);
            PageId cold = kInvalidPageId;
            if (tree) {
                if (tuple_key >= named.low && tuple_key < named.end) continue;
                named = btree::BtreeNameColdPage(store, access.desc_page_id, tuple_key);
                cold = named.page;
            } else {
                if (rowid == 0) continue;
                cold = heap::DecodeRowid(rowid).page_id;
                if (cold == page) continue;
                page = cold;
                if (store.IsResident(cold)) cold = kInvalidPageId;
            }
            ++looked;
            if (cold == kInvalidPageId) {
                ++counts.resident;
                continue;
            }
            store.AskAhead(cold);
            asked.push_back(next);
            ++counts.asked;
            if (tree && !named.leaf) {
                named = {};
                below_unknown = true;
                break;  // `next` stays on this row
            }
        }
        if (opened || asked.empty()) return false;
        return opened = true;
    }
};

}  // namespace kds::exec
