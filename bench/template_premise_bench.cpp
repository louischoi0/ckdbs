// What a templated transaction's kept form could remove, priced in-process
// (FQ-S0, `instructions/v3.6.0/workorder-fq-templated-transaction.md` §6).
//
// For each statement kind of FQ's §3.3 table this times, per statement:
//
//   parse     `parser::Parser::Parse` (lex, parse, fingerprint): what a kept
//             parse removes;
//   compile   the compile proper over the parsed statement - `exec::Compile`
//             for a `SELECT`, `exec::CompileWhere` plus `CompileAssignments`
//             for an `UPDATE`, `CompileWhere` for a `DELETE`; the most a kept
//             compiled form could remove. An `INSERT ... VALUES` has no
//             separable compile entry (its row is encoded inside the
//             dispatcher), so its compile is not measured;
//   dispatch  `CommandDispatcher::Dispatch` of the whole autocommit statement
//             - parse, bind, compile, execute, begin and commit - with no
//             log, no clock and no wire: the server's CPU for the statement
//             less the protocol and the log.
//
// Shares are of `dispatch`. Not measured: the wire and the frame (a round
// trip, which is what a `CALL` of several statements removes beside the
// front end), the log's append and sync, the name resolution's read view
// (the compile here passes none), the compile with caches cold (each loop
// runs back to back), and more than one core.
//
// Median of `--repeats` runs of `--iterations` statements each, ns per
// statement, the minimum beside it. A Release build, or the number is
// Debug's (`bench/README.md` rule 1). Literals cycle through 16 values.
//
// Run:
//     cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_BENCH=ON
//     cmake --build build-release -j --target kds_template_premise_bench
//     ./build-release/kds_template_premise_bench [--iterations N] [--repeats K]

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/catalog/well_known.hpp"
#include "kds/exec/step_compiler.hpp"
#include "kds/parser/parser.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"

namespace {

using Clock = std::chrono::steady_clock;
using namespace kds;

struct Options {
    std::size_t iterations = 10000;
    int repeats = 5;
};

Options ParseOptions(int argc, char** argv) {
    Options options;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--iterations" && i + 1 < argc) {
            options.iterations = std::strtoull(argv[++i], nullptr, 10);
        } else if (arg == "--repeats" && i + 1 < argc) {
            options.repeats = std::atoi(argv[++i]);
        }
    }
    return options;
}

struct Sample {
    double median = 0;
    double min = 0;
};

Sample Summarize(std::vector<double> runs) {
    std::sort(runs.begin(), runs.end());
    return {runs[runs.size() / 2], runs.front()};
}

[[noreturn]] void Die(const std::string& what, const std::string& why) {
    std::fprintf(stderr, "%s: %s\n", what.c_str(), why.c_str());
    std::exit(1);
}

class Instance {
public:
    Instance() {
        auto boot = bootstrap::BootstrapDatabase(store_, 1000);
        if (!boot.ok()) Die("bootstrap", boot.status().message());
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            exec::Budget(), /*recorder=*/nullptr, /*replay=*/false,
                            /*access_statistics=*/false, /*cabins=*/nullptr, &*mgr_);
    }
    void Must(const std::string& sql) {
        const std::string out = dispatcher_->Dispatch(sql).response;
        if (out.rfind("ERR", 0) == 0) Die(sql, out);
    }
    catalog::Catalog& catalog() { return boot_->catalog; }

private:
    storage::InMemoryPageStore store_{server::kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<server::CommandDispatcher> dispatcher_;
};

constexpr int kRows = 2000;

void Load(Instance& db, std::size_t delete_rows) {
    db.Must("CREATE TABLE fq_acct (id int64, sym int64, bal int64) BTREE");
    db.Must("CREATE INDEX fq_acct_sym ON fq_acct (sym)");
    for (int i = 1; i <= kRows; ++i) {
        db.Must("INSERT INTO fq_acct VALUES (" + std::to_string(i) + ", " + std::to_string(i) +
                ", " + std::to_string(i * 3) + ")");
    }
    db.Must("CREATE TABLE fq_owner (id int64, acct int64) BTREE");
    for (int i = 1; i <= 200; ++i) {
        db.Must("INSERT INTO fq_owner VALUES (" + std::to_string(i) + ", " +
                std::to_string(i * 7) + ")");
    }
    // The rows the DELETE kind consumes, one a statement, never reused.
    db.Must("CREATE TABLE fq_gone (id int64, v int64) BTREE");
    for (std::size_t i = 1; i <= delete_rows; ++i) {
        db.Must("INSERT INTO fq_gone VALUES (" + std::to_string(i) + ", 1)");
    }
    db.Must("CREATE TABLE fq_log (id int64, src int64, amt int64) BTREE");
}

enum class Kind { kSelect, kUpdate, kDelete, kInsert };

struct Shape {
    const char* name;
    Kind kind;
    const char* table;
    // The text for the i-th statement of the whole run (a DELETE's and an
    // INSERT's key must never repeat; the rest cycle through 16 literals).
    std::string (*text)(std::size_t);
};

int Lit(std::size_t i) { return static_cast<int>((i % 16) * 97 % kRows) + 1; }

struct Result {
    Sample parse;
    std::optional<Sample> compile;
    Sample dispatch;
};

// The compile proper of one parsed statement (an INSERT has none).
void CompileOnce(catalog::Catalog& catalog, const Shape& shape, const parser::Statement& stmt,
                 const catalog::TableAccess* access, const exec::StatementContext& context,
                 std::uint64_t& checksum) {
    switch (shape.kind) {
        case Kind::kSelect: {
            auto chain = exec::Compile(catalog, std::get<parser::SelectStmt>(stmt), nullptr,
                                       nullptr, &context, nullptr);
            if (!chain.ok()) Die(shape.name, chain.status().message());
            checksum += chain.value().steps.size();
            return;
        }
        case Kind::kUpdate: {
            const auto& update = std::get<parser::UpdateStmt>(stmt);
            std::vector<exec::CompiledAssignment> compiled;
            auto status = exec::CompileAssignments(*access, update.assignments, &compiled);
            if (!status.ok()) Die(shape.name, status.message());
            auto where = exec::CompileWhere(catalog, *access, update.table_name, update.where,
                                            nullptr, nullptr, &context);
            if (!where.ok()) Die(shape.name, where.status().message());
            checksum += compiled.size();
            return;
        }
        case Kind::kDelete: {
            const auto& del = std::get<parser::DeleteStmt>(stmt);
            auto where = exec::CompileWhere(catalog, *access, del.table_name, del.where, nullptr,
                                            nullptr, &context);
            if (!where.ok()) Die(shape.name, where.status().message());
            checksum += 1;
            return;
        }
        case Kind::kInsert:
            return;
    }
}

Result Measure(Instance& db, const Shape& shape, const Options& options, std::size_t& serial) {
    const std::size_t n = options.iterations;
    const catalog::TableAccess* access = nullptr;
    {
        auto oid = db.catalog().FindTableOidByName(catalog::kNamespacePublic, shape.table);
        if (!oid.ok()) Die(shape.table, oid.status().message());
        auto ta = db.catalog().InitTableAccess(oid.value());
        if (!ta.ok()) Die(shape.table, ta.status().message());
        access = ta.value();
    }
    const exec::StatementContext context = exec::StatementContextNow();
    std::vector<double> parse_runs;
    std::vector<double> compile_runs;
    std::vector<double> dispatch_runs;
    std::uint64_t checksum = 0;
    const bool compiles = shape.kind != Kind::kInsert;
    for (int r = 0; r < options.repeats; ++r) {
        // Texts made outside the timed loops; each is dispatched once.
        std::vector<std::string> texts;
        texts.reserve(n);
        for (std::size_t i = 0; i < n; ++i) texts.push_back(shape.text(serial + i));
        serial += n;

        auto t0 = Clock::now();
        for (std::size_t i = 0; i < n; ++i) {
            parser::Parser parser(texts[i]);
            auto parsed = parser.Parse();
            if (!parsed.ok()) Die(texts[i], parsed.status().message());
            checksum += parser.fingerprint()->fetch_id & 1;
        }
        auto t1 = Clock::now();
        if (compiles) {
            // Parsed outside the timed span; the parser owns the text views.
            std::vector<std::unique_ptr<parser::Parser>> parsers;
            std::vector<parser::Statement> stmts;
            for (std::size_t i = 0; i < 16 && i < n; ++i) {
                auto parser = std::make_unique<parser::Parser>(texts[i]);
                auto parsed = parser->Parse();
                stmts.push_back(std::move(parsed.value()));
                parsers.push_back(std::move(parser));
            }
            t1 = Clock::now();
            for (std::size_t i = 0; i < n; ++i) {
                CompileOnce(db.catalog(), shape, stmts[i % stmts.size()], access, context,
                            checksum);
            }
        }
        auto t2 = Clock::now();
        for (std::size_t i = 0; i < n; ++i) db.Must(texts[i]);
        auto t3 = Clock::now();
        const double d = static_cast<double>(n);
        parse_runs.push_back(std::chrono::duration<double, std::nano>(t1 - t0).count() / d);
        if (compiles) {
            compile_runs.push_back(std::chrono::duration<double, std::nano>(t2 - t1).count() / d);
        }
        dispatch_runs.push_back(std::chrono::duration<double, std::nano>(t3 - t2).count() / d);
    }
    std::fprintf(stderr, "checksum %llu\n", static_cast<unsigned long long>(checksum));
    Result result{Summarize(parse_runs), std::nullopt, Summarize(dispatch_runs)};
    if (compiles) result.compile = Summarize(compile_runs);
    return result;
}

}  // namespace

int main(int argc, char** argv) {
    const Options options = ParseOptions(argc, argv);
    Instance db;
    Load(db, options.iterations * static_cast<std::size_t>(options.repeats));

    const Shape shapes[] = {
        {"point read", Kind::kSelect, "fq_acct",
         [](std::size_t i) { return "SELECT * FROM fq_acct WHERE id = " + std::to_string(Lit(i)); }},
        {"index read", Kind::kSelect, "fq_acct",
         [](std::size_t i) {
             return "SELECT * FROM fq_acct WHERE sym = " + std::to_string(Lit(i));
         }},
        {"key join", Kind::kSelect, "fq_owner",
         [](std::size_t i) {
             return "SELECT o.id, a.bal FROM fq_owner AS o JOIN fq_acct AS a ON a.id = o.acct "
                    "WHERE o.id = " +
                    std::to_string(Lit(i) % 200 + 1);
         }},
        {"keyed update", Kind::kUpdate, "fq_acct",
         [](std::size_t i) {
             return "UPDATE fq_acct SET bal = bal + 1 WHERE id = " + std::to_string(Lit(i));
         }},
        {"index update", Kind::kUpdate, "fq_acct",
         [](std::size_t i) {
             return "UPDATE fq_acct SET bal = bal - 1 WHERE sym = " + std::to_string(Lit(i));
         }},
        {"keyed delete", Kind::kDelete, "fq_gone",
         [](std::size_t i) { return "DELETE FROM fq_gone WHERE id = " + std::to_string(i + 1); }},
        {"insert values", Kind::kInsert, "fq_log",
         [](std::size_t i) {
             return "INSERT INTO fq_log VALUES (" + std::to_string(i + 1) + ", " +
                    std::to_string(Lit(i)) + ", 100)";
         }},
    };

    std::printf("| kind | parse ns | compile ns | dispatch ns | parse %% | compile %% | "
                "parse+compile %% |\n|---|---|---|---|---|---|---|\n");
    for (const Shape& shape : shapes) {
        std::size_t serial = 0;
        const Result r = Measure(db, shape, options, serial);
        const double p = r.parse.median / r.dispatch.median * 100.0;
        if (r.compile) {
            const double c = r.compile->median / r.dispatch.median * 100.0;
            std::printf("| %s | %.0f (min %.0f) | %.0f (min %.0f) | %.0f (min %.0f) | %.1f | %.1f | "
                        "%.1f |\n",
                        shape.name, r.parse.median, r.parse.min, r.compile->median, r.compile->min,
                        r.dispatch.median, r.dispatch.min, p, c, p + c);
        } else {
            std::printf("| %s | %.0f (min %.0f) | not separable | %.0f (min %.0f) | %.1f | - | - "
                        "|\n",
                        shape.name, r.parse.median, r.parse.min, r.dispatch.median,
                        r.dispatch.min, p);
        }
    }
    return 0;
}
