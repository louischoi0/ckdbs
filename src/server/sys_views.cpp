#include "kds/server/sys_views.hpp"

#include <cmath>
#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <limits>
#include <map>
#include <set>
#include <span>
#include <string>
#include <unordered_map>
#include <utility>

#include "kds/catalog/keystone_budget.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/statistics_document.hpp"
#include "kds/exec/plan_ddl.hpp"
#include "kds/exec/assertion_catalog.hpp"
#include "kds/exec/catalog_view.hpp"
#include "kds/exec/extension_catalog.hpp"
#include "kds/exec/functions.hpp"
#include "kds/ext/registry.hpp"
#include "kds/exec/transition_catalog.hpp"
#include "kds/exec/step_chain.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/sched/ash_sampler.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/volume_census.hpp"
#include "kds/storage/anchor_page.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/index/index_tree.hpp"
#include "kds/stats/checkpoint_log.hpp"
#include "kds/stats/optimizer_signals.hpp"
#include "kds/stats/leaf_stats.hpp"
#include "kds/stats/refusal_stats.hpp"
#include "kds/stats/txn_stats.hpp"
#include "kds/stats/relation_stats.hpp"
#include "kds/stats/wait_event.hpp"
#include "kds/stats/statement_stats.hpp"

// The builders of every `sys` view (`include/kds/server/sys_views.hpp`).
//
// ---- Locking ---------------------------------------------------------------
//
// A builder reads what the `SHOW` handler it replaced read, under the same
// holds: the catalog's typed readers, the page store's pinned reads, the
// Cabin store's and the enforcer's own latched accessors, and the cabin
// optimizer's published view (`ControllerView`). It takes no hold of its
// own and keeps none past its return; the rows it returns are copies.

namespace kds::server {

namespace {

bool IEquals(std::string_view a, std::string_view b) {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
               return std::tolower(static_cast<unsigned char>(x)) ==
                      std::tolower(static_cast<unsigned char>(y));
           });
}

constexpr std::uint32_t kInt = catalog::kTypeValUint64;
// An integer that can be negative: declared, so it is ordered, filtered and
// sent as one.
constexpr std::uint32_t kSignedInt = catalog::kTypeValInt64;
constexpr std::uint32_t kStr = catalog::kTypeValVarchar;
// UTC epoch microseconds (`docs/spec/types.md` TY4), compared and rendered
// as a timestamp, so `WHERE started > '...'` reads as written.
constexpr std::uint32_t kTimestamp = catalog::kTypeValTimestamp;

// Every memory-resident statistics store keeps a part per core
// (`stats/per_core_ring.hpp`), so a view reads every core's rows.
static_assert(stats::kStatsParts == kMaxCores, "a part for every core an instance runs");

// The registry, in the order `SysViewNames()` reports them. The first five
// are the catalog views that predate BO.
constexpr SysViewSpec kViews[] = {
    {"tables"},
    {"columns", ViewKeyMode::kChecked, "rel_name", kStr},
    {"objects"},
    {"types"},
    {"patterns"},
    {"namespaces"},
    {"indexes"},
    {"fkeys"},
    {"access_stats"},
    {"relation_stats"},
    {"cabins"},
    {"assertions"},
    {"transitions"},
    {"plans"},
    {"extensions"},
    {"templates"},
    {"functions"},
    {"views"},
    {"plan_advice"},
    {"lever_log"},
    {"statistics"},
    {"statistics_history"},
    {"column_statistics"},
    {"statistics_gathers"},
    {"cabin_optimizer"},
    {"lock_waits"},
    {"advisory_locks"},
    {"statement_stats"},
    {"statement_histogram"},
    {"refusal_stats"},
    {"checkpoints"},
    {"volume_census"},
    {"wait_event_names"},
    {"wait_stats"},
    {"wait_histogram"},
    {"commit_wait_spans"},
    {"commit_wait_span_histogram"},
    {"run_queue_waits"},
    {"run_queue_histogram"},
    {"txn_histogram"},
    {"session_waits"},
    {"session_state"},
    {"ash"},
    {"page_slots", ViewKeyMode::kRequired, "page_id", kInt},
    {"meta"},
};

parser::AstValue Int(std::uint64_t v) {
    parser::AstValue out;
    out.type = parser::ValueType::kInt;
    out.int_val = static_cast<std::int64_t>(v);
    // `raw_int_text` carries a uint64 above INT64_MAX (row_codec.hpp).
    if (v > static_cast<std::uint64_t>(INT64_MAX)) out.raw_int_text = std::to_string(v);
    return out;
}

// A `kSignedInt` column's value.
parser::AstValue SignedInt(std::int64_t v) {
    parser::AstValue out;
    out.type = parser::ValueType::kInt;
    out.int_val = v;
    return out;
}

parser::AstValue Str(std::string_view v) {
    parser::AstValue out;
    out.type = parser::ValueType::kStr;
    out.str_val = std::string(v);
    return out;
}

// A column that has no value on this row - an unreadable index's height,
// a Cabin's counters with no store - rather than a 0 that reads as one.
parser::AstValue Null() {
    parser::AstValue out;
    out.type = parser::ValueType::kNull;
    return out;
}

parser::AstValue Bool(bool v) { return Int(v ? 1 : 0); }

// A UTC epoch-microsecond instant, declared `kTimestamp`.
parser::AstValue Timestamp(std::int64_t us) {
    parser::AstValue out;
    out.type = parser::ValueType::kInt;
    out.int_val = us;
    return out;
}

// A transaction id, NULL where there is none: 0 names no transaction.
parser::AstValue TrxId(std::uint64_t id) { return id == 0 ? Null() : Int(id); }

// The labels a view prints beside a relation's oid: its namespace's SQL
// spelling and its name - the pair that names it (namespace.md NS6). Read once
// per view, from one table list and one namespace list under the view's
// visibility, so a view is O(rows + relations); NULL for an oid neither list
// holds, as a relation gone reads.
class RelationLabels {
public:
    static StatusOr<RelationLabels> Read(catalog::Catalog& catalog, const txn::ReadView* view) {
        RelationLabels out;
        out.namespaces_[catalog::kNamespaceSys] = std::string(catalog::kNamespaceSysName);
        out.namespaces_[catalog::kNamespacePublic] = std::string(catalog::kNamespacePublicName);
        auto namespaces = catalog.ListNamespaces(view);
        if (!namespaces.ok()) return namespaces.status();
        for (const catalog::SysObjectRow& row : namespaces.value()) {
            out.namespaces_[row.oid] = std::string(catalog::NameView(row.name));
        }
        auto tables = catalog.ListTables(view);
        if (!tables.ok()) return tables.status();
        for (const catalog::SysObjectRow& row : tables.value()) {
            out.relations_[row.oid] = {row.namespace_oid, std::string(catalog::NameView(row.name))};
        }
        // A view is a name a binding and a plan carry too (DP-R4, DP-R5).
        if (catalog.AnyView()) {
            auto views = catalog.ListViews(view);
            if (!views.ok()) return views.status();
            for (const catalog::ViewDef& def : views.value()) {
                out.relations_[def.oid] = {def.namespace_oid, def.name};
            }
        }
        return out;
    }

    // A namespace oid's spelling.
    parser::AstValue Spelling(catalog::Oid namespace_oid) const {
        const auto it = namespaces_.find(namespace_oid);
        return it == namespaces_.end() ? Null() : Str(it->second);
    }
    parser::AstValue Namespace(catalog::Oid rel_oid) const {
        const auto it = relations_.find(rel_oid);
        return it == relations_.end() ? Null() : Spelling(it->second.first);
    }
    parser::AstValue Name(catalog::Oid rel_oid) const {
        const auto it = relations_.find(rel_oid);
        return it == relations_.end() ? Null() : Str(it->second.second);
    }
    // `ns.name`, or `oid <n>` for a relation gone: a plan row's spelling.
    std::string Qualified(catalog::Oid rel_oid) const {
        const auto it = relations_.find(rel_oid);
        if (it == relations_.end()) return "oid " + std::to_string(rel_oid);
        const parser::AstValue ns = Spelling(it->second.first);
        return (ns.type == parser::ValueType::kNull ? std::string() : ns.str_val + ".") +
               it->second.second;
    }

private:
    std::unordered_map<catalog::Oid, std::string> namespaces_;
    std::unordered_map<catalog::Oid, std::pair<catalog::Oid, std::string>> relations_;
};

// ---- A statement's binding, as `sys.statement_stats` and
// `sys.statement_histogram` print it (DI-S1, `stats/statement_binding.hpp`) ----

// `bound`, `none` (the statement declared no relation) or `over` (it declared
// more than a binding holds, so the row is every such statement's of the
// shape and names none of them).
parser::AstValue BindingState(const stats::StatementBinding& b) {
    return Str(b.over ? "over" : b.none() ? "none" : "bound");
}

// The namespace the statement's unqualified names were resolved in: its
// spelling, `oid <n>` once it is gone, NULL where the statement wrote none.
parser::AstValue BindingNamespace(const stats::StatementBinding& b, const RelationLabels& labels) {
    if (b.namespace_oid == 0) return Null();
    const parser::AstValue spelled = labels.Spelling(b.namespace_oid);
    return spelled.type == parser::ValueType::kNull
               ? Str("oid " + std::to_string(b.namespace_oid))
               : spelled;
}

// The bound relations, each `ns.name` or `oid <n>` once it is gone, in the
// binding's order, joined as `sys.plans` joins its own (`, `): a relation's
// spelling holds no comma, so the list splits where it was joined. NULL for
// a row with no relation to name.
parser::AstValue BindingRelations(const stats::StatementBinding& b, const RelationLabels& labels) {
    if (b.n == 0) return Null();
    std::string out;
    for (std::size_t i = 0; i < b.n; ++i) {
        if (i != 0) out += ", ";
        out += labels.Qualified(b.oids[i]);
    }
    return Str(std::move(out));
}

// The same relations by oid: the identity itself, what a reader groups and
// joins by - a name moves with a rename, and a relation gone has none.
parser::AstValue BindingOids(const stats::StatementBinding& b) {
    if (b.n == 0) return Null();
    std::string out;
    for (std::size_t i = 0; i < b.n; ++i) {
        if (i != 0) out += ", ";
        out += std::to_string(b.oids[i]);
    }
    return Str(std::move(out));
}

// A percentage of `of`, NULL where nothing was counted: a rate over no
// lookups is unknown, not 0.
parser::AstValue PercentOf(std::uint64_t part, std::uint64_t of) {
    return of == 0 ? Null() : Int(part * 100 / of);
}

// A slot's payload in hex: any byte value, ASCII out.
std::string HexEncode(std::span<const std::byte> bytes) {
    static constexpr char kHexDigits[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (std::byte b : bytes) {
        const auto v = static_cast<unsigned char>(b);
        out.push_back(kHexDigits[v >> 4]);
        out.push_back(kHexDigits[v & 0x0F]);
    }
    return out;
}

void Define(exec::CatalogView& view,
            std::initializer_list<std::pair<const char*, std::uint32_t>> columns) {
    for (const auto& [name, type] : columns) {
        view.column_names.emplace_back(name);
        view.column_types.push_back(type);
    }
}

// How the relation is stored: `HEAP` for data pages addressed by rowid
// (DN), `BTREE` for a clustered tree, `CHAIN` for a system relation's
// catalog chain, which has no access entry to ask.
std::string StorageName(const catalog::TableAccess* access) {
    if (access == nullptr) return "CHAIN";
    return access->heap() ? "HEAP" : "BTREE";
}

// A column's name, or its position when the schema cannot say - a dropped
// column's included, whose name left the SQL surface (BW-R6) while a
// `sys.access_stats` mask or a Cabin controller entry may still carry it,
// and a heap's hidden tuple key, which never had one there (BZ-R3).
std::string ColumnLabel(const StatusOr<const catalog::TableAccess*>& access, std::size_t col) {
    if (access.ok() && col < access.value()->schema.columns.size() &&
        access.value()->schema.columns[col].visible()) {
        return std::string(catalog::NameView(access.value()->schema.columns[col].name));
    }
    return std::to_string(col);
}

}  // namespace

const SysViewSpec* FindSysView(std::string_view name) noexcept {
    for (const SysViewSpec& spec : kViews) {
        if (IEquals(name, spec.name)) return &spec;
    }
    return nullptr;
}

std::vector<std::string> SysViewNames() {
    std::vector<std::string> out;
    for (const SysViewSpec& spec : kViews) out.emplace_back(spec.name);
    return out;
}

StatusOr<exec::CatalogView> CommandDispatcher::ReadSysView(const SysViewSpec& spec,
                                                           Session& session,
                                                           const parser::AstValue* key,
                                                           std::uint32_t byte) {
    // Engine state first: these read no session view, so none is taken -
    // `ViewFor` ends a statement boundary under an open DDL, a side effect
    // the old `SHOW` handlers never had.
    const std::string_view n = spec.name;
    if (n == "types") return TypesView();
    if (n == "patterns") return PatternsView();
    if (n == "access_stats") return AccessStatsView();
    if (n == "relation_stats") return RelationStatsView();
    if (n == "cabins") return CabinsView();
    if (n == "assertions") return AssertionsView();
    if (n == "transitions") return TransitionsView();
    if (n == "plans") return PlansView();
    if (n == "extensions") return ExtensionsView();
    if (n == "templates") return TemplatesView();
    if (n == "functions") return FunctionsView();
    if (n == "plan_advice") return PlanAdviceView();
    if (n == "lever_log") return LeverLogView();
    if (n == "statistics") return StatisticsView();
    if (n == "statistics_history") return StatisticsHistoryView();
    if (n == "column_statistics") return ColumnStatisticsView();
    if (n == "statistics_gathers") return StatisticsGathersView();
    if (n == "cabin_optimizer") return CabinOptimizerView(byte);
    if (n == "lock_waits") return LockWaitsView();
    if (n == "advisory_locks") return AdvisoryLocksView();
    if (n == "statement_stats") return StatementStatsView();
    if (n == "statement_histogram") return StatementHistogramView();
    if (n == "refusal_stats") return RefusalStatsView();
    if (n == "checkpoints") return CheckpointsView();
    if (n == "volume_census") return VolumeCensusView();
    if (n == "wait_event_names") return WaitEventNamesView();
    if (n == "wait_stats") return WaitStatsView();
    if (n == "wait_histogram") return WaitHistogramView();
    if (n == "commit_wait_spans") return CommitWaitSpansView();
    if (n == "commit_wait_span_histogram") return CommitWaitSpanHistogramView();
    if (n == "run_queue_waits") return RunQueueWaitsView();
    if (n == "run_queue_histogram") return RunQueueHistogramView();
    if (n == "txn_histogram") return TxnHistogramView();
    if (n == "session_waits") return SessionWaitsView();
    if (n == "session_state") return SessionStateView();
    if (n == "ash") return AshView();
    if (n == "page_slots") return PageSlotsView(*key);
    if (n == "meta") return MetaView();

    // **BO-Q2**: a schema-object view reads under the session's view, as
    // `SHOW TABLES` always did.
    return ResolveNames(
        session, [&](const txn::ReadView* view) -> StatusOr<exec::CatalogView> {
            if (n == "tables") return TablesView(view);
            if (n == "views") return ViewsView(view);
            if (n == "columns") return ColumnsView(view, key, session);
            if (n == "objects") return ObjectsView(view);
            if (n == "namespaces") return NamespacesView(view);
            if (n == "indexes") return IndexesView(view);
            if (n == "fkeys") return FkeysView(view);
            return Status::NotFound("no catalog view named 'sys." + std::string(n) + "'");
        });
}

// ---- The catalog's own relations ------------------------------------------


StatusOr<exec::CatalogView> CommandDispatcher::TablesView(const txn::ReadView* view_of) {
    exec::CatalogView view;
    Define(view, {{"oid", kInt},
                  {"namespace_oid", kInt},
                  {"namespace", kStr},
                  {"name", kStr},
                  {"desc_page_id", kInt},
                  {"root_page_id", kInt},
                  {"clustered_type", kStr},
                  {"next_id", kInt},
                  {"spare_slots", kInt},
                  {"spare_free", kInt}});

    auto objects = catalog_.ListTables(view_of);
    if (!objects.ok()) return objects.status();
    auto labels = RelationLabels::Read(catalog_, view_of);
    if (!labels.ok()) return labels.status();
    for (const catalog::SysObjectRow& object : objects.value()) {
        auto row = catalog_.GetSysTableRow(object.oid);
        // A sys.objects entry with no sys.tables row is a catalog the engine
        // cannot explain: refused, never skipped, since an omission is
        // invisible in the result.
        if (!row.ok()) return row.status();
        auto root = CurrentRootOf(row.value());
        if (!root.ok()) return root.status();
        const catalog::TableAccess* access = nullptr;
        if (row.value().clustered_type == catalog::ClusteredType::kBtree ||
            row.value().clustered_type == catalog::ClusteredType::kHeap) {
            auto opened = catalog_.InitTableAccess(object.oid);
            if (!opened.ok()) return opened.status();
            access = opened.value();
        }
        // A slot is free until a column takes it; a dropped column keeps its
        // slot (BW-R6, BW-R12) until `PURGE DROPPED COLUMNS` flags it clean,
        // after which an `ADD` takes it (CD-S4).
        std::uint32_t free_slots = 0;
        if (access != nullptr) {
            free_slots = access->layout.vacant_slot_bit_end - access->layout.vacant_slot_bit_begin;
            for (const catalog::SysColumnRow& column : access->schema.columns) {
                if (column.in_slot() && column.slot_clean()) ++free_slots;
            }
        }
        view.rows.push_back({Int(row.value().oid), Int(row.value().namespace_oid),
                             labels.value().Spelling(row.value().namespace_oid),
                             Str(catalog::NameView(object.name)),
                             Int(row.value().desc_page_id), Int(root.value()),
                             Str(StorageName(access)),
                             Int(row.value().next_id), Int(row.value().spare_slots),
                             Int(free_slots)});
    }
    return view;
}

// One row a view (DP-Q3): its name, whether a reader absorbs its body
// (DP-Q2 says so here), its columns, what it reads, and its text verbatim.
StatusOr<exec::CatalogView> CommandDispatcher::ViewsView(const txn::ReadView* view_of) {
    exec::CatalogView view;
    Define(view, {{"oid", kInt},
                  {"namespace_oid", kInt},
                  {"namespace", kStr},
                  {"name", kStr},
                  {"absorbable", kInt},
                  {"columns", kStr},
                  {"reads", kStr},
                  {"source_text", kStr}});
    auto views = catalog_.ListViews(view_of);
    if (!views.ok()) return views.status();
    auto labels = RelationLabels::Read(catalog_, view_of);
    if (!labels.ok()) return labels.status();
    for (const catalog::ViewDef& def : views.value()) {
        std::string columns;
        for (const std::string& c : def.columns) columns += (columns.empty() ? "" : ", ") + c;
        // The relations and views read, by oid, once each.
        std::string reads;
        std::vector<catalog::Oid> seen;
        for (const catalog::ViewDef::Dependency& d : def.dependencies) {
            if (std::find(seen.begin(), seen.end(), d.oid) != seen.end()) continue;
            seen.push_back(d.oid);
            reads += (reads.empty() ? "" : ", ") + std::to_string(d.oid);
        }
        view.rows.push_back({Int(def.oid), Int(def.namespace_oid),
                             labels.value().Spelling(def.namespace_oid), Str(def.name),
                             Bool(def.absorbable), Str(columns), Str(reads), Str(def.text)});
    }
    return view;
}

StatusOr<PageId> CommandDispatcher::CurrentRootOf(const catalog::SysTableRow& row) {
    // The clustered root the anchor names, where the relation has one; a
    // relation that predates its anchor is rooted at its descriptor page.
    if (row.anchor_page_id == kInvalidPageId) return row.desc_page_id;
    auto anchor = page_store_.GetForRead(row.anchor_page_id);
    // An anchor not read names no root: the descriptor page would be a guess.
    if (!anchor.ok()) return anchor.status();
    if (storage::ValidatePageHeader(anchor.value().bytes(), PageType::kAnchor).ok()) {
        return storage::AnchorClusteredRoot(anchor.value().bytes());
    }
    return row.desc_page_id;
}

StatusOr<exec::CatalogView> CommandDispatcher::ObjectsView(const txn::ReadView* view_of) {
    exec::CatalogView view;
    Define(view, {{"oid", kInt},
                  {"namespace_oid", kInt},
                  {"namespace", kStr},
                  {"type_oid", kInt},
                  {"rel_id", kInt},
                  {"name", kStr}});
    // `ListTables` is the only enumerator, and it lists table objects; the
    // view shows those and says so. `rel_id` is `pending_roots` in code
    // (BF-R2), 0 on every live table.
    auto objects = catalog_.ListTables(view_of);
    if (!objects.ok()) return objects.status();
    auto labels = RelationLabels::Read(catalog_, view_of);
    if (!labels.ok()) return labels.status();
    for (const catalog::SysObjectRow& object : objects.value()) {
        view.rows.push_back({Int(object.oid), Int(object.namespace_oid),
                             labels.value().Spelling(object.namespace_oid),
                             Int(object.type_oid), Int(object.pending_roots),
                             Str(catalog::NameView(object.name))});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::ColumnsView(const txn::ReadView* view_of,
                                                           const parser::AstValue* rel_name,
                                                           Session& session) {
    const catalog::Oid default_namespace = session.default_namespace();
    exec::CatalogView view;
    Define(view, {{"rel_id", kInt},
                  {"namespace", kStr},
                  {"rel_name", kStr},
                  {"pos", kInt},
                  {"name", kStr},
                  {"type_val", kInt},
                  {"type", kStr},
                  {"notnull", kInt},
                  {"tuple_key", kInt},
                  {"cabin", kStr},
                  {"references_namespace", kStr},
                  {"references", kStr},
                  // The column's place in the relation's primary key, from
                  // 1, or 0 (DR-Q24; `TableAccess::PrimaryKeyColumns`).
                  // Last, so a reader of the columns before it reads what
                  // it read.
                  {"primary_key", kInt},
                  // The bits the column takes in a primary key that is the
                  // row's id (`catalog::EmbeddedKeyColumnBits`): its `BITS`,
                  // or its type's width, which no `BITS` equals. NULL for
                  // every other column (KEY-AB-001-S2).
                  {"key_bits", kInt}});

    std::vector<catalog::SysObjectRow> relations;
    if (rel_name != nullptr) {
        // `DESCRIBE <t>`'s refusal, kept (BO-Q11): a name that resolves to
        // nothing is refused, under the session's view and in its namespace
        // (NS5), never answered with no rows.
        const auto [qualifier, bare] = SplitQualifiedArg(rel_name->str_val);
        // **A view's columns** (DP-S1): named as the view names them, typed
        // as its body returns them, `pos` their place in the view.
        auto as_view = catalog_.ResolveView(qualifier, bare, default_namespace, view_of);
        if (!as_view.ok()) return as_view.status();
        if (as_view.value().has_value()) {
            auto def = catalog_.GetView(*as_view.value(), view_of);
            if (!def.ok()) return def.status();
            auto columns = DescribeView(def.value(), session);
            if (!columns.ok()) return columns.status();
            auto labels = RelationLabels::Read(catalog_, view_of);
            if (!labels.ok()) return labels.status();
            for (std::size_t i = 0; i < columns.value().size(); ++i) {
                const exec::LayerColumn& c = columns.value()[i];
                auto type_row = catalog_.ResolveTypeByVal(c.type.type_val);
                const std::string type =
                    type_row.ok() ? std::string(catalog::NameView(type_row.value().name))
                                  : "?type_val=" + std::to_string(c.type.type_val);
                view.rows.push_back({Int(def.value().oid),
                                     labels.value().Spelling(def.value().namespace_oid),
                                     Str(def.value().name), Int(i), Str(c.name),
                                     Int(c.type.type_val), Str(type), Bool(false),
                                     Bool(false), Null(), Null(), Null(), Int(0), Null()});
            }
            return view;
        }
        auto oid = catalog_.ResolveRelation(qualifier, bare, default_namespace,
                                            rel_name->byte_offset, view_of);
        if (!oid.ok()) return oid.status();
        auto all = catalog_.ListTables(view_of);
        if (!all.ok()) return all.status();
        for (const catalog::SysObjectRow& object : all.value()) {
            if (object.oid == oid.value()) relations.push_back(object);
        }
    } else {
        auto all = catalog_.ListTables(view_of);
        if (!all.ok()) return all.status();
        relations = std::move(all.value());
    }

    auto labels = RelationLabels::Read(catalog_, view_of);
    if (!labels.ok()) return labels.status();
    for (const catalog::SysObjectRow& object : relations) {
        // The catalog's own tables have no column rows - their layout is
        // compiled in (catalog/rows.hpp) - so they have no columns to list.
        auto schema = catalog_.BuildSchemaFromColumns(object.oid);
        if (!schema.ok()) {
            if (schema.status().code() == StatusCode::kNotFound) continue;
            return schema.status();
        }
        auto access = catalog_.InitTableAccess(object.oid);
        const std::vector<std::uint16_t> key =
            access.ok() ? access.value()->PrimaryKeyColumns() : std::vector<std::uint16_t>{};
        const std::string rel(catalog::NameView(object.name));
        const parser::AstValue ns = labels.value().Spelling(object.namespace_oid);
        for (std::size_t i = 0; i < schema.value().columns.size(); ++i) {
            const catalog::SysColumnRow& column = schema.value().columns[i];
            // `sys.columns` and `DESCRIBE` list live columns (BW-R6, BW-R12),
            // and no heap's hidden tuple key (BZ-R3).
            if (!column.visible()) continue;
            // The declared type, not `len`, which for a decimal is the packed
            // (precision, scale); `ColumnTypeText` is its one reader.
            auto type_row = catalog_.ResolveTypeByVal(column.type_val);
            const std::string base =
                type_row.ok() ? std::string(catalog::NameView(type_row.value().name))
                              : "?type_val=" + std::to_string(column.type_val);
            const bool tuple_key = i == 0;
            parser::AstValue cabin = Null();
            parser::AstValue references_namespace = Null();
            parser::AstValue references = Null();
            if (!tuple_key) {
                const std::uint8_t policy = catalog::EffectiveCabinPolicy(column.cabin_policy);
                cabin = Str(policy == catalog::kCabinPolicyDisabled  ? "no"
                            : policy == catalog::kCabinPolicyEnabled ? "yes"
                                                                     : "auto");
                if (access.ok()) {
                    if (const catalog::ForeignKeyRef* fk =
                            access.value()->ForeignKeyOn(static_cast<std::uint16_t>(i));
                        fk != nullptr) {
                        references_namespace = labels.value().Namespace(fk->rel_oid);
                        references = labels.value().Name(fk->rel_oid);
                    }
                }
            }
            const auto in_key = std::find(key.begin(), key.end(), static_cast<std::uint16_t>(i));
            const std::int64_t key_place = in_key == key.end() ? 0 : 1 + (in_key - key.begin());
            parser::AstValue key_bits = Null();
            if (schema.value().embedded_key.contains(static_cast<std::uint16_t>(i))) {
                key_bits = Int(*catalog::EmbeddedKeyColumnBits(column));
            }
            view.rows.push_back({Int(column.rel_id), ns, Str(rel), Int(column.pos),
                                 Str(catalog::NameView(column.name)), Int(column.type_val),
                                 Str(catalog::ColumnTypeText(column, base)),
                                 Bool(column.notnull), Bool(tuple_key), std::move(cabin),
                                 std::move(references_namespace), std::move(references),
                                 Int(key_place), std::move(key_bits)});
        }
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::TypesView() {
    exec::CatalogView view;
    Define(view, {{"oid", kInt}, {"name", kStr}, {"type_val", kInt}, {"len", kInt}});
    auto types = catalog_.ListTypes();
    if (!types.ok()) return types.status();
    for (const catalog::SysTypeRow& type : *types.value()) {
        view.rows.push_back({Int(type.oid), Str(catalog::NameView(type.name)),
                             Int(type.type_val), Int(type.len)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::PatternsView() {
    exec::CatalogView view;
    // `fetch_id`, not `pattern_id`, since AP-S2; a row of another
    // `fingerprint_version` holds what that version keyed by, and the
    // version column is how a reader tells. `use_count` and `last_seen` are
    // frozen at 0 since BL-S4 deleted `TouchPattern`. A pattern with no
    // directory has a NULL root and depth, never the invalid page id read
    // as a page.
    //
    // `waystone` is the opt-in (CF-S1b), and true only for a current-version
    // row carrying it: a row of another version lapsed at the fingerprint
    // bump and records nothing, so it reads false and its
    // `fingerprint_version` says why. It replaced `origin` and `pinned`,
    // whose stored fields are reserved and `kPatternWaystone` respectively.
    //
    // **A row is a shape under what its `WAYSTONE ON` bound** (DI-S3):
    // `namespace`, `relations` and `relation_oids` are that binding, as
    // `sys.statement_stats` prints a row's - last, as values that can hold
    // commas.
    Define(view, {{"oid", kInt},
                  {"fetch_id", kInt},
                  {"fingerprint_version", kInt},
                  {"stmt_class", kInt},
                  {"waystone", kInt},
                  {"use_count", kInt},
                  {"last_seen", kInt},
                  {"waystone_root", kInt},
                  {"dir_depth", kInt},
                  {"namespace", kStr},
                  {"relation_oids", kStr},
                  {"relations", kStr}});
    auto patterns = catalog_.ListPatterns();
    if (!patterns.ok()) return patterns.status();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const catalog::SysPatternRow& p : patterns.value()) {
        const stats::StatementBinding binding = catalog::BindingOf(p);
        // `dir_depth` is the one authority on a directory (rows.hpp): a
        // zeroed row's root reads as page 0, not as the invalid id.
        const bool directory = catalog::HasWaystoneDirectory(p);
        const bool opted = catalog::IsCurrentOptIn(p);
        view.rows.push_back({Int(p.oid), Int(p.fetch_id), Int(p.fingerprint_version),
                             Int(p.stmt_class), Bool(opted), Int(p.use_count),
                             Int(p.last_seen), directory ? Int(p.waystone_root) : Null(),
                             directory ? Int(p.dir_depth) : Null(),
                             BindingNamespace(binding, labels.value()), BindingOids(binding),
                             BindingRelations(binding, labels.value())});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::NamespacesView(const txn::ReadView* view_of) {
    exec::CatalogView view;
    Define(view, {{"oid", kInt}, {"name", kStr}});
    // The two built-in namespaces have no row; they are listed first, as
    // `SHOW NAMESPACES` always listed them.
    view.rows.push_back({Int(catalog::kNamespaceSys), Str(catalog::kNamespaceSysName)});
    view.rows.push_back({Int(catalog::kNamespacePublic), Str(catalog::kNamespacePublicName)});
    auto live = catalog_.ListNamespaces(view_of);
    if (!live.ok()) return live.status();
    for (const catalog::SysObjectRow& row : live.value()) {
        view.rows.push_back({Int(row.oid), Str(catalog::NameView(row.name))});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::IndexesView(const txn::ReadView* view_of) {
    exec::CatalogView view;
    Define(view, {{"index_oid", kInt},
                  {"name", kStr},
                  {"rel_oid", kInt},
                  {"namespace", kStr},
                  {"rel_name", kStr},
                  {"keys", kStr},
                  {"covering", kStr},
                  {"root_page", kInt},
                  {"key_width", kInt},
                  {"entry_width", kInt},
                  {"height", kInt},
                  {"entries", kInt},
                  {"unique", kInt},
                  {"probes", kInt},
                  {"ranges", kInt},
                  {"entries_scanned", kInt},
                  {"rows_resolved", kInt},
                  {"last_used", kTimestamp},
                  {"leaf_divisions", kInt}});
    // How often each index served a read since the instance started
    // (DF-S3, `stats/index_stats.hpp` says what counts): every core's part
    // summed, 0 for an index no read has used, `last_used` NULL then.
    const std::unordered_map<catalog::Oid, stats::IndexUse> uses = index_stats_->Snapshot();
    // `last_used` is kept as the statement head's monotonic instant, so the
    // fold reads no clock; it is shown as the wall instant that long ago.
    const std::int64_t wall_us = exec::StatementContextNow().now_us;
    const std::uint64_t mono_ns = NowNs();
    const auto last_used = [&](std::uint64_t used_ns) {
        if (used_ns == 0 || clock_ == nullptr) return Null();
        const std::uint64_t ago_ns = mono_ns > used_ns ? mono_ns - used_ns : 0;
        return Timestamp(wall_us - static_cast<std::int64_t>(ago_ns / 1000));
    };
    // The leaf splits of each index's tree since the process started
    // (DF-S4, `stats/leaf_stats.hpp`).
    const std::unordered_map<catalog::Oid, stats::LeafActivity> leaf_acts =
        stats::LeafStats::Snapshot();
    auto rows = catalog_.ListIndexes(view_of);
    if (!rows.ok()) return rows.status();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const catalog::SysIndexRow& row : rows.value()) {
        auto access = catalog_.InitTableAccess(row.table_oid);
        const auto columns = [&](const std::uint16_t* cols, std::size_t n) {
            std::string out;
            for (std::size_t i = 0; i < n; ++i) {
                if (i > 0) out += ',';
                out += ColumnLabel(access, cols[i]);
            }
            return out;
        };
        // The root the relation's access names, which a split may have
        // moved past the row's.
        PageId root = row.root_page_id;
        if (access.ok()) {
            for (const auto& ref : access.value()->indexes) {
                if (ref.index_oid == row.index_oid) {
                    root = ref.root_page_id;
                    break;
                }
            }
        }
        const index::IndexLayout layout{
            row.key_width,
            static_cast<std::uint16_t>(row.entry_width - row.key_width - index::kIndexTupleKeyWidth)};
        auto height = index::IndexHeight(page_store_, root, layout);
        auto entries = index::IndexEntryCount(page_store_, root, layout);
        const auto used = uses.find(row.index_oid);
        const stats::IndexUse use = used == uses.end() ? stats::IndexUse{} : used->second;
        const auto divided = leaf_acts.find(row.index_oid);
        view.rows.push_back(
            {Int(row.index_oid), Str(catalog::NameView(row.name)), Int(row.table_oid),
             labels.value().Namespace(row.table_oid), labels.value().Name(row.table_oid), Str(columns(row.key_cols.data(), row.nkeys)),
             row.ncovered == 0 ? Null() : Str(columns(row.covered_cols.data(), row.ncovered)),
             Int(root), Int(row.key_width),
             Int(row.entry_width), height.ok() ? Int(height.value()) : Null(),
             entries.ok() ? Int(entries.value()) : Null(),
             Int((row.flags & catalog::kIndexFlagUnique) != 0 ? 1 : 0), Int(use.probes.get()),
             Int(use.ranges.get()), Int(use.entries_scanned.get()),
             Int(use.rows_resolved.get()), last_used(use.last_used_ns.get()),
             Int(divided == leaf_acts.end() ? 0 : divided->second.divisions.get())});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::FkeysView(const txn::ReadView* view_of) {
    exec::CatalogView view;
    Define(view, {{"fk_id", kInt},
                  {"child_namespace", kStr},
                  {"child", kStr},
                  {"column", kStr},
                  {"parent_namespace", kStr},
                  {"parent", kStr},
                  {"action", kStr},
                  {"nullable", kInt}});
    auto rows = catalog_.ListForeignKeys();
    if (!rows.ok()) return rows.status();
    // **A foreign key is a schema object** (BO-Q2): listed only where its
    // child relation, which declared it, is visible to the session.
    auto visible = catalog_.ListTables(view_of);
    if (!visible.ok()) return visible.status();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const catalog::SysFkeyRow& row : rows.value()) {
        const bool seen = std::any_of(
            visible.value().begin(), visible.value().end(),
            [&](const catalog::SysObjectRow& obj) { return obj.oid == row.child_rel_oid; });
        if (!seen) continue;
        auto child = catalog_.InitTableAccess(row.child_rel_oid);
        view.rows.push_back({Int(row.fk_id), labels.value().Namespace(row.child_rel_oid), labels.value().Name(row.child_rel_oid),
                             Str(ColumnLabel(child, row.child_column_no)),
                             labels.value().Namespace(row.parent_rel_oid), labels.value().Name(row.parent_rel_oid), Str("RESTRICT"),
                             Bool((row.flags & catalog::kFkNullable) != 0)});
    }
    return view;
}

// ---- Engine state ----------------------------------------------------------

StatusOr<exec::CatalogView> CommandDispatcher::AccessStatsView() {
    exec::CatalogView view;
    Define(view, {{"rel_oid", kInt},
                  {"namespace", kStr},
                  {"rel_name", kStr},
                  {"kind", kStr},
                  {"columns", kStr},
                  {"column_mask", kInt},
                  {"uses", kInt},
                  {"last_seen", kInt},
                  {"rows_examined", kInt},
                  {"rows_matched", kInt}});
    // The instance's store, every core's part merged, in key order (DA-Q2 (a)).
    const std::vector<stats::AccessShape> shapes = access_stats_->Snapshot();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const stats::AccessShape& row : shapes) {
        auto access = catalog_.InitTableAccess(row.rel_id);
        std::string columns;
        for (std::uint16_t col = 0; col < 64; ++col) {
            if ((row.column_mask & catalog::ColumnBit(col)) == 0) continue;
            if (!columns.empty()) columns += ',';
            columns += ColumnLabel(access, col);
        }
        view.rows.push_back({Int(row.rel_id), labels.value().Namespace(row.rel_id), labels.value().Name(row.rel_id),
                             Str(exec::AccessKindName(row.kind)), Str(std::move(columns)),
                             Int(row.column_mask), Int(row.uses), Int(row.last_seen),
                             Int(row.rows_examined), Int(row.rows_matched)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::RelationStatsView() {
    exec::CatalogView view;
    // The budget columns are exact, derived at read through `BudgetOf`; the
    // shape columns walk the clustered tree, as `DESCRIBE` did. The activity
    // columns (BO-S6) are the rows the relation's write statements reported
    // since the instance started, every core's summed
    // (`stats/relation_stats.hpp` says what counts).
    Define(view, {{"oid", kInt},
                  {"namespace", kStr},
                  {"name", kStr},
                  {"next_id", kInt},
                  {"ids_issued", kInt},
                  {"ids_remaining", kInt},
                  {"budget_used_ppm", kInt},
                  {"budget_warning", kInt},
                  {"budget_exhausted", kInt},
                  {"height", kInt},
                  {"leaves", kInt},
                  {"est_rows", kInt},
                  {"generation", kInt},
                  {"inserts", kInt},
                  {"updates", kInt},
                  {"deletes", kInt},
                  {"purged", kInt},
                  {"lock_waits", kInt},
                  {"lock_wait_us", kInt},
                  {"lock_deadlocks", kInt},
                  {"lock_fault_nets", kInt},
                  {"est_delete_marked", kInt},
                  {"leaf_divisions", kInt},
                  {"leaf_compactions", kInt},
                  {"key_rebinds", kInt},
                  {"rebind_spills", kInt}});
    // The join planner's published prior and the snapshot it is from
    // (plan-stats.md §6): NULL where none is published. Read here for the
    // operator; the planner never reads this view.
    const std::shared_ptr<const stats::PlanStatsSnapshot> plan_snapshot = plan_source_.Pin();
    const auto est_rows = [&plan_snapshot](catalog::Oid oid) {
        if (plan_snapshot == nullptr) return Null();
        const std::optional<double> rows = plan_snapshot->RelationRows(oid);
        return rows.has_value() ? Int(static_cast<std::int64_t>(std::llround(*rows))) : Null();
    };
    const std::unordered_map<catalog::Oid, stats::RelationActivity> activity =
        stats::RelationStats::Snapshot();
    // Space (DF-S4): the steward's sampled delete-marked rows - NULL where
    // no seed has sampled a leaf of the relation, and never a planner fact
    // (DF-R8) - and the clustered tree's leaf divisions and in-place
    // compactions since the process started.
    const auto est_delete_marked = [this](catalog::Oid oid) {
        if (plan_stats_ == nullptr) return Null();
        const std::optional<std::uint64_t> marked = plan_stats_->EstDeleteMarked(oid);
        return marked.has_value() ? Int(*marked) : Null();
    };
    const std::unordered_map<catalog::Oid, stats::LeafActivity> leaf_acts =
        stats::LeafStats::Snapshot();
    auto tables = catalog_.ListTables();
    if (!tables.ok()) return tables.status();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const catalog::SysObjectRow& obj : tables.value()) {
        auto row = catalog_.GetSysTableRow(obj.oid);
        if (!row.ok()) return row.status();
        const catalog::KeystoneBudget budget = catalog::BudgetOf(row.value().next_id);
        parser::AstValue height = Null();
        parser::AstValue leaves = Null();
        // A heap (DN) is one level of data pages with no node over them, so
        // its `leaves` is NULL: a count would read the relation whole, on
        // this core and in one piece. `GATHER STATISTICS ... PENDING`
        // counts them, in slices.
        if (row.value().clustered_type == catalog::ClusteredType::kBtree ||
            row.value().clustered_type == catalog::ClusteredType::kHeap) {
            auto root = CurrentRootOf(row.value());
            if (!root.ok()) return root.status();
            if (auto h = btree::BtreeHeight(page_store_, root.value()); h.ok()) {
                height = Int(h.value());
            }
            if (row.value().clustered_type == catalog::ClusteredType::kBtree) {
                if (auto l = btree::BtreeLeafCount(page_store_, root.value()); l.ok()) {
                    leaves = Int(l.value());
                }
            }
        }
        // Parts per million of the capacity, floored, in integers: the
        // double's product can land a unit either side of the floor.
        const auto used_ppm = static_cast<std::uint64_t>(
            static_cast<unsigned __int128>(budget.issued) * 1'000'000 / budget.capacity);
        const auto counted = activity.find(obj.oid);
        const stats::RelationActivity a =
            counted == activity.end() ? stats::RelationActivity{} : counted->second;
        const auto shaped = leaf_acts.find(obj.oid);
        const stats::LeafActivity leaf_act =
            shaped == leaf_acts.end() ? stats::LeafActivity{} : shaped->second;
        view.rows.push_back({Int(obj.oid), labels.value().Spelling(obj.namespace_oid),
                             Str(catalog::NameView(obj.name)),
                             Int(row.value().next_id), Int(budget.issued), Int(budget.remaining),
                             Int(used_ppm), Bool(budget.warn), Bool(budget.exhausted),
                             std::move(height), std::move(leaves), est_rows(obj.oid),
                             plan_snapshot != nullptr ? Int(plan_snapshot->generation())
                                                      : Null(),
                             Int(a.inserts), Int(a.updates), Int(a.deletes), Int(a.purged),
                             Int(a.lock_waits), Int(a.lock_wait_us), Int(a.lock_deadlocks),
                             Int(a.lock_fault_nets), est_delete_marked(obj.oid),
                             Int(leaf_act.divisions), Int(leaf_act.compactions),
                             Int(a.rebinds), Int(a.rebind_spills)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::CabinsView() {
    exec::CatalogView view;
    // The store's counters are NULL where the instance runs no store
    // (`cabins = off`): unknown, not zero.
    Define(view, {{"cabin_id", kInt},
                  {"rel_oid", kInt},
                  {"namespace", kStr},
                  {"rel_name", kStr},
                  {"column", kStr},
                  {"origin", kStr},
                  {"status", kStr},
                  {"observed", kInt},
                  {"entries", kInt},
                  {"hits", kInt},
                  {"misses", kInt},
                  {"shape", kStr},
                  {"key", kStr},
                  {"key_origin", kStr},
                  {"supplier", kStr}});
    auto rows = catalog_.ListCabins();
    if (!rows.ok()) return rows.status();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const catalog::SysCabinRow& row : rows.value()) {
        auto access = catalog_.InitTableAccess(row.rel_oid);
        const bool column = row.shape == catalog::kCabinShapeColumn;
        // An expression or predicate Cabin's key, spelled from its compiled
        // `F` with the columns' current names (AQ-S1); NULL where its
        // relation's entry has none to read.
        const parser::AstValue column_label =
            column ? Str(ColumnLabel(access, row.column_no)) : Null();
        parser::AstValue key = column_label;
        // FP-S4: a key naming an extension function says so, and whose it is -
        // read from the compiled key and the registry, or, where the instance
        // cannot resolve it, from the extension the entry is blocked by.
        // Derived here, never stored (no format change).
        std::string key_extension;
        if (!column && access.ok()) {
            for (const catalog::TableAccess::ExprCabinRef& ref : access.value()->expr_cabins) {
                if (ref.id != row.cabin_id) continue;
                key_extension = ref.blocked_by;
                if (ref.f == nullptr) continue;
                key = Str(exec::RenderCabinExpr(*ref.f, access.value()->schema));
                const auto named = [&](const exec::CabinTerm& term) {
                    std::string_view ext_name;
                    std::string_view fn_name;
                    if (term.fn != nullptr && key_extension.empty() &&
                        ext::SplitQualified(term.fn->name, ext_name, fn_name)) {
                        key_extension = std::string(ext_name);
                    }
                };
                named(ref.f->expr);
                for (const exec::CabinConjunct& c : ref.f->conjuncts) named(c.term);
            }
        }
        parser::AstValue supplier = Null();
        if (!key_extension.empty()) {
            if (const ext::LinkedExtension* module = ext::FindLinkedExtension(key_extension)) {
                supplier = Str(module->supplier);
            } else if (auto recorded = exec::FindExtensionRow(catalog_, page_store_, key_extension);
                       recorded.ok() && recorded.value().has_value()) {
                supplier = Str(recorded.value()->supplier);
            }
        }
        std::vector<parser::AstValue> out{
            Int(row.cabin_id),
            Int(row.rel_oid),
            labels.value().Namespace(row.rel_oid), labels.value().Name(row.rel_oid),
            column_label,
            Str(row.origin == catalog::kCabinOriginUser ? "user" : "auto"),
            Str(row.status == catalog::kCabinStatusActive ? "active" : "unset")};
        if (cabins_ != nullptr) {
            const stats::CabinStore::CabinInfo info = cabins_->InfoFor(row.cabin_id);
            out.push_back(Int(info.values));
            out.push_back(Int(info.entries));
            out.push_back(Int(info.hits));
            out.push_back(Int(info.misses));
        } else {
            out.insert(out.end(), 4, Null());
        }
        out.push_back(Str(row.shape == catalog::kCabinShapeExpression  ? "expression"
                          : row.shape == catalog::kCabinShapePredicate ? "predicate"
                                                                       : "column"));
        out.push_back(std::move(key));
        out.push_back(Str(key_extension.empty() ? "engine" : "extension"));
        out.push_back(std::move(supplier));
        view.rows.push_back(std::move(out));
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::AssertionsView() {
    exec::CatalogView view;
    Define(view, {{"assertion_id", kInt},
                  {"name", kStr},
                  {"rel_oid", kInt},
                  {"namespace", kStr},
                  {"rel_name", kStr},
                  {"enforcing", kInt},
                  {"checks", kInt},
                  {"violations", kInt},
                  {"reserved", kInt},
                  {"aborted", kInt},
                  {"def", kStr}});
    auto rows = exec::ListAssertions(catalog_, page_store_);
    if (!rows.ok()) return rows.status();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const exec::AssertionDef& def : rows.value()) {
        std::vector<parser::AstValue> out{
            Int(def.id), Str(def.name), Int(def.target_oid), labels.value().Namespace(def.target_oid), labels.value().Name(def.target_oid),
            // Enforced when it has a directory and the registry holds it
            // (`assertion.md` §6.1, §8.1).
            Bool(def.cabin_root != kInvalidPageId && enforcer_->Holds(def.id))};
        if (const auto counters = enforcer_->CountersOf(def.id); counters.has_value()) {
            out.push_back(Int(counters->checks));
            out.push_back(Int(counters->violations));
            out.push_back(Int(counters->reserved));
            out.push_back(Int(counters->aborted));
        } else {
            out.insert(out.end(), 4, Null());
        }
        out.push_back(Str(def.source_text));
        view.rows.push_back(std::move(out));
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::PlansView() {
    exec::CatalogView view;
    // Every row of `sys.plans` (CX-S1a, `exec/plan_catalog.hpp`) - an
    // engine-state view as `sys.assertions` is: the rows, not the instance's
    // table, so a capture the persisting task has not written yet is not
    // here (`sys.meta`'s `captured_pending` counts those). `relations` is
    // the shape's relations in written order and `join_order` the same
    // relations in the order the plan runs them, each resolved at read: one
    // that is gone reads its oid. A row this build cannot read shows
    // `unreadable` and its text as stored. `statement` is last, as a value
    // that can hold commas.
    //
    // An administrator's plan (CX-S1b) reads `enabled`, `disabled`, or
    // `invalid` where it can serve no statement - a relation it names is
    // gone, or its fetch id is another fingerprint version's. Either origin
    // reads `invalid` where a rename has put its key out of every
    // statement's reach (`exec::PlanRowCanMatch`, DI-S4). Its
    // `join_order` is its `ELSE` variant's, and `variants` is every variant
    // in rule order, `<name> WHEN <rule> ORDER (<relation>, ...)` by the
    // statement's bindings, with ` ACCESS <binding> <pin>, ...` where the
    // variant pins an arm (CX-S3a); NULL for a captured plan, which has one
    // order.
    Define(view, {{"plan_id", kInt},
                  {"name", kStr},
                  {"origin", kStr},
                  {"state", kStr},
                  {"fetch_id", kInt},
                  {"relations", kStr},
                  {"join_order", kStr},
                  {"variants", kStr},
                  {"written_at", kTimestamp},
                  {"creator", kStr},
                  {"statement", kStr}});
    auto rows = exec::ListPlans(catalog_, page_store_);
    if (!rows.ok()) return rows.status();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    // Listed once for every row's `PlanRowCanMatch`.
    auto tables = catalog_.ListTables(nullptr);
    if (!tables.ok()) return tables.status();
    for (const exec::PlanRow& plan : rows.value()) {
        // `holder` is read off the row's flag, so an unreadable row says it
        // too; the creator is in the text, and NULL where there is none.
        const parser::AstValue origin =
            Str(plan.captured ? "captured" : plan.holder ? "holder" : "admin");
        const parser::AstValue creator = plan.creator.empty() ? Null() : Str(plan.creator);
        if (!plan.readable) {
            view.rows.push_back({Int(plan.id), Str(plan.name), origin, Str("unreadable"), Null(),
                                 Null(), Null(), Null(), Null(), creator, Str(plan.statement)});
            continue;
        }
        parser::AstValue variants = Null();
        std::string_view state = "enabled";
        if (!plan.captured) {
            std::string text;
            for (const exec::PlanVariant& variant : plan.variants) {
                if (!text.empty()) text += "; ";
                text += variant.name;
                text += variant.rule.is_else() ? " ELSE"
                                               : " WHEN " + exec::PlanRuleText(variant.rule);
                text += " ORDER (";
                for (std::size_t k = 0; k < plan.key.n; ++k) {
                    if (k != 0) text += ", ";
                    text += plan.bindings[variant.order[k]];
                }
                text += ")";
                text += exec::PlanAccessText(variant.access, plan.bindings);
            }
            variants = Str(text);
            state = !exec::PlanRowIsValid(catalog_, plan) ? "invalid"
                    : plan.enabled                         ? "enabled"
                                                           : "disabled";
        }
        // **A plan that can match no statement says so** (DI-S4): its
        // relation was renamed, or a column its statement writes by its
        // binding was. Either origin - a captured order's key is as
        // unreachable as an administrator's.
        if (!exec::PlanRowCanMatch(catalog_, plan, tables.value())) state = "invalid";
        // An administrator's plan's `join_order` is its `ELSE` variant's:
        // the order a statement no rule holds for runs.
        const exec::CapturedOrder& order =
            plan.captured ? plan.order : plan.variants.back().order;
        std::string relations;
        std::string join_order;
        for (std::size_t i = 0; i < plan.key.n; ++i) {
            if (i != 0) {
                relations += ", ";
                join_order += ", ";
            }
            relations += labels.value().Qualified(plan.key.oids[i]);
            join_order += labels.value().Qualified(plan.key.oids[order[i]]);
        }
        view.rows.push_back({Int(plan.id), Str(plan.name), origin, Str(std::string(state)),
                             Int(plan.key.fetch_id), Str(relations), Str(join_order), variants,
                             Timestamp(plan.written_at_us), creator, Str(plan.statement)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::TemplatesView() {
    // FQ-S1, GB-S1 (`docs/spec/template.md` §5): one row per registered
    // template. `state` is `bound` (registration compiled its body and the
    // relations it bound are all there), `registered` (a row from before
    // GB-S1: nothing of it was bound), or `invalid` - a row this build
    // cannot read, or one a bound relation of is gone (`problem` says which,
    // NULL otherwise). Every body statement is compiled at each call; `kept` and `kept_parses` say what is not read or parsed
    // again. An engine-state view: it reads no session view.
    exec::CatalogView view;
    Define(view, {{"name", kStr},
                  {"namespace", kStr},
                  {"parameters", kInt},
                  {"statements", kInt},
                  {"state", kStr},
                  {"problem", kStr},
                  {"kept", kInt},
                  {"kept_parses", kInt},
                  {"revision", kInt},
                  {"plans", kStr},
                  {"source", kStr}});
    // `revision` (GB-S3): 1 at `CREATE TEMPLATE`, one more at each `ALTER
    // TEMPLATE ... REPLAN`; 0 for a row from before GB-S3. `plans`: per
    // statement that runs under a `PLAN` clause, its ordinal, who set the
    // clause - `written` in the body, `registration`, `replan`, `admin` -
    // and the clause, `; ` between two; empty where every statement's arm is
    // chosen at the call.
    // `kept` (FQ-S2): 1 while the instance's table holds the definition
    // under the schema word as it stands, so the next call reads no row.
    // `kept_parses` (FQ-S3): of its statements, how many that definition
    // holds a parse for - the rest parse their text at each call - and NULL
    // while no definition is kept.
    const std::uint64_t word = catalog_.schema_word_now();
    auto rows = exec::ListTemplates(catalog_, page_store_);
    if (!rows.ok()) return rows.status();
    for (const exec::TemplateRow& row : rows.value()) {
        auto def = exec::ParseTemplate(row.source);
        const std::shared_ptr<const exec::KeptTemplate> held = templates_->Held(row.name, word);
        std::string problem = !row.head_problem.empty() ? row.head_problem
                              : !def.ok()               ? def.status().message()
                                                        : std::string();
        std::string plans;
        if (problem.empty()) {
            if (row.binding.has_value()) {
                if (Status s = exec::ApplyTemplatePlans(def.value(), row.binding->plans);
                    !s.ok()) {
                    problem = s.message();
                }
            }
            for (std::size_t i = 0; problem.empty() && i < def.value().statements.size(); ++i) {
                const exec::TemplateStatement& statement = def.value().statements[i];
                if (statement.plan_length == 0) continue;
                // A stored clause stands between two spaces (`ApplyTemplatePlans`).
                std::string_view clause = statement.plan_clause();
                while (!clause.empty() && clause.front() == ' ') clause.remove_prefix(1);
                while (!clause.empty() && clause.back() == ' ') clause.remove_suffix(1);
                plans += (plans.empty() ? "" : "; ") + std::to_string(i + 1) + " " +
                         statement.plan_by + " " + std::string(clause);
            }
        }
        if (problem.empty() && row.binding.has_value()) {
            auto gone = FirstGoneRelation(row.binding->oids);
            if (!gone.ok()) {
                // A full pool is the read's refusal; damage is the template's.
                if (gone.status().code() != StatusCode::kCorruption) return gone.status();
                problem = "its relations could not be read: " + gone.status().message();
            } else if (gone.value().has_value()) {
                problem = "a relation or view it was bound to is gone (oid " +
                          std::to_string(*gone.value()) + ")";
            }
        }
        view.rows.push_back(
            {Str(row.name), Str(catalog_.NamespaceSpelling(row.namespace_oid)),
             def.ok() ? Int(def.value().parameters.size()) : Null(),
             def.ok() ? Int(def.value().statements.size()) : Null(),
             Str(!problem.empty() ? "invalid" : row.binding.has_value() ? "bound" : "registered"),
             problem.empty() ? Null() : Str(problem),
             Int(held != nullptr ? 1 : 0),
             held != nullptr ? Int(held->kept_parses()) : Null(),
             row.binding.has_value() ? Int(row.binding->revision) : Null(),
             problem.empty() ? Str(plans) : Null(), Str(row.source)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::ExtensionsView() {
    // FP-S2, FP-S3 (`docs/spec/extension.md` §4a): one row per linked module
    // and per created row. `state` is `created` (a row, and a valid module
    // declaring the interface version the row recorded), `linked` (a valid
    // module, no row), `invalid` (the registry kept the module out, no row;
    // `problem` says why) or `unavailable` (a row whose module is not linked,
    // is invalid or declares another interface version; `problem` says
    // which). `problem` is NULL for `created` and `linked`. An engine-state
    // view: it reads no session view.
    exec::CatalogView view;
    Define(view, {{"name", kStr},
                  {"version", kStr},
                  {"interface_version", kInt},
                  {"supplier", kStr},
                  {"state", kStr},
                  {"problem", kStr}});
    auto rows = exec::ListExtensions(catalog_, page_store_);
    if (!rows.ok()) return rows.status();
    const auto row_of = [&](std::string_view name) -> const exec::ExtensionRow* {
        for (const exec::ExtensionRow& row : rows.value()) {
            if (IEquals(row.name, name)) return &row;
        }
        return nullptr;
    };
    for (const ext::LinkedExtension& module : ext::LinkedExtensions()) {
        // A module a test hid is not linked (`ScopedLinkedOverrideForTest`).
        if (ext::FindLinkedExtension(module.name) != &module) continue;
        const exec::ExtensionRow* row = row_of(module.name);
        std::string_view state = !module.valid() ? "invalid" : row != nullptr ? "created" : "linked";
        parser::AstValue problem = module.valid() ? Null() : Str(module.problem);
        if (row != nullptr) {
            const exec::ExtensionAvailability available = exec::AvailabilityOf(*row);
            state = available.available ? "created" : "unavailable";
            problem = available.available ? Null() : Str(available.reason);
        }
        view.rows.push_back({Str(module.name), Str(module.version),
                             Int(ext::DeclaredInterfaceVersion(module)), Str(module.supplier),
                             Str(state), problem});
    }
    for (const exec::ExtensionRow& row : rows.value()) {
        if (ext::FindLinkedExtension(row.name) != nullptr) continue;
        view.rows.push_back({Str(row.name), Str(row.version),
                             Int(static_cast<std::uint64_t>(row.interface_version)),
                             Str(row.supplier), Str("unavailable"),
                             Str(exec::AvailabilityOf(row).reason)});
    }
    return view;
}

namespace {

std::string_view PurityWord(exec::Purity purity) {
    switch (purity) {
        case exec::Purity::kImmutable: return "immutable";
        case exec::Purity::kStable: return "stable";
        case exec::Purity::kVolatileStatement: return "volatile_statement";
        case exec::Purity::kVolatileRow: return "volatile_row";
    }
    return "volatile_row";
}

// The type a catalog type tag names; NULL for a tag no entry declares (a
// value-form entry's polymorphic arguments, a no-argument entry's).
parser::AstValue TypeWord(std::uint32_t type_val) {
    switch (type_val) {
        case catalog::kTypeValInt8: return Str("int8");
        case catalog::kTypeValInt16: return Str("int16");
        case catalog::kTypeValInt32: return Str("int32");
        case catalog::kTypeValInt64: return Str("int64");
        case catalog::kTypeValUint64: return Str("uint64");
        case catalog::kTypeValBool: return Str("bool");
        case catalog::kTypeValVarchar: return Str("varchar");
        case catalog::kTypeValChar: return Str("char");
        case catalog::kTypeValDate: return Str("date");
        case catalog::kTypeValTimestamp: return Str("timestamp");
        case catalog::kTypeValUuid: return Str("uuid");
        case catalog::kTypeValFloat: return Str("float64");
        case catalog::kTypeValInterval: return Str("interval");
        case catalog::kTypeValBytea: return Str("bytea");
        case catalog::kTypeValVector: return Str("vector");
        case catalog::kTypeValDecimal:
        case catalog::kTypeValDecimalWide: return Str("decimal");
        default: return Null();
    }
}

}  // namespace

StatusOr<exec::CatalogView> CommandDispatcher::FunctionsView() {
    // FP-S2: every built-in entry (`extension` NULL) and every function of a
    // valid linked module (`extension` its name, `name` unqualified).
    // `arity` is the fewest arguments. A type is NULL where the entry
    // declares none (a value-form entry types its arguments by position).
    // Engine state: the catalog is compiled in, so it reads no session view.
    exec::CatalogView view;
    Define(view, {{"extension", kStr},
                  {"name", kStr},
                  {"purity", kStr},
                  {"arity", kInt},
                  {"arg_type", kStr},
                  {"result_type", kStr}});
    for (const exec::FunctionEntry& fn : exec::BuiltinFunctions()) {
        view.rows.push_back({Null(), Str(fn.name), Str(PurityWord(fn.purity)), Int(fn.arity),
                             TypeWord(fn.arg_type_val), TypeWord(fn.result_type_val)});
    }
    for (const ext::LinkedExtension& module : ext::LinkedExtensions()) {
        if (ext::FindLinkedExtension(module.name) != &module) continue;  // hidden by a test
        for (const exec::FunctionEntry& fn : module.functions) {
            view.rows.push_back({Str(module.name), Str(fn.name.substr(module.name.size() + 1)),
                                 Str(PurityWord(fn.purity)), Int(fn.arity),
                                 TypeWord(fn.arg_type_val), TypeWord(fn.result_type_val)});
        }
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::LeverLogView() {
    exec::CatalogView view;
    // What the holders of the `plan` capability did (FR-S4, FR-R6;
    // `exec/admin_plans.hpp` `LeverRecord`): one row a lever statement a
    // session below admin ran - `CREATE PLAN`, `ALTER PLAN`, `DROP PLAN`,
    // `ADVISE PLAN` - oldest first, the instance's last
    // `kLeverLogCapacity`, memory only and emptied by a restart. `seq`
    // counts every record of the run, so a gap at the head says how many the
    // bound dropped. `outcome` is `ok`, `permission`, `resource_exhausted`
    // or `refused`; `statement` is the text up to its `FOR`, last as the
    // column that can hold commas. An engine-state view: it reads no
    // session view.
    Define(view, {{"seq", kInt},
                  {"at", kTimestamp},
                  {"user", kStr},
                  {"lever", kStr},
                  {"outcome", kStr},
                  {"statement", kStr}});
    for (const exec::LeverRecord& record : admin_plans_->LeverLog()) {
        view.rows.push_back({Int(record.seq), Timestamp(record.at_us), Str(record.user),
                             Str(record.lever), Str(record.outcome), Str(record.statement)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::PlanAdviceView() {
    exec::CatalogView view;
    // What `ADVISE PLAN` proposed (CX-S7, `exec/plan_advice.hpp`), one row a
    // shape, oldest first - memory only, emptied by a restart (CX-Q30 (a)).
    // `relations` in written order and `proposed_order` in the proposal's,
    // resolved at read; `in_force` the plan it was priced against and
    // `cost_ratio` the proposal's cost over that plan's, under 1 cheaper;
    // `proposal` is the `CREATE PLAN` text over the statement's shape, its
    // literals `?` (CX-Q31 (a)), last as a value that can hold commas.
    Define(view, {{"fetch_id", kInt},
                  {"relations", kStr},
                  {"in_force", kStr},
                  {"searched", kInt},
                  {"proposed_order", kStr},
                  {"cost_ratio", kStr},
                  {"generation", kInt},
                  {"advised_at", kTimestamp},
                  {"arms", kStr},
                  {"statistics", kStr},
                  {"proposal", kStr}});
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const exec::PlanAdvice& advice : plan_advices_->Snapshot()) {
        std::string relations;
        std::string order;
        for (std::size_t i = 0; i < advice.key.n; ++i) {
            if (i != 0) {
                relations += ", ";
                order += ", ";
            }
            relations += labels.value().Qualified(advice.key.oids[i]);
            order += labels.value().Qualified(advice.key.oids[advice.order[i]]);
        }
        // No proposal where `CREATE PLAN` would refuse the statement.
        view.rows.push_back({Int(advice.key.fetch_id), Str(relations), Str(advice.in_force),
                             Bool(advice.searched), Str(order),
                             Str(exec::RatioText(advice.cost_ratio)),
                             Int(advice.generation), Timestamp(advice.advised_at_us),
                             advice.arms.empty() ? Null() : Str(advice.arms),
                             advice.statistics.empty() ? Null() : Str(advice.statistics),
                             advice.proposal.empty() ? Null() : Str(advice.proposal)});
    }
    return view;
}

namespace {

// `ns.name`, or `oid N` for a relation no longer live.
std::string StatisticsLabel(const RelationLabels& labels, catalog::Oid oid) {
    const parser::AstValue name = labels.Name(oid);
    if (name.type == parser::ValueType::kNull) return "oid " + std::to_string(oid);
    const parser::AstValue ns = labels.Namespace(oid);
    return (ns.type == parser::ValueType::kNull ? std::string() : ns.str_val + ".") + name.str_val;
}

}  // namespace

StatusOr<exec::CatalogView> CommandDispatcher::StatisticsView() {
    exec::CatalogView view;
    // **The planner's relation statistics** (CY-S1b, CY-S4, `plan-stats.md`
    // §9), an engine-state view: per relation, the operator's managed
    // versions - `published`, `pending` - and the steward's sampled prior as
    // an `observed` row (PS1). `used` is 1 on the row the planner prices the
    // relation from (CY-Q16 (a): a published managed version outranks the
    // prior). A relation whose statistics are locked and hold nothing shows
    // one `none` row. `document` is the row's export text (`EXPORT
    // STATISTICS` reads it), last as a value with spaces.
    Define(view, {{"relation_oid", kInt},
                  {"namespace", kStr},
                  {"name", kStr},
                  {"kind", kStr},
                  {"state", kStr},
                  {"origin", kStr},
                  {"version", kInt},
                  {"rows", kInt},
                  {"leaves", kInt},
                  {"made_at", kTimestamp},
                  {"locked", kInt},
                  {"used", kInt},
                  {"document", kStr}});
    if (plan_stats_ == nullptr) return view;
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    const std::shared_ptr<const stats::PlanStatsSnapshot> snapshot = plan_source_.Pin();
    std::map<catalog::Oid, stats::StatisticsSlotView> slots;
    for (stats::StatisticsSlotView& slot : plan_stats_->managed().Slots()) {
        slots.emplace(slot.oid, std::move(slot));
    }
    std::set<catalog::Oid> oids;
    for (const auto& [oid, slot] : slots) oids.insert(oid);
    if (snapshot != nullptr) {
        for (const auto& [oid, band] : snapshot->observed()) oids.insert(oid);
    }
    for (const catalog::Oid oid : oids) {
        const std::string label = StatisticsLabel(labels.value(), oid);
        const auto slot = slots.find(oid);
        const bool locked = slot != slots.end() && slot->second.locked;
        const bool managed = slot != slots.end() && slot->second.published.has_value();
        const auto version_row = [&](const stats::RelationStatistic& stat, std::string_view state,
                                     bool used) {
            view.rows.push_back({Int(oid), labels.value().Namespace(oid), labels.value().Name(oid),
                                 Str("relation"), Str(state),
                                 Str(stats::StatisticsOriginName(stat.origin)), Int(stat.version),
                                 Int(stat.rows), Int(stat.leaves), Timestamp(stat.made_us),
                                 Bool(locked), Bool(used),
                                 Str(exec::RelationStatisticsDocument(label, &stat, 0))});
        };
        bool any = false;
        if (managed) {
            version_row(*slot->second.published, "published", true);
            any = true;
        }
        if (slot != slots.end() && slot->second.pending.has_value()) {
            version_row(*slot->second.pending, "pending", false);
            any = true;
        }
        if (snapshot != nullptr) {
            if (const std::optional<double> rows = snapshot->ObservedRows(oid); rows.has_value()) {
                const auto n = static_cast<std::uint64_t>(std::llround(*rows));
                view.rows.push_back({Int(oid), labels.value().Namespace(oid),
                                     labels.value().Name(oid), Str("relation"), Str("published"),
                                     Str("observed"), Null(), Int(n), Null(), Null(),
                                     Bool(locked), Bool(!managed),
                                     Str(exec::RelationStatisticsDocument(label, nullptr, n))});
                any = true;
            }
        }
        if (!any && locked) {
            view.rows.push_back({Int(oid), labels.value().Namespace(oid), labels.value().Name(oid),
                                 Str("relation"), Str("none"), Null(), Null(), Null(), Null(),
                                 Null(), Bool(true), Bool(false), Null()});
        }
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::StatisticsHistoryView() {
    exec::CatalogView view;
    // The replaced managed versions (CY-S4, CY-Q12 (a): the last 8 per
    // relation), oldest first; `RESTORE STATISTICS ... TO VERSION` takes any
    // of them back. The steward's observed priors never enter it.
    Define(view, {{"relation_oid", kInt},
                  {"namespace", kStr},
                  {"name", kStr},
                  {"version", kInt},
                  {"origin", kStr},
                  {"rows", kInt},
                  {"leaves", kInt},
                  {"made_at", kTimestamp}});
    if (plan_stats_ == nullptr) return view;
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const stats::StatisticsSlotView& slot : plan_stats_->managed().Slots()) {
        for (const stats::RelationStatistic& stat : slot.history) {
            view.rows.push_back({Int(slot.oid), labels.value().Namespace(slot.oid),
                                 labels.value().Name(slot.oid), Int(stat.version),
                                 Str(stats::StatisticsOriginName(stat.origin)), Int(stat.rows),
                                 Int(stat.leaves), Timestamp(stat.made_us)});
        }
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::ColumnStatisticsView() {
    exec::CatalogView view;
    // **The columns' statistics, a row a version** (PLAN-AE-002,
    // `plan-stats.md` §10). `state` is
    // `published`, `pending`, `replaced` (the history, oldest first) or `none`
    // for a locked column that holds nothing. `leaves_read` of `leaves` is the
    // sample's coverage; `rows_read`, `nulls`, `spilled` and each common
    // value's count are of the sample, `rows` and `distinct_values` the
    // relation's estimates. The lists and the document are text, last as
    // values with spaces. A column gone since, or a version of a type the
    // column no longer has, has no row here (R11).
    Define(view, {{"relation_oid", kInt},
                  {"namespace", kStr},
                  {"name", kStr},
                  {"column", kStr},
                  {"state", kStr},
                  {"origin", kStr},
                  {"version", kInt},
                  {"locked", kInt},
                  {"gather_id", kInt},
                  {"made_at", kTimestamp},
                  {"leaves_read", kInt},
                  {"leaves", kInt},
                  {"rows_read", kInt},
                  {"rows", kInt},
                  {"nulls", kInt},
                  {"spilled", kInt},
                  {"distinct_values", kInt},
                  {"common", kInt},
                  {"buckets", kInt},
                  {"common_values", kStr},
                  {"histogram", kStr},
                  {"document", kStr}});
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    const auto whole = [](double v) { return Int(static_cast<std::uint64_t>(std::llround(v))); };
    for (const stats::ColumnObject& object : column_statistics_->Objects()) {
        auto access = catalog_.InitTableAccess(object.relation);
        if (!access.ok()) continue;  // dropped since
        const catalog::SysColumnRow* column = nullptr;
        for (const catalog::SysColumnRow& c : access.value()->schema.columns) {
            if (!c.dropped() && object.column == stats::ColumnKey{c.oid, c.generation}) {
                column = &c;
            }
        }
        if (column == nullptr) continue;
        const std::string label = StatisticsLabel(labels.value(), object.relation);
        const std::string_view name = catalog::NameView(column->name);
        const std::string type = TypeTextOf(*column);
        const parser::AstValue ns = labels.value().Namespace(object.relation);
        const parser::AstValue relation = labels.value().Name(object.relation);
        bool any = false;
        const auto version_row = [&](const stats::ColumnVersion& version, std::string_view state) {
            if (version == nullptr || !version->Describes(*column)) return;
            any = true;
            const stats::ColumnStatistic& s = *version;
            std::string common;
            for (const stats::ColumnStatistic::Common& c : s.common) {
                if (!common.empty()) common += ", ";
                common += exec::FormatValue(s.type_val, c.value) + "=" + std::to_string(c.rows);
            }
            std::string bounds;
            for (const parser::AstValue& b : s.bounds) {
                if (!bounds.empty()) bounds += ", ";
                bounds += exec::FormatValue(s.type_val, b);
            }
            view.rows.push_back(
                {Int(object.relation), ns, relation, Str(name), Str(state),
                 Str(stats::StatisticsOriginName(s.origin)), Int(s.version), Bool(object.locked),
                 s.gather_id != 0 ? Int(s.gather_id) : Null(), Timestamp(s.made_us),
                 Int(s.leaves_read), whole(s.leaves), Int(s.rows_read), whole(s.rows),
                 Int(s.nulls), Int(s.spilled), whole(s.distinct), Int(s.common.size()),
                 Int(s.bounds.empty() ? 0 : s.bounds.size() - 1), Str(common), Str(bounds),
                 Str(exec::ColumnStatisticsDocument(label, name, type, s))});
        };
        version_row(object.published, "published");
        version_row(object.pending, "pending");
        for (const stats::ColumnVersion& v : object.history) version_row(v, "replaced");
        if (!any && object.locked) {
            std::vector<parser::AstValue> row{Int(object.relation), ns,         relation,
                                              Str(name),            Str("none"), Null(),
                                              Null(),               Bool(true)};
            row.resize(view.column_names.size(), Null());
            view.rows.push_back(std::move(row));
        }
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::StatisticsGathersView() {
    exec::CatalogView view;
    // **The gathers of columns** (PLAN-AE-002-S1): the last finished, oldest
    // first, the one running, then the queue in order. `detail` says why one
    // published nothing.
    Define(view, {{"gather_id", kInt},
                  {"relation_oid", kInt},
                  {"namespace", kStr},
                  {"name", kStr},
                  {"columns", kInt},
                  {"requested_by", kStr},
                  {"state", kStr},
                  {"core", kInt},
                  {"leaves_read", kInt},
                  {"steps", kInt},
                  {"requested_at", kTimestamp},
                  {"finished_at", kTimestamp},
                  {"detail", kStr}});
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const stats::GatherRecord& g : column_statistics_->Gathers()) {
        const stats::GatherRequest& r = g.request;
        view.rows.push_back(
            {Int(r.id), Int(r.relation), labels.value().Namespace(r.relation),
             labels.value().Name(r.relation), Int(r.columns.size()),
             Str(r.by_engine ? "engine" : "user"), Str(stats::GatherStateName(g.state)),
             g.core.has_value() ? Int(*g.core) : Null(), Int(g.leaves_read), Int(g.slices),
             Timestamp(r.requested_us), g.finished_us != 0 ? Timestamp(g.finished_us) : Null(),
             g.detail.empty() ? Null() : Str(g.detail)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::TransitionsView() {
    exec::CatalogView view;
    // Every declared Transition (BV, `exec/transition_catalog.hpp`), what
    // `SHOW TRANSITIONS` printed - an engine-state view as `sys.assertions`
    // is. The relation and column are resolved at read: a relation gone (a
    // drop whose cleanup a crash cut short) reads NULL beside its oid, and a
    // column the schema cannot name reads its position. `def` is the
    // statement verbatim - last, as a value that can hold commas.
    Define(view, {{"transition_id", kInt},
                  {"name", kStr},
                  {"rel_oid", kInt},
                  {"namespace", kStr},
                  {"rel_name", kStr},
                  {"column_no", kInt},
                  {"column", kStr},
                  {"def", kStr}});
    auto rows = exec::ListTransitions(catalog_, page_store_);
    if (!rows.ok()) return rows.status();
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const exec::TransitionDef& def : rows.value()) {
        auto access = catalog_.InitTableAccess(def.target_oid);
        view.rows.push_back({Int(def.id), Str(def.name), Int(def.target_oid),
                             labels.value().Namespace(def.target_oid), labels.value().Name(def.target_oid),
                             Int(def.column_no),
                             Str(ColumnLabel(access, def.column_no)), Str(def.source_text)});
    }
    return view;
}

std::shared_ptr<const exec::CabinOptimizerViewData> CommandDispatcher::ControllerView() const {
    // The instance's: what core 0's cadence published, read with nothing
    // held across a tick (`exec/cabin_optimizer_view.hpp`).
    if (cabin_view_board_ != nullptr) return cabin_view_board_->Current();
    // No board: one thread owns the controller and this dispatcher.
    if (cabin_controller_ == nullptr && cabin_executor_ == nullptr) return nullptr;
    return exec::BuildCabinOptimizerView(cabin_controller_, cabin_executor_, optimizer_signals_);
}

StatusOr<exec::CatalogView> CommandDispatcher::CabinOptimizerView(std::uint32_t byte) {
    // The copy the controller's tick published (DL-S3): this read waits for
    // no tick, and so for no Cabin's build.
    const std::shared_ptr<const exec::CabinOptimizerViewData> published = ControllerView();
    if (published == nullptr || !published->has_controller) {
        return Status::InvalidArgument(
            "sys.cabin_optimizer has nothing to report: this instance runs no cabin optimizer "
            "(byte " + std::to_string(byte) + ")");
    }
    exec::CatalogView view;
    // One row per managed entry. The controller's and executor's own
    // counters are `sys.meta` fields (`cabin_optimizer_*`).
    Define(view, {{"rel_oid", kInt},
                  {"namespace", kStr},
                  {"rel_name", kStr},
                  {"column", kStr},
                  {"state", kStr},
                  {"cabin_id", kInt},
                  {"pages", kInt},
                  {"streak", kInt},
                  {"benefit_q16", kInt},
                  {"cost_q16", kInt},
                  {"hint_fail_pct", kInt},
                  {"coverage_miss_pct", kInt},
                  {"last_action", kStr},
                  {"reason", kStr},
                  {"epoch", kInt}});
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    const std::vector<stats::DecisionRecord>& log = published->log;
    for (std::size_t at = 0; at < published->entries.size(); ++at) {
        const stats::ManagedEntryView& entry = published->entries[at];
        auto access = catalog_.InitTableAccess(entry.rel_oid);
        std::vector<parser::AstValue> row{
            Int(entry.rel_oid),      labels.value().Namespace(entry.rel_oid), labels.value().Name(entry.rel_oid),
            Str(ColumnLabel(access, entry.col_pos)), Str(entry.state),
            Int(entry.cabin_id),     Int(entry.pages),
            Int(entry.confirm_streak), Int(entry.benefit),
            Int(entry.cost)};
        if (published->quality[at].has_value()) {
            // The collector's folded state as the publishing tick left it.
            const stats::SnapshotCabin& q = *published->quality[at];
            row.push_back(PercentOf(q.hint_failures_q8, q.lookups_q8));
            row.push_back(PercentOf(q.coverage_misses_q8, q.lookups_q8));
        } else {
            row.insert(row.end(), 2, Null());
        }
        const stats::DecisionRecord* last = nullptr;
        for (const stats::DecisionRecord& record : log) {
            if (record.item.rel_oid == entry.rel_oid && record.item.col_pos == entry.col_pos) {
                last = &record;
            }
        }
        if (last != nullptr) {
            row.push_back(Str(stats::CabinActionName(last->item.action)));
            row.push_back(Str(stats::ActionReasonName(last->item.reason)));
            row.push_back(Int(last->decay_epoch));
        } else {
            row.push_back(Str("none"));
            row.insert(row.end(), 2, Null());
        }
        view.rows.push_back(std::move(row));
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::LockWaitsView() {
    exec::CatalogView view;
    // Every core's recent lock waits, one row each (BO-S3, §3.3), read from
    // the instance's store whatever core asks - an engine-state view, so it
    // filters nothing. `unit`, `rel_oid` and `key` name the unit that refused
    // and `mode` what was asked (`stats/lock_wait_log.hpp`); `key` is the
    // unit's low bound: a tuple's id, a range's first id, 0 for a
    // relation. `granted` is a flipped slot, not a grant. A waiter or holder
    // that is no transaction (an autocommit statement holding nothing, a
    // read borrow) is NULL. An advisory key has no relation: its `rel_oid` is
    // NULL and its class has the last column. `key` is signed for its id; no
    // other unit's bound reaches bit 63 (`LockKey`).
    Define(view, {{"seq", kInt},
                  {"core", kInt},
                  {"started", kTimestamp},
                  {"waited_us", kInt},
                  {"unit", kStr},
                  {"mode", kStr},
                  {"rel_oid", kInt},
                  {"key", kSignedInt},
                  {"waiter_trx", kInt},
                  {"holder_trx", kInt},
                  {"outcome", kStr},
                  {"advisory_class", kSignedInt}});
    for (const stats::LockWaitRecord& r : stats::LockWaitLog::Snapshot()) {
        const bool advisory = r.unit == txn::LockUnit::kAdvisory;
        view.rows.push_back({Int(r.seq), Int(r.core), Timestamp(r.started_us), Int(r.waited_us),
                             Str(txn::LockUnitName(r.unit)), Str(txn::LockModeName(r.mode)),
                             advisory ? Null() : Int(r.rel_oid),
                             SignedInt(static_cast<std::int64_t>(r.key)),
                             TrxId(r.waiter_trx), TrxId(r.holder_trx),
                             Str(stats::LockWaitOutcomeName(r.outcome)),
                             advisory ? SignedInt(txn::LockKey::AdvisoryClass(r.rel_oid))
                                      : Null()});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::AdvisoryLocksView() {
    exec::CatalogView view;
    // Who holds an advisory key now (`txn.md` §5a), one row a holder and mode,
    // and how many statements wait on the key.
    Define(view, {{"class", kSignedInt},
                  {"id", kSignedInt},
                  {"mode", kStr},
                  {"holder_trx", kInt},
                  {"waiters", kInt}});
    if (locks_ == nullptr) return view;
    for (const txn::LockTable::AdvisoryHold& h : locks_->AdvisoryHolds()) {
        view.rows.push_back({SignedInt(txn::LockKey::AdvisoryClass(h.key.rel_oid)),
                             SignedInt(txn::LockKey::AdvisoryId(h.key.lo)),
                             Str(txn::LockModeName(h.mode)), Int(h.txn), Int(h.waiters)});
    }
    return view;
}

namespace {

std::uint64_t Us(std::uint64_t ns) { return ns / 1000; }

// `sys.statement_stats`' time split (DF-Q6 (a)): the wait classes a
// statement's task waits in, each a column, and everything else of DB time
// as `other_us` - so the columns from `cpu_us` to `other_us` sum to the timed
// calls' DB time, as `ANALYZE`'s line does. Idle is not DB time (I3).
constexpr std::pair<const char*, stats::WaitClass> kSplitClasses[] = {
    {"sched_us", stats::WaitClass::kScheduler},
    {"commit_us", stats::WaitClass::kCommit},
    {"io_us", stats::WaitClass::kUserIo},
    {"net_us", stats::WaitClass::kNetwork},
    {"app_us", stats::WaitClass::kApplication},
};

bool InSplit(stats::WaitClass c) {
    for (const auto& [name, split] : kSplitClasses) {
        if (split == c) return true;
    }
    return c == stats::WaitClass::kCpu || c == stats::WaitClass::kIdle;
}

}  // namespace

StatusOr<exec::CatalogView> CommandDispatcher::StatementStatsView() {
    exec::CatalogView view;
    // What each statement shape costs (BO-S5, §3.1; DF-S1): one row per
    // `(fetch_id, kind)` for the instance, the cores' parts merged at read
    // - an engine-state view, so it filters nothing. `fetch_id` is 0 for a
    // kind with no fingerprint. `plan_source` is where the shape's join
    // order last came from (CX-R11), NULL for a shape with no join block;
    // `plan_name` and `variant` are the administrator's plan that chose it,
    // NULL where none did.
    //
    // **DF-S1's columns are NULL where no call of the shape could be
    // counted, never 0** (DF-R7): `rows_examined`, `pages` and
    // `cap_declined` are summed over the calls whose own chain ran to its
    // end, `compile_us` over those that compiled one, and the columns from
    // `cpu_us` to `log_records` over `timed_calls`, the calls that ran inside a task of their own session.
    //
    // `shape_text` is the first statement of the shape seen, cut to 256
    // bytes - last, as a value that can hold commas.
    //
    // **A row is one binding's** (DI-S1, `stats/statement_binding.hpp`):
    // `binding`, `namespace`, `relations` and `relation_oids` say which.
    Define(view, {{"fetch_id", kInt},
                  {"kind", kStr},
                  {"binding", kStr},
                  {"namespace", kStr},
                  {"relations", kStr},
                  {"relation_oids", kStr},
                  {"calls", kInt},
                  {"refused", kInt},
                  {"total_us", kInt},
                  {"max_us", kInt},
                  {"first_seen", kTimestamp},
                  {"last_seen", kTimestamp},
                  {"plan_source", kStr},
                  {"plan_name", kStr},
                  {"variant", kStr},
                  {"conflicts", kInt},
                  {"rows", kInt},
                  {"rows_examined", kInt},
                  {"pages", kInt},
                  {"compile_us", kInt},
                  {"timed_calls", kInt},
                  {"cpu_us", kInt}});
    for (const auto& [name, split] : kSplitClasses) Define(view, {{name, kInt}});
    Define(view, {{"other_us", kInt},
                  {"page_reads", kInt},
                  {"log_bytes", kInt},
                  {"log_records", kInt},
                  {"shape_text", kStr},
                  {"plan_id", kInt},
                  {"cap_declined", kInt}});
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const stats::StatementShape& s : stats::StatementStats::Snapshot()) {
        // `<plan>/<variant>`: neither is a name that holds a `/`.
        const std::size_t slash = s.plan_label.find('/');
        const bool managed = slash != std::string::npos;
        const bool executed = s.executed_calls != 0;
        const bool timed = s.timed_calls != 0;
        const auto when_timed = [timed](std::uint64_t v) { return timed ? Int(v) : Null(); };
        std::vector<parser::AstValue> row = {
            Int(s.fetch_id), Str(s.kind), BindingState(s.binding),
            BindingNamespace(s.binding, labels.value()),
            BindingRelations(s.binding, labels.value()), BindingOids(s.binding),
            Int(s.calls), Int(s.refused), Int(s.total_us),
            Int(s.max_us), Timestamp(s.first_seen_us), Timestamp(s.last_seen_us),
            s.plan_source.empty() ? Null() : Str(s.plan_source),
            managed ? Str(s.plan_label.substr(0, slash)) : Null(),
            managed ? Str(s.plan_label.substr(slash + 1)) : Null(),
            Int(s.conflicts), Int(s.rows),
            executed ? Int(s.rows_examined) : Null(), executed ? Int(s.pages) : Null(),
            s.compiled_calls != 0 ? Int(Us(s.compile_ns)) : Null(),
            Int(s.timed_calls), when_timed(Us(s.timed.on_cpu_ns))};
        std::uint64_t other_ns = 0;
        for (std::size_t c = 0; c < stats::kWaitClassCount; ++c) {
            if (!InSplit(static_cast<stats::WaitClass>(c))) other_ns += s.timed.class_ns[c];
        }
        for (const auto& [name, split] : kSplitClasses) {
            row.push_back(when_timed(Us(s.timed.class_ns[static_cast<std::size_t>(split)])));
        }
        row.push_back(when_timed(Us(other_ns)));
        row.push_back(when_timed(s.timed.page_reads));
        row.push_back(when_timed(s.timed.log_bytes));
        row.push_back(when_timed(s.timed.log_records));
        row.push_back(Str(s.shape_text));
        row.push_back(Int(s.plan_id));
        row.push_back(executed ? Int(s.cap_declined) : Null());
        view.rows.push_back(std::move(row));
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::StatementHistogramView() {
    exec::CatalogView view;
    // A shape's latency distribution (DF-Q2 (a)): every call's elapsed time
    // in `sys.wait_histogram`'s buckets - bucket k holds [2^k, 2^(k+1))
    // microseconds, 32 buckets, the last open-ended and bucket 0 taking
    // everything under 2 us. One row per shape and non-empty bucket, the
    // cores' parts merged as `sys.statement_stats`' are; a shape's counts
    // sum to its `calls`. `lo_us` is the bucket's lower bound.
    // A row is a `sys.statement_stats` row's, so it is one binding's (DI-S1):
    // `binding`, `namespace` and `relation_oids` are that row's, the columns
    // a reader joins the two views by.
    Define(view, {{"fetch_id", kInt},
                  {"kind", kStr},
                  {"binding", kStr},
                  {"namespace", kStr},
                  {"relation_oids", kStr},
                  {"bucket", kInt},
                  {"lo_us", kInt},
                  {"count", kInt},
                  {"plan_id", kInt}});
    auto labels = RelationLabels::Read(catalog_, nullptr);
    if (!labels.ok()) return labels.status();
    for (const stats::StatementShape& s : stats::StatementStats::Snapshot()) {
        for (std::size_t k = 0; k < s.latency.size(); ++k) {
            if (s.latency[k] == 0) continue;
            view.rows.push_back({Int(s.fetch_id), Str(s.kind), BindingState(s.binding),
                                 BindingNamespace(s.binding, labels.value()),
                                 BindingOids(s.binding), Int(k),
                                 Int(k == 0 ? 0 : std::uint64_t{1} << k), Int(s.latency[k]),
                                 Int(s.plan_id)});
        }
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::RefusalStatsView() {
    exec::CatalogView view;
    // How statements were refused (DF-Q3 (a)): one row per core and code
    // that refused at least one, the code the name of the wire's pinned
    // category the client was told (`protocol.md` §11). A deadlock's victim
    // reads `TXN_CONFLICT`, as its reply does; `sys.lock_waits`' `outcome`
    // tells the two apart. Engine-state: reads no session view and no latch
    // (`stats/refusal_stats.hpp`).
    static_assert(static_cast<std::size_t>(wire::ErrorCategory::kCheckViolation) <
                      stats::RefusalStats::kRefusalCodes,
                  "the store indexes by the wire's category number");
    Define(view, {{"core", kInt}, {"code", kStr}, {"count", kInt}, {"last_seen", kTimestamp}});
    for (const stats::RefusalCount& r : stats::RefusalStats::Snapshot()) {
        view.rows.push_back(
            {Int(r.core),
             Str(wire::ErrorCategoryName(static_cast<wire::ErrorCategory>(r.code))),
             Int(r.count), Timestamp(r.last_seen_us)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::CheckpointsView() {
    exec::CatalogView view;
    // Every core's recent checkpoint runs, one row each (BO-S7, §3.4), read
    // from the instance's store whatever core asks - an engine-state view, so
    // it filters nothing. `outcome` is `completed` or `failed`; a run that took
    // up a failed run's snapshot is `resumed`, whatever its outcome, and took
    // no snapshot of its own (`dirty_at_start` 0). The waits are on the log
    // and on the data file's sync (`stats/checkpoint_log.hpp`). The last four
    // columns are the instance's log over the run's length (WAL-AF-001-S1):
    // the log syncs begun beside a data-file sync and their time, and every
    // core's commits with their `w3_sync_wait + w4_sync`.
    Define(view, {{"seq", kInt},
                  {"core", kInt},
                  {"started", kTimestamp},
                  {"duration_us", kInt},
                  {"steps", kInt},
                  {"pages_flushed", kInt},
                  {"dirty_at_start", kInt},
                  {"log_wait_us", kInt},
                  {"data_wait_us", kInt},
                  {"resumed", kInt},
                  {"outcome", kStr},
                  {"log_syncs_beside_data", kInt},
                  {"log_sync_beside_data_us", kInt},
                  {"commits", kInt},
                  {"commit_sync_us", kInt},
                  {"pace_wait_us", kInt}});
    for (const stats::CheckpointRecord& r : stats::CheckpointLog::Snapshot()) {
        view.rows.push_back({Int(r.seq), Int(r.core), Timestamp(r.started_us),
                             Int(r.duration_us), Int(r.steps), Int(r.pages_flushed),
                             Int(r.dirty_at_start), Int(r.log_wait_us), Int(r.data_wait_us),
                             Bool(r.resumed), Str(r.completed ? "completed" : "failed"),
                             Int(r.log_syncs_beside_data), Int(r.log_sync_beside_data_us),
                             Int(r.commits), Int(r.commit_sync_us), Int(r.pace_wait_us)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::VolumeCensusView() {
    exec::CatalogView view;
    // The mount's volume census (DV-S1, `server/volume_census.hpp`), as the
    // mount counted it where `volume_census_at_mount` asked - never counted
    // again at a read, since a mark is only whole with no writer (DV-R2).
    // **The first row is the census itself**, `page_class` `allocated` with
    // the volume's allocated pages, so a census that found nothing unreached
    // is one row and a census not taken is none; then one row per class and
    // owner of the pages allocated and reached by no root. Every row carries
    // the mark's `complete`: a 0 says the count proves nothing. An
    // engine-state view.
    Define(view, {{"page_class", kStr}, {"owner_oid", kInt}, {"pages", kInt}, {"complete", kInt}});
    if (mount_census_ == nullptr) return view;
    view.rows.push_back({Str("allocated"), Null(), Int(mount_census_->allocated),
                         Bool(mount_census_->complete)});
    for (const auto& [key, n] : mount_census_->unmarked_by_class) {
        view.rows.push_back(
            {Str(key.page_class), Int(key.owner), Int(n), Bool(mount_census_->complete)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::WaitEventNamesView() {
    exec::CatalogView view;
    // The wait-event registry, one row per event (`stats/wait_event.hpp`, CJ's
    // WE01): the name is the public contract (WD2), `event_id` the table index,
    // internal and not stable across versions. `kind` is `timed` or `counter`;
    // `in_db_time` is 0 only for `idle.*` (I3). The `p1`-`p3` columns say what
    // the event's parameters mean, NULL where it has none. An engine-state
    // view: it reads no session view.
    Define(view, {{"event_id", kInt},
                  {"name", kStr},
                  {"class", kStr},
                  {"kind", kStr},
                  {"in_db_time", kInt},
                  {"p1", kStr},
                  {"p2", kStr},
                  {"p3", kStr}});
    const auto param = [](std::string_view meaning) {
        return meaning.empty() ? Null() : Str(meaning);
    };
    for (const stats::WaitEventDef& d : stats::kWaitEvents) {
        view.rows.push_back({Int(static_cast<std::uint64_t>(d.id)), Str(d.name),
                             Str(stats::WaitClassName(d.wait_class)),
                             Str(d.kind == stats::WaitKind::kTimed ? "timed" : "counter"),
                             Bool(d.in_db_time), param(d.p1), param(d.p2), param(d.p3)});
    }
    return view;
}

namespace {

const char* TaskStateName(sched::TaskState s) {
    switch (s) {
        case sched::TaskState::kOnCpu: return "ON_CPU";
        case sched::TaskState::kRunnable: return "RUNNABLE";
        case sched::TaskState::kWaiting: return "WAITING";
        case sched::TaskState::kIdle: return "IDLE";
    }
    return "?";
}

// Every core whose reactor bound a context, with that context.
template <class Fn>
void ForEachWaitCore(Fn&& fn) {
    for (std::uint32_t core = 0; core < sched::kWaitCores; ++core) {
        if (const sched::CoreWaitTotals* c = sched::WaitContextOfCore(core)) fn(core, *c);
    }
}

}  // namespace

StatusOr<exec::CatalogView> CommandDispatcher::WaitStatsView() {
    exec::CatalogView view;
    // Cumulative wait statistics, one row per core and event (CJ's WE05): the
    // count, the total and the longest wait in microseconds, and a `cpu.on_cpu`
    // row carrying the core's ON_CPU time. A core's counters have one writer,
    // that core; this read takes every core's words without a latch, so a
    // row is a moment's view and two columns of one row may differ by a wait
    // in flight. `core` is NULL on the total rows (the sum over cores, its
    // `max_us` the largest). A synchronous read's time (CJ-Q8) is the core's
    // stall, not one task's. Engine-state: reads no session view.
    Define(view, {{"core", kInt},
                  {"event", kStr},
                  {"class", kStr},
                  {"count", kInt},
                  {"total_us", kInt},
                  {"max_us", kInt}});
    std::array<std::uint64_t, stats::kWaitEventCount> count{}, total{}, max{};
    ForEachWaitCore([&](std::uint32_t core, const sched::CoreWaitTotals& c) {
        for (std::size_t i = 0; i < stats::kWaitEventCount; ++i) {
            const stats::WaitEventDef& d = stats::kWaitEvents[i];
            const sched::EventTotals& t = c.totals[i];
            const std::uint64_t n = i == 0 ? 0 : t.count.get();
            const std::uint64_t tot = i == 0 ? c.on_cpu_ns.get() : t.total_ns.get();
            const std::uint64_t mx = t.max_ns.get();
            count[i] += n;
            total[i] += tot;
            max[i] = std::max(max[i], mx);
            view.rows.push_back({Int(core), Str(d.name), Str(stats::WaitClassName(d.wait_class)),
                                 Int(n), Int(Us(tot)), Int(Us(mx))});
        }
    });
    for (std::size_t i = 0; i < stats::kWaitEventCount; ++i) {
        const stats::WaitEventDef& d = stats::kWaitEvents[i];
        view.rows.push_back({Null(), Str(d.name), Str(stats::WaitClassName(d.wait_class)),
                             Int(count[i]), Int(Us(total[i])), Int(Us(max[i]))});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::WaitHistogramView() {
    exec::CatalogView view;
    // The wait-time distribution (WD5): bucket k holds waits of
    // [2^k, 2^(k+1)) microseconds, 32 buckets, the last open-ended and bucket
    // 0 taking everything under 2 us. One row per core, event and non-empty
    // bucket; `lo_us` is the bucket's lower bound.
    Define(view, {{"core", kInt},
                  {"event", kStr},
                  {"bucket", kInt},
                  {"lo_us", kInt},
                  {"count", kInt}});
    ForEachWaitCore([&](std::uint32_t core, const sched::CoreWaitTotals& c) {
        for (std::size_t i = 1; i < stats::kWaitEventCount; ++i) {
            for (std::size_t k = 0; k < sched::kWaitHistogramBuckets; ++k) {
                const std::uint64_t n = c.totals[i].histogram[k].get();
                if (n == 0) continue;
                view.rows.push_back({Int(core), Str(stats::kWaitEvents[i].name), Int(k),
                                     Int(k == 0 ? 0 : std::uint64_t{1} << k), Int(n)});
            }
        }
    });
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::CommitWaitSpansView() {
    exec::CatalogView view;
    // What `commit.wal_flush` was spent on (GC-S1, `stats/commit_span.hpp`,
    // `wait-events.md`): one row per core and span for the commits that
    // parked on that core, and a NULL-core total row per span. The five
    // `w*` rows of a core sum to the park-to-resume time of its `commits`
    // row's count; `flush_write` is the device write that carried the
    // record, a part of `w2_flush`. The rows after it are counts, with a
    // time where one exists: `unattributed` (parked commits with no spans
    // booked, and their whole waits), `written_before_drain` (records a
    // flush other than the core's drain began to write first),
    // `roll_overlapped` (commits whose wait a
    // segment roll overlapped, and their whole waits), `releasing_syncs`
    // (device syncs that released at least one of the core's commits) and
    // `syncs_waited_1` to `syncs_waited_5_or_more` (booked commits by the
    // device syncs that ended from their park to their durable point), then
    // `w3_beside_data` and `w4_beside_data` (WAL-AF-001-S1): a commit's
    // `w3_sync_wait` where the log sync it waited out began beside a
    // data-file sync, and its `w4_sync` where the sync that covered it did -
    // parts of those two rows.
    // Two rows more have a NULL core and no core's rows, the instance's log
    // being one: `device_write` and `device_sync`, every device write and
    // device sync of the log once, whoever waited on it. Two more beside
    // them (GE-S1): `data_sync`, every sync of the data file, stamped on the
    // same clock, and `device_sync_beside_data`, the log syncs whose device
    // call began while a data-file sync was in flight or within 16.384 ms
    // after one ended - a part of `device_sync`.
    // Read as `sys.wait_stats` is: every core's words with no latch.
    // Engine-state: reads no session view.
    Define(view, {{"core", kInt},
                  {"span", kStr},
                  {"count", kInt},
                  {"total_us", kInt},
                  {"max_us", kInt}});
    struct Row {
        std::uint64_t count = 0, total = 0, max = 0;
    };
    constexpr std::size_t kRows = stats::kCommitSpanCount + 13;
    static constexpr std::array<const char*, 13> kTail = {
        "flush_write",     "commits",         "unattributed",   "written_before_drain",
        "roll_overlapped", "releasing_syncs", "syncs_waited_1", "syncs_waited_2",
        "syncs_waited_3",  "syncs_waited_4",  "syncs_waited_5_or_more",
        "w3_beside_data",  "w4_beside_data"};
    const auto name = [](std::size_t i) {
        return i < stats::kCommitSpanCount ? stats::kCommitSpanNames[i]
                                            : kTail[i - stats::kCommitSpanCount];
    };
    std::array<Row, kRows> sum{};
    ForEachWaitCore([&](std::uint32_t core, const sched::CoreWaitTotals& c) {
        const sched::CommitSpanTotals& t = c.commit_spans;
        std::array<Row, kRows> rows{};
        const auto of = [](const sched::EventTotals& e) {
            return Row{e.count.get(), e.total_ns.get(), e.max_ns.get()};
        };
        for (std::size_t i = 0; i < stats::kCommitSpanCount; ++i) rows[i] = of(t.spans[i]);
        std::size_t at = stats::kCommitSpanCount;
        rows[at++] = of(t.flush_write);
        rows[at++] = {t.commits.get(), 0, 0};
        rows[at++] = {t.unattributed.get(), t.unattributed_ns.get(), 0};
        rows[at++] = {t.written_before_drain.get(), 0, 0};
        rows[at++] = {t.roll_overlapped.get(), t.roll_overlapped_ns.get(), 0};
        rows[at++] = {t.releasing_syncs.get(), 0, 0};
        for (const sched::RelaxedU64& n : t.syncs_waited) rows[at++] = {n.get(), 0, 0};
        rows[at++] = of(t.sync_wait_beside_data);
        rows[at++] = of(t.sync_beside_data);
        for (std::size_t i = 0; i < kRows; ++i) {
            sum[i].count += rows[i].count;
            sum[i].total += rows[i].total;
            sum[i].max = std::max(sum[i].max, rows[i].max);
            view.rows.push_back({Int(core), Str(name(i)), Int(rows[i].count),
                                 Int(Us(rows[i].total)), Int(Us(rows[i].max))});
        }
    });
    for (std::size_t i = 0; i < kRows; ++i) {
        view.rows.push_back(
            {Null(), Str(name(i)), Int(sum[i].count), Int(Us(sum[i].total)), Int(Us(sum[i].max))});
    }
    if (wal_ != nullptr) {
        const wal::CommitSpanLog& log = wal_->stream()->spans();
        const auto device = [&](const char* span, const sched::EventTotals& e) {
            view.rows.push_back({Null(), Str(span), Int(e.count.get()), Int(Us(e.total_ns.get())),
                                 Int(Us(e.max_ns.get()))});
        };
        device("device_write", log.write_totals());
        device("device_sync", log.sync_totals());
        device("device_sync_beside_data", log.sync_beside_data_totals());
        device("data_sync", log.data_sync_totals());
    }
    return view;
}

namespace {

// FZ-S1's rows of one core, in `sys.run_queue_waits`' order: the three parts
// (`sched::RunQueuePart`), then a poll's length a scheduling group.
constexpr std::size_t kRunQueueRows = sched::kRunQueuePartCount + sched::kNumSchedulingGroups;
std::string RunQueueRowName(std::size_t i) {
    return i < sched::kRunQueuePartCount
               ? std::string(sched::kRunQueuePartNames[i])
               : std::string("poll.") + sched::kSchedulingGroupNames[i - sched::kRunQueuePartCount];
}

const sched::EventTotals& RunQueueRow(const sched::CoreWaitTotals& c, std::size_t i) {
    return i < sched::kRunQueuePartCount ? c.run_queue.parts[i]
                                         : c.run_queue.polls[i - sched::kRunQueuePartCount];
}

}  // namespace

StatusOr<exec::CatalogView> CommandDispatcher::RunQueueWaitsView() {
    exec::CatalogView view;
    // The run queue's wait by cause, and a poll's length (FZ-S1,
    // `wait-events.md`'s `sched.run_queue`, `sys-views.md` §6.6b): one row per
    // core and part, and a NULL-core total row per part. `submitted` and
    // `yielded` sum to the core's `sched.run_queue` row; `resumed` is a parked
    // task's wait inside its round, booked beside the event it parked on; a
    // `poll.<group>` row is every poll of the group, parked re-polls included.
    // Read as `sys.wait_stats` is: every core's words with no latch.
    // Engine-state: reads no session view.
    Define(view, {{"core", kInt},
                  {"part", kStr},
                  {"count", kInt},
                  {"total_us", kInt},
                  {"max_us", kInt}});
    std::array<std::uint64_t, kRunQueueRows> count{}, total{}, max{};
    ForEachWaitCore([&](std::uint32_t core, const sched::CoreWaitTotals& c) {
        for (std::size_t i = 0; i < kRunQueueRows; ++i) {
            const sched::EventTotals& e = RunQueueRow(c, i);
            const std::uint64_t n = e.count.get(), tot = e.total_ns.get(), mx = e.max_ns.get();
            count[i] += n;
            total[i] += tot;
            max[i] = std::max(max[i], mx);
            view.rows.push_back(
                {Int(core), Str(RunQueueRowName(i)), Int(n), Int(Us(tot)), Int(Us(mx))});
        }
    });
    for (std::size_t i = 0; i < kRunQueueRows; ++i) {
        view.rows.push_back({Null(), Str(RunQueueRowName(i)), Int(count[i]), Int(Us(total[i])),
                             Int(Us(max[i]))});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::RunQueueHistogramView() {
    exec::CatalogView view;
    // The distribution of each of `sys.run_queue_waits`' parts (FZ-S1), in
    // `sys.wait_histogram`'s buckets: bucket k holds [2^k, 2^(k+1))
    // microseconds, 32 buckets, the last open-ended and bucket 0 taking
    // everything under 2 us. One row per core, part and non-empty bucket.
    Define(view, {{"core", kInt},
                  {"part", kStr},
                  {"bucket", kInt},
                  {"lo_us", kInt},
                  {"count", kInt}});
    ForEachWaitCore([&](std::uint32_t core, const sched::CoreWaitTotals& c) {
        for (std::size_t i = 0; i < kRunQueueRows; ++i) {
            const sched::EventTotals& e = RunQueueRow(c, i);
            for (std::size_t k = 0; k < sched::kWaitHistogramBuckets; ++k) {
                const std::uint64_t n = e.histogram[k].get();
                if (n == 0) continue;
                view.rows.push_back({Int(core), Str(RunQueueRowName(i)), Int(k),
                                     Int(k == 0 ? 0 : std::uint64_t{1} << k), Int(n)});
            }
        }
    });
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::CommitWaitSpanHistogramView() {
    exec::CatalogView view;
    // The distribution of each span and of `flush_write` (GC-S1), in
    // `sys.wait_histogram`'s buckets: bucket k holds [2^k, 2^(k+1))
    // microseconds, 32 buckets, the last open-ended and bucket 0 taking
    // everything under 2 us. One row per core, span and non-empty bucket;
    // `device_write`, `device_sync`, `device_sync_beside_data` and
    // `data_sync` are the instance's, under a NULL core. `bytes` (GE-S1) is
    // the log's bytes the bucket's events carried - what its writes wrote,
    // what its syncs newly covered - on `data_sync` the data file's bytes
    // written since the sync before (WAL-AF-001-S1), and NULL on every other
    // row. `w3_beside_data` and `w4_beside_data` are `sys.commit_wait_spans`'.
    Define(view, {{"core", kInt},
                  {"span", kStr},
                  {"bucket", kInt},
                  {"lo_us", kInt},
                  {"count", kInt},
                  {"bytes", kInt}});
    const auto rows = [&](const parser::AstValue& core, const char* span,
                          const sched::EventTotals& e,
                          const wal::CommitSpanLog::BytesByBucket* bytes = nullptr) {
        for (std::size_t k = 0; k < sched::kWaitHistogramBuckets; ++k) {
            const std::uint64_t n = e.histogram[k].get();
            if (n == 0) continue;
            view.rows.push_back({core, Str(span), Int(k), Int(k == 0 ? 0 : std::uint64_t{1} << k),
                                 Int(n), bytes != nullptr ? Int((*bytes)[k].get()) : Null()});
        }
    };
    ForEachWaitCore([&](std::uint32_t core, const sched::CoreWaitTotals& c) {
        for (std::size_t i = 0; i < stats::kCommitSpanCount; ++i) {
            rows(Int(core), stats::kCommitSpanNames[i], c.commit_spans.spans[i]);
        }
        rows(Int(core), "flush_write", c.commit_spans.flush_write);
        rows(Int(core), "w3_beside_data", c.commit_spans.sync_wait_beside_data);
        rows(Int(core), "w4_beside_data", c.commit_spans.sync_beside_data);
    });
    if (wal_ != nullptr) {
        const wal::CommitSpanLog& log = wal_->stream()->spans();
        rows(Null(), "device_write", log.write_totals(), &log.write_bytes());
        rows(Null(), "device_sync", log.sync_totals(), &log.sync_bytes());
        rows(Null(), "device_sync_beside_data", log.sync_beside_data_totals());
        rows(Null(), "data_sync", log.data_sync_totals(), &log.data_sync_bytes());
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::TxnHistogramView() {
    exec::CatalogView view;
    // How long explicit transactions live (DF-S2, `stats/txn_stats.hpp`): the
    // head of `BEGIN` to the instant the transaction's end is handled, in
    // `sys.wait_histogram`'s buckets - bucket k holds [2^k, 2^(k+1))
    // microseconds, 32 buckets, the last open-ended and bucket 0 taking
    // everything under 2 us. One row per core, access mode and non-empty
    // bucket; `access` is `read write` or `read only`, and `lo_us` the
    // bucket's lower bound. An autocommit statement's transaction is in
    // `sys.statement_histogram`, not here. Engine-state: reads no session
    // view and no latch.
    Define(view, {{"core", kInt},
                  {"access", kStr},
                  {"bucket", kInt},
                  {"lo_us", kInt},
                  {"count", kInt}});
    for (const stats::TxnLifeBucket& b : stats::TxnStats::SnapshotLives()) {
        view.rows.push_back({Int(b.core), Str(b.read_only ? "read only" : "read write"),
                             Int(b.bucket), Int(b.bucket == 0 ? 0 : std::uint64_t{1} << b.bucket),
                             Int(b.count)});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::SessionWaitsView() {
    exec::CatalogView view;
    // Cumulative wait statistics per session and event (CJ WE05); a session's
    // `cpu.on_cpu` row is its ON_CPU time and its RUNNABLE time is the
    // `sched.run_queue` row. Only events a session has waited on and only
    // sessions that have run a statement appear; a session's rows leave with
    // it. A background task is no session and has none.
    Define(view, {{"session_id", kInt}, {"event", kStr}, {"count", kInt}, {"total_us", kInt}});
    for (const sched::SessionWaitStats& s : sched::SnapshotSessionWaits()) {
        if (s.on_cpu_ns.get() != 0) {
            view.rows.push_back({Int(s.session_id), Str(stats::kWaitEvents[0].name), Int(0),
                                 Int(Us(s.on_cpu_ns.get()))});
        }
        for (std::size_t i = 1; i < stats::kWaitEventCount; ++i) {
            if (s.events[i].count.get() == 0) continue;
            view.rows.push_back({Int(s.session_id), Str(stats::kWaitEvents[i].name),
                                 Int(s.events[i].count.get()),
                                 Int(Us(s.events[i].total_ns.get()))});
        }
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::SessionStateView() {
    exec::CatalogView view;
    // Each session's statement task as last published (CJ WE05; Oracle's
    // `v$session_wait`): its state, the event it waits on (`cpu.on_cpu` when
    // it is not waiting), the parameters the event defines and how long it
    // has been in that state, by this core's clock. A session between
    // statements shows the state its last statement ended in.
    //
    // **What it holds open** (DF-Q8 (a)), which is how the session holding
    // the read horizon is found: `txn_age_us`, the time since its explicit
    // transaction's `BEGIN`, and `view_age_us`, the time since the read view
    // it holds was minted - its transaction's (re-minted at each statement
    // under READ COMMITTED, `BEGIN`'s under REPEATABLE READ) or its running
    // autocommit statement's. Each from the head of the statement that did
    // it; NULL with none held, and on an instance with no clock.
    Define(view, {{"session_id", kInt},
                  {"state", kStr},
                  {"event", kStr},
                  {"p1", kInt},
                  {"p2", kInt},
                  {"p3", kInt},
                  {"elapsed_us", kInt},
                  {"txn_age_us", kInt},
                  {"view_age_us", kInt}});
    const std::uint64_t now = sched::WaitNow();
    // The dispatcher's clock, which stamped them (`Session::NoteTxnBegan`).
    const std::uint64_t held_now = NowNs();
    const auto age = [&](std::uint64_t since_ns) {
        if (since_ns == 0 || clock_ == nullptr) return Null();
        return Int(held_now > since_ns ? Us(held_now - since_ns) : 0);
    };
    for (const sched::SessionWaitStats& s : sched::SnapshotSessionWaits()) {
        const std::size_t ev = s.current_event.get();
        const std::uint64_t since = s.current_since_ns.get();
        view.rows.push_back(
            {Int(s.session_id),
             Str(TaskStateName(static_cast<sched::TaskState>(s.current_state.get()))),
             Str(stats::kWaitEvents[ev].name), Int(s.current_p1.get()), Int(s.current_p2.get()),
             Int(s.current_p3.get()), Int(now > since ? Us(now - since) : 0),
             age(s.txn_began_ns.get()), age(s.view_minted_ns.get())});
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::AshView() {
    exec::CatalogView view;
    // The active-session samples every core's sampler holds (CJ WE08, WD1 at
    // query time): each core's ring is copied under its own latch, so a query
    // during sampling sees whole records, and the copies are merged by sample
    // time, ties by core then ring order. A filter is a WHERE on a column
    // (SV5): time range on `sample_ts_us`, `core`, `fingerprint`, `event`, and
    // `session_kind` ('session' or 'background'). A sampler runs between
    // polls, so `state` is never ON_CPU (CJ-Q12). `arg_hash_valid` = 1 means
    // `p1` is the statement's argument hash, not an event parameter.
    // `sample_ts_us` is the core's monotonic clock, one for the instance.
    // `step_id`, `origin_session` and `trx_id` are not shown: no writer fills
    // them yet. Engine-state: reads no session view.
    Define(view, {{"sample_ts_us", kInt},
                  {"core", kInt},
                  {"session_id", kInt},
                  {"session_kind", kStr},
                  {"state", kStr},
                  {"event", kStr},
                  {"class", kStr},
                  {"sched_group", kInt},
                  {"late", kInt},
                  {"arg_hash_valid", kInt},
                  {"fingerprint", kInt},
                  {"p1", kInt},
                  {"p2", kInt},
                  {"p3", kInt},
                  {"wait_elapsed_us", kInt}});
    std::vector<stats::AshRecord> all;
    for (std::uint32_t core = 0; core < sched::kWaitCores; ++core) {
        const auto ring = sched::AshRingOfCore(core);
        if (ring == nullptr) continue;
        std::vector<stats::AshRecord> part = ring->Snapshot();
        all.insert(all.end(), part.begin(), part.end());
    }
    std::stable_sort(all.begin(), all.end(), [](const stats::AshRecord& a, const stats::AshRecord& b) {
        return a.sample_ts_us != b.sample_ts_us ? a.sample_ts_us < b.sample_ts_us : a.core_id < b.core_id;
    });
    for (const stats::AshRecord& r : all) {
        const std::size_t ev = r.event_id < stats::kWaitEventCount ? r.event_id : 0;
        view.rows.push_back(
            {Int(r.sample_ts_us), Int(r.core_id), Int(r.session_id),
             Str((r.state & stats::kAshBackground) != 0 ? "background" : "session"),
             Str(TaskStateName(static_cast<sched::TaskState>(r.state & stats::kAshStateMask))),
             Str(stats::kWaitEvents[ev].name),
             Str(stats::WaitClassName(stats::kWaitEvents[ev].wait_class)), Int(r.sched_group),
             Int((r.flags & stats::kAshLate) != 0 ? 1 : 0),
             Int((r.flags & stats::kAshArgHashValid) != 0 ? 1 : 0), Int(r.fingerprint), Int(r.p1),
             Int(r.p2), Int(r.p3), Int(r.wait_elapsed_us)});
    }
    return view;
}

namespace {

// A page's type byte, spelled (FE-S4, KG-211): the byte is the authority.
std::string PageTypeLabel(std::uint8_t type) {
    switch (static_cast<PageType>(type)) {
        case PageType::kHeap: return "HEAP";
        case PageType::kBtreeInternal: return "BTREE_INTERNAL";
        case PageType::kBtreeLeaf: return "BTREE_LEAF";
        case PageType::kUndo: return "UNDO";
        case PageType::kCatalog: return "CATALOG";
        case PageType::kSuperBlock: return "SUPERBLOCK";
        case PageType::kFreeMap: return "FREE_MAP";
        case PageType::kHeaderlessMap: return "HEADERLESS_MAP";
        case PageType::kWaystone: return "WAYSTONE";
        case PageType::kVarHeap: return "VAR_HEAP";
        case PageType::kIndexInternal: return "INDEX_INTERNAL";
        case PageType::kIndexLeaf: return "INDEX_LEAF";
        case PageType::kCabinBound: return "CABIN_BOUND";
        case PageType::kAnchor: return "ANCHOR";
        case PageType::kHeapData: return "HEAP_DATA";
        case PageType::kInvalid: break;
    }
    return "UNKNOWN(" + std::to_string(type) + ")";
}

// The types whose bytes are a heap page's slot directory: the ones `SHOW
// PAGE` reads slots of.
bool HeapSlotted(std::uint8_t type) {
    return type == static_cast<std::uint8_t>(PageType::kHeap) ||
           type == static_cast<std::uint8_t>(PageType::kBtreeLeaf) ||
           type == static_cast<std::uint8_t>(PageType::kHeapData);
}

}  // namespace

StatusOr<exec::CatalogView> CommandDispatcher::PageSlotsView(const parser::AstValue& page_key) {
    exec::CatalogView view;
    // One header row (`slot` NULL), then one row per slot - a heap or leaf
    // page's slots, an internal node's entries. A column a page kind does
    // not have is NULL on its rows. `value` is the slot's payload in hex.
    Define(view, {{"page_id", kInt},
                  {"page_type", kStr},
                  {"page_lsn", kInt},
                  {"level", kInt},
                  {"min_key", kInt},
                  {"nr_slots", kInt},
                  {"lower", kInt},
                  {"upper", kInt},
                  {"free_space", kInt},
                  {"next_page_id", kInt},
                  {"slot", kInt},
                  {"offset", kInt},
                  {"length", kInt},
                  {"dead", kInt},
                  {"sep_key", kInt},
                  {"child", kInt},
                  {"value", kStr}});
    auto id = exec::ValueAsUint64(page_key);
    if (!id.ok()) return id.status();
    if (id.value() > std::numeric_limits<PageId>::max()) {
        return Status::OutOfRange("page id " + std::to_string(id.value()) +
                                  " is past the page id space (byte " +
                                  std::to_string(page_key.byte_offset) + ")");
    }
    const auto page_id = static_cast<PageId>(id.value());
    auto page = page_store_.GetForRead(page_id);
    if (!page.ok()) return page.status();
    const auto bytes = page.value().bytes();
    const std::uint64_t lsn = storage::GetPageLsn(bytes);

    // The header's ten columns, then the slot's seven.
    const auto row_of = [&](std::vector<parser::AstValue> header) {
        header.insert(header.end(), 7, Null());
        return header;
    };

    if (storage::RawPageType(bytes) == static_cast<std::uint8_t>(PageType::kBtreeInternal)) {
        btree::InternalView node(bytes);
        view.rows.push_back(row_of({Int(page_id), Str("BTREE_INTERNAL"), Int(lsn),
                                    Int(node.level()), Null(), Int(node.entry_count()), Null(),
                                    Null(), Null(), Null()}));
        // The leftmost child is the node's entry before its first separator.
        std::vector<parser::AstValue> leftmost = row_of(std::vector<parser::AstValue>(10, Null()));
        leftmost[0] = Int(page_id);
        leftmost[15] = Int(node.leftmost_child());
        view.rows.push_back(std::move(leftmost));
        for (std::uint16_t i = 0; i < node.entry_count(); ++i) {
            auto entry = node.Entry(i);
            if (!entry.ok()) return entry.status();
            std::vector<parser::AstValue> row = row_of(std::vector<parser::AstValue>(10, Null()));
            row[0] = Int(page_id);
            row[10] = Int(i);
            row[14] = Int(entry.value().sep_key);
            row[15] = Int(entry.value().child);
            view.rows.push_back(std::move(row));
        }
        return view;
    }

    // **Any other page is named by its type byte and read as slots only
    // where its bytes are a slot directory** (FE-S4, KG-211): an undo, map,
    // var-heap or anchor page is its header's type and LSN alone.
    const std::uint8_t type = storage::RawPageType(bytes);
    if (!HeapSlotted(type)) {
        std::vector<parser::AstValue> header(10, Null());
        header[0] = Int(page_id);
        header[1] = Str(PageTypeLabel(type));
        header[2] = Int(lsn);
        view.rows.push_back(row_of(std::move(header)));
        return view;
    }
    heap::PageView page_view(bytes);
    view.rows.push_back(row_of({Int(page_id), Str(PageTypeLabel(type)), Int(lsn),
                                Null(), Int(page_view.min_key()), Int(page_view.slot_count()),
                                Int(page_view.lower()), Int(page_view.upper()),
                                Int(page_view.free_space()), Int(page_view.next_page_id())}));
    for (std::uint16_t i = 0; i < page_view.slot_count(); ++i) {
        auto slot = page_view.DebugSlotInfo(i);
        if (!slot.ok()) return slot.status();
        std::vector<parser::AstValue> row = row_of(std::vector<parser::AstValue>(10, Null()));
        row[0] = Int(page_id);
        row[10] = Int(i);
        row[11] = Int(slot.value().offset);
        row[12] = Int(slot.value().length);
        row[13] = Bool(slot.value().dead);
        if (!slot.value().dead) {
            if (auto tuple = page_view.ReadTuple(i); tuple.ok()) {
                row[16] = Str(HexEncode(tuple.value().payload));
            }
        }
        view.rows.push_back(std::move(row));
    }
    return view;
}

StatusOr<exec::CatalogView> CommandDispatcher::MetaView() {
    exec::CatalogView view;
    // **Tall, one row per field** (BO-Q4): the field list changes with the
    // engine, and a row per field needs no schema change when it does.
    // Every value is text, the counters included, since one column holds
    // them all; the fields are the session's core's.
    Define(view, {{"section", kStr}, {"field", kStr}, {"value", kStr}});
    for (const auto& [section, text] : MetaSections()) {
        std::string_view rest = text;
        while (!rest.empty()) {
            const std::size_t end = rest.find(' ');
            const std::string_view token = rest.substr(0, end);
            rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
            if (token.empty()) continue;  // the separator a section opens with
            const std::size_t eq = token.find('=');
            // A token with no `=` is a field whose writer broke the line's
            // one rule; refused, never shown as a field with no value.
            if (eq == std::string_view::npos || eq == 0) {
                return Status::Corruption("sys.meta field '" + std::string(token) +
                                          "' has no value");
            }
            view.rows.push_back(
                {Str(section), Str(token.substr(0, eq)), Str(token.substr(eq + 1))});
        }
    }
    return view;
}

}  // namespace kds::server
