#pragma once

// sim/oracle.hpp — the reference model (bench/workplan-teststrategy SIM03,
// grown by SIM06). The dumbest thing that can be right: per relation a
// std::map<tuple key, Row>, updated on every **acknowledged** write, queried on
// every read. It never sees the engine's internals and it does not know the
// feature toggles exist — divergence from it is the definition of a wrong
// answer.
//
// MarkSynced() snapshots the acknowledged state; the crash loop reconciles
// a restarted instance against the snapshot (what SYNC promised) and the
// full state (what recovery promises).
//
// **Transactions** (SIM06) are a pending write-set and nothing more: BEGIN
// copies the committed state aside, every write lands in the copy, COMMIT
// makes the copy the committed state and ROLLBACK drops it. Reads inside
// the transaction see the copy, which is own-writes visibility, and that
// is exactly enough for the single session this harness drives. Multi-
// session semantics are S-3's job and want a history checker, not a
// smarter map.
//
// **Two kinds of unknown**, both introduced by fault injection (SIM05),
// both meaning "this row is nobody's to assert on":
//
//   *Unnamed rows* — an INSERT the engine answered with an error. Its
//   commit record may have reached the device, so the row may be there or
//   not, and **no id was ever reported**. What identifies it afterwards is
//   therefore the one thing that stays true: its id is not one the engine
//   ever named. So a relation with an errored INSERT outstanding permits
//   rows whose id it never issued, and never requires them.
//
//   Keying that on the row's *content* instead was wrong twice, and both
//   ways were live: an errored INSERT's ghost that a later acknowledged
//   `UPDATE` moved off its inserted (v, name) stopped being permitted and
//   read as a fabrication (a false alarm the fault corpus hit on four of
//   five seeds), and an accepted row whose content merely *collided* with
//   an errored insert's became excusable when the restart lost it (a real
//   loss, silently forgiven). An id the oracle issued is always the
//   oracle's to assert on; an id it never issued never is.
//
//   *Unchecked ids* — a write whose id **is** known but whose outcome is
//   not: an errored UPDATE or DELETE, or every row a transaction touched
//   when its COMMIT answered an error. Those ids drop out of both sides of
//   every comparison from then on.

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace kds::sim {

struct OracleRow {
    std::int64_t v = 0;
    std::string name;

    bool operator==(const OracleRow&) const = default;
};

class Oracle {
public:
    using TableRows = std::map<std::uint64_t, OracleRow>;

    // `id = key` when by_tuple_key, else `v = v`. The two shapes UPDATE and
    // DELETE are generated with (sim/workload.hpp).
    struct Predicate {
        bool by_tuple_key = true;
        std::uint64_t key = 0;
        std::int64_t v = 0;
    };

    // What an UPDATE's SET assigns. The tuple key is never assignable
    // (invariant 11), so there are exactly two columns to choose between.
    struct Assignment {
        bool set_name = false;
        std::int64_t v = 0;
        std::string name;
    };

    void CreateTable(const std::string& table) {
        tables_[table];
        if (in_txn_) working_[table];
    }
    bool HasTable(const std::string& table) const { return tables_.count(table) != 0; }

    // **DROP TABLE** (BF-R12). Committed - by autocommit, or by the
    // transaction's COMMIT - the relation leaves the checked set and is
    // remembered with the rows it held, because a drop is acknowledged
    // before it is durable: a crash before the next SYNC may bring it back,
    // holding exactly those. A rollback keeps it. `indeterminate` is a drop
    // answered with an error, whose outcome is unknown either way.
    struct Dropped {
        TableRows rows;
        bool synced = false;
        bool indeterminate = false;
    };
    void DropTable(const std::string& table, bool indeterminate = false) {
        if (in_txn_) {
            working_.erase(table);
            txn_dropped_.push_back(table);
            return;
        }
        Forget(table, indeterminate);
    }
    const std::map<std::string, Dropped>& dropped() const { return dropped_; }

    // ---- Transactions ---------------------------------------------------

    bool in_txn() const noexcept { return in_txn_; }
    void Begin() {
        working_ = tables_;
        touched_.clear();
        in_txn_ = true;
    }
    void Commit() {
        for (const std::string& table : txn_dropped_) Forget(table, /*indeterminate=*/false);
        txn_dropped_.clear();
        tables_ = std::move(working_);
        working_.clear();
        touched_.clear();
        for (auto& [table, ids] : pending_) consumed_[table].insert(ids.begin(), ids.end());
        pending_.clear();
        in_txn_ = false;
    }
    void Rollback() {
        txn_dropped_.clear();
        working_.clear();
        touched_.clear();
        pending_.clear();  // a rolled-back key was never a committed tuple's (W12)
        in_txn_ = false;
    }
    // The transaction's outcome is unknown — its COMMIT answered an error.
    // Every row it touched stops being anyone's to assert on. When it was the
    // COMMIT that erred, the drops it made may have committed with it: each
    // is an indeterminate drop, as an errored autocommit drop is. (A ROLLBACK
    // that erred cannot have committed one, and the stream names that
    // relation again once its own ROLLBACK undoes the drop.)
    void Abandon(bool commit_unknown = false) {
        for (const auto& [table, ids] : touched_) {
            for (const std::uint64_t id : ids) unchecked_[table].insert(id);
        }
        if (commit_unknown) {
            for (const std::string& table : txn_dropped_) Forget(table, /*indeterminate=*/true);
        }
        Rollback();
    }

    // ---- Writes ---------------------------------------------------------

    void ApplyInsert(const std::string& table, std::uint64_t id, OracleRow row) {
        Live()[table][id] = std::move(row);
        // Every id the engine ever named, including one a later DELETE or a
        // ROLLBACK removed - either may be named again (W12; KEY-AA-001-S2
        // for the deleted one), and it is in this set either way - so this is exactly
        // the complement of "a row the engine never named", which is what an
        // errored INSERT can leave.
        issued_[table].insert(id);
        // Carried by a committed tuple once it commits: at once in
        // autocommit, at the transaction's commit otherwise.
        (in_txn_ ? pending_ : consumed_)[table].insert(id);
        Touch(table, id);
    }

    // **What a named key's INSERT must answer** (BD-R5,
    // `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`, as
    // KEY-AA-001-S2 lifted K1): placed where it sorts, refused as a
    // duplicate - a key a live row carries, the open transaction's own
    // included, and no other: a deleted key is free - or as exhausted,
    // outside [1, kMaxKeystoneId]. `kEither` where the oracle cannot know:
    // the key, or an INSERT whose id was never named, is unchecked.
    enum class NamedOutcome : std::uint8_t { kPlaced, kDuplicate, kExhausted, kEither };
    NamedOutcome Named(const std::string& table, std::uint64_t key) const;
    // Whether a committed tuple once carried `key` and no purge freed it
    // since: with no live row at it, the key is a deleted one, and a named
    // INSERT placed there is a rebind (KEY-AA-001-S2) - what the loop counts
    // to show the stream exercised one.
    bool CarriedOnce(const std::string& table, std::uint64_t key) const {
        const auto it = consumed_.find(table);
        return it != consumed_.end() && it->second.count(key) != 0;
    }

    // **What a `PURGE` of `[lo, hi]` must answer** (BH PU2, PU3), in
    // autocommit: the keys it frees - every key a committed tuple once
    // carried that no live row carries now - or, for a window of one live
    // key, the refusal. `checkable` is false where an unknown could change
    // either: an unchecked key in the window, or an errored INSERT whose
    // row may sit in it.
    struct PurgeExpect {
        bool checkable = true;
        bool live = false;  // one-key window, live: refused
        std::vector<std::uint64_t> keys;
    };
    PurgeExpect ExpectPurge(const std::string& table, std::uint64_t lo, std::uint64_t hi) const;
    // An acknowledged purge: its keys are free again, so a named INSERT of
    // one is placed (the oracle's whole change for BH).
    void ApplyPurge(const std::string& table, const std::vector<std::uint64_t>& keys) {
        for (const std::uint64_t key : keys) consumed_[table].erase(key);
    }
    // A purge whose outcome is unknown - it errored, or the window held an
    // unknown: each key it could have freed may be free or bound.
    void NotePurgeUnknown(const std::string& table, std::uint64_t lo, std::uint64_t hi);

    // Rows the predicate matches, which is what the engine's `UPDATED <n>`
    // / `DELETED <n>` is compared against.
    std::size_t ApplyUpdate(const std::string& table, const Predicate& where,
                            const Assignment& set);
    std::size_t ApplyDelete(const std::string& table, const Predicate& where);

    // ---- Unknown outcomes -----------------------------------------------

    // An INSERT the engine answered with an error: from here on this
    // relation may hold rows whose id it never named.
    void NoteIndeterminate(const std::string& table) { ++indeterminate_[table]; }
    void NoteUnchecked(const std::string& table, std::uint64_t id) {
        unchecked_[table].insert(id);
    }
    // Every id the predicate matches right now — what an errored UPDATE or
    // DELETE has to mark, since either outcome is possible.
    std::vector<std::uint64_t> Matching(const std::string& table,
                                        const Predicate& where) const;

    // Whether a mutation's reported row count can be compared at all.
    // Once a relation holds an unknown, most counts cannot: a predicate on
    // a *value* may match a row whose fate the oracle does not know. A
    // predicate on the **tuple key** names one row, so it stays checkable as long
    // as that one id is not itself unknown — which is 70% of the mutations
    // the generator emits, and the difference between the sharpest
    // assertion in the harness running on 6% of them and on most.
    bool CountCheckable(const std::string& table, const Predicate& where) const;

    // Whether a rendered "<id>,<v>,<name>" row is one no comparison may
    // rest on: its id is unchecked, or the relation has an errored INSERT
    // outstanding and this id is one the engine never named.
    bool Ignorable(const std::string& table, std::string_view rendered) const;

    // False on every run with no faults, which is what keeps the exact
    // comparison the common path.
    bool has_unknowns() const noexcept {
        return !indeterminate_.empty() || !unchecked_.empty();
    }
    // Per relation, which is the granularity a row count needs: one
    // relation's unknown says nothing about another's.
    bool has_unknowns(const std::string& table) const {
        return indeterminate_.count(table) != 0 || unchecked_.count(table) != 0;
    }

    void MarkSynced() {
        synced_ = tables_;
        for (auto& [table, drop] : dropped_) drop.synced = true;
    }

    // The committed state. A transaction in flight is deliberately not
    // visible here: this is what a crash would leave and what the restart
    // is reconciled against.
    const std::map<std::string, TableRows>& tables() const { return tables_; }
    const std::map<std::string, TableRows>& synced() const { return synced_; }

    // Expected result rows, rendered exactly as the wire renders them for
    // `SELECT id, v, name`: "<id>,<v>,<name>", ascending id.
    static std::string Render(std::uint64_t id, const OracleRow& row) {
        return std::to_string(id) + "," + std::to_string(row.v) + "," + row.name;
    }

    std::vector<std::string> ExpectTupleKey(const std::string& table, std::uint64_t key) const;
    std::vector<std::string> ExpectRange(const std::string& table, std::uint64_t lo,
                                         std::uint64_t hi) const;
    std::vector<std::string> ExpectFilter(const std::string& table, std::int64_t v) const;
    // The committed state of one relation, unchecked ids dropped.
    std::vector<std::string> ExpectAll(const std::string& table) const;

    // A relation as reads see it now - the open transaction's copy inside
    // one - for the reads the loop answers from whole relations (BS-S6:
    // joins, groups, orders, subqueries). Null if the oracle has none.
    const TableRows* Rows(const std::string& table) const {
        const auto& live = Live();
        const auto it = live.find(table);
        return it == live.end() ? nullptr : &it->second;
    }

private:
    // The view writes land in and reads are answered from: the pending
    // copy while a transaction is open, the committed state otherwise.
    std::map<std::string, TableRows>& Live() { return in_txn_ ? working_ : tables_; }
    const std::map<std::string, TableRows>& Live() const {
        return in_txn_ ? working_ : tables_;
    }

    void Touch(const std::string& table, std::uint64_t id) {
        if (in_txn_) touched_[table].insert(id);
    }

    bool IsUnchecked(const std::string& table, std::uint64_t id) const;
    std::vector<std::uint64_t> MaybeFreed(const std::string& table, std::uint64_t lo,
                                          std::uint64_t hi, bool unknown) const;

    std::map<std::string, TableRows> tables_;
    std::map<std::string, TableRows> synced_;

    bool in_txn_ = false;
    std::map<std::string, TableRows> working_;
    std::map<std::string, std::set<std::uint64_t>> touched_;

    std::map<std::string, std::set<std::uint64_t>> issued_;
    // Keys a committed tuple once carried (BD-R4), whatever deleted them
    // since - what a `PURGE` window counts where no live row carries one;
    // `Named` no longer reads them, a deleted key being free
    // (KEY-AA-001-S2) - and the open transaction's own, joining them if it
    // commits.
    std::map<std::string, std::set<std::uint64_t>> consumed_;
    std::map<std::string, std::set<std::uint64_t>> pending_;
    std::map<std::string, std::size_t> indeterminate_;
    std::map<std::string, std::set<std::uint64_t>> unchecked_;
    std::map<std::string, Dropped> dropped_;
    std::vector<std::string> txn_dropped_;

    // The committed relation leaves the checked set, remembered with the
    // rows it held.
    void Forget(const std::string& table, bool indeterminate) {
        auto it = tables_.find(table);
        dropped_[table] = Dropped{it != tables_.end() ? it->second : TableRows{}, false,
                                  indeterminate};
        if (it != tables_.end()) tables_.erase(it);
    }
};

}  // namespace kds::sim
