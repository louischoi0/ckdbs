#include "sim/loop.hpp"

#include "kds/server/volume_census.hpp"
#include "kds/storage/page_header.hpp"
#include "kds/exec/assertion_check.hpp"
#include "kds/exec/bound_cabin.hpp"
#include "kds/parser/ast.hpp"
#include "kds/server/page_reclaim.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <utility>

#include "sim/faults.hpp"
#include "sim/instance.hpp"
#include "sim/integrity.hpp"
#include "sim/standby.hpp"
#include "sim/oracle.hpp"
#include "sim/reply.hpp"

namespace kds::sim {

const char* PowerCutName(PowerCut cut) {
    switch (cut) {
        case PowerCut::kNone: return "none";
        case PowerCut::kLog: return "log";
    }
    return "unknown";
}

std::optional<PowerCut> ParsePowerCut(std::string_view name) {
    for (const PowerCut cut : {PowerCut::kNone, PowerCut::kLog}) {
        if (name == PowerCutName(cut)) return cut;
    }
    return std::nullopt;
}

const char* SimModeName(SimMode mode) {
    switch (mode) {
        case SimMode::kClean: return "clean";
        case SimMode::kSyncCrash: return "sync-crash";
        case SimMode::kCrash: return "crash";
    }
    return "unknown";
}

std::optional<SimMode> ParseSimMode(std::string_view name) {
    for (const SimMode mode : {SimMode::kClean, SimMode::kSyncCrash, SimMode::kCrash}) {
        if (name == SimModeName(mode)) return mode;
    }
    return std::nullopt;
}

std::string FeatureToggles::Describe() const {
    std::string out;
    out += waystone ? "waystone" : "-";
    out += cabins ? "/cabins" : "/-";
    out += access_statistics ? "/access" : "/-";
    out += read_off_reactor ? "/offreactor" : "/-";
    return out;
}

std::string SimVerdict::Summary(const SimConfig& config) const {
    std::string out = ok ? "SIM ok" : "SIM FAIL";
    out += " seed=" + std::to_string(config.seed);
    out += " mode=";
    out += SimModeName(config.mode);
    out += " profile=";
    out += ProfileName(config.profile);
    out += " iterations=" + std::to_string(iterations_run);
    out += " ops=" + std::to_string(ops_run);
    out += " reads=" + std::to_string(reads_checked);
    if (warms != 0) {
        out += " warms=" + std::to_string(warms) + " warm_keys_read=" +
               std::to_string(warm_keys_read) + " warm_pages=" + std::to_string(warm_pages) +
               " warm_pages_used=" + std::to_string(warm_pages_used) +
               " warm_relation_drops=" + std::to_string(warm_relation_drops);
    }
    if (writes_checked != 0) out += " writes=" + std::to_string(writes_checked);
    if (transactions != 0) out += " txns=" + std::to_string(transactions);
    if (read_only_transactions != 0) {
        out += " read_only_txns=" + std::to_string(read_only_transactions);
    }
    if (locking_reads != 0) out += " locking_reads=" + std::to_string(locking_reads);
    if (config.faults != FaultProfile::kNone || config.nth_fault.has_value()) {
        out += " faults=";
        out += config.nth_fault.has_value() ? "nth:" + config.nth_fault->Describe()
                                            : std::string(FaultProfileName(config.faults));
        out += " armed=" + std::to_string(faults_armed);
        out += " fired=" + std::to_string(faults_fired);
        out += " errored_ops=" + std::to_string(errored_ops);
        if (reads_skipped != 0) out += " reads_skipped=" + std::to_string(reads_skipped);
        if (counts_skipped != 0) out += " counts_skipped=" + std::to_string(counts_skipped);
        if (ops_on_lost_relation != 0) {
            out += " ops_on_lost_relation=" + std::to_string(ops_on_lost_relation);
        }
    }
    if (named_placed + named_duplicate + named_exhausted != 0) {
        out += " named=" + std::to_string(named_placed) + "/" +
               std::to_string(named_duplicate) + "/" + std::to_string(named_exhausted) +
               "(placed/dup/exhausted) rebound=" + std::to_string(named_rebound);
    }
    if (config.heap) out += " slots_reused=" + std::to_string(slots_reused);
    if (column_steps != 0) {
        out += " column_steps=" + std::to_string(column_steps) +
               " columns_cleaned=" + std::to_string(columns_cleaned);
    }
    if (conversions + conversions_refused != 0) {
        out += " conversions=" + std::to_string(conversions) + "/" +
               std::to_string(conversions_refused) + "(done/refused)";
    }
    if (checkpoints != 0) {
        out += " checkpoints=" + std::to_string(checkpoints) + " recycles=" +
               std::to_string(recycles) + " segments_recycled=" + std::to_string(segments_recycled) +
               " crashes_reviving_segments=" + std::to_string(crashes_reviving_segments) +
               " abandoned_checkpoints=" + std::to_string(abandoned_checkpoints);
    }
    if (unasked_purged_entries != 0) {
        out += " unasked_purged_entries=" + std::to_string(unasked_purged_entries);
    }
    if (unasked_retired_rows != 0) {
        out += " unasked_retired_rows=" + std::to_string(unasked_retired_rows);
    }
    if (head_entries_purged != 0) {
        out += " head_entries_purged=" + std::to_string(head_entries_purged);
    }
    if (config.seed % 8 == 3) {
        out += " unlinked=" + std::to_string(leaves_unlinked) +
               " freed=" + std::to_string(leaves_freed);
    }
    if (owed_released != 0) out += " owed_released=" + std::to_string(owed_released);
    if (varheap_set_back != 0) out += " varheap_set_back=" + std::to_string(varheap_set_back);
    if (varheap_filled != 0) out += " varheap_filled=" + std::to_string(varheap_filled);
    if (varheap_handed != 0) out += " varheap_handed=" + std::to_string(varheap_handed);
    if (mounts_refused != 0) out += " mounts_refused=" + std::to_string(mounts_refused);
    if (volume_censuses != 0) {
        out += " volume_censuses=" + std::to_string(volume_censuses) +
               " unreached=" + std::to_string(volume_unreached);
        if (!volume_unreached_by_class.empty()) {
            out += "(";
            bool first = true;
            for (const auto& [name, n] : volume_unreached_by_class) {
                out += (first ? "" : ",") + name + ":" + std::to_string(n);
                first = false;
            }
            out += ")";
        }
        out += " undo_unprovable=" + std::to_string(volume_unprovable) +
               " census_incomplete=" + std::to_string(volume_incomplete);
    }
    if (derived_reads != 0 || indexes_created != 0) {
        out += " derived_reads=" + std::to_string(derived_reads) +
               " indexes=" + std::to_string(indexes_created);
    }
    if (constraint_refusals != 0 || constraint_admissions != 0) {
        out += " constraint_refusals=" + std::to_string(constraint_refusals) +
               " constraint_admissions=" + std::to_string(constraint_admissions);
    }
    if (keyed_placed + keyed_held + keys_moved != 0) {
        out += " keyed=" + std::to_string(keyed_placed) + "/" + std::to_string(keyed_held) + "/" +
               std::to_string(keys_moved) + "(placed/held/moved)";
    }
    if (log_cuts != 0) out += " log_cuts=" + std::to_string(log_cuts);
    if (page_cuts != 0) {
        out += " page_cuts=" + std::to_string(page_cuts) + " unsynced_pages=" +
               std::to_string(unsynced_pages) + " kept_pages=" + std::to_string(kept_pages) +
               " in_flight_pages=" + std::to_string(in_flight_pages) +
               " tears=" + std::to_string(tears) + " tears_refused=" + std::to_string(tears_refused) +
               " tears_healed=" + std::to_string(tears_healed);
    }
    if (fail_stops != 0) {
        out += " fail_stops=" + std::to_string(fail_stops);
    }
    if (backups_restored != 0) out += " backups_restored=" + std::to_string(backups_restored);
    if (standbys_checked != 0) {
        out += " standbys_checked=" + std::to_string(standbys_checked) +
               " standby_segments=" + std::to_string(standby_segments);
    }
    if (config.pool_bodies) out += " bodies_taken=" + std::to_string(bodies_taken);
    if (assertion_totals_checked != 0) {
        out += " assertion_totals_checked=" + std::to_string(assertion_totals_checked);
    }
    if (assertion_unenforcing != 0) {
        out += " assertion_unenforcing=" + std::to_string(assertion_unenforcing);
    }
    if (assertion_lost != 0) out += " assertion_lost=" + std::to_string(assertion_lost);
    if (gated_missing_rows != 0) {
        out += " gated_missing_rows=" + std::to_string(gated_missing_rows) + " [GATED: recovery]";
    }
    if (unlogged_ddl_lost_tables != 0) {
        out += " unlogged_ddl_lost_tables=" + std::to_string(unlogged_ddl_lost_tables);
    }
    if (!ok) out += "\n  " + detail;
    return out;
}

namespace {

// The last few fault events, so a failure names what provoked it (SIM05).
// A ring rather than a full log: the interesting window is the handful of
// events before the failure, and a 2000-op fault run's whole schedule in
// every verdict line would bury it.
class FaultTrace {
public:
    void Note(std::string event) {
        recent_.push_back(std::move(event));
        if (recent_.size() > kKeep) recent_.erase(recent_.begin());
    }

    std::string Tail() const {
        if (recent_.empty()) return {};
        std::string out = " [";
        for (const std::string& event : recent_) out += event + "; ";
        out.pop_back();
        out.back() = ']';
        return out;
    }

private:
    static constexpr std::size_t kKeep = 8;
    std::vector<std::string> recent_;
};

// Everything one iteration threads through its helpers. A struct rather
// than nine parameters: the set grew with the fault schedule and again
// with transactions, and every helper wants most of it.
struct Iteration {
    SimInstance& instance;
    Oracle& oracle;
    SimVerdict& verdict;
    const SimConfig& config;
    std::size_t index = 0;
    FaultTrace trace{};

    // Transaction state as the *replies* report it, never as the generator
    // assumes it: under injection a BEGIN can fail, and a loop that trusted
    // the generator would then apply a whole transaction's writes to an
    // oracle the engine never opened one for.
    bool txn_open = false;
    // **The client rolled the stream's transaction back before its end**: a
    // constraint refusal, a refused named key or an absorbed error poisoned
    // it. The stream does not know and goes on drawing the transaction's ops;
    // a client that has rolled back sends none of them - run in autocommit, a
    // drawn DROP would commit and the stream's ROLLBACK then revive the table
    // in the workload's books - so they are skipped up to its COMMIT or
    // ROLLBACK (`ExecuteOp`).
    bool txn_poisoned = false;
    // The mount that stood ran under an at-mount fault that fired: what it
    // left unenforcing or lost is the fault's, not a defect (`ReconcileAssertion`).
    bool mount_faulted = false;

    // **The census's ledger** (BF-R12): each committed drop's oid, with every
    // page its roots reached at the commit and that page's owner, taken by
    // the reclaim's own walk. The open transaction's drops wait for its
    // COMMIT.
    std::map<std::uint64_t, std::vector<std::pair<PageId, std::uint64_t>>> ledger;
    std::vector<std::uint64_t> txn_drop_oids;

    // Where each INSERT was answered (`SimVerdict::slots_reused`).
    std::set<std::string> placed_at;

    // The page a power loss tore, which the restart may refuse.
    std::optional<PageId> torn_page;
    // The torn page is one DB heals: refusing it is a failure (CutPower).
    bool tear_healable = false;

    // Whether the asserted relation's assertion stands (BS-A12): declared
    // only by its acknowledged CREATE - one a fault refused may or may not
    // have landed, and a shrunk case may have no CREATE at all.
    enum class Declared : std::uint8_t { kAbsent, kPresent, kUnknown };
    Declared assertion = Declared::kAbsent;

    bool faults_on() const { return config.faults_on(); }
};

// First failure wins; everything after it is noise from the same cause.
void Fail(Iteration& it, std::string detail) {
    if (!it.verdict.ok) return;
    it.verdict.ok = false;
    it.verdict.detail = "seed=" + std::to_string(it.config.seed) +
                        " iteration=" + std::to_string(it.index) + ": " + std::move(detail) +
                        it.trace.Tail();
}

std::vector<std::string> RowsOf(const std::string& reply) {
    std::vector<std::string> lines = SplitEscapedLines(reply);
    return {lines.begin() + 1, lines.end()};
}

// "UPDATED 7" / "DELETED 0" -> 7 / 0.
std::optional<std::size_t> ParseCount(const std::string& reply, std::string_view verb) {
    if (reply.compare(0, verb.size(), verb) != 0) return std::nullopt;
    std::size_t n = 0;
    bool any = false;
    for (std::size_t i = verb.size(); i < reply.size(); ++i) {
        if (reply[i] < '0' || reply[i] > '9') break;
        n = n * 10 + static_cast<std::size_t>(reply[i] - '0');
        any = true;
    }
    if (!any) return std::nullopt;
    return n;
}

// Rows the read returned that the oracle neither expects nor has an
// unknown outcome for. Order is preserved, so an ordered comparison
// survives the filter.
std::vector<std::string> WithoutUnknowns(const std::vector<std::string>& actual,
                                         const std::vector<std::string>& expected,
                                         const Oracle& oracle, const std::string& table) {
    std::multiset<std::string> unmatched(expected.begin(), expected.end());
    std::vector<std::string> kept;
    kept.reserve(actual.size());
    for (const std::string& row : actual) {
        const auto it = unmatched.find(row);
        if (it != unmatched.end()) {
            unmatched.erase(it);
            kept.push_back(row);
            continue;
        }
        if (oracle.Ignorable(table, row)) continue;  // may or may not exist
        kept.push_back(row);
    }
    return kept;
}

// A read must agree with the oracle. Scans are compared order-insensitively
// (sorted), a tuple key point read exactly — the SIM03 contract. Under fault
// injection a row whose write's outcome is unknown is permitted but never
// required (sim/oracle.hpp).
bool ReadAgrees(const std::string& reply, std::vector<std::string> expected, bool ordered,
                const Oracle& oracle, const std::string& table, std::string& why) {
    if (IsErr(reply)) {
        why = "read answered an error: " + reply;
        return false;
    }
    std::vector<std::string> actual = RowsOf(reply);
    if (!ordered) {
        std::sort(actual.begin(), actual.end());
        std::sort(expected.begin(), expected.end());
    }
    if (actual == expected) return true;
    if (oracle.has_unknowns()) {
        actual = WithoutUnknowns(actual, expected, oracle, table);
        if (actual == expected) return true;
    }
    why = "expected " + std::to_string(expected.size()) + " row(s), got " +
          std::to_string(actual.size());
    const std::size_t n = std::min(actual.size(), expected.size());
    for (std::size_t i = 0; i < n; ++i) {
        if (actual[i] != expected[i]) {
            why += "; first divergence at row " + std::to_string(i) + ": expected '" +
                   expected[i] + "', got '" + actual[i] + "'";
            break;
        }
    }
    return false;
}

// One read op. Returns false only on a real disagreement — an error reply
// is a failure without faults, and with them it never reaches here.
bool CheckRead(Iteration& it, const Op& op, const std::string& reply,
               std::vector<std::string> expected, bool ordered, std::size_t op_index) {
    if (it.faults_on() && !it.oracle.HasTable(op.table)) {
        // A relation whose CREATE was answered with an error is not in the
        // oracle, so there is nothing to compare against; the engine may
        // legally have it either way.
        ++it.verdict.reads_skipped;
        return true;
    }
    std::string why;
    if (!ReadAgrees(reply, std::move(expected), ordered, it.oracle, op.table, why)) {
        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + why);
        return false;
    }
    ++it.verdict.reads_checked;
    if (op.sql.ends_with(" FOR UPDATE")) ++it.verdict.locking_reads;
    return true;
}

// **A read answered from whole relations** (BS-S6): a join, a grouping, an
// order and a subquery, each computed from the oracle's rows. Only where both
// relations are exact - an unknown row could join, group or order anywhere,
// so a relation holding one skips the read rather than guessing.
bool CheckDerived(Iteration& it, const Op& op, const std::string& reply, std::size_t op_index) {
    const bool two = op.kind == Op::Kind::kSelectJoin || op.kind == Op::Kind::kSelectSubquery;
    const Oracle::TableRows* a = it.oracle.Rows(op.table);
    const Oracle::TableRows* b = two ? it.oracle.Rows(op.name) : a;
    if (a == nullptr || b == nullptr || it.oracle.has_unknowns(op.table) ||
        (two && it.oracle.has_unknowns(op.name))) {
        if (it.faults_on()) {
            ++it.verdict.reads_skipped;
            return true;
        }
        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: the oracle has no " +
                     "exact relation to answer it from");
        return false;
    }
    std::vector<std::string> expected;
    bool ordered = false;
    switch (op.kind) {
        case Op::Kind::kSelectJoin:
            for (const auto& [xid, x] : *a) {
                if (xid < op.lo || xid > op.hi) continue;
                for (const auto& [yid, y] : *b) {
                    if (x.v == y.v) expected.push_back(std::to_string(xid) + "," + std::to_string(yid));
                }
            }
            break;
        case Op::Kind::kSelectAggregate: {
            struct Group {
                std::size_t count = 0;
                std::uint64_t min = 0;
                std::uint64_t max = 0;
            };
            std::map<std::int64_t, Group> groups;
            for (const auto& [id, row] : *a) {
                Group& g = groups[row.v];
                g.min = g.count == 0 ? id : std::min(g.min, id);
                g.max = std::max(g.max, id);
                ++g.count;
            }
            for (const auto& [v, g] : groups) {
                expected.push_back(std::to_string(v) + "," + std::to_string(g.count) + "," +
                                   std::to_string(g.min) + "," + std::to_string(g.max));
            }
            break;
        }
        case Op::Kind::kSelectOrdered: {
            std::vector<std::pair<std::int64_t, std::uint64_t>> by;
            for (const auto& [id, row] : *a) {
                if (op.lo == 3 && id < op.hi) continue;
                by.emplace_back(row.v, id);
            }
            std::sort(by.begin(), by.end(), [&op](const auto& l, const auto& r) {
                if (op.lo == 3) return l.second < r.second;
                if (op.lo == 1) return l.second > r.second;  // id DESC
                if (l.first != r.first) return l.first > r.first;
                return op.lo == 2 ? l.second > r.second : l.second < r.second;
            });
            for (std::size_t i = 0; i < by.size() && i < op.key; ++i) {
                expected.push_back(std::to_string(by[i].second) + "," + std::to_string(by[i].first));
            }
            ordered = true;
            break;
        }
        default: {  // kSelectSubquery
            std::set<std::int64_t> vs;
            for (const auto& [id, row] : *b) vs.insert(row.v);
            for (const auto& [id, row] : *a) {
                if (vs.count(row.v) != 0) expected.push_back(std::to_string(id));
            }
            break;
        }
    }
    if (IsErr(reply)) {
        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
        return false;
    }
    std::vector<std::string> actual = RowsOf(reply);
    if (!ordered) {
        std::sort(actual.begin(), actual.end());
        std::sort(expected.begin(), expected.end());
    }
    if (actual != expected) {
        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: expected " +
                     std::to_string(expected.size()) + " row(s), got " +
                     std::to_string(actual.size()) + ": " + reply.substr(0, 400));
        return false;
    }
    ++it.verdict.reads_checked;
    ++it.verdict.derived_reads;
    return true;
}

Oracle::Predicate PredicateOf(const Op& op) {
    return Oracle::Predicate{op.by_tuple_key, op.key, op.pred_v, op.key_hi};
}

// **What a constrained write must answer** (BS-S6, BS-A12): the foreign key
// refuses a child whose `v` names no parent and a parent's delete while a
// child names it; the assertion refuses a write that would leave more than
// `kAssertBound` rows at one `v`. `kFree` for every write no constraint
// governs, `kUnknown` where an unknown row could change the answer.
enum class Refusal : std::uint8_t { kFree, kAdmit, kRefuse, kUnknown };

Refusal ConstraintRefusal(const Iteration& it, const Op& op) {
    const Oracle& o = it.oracle;
    if (op.table == kFkChild && op.kind == Op::Kind::kInsert) {
        const Oracle::TableRows* parents = o.Rows(kFkParent);
        if (parents == nullptr || o.has_unknowns(kFkParent)) return Refusal::kUnknown;
        const bool named = op.v > 0 && parents->count(static_cast<std::uint64_t>(op.v)) != 0;
        return named ? Refusal::kAdmit : Refusal::kRefuse;
    }
    if (op.table == kFkParent && op.kind == Op::Kind::kDelete) {
        const Oracle::TableRows* parents = o.Rows(kFkParent);
        const Oracle::TableRows* children = o.Rows(kFkChild);
        if (parents == nullptr || children == nullptr || o.has_unknowns(kFkParent) ||
            o.has_unknowns(kFkChild)) {
            return Refusal::kUnknown;
        }
        if (parents->count(op.key) == 0) return Refusal::kAdmit;  // DELETED 0
        for (const auto& [id, child] : *children) {
            if (child.v == static_cast<std::int64_t>(op.key)) return Refusal::kRefuse;
        }
        return Refusal::kAdmit;
    }
    if (op.table == kAsserted && (op.kind == Op::Kind::kInsert ||
                                  (op.kind == Op::Kind::kUpdate && !op.set_name))) {
        if (it.assertion == Iteration::Declared::kAbsent) return Refusal::kFree;
        if (it.assertion == Iteration::Declared::kUnknown) return Refusal::kUnknown;
        // Inside a transaction the committed rows the oracle holds are not
        // what the assertion reads - its own pending writes count too - so the
        // answer is taken either way (`AssertedTxnWrite`, CL-Q5 (a)).
        if (it.txn_open) return Refusal::kUnknown;
        const Oracle::TableRows* asserted = o.Rows(kAsserted);
        if (asserted == nullptr || o.has_unknowns(kAsserted)) return Refusal::kUnknown;
        std::size_t at_v = 0;     // rows already at the written value
        std::size_t arriving = 0;  // rows the write moves there
        for (const auto& [id, row] : *asserted) {
            if (row.v == op.v) ++at_v;
        }
        if (op.kind == Op::Kind::kInsert) {
            arriving = 1;
        } else {
            for (const auto& [id, row] : *asserted) {
                const bool matches =
                    op.by_tuple_key
                        ? (op.key_hi != 0 ? id >= op.key && id < op.key_hi : id == op.key)
                        : row.v == op.pred_v;
                if (matches && row.v != op.v) ++arriving;
            }
        }
        if (arriving == 0) return Refusal::kAdmit;
        return at_v + arriving > kAssertBound ? Refusal::kRefuse : Refusal::kAdmit;
    }
    return Refusal::kFree;
}

bool IsConstraintRefusal(const std::string& reply) {
    return reply.rfind("ERR FK_VIOLATION", 0) == 0 || reply.rfind("ERR ASSERTION_VIOLATION", 0) == 0;
}


// A mutation's row count is the sharpest single assertion the harness
// makes: the engine's own count of what it touched, against a map that has
// been tracking the same rows all along. What can stop it is an unknown
// the predicate might match — which for a tuple key predicate is one id and for a
// value predicate is any of them (Oracle::CountCheckable).
bool CheckCount(Iteration& it, const Op& op, const std::string& reply, std::string_view verb,
                std::size_t expected, std::size_t op_index) {
    const std::optional<std::size_t> reported = ParseCount(reply, verb);
    if (!reported.has_value()) {
        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
        return false;
    }
    if (!it.oracle.CountCheckable(op.table, PredicateOf(op))) {
        ++it.verdict.counts_skipped;
        return true;
    }
    if (*reported != expected) {
        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: the engine reports " +
                     std::string(verb) + std::to_string(*reported) + ", the oracle expects " +
                     std::to_string(expected));
        return false;
    }
    ++it.verdict.writes_checked;
    return true;
}

// Defined below, beside the shutdown path that is its other caller.
void CloseOpenTransaction(Iteration& it);

// An error reply under injection. Nothing is applied to the oracle, and
// what becomes *unknown* rather than absent depends on where the error
// landed (sim/oracle.hpp's two kinds).
void AbsorbError(Iteration& it, const Op& op, std::size_t op_index) {
    ++it.verdict.errored_ops;

    // A relation whose CREATE was answered with an error never comes back:
    // the generator keeps naming it and the engine keeps refusing, so every
    // one of those ops is workload thrown away. Absorbing them silently is
    // how a fault run passes vacuously — a run whose first statement died
    // errors half its ops, checks nothing, and reports "SIM ok". Counted
    // here so the verdict says how much of itself it threw away.
    if (!op.table.empty() && !it.oracle.HasTable(op.table)) ++it.verdict.ops_on_lost_relation;

    if (op.kind == Op::Kind::kCommit || op.kind == Op::Kind::kRollback) {
        // The one genuinely two-sided outcome: a COMMIT's record may have
        // reached the device before the error. Every row it touched stops
        // being anyone's to assert on — and the transaction is **not
        // assumed closed**: `HandleCommit` and `HandleRollback` both return
        // early on an enforcer failure, saying so where they do ("the
        // client may retry COMMIT or ROLLBACK"). A harness that assumed
        // otherwise would run the rest of its stream inside a transaction
        // it did not know was open, writing to an oracle that thinks it is
        // committing. So the client does what the engine tells it to.
        if (it.txn_open) {
            it.oracle.Abandon(/*commit_unknown=*/op.kind == Op::Kind::kCommit);
            it.instance.Execute("ROLLBACK");  // no-op if it really did end
            it.txn_open = false;
            it.txn_drop_oids.clear();  // unknown, so never ledgered
        }
        it.trace.Note("txn abandoned at op " + std::to_string(op_index));
        return;
    }
    if (it.txn_open) {
        // A failed statement poisons the session: only ROLLBACK and a
        // three-command whitelist are admitted until the client rolls back
        // (manual/sql/sql.md §5). So the client rolls back — and if that
        // succeeds the transaction's writes are *definitely* gone, which is
        // a stronger fact than the abandonment above.
        CloseOpenTransaction(it);
        it.txn_poisoned = true;
        it.trace.Note("poisoned txn rolled back at op " + std::to_string(op_index));
        return;
    }

    switch (op.kind) {
        case Op::Kind::kInsert:
            it.oracle.NoteIndeterminate(op.table);
            break;
        case Op::Kind::kInsertNamed:
        case Op::Kind::kInsertKeyed:
            it.oracle.NoteUnchecked(op.table, op.key);
            break;
        case Op::Kind::kMoveKey:
            it.oracle.NoteUnchecked(op.table, op.key);
            it.oracle.NoteUnchecked(op.table, op.lo);
            break;
        case Op::Kind::kUpdate:
        case Op::Kind::kDelete:
            for (const std::uint64_t id : it.oracle.Matching(op.table, PredicateOf(op))) {
                it.oracle.NoteUnchecked(op.table, id);
            }
            break;
        case Op::Kind::kDropTable:
            // Unknown either way, and the stream names the relation no more.
            it.oracle.DropTable(op.table, /*indeterminate=*/true);
            break;
        default:
            break;
    }
}

// BD-R5's two reasons a named key is refused for its tuple key, read off a reply.
bool IsDuplicateRefusal(const std::string& reply) {
    return IsErr(reply) && reply.find("duplicate tuple key") != std::string::npos;
}
bool IsExhaustedRefusal(const std::string& reply) {
    return IsErr(reply) && reply.find("outside the Keystone id space") != std::string::npos;
}

// **A named key's INSERT, checked against the oracle** (BD-R9,
// `instructions/v3.0.0/workorder-bd-sorted-leaf-named-keys.md`): placed at
// the key it named, or refused for exactly one of BD-R5's two reasons - a
// duplicate or an exhausted key - and for the one the oracle names. A
// refusal inside a transaction poisons it, and the client rolls back as it
// does after any failed statement. Returns whether the reply was one of the
// legal answers; an illegal one with faults armed is an absorbed error.
bool CheckNamedInsert(Iteration& it, const Op& op, const std::string& reply,
                      std::size_t op_index) {
    const Oracle::NamedOutcome expect = it.oracle.Named(op.table, op.key);
    const std::optional<std::uint64_t> placed = ParseInsertedId(reply);
    const bool duplicate = IsDuplicateRefusal(reply);
    const bool exhausted = IsExhaustedRefusal(reply);
    bool legal = false;
    const char* expected = "";
    switch (expect) {
        case Oracle::NamedOutcome::kPlaced:
            legal = placed == op.key;
            expected = "placed";
            break;
        case Oracle::NamedOutcome::kDuplicate:
            legal = duplicate;
            expected = "a duplicate";
            break;
        case Oracle::NamedOutcome::kExhausted:
            legal = exhausted;
            expected = "exhausted";
            break;
        case Oracle::NamedOutcome::kEither:
            legal = placed == op.key || duplicate;
            expected = "placed or a duplicate";
            break;
    }
    if (!legal) {
        // An injected I/O error is absorbed; a refusal for the tuple key is never
        // an I/O outcome, so a wrong one fails with faults on too.
        if (IsErr(reply) && it.faults_on() && !duplicate && !exhausted) {
            AbsorbError(it, op, op_index);
            ++it.verdict.ops_run;
            return true;
        }
        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: expected " + expected +
                     ", got " + reply);
        return false;
    }
    ++it.verdict.writes_checked;
    if (placed.has_value()) {
        ++it.verdict.named_placed;
        // Read before `ApplyInsert` binds the key again.
        if (it.oracle.CarriedOnce(op.table, op.key)) ++it.verdict.named_rebound;
    } else if (duplicate) {
        ++it.verdict.named_duplicate;
    } else {
        ++it.verdict.named_exhausted;
    }
    if (placed.has_value()) {
        it.oracle.ApplyInsert(op.table, *placed, OracleRow{op.v, op.name});
    } else if (it.txn_open) {
        CloseOpenTransaction(it);
        it.txn_poisoned = true;
        it.trace.Note("txn poisoned by a refused named key at op " + std::to_string(op_index));
    }
    ++it.verdict.ops_run;
    return true;
}

// A unique key's refusal (BX-R6), which is a primary key's.
bool IsKeyHeldRefusal(const std::string& reply) {
    return IsErr(reply) && reply.find("is already held") != std::string::npos;
}

// **The keyed relation's two writes that name a key to hold** (DR-S2): an
// INSERT of `op.key`, and a move of row `op.key`'s key to `op.lo`. The
// oracle's key is the `id` column, so "live" is all it asks: a key a deleted
// or moved-off row once held is free. An INSERT is placed, or refused
// because a live row holds its key. A move writes one row, or none where no
// row holds `op.key`, or is refused where another live row holds `op.lo`.
// Where a key's fate is unknown any well-formed answer is taken and both
// keys become unknown. A refusal for a held key is never an I/O outcome, so
// a wrong one fails with faults on too.
bool CheckKeyedWrite(Iteration& it, const Op& op, const std::string& reply,
                     std::size_t op_index) {
    const bool insert = op.kind == Op::Kind::kInsertKeyed;
    const std::uint64_t target = insert ? op.key : op.lo;
    const Oracle::Predicate source{true, op.key, 0};
    const Oracle::Predicate held_by{true, target, 0};
    const bool checkable = it.oracle.CountCheckable(op.table, source) &&
                           it.oracle.CountCheckable(op.table, held_by);
    const Oracle::TableRows* rows = it.oracle.Rows(op.table);
    const bool source_live = rows != nullptr && rows->count(op.key) != 0;
    const bool target_live = rows != nullptr && rows->count(target) != 0;

    const bool held = IsKeyHeldRefusal(reply);
    const bool placed = insert && reply.rfind("INSERTED", 0) == 0;
    const std::optional<std::size_t> moved =
        insert ? std::nullopt : ParseCount(reply, "UPDATED ");
    // What the oracle owes: 0 a refusal, 1 the write, 2 a move of no row.
    const int owed = insert ? (target_live ? 0 : 1)
                     : !source_live ? 2
                     : (target_live && target != op.key) ? 0
                                                         : 1;
    const bool wrote = insert ? placed : moved == std::size_t{1};
    const bool legal = !checkable ? held || placed || moved.has_value()
                       : owed == 0 ? held
                       : owed == 1 ? wrote
                                   : moved == std::size_t{0};
    if (!legal) {
        if (IsErr(reply) && it.faults_on() && !held) {
            AbsorbError(it, op, op_index);
            ++it.verdict.ops_run;
            return true;
        }
        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: the oracle expects " +
                     (owed == 0 ? "a held-key refusal" : owed == 1 ? "the write" : "UPDATED 0") +
                     ", got " + reply);
        return false;
    }
    ++it.verdict.ops_run;
    if (!checkable) {
        it.oracle.NoteUnchecked(op.table, op.key);
        it.oracle.NoteUnchecked(op.table, target);
        ++it.verdict.counts_skipped;
        return true;
    }
    ++it.verdict.writes_checked;
    if (held) {
        ++it.verdict.keyed_held;
    } else if (insert) {
        it.oracle.ApplyInsert(op.table, op.key, OracleRow{op.v, op.name});
        ++it.verdict.keyed_placed;
    } else if (owed == 1 && target != op.key) {
        const OracleRow row = rows->at(op.key);
        it.oracle.ApplyDelete(op.table, source);
        it.oracle.ApplyInsert(op.table, target, row);
        ++it.verdict.keys_moved;
    }
    return true;
}

// The oid a `DROPPED TABLE <name> oid=<n>` reply names, or 0.
std::uint64_t DroppedOid(const std::string& reply) {
    const std::size_t at = reply.find(" oid=");
    return at == std::string::npos ? 0 : std::strtoull(reply.c_str() + at + 5, nullptr, 10);
}

// A committed drop's ledger entry: what its tombstone's roots reach now,
// with each page's owner. Nothing when this boot runs no reclaim.
void LedgerDrop(Iteration& it, std::uint64_t oid) {
    server::PageReclaimer* reclaimer = it.instance.reclaimer();
    if (reclaimer == nullptr || oid == 0) return;
    auto pending = it.instance.catalog().PendingReclaims();
    if (!pending.ok()) {
        Fail(it, "the drop of oid " + std::to_string(oid) + " left no readable tombstone: " +
                     pending.status().message());
        return;
    }
    for (const catalog::Catalog::PendingReclaim& owed : pending.value()) {
        if (owed.oid != oid) continue;
        auto reach = reclaimer->ReachFrom(owed.oid, owed.roots);
        if (!reach.ok()) {
            Fail(it, "the dropped relation oid " + std::to_string(oid) +
                         " could not be walked: " + reach.status().message());
            return;
        }
        auto& entry = it.ledger[oid];
        for (const PageId page : reach.value().pages) {
            auto bytes = it.instance.store().GetForRead(page);
            entry.emplace_back(page, bytes.ok() ? storage::GetOwnerOid(bytes.value().bytes()) : 0);
        }
        return;
    }
    Fail(it, "the drop of oid " + std::to_string(oid) + " committed and owes nothing");
}

bool ExecuteOp(Iteration& it, const Op& op, std::size_t op_index) {
    // **The rest of a transaction the client already rolled back is not
    // sent** (`Iteration::txn_poisoned`), its COMMIT or ROLLBACK included,
    // which ends the skip. Since CL's `AssertedTxnWrite` a poisoned
    // transaction is an ordinary shape, not a shrunk case's.
    if (it.txn_poisoned) {
        if (op.kind == Op::Kind::kCommit || op.kind == Op::Kind::kRollback) {
            it.txn_poisoned = false;
        }
        it.trace.Note("op " + std::to_string(op_index) + " skipped: its transaction was rolled back");
        ++it.verdict.ops_run;
        return true;
    }
    std::string reply = it.instance.Execute(op.sql);

    // **A CREATE TABLE that catches an injection is retried once.** The
    // schema is what the rest of the stream is written against: a relation
    // that dies at op 0 turns every later op naming it into an absorbed
    // error, and the iteration then verifies nothing while reporting green
    // — measured at 1291 of 3000 ops on one corpus seed, which is what
    // `ops_on_lost_relation` counts. Retrying is what a client does.
    //
    // A retry answering **EXISTS** is the DDL's version of an errored
    // write's unknown outcome, not a violation: the injection that killed
    // the acknowledgement (a failed commit sync, in every case the corpus
    // produces) landed *after* the catalog write, so "it happened" is one
    // of the two legal outcomes and the retry is how the client learns
    // which. The relation is adopted. What would be a finding is a
    // relation that half exists — visible by one route and absent by
    // another — and EXISTS is not that; the routes are what
    // `ddl-transactional.md`'s own test walks.
    if (IsErr(reply) && it.faults_on() && op.kind == Op::Kind::kCreateTable) {
        ++it.verdict.errored_ops;
        it.trace.Note("create-table errored at op " + std::to_string(op_index) + ", retried");
        reply = it.instance.Execute(op.sql);
        if (reply.rfind("EXISTS", 0) == 0) {
            it.trace.Note("the first attempt had reached the catalog after all");
            it.oracle.CreateTable(op.table);
            ++it.verdict.ops_run;
            return true;
        }
    }

    if (it.config.heap && reply.rfind("INSERTED", 0) == 0) {
        const std::size_t at = reply.find("page=");
        if (at != std::string::npos && !it.placed_at.insert(op.table + reply.substr(at)).second) {
            ++it.verdict.slots_reused;
        }
    }

    if (op.kind == Op::Kind::kInsertNamed) return CheckNamedInsert(it, op, reply, op_index);
    if (op.kind == Op::Kind::kInsertKeyed || op.kind == Op::Kind::kMoveKey) {
        return CheckKeyedWrite(it, op, reply, op_index);
    }

    // A constrained write refused, or admitted, against the oracle's word.
    // A refusal applies nothing; any other answer goes on to the write's own
    // check below, which an admission of a refused write has no business
    // reaching.
    if (const Refusal expect = ConstraintRefusal(it, op); expect != Refusal::kFree) {
        if (IsConstraintRefusal(reply)) {
            if (expect == Refusal::kAdmit) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: refused a write " +
                             "the constraint admits: " + reply);
                return false;
            }
            // Counted only where the oracle owed it; an unknown's is taken.
            if (expect == Refusal::kRefuse) ++it.verdict.constraint_refusals;
            ++it.verdict.ops_run;
            // A refusal poisons an open transaction (`assertion.md` §4.4),
            // so the client rolls back - reached by `AssertedTxnWrite` (CL),
            // the stream's other constrained writes being autocommit.
            if (it.txn_open) it.txn_poisoned = true;
            CloseOpenTransaction(it);
            return true;
        }
        if (expect == Refusal::kRefuse && !IsErr(reply)) {
            Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: admitted a write the " +
                         "constraint forbids: " + reply);
            return false;
        }
        if (expect == Refusal::kAdmit && !IsErr(reply)) ++it.verdict.constraint_admissions;
    }

    if (IsErr(reply) && it.faults_on()) {
        if (op.kind == Op::Kind::kCreateAssertion) it.assertion = Iteration::Declared::kUnknown;
        AbsorbError(it, op, op_index);
        ++it.verdict.ops_run;
        return true;
    }

    switch (op.kind) {
        case Op::Kind::kCreateAssertion:
            if (reply.rfind("CREATED ASSERTION", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            it.assertion = Iteration::Declared::kPresent;
            break;
        case Op::Kind::kCreateTable:
            if (reply.rfind("CREATED", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            it.oracle.CreateTable(op.table);
            break;
        case Op::Kind::kCreateCabin:
            // An advisory declaration: it may not change a single result,
            // which is what the toggle pairing proves. Here the only
            // assertion is that it is accepted. `CREATE PATTERN` shared
            // this arm - and needed the `ADOPTED` reply admitted beside
            // `CREATED`, since with recording on the shape had usually been
            // auto-registered already - until the operator withdrew
            // declared patterns on 2026-08-31.
            if (reply.rfind("CREATED", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            break;
        case Op::Kind::kInsert: {
            const std::optional<std::uint64_t> id = ParseInsertedId(reply);
            if (!id.has_value()) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            it.oracle.ApplyInsert(op.table, *id, OracleRow{op.v, op.name});
            break;
        }
        case Op::Kind::kUpdate: {
            const std::size_t expected = it.oracle.ApplyUpdate(
                op.table, PredicateOf(op), Oracle::Assignment{op.set_name, op.v, op.name});
            if (!CheckCount(it, op, reply, "UPDATED ", expected, op_index)) return false;
            break;
        }
        case Op::Kind::kDelete: {
            const std::size_t expected = it.oracle.ApplyDelete(op.table, PredicateOf(op));
            if (!CheckCount(it, op, reply, "DELETED ", expected, op_index)) return false;
            break;
        }
        case Op::Kind::kBegin:
            if (reply.rfind("BEGIN ", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            it.oracle.Begin();
            it.txn_open = true;
            if (reply.find("access=read only") != std::string::npos) {
                ++it.verdict.read_only_transactions;
            }
            break;
        case Op::Kind::kCommit:
            if (reply.rfind("COMMIT ", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            it.oracle.Commit();
            it.txn_open = false;
            ++it.verdict.transactions;
            for (const std::uint64_t oid : it.txn_drop_oids) {
                ++it.verdict.drops;
                LedgerDrop(it, oid);
            }
            it.txn_drop_oids.clear();
            break;
        case Op::Kind::kRollback:
            if (reply.rfind("ROLLBACK ", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            it.oracle.Rollback();
            it.txn_open = false;
            it.txn_drop_oids.clear();
            ++it.verdict.transactions;
            break;
        case Op::Kind::kSelectTupleKey:
            if (!CheckRead(it, op, reply, it.oracle.ExpectTupleKey(op.table, op.key),
                           /*ordered=*/true, op_index)) {
                return false;
            }
            break;
        case Op::Kind::kSelectRange:
            if (!CheckRead(it, op, reply, it.oracle.ExpectRange(op.table, op.lo, op.hi),
                           /*ordered=*/false, op_index)) {
                return false;
            }
            break;
        case Op::Kind::kSelectJoin:
        case Op::Kind::kSelectAggregate:
        case Op::Kind::kSelectOrdered:
        case Op::Kind::kSelectSubquery:
            if (!CheckDerived(it, op, reply, op_index)) return false;
            break;
        case Op::Kind::kCreateIndex:
            // The workload asks once a relation, so a refusal is a finding;
            // what the index changes is checked by every read after it.
            if (reply.rfind("CREATED INDEX", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            ++it.verdict.indexes_created;
            break;
        case Op::Kind::kPurgeIndex:
            // A purge changes no result (DD): what it takes out is checked by
            // every read after it. Without a lock table it is refused by
            // name, never answered a count (DD-R8).
            if (reply.rfind("PURGED INDEX", 0) != 0 &&
                reply.find("PURGE INDEX needs the lock table") == std::string::npos) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            break;
        case Op::Kind::kFilterScan:
            if (!CheckRead(it, op, reply, it.oracle.ExpectFilter(op.table, op.v),
                           /*ordered=*/false, op_index)) {
                return false;
            }
            if (op.sql.ends_with(" ORDER BY name") && !IsErr(reply)) {
                std::string last;
                for (const std::string& row : RowsOf(reply)) {  // `kReadColumns`
                    const std::string name = row.substr(row.find(',', row.find(',') + 1) + 1);
                    if (name < last) {
                        Fail(it, "op " + std::to_string(op_index) + " [" + op.sql +
                                     "]: rows out of order: " + reply.substr(0, 400));
                        return false;
                    }
                    last = name;
                }
            }
            break;
        case Op::Kind::kInsertNamed:
            break;  // `CheckNamedInsert`, above
        case Op::Kind::kInsertKeyed:
        case Op::Kind::kMoveKey:
            break;  // `CheckKeyedWrite`, above
        case Op::Kind::kSync:
            if (reply != "OK synced") {
                Fail(it, "op " + std::to_string(op_index) + " [SYNC]: " + reply);
                return false;
            }
            it.oracle.MarkSynced();
            break;
        case Op::Kind::kAlterColumn: {
            // Each step's success, or the one refusal the stream's state can
            // earn it: the slot held by a live x (ADD), no x to fill or drop,
            // nothing dropped to clean. Any other answer - a Corruption, a
            // dependant naming the position - fails the run.
            // The code as the reply carries it (a `NotFound` renders bare,
            // read back as `InvalidArgument`) and the words only that
            // refusal says.
            struct Step {
                const char* done;
                StatusCode refusal;
                const char* says;
            };
            static constexpr Step kSteps[] = {
                {"ADDED COLUMN", StatusCode::kNotImplemented, "column slots are taken"},
                {"UPDATED", StatusCode::kInvalidArgument, "'x'"},
                {"DROPPED COLUMN", StatusCode::kInvalidArgument, "has no column named 'x'"},
                {"PURGED DROPPED COLUMNS", StatusCode::kNotImplemented, "has no dropped column"},
            };
            const Step& step = kSteps[op.key < 4 ? op.key : kStepClean];
            const bool done = reply.rfind(step.done, 0) == 0;
            // With slots to spare (`SimConfig::conversions`) a live x is met
            // by its name instead of by the slot it holds.
            const bool named = it.config.conversions && op.key == kStepAdd && IsErr(reply) &&
                               server::StatusFromErrorReply(reply).code() ==
                                   StatusCode::kInvalidArgument &&  // rendered bare
                               reply.find("already has a column named 'x'") != std::string::npos;
            if (!done && !named && !(IsErr(reply) &&
                           server::StatusFromErrorReply(reply).code() == step.refusal &&
                           reply.find(step.says) != std::string::npos)) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            if (!done) break;
            ++it.verdict.column_steps;
            if (op.key == kStepClean) ++it.verdict.columns_cleaned;
            // `[quiet-wrong]` (CD-S4): x lands in a vacant slot or a cleaned
            // dropped one, so no row predating it may read a value there.
            if (op.key == kStepAdd) {
                const std::string sql =
                    "SELECT COUNT(*) FROM " + op.table + " WHERE x IS NOT NULL";
                const std::string count = it.instance.Execute(sql);
                if (count != "count(*)\\n0") {
                    Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: the new " +
                                 "column reads a value in an older row: [" + sql + "] -> " +
                                 count);
                    return false;
                }
            }
            break;
        }
        case Op::Kind::kConvertColumn: {
            // Done, or a refusal the stream's state can earn: the type it
            // already has, no slot free, or a Cabin or index on `v`.
            if (IsErr(reply)) {
                // An `AlreadyExists` renders bare, so by the words too.
                struct Earned {
                    StatusCode code;
                    const char* says;
                };
                static constexpr Earned kEarned[] = {
                    {StatusCode::kInvalidArgument, "is already "},
                    {StatusCode::kNotImplemented, "fixed at its declaration"},
                    {StatusCode::kNotImplemented, "column slots are taken"},
                    {StatusCode::kInvalidArgument, "DROP CABIN first"},
                    {StatusCode::kInvalidArgument, "keys or covers it"},
                };
                const StatusCode code = server::StatusFromErrorReply(reply).code();
                if (std::none_of(std::begin(kEarned), std::end(kEarned), [&](const Earned& e) {
                        return code == e.code && reply.find(e.says) != std::string::npos;
                    })) {
                    Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                    return false;
                }
                ++it.verdict.conversions_refused;
                break;
            }
            if (reply.rfind("ALTERED COLUMN", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            ++it.verdict.conversions;
            // R1: every row's value is what it held. Read whole here, since
            // the stream's own reads meet a few rows; not under faults, where
            // the scan may be what an armed one hits.
            std::string why;
            if (!it.faults_on() && !ScanAgreesWithOracle(it.instance, it.oracle, why)) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + why);
                return false;
            }
            break;
        }
        case Op::Kind::kDropTable:
            if (reply.rfind("DROPPED TABLE", 0) != 0) {
                Fail(it, "op " + std::to_string(op_index) + " [" + op.sql + "]: " + reply);
                return false;
            }
            it.oracle.DropTable(op.table);
            if (it.txn_open) {
                it.txn_drop_oids.push_back(DroppedOid(reply));
            } else {
                ++it.verdict.drops;
                LedgerDrop(it, DroppedOid(reply));
            }
            break;
    }
    ++it.verdict.ops_run;
    return true;
}

// A client that stops mid-transaction rolls back, and the harness has to
// be that client in two places: before the quiescence probe (which reads
// committed state and would otherwise be handed the pending set), and
// before a *clean* shutdown, whose checkpoint records an empty
// active-transaction list by construction — leaving one open would publish
// an anchor claiming there was nothing to undo.
void CloseOpenTransaction(Iteration& it) {
    if (!it.txn_open) return;
    const std::string reply = it.instance.Execute("ROLLBACK");
    it.txn_open = false;
    it.txn_drop_oids.clear();
    if (IsErr(reply)) {
        it.oracle.Abandon();
    } else {
        it.oracle.Rollback();
    }
}

// SIM05's quiescence probe: with every injection disarmed, the instance
// must answer every relation cleanly and agree with the oracle. An engine
// that survives a fault run by refusing everything afterwards passes every
// other check in this file, and fails this one.
// Every armed injection off, on both devices: the schedule is spent.
void DisarmInjections(Iteration& it) {
    it.instance.page_device().ClearInjections();
    it.instance.log_device().ClearInjections();
}

bool ProbeQuiesced(Iteration& it) {
    DisarmInjections(it);
    std::string why;
    if (!ScanAgreesWithOracle(it.instance, it.oracle, why)) {
        Fail(it, "with the fault schedule exhausted and every injection disarmed, the "
                 "quiescence probe fails: " + why);
        return false;
    }
    it.verdict.reads_checked += it.oracle.tables().size();
    return true;
}

// Post-restart reconciliation. The mode decides which absences are
// failures, which are the recovery gate's debt, and which are the
// documented price of unlogged DDL.
void Reconcile(Iteration& it) {
    const SimMode mode = it.config.mode;
    const Oracle& oracle = it.oracle;
    for (const auto& [table, accepted] : oracle.tables()) {
        const auto synced_it = oracle.synced().find(table);
        const bool table_synced = synced_it != oracle.synced().end();

        const std::string reply = it.instance.Execute(std::string("SELECT ") + kReadColumns + " FROM " + table);
        if (IsErr(reply)) {
            if (mode != SimMode::kClean && !table_synced) {
                // Created after the last SYNC and CREATE TABLE is unlogged
                // by design — lost, expected, counted.
                ++it.verdict.unlogged_ddl_lost_tables;
                continue;
            }
            Fail(it, "after restart, relation '" + table + "' is gone: " + reply);
            continue;
        }

        std::vector<std::string> actual = RowsOf(reply);
        std::sort(actual.begin(), actual.end());

        // No duplicates: a row emitted twice is wrong in every mode.
        for (std::size_t i = 1; i < actual.size(); ++i) {
            if (actual[i] == actual[i - 1]) {
                Fail(it, "after restart, relation '" + table + "' emits a row twice: '" +
                             actual[i] + "'");
            }
        }

        // No fabrication: every row read back must be one the oracle
        // accepted, byte for byte, or one whose outcome the engine left
        // unknown by answering its write with an error. This also catches a
        // docs/spec/txn.md section 8 ghost — a row whose statement was never
        // acknowledged.
        std::set<std::string> accepted_rendered;
        for (const auto& [id, row] : accepted) {
            accepted_rendered.insert(Oracle::Render(id, row));
        }
        for (const std::string& row : actual) {
            if (accepted_rendered.count(row)) continue;
            if (oracle.Ignorable(table, row)) continue;
            Fail(it, "after restart, relation '" + table +
                         "' returned a row the oracle never accepted: '" + row + "'");
        }

        const std::set<std::string> present(actual.begin(), actual.end());

        // SYNC's promise holds in every mode: a row synced to the device
        // must be there — **as long as nothing superseded it**. v2's
        // mutations make that qualifier load-bearing: a row synced and then
        // deleted is legitimately gone, and one synced and then updated is
        // legitimately a different row now. Both leave the synced rendering
        // out of the accepted set, which is exactly the test.
        std::set<std::string> synced_rendered;
        if (table_synced) {
            for (const auto& [id, row] : synced_it->second) {
                const std::string rendered = Oracle::Render(id, row);
                if (!accepted_rendered.count(rendered)) continue;  // superseded since
                synced_rendered.insert(rendered);
                if (present.count(rendered)) continue;
                if (oracle.Ignorable(table, rendered)) continue;
                Fail(it, "after restart, relation '" + table + "' lost a SYNCed row: '" +
                             rendered + "'");
            }
        }

        // The rest of the acknowledged state. Clean shutdown promises all
        // of it now; a crash only promises it once recovery exists.
        std::size_t missing_unsynced = 0;
        for (const std::string& rendered : accepted_rendered) {
            if (present.count(rendered)) continue;
            if (synced_rendered.count(rendered)) continue;  // already failed above
            if (oracle.Ignorable(table, rendered)) continue;
            ++missing_unsynced;
        }
        if (missing_unsynced != 0) {
            if (mode == SimMode::kClean || it.config.assert_recovery) {
                Fail(it, "after restart, relation '" + table + "' is missing " +
                             std::to_string(missing_unsynced) + " acknowledged row(s)");
            } else {
                // [GATED: recovery] — the WAL holds their commit records;
                // this is the count recovery must drive to zero.
                it.verdict.gated_missing_rows += missing_unsynced;
            }
        }
    }
}

// **A group's total against its surviving rows, after the restart** (CL-Q5 (a)).
// The assertion's directory is rebuilt at the mount from a snapshot, the log and
// - since CL - the compensation of every transaction no commit decided; whatever
// it counts for a row the undo took back is a wrong total, too high (a write the
// assertion could admit is refused) or too low (one it forbids is admitted,
// `[quiet-wrong]`). The relation is read as the engine now holds it - every
// transaction is decided after a restart, so its rows are the ground truth
// whatever the oracle knows of their history - and every group the directory
// holds is compared with the rows standing at its key, in both directions: a
// key with rows and a key with none. An assertion the mount left unenforcing
// refuses its relation's writes, which is recoverable; under faults that is
// counted, and without one it fails, since nothing injected could cause it.
void ReconcileAssertion(Iteration& it) {
    if (it.assertion != Iteration::Declared::kPresent) return;
    const std::string reply = it.instance.Execute(std::string("SELECT v FROM ") + kAsserted);
    if (IsErr(reply)) return;  // the relation is gone: Reconcile has said so
    std::map<std::string, std::int64_t> rows_at;  // by the directory's group key
    for (const std::string& line : RowsOf(reply)) {
        parser::AstValue v;
        v.type = parser::ValueType::kInt;
        try {
            v.int_val = std::stoll(line);
        } catch (const std::exception&) {
            return;  // not a plain value row: nothing to compare
        }
        ++rows_at[exec::EncodeGroupKey({v})];
    }
    auto oid = it.instance.catalog().FindTableOidByName(catalog::kNamespacePublic, kAsserted);
    if (!oid.ok()) return;
    exec::AssertionEnforcer& enforcer = it.instance.dispatcher().assertions();
    const bool faulted = it.faults_on() || it.mount_faulted;
    if (enforcer.CannotEnforce(oid.value())) {
        if (!faulted) {
            Fail(it, "after restart, the assertion on " + std::string(kAsserted) +
                         " is unenforcing in a run with no fault armed");
            return;
        }
        ++it.verdict.assertion_unenforcing;
        return;
    }
    const std::vector<wal::AssertionCabinSnapshot> cabins = enforcer.SnapshotAssertions();
    if (cabins.empty()) {
        // An acknowledged create a crash cut before its sync is a legitimate
        // loss; after a clean stop with nothing armed it is a durability defect.
        if (it.config.mode == SimMode::kClean && !faulted) {
            Fail(it, "after a clean restart, the acknowledged assertion on " +
                         std::string(kAsserted) + " is gone");
            return;
        }
        ++it.verdict.assertion_lost;
        return;
    }
    if (cabins.size() != 1) return;  // the workload declares one; another is not this check's
    std::map<std::string, std::int64_t> counted;
    for (const wal::AssertionSnapshotGroup& g : cabins.front().groups) {
        if (g.count != 0) counted[g.key] = g.count;
    }
    if (counted != rows_at) {
        std::string detail;
        for (const auto& [key, n] : rows_at) {
            const auto c = counted.find(key);
            const std::int64_t total = c == counted.end() ? 0 : c->second;
            if (total != n) detail += " rows=" + std::to_string(n) + "/total=" + std::to_string(total);
        }
        for (const auto& [key, total] : counted) {
            if (rows_at.count(key) == 0) detail += " rows=0/total=" + std::to_string(total);
        }
        Fail(it, "after restart, the assertion's group totals disagree with the rows of " +
                     std::string(kAsserted) + ":" + detail +
                     " (a total too low admits writes the assertion forbids; too high refuses "
                     "writes it admits)");
        return;
    }
    ++it.verdict.assertion_totals_checked;
}

// **The dropped relations, and the census** (BF-R12), after the reboot's
// reclaim has run to its end.
//
// A committed drop stays gone - in every mode once a SYNC followed it, and
// on a clean stop always. Without that SYNC a crash may bring it back, its
// commit not on the device: then it holds what it held, or nothing the
// oracle never saw.
//
// The census, three ways:
// - **the ledger**: every page a dropped relation's roots reached at its
//   commit is free now, or another owner's (a reuse);
// - **an owner scan, independent of the walk**: no allocated page still
//   carries a reclaimed relation's oid, or one of its indexes' - which is
//   what catches a walk that never reached a tree, since the ledger came
//   from that same walk. Under faults a failed growth or split may leave such
//   a page unlinked, a stated leak (`drop-table.md` DT1), so it is counted
//   there and a failure only in a fault-free run;
// - **every live relation's walk** refuses no page, and no page is reached
//   from two of them.
// A relation a crash brought back is skipped, its drop undone.
void ReconcileDrops(Iteration& it) {
    const SimMode mode = it.config.mode;
    for (const auto& [table, drop] : it.oracle.dropped()) {
        const std::string reply = it.instance.Execute(std::string("SELECT ") + kReadColumns + " FROM " + table);
        if (IsErr(reply)) continue;
        if (!drop.indeterminate && (mode == SimMode::kClean || drop.synced)) {
            Fail(it, "after restart, the dropped relation '" + table + "' is back");
            return;
        }
        std::set<std::string> held;
        for (const auto& [id, row] : drop.rows) held.insert(Oracle::Render(id, row));
        for (const std::string& row : RowsOf(reply)) {
            if (held.count(row) != 0 || it.oracle.Ignorable(table, row)) continue;
            Fail(it, "after restart, the dropped relation '" + table +
                         "' came back holding a row it never held: '" + row + "'");
            return;
        }
        ++it.verdict.drops_restored;
    }

    server::PageReclaimer* reclaimer = it.instance.reclaimer();
    if (reclaimer == nullptr) return;
    if (it.instance.reclaim_counters().refused.load() != 0) {
        Fail(it, "the mount's reclaim refused a dropped relation");
        return;
    }
    auto pending = it.instance.catalog().PendingReclaims();
    if (!pending.ok()) {
        Fail(it, "census: " + pending.status().message());
        return;
    }
    if (!pending.value().empty()) {
        Fail(it, "after the mount's reclaim, " + std::to_string(pending.value().size()) +
                     " dropped relation(s) still owe pages");
        return;
    }
    // The owners a reclaim must have cleared: each ledgered drop that was
    // not undone - a `sys.tables` row is back only for a drop a crash undid -
    // with every owner its pages carried, its indexes' included.
    std::map<std::uint64_t, std::uint64_t> reclaimed_owners;  // owner -> the drop's oid
    std::set<PageId> ledgered;
    for (const auto& [oid, pages] : it.ledger) {
        if (it.instance.catalog().GetSysTableRow(oid).ok()) continue;  // undone
        for (const auto& [page, owner] : pages) {
            reclaimed_owners.emplace(owner, oid);
            ledgered.insert(page);
        }
    }
    storage::DevicePageStore& store = it.instance.store();
    const std::uint32_t capacity = it.instance.page_device().page_capacity();
    for (PageId page = server::kFirstUserPageId; page < capacity; ++page) {
        if (!store.IsAllocated(page) || storage::IsMapPageId(page) || store.IsHeaderless(page)) {
            continue;
        }
        auto bytes = store.GetForRead(page);
        if (!bytes.ok()) continue;  // the integrity sweep reports an unreadable page
        const auto owner = reclaimed_owners.find(storage::GetOwnerOid(bytes.value().bytes()));
        if (owner == reclaimed_owners.end()) continue;
        ++it.verdict.census_pages;
        if (ledgered.count(page) != 0) {
            Fail(it, "census: page " + std::to_string(page) + " of the dropped relation oid " +
                         std::to_string(owner->second) + " is still allocated after its reclaim");
            return;
        }
        if (!it.faults_on()) {
            Fail(it, "census: page " + std::to_string(page) + " carries the dropped relation oid " +
                         std::to_string(owner->second) +
                         "'s owner, is still allocated, and its reclaim's walk never reached it");
            return;
        }
        ++it.verdict.census_leaks;
    }
    std::map<PageId, std::string> reached;
    for (const auto& [table, rows] : it.oracle.tables()) {
        (void)rows;
        auto oid = it.instance.catalog().FindTableOidByName(catalog::kNamespacePublic, table);
        if (!oid.ok()) continue;  // a lost CREATE, which Reconcile has counted
        auto row = it.instance.catalog().GetSysTableRow(oid.value());
        if (!row.ok()) continue;
        auto reach = reclaimer->ReachFrom(
            oid.value(), catalog::PendingRoots{row.value().anchor_page_id,
                                               row.value().varheap_page_id});
        if (!reach.ok() || reach.value().skipped != 0) {
            Fail(it, "census: the live relation '" + table + "' does not walk clean: " +
                         (reach.ok() ? std::to_string(reach.value().skipped) + " page(s) refused"
                                     : reach.status().message()));
            return;
        }
        for (const PageId page : reach.value().pages) {
            auto [at, inserted] = reached.emplace(page, table);
            if (!inserted) {
                Fail(it, "census: page " + std::to_string(page) + " is reached from both '" +
                             at->second + "' and '" + table + "'");
                return;
            }
        }
    }
}

// The advisory switches, and DE's read path, for one iteration: whatever the config
// pinned, or a seeded draw. Drawing them is the point — the oracle does
// not know they exist, so every iteration is also a test that they
// changed nothing.
FeatureToggles TogglesFor(const SimConfig& config, const Rng& iteration_rng) {
    if (config.toggles.has_value()) return *config.toggles;
    Rng rng = iteration_rng.Fork("toggles");
    FeatureToggles toggles;
    toggles.waystone = rng.Chance(50);
    toggles.cabins = rng.Chance(50);
    toggles.access_statistics = rng.Chance(50);
    // Drawn last, so the three draws above are the ones every seed made
    // before DE.
    toggles.read_off_reactor = rng.Chance(50);
    return toggles;
}

// **The Waystone toggle's opt-in** (CF-S1b). Nothing records until a shape
// is opted in, so an instance with `waystone` on would otherwise record
// nothing at all: from a seed-chosen op on, each SELECT the stream runs is
// opted in before its first run there. Before that op the recorder sees only
// shapes no operator opted, which is a configuration too. The op is drawn
// from the iteration's own fork of the seed and the plan's length, as the
// backup window is, so a plan replays exactly.
//
// The opt-in's reply is never compared or read: a refusal is the
// statement's own answer - a shape with no tuple key equality, a relation
// not created yet - and the shape is not asked again, except a refusal
// inside a transaction (`WAYSTONE` is autocommit only), asked at the
// shape's next run.
class WaystoneOptIn {
public:
    WaystoneOptIn(bool waystone, std::uint64_t seed, std::size_t ops, std::size_t iteration) {
        if (!waystone || ops == 0) return;
        Rng rng = Rng(seed).Fork("waystone/" + std::to_string(iteration));
        from_ = static_cast<std::size_t>(rng.Below(ops));
    }

    void Before(SimInstance& instance, const Op& op, std::size_t op_index) {
        if (!from_.has_value() || op_index < *from_ || instance.log_stopped()) return;
        if (op.sql.rfind("SELECT", 0) != 0 || !asked_.insert(op.sql).second) return;
        const std::string reply = instance.Execute("WAYSTONE ON " + op.sql);
        if (reply.find("inside a transaction") != std::string::npos) asked_.erase(op.sql);
    }

private:
    std::optional<std::size_t> from_;
    std::set<std::string> asked_;
};

// **`WARM` between the ops** (`SimConfig::warm`). A warm may change no
// answer, so nothing it does is told to the oracle: what the loop asks of it
// is that its own reply is `WARM` or a refusal to name what is not there,
// and that no turn of the reactor made a page read in place.
class WarmTraffic {
public:
    WarmTraffic(const SimConfig& config, std::size_t iteration)
        : on_(config.warm),
          faults_(config.faults != FaultProfile::kNone || config.nth_fault.has_value()),
          rng_(Rng(config.seed).Fork("warm/" + std::to_string(iteration))) {}

    // What was wrong, or empty.
    std::string Before(SimInstance& instance, const Op& op) {
        if (!on_ || instance.log_stopped() || instance.page_device().power_lost()) return {};
        // Every relation the stream ever named, so a dropped one is drawn too.
        if (!op.table.empty() &&
            std::find(tables_.begin(), tables_.end(), op.table) == tables_.end()) {
            tables_.push_back(op.table);
        }
        // A seed's relations fit its pool: emptied now and then, or no warm
        // would find a page to ask for.
        if (rng_.Chance(10)) instance.EmptyPool();
        if (!tables_.empty() && rng_.Chance(40)) {
            // The op's own relation half the time: a warm parked under the
            // write, the drop or the read that follows it.
            const std::string& table = !op.table.empty() && rng_.Chance(50)
                                           ? op.table
                                           : tables_[rng_.Below(tables_.size())];
            std::string sql = "WARM " + table + " WHERE id ";
            const std::size_t keys = 1 + rng_.Below(6);
            for (std::size_t k = 0; k < keys; ++k) {
                sql += k == 0 ? (keys == 1 ? "= " : "IN (") : ", ";
                sql += std::to_string(1 + rng_.Below(400));
            }
            if (keys > 1) sql += ")";
            const std::string reply = instance.Execute(sql);
            // A relation not there, a heap or one keyed by other columns, a
            // failed transaction's refusal of all, and the injected error of
            // a run with faults, met where its relation is resolved.
            if (reply != "WARM" && reply.find("no relation") == std::string::npos &&
                reply.find("not found") == std::string::npos &&
                reply.find("NOT_IMPLEMENTED") == std::string::npos &&
                reply.find("transaction is aborted") == std::string::npos &&
                !(faults_ && reply.find("injected fault") != std::string::npos)) {
                return "[" + sql + "] answered: " + reply;
            }
        }
        for (std::size_t turns = rng_.Below(4); turns > 0; --turns) {
            instance.TurnWarms(rng_.Below(3));
        }
        if (instance.reads_waited_in_turns() != 0) {
            return "a warm's turn made " + std::to_string(instance.reads_waited_in_turns()) +
                   " page read(s) in place";
        }
        return {};
    }

    void Count(SimInstance& instance, SimVerdict& verdict) const {
        if (!on_) return;
        const auto n = [](const server::WarmCounters::Count& v) {
            return static_cast<std::size_t>(v.load(std::memory_order_relaxed));
        };
        const server::WarmCounters& c = instance.warm_counters();
        verdict.warms += n(c.statements);
        verdict.warm_keys_read += n(c.keys_read);
        verdict.warm_relation_drops +=
            n(c.dropped[static_cast<std::size_t>(server::WarmDrop::kRelation)]);
        const auto pool = instance.store().pool_counters();
        verdict.warm_pages += pool.hinted;
        verdict.warm_pages_used += pool.hinted_used;
    }

private:
    bool on_;
    bool faults_;
    Rng rng_;
    std::vector<std::string> tables_;
};

SimInstance::Options InstanceOptions(const SimConfig& config, const FeatureToggles& toggles) {
    SimInstance::Options options;
    options.skip_recovery = config.skip_recovery;
    options.pool_bodies = config.pool_bodies;
    options.warm = config.warm;
    options.waystone = toggles.waystone;
    options.cabins = toggles.cabins;
    options.access_statistics = toggles.access_statistics;
    options.read_off_reactor = toggles.read_off_reactor;
    options.read_ahead_pages = toggles.read_off_reactor ? 4 : 0;
    // DD: a lock table on one seed in four, so a `PURGE INDEX` the workload
    // draws runs - and is crashed under - instead of being refused for want
    // of one; the other three keep the shape every earlier corpus ran.
    // `--heap` has one on every seed: a heap's slot release runs under one only.
    options.lock_table = config.heap || config.seed % 4 == 3;
    if (config.heap) {
        constexpr std::array<std::uint32_t, 3> kReleaseEvery{1, 4, 12};
        options.heap_release_every = kReleaseEvery[config.seed / 3 % kReleaseEvery.size()];
        options.heap_dead_run = config.seed % 2 == 0 ? 1 : 3;
    }
    // DW: the unasked index purge on half of those, so the other half keeps
    // a lock table with nothing purging unasked.
    options.index_purge_driver = config.seed % 8 == 7;
    // BTREE-AB-001 F3: the unlink and its free on the other half.
    options.unlink_emptied_leaves = config.seed % 8 == 3;
    // A cap per seed (BE-Q2): two of the three sit near the floor (128
    // system pages plus a working minimum of 256), so a seed's workload runs
    // against reclaim, and the third leaves room, so the corpus keeps the
    // shape that rarely evicts.
    constexpr std::array<std::size_t, 3> kCaps{512, 1024, 8192};
    options.buffer_pool_frames = kCaps[config.seed % kCaps.size()];
    // `grow` faults a growth, so every new page past the device's end is
    // one: an armed fault waits for the next growth, and at the default
    // 64-page extent a 12,000-op run of seed 20260826003 fired 1 of its 480
    // (on `8cacbb3d`, 2026-10-16).
    if (config.faults == FaultProfile::kGrow ||
        (config.nth_fault.has_value() && config.nth_fault->kind == FaultKind::kPageFailGrow)) {
        options.extent_pages = 1;
    }
    return options;
}

// The crash a mode ends in, cut as `SimConfig::power_cut` says (BS-S4). The
// cut and the subset come from the iteration's own fork of the seed, so the
// plan is the plan it was.
void CutPower(Iteration& it, std::string_view at = {}) {
    const SimConfig& config = it.config;
    it.placed_at.clear();  // a placement the cut lost is no slot released
    const bool power_lost = it.instance.page_device().power_lost();
    if (config.power_cut == PowerCut::kNone && !power_lost) {
        it.instance.Crash();
        return;
    }
    // The Nth fault in the label: each point of a sweep draws its own cut.
    Rng cut = Rng(config.seed).Fork(
        "power-cut/" + std::to_string(it.index) +
        (config.nth_fault.has_value() ? "/" + config.nth_fault->Describe() : std::string()) +
        std::string(at));
    const std::uint64_t keep = cut.Below(it.instance.UnsyncedLogBytes() + 1);
    ++it.verdict.log_cuts;
    if (!power_lost) {
        it.instance.CrashWithLogPrefix(keep);
        return;
    }
    // The power went at a page write (BS-A9): what the platter kept of the
    // unsynced writes, the in-flight one among them, a quarter of the time
    // torn.
    const std::uint64_t page_seed = cut.Next();
    const bool tear = cut.Chance(25);
    const auto cut_pages = it.instance.CrashWithPowerCut(keep, page_seed, tear);
    it.torn_page = cut_pages.torn;
    // **DB heals a tear of a logged page written outside a mount** (DB-R1,
    // DB-Q6): its image or its PAGE_INIT is in the replay range. A tear the
    // mount's own writes took - images are off through a mount (DB-R2) - or
    // of a class no record describes may still be refused.
    it.tear_healable = cut_pages.torn.has_value() && at.empty() &&
                       it.instance.last_tear_imaged();
    ++it.verdict.page_cuts;
    it.verdict.unsynced_pages += cut_pages.unsynced;
    it.verdict.kept_pages += cut_pages.kept;
    it.verdict.in_flight_pages += cut_pages.in_flight;
    it.trace.Note("power cut: " + std::to_string(cut_pages.unsynced) + " unsynced, " +
                  std::to_string(cut_pages.in_flight) + " in flight, " +
                  std::to_string(cut_pages.kept) + " kept");
    if (it.torn_page.has_value()) {
        ++it.verdict.tears;
        it.trace.Note("power cut tore page " + std::to_string(*it.torn_page));
    }
}

// **DV's volume census** of a settled instance: every allocated page no root
// reaches, by class, into the verdict. **A mark that is not whole fails the
// seed** (DV-R6 as DV-S2 narrowed it): a page class does not say which source
// left a page - an `OFF`'s or a drop's directory is Waystone's as a mount's
// was - so the per-source zero is the cells' (`volume_census_test.cpp`,
// `in_run_reclaim_test.cpp`), and the count here is reported.
void CountUnreached(Iteration& it, SimInstance& instance) {
    SimVerdict& verdict = it.verdict;
    auto census = instance.RunCensus();
    ++verdict.volume_censuses;
    if (!census.ok() || !census.value().complete) {
        ++verdict.volume_incomplete;
        std::string reason = "no reason";
        if (!census.ok()) {
            reason = census.status().message();
        } else if (!census.value().refusals.empty()) {
            reason = census.value().refusals.front();
        }
        Fail(it, "census: the mark is not whole: " + reason);
        return;
    }
    verdict.volume_unreached += census.value().unmarked;
    verdict.volume_unprovable += census.value().unprovable;
    for (const auto& [key, n] : census.value().unmarked_by_class) {
        verdict.volume_unreached_by_class[key.page_class] += n;
    }
}

bool RunIteration(const SimConfig& config, const SimPlan& plan, std::size_t iteration,
                  SimVerdict& verdict) {
    auto instance_or = SimInstance::Create(InstanceOptions(config, plan.toggles));
    if (!instance_or.ok()) {
        verdict.ok = false;
        verdict.detail = "seed=" + std::to_string(config.seed) + " iteration=" +
                         std::to_string(iteration) +
                         ": instance creation failed: " + instance_or.status().message();
        return false;
    }

    Oracle oracle;
    Iteration it{*instance_or.value(), oracle, verdict, config, iteration};
    it.trace.Note("toggles " + plan.toggles.Describe());
    WaystoneOptIn opt_in(plan.toggles.waystone, config.seed, plan.entries.size(), iteration);
    WarmTraffic warms(config, iteration);

    std::uint64_t fired_before = 0;
    bool fail_stopped = false;

    // BR-S8's window, from its own fork of the seed (`SimConfig::backup`).
    std::optional<std::size_t> backup_open_after, backup_stop_after;
    Rng backup_rng = Rng(config.seed).Fork("backup/" + std::to_string(iteration));
    if (config.backup && !it.faults_on() && plan.entries.size() >= 4) {
        const std::size_t n = plan.entries.size();
        backup_open_after = backup_rng.Below(n / 2);
        backup_stop_after = *backup_open_after + 1 + backup_rng.Below(n - *backup_open_after - 2);
    }
    std::optional<SimBackupImage> backup;
    std::optional<Oracle> at_stop;
    // Every relation an op named before the stop, so the restore can be
    // asked that the ones the oracle no longer holds - dropped - stay gone.
    std::set<std::string> named_before_stop;
    std::set<std::string> dropped_at_stop;

    if (config.nth_fault.has_value() && !config.nth_fault->at_mount) {
        ArmNthFault(*config.nth_fault, it.instance.page_device(), it.instance.log_device());
        ++verdict.faults_armed;
        it.trace.Note("armed " + config.nth_fault->Describe());
    }
    for (std::size_t i = 0; i < plan.entries.size(); ++i) {
        const SimPlan::Entry& entry = plan.entries[i];
        for (const FaultKind kind : entry.faults) {
            ArmFault(ScheduledFault{i, kind}, it.instance.page_device(),
                     it.instance.log_device());
            ++verdict.faults_armed;
            it.trace.Note("armed " + ScheduledFault{i, kind}.Describe());
        }
        if (backup_stop_after && i <= *backup_stop_after && !entry.op.table.empty()) {
            named_before_stop.insert(entry.op.table);
        }
        opt_in.Before(it.instance, entry.op, i);
        if (const std::string wrong = warms.Before(it.instance, entry.op); !wrong.empty()) {
            Fail(it, "before op " + std::to_string(i) + ": " + wrong);
            return false;
        }
        const bool op_ok = ExecuteOp(it, entry.op, i);
        // **The reclaim's tick, between statements** (BF-R8): one bounded
        // step after every op, so a mount's reclaim runs while the stream
        // creates - freed ids reused before the clear - and a crash the seed
        // places can land in the middle of it.
        if (op_ok && !it.instance.log_stopped()) {
            const Status stepped = it.instance.ReclaimStep();
            // A refusal is the next step's to retry; damage is not.
            if (stepped.code() == StatusCode::kCorruption && !it.faults_on()) {
                Fail(it, "the tick after op " + std::to_string(i) + ": " + stepped.message());
                return false;
            }
        }
        if (it.faults_on()) {
            const std::uint64_t fired =
                InjectionsFired(it.instance.page_device(), it.instance.log_device());
            // Carried on every op, not summed once the loop ends: a failing
            // iteration leaves through the `return` below, and the counter
            // that says whether the schedule really disturbed the engine
            // read zero on exactly the runs it is wanted for.
            verdict.faults_fired = fired;
            if (fired != fired_before) {
                it.trace.Note("fired " + std::to_string(fired - fired_before) + " by op " +
                              std::to_string(i));
                fired_before = fired;
            }
        }
        if (!op_ok) return false;

        if (config.checkpoint_every != 0 && (i + 1) % config.checkpoint_every == 0 &&
            !it.instance.log_stopped()) {
            const Status checkpointed = it.instance.RunCheckpoint();
            // An injected device error may fail one; the next retries it,
            // as the server's cadence does. Without faults it is a failure.
            if (!checkpointed.ok() && !it.faults_on()) {
                Fail(it, "checkpoint after op " + std::to_string(i) + ": " +
                             checkpointed.message());
                return false;
            }
            if (checkpointed.ok()) ++verdict.checkpoints;
            it.trace.Note("checkpoint after op " + std::to_string(i) + ": " +
                          (checkpointed.ok() ? std::string("ok") : checkpointed.message()));
        }

        // Half a period later, a run abandoned between its steps (BI-S2): the
        // crash anywhere after it must recover from the anchor before it.
        if (config.checkpoint_every > 1 &&
            (i + 1) % config.checkpoint_every == config.checkpoint_every / 2 &&
            !it.instance.log_stopped()) {
            const Status abandoned = it.instance.AbandonCheckpointMidSteps();
            if (!abandoned.ok() && !it.faults_on()) {
                Fail(it, "abandoned checkpoint after op " + std::to_string(i) + ": " +
                             abandoned.message());
                return false;
            }
            if (abandoned.ok()) ++verdict.abandoned_checkpoints;
            it.trace.Note("abandoned checkpoint after op " + std::to_string(i) + ": " +
                          (abandoned.ok() ? std::string("ok") : abandoned.message()));
        }

        if (backup_open_after && i == *backup_open_after) {
            // No anchor yet (the boot's completion checkpoint publishes one)
            // is the only refusal; the window is then simply not taken.
            if (it.instance.BackupStart()) it.trace.Note("backup opened after op " + std::to_string(i));
        } else if (it.instance.backup_open() && backup_stop_after && i == *backup_stop_after) {
            auto taken = it.instance.BackupStop();
            if (!taken.ok()) {
                Fail(it, "backup stop after op " + std::to_string(i) + ": " +
                             taken.status().message());
                return false;
            }
            backup = std::move(taken.value());
            it.instance.StartArchive(backup->stop - 1);
            // The oracle at the stop: a transaction open there is rolled
            // back by the restore, and everything acknowledged before it is
            // durable (STOP synced the log).
            at_stop.emplace(oracle);
            if (at_stop->in_txn()) at_stop->Rollback();
            at_stop->MarkSynced();
            for (const std::string& table : named_before_stop) {
                if (!at_stop->HasTable(table)) dropped_at_stop.insert(table);
            }
            it.trace.Note("backup stopped after op " + std::to_string(i));
        } else if (it.instance.backup_open()) {
            if (Status s = it.instance.BackupCopy(1 + static_cast<std::uint32_t>(
                                                          backup_rng.Below(16)));
                !s.ok()) {
                Fail(it, "backup copy after op " + std::to_string(i) + ": " + s.message());
                return false;
            }
        }

        // **Fail-stop** (`wal/stream.hpp`): after a failed log write or sync the
        // instance refuses every write until it restarts, so the rest of the
        // plan would check nothing but refusals. The iteration ends its ops
        // here and goes to the crash and the restart, whatever its mode.
        // Asked after the checkpoint, whose own records can be what stopped
        // it - after a plan's last op, a stop missed here reached the clean
        // shutdown and failed it.
        // The power is gone (BS-A9): nothing more reaches either device, so
        // the run goes to the crash as a fail-stop does.
        if (it.instance.page_device().power_lost()) {
            it.trace.Note("power lost by op " + std::to_string(i));
            fail_stopped = true;
            break;
        }
        if (it.instance.log_stopped()) {
            it.trace.Note("log fail-stopped after op " + std::to_string(i));
            ++verdict.fail_stops;
            fail_stopped = true;
            break;
        }
    }
    // Before any ending takes the engine they are counted on.
    warms.Count(it.instance, verdict);
    // The rollback closing a fault run still faces its armed power loss, and
    // can be the write it strikes at: a probe would then read dead devices.
    if (!fail_stopped && it.faults_on()) {
        CloseOpenTransaction(it);
        fail_stopped = it.instance.page_device().power_lost();
        // Its unwind refused part-way stops the log (CL-Q7 (b)), as a refused
        // append always did: a fail-stop, not a run to shut down cleanly.
        if (!fail_stopped && it.instance.log_stopped()) {
            it.trace.Note("log fail-stopped by the closing rollback");
            ++verdict.fail_stops;
            fail_stopped = true;
        }
    }
    if (fail_stopped) {
        // No quiescence probe and no clean shutdown: a stopped instance is
        // unhealthy by design and cannot shut down. The crash is what the
        // operator's restart starts from, with every injection disarmed as
        // the probe would have: the faults were the run's, not the restart's.
        DisarmInjections(it);
        CutPower(it);
    } else {
        if (it.faults_on()) {
            // An iteration whose every CREATE TABLE died verified *nothing* —
            // no read compared, no count checked, no relation reconciled — and
            // "SIM ok" would be a false report of it. The retry above makes
            // this rare; saying so when it happens is what keeps the counter
            // beside it honest rather than decorative.
            if (it.oracle.tables().empty()) {
                Fail(it, "every CREATE TABLE was lost to an injected error, so this iteration "
                         "checked nothing");
                return false;
            }
            if (!ProbeQuiesced(it)) return false;
        }

        switch (config.mode) {
            case SimMode::kClean:
                CloseOpenTransaction(it);
                if (Status s = it.instance.CleanShutdown(); !s.ok()) {
                    Fail(it, s.message());
                    return false;
                }
                break;
            case SimMode::kSyncCrash: {
                // Deliberately *not* closing an open transaction: a crash with
                // one in flight is what undo exists for, and the SYNC below
                // makes its pages durable first. The oracle's committed state
                // never held it, so its removal is recovery's to owe.
                const std::string reply = it.instance.Execute("SYNC");
                if (reply == "OK synced") {
                    oracle.MarkSynced();
                } else if (!it.faults_on()) {
                    Fail(it, "pre-crash SYNC: " + reply);
                    return false;
                }
                CutPower(it);
                break;
            }
            case SimMode::kCrash:
                CutPower(it);
                break;
        }
    }

    // Recorded before the reboot as well as after it: a run whose reboot
    // fails is the one whose counts are wanted.
    const auto record_recycling = [&] {
        verdict.recycles = it.instance.recycles();
        verdict.unasked_purged_entries = it.instance.unasked_purged_entries();
        verdict.unasked_retired_rows = it.instance.unasked_retired_rows();
        verdict.head_entries_purged = it.instance.head_entries_purged();
        verdict.leaves_unlinked = it.instance.leaves_unlinked();
        verdict.leaves_freed = it.instance.leaves_freed();
        verdict.owed_released = it.instance.owed_released();
        verdict.varheap_set_back = it.instance.varheap_set_back();
        verdict.varheap_filled = it.instance.varheap_filled();
        verdict.varheap_handed = it.instance.varheap_handed();
        verdict.segments_recycled = it.instance.segments_recycled();
        verdict.bodies_taken = it.instance.bodies_taken();
        verdict.crashes_reviving_segments = it.instance.crashes_reviving_segments();
    };
    record_recycling();
    if (!it.faults_on() && it.instance.detach_refusals() != 0) {
        Fail(it, std::to_string(it.instance.detach_refusals()) +
                     " recycling detach(es) refused with no fault armed");
        return false;
    }
    if (config.nth_fault.has_value() && config.nth_fault->at_mount) {
        ArmNthFault(*config.nth_fault, it.instance.page_device(), it.instance.log_device());
        ++verdict.faults_armed;
        it.trace.Note("armed " + config.nth_fault->Describe());
    }
    Status rebooted = it.instance.Reboot();
    if (config.nth_fault.has_value() && config.nth_fault->at_mount) {
        verdict.faults_fired =
            InjectionsFired(it.instance.page_device(), it.instance.log_device());
        it.mount_faulted = verdict.faults_fired != 0;
        DisarmInjections(it);
        // A mount the power left is no mount, whatever it answered.
        if (!rebooted.ok() || it.instance.page_device().power_lost()) {
            // The restart after a refused mount: a power cut, then a mount
            // with nothing armed, which must recover what the first would have.
            it.trace.Note("the mount refused under the fault: " + rebooted.message());
            ++verdict.mounts_refused;
            // A power lost during the mount cuts recovery's own writes too.
            CutPower(it, "/mount");
            it.mount_faulted = false;  // the mount that stands ran with nothing armed
            rebooted = it.instance.Reboot();
        }
    }
    // **A torn page is healed, or refused, never served** (BS-S4, BS-Q5 (a)
    // as DB-Q6 flipped it): a logged page torn outside a mount is healed -
    // its image or its PAGE_INIT is in the replay range (DB-R1) - so refusing
    // one is a failure and the run goes on to reconcile it. A tear DB leaves
    // unhealed (page 0, a map page, a headerless or unlogged page, the
    // mount's own write) may be refused - the mount naming `Corruption`, the
    // reclaim's read, or the integrity sweep's cold read of that page and no
    // other - and the iteration then has nothing left to reconcile.
    const auto refused_torn = [&](const Status& s) {
        if (!it.torn_page.has_value() || s.code() != StatusCode::kCorruption) return false;
        if (it.tear_healable) {
            Fail(it, "torn page " + std::to_string(*it.torn_page) +
                         " of a logged class was refused, not healed (DB-R1): " + s.message());
            return false;
        }
        ++verdict.tears_refused;
        it.trace.Note("the restart refused torn page " + std::to_string(*it.torn_page) + ": " +
                      s.message());
        return true;
    };
    if (!rebooted.ok()) {
        if (refused_torn(rebooted)) return true;
        Fail(it, "reboot failed: " + rebooted.message());
        return false;
    }
    // What the mount owes, freed before anything reads the volume - the
    // run's tick would have, given time.
    if (Status s = it.instance.SettleReclaim(); !s.ok()) {
        if (refused_torn(s)) return true;
        Fail(it, "the mount's reclaim did not finish: " + s.message());
        return false;
    }

    const IntegrityReport report =
        CheckInstance(it.instance.store(), it.instance.page_device(), it.instance.catalog(),
                      // Raising the ceiling past the log is recovery's work, so a
                      // boot without it has none to check by.
                      config.skip_recovery ? 0 : it.instance.superblock().next_trx_id());
    if (!report.ok()) {
        const bool torn_only =
            it.torn_page.has_value() &&
            std::all_of(report.findings.begin(), report.findings.end(),
                        [&](const Finding& f) { return f.page_id == *it.torn_page; });
        if (torn_only && refused_torn(Status::Corruption(report.Summary()))) return true;
        Fail(it, report.Summary());
        return false;
    }

    Reconcile(it);
    ReconcileDrops(it);
    ReconcileAssertion(it);
    if (verdict.ok) CountUnreached(it, it.instance);
    if (it.tear_healable && verdict.ok) ++verdict.tears_healed;
    record_recycling();
    if (!verdict.ok || !backup.has_value()) return verdict.ok;

    // **The backup, restored** (BR-S8): onto fresh devices, recovered past
    // its stop, integral, and holding exactly what the oracle held at the
    // stop - every acknowledged row, none written after.
    auto restored = SimInstance::CreateFromBackup(InstanceOptions(config, plan.toggles), *backup);
    if (!restored.ok()) {
        Fail(it, "restore of the iteration's backup failed: " + restored.status().message());
        return false;
    }
    if (Status s = restored.value()->SettleReclaim(); !s.ok()) {
        Fail(it, "the restore's reclaim did not finish: " + s.message());
        return false;
    }
    const IntegrityReport restored_report = CheckInstance(
        restored.value()->store(), restored.value()->page_device(), restored.value()->catalog(),
        restored.value()->superblock().next_trx_id());
    if (!restored_report.ok()) {
        Fail(it, "restored backup: " + restored_report.Summary());
        return false;
    }
    SimConfig as_synced = config;
    as_synced.mode = SimMode::kSyncCrash;  // every row at the stop was synced
    Iteration restore_it{*restored.value(), *at_stop, verdict, as_synced, iteration};
    restore_it.trace = it.trace;
    restore_it.trace.Note("reconciling the restored backup (start " +
                          std::to_string(backup->start) + ", stop " +
                          std::to_string(backup->stop) + ")");
    Reconcile(restore_it);
    // The mirror of BR-R1's defect: a relation dropped and committed before
    // the stop must not come back.
    for (const std::string& table : dropped_at_stop) {
        if (!IsErr(restored.value()->Execute(std::string("SELECT ") + kReadColumns + " FROM " + table))) {
            Fail(restore_it, "restored backup: relation '" + table +
                                 "', dropped before the stop, is back");
        }
    }
    if (verdict.ok) CountUnreached(restore_it, *restored.value());
    verdict.bodies_taken += restored.value()->bodies_taken();
    if (!verdict.ok) return false;
    ++verdict.backups_restored;

    // **A standby laid out from the same backup** (HA-AA-001-S1), following
    // what the instance archived since - its crash, its recovery and what came
    // after included - and crashed at operations the seed draws.
    it.instance.ArchiveSealed();
    std::set<std::string> tables;
    for (const SimPlan::Entry& entry : plan.entries) {
        if (!entry.op.table.empty()) tables.insert(entry.op.table);
    }
    std::vector<std::string> queries;
    for (const std::string& table : tables) {  // one dropped is refused by both
        queries.push_back(std::string("SELECT ") + kReadColumns + " FROM " + table +
                          " ORDER BY id");
    }
    auto standby = CheckStandby(InstanceOptions(config, plan.toggles), *backup,
                                it.instance.archive(), queries, backup_rng.Next(), /*crashes=*/2);
    it.instance.StopArchive();
    if (!standby.ok()) {
        Fail(it, "the standby: " + standby.status().message());
        return false;
    }
    ++verdict.standbys_checked;
    verdict.standby_segments += standby.value().segments;
    return true;
}

}  // namespace

void SimVerdict::Absorb(const SimVerdict& other) {
    ops_run += other.ops_run;
    reads_checked += other.reads_checked;
    writes_checked += other.writes_checked;
    transactions += other.transactions;
    read_only_transactions += other.read_only_transactions;
    locking_reads += other.locking_reads;
    faults_armed += other.faults_armed;
    faults_fired += other.faults_fired;
    errored_ops += other.errored_ops;
    reads_skipped += other.reads_skipped;
    counts_skipped += other.counts_skipped;
    ops_on_lost_relation += other.ops_on_lost_relation;
    gated_missing_rows += other.gated_missing_rows;
    named_placed += other.named_placed;
    named_duplicate += other.named_duplicate;
    named_exhausted += other.named_exhausted;
    named_rebound += other.named_rebound;
    column_steps += other.column_steps;
    columns_cleaned += other.columns_cleaned;
    conversions += other.conversions;
    conversions_refused += other.conversions_refused;
    checkpoints += other.checkpoints;
    abandoned_checkpoints += other.abandoned_checkpoints;
    recycles += other.recycles;
    unasked_purged_entries += other.unasked_purged_entries;
    unasked_retired_rows += other.unasked_retired_rows;
    head_entries_purged += other.head_entries_purged;
    leaves_unlinked += other.leaves_unlinked;
    leaves_freed += other.leaves_freed;
    owed_released += other.owed_released;
    varheap_set_back += other.varheap_set_back;
    varheap_filled += other.varheap_filled;
    varheap_handed += other.varheap_handed;
    segments_recycled += other.segments_recycled;
    crashes_reviving_segments += other.crashes_reviving_segments;
    backups_restored += other.backups_restored;
    standbys_checked += other.standbys_checked;
    standby_segments += other.standby_segments;
    bodies_taken += other.bodies_taken;
    assertion_totals_checked += other.assertion_totals_checked;
    assertion_unenforcing += other.assertion_unenforcing;
    assertion_lost += other.assertion_lost;
    fail_stops += other.fail_stops;
    mounts_refused += other.mounts_refused;
    derived_reads += other.derived_reads;
    slots_reused += other.slots_reused;
    constraint_refusals += other.constraint_refusals;
    constraint_admissions += other.constraint_admissions;
    keyed_placed += other.keyed_placed;
    keyed_held += other.keyed_held;
    keys_moved += other.keys_moved;
    indexes_created += other.indexes_created;
    log_cuts += other.log_cuts;
    page_cuts += other.page_cuts;
    unsynced_pages += other.unsynced_pages;
    kept_pages += other.kept_pages;
    in_flight_pages += other.in_flight_pages;
    tears += other.tears;
    tears_refused += other.tears_refused;
    tears_healed += other.tears_healed;
    unlogged_ddl_lost_tables += other.unlogged_ddl_lost_tables;
    volume_censuses += other.volume_censuses;
    volume_unreached += other.volume_unreached;
    volume_unprovable += other.volume_unprovable;
    volume_incomplete += other.volume_incomplete;
    warms += other.warms;
    warm_keys_read += other.warm_keys_read;
    warm_pages += other.warm_pages;
    warm_pages_used += other.warm_pages_used;
    warm_relation_drops += other.warm_relation_drops;
    for (const auto& [name, n] : other.volume_unreached_by_class) {
        volume_unreached_by_class[name] += n;
    }
    if (ok && !other.ok) {
        ok = false;
        detail = other.detail;
    }
}

SimPlan BuildPlan(const SimConfig& config, std::size_t iteration) {
    const Rng iteration_rng =
        Rng(config.seed).Fork("iteration/" + std::to_string(iteration));

    SimPlan plan;
    plan.toggles = TogglesFor(config, iteration_rng);

    // The crash point is drawn before the ops are, so the plan holds
    // exactly the ops that will run: an iteration that crashes at op 40
    // *is* a forty-op plan, and the mode says what happens after the last
    // one.
    std::size_t stop_at = config.ops;
    if (config.mode != SimMode::kClean) {
        Rng crash_rng = iteration_rng.Fork("crash");
        stop_at = 1 + crash_rng.Below(config.ops);
    }

    const FaultSchedule faults(iteration_rng.Fork("faults"), config.ops, config.faults,
                               config.fault_rate);
    Workload workload(iteration_rng.Fork("workload"), config.profile, config.shapes);
    // The seeds that unlink; under `--heap` every odd one.
    workload.set_queue_deletes(config.heap ? config.seed % 2 == 1 : config.seed % 8 == 3);
    workload.set_heap(config.heap);
    workload.set_long_values(config.long_values);
    workload.set_conversions(config.conversions);
    workload.set_vectors(config.vectors);

    plan.entries.reserve(stop_at);
    for (std::size_t i = 0; i < stop_at; ++i) {
        SimPlan::Entry entry;
        for (const ScheduledFault& fault : faults.At(i)) entry.faults.push_back(fault.kind);
        entry.op = workload.Next();
        plan.entries.push_back(std::move(entry));
    }
    return plan;
}

SimVerdict RunPlan(const SimConfig& config, const SimPlan& plan, std::size_t iteration) {
    SimVerdict verdict;
    verdict.iterations_run = 1;
    RunIteration(config, plan, iteration, verdict);
    return verdict;
}

SimVerdict RunSimulation(const SimConfig& config) {
    SimVerdict verdict;
    for (std::size_t i = 0; i < config.iterations; ++i) {
        const SimVerdict one = RunPlan(config, BuildPlan(config, i), i);
        verdict.iterations_run = i + 1;
        verdict.Absorb(one);
        if (!verdict.ok) break;
    }
    return verdict;
}

bool ScanAgreesWithOracle(SimInstance& instance, const Oracle& oracle, std::string& why) {
    for (const auto& [table, rows] : oracle.tables()) {
        const std::string reply = instance.Execute(std::string("SELECT ") + kReadColumns + " FROM " + table);
        if (IsErr(reply)) {
            why = "relation '" + table + "' answers an error: " + reply;
            return false;
        }
        std::string detail;
        if (!ReadAgrees(reply, oracle.ExpectAll(table), /*ordered=*/false, oracle, table,
                        detail)) {
            why = "relation '" + table + "': " + detail;
            return false;
        }
    }
    return true;
}

// Whether two instances answered one statement the same way, for the
// toggle pairing's purposes (SIM06). Three tiers, and the tier is decided
// by what the statement *is*, not by patching strings that happened to
// differ:
//
//   **Queries and mutations — byte for byte**, a read in no promised order
//   (no `ORDER BY`: a heap's walk is its pages') by its rows. Every SELECT, every
//   `UPDATED <n>` / `DELETED <n>`, every transaction reply. This is the
//   invariant: no advisory feature may change an answer.
//
//   **INSERT — the assigned id, not the placement.** The reply carries
//   `page=` and `slot=`, and the advisory features keep their own state in
//   `sys.*` relations whose pages come out of the same free map, so a
//   trail or a Cabin shifts the next user page by one or two. Invariant 8
//   promises the advisory state cannot change what a query answers; it
//   never promised the free map would allocate identically, and asserting
//   that would be asserting a coincidence. The id is compared, because the
//   id is identity (invariant 11) and every later statement names rows by
//   it.
//
//   **Declarations — acceptance only.** `CREATE CABIN` appends a WARN when
//   the access statistics hold no filter on the column, which reports
//   advisory state *on purpose*: that is what a declaration's reply is
//   for. It is not a row anyone reads. `CREATE PATTERN` was the other
//   declaration here until 2026-08-31.
bool SameOutcome(const Op& op, const std::string& bare, const std::string& full) {
    switch (op.kind) {
        case Op::Kind::kCreateTable:
        case Op::Kind::kCreateCabin:
        case Op::Kind::kCreateIndex:
        case Op::Kind::kPurgeIndex:  // its count is the tree's, not a row's
        case Op::Kind::kCreateAssertion:
        case Op::Kind::kDropTable:  // its reply names an oid the features move
            return IsErr(bare) == IsErr(full);
        case Op::Kind::kInsert:
            return ParseInsertedId(bare) == ParseInsertedId(full);
        // Rows in no promised order (no `ORDER BY`, CB-S2): the same rows.
        case Op::Kind::kSelectJoin:
        case Op::Kind::kSelectAggregate:
        case Op::Kind::kSelectRange:
        case Op::Kind::kFilterScan:
        case Op::Kind::kSelectSubquery: {
            if (IsErr(bare) || IsErr(full)) return bare == full;
            std::vector<std::string> a = RowsOf(bare);
            std::vector<std::string> b = RowsOf(full);
            std::sort(a.begin(), a.end());
            std::sort(b.begin(), b.end());
            return a == b;
        }
        case Op::Kind::kInsertKeyed:
        case Op::Kind::kMoveKey:
            // Written or refused alike. A placement's reply names a page and
            // a refusal the key's index by its relation's oid, which the
            // features' own objects move.
            if (!IsErr(bare) && !IsErr(full)) {
                return op.kind == Op::Kind::kInsertKeyed || bare == full;
            }
            return IsErr(bare) == IsErr(full) &&
                   IsKeyHeldRefusal(bare) == IsKeyHeldRefusal(full);
        case Op::Kind::kInsertNamed:
            // The refusal's reason, not its text: a duplicate's names the
            // page, which the features' own pages move.
            return IsErr(bare) == IsErr(full) &&
                   IsDuplicateRefusal(bare) == IsDuplicateRefusal(full) &&
                   IsExhaustedRefusal(bare) == IsExhaustedRefusal(full) &&
                   ParseInsertedId(bare) == ParseInsertedId(full);
        default:
            return bare == full;
    }
}

SimVerdict RunTogglePairing(const SimConfig& config) {
    // Every advisory feature off against every one on. Nothing else
    // differs: same seed, same op stream, same devices, and no faults — an
    // injected error lands on whichever instance reaches the device first,
    // which would diverge the pair for a reason that is not the features'.
    FeatureToggles off;
    off.waystone = off.cabins = off.access_statistics = off.read_off_reactor = false;
    FeatureToggles on;
    on.waystone = on.cabins = on.access_statistics = on.read_off_reactor = true;

    // The op stream is the plan's, not a second copy of the generator's
    // seeding: the same `.sim` case file that replays a crash run replays
    // this one, which is what makes a divergence found here shrinkable.
    // The mode is forced clean so the plan is the whole op budget rather
    // than a crash prefix — the pairing never crashes.
    SimConfig plan_config = config;
    plan_config.mode = SimMode::kClean;
    plan_config.faults = FaultProfile::kNone;

    SimVerdict verdict;
    for (std::size_t iteration = 0; iteration < config.iterations; ++iteration) {
        ++verdict.iterations_run;
        const SimPlan plan = BuildPlan(plan_config, iteration);

        SimConfig bare_config = config;
        bare_config.warm = false;
        auto bare = SimInstance::Create(InstanceOptions(bare_config, off));
        auto full = SimInstance::Create(InstanceOptions(config, on));
        if (!bare.ok() || !full.ok()) {
            verdict.ok = false;
            verdict.detail = "instance creation failed";
            return verdict;
        }

        // On the instance with the features on only: the opt-in is what
        // turns its recorder on for a shape, and the bare instance has none.
        WaystoneOptIn opt_in(on.waystone, config.seed, plan.entries.size(), iteration);
        WarmTraffic warms(config, iteration);
        for (std::size_t i = 0; i < plan.entries.size(); ++i) {
            const Op& op = plan.entries[i].op;
            opt_in.Before(*full.value(), op, i);
            if (const std::string wrong = warms.Before(*full.value(), op); !wrong.empty()) {
                verdict.ok = false;
                verdict.detail = "seed=" + std::to_string(config.seed) + " iteration=" +
                                 std::to_string(iteration) + ": before op " + std::to_string(i) +
                                 ": " + wrong;
                return verdict;
            }
            const std::string bare_reply = bare.value()->Execute(op.sql);
            const std::string full_reply = full.value()->Execute(op.sql);
            ++verdict.ops_run;
            if (SameOutcome(op, bare_reply, full_reply)) continue;
            verdict.ok = false;
            verdict.detail = "seed=" + std::to_string(config.seed) +
                             " iteration=" + std::to_string(iteration) + ": op " +
                             std::to_string(i) + " [" + op.sql +
                             "] answers differently with the advisory features on:\n" +
                             "    off (" + off.Describe() + "): " + bare_reply + "\n" +
                             "    on  (" + on.Describe() + "): " + full_reply;
            return verdict;
        }
        warms.Count(*full.value(), verdict);
    }
    return verdict;
}

}  // namespace kds::sim
