#include "kds/exec/heap_store.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <string>

#include "kds/exec/index_key.hpp"
#include "kds/exec/index_maintain.hpp"
#include "kds/exec/tombstone_retire.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/index/index_page.hpp"
#include "kds/storage/index/index_tree.hpp"
#include "kds/storage/keystone.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/storage/visit.hpp"
#include "kds/txn/visibility.hpp"

namespace kds::exec {

// ---- HeapSpace ------------------------------------------------------------

HeapSpace::Filling HeapSpace::FillingOf(std::uint64_t oid, std::uint32_t core) const {
    std::lock_guard<std::mutex> lock(mu_);
    auto rel = relations_.find(oid);
    if (rel == relations_.end()) return {};
    auto pages = rel->second.filling.find(core);
    return pages == rel->second.filling.end() ? Filling{} : pages->second;
}

void HeapSpace::SetFilling(std::uint64_t oid, std::uint32_t core, Filling pages) {
    std::lock_guard<std::mutex> lock(mu_);
    relations_[oid].filling[core] = pages;
}

std::optional<heap::Rowid> HeapSpace::TakeFree(std::uint64_t oid) {
    std::lock_guard<std::mutex> lock(mu_);
    auto rel = relations_.find(oid);
    if (rel == relations_.end() || rel->second.free.empty()) return std::nullopt;
    const auto first = rel->second.free.begin();
    const auto bit = static_cast<std::uint64_t>(std::countr_zero(first->second));
    const heap::Rowid out = heap::DecodeRowid(first->first * 64 + bit);
    first->second &= first->second - 1;
    if (first->second == 0) rel->second.free.erase(first);
    return out;
}

void HeapSpace::AddFree(std::uint64_t oid, heap::Rowid rowid) {
    std::lock_guard<std::mutex> lock(mu_);
    const std::uint64_t word = heap::EncodeRowid(rowid);
    relations_[oid].free[word / 64] |= std::uint64_t{1} << (word % 64);
}

void HeapSpace::NoteDead(std::uint64_t oid) {
    std::lock_guard<std::mutex> lock(mu_);
    if (dead_set_.insert(oid).second) dead_.push_back(oid);
}

std::optional<std::uint64_t> HeapSpace::TakeDead() {
    std::lock_guard<std::mutex> lock(mu_);
    if (dead_.empty()) return std::nullopt;
    const std::uint64_t oid = dead_.front();
    dead_.pop_front();
    dead_set_.erase(oid);
    return oid;
}

bool HeapSpace::PurgesWhole(std::uint64_t oid) {
    std::lock_guard<std::mutex> lock(mu_);
    return relations_[oid].purges++ % kWholePurgeEvery == 0;
}

void HeapSpace::NoteDead(std::uint64_t oid, std::uint64_t key) {
    std::lock_guard<std::mutex> lock(mu_);
    if (dead_set_.insert(oid).second) dead_.push_back(oid);
    if (dead_keys_.size() < kMaxDeadKeys) dead_keys_.push_back(DeadKey{oid, key});
}

std::vector<HeapSpace::DeadRun> HeapSpace::TakeDeadRuns() {
    if (++dead_key_ticks_ >= kDeadKeyTurn) {
        dead_key_ticks_ = 0;
        // Taken out alone under the mutex, which every core's placement and
        // `DELETE` take; the grouping below is the driver's own.
        std::vector<DeadKey> noted;
        {
            std::lock_guard<std::mutex> lock(mu_);
            noted.swap(dead_keys_);
        }
        // The aged keys' runs first, then this turn's keys aged for the next.
        std::vector<DeadKey> rest;
        for (std::size_t i = 0; i < aged_dead_keys_.size();) {
            const std::size_t last = i + dead_run_ - 1;
            const DeadKey& first = aged_dead_keys_[i];
            if (last >= aged_dead_keys_.size() || aged_dead_keys_[last].oid != first.oid ||
                aged_dead_keys_[last].key - first.key >= kDeadRunSpan) {
                rest.push_back(aged_dead_keys_[i++]);
                continue;
            }
            DeadRun run{first.oid, {}};
            for (; i <= last; ++i) run.keys.push_back(aged_dead_keys_[i].key);
            dead_runs_.push_back(std::move(run));
        }
        // Full of keys that make no run, or runs the ticks do not keep up
        // with: dropped whole, the release's to take.
        if (rest.size() + noted.size() > kMaxDeadKeys) rest.clear();
        if (dead_runs_.size() * dead_run_ > kMaxDeadKeys) dead_runs_.clear();
        rest.insert(rest.end(), noted.begin(), noted.end());
        std::ranges::sort(rest);
        rest.erase(std::ranges::unique(rest).begin(), rest.end());
        aged_dead_keys_ = std::move(rest);
    }
    std::vector<DeadRun> out;
    while (!dead_runs_.empty() && out.size() < kDeadRunsATick) {
        out.push_back(std::move(dead_runs_.front()));
        dead_runs_.pop_front();
    }
    return out;
}

HeapSpace::Window HeapSpace::EnterWindow(std::uint64_t oid, std::uint64_t lo) {
    std::lock_guard<std::mutex> lock(mu_);
    Relation& rel = relations_[oid];
    rel.windowed = true;
    auto head = rel.dead_heads.upper_bound(lo);
    if (head == rel.dead_heads.begin() || (--head)->second <= lo) return {lo, rel.inserts};
    return {head->second, rel.inserts};
}

void HeapSpace::PassDead(std::uint64_t oid, std::uint64_t lo, std::uint64_t to,
                         std::uint64_t inserts) {
    if (to <= lo) return;
    std::lock_guard<std::mutex> lock(mu_);
    auto at = relations_.find(oid);
    if (at == relations_.end()) return;
    Relation& rel = at->second;
    if (!rel.windowed || rel.inserts - inserts > rel.recent.size()) return;
    for (std::uint64_t n = inserts; n < rel.inserts; ++n) {
        const std::uint64_t key = rel.recent[n % rel.recent.size()];
        if (key >= lo && key < to) return;
    }
    if (rel.dead_heads.size() >= kMaxDeadHeads) rel.dead_heads.clear();
    // One range out of this one and every one it meets.
    auto next = rel.dead_heads.upper_bound(lo);
    if (next != rel.dead_heads.begin() && std::prev(next)->second >= lo) {
        --next;
        lo = next->first;
    }
    while (next != rel.dead_heads.end() && next->first <= to) {
        to = std::max(to, next->second);
        next = rel.dead_heads.erase(next);
    }
    rel.dead_heads.emplace_hint(next, lo, to);
}

void HeapSpace::NoteInserted(std::uint64_t oid, std::uint64_t key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto at = relations_.find(oid);
    if (at == relations_.end() || !at->second.windowed) return;
    Relation& rel = at->second;
    rel.recent[rel.inserts++ % rel.recent.size()] = key;
    auto head = rel.dead_heads.upper_bound(key);
    if (head == rel.dead_heads.begin() || (--head)->second <= key) return;
    if (head->first == key) {
        rel.dead_heads.erase(head);
    } else {
        head->second = key;
    }
}

void HeapSpace::Forget(std::uint64_t oid) {
    std::lock_guard<std::mutex> lock(mu_);
    relations_.erase(oid);
    if (dead_set_.erase(oid) != 0) dead_.erase(std::find(dead_.begin(), dead_.end(), oid));
}

// ---- Reads ----------------------------------------------------------------

namespace {

// A page of this heap, or `Corruption`: a rowid that names another page
// type or another relation's page is damage, never a miss.
Status RequireDataPage(std::span<const std::byte, kPageSize> page, PageId id,
                       const catalog::TableAccess& access) {
    const storage::PageHeaderFields header = storage::ReadPageHeader(page);
    if (header.page_type != static_cast<std::uint8_t>(PageType::kHeapData) ||
        header.owner_oid != access.oid) {
        return Status::Corruption("page " + std::to_string(id) + " (type " +
                                  std::to_string(header.page_type) + ", owner " +
                                  std::to_string(header.owner_oid) +
                                  ") is not a data page of heap oid " +
                                  std::to_string(access.oid));
    }
    return Status::OK();
}

}  // namespace

const catalog::TableAccess::IndexRef* KeystoneIndexOf(const catalog::TableAccess& access) {
    for (const catalog::TableAccess::IndexRef& ix : access.indexes) {
        if (ix.keystone) return &ix;
    }
    return nullptr;
}

StatusOr<btree::Location> FetchHeapRow(storage::PageStore& store,
                                       const catalog::TableAccess& access, std::uint64_t rowid,
                                       std::uint64_t tuple_key, storage::PageAccess mode) {
    const heap::Rowid at = heap::DecodeRowid(rowid);
    auto ref = store.Fetch(at.page_id, mode);
    if (!ref.ok()) return ref.status();
    // **A rowid naming a page that is not this heap's is a dangling entry**,
    // a miss as an entry naming no row is (IX1): a crash can keep an index
    // entry whose growth's page redo never created, and the page id is then
    // another relation's. Answered `Corruption` it would refuse every probe
    // and every judge that could remove it.
    if (Status s = RequireDataPage(ref.value().bytes(), at.page_id, access); !s.ok()) {
        return Status::NotFound(s.message());
    }
    heap::PageView page(ref.value().bytes());
    auto tuple = page.ReadTuple(at.slot);
    if (!tuple.ok()) {
        if (tuple.status().code() == StatusCode::kNotFound) {
            return Status::NotFound("rowid " + std::to_string(rowid) + " holds no tuple");
        }
        return tuple.status();
    }
    auto id = kds::KeystoneIdOfPayload(tuple.value().payload);
    if (!id.ok()) return id.status();
    if (id.value() != tuple_key) {
        return Status::NotFound("rowid " + std::to_string(rowid) + " holds Keystone " +
                                std::to_string(id.value()) + ", not " +
                                std::to_string(tuple_key));
    }
    return btree::Location{at.page_id, at.slot, std::move(ref.value())};
}

StatusOr<RowAt> ReadRowAt(storage::PageStore& store, const catalog::TableAccess& access,
                          std::uint64_t rowid, const txn::ReadView& view,
                          const txn::TransactionManager* txns, storage::PageRef& page) {
    const heap::Rowid at = heap::DecodeRowid(rowid);
    if (!page.valid() || page.page_id() != at.page_id) {
        page.Release();  // one page at a time
        auto ref = store.GetForRead(at.page_id);
        if (!ref.ok()) return ref.status();
        page = std::move(ref.value());
    }
    if (!RequireDataPage(page.bytes(), at.page_id, access).ok()) return RowAt::kRow;
    auto tuple = heap::PageView(page.bytes()).ReadTuple(at.slot);
    if (!tuple.ok()) {
        if (tuple.status().code() == StatusCode::kNotFound) return RowAt::kNever;
        return tuple.status();
    }
    if (txn::Classify(view, tuple.value()) != txn::Visibility::kNoVersion) return RowAt::kRow;
    return tuple.value().deleted && txns != nullptr &&
                   DeleterRetirable(*txns, tuple.value().trx_id)
               ? RowAt::kNever
               : RowAt::kNone;
}

namespace {

// A Keystone id as the Keystone index's key: the leading `key_width` bytes
// of `entry`, the rest left as the caller padded it.
Status EncodeKeystoneKey(const catalog::TableAccess& access, const index::IndexLayout& layout,
                         std::uint64_t tuple_key, std::span<std::byte> entry) {
    parser::AstValue value;
    value.type = parser::ValueType::kInt;
    value.int_val = static_cast<std::int64_t>(tuple_key);
    return EncodeIndexKeyColumn(access.schema.columns.front(), value,
                                entry.first(layout.key_width));
}

}  // namespace

StatusOr<std::pair<std::vector<std::byte>, std::vector<std::byte>>> KeystoneIndexBounds(
    const catalog::TableAccess& access, const catalog::TableAccess::IndexRef& ix,
    std::uint64_t lo, std::uint64_t hi) {
    // The tail past the key - the Keystone word, the rowid - is padded as
    // an `IndexProbe`'s bounds are: 0x00 below, 0xFF above.
    const index::IndexLayout layout = IndexLayoutOf(ix);
    std::vector<std::byte> low(layout.sort_key_width(), std::byte{0x00});
    std::vector<std::byte> high(layout.sort_key_width(), std::byte{0xFF});
    if (Status s = EncodeKeystoneKey(access, layout, lo, low); !s.ok()) return s;
    if (Status s = EncodeKeystoneKey(access, layout, hi - 1, high); !s.ok()) return s;
    return std::make_pair(std::move(low), std::move(high));
}

StatusOr<std::vector<std::uint64_t>> KeystoneRowids(storage::PageStore& store,
                                                    const catalog::TableAccess& access,
                                                    std::uint64_t tuple_key) {
    const catalog::TableAccess::IndexRef* ix = KeystoneIndexOf(access);
    if (ix == nullptr) {
        return Status::Corruption("heap oid " + std::to_string(access.oid) +
                                  " has no Keystone index");
    }
    const index::IndexLayout layout = IndexLayoutOf(*ix);
    std::vector<std::byte> low(layout.sort_key_width(), std::byte{0});
    if (Status s = EncodeKeystoneKey(access, layout, tuple_key, low); !s.ok()) return s;
    std::vector<std::uint64_t> rowids;
    Status walked = index::IndexVisitAtOrAbove(
        store, ix->root_page_id, layout, low,
        [&](PageId, index::IndexLeafView& leaf,
            std::uint16_t at) -> StatusOr<storage::VisitControl> {
            auto entry = leaf.Entry(at);
            if (!entry.ok()) return entry.status();
            if (std::memcmp(entry.value().data(), low.data(), layout.key_width) != 0) {
                return storage::VisitControl::kStop;
            }
            rowids.push_back(index::GetIndexRowid(layout, entry.value()));
            return storage::VisitControl::kContinue;
        });
    if (!walked.ok()) return walked;
    return rowids;
}

StatusOr<btree::Location> LocateRow(storage::PageStore& store,
                                    const catalog::TableAccess& access, std::uint64_t tuple_key,
                                    storage::PageAccess mode) {
    // With the anchor: a rollback finds its rows here and has no statement to
    // re-run, so a root that grew under it may not end as a refusal.
    if (!access.heap()) {
        return btree::BtreeLookup(store, access.desc_page_id, tuple_key, mode,
                                  access.anchor_page_id);
    }
    if (access.rowid_hints == nullptr) {
        access.rowid_hints = std::make_shared<heap::RowidHints>();
    } else if (auto hint = access.rowid_hints->Find(tuple_key); hint.has_value()) {
        // Anything but the undeleted row is the index's to say.
        // `[quiet-wrong]` otherwise: a deleted tuple the slot release took
        // the entries of keeps its key in its slot until the slot is retired,
        // and the key's next row can stand elsewhere by then.
        auto row = FetchHeapRow(store, access, *hint, tuple_key, mode);
        if (row.ok()) {
            const btree::Location& at = row.value();
            auto tuple = heap::PageView(at.leaf.bytes()).ReadTuple(at.slot);
            if (tuple.ok() && !tuple.value().deleted) return row;
        }
    }
    // Collected before any data page is fetched, so no data page is taken
    // under an index leaf's span.
    auto rowids = KeystoneRowids(store, access, tuple_key);
    if (!rowids.ok()) return rowids.status();
    for (std::uint64_t rowid : rowids.value()) {
        auto row = FetchHeapRow(store, access, rowid, tuple_key, mode);
        if (row.ok()) access.rowid_hints->Set(tuple_key, rowid);
        if (row.ok() || row.status().code() != StatusCode::kNotFound) return row;
    }
    return Status::NotFound("no row keyed " + std::to_string(tuple_key));
}

// ---- Placement ------------------------------------------------------------

namespace {

// The row on `page`, held exclusive as `ref`: a free slot of the page first,
// where `may_have_free` says one can be there unlisted, then the page's free
// space. nullopt when neither holds it or the page's
// `min_key` is above the row's Keystone (invariant 3).
StatusOr<std::optional<HeapPlacement>> PlaceOn(storage::PageRef& ref, PageId id,
                                               bool may_have_free, std::uint64_t tuple_key,
                                               std::span<const std::byte> payload,
                                               std::uint64_t trx_id) {
    heap::PageView page(ref.bytes());
    if (page.min_key() > tuple_key) return std::optional<HeapPlacement>{};
    HeapPlacement out;
    const std::optional<std::uint16_t> free =
        may_have_free ? page.FindFreeSlot(payload.size()) : std::nullopt;
    if (free.has_value()) {
        if (Status s = page.ReuseSlot(*free, payload, trx_id, /*undo_ptr=*/0); !s.ok()) return s;
        out.placed.slot = *free;
        out.reused = true;
    } else {
        auto slot = page.InsertTuple(payload, trx_id);
        if (!slot.ok()) {
            if (slot.status().code() == StatusCode::kOutOfSpace) {
                return std::optional<HeapPlacement>{};
            }
            return slot.status();
        }
        out.placed.slot = slot.value();
    }
    out.placed.page_id = id;
    out.placed.held.push_back(std::move(ref));
    return std::optional<HeapPlacement>{std::move(out)};
}

}  // namespace

StatusOr<HeapPlacement> HeapInsert(storage::PageStore& store, const catalog::TableAccess& access,
                                   HeapSpace& space, std::uint32_t core, std::uint64_t tuple_key,
                                   std::span<const std::byte> payload, std::uint64_t trx_id) {
    if (!access.heap()) {
        return Status::InvalidArgument("relation oid " + std::to_string(access.oid) +
                                       " is not a heap");
    }
    if (Status s = kds::RequirePayloadCarries(payload, tuple_key); !s.ok()) return s;

    // A page by its id, exclusive, checked to be this heap's.
    const auto fetch = [&](PageId id) -> StatusOr<storage::PageRef> {
        auto ref = store.Get(id);
        if (!ref.ok()) return ref.status();
        if (Status s = RequireDataPage(ref.value().bytes(), id, access); !s.ok()) return s;
        return ref;
    };

    // 1. A slot the slot release freed. A page an older build opened can
    // refuse the key: its hint is dropped, as one no longer free is, and the
    // next release finds the slot again.
    while (const std::optional<heap::Rowid> hint = space.TakeFree(access.oid)) {
        auto ref = fetch(hint->page_id);
        if (!ref.ok()) return ref.status();
        heap::PageView page(ref.value().bytes());
        if (page.min_key() > tuple_key) continue;
        Status reused = page.ReuseSlot(hint->slot, payload, trx_id, /*undo_ptr=*/0);
        if (reused.code() == StatusCode::kInvalidArgument) continue;  // taken already
        if (!reused.ok()) return reused;
        HeapPlacement out;
        out.placed.page_id = hint->page_id;
        out.placed.slot = hint->slot;
        out.placed.held.push_back(std::move(ref.value()));
        out.reused = true;
        return out;
    }

    // 2. The page this core fills, then the head. The last one that was
    // full is where a new page links on, so one core's rows are walked in
    // the order it wrote them; no order is promised (DN-D4).
    const HeapSpace::Filling filling = space.FillingOf(access.oid, core);
    PageId link_after = access.desc_page_id;
    for (PageId id : {filling.current, access.desc_page_id}) {
        if (id == kInvalidPageId) continue;
        auto ref = fetch(id);
        if (!ref.ok()) return ref.status();
        const bool admits = heap::PageView(ref.value().bytes()).min_key() <= tuple_key;
        // A filling page was created empty by this process, and the slot
        // release lists every slot it frees (`TakeFree` above), so its slots
        // are not searched: that pass grew with every row on the page.
        auto on = PlaceOn(ref.value(), id, /*may_have_free=*/id != filling.current, tuple_key,
                          payload, trx_id);
        if (!on.ok()) return on.status();
        if (on.value().has_value()) return std::move(*on.value());
        if (admits && id == filling.current) {
            link_after = id;
            break;
        }
        if (id == access.desc_page_id) break;
    }

    // 3. A growth: the row goes on the empty page linked after the full one,
    // and a new empty page is linked after that. New pages first - nothing
    // else can reach them - then the page that links to them.
    const auto create = [&]() -> StatusOr<std::pair<PageId, storage::PageRef>> {
        auto created = store.CreateNew();
        if (!created.ok()) return created.status();
        auto formatted = heap::PageView::CreateEmptyAs(
            created.value().second.bytes(), heap::kHeapPageMinKey, PageType::kHeapData, access.oid);
        if (!formatted.ok()) return formatted.status();
        return std::move(created.value());
    };
    const auto place = [&](PageId id, storage::PageRef ref, PageId empty,
                           storage::PageRef empty_ref) -> StatusOr<HeapPlacement> {
        heap::PageView view(ref.bytes());
        auto slot = view.InsertTuple(payload, trx_id);
        if (!slot.ok()) return slot.status();
        heap::PageView(empty_ref.bytes()).set_next_page_id(view.next_page_id());
        view.set_next_page_id(empty);
        space.SetFilling(access.oid, core, {id, empty});
        HeapPlacement out;
        out.placed.page_id = id;
        out.placed.slot = slot.value();
        out.placed.Record(id);
        out.placed.Record(empty);
        out.placed.held.push_back(std::move(ref));
        out.placed.held.push_back(std::move(empty_ref));
        return out;
    };

    auto empty = create();
    if (!empty.ok()) return empty.status();
    if (link_after == filling.current && filling.next != kInvalidPageId) {
        auto ref = fetch(filling.next);
        if (!ref.ok()) return ref.status();
        return place(filling.next, std::move(ref.value()), empty.value().first,
                     std::move(empty.value().second));
    }

    auto first = create();
    if (!first.ok()) return first.status();
    auto prev = fetch(link_after);
    if (!prev.ok()) return prev.status();
    heap::PageView prev_view(prev.value().bytes());
    const PageId first_id = first.value().first;
    heap::PageView(first.value().second.bytes()).set_next_page_id(prev_view.next_page_id());
    auto out = place(first_id, std::move(first.value().second), empty.value().first,
                     std::move(empty.value().second));
    if (!out.ok()) return out.status();
    prev_view.set_next_page_id(first_id);
    out.value().placed.Record(link_after);
    out.value().placed.held.push_back(std::move(prev.value()));
    return out;
}

}  // namespace kds::exec
