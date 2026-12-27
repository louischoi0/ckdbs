#include "kds/catalog/catalog_cache.hpp"

#include <algorithm>
#include <atomic>
#include <utility>

// Concurrency: core-local, no internal synchronization (rules.md #3). See
// catalog_cache.hpp for what may be cached and why, and for the reason the
// id sequence is not among it.

namespace kds::catalog {

const Oid* CatalogCache::FindOidByName(Oid namespace_oid, std::string_view name) noexcept {
    const auto names = name_to_oid_.find(namespace_oid);
    if (names == name_to_oid_.end()) {
        ++stats_.misses;
        return nullptr;
    }
    auto it = names->second.find(name);
    if (it == names->second.end()) {
        ++stats_.misses;
        return nullptr;
    }
    ++stats_.hits;
    return &it->second;
}

void CatalogCache::PutOidByName(Oid namespace_oid, std::string_view name, Oid oid) {
    // try_emplace, not insert_or_assign: an entry already present must keep
    // its address and value, because a caller may be holding the pointer
    // FindOidByName() handed out.
    auto [it, inserted] = name_to_oid_[namespace_oid].try_emplace(std::string(name), oid);
    (void)it;
    if (inserted) ++stats_.fills;
}

const Oid* CatalogCache::FindNamespaceOid(std::string_view name) noexcept {
    const auto it = namespace_oids_.find(name);
    if (it == namespace_oids_.end()) {
        ++stats_.misses;
        return nullptr;
    }
    ++stats_.hits;
    return &it->second;
}

void CatalogCache::PutNamespaceOid(std::string_view name, Oid oid) {
    if (namespace_oids_.try_emplace(std::string(name), oid).second) ++stats_.fills;
}

const TableAccess* CatalogCache::FindTableAccess(Oid oid) noexcept {
    auto it = table_access_.find(oid);
    if (it == table_access_.end()) {
        ++stats_.misses;
        return nullptr;
    }
    ++stats_.hits;
    return &it->second;
}

const TableAccess* CatalogCache::PutTableAccess(TableAccess access) {
    // `TableAccess::fill`. Every core's cache draws from one counter;
    // relaxed, since the number orders nothing.
    static std::atomic<std::uint64_t> fills{0};
    access.fill = fills.fetch_add(1, std::memory_order_relaxed) + 1;
    const Oid oid = access.oid;
    auto [it, inserted] = table_access_.try_emplace(oid, std::move(access));
    if (inserted) ++stats_.fills;
    return &it->second;
}

const std::vector<SysTypeRow>* CatalogCache::FindTypes() noexcept {
    if (!types_.has_value()) {
        ++stats_.misses;
        return nullptr;
    }
    ++stats_.hits;
    return &*types_;
}

const std::vector<SysTypeRow>* CatalogCache::PutTypes(std::vector<SysTypeRow> types) {
    if (!types_.has_value()) {
        types_ = std::move(types);
        ++stats_.fills;
    }
    return &*types_;
}

void CatalogCache::InvalidateTypes() noexcept {
    if (!types_.has_value()) return;
    types_.reset();
    ++stats_.invalidations;
}

const std::vector<SysObjectRow>* CatalogCache::FindTableList() noexcept {
    if (!table_list_.has_value()) {
        ++stats_.misses;
        return nullptr;
    }
    ++stats_.hits;
    return &*table_list_;
}

const std::vector<SysObjectRow>* CatalogCache::PutTableList(std::vector<SysObjectRow> tables) {
    if (!table_list_.has_value()) {
        table_list_ = std::move(tables);
        ++stats_.fills;
    }
    return &*table_list_;
}

const PatternAccess* CatalogCache::FindPattern(std::uint64_t fetch_id,
                                               const stats::StatementBinding& binding) noexcept {
    // Served from memory either way: asked only of a filled map, which is
    // complete, so an absence scanned nothing and is not one of `misses`.
    ++stats_.hits;
    const auto [first, last] = patterns_.equal_range(fetch_id);
    for (auto it = first; it != last; ++it) {
        if (it->second.binding == binding) return &it->second;
    }
    return nullptr;
}

const PatternAccess* CatalogCache::FindPatternRow(std::uint64_t fetch_id, Oid row) noexcept {
    ++stats_.hits;
    const auto [first, last] = patterns_.equal_range(fetch_id);
    for (auto it = first; it != last; ++it) {
        if (it->second.oid == row) return &it->second;
    }
    return nullptr;
}

void CatalogCache::FillOptedPatterns(std::vector<PatternAccess> opted) {
    if (patterns_filled_) return;
    for (PatternAccess& access : opted) {
        const std::uint64_t key = access.fetch_id;
        patterns_.emplace(key, std::move(access));
    }
    patterns_filled_ = true;
    ++stats_.pattern_fills;
}

void CatalogCache::UpdateIndexRoot(Oid rel_oid, Oid index_oid, PageId root) noexcept {
    auto it = table_access_.find(rel_oid);
    if (it == table_access_.end()) return;
    for (TableAccess::IndexRef& ix : it->second.indexes) {
        if (ix.index_oid != index_oid) continue;
        ix.root_page_id = root;
        return;
    }
}

void CatalogCache::UpdateDescPage(Oid rel_oid, PageId root) noexcept {
    auto it = table_access_.find(rel_oid);
    if (it == table_access_.end()) return;
    it->second.desc_page_id = root;
}

std::uint64_t CatalogCache::Pin() {
    if (!pins_.empty() && pins_.back().generation == generation_) {
        ++pins_.back().count;
    } else {
        pins_.push_back(Pins{generation_, 1});
    }
    return generation_;
}

const CatalogCache::ViewNames* CatalogCache::FindViewNames() noexcept {
    if (!view_names_.has_value()) {
        ++stats_.misses;
        return nullptr;
    }
    ++stats_.hits;
    return &*view_names_;
}

const CatalogCache::ViewNames* CatalogCache::PutViewNames(ViewNames names) {
    if (!view_names_.has_value()) {
        view_names_ = std::move(names);
        ++stats_.fills;
    }
    return &*view_names_;
}

const ViewDef* CatalogCache::FindViewDef(Oid oid) noexcept {
    auto it = view_defs_.find(oid);
    if (it == view_defs_.end()) {
        ++stats_.misses;
        return nullptr;
    }
    ++stats_.hits;
    return &it->second;
}

void CatalogCache::PutViewDef(ViewDef def) {
    const Oid oid = def.oid;
    if (view_defs_.try_emplace(oid, std::move(def)).second) ++stats_.fills;
}

void CatalogCache::Unpin(std::uint64_t generation) noexcept {
    const auto pin = std::find_if(pins_.begin(), pins_.end(),
                                  [generation](const Pins& p) { return p.generation == generation; });
    if (pin == pins_.end() || --pin->count != 0) return;
    pins_.erase(pin);
    // Its retired maps, if an `Invalidate` retired them, go with the last
    // walk that bound them.
    const auto retired =
        std::find_if(graveyard_.begin(), graveyard_.end(),
                     [generation](const Generation& g) { return g.generation == generation; });
    if (retired != graveyard_.end()) graveyard_.erase(retired);
}

void CatalogCache::Invalidate() noexcept {
    // types_ is deliberately kept: sys.types is written only by Bootstrap()
    // (see catalog_cache.hpp's table of what is cacheable).
    if (!pins_.empty() && pins_.back().generation == generation_) {
        // A walk between slices holds pointers into these (BA-S15): retire
        // them whole, element addresses intact, instead of freeing them.
        graveyard_.push_back(Generation{generation_, std::move(table_access_),
                                        std::move(name_to_oid_), std::move(table_list_),
                                        std::move(patterns_)});
    }
    ++generation_;
    table_access_.clear();
    name_to_oid_.clear();
    namespace_oids_.clear();
    table_list_.reset();
    view_names_.reset();
    view_defs_.clear();
    patterns_.clear();
    patterns_filled_ = false;
    ++stats_.invalidations;
}

}  // namespace kds::catalog
