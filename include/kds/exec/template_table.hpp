#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "kds/base/latch.hpp"
#include "kds/exec/set_expr.hpp"
#include "kds/exec/template_catalog.hpp"
#include "kds/parser/kept_parse.hpp"

// The instance's table of templated transactions (FQ-S2,
// `docs/spec/template.md` §6): each template's **definition** as its row's
// source parses - the name, the parameters, each statement with its holes -
// kept so a call reads no `sys.templates` page and parses no source.
//
// **A cache, never the authority** (FQ-R3): the row is. Emptying the table
// costs each template one scan and one parse at its next call and changes no
// result; a mount starts with it empty and fills nothing eagerly.
//
// **A stale definition is never served** (FQ-R4, `[quiet-wrong]`). An entry
// carries the instance's schema word as it stood **before** its row was
// read, and is served only to a call that reads the same word. `CREATE
// TEMPLATE` and `DROP TEMPLATE` move the word after their row's write
// (`Catalog::NoteDeclarationsChanged`), so:
//
//   - an entry read before a drop's delete is stamped with a word the drop
//     then moves, and is not served again;
//   - a call that read the word before the move and was served is a call
//     that ran before the drop was answered;
//   - a fill that raced a create is stamped with the older word and is read
//     again once the create has published.
//
// Any DDL moves the word, so any DDL empties the table one entry at a time:
// coarser than a template's own row version, and never wrong.
//
// **What is not kept here**: a statement's borrows and its compiled form. A
// call binds its arguments and runs each statement as the statement it is.
//
// **Latch protocol** (`docs/rules/rules.md` §3): a partition's latch guards
// its map and is held for one lookup, install or erase, across no I/O;
// nothing is taken under it. A definition is immutable once installed and
// handed out by shared pointer, so a call reads it with no latch held.

namespace kds::exec {

struct KeptTemplate {
    // **A body statement's parse, kept** (FQ-S3; `parser/kept_parse.hpp`,
    // EA's): the statement's text with each `$name` a `?` hole
    // (`TemplateHoleMarks`), parsed once where the definition is read. A call
    // binds its arguments' values into the holes and its statement parses
    // nothing; `parse` is null where the statement keeps none - the query
    // grammar's forms, a hole the bind's walk does not reach - and it then
    // runs its bound text, as every statement did before. **It holds no
    // catalog state**: names are resolved at every compile, so no DDL on a
    // relation makes it stale (`kept_parse.hpp`), and the definition's own
    // word guards the text it is a parse of.
    //
    // Shared by every core, so immutable but for `core_slots`, whose slots
    // are one core's each (`exec/kept_write.hpp`, `exec/kept_chain.hpp`):
    // **the parse's `kept_chain` slot is never touched for a template's
    // statement**, being one session's.
    struct Statement {
        std::string hole_text;  // what `parse` is a parse of; outlives it
        std::shared_ptr<const parser::KeptParse> parse;
    };

    std::string name;
    catalog::Oid namespace_oid = 0;
    TemplateDef def;
    // One per statement of `def`, or empty where none was asked for.
    std::vector<Statement> statements;
    // **Each parameter's declared type as an expression's typer names it**
    // (GB-S2): what a `CHECK` reads a parameter as. Filled where the
    // definition is read and its body holds a `CHECK`, else empty; an entry
    // that is not concrete is a type no `CHECK` reads (`bool`), refused by
    // name where one does. A function of the definition's text alone, so it
    // holds no catalog state.
    std::vector<SetType> parameter_types;
    // The instance's schema word, read before the row was.
    std::uint64_t schema_word = 0;

    std::size_t kept_parses() const noexcept {
        std::size_t n = 0;
        for (const Statement& statement : statements) n += statement.parse != nullptr ? 1 : 0;
        return n;
    }
};

// A statement's kept parse, from its text with every `$name` a hole
// (`hole_text`), or nullopt: it keeps one where the kept parse's rules do
// **and its holes are the template's, one for one and in order** - a body
// that writes a `?` of its own has more, keeps none and is refused by its
// text as before. The one test, for the table and for registration's GB-R4.
inline std::optional<parser::KeptParse> KeptParseOf(const TemplateStatement& statement,
                                                    const std::string& hole_text) {
    auto parse = parser::KeptParse::Of(hole_text);
    if (!parse.has_value() || parse->holes() != statement.holes.size()) return std::nullopt;
    return parse;
}

// Fills `kept->statements` from `kept->def`, an `INSERT`'s, an `UPDATE`'s
// and a `SELECT`'s parse with a slot for each of `cores` cores
// (`KeptParse::core_slots`).
inline void KeepStatementParses(KeptTemplate* kept, std::size_t cores) {
    const std::vector<TemplateArgument> marks = TemplateHoleMarks(kept->def.names());
    kept->statements.clear();
    kept->statements.resize(kept->def.statements.size());
    for (std::size_t i = 0; i < kept->def.statements.size(); ++i) {
        const TemplateStatement& statement = kept->def.statements[i];
        KeptTemplate::Statement& out = kept->statements[i];
        // A `CHECK` is no statement of the native grammar: it is typed and
        // evaluated at the call (`RunTemplateCheck`).
        if (statement.kind == TemplateStatementKind::kCheck) continue;
        out.hole_text = BindTemplateStatement(statement, marks);
        auto parse = KeptParseOf(statement, out.hole_text);
        if (!parse.has_value()) continue;
        if (statement.kind == TemplateStatementKind::kInsert ||
            statement.kind == TemplateStatementKind::kUpdate ||
            statement.kind == TemplateStatementKind::kSelect) {
            parse->core_slots.resize(cores);
        }
        out.parse = std::make_shared<const parser::KeptParse>(std::move(*parse));
    }
}

class TemplateTable {
public:
    static constexpr std::size_t kPartitions = 16;
    // 1,024 definitions for the instance; a template past its partition's
    // share is read from its row at each call (FQ-Q7).
    static constexpr std::size_t kMaxKeptPerPartition = 64;

    // The definition named `name` (case-insensitively) kept under
    // `schema_word`, or null. An entry kept under another word is dropped.
    std::shared_ptr<const KeptTemplate> Find(std::string_view name, std::uint64_t schema_word) {
        const std::string key = Folded(name);
        Partition& partition = PartitionOf(key);
        std::shared_ptr<const KeptTemplate> dropped;  // freed past the latch: it holds every
                                                      // core's compiled forms
        const LatchGuard hold(&partition.latch);
        const auto it = partition.by_name.find(key);
        if (it == partition.by_name.end()) return nullptr;
        if (it->second->schema_word != schema_word) {
            dropped = std::move(it->second);
            partition.by_name.erase(it);
            return nullptr;
        }
        hits_.fetch_add(1, std::memory_order_relaxed);
        return it->second;
    }

    // What `Find` would serve for `name` under `schema_word`, or null: the
    // view's question, which counts no hit and drops nothing.
    std::shared_ptr<const KeptTemplate> Held(std::string_view name, std::uint64_t schema_word) {
        const std::string key = Folded(name);
        Partition& partition = PartitionOf(key);
        const LatchGuard hold(&partition.latch);
        const auto it = partition.by_name.find(key);
        if (it == partition.by_name.end() || it->second->schema_word != schema_word) return nullptr;
        return it->second;
    }
    bool Holds(std::string_view name, std::uint64_t schema_word) {
        return Held(name, schema_word) != nullptr;
    }

    // Keeps `kept`, over any entry of its name. A full partition first
    // drops what it holds under another word - entries no call can be served
    // again, which would otherwise hold their places until their own names
    // were asked for - and `kept` is not kept where it is still full.
    void Keep(std::shared_ptr<const KeptTemplate> kept) {
        const std::string key = Folded(kept->name);
        Partition& partition = PartitionOf(key);
        std::vector<std::shared_ptr<const KeptTemplate>> dropped;  // freed past the latch
        const LatchGuard hold(&partition.latch);
        if (partition.by_name.size() >= kMaxKeptPerPartition &&
            partition.by_name.find(key) == partition.by_name.end()) {
            std::erase_if(partition.by_name, [&](auto& entry) {
                if (entry.second->schema_word == kept->schema_word) return false;
                dropped.push_back(std::move(entry.second));
                return true;
            });
            if (partition.by_name.size() >= kMaxKeptPerPartition) return;
        }
        partition.by_name[key].swap(kept);  // the entry replaced goes with the parameter
        fills_.fetch_add(1, std::memory_order_relaxed);
    }

    // Drops every definition: the template DDL's own, for a catalog with no
    // instance word to move (a fixture). It reaches this table only: two
    // dispatchers over one word-less catalog, each with a table of its own,
    // are not told of each other's template DDL - a configuration no
    // instance has, since an instance's cores share its words and this
    // table.
    void Clear() {
        for (Partition& partition : partitions_) {
            decltype(partition.by_name) dropped;  // freed past the latch
            const LatchGuard hold(&partition.latch);
            partition.by_name.swap(dropped);
        }
    }

    // Calls served from the table, and definitions installed.
    std::uint64_t hits() const noexcept { return hits_.load(std::memory_order_relaxed); }
    std::uint64_t fills() const noexcept { return fills_.load(std::memory_order_relaxed); }

private:
    struct Partition {
        Latch latch{LatchKind::kPlanTable};
        std::unordered_map<std::string, std::shared_ptr<const KeptTemplate>> by_name;
    };

    static std::string Folded(std::string_view name) {
        std::string out(name);
        for (char& c : out) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return out;
    }
    Partition& PartitionOf(const std::string& key) noexcept {
        return partitions_[std::hash<std::string>{}(key) % kPartitions];
    }

    std::array<Partition, kPartitions> partitions_;
    std::atomic<std::uint64_t> hits_{0};
    std::atomic<std::uint64_t> fills_{0};
};

}  // namespace kds::exec
