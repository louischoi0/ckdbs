#include "kds/exec/assertion_check.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>

#include "kds/exec/assertion_violation.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/wal/manager.hpp"
#include "kds/wal/payload.hpp"

namespace kds::exec {
namespace {

using storage::cabin::BoundCabinEntry;
using storage::cabin::BoundCabinPage;
using storage::cabin::kEntryDeparture;
using storage::cabin::kEntryHintValid;
using storage::cabin::kEntryReserved;

// Schema position -> the caller's value. INSERT statements carry columns
// after the tuple key (first_col_pos 1); UPDATE/DELETE hand the decoded row
// (first_col_pos 0) - the same convention NoteCabinWrite and MaintainIndexes
// take, for the same reason.
//
// **A position the caller does not carry is refused, never read outside the
// span.** An INSERT's values hold no tuple key, so position 0 under
// first_col_pos 1 has no value here; read unguarded it wrapped to an index
// before the span and keyed the row on bytes that were not its own. CREATE
// ASSERTION and the mount's revive both refuse a tuple-key GROUP BY or SUM
// column (`assertion_catalog.cpp`), so no adopted assertion reaches this, and
// one that does is a broken invariant: the row's write refused, never
// admitted under a key that is not the row's.
StatusOr<const parser::AstValue*> ValueAt(const LiveAssertion& a,
                                          std::span<const parser::AstValue> values,
                                          std::size_t first_col_pos, std::uint16_t schema_pos) {
    if (schema_pos >= first_col_pos && schema_pos - first_col_pos < values.size()) {
        return &values[schema_pos - first_col_pos];
    }
    return Status::Corruption("assertion \"" + a.name + "\" reads schema position " +
                              std::to_string(schema_pos) + ", which a row carrying " +
                              std::to_string(values.size()) + " values from position " +
                              std::to_string(first_col_pos) + " does not hold");
}

// **Coerced first, and this is load-bearing.** An INSERT hands the values as
// written - a `date` or `timestamp` as a string, a `decimal` as text - while
// the build's backfill and the DELETE/UPDATE paths hand decoded rows, and
// `EncodeGroupKey` tags each kind apart. Left alone, one stored value had two
// keys: the backfilled count was never met by a later insert, and a delete
// departed from a group no insert had used. Through the codec's one coercion
// (`NoteCabinWrite` does the same for Cabins), so every path keys on the
// decoded kind. A value that does not coerce refuses the row before this
// assertion holds or reserves anything under a key no stored row could have
// (but for what only an UPDATE's encode refuses, `known-gaps.md` KG-544); an
// UPDATE's earlier assertions are unwound by the statement's abort.
StatusOr<std::string> KeyFor(const LiveAssertion& a, std::span<const parser::AstValue> values,
                             std::size_t first_col_pos,
                             std::span<const catalog::SysColumnRow> columns = {}) {
    std::vector<parser::AstValue> group(a.group_cols.size());
    for (std::size_t i = 0; i < a.group_cols.size(); ++i) {
        const auto value = ValueAt(a, values, first_col_pos, a.group_cols[i]);
        if (!value.ok()) return value.status();
        group[i] = *value.value();
        const catalog::SysColumnRow& column =
            a.group_cols[i] < columns.size() ? columns[a.group_cols[i]] : a.group_columns[i];
        if (Status s = CoerceLiteralToColumn(column, group[i]); !s.ok()) {
            return s.WithContext("assertion \"" + a.name + "\" group column '" +
                                 a.group_col_names[i] + "'");
        }
    }
    return EncodeGroupKey(group);
}

StatusOr<std::int64_t> ContributionOf(const LiveAssertion& a,
                                      std::span<const parser::AstValue> values,
                                      std::size_t first_col_pos) {
    // `sum_col` names a column only for a SUM assertion, so the value is
    // read only then. What it contributes - including that a NULL
    // contributes nothing - is bound_cabin.hpp's one rule, which CREATE
    // ASSERTION's backfill folds by too.
    if (a.aggregate != BoundAggregate::kSum) return 1;  // COUNT(*) counts rows
    const auto value = ValueAt(a, values, first_col_pos, a.sum_col);
    if (!value.ok()) return value.status();
    return SumContribution(*value.value());
}

// The §4.4 refusal, from the one place the format lives.
Status Refuse(const LiveAssertion& a, std::span<const parser::AstValue> values,
              std::size_t first_col_pos) {
    std::vector<GroupKeyPart> parts(a.group_cols.size());
    for (std::size_t i = 0; i < a.group_cols.size(); ++i) {
        parts[i].column = a.group_col_names[i];
        parts[i].type_val = a.group_columns[i].type_val;
        // `KeyFor` read every one of these already.
        const auto value = ValueAt(a, values, first_col_pos, a.group_cols[i]);
        if (!value.ok()) return value.status();
        parts[i].value = *value.value();
    }
    return Status::AssertionViolation(AssertionViolationMessage(
        a.name, parts, a.aggregate, a.sum_col_name, a.cabin.bound()));
}

// One cabin's base, headers only: what a checkpoint and a create both log.
wal::AssertionCabinSnapshot SnapshotOf(std::uint64_t assertion_id, const BoundCabin& cabin) {
    wal::AssertionCabinSnapshot out;
    out.assertion_id = assertion_id;
    for (const BoundCabin::GroupSnapshot& group : cabin.SnapshotGroups()) {
        wal::AssertionSnapshotGroup entry;
        entry.group_id = group.group_id;
        entry.count = group.count;
        entry.sum = group.sum;
        entry.key = group.key;
        out.groups.push_back(std::move(entry));
    }
    return out;
}

// The kind a stored value of this column decodes to, for the types whose
// written form keyed differently before `KeyFor` coerced; `nullopt` for every
// other type, whose written and stored kinds were always one.
std::optional<parser::ValueType> StoredKeyKind(std::uint32_t type_val) {
    switch (type_val) {
        case catalog::kTypeValDate:
        case catalog::kTypeValTimestamp:
            return parser::ValueType::kInt;
        case catalog::kTypeValDecimal:
            return parser::ValueType::kDecimal;
        case catalog::kTypeValDecimalWide:
            return parser::ValueType::kDecimalWide;
        default:
            return std::nullopt;
    }
}

}  // namespace

Status CheckGroupKeyKinds(const LiveAssertion& a) {
    // Only these types ever keyed as written, so the usual mount reads nothing.
    if (std::none_of(a.group_columns.begin(), a.group_columns.end(),
                     [](const catalog::SysColumnRow& c) {
                         return StoredKeyKind(c.type_val).has_value();
                     })) {
        return Status::OK();
    }
    for (const BoundCabin::GroupSnapshot& group : a.cabin.SnapshotGroups()) {
        // A header is never removed, and a group no committed row is counted
        // in - a rolled-back insert's - holds nothing a bound could miss.
        if (group.count == 0 && group.sum == 0) continue;
        const auto kinds = GroupKeyKinds(group.key);
        if (!kinds.has_value() || kinds->size() != a.group_columns.size()) {
            return Status::Corruption("assertion \"" + a.name + "\" group " +
                                      std::to_string(group.group_id) +
                                      " holds a key that is not one of its BY values");
        }
        for (std::size_t i = 0; i < kinds->size(); ++i) {
            const auto stored = StoredKeyKind(a.group_columns[i].type_val);
            const parser::ValueType kind = (*kinds)[i];
            if (stored.has_value() && kind != *stored && kind != parser::ValueType::kNull) {
                return Status::Unsupported(
                    "assertion \"" + a.name + "\" group " + std::to_string(group.group_id) +
                    " was keyed from column '" + a.group_col_names[i] +
                    "' as written rather than as stored, so no write reaches it; DROP and "
                    "CREATE ASSERTION rebuilds it (docs/spec/assertion.md §6.2)");
            }
        }
    }
    return Status::OK();
}

// ---- The latched surface ------------------------------------------------
//
// Every accessor takes the directory latch, which is null unarmed; see the
// header for what it guards and the order it sits in.

bool AssertionEnforcer::Holds(std::uint64_t assertion_id) const {
    const LatchGuard guard(latch_.get());
    return live_.count(assertion_id) != 0;
}

bool AssertionEnforcer::AnyOn(catalog::Oid oid) const {
    if (NothingDeclared()) return false;
    const LatchGuard guard(latch_.get());
    return by_oid_.count(oid) != 0;
}

std::optional<std::uint64_t> AssertionEnforcer::UpdateReads(catalog::Oid oid,
                                                            std::uint64_t assigned) const {
    if (NothingDeclared()) return std::nullopt;
    const LatchGuard guard(latch_.get());
    // The check refuses such a relation's every write, whatever it assigns.
    if (unenforceable_.count(oid) != 0) return kAllColumnsMask;
    const auto on = by_oid_.find(oid);
    if (on == by_oid_.end()) return std::nullopt;
    std::uint64_t reads = 0;
    for (const std::uint64_t id : on->second) {
        const LiveAssertion& a = live_.at(id)->a;
        for (const std::uint16_t col : a.group_cols) reads |= ColumnMaskOf(col);
        if (a.aggregate == BoundAggregate::kSum) reads |= ColumnMaskOf(a.sum_col);
    }
    if ((reads & assigned) == 0) return std::nullopt;
    return reads;
}

bool AssertionEnforcer::CannotEnforce(catalog::Oid oid) const {
    if (NothingDeclared()) return false;
    const LatchGuard guard(latch_.get());
    return unenforceable_.count(oid) != 0;
}

Status AssertionEnforcer::CannotEnforceRefusal() {
    return Status::NotImplemented(
        "a relation under an assertion the instance cannot enforce takes no writes: its Bound "
        "Cabin could not be revived at a mount, or no snapshot run could carry it at a "
        "checkpoint, so admitting the write would leave the constraint unchecked; DROP and "
        "CREATE the assertion (docs/spec/assertion.md 6.1)");
}

void AssertionEnforcer::PublishDeclaredLocked() noexcept {
    declared_.store(by_oid_.size() + unenforceable_.size(), std::memory_order_release);
}

std::optional<LiveAssertion::Counters> AssertionEnforcer::CountersOf(
    std::uint64_t assertion_id) const {
    const LatchGuard guard(latch_.get());
    auto it = live_.find(assertion_id);
    if (it == live_.end()) return std::nullopt;
    return it->second->a.counters;
}

std::vector<std::shared_ptr<AssertionEnforcer::Live>> AssertionEnforcer::OnLocked(
    catalog::Oid oid) const {
    std::vector<std::shared_ptr<Live>> out;
    auto on = by_oid_.find(oid);
    if (on == by_oid_.end()) return out;
    out.reserve(on->second.size());
    for (const std::uint64_t id : on->second) out.push_back(live_.at(id));
    return out;
}

std::vector<wal::AssertionCabinSnapshot> AssertionEnforcer::SnapshotLocked() const {
    // AS6a's base, one record's worth per cabin: headers only, keys owned, and
    // never the entry lists - those are O(all writes, forever) and are rebuilt
    // at recovery from the entries' own `group_id` instead. Never a hold
    // either: a hold is in no header until its record is appended.
    std::vector<wal::AssertionCabinSnapshot> out;
    out.reserve(live_.size());
    for (const auto& [assertion_id, live] : live_) {
        out.push_back(SnapshotOf(assertion_id, live->a.cabin));
    }
    // The reservations of transactions not yet decided, which the headers above
    // count and no page entry attributes (CL-R1): `pending_` and the part of an
    // abort not yet unwound. Ordered below with everything else.
    std::unordered_map<std::uint64_t, wal::AssertionCabinSnapshot*> by_assertion;
    for (wal::AssertionCabinSnapshot& cabin : out) by_assertion[cabin.assertion_id] = &cabin;
    const auto list = [&by_assertion](const std::unordered_map<std::uint64_t, std::vector<Reservation>>& held) {
        for (const auto& [txn_id, reservations] : held) {
            for (const Reservation& r : reservations) {
                auto cabin = by_assertion.find(r.assertion_id);
                if (cabin == by_assertion.end()) continue;  // dropped mid-transaction
                cabin->second->pending.push_back(
                    wal::AssertionPendingReservation{txn_id, r.page, r.index, r.value,
                                                     r.departure, r.key});
            }
        }
    };
    list(pending_);
    list(aborting_);
    for (wal::AssertionCabinSnapshot& cabin : out) {
        std::sort(cabin.pending.begin(), cabin.pending.end(),
                  [](const wal::AssertionPendingReservation& a,
                     const wal::AssertionPendingReservation& b) {
                      return std::tie(a.txn_id, a.page_id, a.index) <
                             std::tie(b.txn_id, b.page_id, b.index);
                  });
    }
    // Ordered by assertion id, for the reason SnapshotGroups() orders by group
    // id: a checkpoint's bytes must be a function of its input, and an
    // unordered_map's iteration order is not one (sched.md §8).
    std::sort(out.begin(), out.end(),
              [](const wal::AssertionCabinSnapshot& a, const wal::AssertionCabinSnapshot& b) {
                  return a.assertion_id < b.assertion_id;
              });
    return out;
}

std::vector<wal::AssertionCabinSnapshot> AssertionEnforcer::SnapshotAssertions() const {
    const LatchGuard guard(latch_.get());
    return SnapshotLocked();
}

Status AssertionEnforcer::VisitSnapshots(std::size_t record_budget,
                                         const wal::SnapshotVisitor& visit) {
    // Held across `visit`, which appends the records: directory latch then
    // WAL stream latch, the order every reservation takes them in too.
    const LatchGuard guard(latch_.get());
    std::vector<wal::AssertionCabinSnapshot> cabins = SnapshotLocked();
    std::vector<wal::AssertionCabinSnapshot> carried;
    carried.reserve(cabins.size());
    for (wal::AssertionCabinSnapshot& cabin : cabins) {
        if (wal::AssertionSnapshotFits(cabin, record_budget).ok()) {
            carried.push_back(std::move(cabin));
            continue;
        }
        // Failed closed, in this hold (AZ-R3): no write is admitted against
        // a directory the next mount could not recover.
        const catalog::Oid oid = live_.at(cabin.assertion_id)->a.target_oid;
        EvictLocked(cabin.assertion_id);
        NoteUnenforceableLocked(oid, cabin.assertion_id);
    }
    return visit(carried);
}

void AssertionEnforcer::Adopt(LiveAssertion assertion) {
    auto live = MakeLive(std::move(assertion));
    const LatchGuard guard(latch_.get());
    AdoptLocked(std::move(live));
}

bool AssertionEnforcer::AnyDeclared() const {
    const LatchGuard guard(latch_.get());
    return !live_.empty() || !unenforceable_.empty();
}

Status AssertionEnforcer::AdoptLogged(LiveAssertion assertion, const wal::SnapshotVisitor& log) {
    auto live = MakeLive(std::move(assertion));
    const std::vector<wal::AssertionCabinSnapshot> run = {
        SnapshotOf(live->a.assertion_id, live->a.cabin)};
    const LatchGuard guard(latch_.get());
    if (Status s = log(run); !s.ok()) return s;
    AdoptLocked(std::move(live));
    return Status::OK();
}

std::shared_ptr<AssertionEnforcer::Live> AssertionEnforcer::MakeLive(
    LiveAssertion assertion) const {
    auto live = std::make_shared<Live>();
    live->a = std::move(assertion);
    live->a.cabin.ReleaseEntryLinkage();
    if (latch_ != nullptr) live->chain_latch = std::make_unique<Latch>(LatchKind::kAssertionDirectory);
    return live;
}

void AssertionEnforcer::AdoptLocked(std::shared_ptr<Live> live) {
    const std::uint64_t id = live->a.assertion_id;
    const catalog::Oid oid = live->a.target_oid;
    live_.insert_or_assign(id, std::move(live));
    auto& ids = by_oid_[oid];
    if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
    // An id that is now enforced is no longer one the registry merely knows
    // about, whatever a previous mount concluded. Cleared per id rather
    // than per relation: a relation may carry both, and a write it admits
    // on the strength of this one would still be unchecked against the
    // other (PW1c-6c).
    if (auto stale = unenforceable_.find(oid); stale != unenforceable_.end()) {
        auto& blocked = stale->second;
        blocked.erase(std::remove(blocked.begin(), blocked.end(), id), blocked.end());
        if (blocked.empty()) unenforceable_.erase(stale);
    }
    PublishDeclaredLocked();
}

void AssertionEnforcer::NoteUnenforceable(catalog::Oid oid, std::uint64_t assertion_id) {
    const LatchGuard guard(latch_.get());
    NoteUnenforceableLocked(oid, assertion_id);
}

void AssertionEnforcer::NoteUnenforceableLocked(catalog::Oid oid, std::uint64_t assertion_id) {
    // Never for something the registry is already enforcing: the two states
    // are exclusive, and the enforced one is the truthful answer.
    if (live_.count(assertion_id) != 0) return;
    auto& ids = unenforceable_[oid];
    if (std::find(ids.begin(), ids.end(), assertion_id) == ids.end()) {
        ids.push_back(assertion_id);
    }
    PublishDeclaredLocked();
}

void AssertionEnforcer::Evict(std::uint64_t assertion_id) {
    const LatchGuard guard(latch_.get());
    EvictLocked(assertion_id);
}

void AssertionEnforcer::EvictLocked(std::uint64_t assertion_id) {
    // The unenforceable record first, and **before the early return**: an
    // assertion that could not be enforced is exactly the one an operator
    // drops in order to re-create it, and leaving the record behind would
    // keep refusing the relation's writes for an assertion that no longer
    // exists. Nothing is in both maps - `NoteUnenforceable` refuses an id
    // `live_` holds - so this touches at most one of the two.
    for (auto blocked = unenforceable_.begin(); blocked != unenforceable_.end(); ++blocked) {
        auto& ids = blocked->second;
        const auto found = std::find(ids.begin(), ids.end(), assertion_id);
        if (found == ids.end()) continue;
        ids.erase(found);
        if (ids.empty()) unenforceable_.erase(blocked);
        break;
    }
    if (auto it = live_.find(assertion_id); it != live_.end()) {
        auto& ids = by_oid_[it->second->a.target_oid];
        ids.erase(std::remove(ids.begin(), ids.end(), assertion_id), ids.end());
        if (ids.empty()) by_oid_.erase(it->second->a.target_oid);
        live_.erase(it);
    }
    // Its holds stay until their `Hold`s release them, and count toward
    // nothing meanwhile: no admission asks about an evicted id. Pending
    // reservations stay in their transactions' lists and are skipped at
    // commit/abort by the lookup below - the same rule replay's skip has,
    // and for the same reason. A reservation already past `OnLocked`
    // finishes on its own `shared_ptr`, into a chain nothing names any more.
    PublishDeclaredLocked();
}

// ---- Holds (AT-S5d) -------------------------------------------------------

StatusOr<std::uint64_t> AssertionEnforcer::AdmitLocked(
    LiveAssertion& a, const std::string& key, std::optional<std::int64_t> check,
    std::int64_t hold, std::uint64_t txn_id, std::span<const parser::AstValue> row,
    std::size_t first_col_pos, std::uint64_t* reserver) {
    if (Status s = AdmitGroupLocked(a, key); !s.ok()) return s;
    if (check.has_value()) {
        // Every held contribution to the group counts, **positive ones
        // only**: a negative one held would read as room to another core's
        // admission, and the statement that held it may still fail and take
        // the room back - a false admission, the one outcome §6.2 rules
        // out. Summed by a scan: `holds_` is bounded by the rows in flight,
        // one per statement per assertion.
        std::int64_t asked = *check;
        for (const auto& [serial, held] : holds_) {
            if (held.assertion_id != a.assertion_id || held.key != key || held.value <= 0) {
                continue;
            }
            if (__builtin_add_overflow(asked, held.value, &asked)) {
                return Status::OutOfRange("assertion \"" + a.name +
                                          "\": the held contributions and this row's overflow "
                                          "int64");
            }
        }
        // **An undecided lowering is not room** (`assertion.md` §4.3): what
        // every other undecided transaction nets below zero on the group is
        // added back, since its rollback returns it with no bound asked.
        // One `empty()` while no transaction in flight nets below zero on
        // any group.
        const std::int64_t before_lowered = asked;
        if (!lowered_.empty()) {
            const Int128 with_lowered = Int128{asked} + LoweredByOthersLocked(a, key, txn_id);
            if (with_lowered > Int128{std::numeric_limits<std::int64_t>::max()}) {
                return Status::OutOfRange("assertion \"" + a.name +
                                          "\": the undecided departures and this row's overflow "
                                          "int64");
            }
            asked = static_cast<std::int64_t>(with_lowered);
        }
        ++a.counters.checks;
        auto admitted = a.cabin.Admit(key, asked);
        if (!admitted.ok()) return admitted.status();
        if (!admitted.value().admitted) {
            ++a.counters.violations;
            if (reserver != nullptr) {
                *reserver = ReserverOnLocked(a.assertion_id, key, txn_id);
                if (*reserver == 0 && asked != before_lowered) {
                    // Refused by the add-back alone: the lowering
                    // transaction's commit admits the re-run.
                    auto without = a.cabin.Admit(key, before_lowered);
                    const GroupHeader* header = a.cabin.Find(key);
                    if (without.ok() && without.value().admitted && header != nullptr) {
                        *reserver =
                            LowererOnLocked(GroupRef{a.assertion_id, header->group_id}, txn_id);
                    }
                }
                if (*reserver != 0) {
                    sched::RecordCounterEvent(stats::WaitEvent::kAppAssertionReservation);
                }
            }
            return Refuse(a, row, first_col_pos);
        }
    }
    const std::uint64_t serial = ++next_hold_serial_;
    holds_.emplace(serial, HeldContribution{txn_id, a.assertion_id, key, hold});
    return serial;
}

Status AssertionEnforcer::AdmitGroupLocked(const LiveAssertion& a, const std::string& key) const {
    const std::size_t budget = record_budget_.load(std::memory_order_relaxed);
    if (budget == 0 || a.cabin.Find(key) != nullptr) return Status::OK();

    // **The key's own records**: its snapshot group, and the largest record
    // naming one key - `ASSERT_RESERVE`, an entry with the key after it - whose
    // key length is a `u16`. A key past any of them would be refused by the
    // log after the row is placed.
    const std::size_t cost = wal::AssertSnapshotGroupBytes(key.size());
    const std::size_t largest_record =
        std::max({wal::kAssertSnapshotFixedSize + cost,
                  wal::kAssertEntryFixedSize + storage::cabin::kEntryBytes + key.size(),
                  wal::kAssertRollbackFixedSize + key.size()});
    if (largest_record > budget || key.size() > wal::kMaxAssertKeyBytes) {
        return Status::NotImplemented(
            "assertion \"" + a.name + "\": a group key of " + std::to_string(key.size()) +
            " bytes is longer than its log records can carry (at most " +
            std::to_string(std::min(budget - (largest_record - key.size()),
                                    wal::kMaxAssertKeyBytes)) +
            ")");
    }

    // **The run**, conservatively: the writer cuts chunks greedily, so every
    // chunk but the last closes holding more than `floor` - the budget less
    // the chunk's fixed part and the largest group. Headers within
    // `(kMaxAssertSnapshotChunks - 1) * floor` cannot need more chunks than
    // one run counts. Groups another statement is about to open count too:
    // a hold is a group-to-be, and two admissions must not each take the
    // last room.
    std::size_t headers = a.cabin.group_count() * wal::kAssertSnapshotGroupFixedSize +
                          a.cabin.key_bytes() + cost;
    std::size_t largest = std::max(wal::AssertSnapshotGroupBytes(a.cabin.largest_key()), cost);
    std::unordered_set<std::string_view> opening;
    for (const auto& [serial, held] : holds_) {
        if (held.assertion_id != a.assertion_id || held.key == key ||
            a.cabin.Find(held.key) != nullptr || !opening.insert(held.key).second) {
            continue;
        }
        const std::size_t held_cost = wal::AssertSnapshotGroupBytes(held.key.size());
        headers += held_cost;
        largest = std::max(largest, held_cost);
    }
    if (budget <= wal::kAssertSnapshotFixedSize + largest ||
        headers > (wal::kMaxAssertSnapshotChunks - 1) *
                      (budget - wal::kAssertSnapshotFixedSize - largest)) {
        return Status::NotImplemented(
            "assertion \"" + a.name + "\": a new group would take its snapshot past " +
            std::to_string(wal::kMaxAssertSnapshotChunks) +
            " log records, more than one snapshot run can count");
    }
    return Status::OK();
}

StatusOr<std::uint64_t> AssertionEnforcer::AdmitDepartureLocked(
    LiveAssertion& a, const std::string& key, std::int64_t leaving, std::uint64_t txn_id,
    std::span<const parser::AstValue> old_row, std::uint64_t* reserver) {
    // Away from the ceiling, or no move at all: every `COUNT` (a row
    // contributes 1) and a non-negative summed value.
    if (leaving >= 0) return std::uint64_t{0};
    // A missing group is lost coverage, which `ReserveOne` refuses by name
    // before it places anything; no bound is asked about it here.
    if (a.cabin.Find(key) == nullptr) return std::uint64_t{0};
    std::int64_t raise = 0;
    if (__builtin_sub_overflow(std::int64_t{0}, leaving, &raise)) {
        return Status::OutOfRange("assertion \"" + a.name + "\": the departure of " +
                                  std::to_string(leaving) +
                                  " raises its group by more than int64 holds");
    }
    // The arrival of the opposite contribution, through the one admission:
    // checked with every held contribution counted, and held at the raise
    // until the departure's record is appended.
    return AdmitLocked(a, key, raise, raise, txn_id, old_row, /*first_col_pos=*/0, reserver);
}

void AssertionEnforcer::ReleaseHoldLocked(std::uint64_t serial) {
    holds_.erase(serial);  // a converted or never-taken serial is not there
}

void AssertionEnforcer::Hold::Release() {
    if (owner_ != nullptr && !items_.empty()) {
        const LatchGuard guard(owner_->latch_.get());
        for (const Item& item : items_) owner_->ReleaseHoldLocked(item.serial);
    }
    items_.clear();
}

std::uint64_t AssertionEnforcer::ReserverOnLocked(std::uint64_t assertion_id,
                                                  const std::string& key,
                                                  std::uint64_t exclude_txn) const {
    // **The candidate's *net* on this group, not any arrival on it.** An
    // `UPDATE` always writes the departure-and-arrival pair, so a
    // transaction that *lowered* the group by 49 would still be found by
    // its +1 arrival if arrivals alone were read - and waiting for that one
    // is worse than useless in both arms: its abort makes the group larger,
    // and the futile wait puts a live edge in the wait-for graph, where it
    // can make the innocent holder a deadlock victim.
    //
    // A positive net is not a proof that this transaction's decide admits
    // the waiter; several reservers may each have to go, and the re-run
    // meets the next one. It is a proof that its abort moves the group in
    // the direction the waiter needs, which is what the wait is for. A
    // hold counts as the arrival it is about to become.
    std::unordered_map<std::uint64_t, std::int64_t> net;
    //
    // **What a rollback in progress has not given back counts too**
    // (`aborting_`, popped in the hold that gives each back): the header still
    // counts it, its transaction is in flight until its `Abort` ends, and the
    // rest of its unwind moves the group by exactly this net.
    for (const auto* lists : {&pending_, &aborting_}) {
        for (const auto& [txn_id, reservations] : *lists) {
            if (txn_id == exclude_txn) continue;  // its own reservations are its own
            for (const Reservation& r : reservations) {
                if (r.assertion_id != assertion_id || r.key != key) continue;
                net[txn_id] += r.departure ? -r.value : r.value;
            }
        }
    }
    for (const auto& [serial, held] : holds_) {
        if (held.txn_id == exclude_txn || held.assertion_id != assertion_id || held.key != key) {
            continue;
        }
        net[held.txn_id] += held.value;
    }
    for (const auto& [txn_id, sum] : net) {
        if (sum > 0) return txn_id;
    }
    return 0;
}

// ---- Undecided lowerings (`assertion.md` §4.3) ----------------------------

void AssertionEnforcer::MoveUndecidedNetLocked(std::uint64_t txn_id, GroupRef group,
                                               Int128 delta) {
    if (delta == 0) return;
    const TxnGroupRef ref{txn_id, group};
    auto net = nets_.find(ref);
    const Int128 before = net != nets_.end() ? net->second : Int128{0};
    const Int128 after = before + delta;
    if (after == 0) {
        nets_.erase(net);  // `before` was not zero, so it is there
    } else if (net != nets_.end()) {
        net->second = after;
    } else {
        nets_.emplace(ref, after);
    }
    // What the transaction nets below zero, before and after.
    const Int128 moved = (after < 0 ? -after : Int128{0}) - (before < 0 ? -before : Int128{0});
    if (moved == 0) return;
    auto lowered = lowered_.find(group);
    if (lowered == lowered_.end()) {
        lowered_.emplace(group, moved);  // from zero, so `moved` is positive
    } else if ((lowered->second += moved) == 0) {
        lowered_.erase(lowered);
    }
}

void AssertionEnforcer::NoteReservedLocked(std::uint64_t txn_id, const Reservation& r) {
    const Int128 delta = r.signed_value();
    if (lowering_txns_.empty() || lowering_txns_.count(txn_id) == 0) {
        if (delta >= 0) return;  // a transaction that has lowered nothing
        // Its first lowering: every reservation it holds is folded in, `r`
        // among them, so a raise it made earlier on a group nets against a
        // lowering it makes later.
        lowering_txns_.insert(txn_id);
        for (const Reservation& held : pending_[txn_id]) {
            MoveUndecidedNetLocked(txn_id, GroupRef{held.assertion_id, held.group_id},
                                   held.signed_value());
        }
        return;
    }
    MoveUndecidedNetLocked(txn_id, GroupRef{r.assertion_id, r.group_id}, delta);
}

void AssertionEnforcer::ForgetUndecidedLocked(std::uint64_t txn_id,
                                              std::span<const Reservation> reservations) {
    if (lowering_txns_.empty() || lowering_txns_.erase(txn_id) == 0) return;
    for (const Reservation& r : reservations) {
        const GroupRef group{r.assertion_id, r.group_id};
        // The first reservation naming a group takes its whole net out; the
        // rest find nothing.
        if (auto net = nets_.find(TxnGroupRef{txn_id, group}); net != nets_.end()) {
            MoveUndecidedNetLocked(txn_id, group, -net->second);
        }
    }
}

Int128 AssertionEnforcer::LoweredByOthersLocked(const LiveAssertion& a, const std::string& key,
                                                std::uint64_t txn_id) const {
    const GroupHeader* header = a.cabin.Find(key);
    if (header == nullptr) return 0;  // no group, so no reservation lowered it
    const GroupRef group{a.assertion_id, header->group_id};
    auto lowered = lowered_.find(group);
    if (lowered == lowered_.end()) return 0;
    Int128 others = lowered->second;
    if (auto own = nets_.find(TxnGroupRef{txn_id, group}); own != nets_.end() && own->second < 0) {
        others += own->second;  // its own lowering is its own room
    }
    return others;
}

std::uint64_t AssertionEnforcer::LowererOnLocked(GroupRef group,
                                                 std::uint64_t exclude_txn) const {
    // A scan of every kept net, on the refusal path only.
    for (const auto& [ref, net] : nets_) {
        if (ref.group == group && ref.txn_id != exclude_txn && net < 0) return ref.txn_id;
    }
    return 0;
}

// ---- The write path -------------------------------------------------------

Status AssertionEnforcer::AdmitInsert(catalog::Oid oid,
                                      std::span<const parser::AstValue> values,
                                      std::uint64_t writer_txn, Hold& hold,
                                      std::uint64_t* reserver,
                                      std::span<const catalog::SysColumnRow> columns) {
    if (NothingDeclared()) return Status::OK();
    const LatchGuard guard(latch_.get());
    if (unenforceable_.count(oid) != 0) return CannotEnforceRefusal();
    auto on = by_oid_.find(oid);
    if (on == by_oid_.end()) return Status::OK();
    hold.owner_ = this;
    // What this call held is given back if a later assertion refuses or
    // fails: a refused row holds nothing.
    const std::size_t before = hold.items_.size();
    const auto admit_one = [&](LiveAssertion& a) -> StatusOr<std::uint64_t> {
        const StatusOr<std::string> key = KeyFor(a, values, /*first_col_pos=*/1, columns);
        if (!key.ok()) return key.status();
        const StatusOr<std::int64_t> contribution = ContributionOf(a, values, /*first_col_pos=*/1);
        if (!contribution.ok()) return contribution.status();
        return AdmitLocked(a, key.value(), contribution.value(), contribution.value(), writer_txn,
                           values, 1, reserver);
    };
    for (const std::uint64_t id : on->second) {
        LiveAssertion& a = live_.at(id)->a;
        const StatusOr<std::uint64_t> serial = admit_one(a);
        if (!serial.ok()) {
            for (std::size_t i = before; i < hold.items_.size(); ++i) {
                ReleaseHoldLocked(hold.items_[i].serial);
            }
            hold.items_.resize(before);
            return serial.status();
        }
        hold.items_.push_back(Hold::Item{serial.value(), a.assertion_id});
    }
    return Status::OK();
}

Status AssertionEnforcer::ReserveOne(storage::PageStore& store, wal::WalManager* wal,
                                     std::uint64_t txn_id, Live& live, const std::string& key,
                                     bool departure, std::int64_t value, std::uint64_t tuple_key,
                                     PageId row_page, std::uint16_t row_slot,
                                     std::uint64_t serial) {
    LiveAssertion& a = live.a;
    // The chain is one writer's state: its tail and its growth. Held across
    // the page work below and nothing else serialises it.
    const LatchGuard chain(live.chain_latch.get());

    BoundCabinEntry entry;
    entry.tuple_key = tuple_key;
    entry.flags = static_cast<std::uint8_t>(kEntryReserved | kEntryHintValid |
                                            (departure ? kEntryDeparture : 0));
    entry.page_id = row_page;
    entry.page_epoch = 0;
    entry.slot = row_slot;
    entry.value = value;
    {
        // AS6a, and the departure case is why this is not `EnsureGroupId`
        // unconditionally: a departure's group must already exist (the row it
        // removes was incorporated by build or insert), and creating one here
        // would create a group to immediately go negative in - which
        // `ApplyDeparture` answers NotFound for, deliberately. Refused here,
        // before any page work: no group is ever erased from a live cabin,
        // so one missing now is missing at the apply, and an entry carrying
        // group id 0 is one replay refuses (the audit's G26).
        const LatchGuard guard(latch_.get());
        if (departure) {
            const GroupHeader* header = a.cabin.Find(key);
            if (header == nullptr) {
                return Status::NotFound("bound cabin: no group for a departure to leave");
            }
            entry.group_id = header->group_id;
        } else {
            entry.group_id = a.cabin.EnsureGroupId(key);
        }
    }

    // The page work, under the chain latch alone. The tail comes back held,
    // so it cannot reach the device before the record below describes it.
    auto placed = a.chain.Place(store, wal, entry);
    if (!placed.ok()) return placed.status();
    const PageId page_id = placed.value().page_id;
    const std::uint16_t index = placed.value().index;

    // The record, the header and the hold's conversion as one step against
    // a snapshot (the header's paragraph): no page is touched in here.
    //
    // **Checked, then logged, then applied** (the audit's G26). An apply can
    // refuse - a departure's sum underflowing, which no admission asks -
    // and a record logged ahead of a
    // refused apply is one the mount's fold refuses the same way, which
    // leaves every assertion of the instance unenforcing. So the check runs
    // first, under the hold the apply runs under, and a refusal takes the
    // entry back off the tail it placed, still held and named by no record:
    // left there, the next logged entry's index would sit past the append
    // point replay finds.
    wal::Lsn stamp = wal::kNoLsn;
    {
        const LatchGuard guard(latch_.get());
        Status admissible =
            departure ? a.cabin.CheckDeparture(key, value) : a.cabin.CheckApply(key, value);
        if (!admissible.ok()) {
            auto tail = BoundCabinPage::Open(placed.value().page.bytes());
            if (!tail.ok()) return tail.status();
            if (Status s = tail.value().TakeBackLast(index); !s.ok()) return s;
            return admissible;
        }
        auto logged =
            a.chain.Log(wal, placed.value(), entry, key, wal::RecordType::kAssertReserve, txn_id);
        if (!logged.ok()) return logged.status();
        stamp = logged.value();
        Status applied = departure ? a.cabin.ApplyDeparture(key, value, page_id, index)
                                   : a.cabin.Apply(key, value, page_id, index);
        // Cannot refuse: the check above asked the same arithmetic under
        // this hold.
        if (!applied.ok()) return applied;
        if (serial != 0) ReleaseHoldLocked(serial);

        Reservation r;
        r.assertion_id = a.assertion_id;
        r.key = key;
        r.group_id = entry.group_id;
        r.departure = departure;
        r.value = value;
        r.page = page_id;
        r.index = index;
        if (NothingReserved()) reserved_ever_.store(true, std::memory_order_release);
        auto& list = pending_[txn_id];
        list.push_back(std::move(r));
        NoteReservedLocked(txn_id, list.back());
        ++a.counters.reserved;
    }
    if (stamp != wal::kNoLsn) return store.StampPageLsn(page_id, stamp);
    return Status::OK();
}

Status AssertionEnforcer::ReserveInsert(storage::PageStore& store, wal::WalManager* wal,
                                        std::uint64_t txn_id, Hold& hold, catalog::Oid oid,
                                        std::span<const parser::AstValue> values,
                                        std::uint64_t tuple_key, PageId row_page,
                                        std::uint16_t row_slot) {
    struct Work {
        std::shared_ptr<Live> live;
        std::string key;
        std::int64_t value = 0;
        std::uint64_t serial = 0;
    };
    if (NothingDeclared()) return Status::OK();
    std::vector<Work> work;
    {
        const LatchGuard guard(latch_.get());
        if (unenforceable_.count(oid) != 0) return CannotEnforceRefusal();
        for (std::shared_ptr<Live>& live : OnLocked(oid)) {
            LiveAssertion& a = live->a;
            const auto covered =
                std::find_if(hold.items_.begin(), hold.items_.end(),
                             [&](const Hold::Item& item) { return item.assertion_id == a.assertion_id; });
            const auto held = hold.owner_ == this && covered != hold.items_.end()
                                  ? holds_.find(covered->serial)
                                  : holds_.end();
            if (held != holds_.end()) {
                // The admission keyed this row already: its key and value,
                // not a second coercion and encode of the same values.
                work.push_back(Work{live, held->second.key, held->second.value, covered->serial});
                continue;
            }
            StatusOr<std::string> key = KeyFor(a, values, 1);
            if (!key.ok()) return key.status();
            const StatusOr<std::int64_t> contribution = ContributionOf(a, values, 1);
            if (!contribution.ok()) return contribution.status();
            Work w{live, std::move(key.value()), contribution.value(), 0};
            // Adopted after this row's admission: admitted here, and held in
            // `hold` so a failure below gives it back too. Not waitable - the
            // row is placed by now.
            auto serial = AdmitLocked(a, w.key, w.value, w.value, txn_id, values, 1,
                                      /*reserver=*/nullptr);
            if (!serial.ok()) return serial.status();
            w.serial = serial.value();
            hold.owner_ = this;
            hold.items_.push_back(Hold::Item{w.serial, a.assertion_id});
            work.push_back(std::move(w));
        }
    }
    for (Work& w : work) {
        if (Status s = ReserveOne(store, wal, txn_id, *w.live, w.key, /*departure=*/false,
                                  w.value, tuple_key, row_page, row_slot, w.serial);
            !s.ok()) {
            return s;  // `hold` gives back what was not converted
        }
    }
    // Every one converted - unless an assertion was evicted between the two
    // calls, whose hold nothing converted and which is given back here.
    if (hold.items_.size() == work.size()) {
        hold.items_.clear();
    } else {
        hold.Release();
    }
    return Status::OK();
}

Status AssertionEnforcer::AdmitAndReserveUpdate(storage::PageStore& store, wal::WalManager* wal,
                                                std::uint64_t txn_id, catalog::Oid oid,
                                                std::span<const parser::AstValue> old_row,
                                                std::span<const parser::AstValue> new_row,
                                                std::uint64_t tuple_key, PageId row_page,
                                                std::uint16_t row_slot,
                                                std::uint64_t* reserver,
                                                std::span<const catalog::SysColumnRow> columns) {
    std::optional<Status> unenforceable;
    const std::vector<std::shared_ptr<Live>> lives = [&] {
        const LatchGuard guard(latch_.get());
        if (unenforceable_.count(oid) != 0) unenforceable = CannotEnforceRefusal();
        return OnLocked(oid);
    }();
    if (unenforceable.has_value()) return *unenforceable;
    // **Once this call has reserved, its refusal is not waitable** (the
    // AO-S6e-c review's B1). This loop is per *assertion* and is not atomic
    // across them: assertion #1's departure and arrival are applied to its
    // cabin and appended to its chain before assertion #2 is even asked. A
    // refusal used to poison the transaction and the mandatory `ROLLBACK`
    // unapplied them; a wait re-runs the whole statement instead, and
    // assertion #1 is reserved a **second** time.
    //
    // `EndWrite`'s re-runnability test cannot see it: that test reads the
    // transaction's *trail*, and a reservation never enters the trail -
    // only heap and var-heap mutations do. So a statement that moved a
    // Bound Cabin and wrote no row reads as "wrote nothing" and is judged
    // re-runnable when it is not, and the double count is durable: both
    // entries are `kAssertReserve` records, `header == Σ(entries)` still
    // holds, and a rebuild reproduces the wrong aggregate after a mount.
    //
    // Withheld here rather than taught to `EndWrite`, which would need the
    // enforcer's pending count marked at every statement boundary: this is
    // the one call that reserves before it can refuse, and the honest
    // answer for it is the violation it always gave.
    bool reserved_any = false;
    for (const std::shared_ptr<Live>& live : lives) {
        LiveAssertion& a = live->a;
        const StatusOr<std::string> old_keyed = KeyFor(a, old_row, 0);
        if (!old_keyed.ok()) return old_keyed.status();
        const StatusOr<std::string> new_keyed = KeyFor(a, new_row, 0, columns);
        if (!new_keyed.ok()) return new_keyed.status();
        const std::string& old_key = old_keyed.value();
        const std::string& new_key = new_keyed.value();
        const StatusOr<std::int64_t> old_contributed = ContributionOf(a, old_row, 0);
        if (!old_contributed.ok()) return old_contributed.status();
        const StatusOr<std::int64_t> new_contributed = ContributionOf(a, new_row, 0);
        if (!new_contributed.ok()) return new_contributed.status();
        const std::int64_t old_contrib = old_contributed.value();
        const std::int64_t new_contrib = new_contributed.value();
        // §4.2 row 2: the aggregate is invariant - nothing at all.
        if (old_key == new_key && old_contrib == new_contrib) continue;

        // What is checked. Row 3, same group and only the SUM moved: the
        // delta, and only if it is positive, because a decrease cannot
        // violate an upper bound. Row 4, the group moved: the arrival at its
        // full contribution - leaving one group buys nothing in another -
        // and the departure too where it raises the group it leaves, a
        // negative summed value going (`AdmitDepartureLocked`).
        std::optional<std::int64_t> check;
        if (old_key == new_key) {
            std::int64_t delta = 0;
            if (__builtin_sub_overflow(new_contrib, old_contrib, &delta)) {
                return Status::OutOfRange("assertion \"" + a.name +
                                          "\": SUM delta overflows int64");
            }
            if (delta > 0) check = delta;
        } else {
            check = new_contrib;
        }

        // What is held is the arrival's **full** contribution whatever was
        // checked. The departure below is applied at its own record, ahead of
        // the arrival's, and a header lowered by it with nothing held for the
        // arrival would read low to another core's admission in between -
        // room this row takes back a moment later. Held in full, the group
        // reads high by the departing value until the departure lands:
        // conservative, and never a false admission.
        //
        // A group move's departure is admitted first, in the same hold of
        // the latch, and held at its raise until its own record: `hold`
        // gives it back when the arrival is refused, with nothing reserved.
        Hold hold;
        std::uint64_t leaving_serial = 0;
        std::uint64_t arriving_serial = 0;
        {
            const LatchGuard guard(latch_.get());
            hold.owner_ = this;
            if (old_key != new_key) {
                auto left = AdmitDepartureLocked(a, old_key, old_contrib, txn_id, old_row,
                                                 reserved_any ? nullptr : reserver);
                if (!left.ok()) return left.status();
                leaving_serial = left.value();
                if (leaving_serial != 0) {
                    hold.items_.push_back(Hold::Item{leaving_serial, a.assertion_id});
                }
            }
            auto serial = AdmitLocked(a, new_key, check, new_contrib, txn_id, new_row, 0,
                                      reserved_any ? nullptr : reserver);
            if (!serial.ok()) return serial.status();
            arriving_serial = serial.value();
            hold.items_.push_back(Hold::Item{arriving_serial, a.assertion_id});
        }

        // The mutation is uniform whatever the case above decided: the old
        // contribution leaves, the new one arrives - and both halves are
        // entries, so header == Σ(entries) survives.
        if (Status s = ReserveOne(store, wal, txn_id, *live, old_key, /*departure=*/true,
                                  old_contrib, tuple_key, row_page, row_slot, leaving_serial);
            !s.ok()) {
            return s;
        }
        if (Status s = ReserveOne(store, wal, txn_id, *live, new_key, /*departure=*/false,
                                  new_contrib, tuple_key, row_page, row_slot, arriving_serial);
            !s.ok()) {
            return s;
        }
        hold.items_.clear();  // converted
        reserved_any = true;
    }
    return Status::OK();
}

Status AssertionEnforcer::ReserveDelete(storage::PageStore& store, wal::WalManager* wal,
                                        std::uint64_t txn_id, catalog::Oid oid,
                                        std::span<const parser::AstValue> old_row,
                                        std::uint64_t tuple_key, PageId row_page,
                                        std::uint16_t row_slot,
                                        std::span<const parser::AstValue> rearriving,
                                        std::span<const catalog::SysColumnRow> columns) {
    const std::vector<std::shared_ptr<Live>> lives = [&] {
        const LatchGuard guard(latch_.get());
        return OnLocked(oid);
    }();
    for (const std::shared_ptr<Live>& live : lives) {
        LiveAssertion& a = live->a;
        const StatusOr<std::string> key = KeyFor(a, old_row, 0);
        if (!key.ok()) return key.status();
        const StatusOr<std::int64_t> contribution = ContributionOf(a, old_row, 0);
        if (!contribution.ok()) return contribution.status();
        const std::int64_t leaving = contribution.value();

        // **A departure toward the ceiling is admitted as the arrival of the
        // opposite contribution** (§4.2): a negative summed value leaving
        // raises its group. Asked only then - the comparison is the whole
        // cost of every other departure, which takes no latch for it. Not
        // waitable: a refusal behind an undecided reservation is delivered
        // at once, and a later row's refusal leaves this statement's earlier
        // departures to its abort.
        Hold hold;
        std::uint64_t serial = 0;
        if (leaving < 0) {
            // A tuple key UPDATE's row that arrives again in the same group
            // at the same value leaves its aggregate where it was (§4.2 row
            // 2): the raise is taken back by the statement's own arrival or
            // by its abort, and a group read high in between refuses, never
            // admits.
            bool invariant = false;
            if (!rearriving.empty()) {
                const StatusOr<std::string> again_key = KeyFor(a, rearriving, 0, columns);
                if (!again_key.ok()) return again_key.status();
                const StatusOr<std::int64_t> again = ContributionOf(a, rearriving, 0);
                if (!again.ok()) return again.status();
                invariant = again_key.value() == key.value() && again.value() == leaving;
            }
            if (!invariant) {
                const LatchGuard guard(latch_.get());
                auto admitted = AdmitDepartureLocked(a, key.value(), leaving, txn_id, old_row,
                                                     /*reserver=*/nullptr);
                if (!admitted.ok()) return admitted.status();
                serial = admitted.value();
                if (serial != 0) {
                    hold.owner_ = this;
                    hold.items_.push_back(Hold::Item{serial, a.assertion_id});
                }
            }
        }
        if (Status s = ReserveOne(store, wal, txn_id, *live, key.value(), /*departure=*/true,
                                  leaving, tuple_key, row_page, row_slot, serial);
            !s.ok()) {
            return s;  // `hold` gives back what was not converted
        }
        hold.items_.clear();  // converted
    }
    return Status::OK();
}

void AssertionEnforcer::CommitTxn(std::uint64_t txn_id) {
    // CK-R2: a commit settles nothing on the page. A reservation counted in
    // the aggregate from admission (§6.2), and `kEntryReserved` means "written
    // by the reservation path", never "in flight" (CK-R1), so there is no flag
    // to clear, no record to append and no stamp to take - and so nothing here
    // that can fail. The pending list is dropped, once, whatever id it is
    // under (`EndWrite` reuses `catalog::kBootstrapXid` per statement when
    // there is no transaction manager).
    if (NothingReserved()) return;
    const LatchGuard guard(latch_.get());
    if (!lowering_txns_.empty()) {
        // Decided: what it lowered is room from here.
        if (auto pending = pending_.find(txn_id); pending != pending_.end()) {
            ForgetUndecidedLocked(txn_id, pending->second);
        }
    }
    pending_.erase(txn_id);
}

bool AssertionEnforcer::HasPending(std::uint64_t txn_id) const {
    if (NothingReserved()) return false;
    const LatchGuard guard(latch_.get());
    return pending_.count(txn_id) != 0;
}

Status AssertionEnforcer::AbortTxn(storage::PageStore& store, wal::WalManager* wal,
                                   std::uint64_t txn_id) {
    storage::RequireNoPinsHeld("AssertionEnforcer::AbortTxn");  // DX-R2
    if (NothingReserved()) return Status::OK();
    // Drain mode (BE-Q11): the pending list is taken before the loop, so an
    // unwind refused for a full pool part-way would drift the totals.
    const storage::DrainOnPressure drain(store);
    std::vector<Reservation> reservations;
    {
        const LatchGuard guard(latch_.get());
        auto pending = pending_.find(txn_id);
        if (pending == pending_.end()) return Status::OK();
        // **Taken out of the map first**: every exit below is an error
        // return, and a reservation left pending is one the next transaction
        // under this id would unwind a second time - reachable, because
        // `EndWrite` reuses `catalog::kBootstrapXid` per statement when there
        // is no transaction manager.
        reservations = std::move(pending->second);
        pending_.erase(pending);
        // Still listed by a checkpoint until each is given back (CL-R1).
        aborting_[txn_id] = reservations;
    }
    struct DoneAborting {
        AssertionEnforcer& self;
        std::uint64_t txn_id;
        const std::vector<Reservation>& reservations;
        ~DoneAborting() {
            const LatchGuard guard(self.latch_.get());
            self.aborting_.erase(txn_id);
            // Each give-back below took its reservation out of the
            // transaction's net; what an unwind refused part-way or a
            // dropped assertion left is no undecided reservation any more.
            self.ForgetUndecidedLocked(txn_id, reservations);
        }
    } done_aborting{*this, txn_id, reservations};

    // **An unwind refused part-way stops the log** (CL-Q7 (b)): the
    // reservations not yet given back stay counted in their headers while the
    // caller's `Abort` takes the rows back, and from here no record names them
    // - `aborting_` is cleared on every exit, and once `TXN_ABORT` is below a
    // later scan's start analysis no longer knows the transaction. Stopped, no
    // `TXN_ABORT` and no later checkpoint becomes durable, so the next mount
    // finds the transaction a loser in its base's active list, with its
    // reservations in that base's `ASSERT_PENDING` or folded after it, and
    // gives them back (CL-R1). A refused `Append` has stopped the log already;
    // this reaches the others - the page fetch, the entry's check, the
    // mark and the stamp. With no log there is nothing durable to repair.
    const auto unwind = [&]() -> Status {
        // Reverse order, the undo trail's own convention - not load-bearing for
        // these (removal is by name), but it keeps the compensation stream
        // reading as an unwind.
        for (auto it = reservations.rbegin(); it != reservations.rend(); ++it) {
            // **Log, then mark, then stamp** - WAL-before-data, and here the order
            // is the correctness argument rather than a convention. Marking first
            // leaves a window where the frame carries its *old*, already-durable
            // `page_lsn`, so the flush gate would let the mark out ahead of the
            // record describing it; a failing `Append` then makes that permanent,
            // and the next recovery meets a header counting a reservation whose
            // entry the page says is orphaned - `VerifyAgainstEntries` reporting
            // Corruption for a directory that this time really is wrong.
            //
            // The entry's own check is ahead of all three: it proves `(page,
            // index)` names *this* reservation's entry, not yet given back, and
            // it must run before a flag is OR'd into whatever lives at that
            // slot. The page names it - group, sign, value, mark - because an
            // enforced cabin links no entries (`ReleaseEntryLinkage`), and it
            // stays true to the mark: the page is held across both. `Unapply`
            // and the record are one step under the directory latch, for the
            // snapshot (the header's paragraph); the mark is page work and runs
            // after.
            //
            // **The page is held from before the record to after its stamp**
            // (`wal.md` §8-1), the cabin page's latch ahead of the directory
            // latch as the header orders them. Taken after the append, the
            // record existed while the page did not yet carry its mark: another
            // core's stamp in between was followed by this one, lowering
            // `page_lsn`, and a writeback copy before the mark whose clean that
            // stamp skipped moved the recLSN above the record (`WriteBack`) - a
            // checkpoint could then flush the page unmarked and publish a redo
            // start past `ASSERT_ROLLBACK`, and a crash lose the mark. A dropped
            // assertion frees no page, so the fetch ahead of the `live_` check
            // is sound.
            auto page = store.Get(it->page);
            if (!page.ok()) return page.status().WithContext("assert abort: fetching the entry page");
            auto view = BoundCabinPage::Open(page.value().bytes());
            if (!view.ok()) return view.status().WithContext("assert abort: opening the entry page");
            const auto entry = view.value().Read(it->index);
            if (!entry.ok()) return entry.status().WithContext("assert abort: reading the entry");
            if (entry.value().group_id != it->group_id ||
                entry.value().departure() != it->departure || entry.value().value != it->value ||
                !entry.value().reserved() || entry.value().orphaned()) {
                return Status::Corruption("assert abort: entry (" + std::to_string(it->page) +
                                          ", " + std::to_string(it->index) +
                                          ") is not the reservation's");
            }
            wal::Lsn stamp = wal::kNoLsn;
            {
                const LatchGuard guard(latch_.get());
                auto held = live_.find(it->assertion_id);
                if (held == live_.end()) {  // dropped mid-transaction
                    aborting_[txn_id].pop_back();
                    continue;
                }
                LiveAssertion& a = held->second->a;
                Status undone = it->departure
                                    ? a.cabin.UnapplyDeparture(it->key, it->value, it->page, it->index)
                                    : a.cabin.Unapply(it->key, it->value, it->page, it->index);
                if (!undone.ok()) return undone;
                // Given back: no longer added back to another's admission.
                if (!lowering_txns_.empty() && lowering_txns_.count(txn_id) != 0) {
                    MoveUndecidedNetLocked(txn_id, GroupRef{it->assertion_id, it->group_id},
                                           -it->signed_value());
                }
                ++a.counters.aborted;

                if (wal != nullptr) {
                    std::vector<std::byte> payload(wal::kAssertRollbackFixedSize + it->key.size());
                    wal::AssertRollbackPayload fields{};
                    fields.assertion_id = it->assertion_id;
                    fields.delta = it->value;
                    fields.index = it->index;
                    auto used = wal::EncodeAssertRollback(
                        payload, fields,
                        std::as_bytes(std::span<const char>(it->key.data(), it->key.size())));
                    if (!used.ok()) return used.status();
                    wal::RecordSpec spec{wal::RecordType::kAssertRollback, txn_id, it->page};
                    spec.flags = it->departure ? wal::kAssertRollbackFlagDeparture : 0;
                    auto rec = wal->Append(spec, payload);
                    if (!rec.ok()) return rec.status();
                    stamp = rec.value();
                }
                // Given back and logged in one hold, so a checkpoint sees it listed
                // exactly while its header still counts it (CL-R1).
                aborting_[txn_id].pop_back();
            }

            // The entry bytes stay - the slot is the recorded leak that rides on
            // purge - but they are marked, so a rebuild scanning only these pages
            // reaches the same directory this `Unapply` just produced
            // (`storage/cabin_bound_page.hpp`'s `kEntryOrphaned`, the AS6b decision
            // in `docs/spec/assertion.md` §7). Unconditional, not `wal != nullptr`:
            // the mark is a data change, and skipping it without a log would leave
            // a page the next scan misreads.
            if (Status s = view.value().MarkOrphaned(it->index); !s.ok()) {
                return s.WithContext("assert abort: marking the entry orphaned");
            }

            if (stamp != wal::kNoLsn) {
                if (Status s = store.StampPageLsn(it->page, stamp); !s.ok()) return s;
            }
        }
        return Status::OK();
    };
    Status unwound = unwind();
    if (!unwound.ok() && wal != nullptr) (void)wal->stream()->FailStop(unwound);
    return unwound;
}

}  // namespace kds::exec
