#include "sim/oracle.hpp"

#include <charconv>

#include "kds/storage/keystone.hpp"

namespace kds::sim {

namespace {

// The id prefix of a rendered "<id>,<v>,<name>" row.
std::uint64_t IdOf(std::string_view rendered) {
    std::uint64_t id = 0;
    std::from_chars(rendered.data(), rendered.data() + rendered.size(), id);
    return id;
}

}  // namespace

std::size_t Oracle::ApplyUpdate(const std::string& table, const Predicate& where,
                                const Assignment& set) {
    auto t = Live().find(table);
    if (t == Live().end()) return 0;

    std::size_t updated = 0;
    const auto assign = [&](std::uint64_t id, OracleRow& row) {
        if (set.set_name) {
            row.name = set.name;
        } else {
            row.v = set.v;
        }
        Touch(table, id);
        ++updated;
    };

    if (where.by_tuple_key) {
        auto row = t->second.find(where.key);
        if (row != t->second.end()) assign(row->first, row->second);
        return updated;
    }
    for (auto& [id, row] : t->second) {
        if (row.v == where.v) assign(id, row);
    }
    return updated;
}

std::size_t Oracle::ApplyDelete(const std::string& table, const Predicate& where) {
    auto t = Live().find(table);
    if (t == Live().end()) return 0;

    if (where.by_tuple_key) {
        auto row = t->second.find(where.key);
        if (row == t->second.end()) return 0;
        Touch(table, where.key);
        t->second.erase(row);
        return 1;
    }

    std::size_t deleted = 0;
    for (auto it = t->second.begin(); it != t->second.end();) {
        if (it->second.v != where.v) {
            ++it;
            continue;
        }
        Touch(table, it->first);
        it = t->second.erase(it);
        ++deleted;
    }
    return deleted;
}

std::vector<std::uint64_t> Oracle::Matching(const std::string& table,
                                            const Predicate& where) const {
    std::vector<std::uint64_t> out;
    auto t = Live().find(table);
    if (t == Live().end()) return out;
    if (where.by_tuple_key) {
        if (t->second.count(where.key) != 0) out.push_back(where.key);
        return out;
    }
    for (const auto& [id, row] : t->second) {
        if (row.v == where.v) out.push_back(id);
    }
    return out;
}

Oracle::NamedOutcome Oracle::Named(const std::string& table, std::uint64_t key) const {
    // The engine's own ceiling (BK-R8), not a copy of it.
    if (key == 0 || key > kMaxKeystoneId) return NamedOutcome::kExhausted;
    const auto holds = [&](const std::map<std::string, std::set<std::uint64_t>>& keys) {
        const auto it = keys.find(table);
        return it != keys.end() && it->second.count(key) != 0;
    };
    // The key's own fate is unknown: its row may be live or not.
    if (IsUnchecked(table, key)) return NamedOutcome::kEither;
    // A duplicate is a live row and nothing else (KEY-AA-001-S2): a key a
    // committed tuple once carried and a delete has since freed is placed.
    const auto live = Live().find(table);
    if (live != Live().end() && live->second.count(key) != 0) return NamedOutcome::kDuplicate;
    // An errored INSERT may hold an id the engine never named - which may be
    // this one (`Ignorable`'s rule).
    if (indeterminate_.count(table) != 0 && !holds(issued_)) return NamedOutcome::kEither;
    // A key the open transaction deleted itself: placed on a btree, refused
    // on a heap (the tombstone is retired only once its deleter has decided),
    // and the oracle does not carry a relation's form. The generator names
    // only fresh keys inside a transaction, so this arm is not drawn.
    if (in_txn_ && holds(touched_)) return NamedOutcome::kEither;
    return NamedOutcome::kPlaced;
}

// The keys of `[lo, hi]` a committed tuple bound and no live row carries -
// what a purge of the window frees - and, with `unknown`, the ones whose
// fate is not known either, which a purge may also have freed.
std::vector<std::uint64_t> Oracle::MaybeFreed(const std::string& table, std::uint64_t lo,
                                              std::uint64_t hi, bool unknown) const {
    std::vector<std::uint64_t> keys;
    const auto bound = consumed_.find(table);
    if (bound == consumed_.end()) return keys;
    const auto live = tables_.find(table);
    for (auto it = bound->second.lower_bound(lo); it != bound->second.end() && *it <= hi; ++it) {
        const bool is_live = live != tables_.end() && live->second.count(*it) != 0;
        if (!is_live || (unknown && IsUnchecked(table, *it))) keys.push_back(*it);
    }
    return keys;
}

Oracle::PurgeExpect Oracle::ExpectPurge(const std::string& table, std::uint64_t lo,
                                        std::uint64_t hi) const {
    PurgeExpect expect;
    const auto unchecked = unchecked_.find(table);
    if (indeterminate_.count(table) != 0 ||
        (unchecked != unchecked_.end() &&
         unchecked->second.lower_bound(lo) != unchecked->second.upper_bound(hi))) {
        expect.checkable = false;
    }
    const auto live = tables_.find(table);
    if (lo == hi && live != tables_.end() && live->second.count(lo) != 0) {
        expect.live = true;
        return expect;
    }
    expect.keys = MaybeFreed(table, lo, hi, /*unknown=*/false);
    return expect;
}

void Oracle::NotePurgeUnknown(const std::string& table, std::uint64_t lo, std::uint64_t hi) {
    // Moved, not copied: a key still in `consumed_` would read as a sure
    // duplicate to `Named`, which asks it first.
    for (const std::uint64_t key : MaybeFreed(table, lo, hi, /*unknown=*/true)) {
        unchecked_[table].insert(key);
        consumed_[table].erase(key);
    }
}

bool Oracle::IsUnchecked(const std::string& table, std::uint64_t id) const {
    const auto it = unchecked_.find(table);
    return it != unchecked_.end() && it->second.count(id) != 0;
}

bool Oracle::CountCheckable(const std::string& table, const Predicate& where) const {
    if (!has_unknowns(table)) return true;
    if (!where.by_tuple_key) return false;
    // A tuple key predicate names exactly one row, so the only unknown that can
    // change its count is that row's own. An outstanding errored INSERT
    // matters only if *this* id is one the engine never named — an id it
    // did name is the oracle's to assert on whatever else is unknown here.
    if (IsUnchecked(table, where.key)) return false;
    if (indeterminate_.count(table) == 0) return true;
    const auto it = issued_.find(table);
    return it != issued_.end() && it->second.count(where.key) != 0;
}

bool Oracle::Ignorable(const std::string& table, std::string_view rendered) const {
    const std::uint64_t id = IdOf(rendered);
    if (IsUnchecked(table, id)) return true;
    if (indeterminate_.count(table) == 0) return false;
    // An errored INSERT is outstanding here, so a row the engine never
    // named an id for may exist. One it *did* name stays fully checkable —
    // an insert that failed cannot make an acknowledged row anyone's
    // else's business, whatever it now contains.
    const auto it = issued_.find(table);
    return it == issued_.end() || it->second.count(id) == 0;
}

std::vector<std::string> Oracle::ExpectTupleKey(const std::string& table, std::uint64_t key) const {
    std::vector<std::string> out;
    auto t = Live().find(table);
    if (t == Live().end()) return out;
    auto row = t->second.find(key);
    if (row != t->second.end() && !IsUnchecked(table, key)) {
        out.push_back(Render(row->first, row->second));
    }
    return out;
}

std::vector<std::string> Oracle::ExpectRange(const std::string& table, std::uint64_t lo,
                                             std::uint64_t hi) const {
    std::vector<std::string> out;
    auto t = Live().find(table);
    if (t == Live().end()) return out;
    for (auto it = t->second.lower_bound(lo); it != t->second.end() && it->first <= hi; ++it) {
        if (IsUnchecked(table, it->first)) continue;
        out.push_back(Render(it->first, it->second));
    }
    return out;
}

std::vector<std::string> Oracle::ExpectFilter(const std::string& table, std::int64_t v) const {
    std::vector<std::string> out;
    auto t = Live().find(table);
    if (t == Live().end()) return out;
    for (const auto& [id, row] : t->second) {
        if (row.v == v && !IsUnchecked(table, id)) out.push_back(Render(id, row));
    }
    return out;
}

std::vector<std::string> Oracle::ExpectAll(const std::string& table) const {
    std::vector<std::string> out;
    auto t = tables_.find(table);
    if (t == tables_.end()) return out;
    out.reserve(t->second.size());
    for (const auto& [id, row] : t->second) {
        if (IsUnchecked(table, id)) continue;
        out.push_back(Render(id, row));
    }
    return out;
}

}  // namespace kds::sim
