#include <algorithm>
#include <cctype>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/bootstrap/bootstrap.hpp"
#include "kds/sched/ash_sampler.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/kwp_session.hpp"
#include "kds/stats/cabin_optimizer.hpp"
#include "kds/stats/checkpoint_log.hpp"
#include "kds/stats/refusal_stats.hpp"
#include "kds/stats/relation_stats.hpp"
#include "kds/stats/statement_stats.hpp"
#include "kds/stats/txn_stats.hpp"
#include "kds/stats/wait_event.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/wire/handshake.hpp"
#include "kds/wire/kwp.hpp"
#include "kds/wire/kwp_types.hpp"
#include "kds/wire/row_codec.hpp"
#include "view_text.hpp"

// **The `show_sugar` contract suite** (`instructions/v3.4.0/workorder-bo-sys-statistics-show-sugar.md`
// BO-R2 SV1-SV4, BO-R3 SV5).
//
// Two claims, pinned against the real dispatcher and the real KWP session:
//
//   SV5  a `sys` view answers as an ordinary table does - a typed
//        description and typed rows on KWP, the header-and-rows text on
//        the newline protocol - never one `TEXT` column named `line`;
//   SV2  every `SHOW` spelling answers exactly what the `SELECT` it
//        stands for answers, through both protocols.
//
// The SV2 table is the contract: a `SHOW` target is added by a row here,
// a view and nothing else (SV4).

namespace kds::server {
namespace {

using wire::ClientFrameType;
using wire::ServerFrameType;

// One statement's answer over KWP, kept as the frames' bytes: two answers
// are the same result when these compare equal.
struct KwpAnswer {
    std::vector<std::uint8_t> types;
    std::vector<std::vector<std::byte>> payloads;
    bool operator==(const KwpAnswer&) const = default;
};

class ShowSugarTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, /*now_unix_seconds=*/4000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));
        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr);
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/true, /*cabins=*/nullptr, &*mgr_);
        dispatcher_->set_cabin_optimizer_view(&cabin_controller_, /*executor=*/nullptr);

        wire::HandshakeConfig config;
        config.capabilities = wire::kServerCapabilities;
        config.server_info = "kds-test";
        engine_session_.emplace(txn::IsolationLevel::kReadCommitted);
        kwp_.emplace(*engine_session_, config, wal::DurabilityClass::kRelaxed, &clock_);
        kwp_->set_identity(0x1111, 0x2222);
        std::vector<std::byte> out;
        wire::ClientHello hello;
        hello.client_name = "test";
        (void)kwp_->OnFrame(wire::DecodedFrame{static_cast<std::uint8_t>(ClientFrameType::kHello),
                                               0, wire::EncodeClientHello(hello)},
                            out);

        ASSERT_EQ(Text("CREATE TABLE t (id int64, v int32, name varchar)").substr(0, 7),
                  "CREATED");
        ASSERT_EQ(Text("INSERT INTO t VALUES (10, 'alpha')").substr(0, 8), "INSERTED");
        ASSERT_EQ(Text("CREATE INDEX t_v ON t (v)").substr(0, 7), "CREATED");
        ASSERT_EQ(Text("SELECT v FROM t WHERE id = 1").rfind("ERR", 0), std::string::npos);
    }

    // The newline protocol's reply.
    std::string Text(const std::string& sql) {
        return dispatcher_->Dispatch(sql, &kwp_->session()).response;
    }
    std::string Text(Session& s, const std::string& sql) {
        return dispatcher_->Dispatch(sql, &s).response;
    }

    // One statement through PARSE/BIND/EXECUTE, the frames EXECUTE produced.
    std::vector<wire::DecodedFrame> Kwp(const std::string& sql) {
        (void)Feed(ClientFrameType::kParse, [&] {
            wire::PayloadWriter w;
            w.Str("s");
            w.Text(sql);
            return w.Take();
        }());
        (void)Feed(ClientFrameType::kBind, [&] {
            wire::PayloadWriter w;
            w.Str("p");
            w.Str("s");
            std::vector<std::byte> out = w.Take();
            EXPECT_TRUE(wire::EncodeBindParams({}, out).ok());
            return out;
        }());
        return Feed(ClientFrameType::kExecute, [&] {
            wire::PayloadWriter w;
            w.Str("p");
            w.U32(0);
            return w.Take();
        }());
    }

    KwpAnswer Answer(const std::string& sql) {
        KwpAnswer a;
        for (auto& f : Kwp(sql)) {
            a.types.push_back(f.type);
            a.payloads.push_back(std::move(f.payload));
        }
        return a;
    }

    std::vector<wire::DecodedFrame> Feed(ClientFrameType type, std::vector<std::byte> payload) {
        std::vector<std::byte> out;
        FrameAction action = kwp_->OnFrame(
            wire::DecodedFrame{static_cast<std::uint8_t>(type), 0, std::move(payload)}, out);
        if (action.dispatch) {
            kwp_->session().set_result_sink(action.sink);
            DispatchOutcome outcome = dispatcher_->Dispatch(action.sql, &kwp_->session());
            kwp_->session().set_result_sink(nullptr);
            kwp_->OnStatementComplete(outcome, out);
        }
        wire::FrameDecoder decoder;
        EXPECT_TRUE(decoder.Feed(out).ok());
        std::vector<wire::DecodedFrame> frames;
        while (auto frame = decoder.PopFrame()) frames.push_back(std::move(*frame));
        return frames;
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    std::optional<txn::TransactionManager> mgr_;
    // A controller with nothing managed: `sys.cabin_optimizer` refuses on an
    // instance that runs none, and the SV2 cell needs one that answers.
    stats::CabinOptimizer cabin_controller_{stats::CabinOptimizerConfig{}};
    std::optional<CommandDispatcher> dispatcher_;
    sched::ManualClock clock_{1000};
    std::optional<Session> engine_session_;
    std::optional<KwpSession> kwp_;
};

// ---- SV5: a view is an ordinary table ------------------------------------

TEST_F(ShowSugarTest, AViewAnswersKwpWithATypedDescriptionAndTypedRows) {
    auto frames = Kwp("SELECT oid, name FROM sys.tables WHERE name = 't'");
    ASSERT_EQ(frames.size(), 3u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    ASSERT_EQ(desc.value().size(), 2u) << "one field per projected column, not one `line`";
    EXPECT_EQ(desc.value()[0].name, "oid");
    EXPECT_EQ(desc.value()[0].type_oid, catalog::kTypeValUint64);
    EXPECT_EQ(desc.value()[0].flags & wire::kFieldFlagKeystone, 0)
        << "a view has no Keystone column";
    EXPECT_EQ(desc.value()[1].name, "name");
    EXPECT_EQ(desc.value()[1].type_oid, catalog::kTypeValVarchar);

    ASSERT_EQ(frames[1].type, static_cast<std::uint8_t>(ServerFrameType::kRowBatch));
    auto rows = wire::DecodeRowBatch(frames[1].payload, 2);
    ASSERT_TRUE(rows.ok()) << rows.status().message();
    ASSERT_EQ(rows.value().size(), 1u);
    ASSERT_EQ(rows.value()[0][0].bytes.size(), 8u) << "a uint64, in its eight bytes";
    std::uint64_t oid = 0;
    for (std::size_t b = 0; b < 8; ++b) {
        oid |= std::uint64_t{std::to_integer<std::uint8_t>(rows.value()[0][0].bytes[b])} << (8 * b);
    }
    EXPECT_EQ("oid\\n" + std::to_string(oid), Text("SELECT oid FROM sys.tables WHERE name = 't'"))
        << "the value the text protocol prints";
    const auto& name = rows.value()[0][1].bytes;
    EXPECT_EQ(std::string(reinterpret_cast<const char*>(name.data()), name.size()), "t");

    wire::PayloadReader r(frames[2].payload);
    auto tag = r.Text();
    ASSERT_TRUE(tag.has_value() && tag->has_value());
    EXPECT_EQ(**tag, "SELECT");
    EXPECT_EQ(*r.U64(), 1u);
}

TEST_F(ShowSugarTest, AnEmptyViewAnswerIsADescriptionAndACompletionOfZero) {
    auto frames = Kwp("SELECT * FROM sys.tables WHERE name = 'nothing'");
    ASSERT_EQ(frames.size(), 2u);
    EXPECT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    EXPECT_EQ(frames[1].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
}

TEST_F(ShowSugarTest, TheNewlineProtocolPrintsAViewAsItPrintsARelation) {
    EXPECT_EQ(Text("SELECT name, clustered_type FROM sys.tables WHERE name = 't'"),
              "name,clustered_type\\nt,BTREE");
    EXPECT_EQ(Text("SELECT name FROM t"), "name\\nalpha");
}

TEST_F(ShowSugarTest, AViewIsOrderedByItsDeclaredTypes) {
    ASSERT_EQ(Text("CREATE TABLE zb (id int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(Text("CREATE TABLE za (id int64)").substr(0, 7), "CREATED");
    // `public` alone (namespace 1): the catalog's own relations are rows too.
    const std::string user = "SELECT name FROM sys.tables WHERE namespace_oid = 1 ";
    EXPECT_EQ(Text(user + "ORDER BY name"), "name\\nt\\nza\\nzb");
    EXPECT_EQ(Text(user + "ORDER BY name DESC LIMIT 2"), "name\\nzb\\nza");
    // By a uint64: the oids ascend in creation order, which is not the names'.
    EXPECT_EQ(Text(user + "ORDER BY oid"), "name\\nt\\nzb\\nza");
    EXPECT_EQ(Text(user + "ORDER BY oid DESC"), "name\\nza\\nzb\\nt");
    // Two keys, ties on the first broken by the second. User relations
    // only (oids from 4000): a catalog relation with column rows -
    // `sys.transitions` - would sort among them.
    EXPECT_EQ(Text("SELECT rel_name, pos FROM sys.columns WHERE rel_id >= 4000 "
                   "ORDER BY rel_name DESC, pos DESC"),
              "rel_name,pos\\nzb,0\\nza,0\\nt,2\\nt,1\\nt,0");
    // An unknown key is `InvalidArgument` (no code token) at its byte.
    const std::string sql = "SELECT name FROM sys.tables ORDER BY nope";
    EXPECT_EQ(Text(sql), "ERR view sys.tables has no column 'nope' (byte " +
                             std::to_string(sql.find("nope")) + ")");
}

TEST_F(ShowSugarTest, ASchemaObjectViewReadsUnderTheSessionsView) {
    // BO-Q2 (a) `[quiet-wrong]`: `SHOW TABLES` filters (DT4), so its
    // `SELECT` must, or the two spellings disagree on what exists.
    Session other(txn::IsolationLevel::kReadCommitted);
    ASSERT_EQ(Text(other, "BEGIN").substr(0, 5), "BEGIN");
    ASSERT_EQ(Text(other, "CREATE TABLE hidden (id int64, v int64)").substr(0, 7), "CREATED");
    for (const char* sql : {"SELECT name FROM sys.tables", "SELECT name FROM sys.objects",
                            "SELECT rel_name FROM sys.columns"}) {
        EXPECT_EQ(Text(sql).find("hidden"), std::string::npos) << "leaked through: " << sql;
    }
    EXPECT_NE(Text(other, "SELECT name FROM sys.tables").find("hidden"), std::string::npos)
        << "the creator sees its own relation";
    EXPECT_NE(Text(other, "SELECT rel_name FROM sys.columns").find("hidden"), std::string::npos);
    ASSERT_EQ(Text(other, "ROLLBACK").substr(0, 8), "ROLLBACK");
    // DT3c's hole: a read taken while the DDL was open must not leave the
    // rolled-back relation in the catalog's cache.
    EXPECT_EQ(Text("SELECT name FROM sys.tables").find("hidden"), std::string::npos);
}

// ---- SV2: every `SHOW` is its `SELECT` -----------------------------------

struct Spelling {
    const char* show;
    const char* select;
};

// BO-S2 turns these green one at a time, deleting each handler as it does.
constexpr Spelling kSpellings[] = {
    {"SHOW TABLES", "SELECT * FROM sys.tables"},
    {"SHOW NAMESPACES", "SELECT * FROM sys.namespaces"},
    {"SHOW PATTERNS", "SELECT * FROM sys.patterns"},
    {"SHOW ACCESS", "SELECT * FROM sys.access_stats"},
    {"SHOW BUDGET",
     "SELECT oid, namespace, name, next_id, ids_issued, ids_remaining, budget_used_ppm, "
     "budget_warning, "
     "budget_exhausted FROM sys.relation_stats"},
    {"SHOW CABINS", "SELECT * FROM sys.cabins"},
    {"SHOW INDEXES", "SELECT * FROM sys.indexes"},
    {"SHOW FKEYS", "SELECT * FROM sys.fkeys"},
    {"SHOW ASSERTIONS", "SELECT * FROM sys.assertions"},
    {"SHOW TRANSITIONS", "SELECT * FROM sys.transitions"},
    {"SHOW CABIN_OPTIMIZER", "SELECT * FROM sys.cabin_optimizer"},
    {"SHOW PAGE 4",
     "SELECT page_id, page_type, page_lsn, level, min_key, nr_slots, lower, upper, free_space, "
     "next_page_id, slot, offset, length, dead, sep_key, child FROM sys.page_slots "
     "WHERE page_id = 4"},
    {"SHOW PAGE 4 VALUES", "SELECT * FROM sys.page_slots WHERE page_id = 4"},
    {"DESCRIBE t", "SELECT * FROM sys.columns WHERE rel_name = 't'"},
};

class ShowSugarSpellingTest : public ShowSugarTest,
                              public ::testing::WithParamInterface<Spelling> {};

TEST_P(ShowSugarSpellingTest, TheShowAnswersWhatItsSelectAnswers) {
    const Spelling& s = GetParam();
    const std::string selected = Text(s.select);
    ASSERT_EQ(selected.rfind("ERR", 0), std::string::npos) << s.select << ": " << selected;
    EXPECT_EQ(Text(s.show), selected) << s.show;
    const KwpAnswer shown = Answer(s.show);
    EXPECT_EQ(shown, Answer(s.select)) << s.show;
    ASSERT_FALSE(shown.types.empty()) << s.show;
    EXPECT_EQ(shown.types.front(), static_cast<std::uint8_t>(ServerFrameType::kRowDesc))
        << s.show << " answers a result set";
}

INSTANTIATE_TEST_SUITE_P(Targets, ShowSugarSpellingTest, ::testing::ValuesIn(kSpellings),
                         [](const ::testing::TestParamInfo<Spelling>& info) {
                             std::string name;
                             for (const char* c = info.param.show; *c != '\0'; ++c) {
                                 if (std::isalnum(static_cast<unsigned char>(*c)) != 0) name += *c;
                             }
                             return name;
                         });

TEST_F(ShowSugarTest, ShowMetaIsTheMetaViewsFieldsWhoseValuesMove) {
    // `sys.meta`'s values are live counters, so two statements in a row
    // read different numbers; the contract is the shape and the fields.
    const auto show = Kwp("SHOW META");
    const auto select = Kwp("SELECT * FROM sys.meta");
    ASSERT_GE(select.size(), 3u);
    ASSERT_EQ(show.size(), select.size());
    EXPECT_EQ(show[0].payload, select[0].payload) << "the same description";
    auto desc = wire::DecodeRowDescription(select[0].payload);
    ASSERT_TRUE(desc.ok());
    ASSERT_EQ(desc.value().size(), 3u);
    EXPECT_EQ(desc.value()[0].name, "section");
    EXPECT_EQ(desc.value()[1].name, "field");
    EXPECT_EQ(desc.value()[2].name, "value");
    const auto fields = [](const std::vector<wire::DecodedFrame>& frames) {
        std::vector<std::vector<std::byte>> out;
        for (std::size_t i = 1; i + 1 < frames.size(); ++i) {
            auto rows = wire::DecodeRowBatch(frames[i].payload, 3);
            EXPECT_TRUE(rows.ok());
            for (auto& row : rows.value()) {
                out.emplace_back(row[0].bytes.begin(), row[0].bytes.end());
                out.emplace_back(row[1].bytes.begin(), row[1].bytes.end());
            }
        }
        return out;
    };
    EXPECT_EQ(fields(show), fields(select));
    // A field is filed under the block that prints it.
    EXPECT_EQ(Text("SELECT section, field FROM sys.meta WHERE field = 'version'"),
              "section,field\\nvolume,version");
    EXPECT_EQ(Text("SELECT section FROM sys.meta WHERE field = 'pool_budget'"),
              "section\\npool");
}

TEST_F(ShowSugarTest, ASurfaceTheInstanceDoesNotRunIsRefusedTheSameByBothSpellings) {
    // SV2's refusal half: with no controller the view reports the surface
    // absent rather than an empty table, and the `SHOW` says it in the same
    // words.
    // Each names the byte of the view in the statement it was sent: the
    // `SHOW`'s target word, the `SELECT`'s relation.
    dispatcher_->set_cabin_optimizer_view(nullptr, nullptr);
    const std::string refusal =
        "ERR sys.cabin_optimizer has nothing to report: this instance runs no cabin optimizer";
    EXPECT_EQ(Text("SELECT * FROM sys.cabin_optimizer"), refusal + " (byte 14)");
    EXPECT_EQ(Text("SHOW CABIN_OPTIMIZER"), refusal + " (byte 5)");
}

TEST_F(ShowSugarTest, AQualifiedNameDescribesTheRelationItNames) {
    // The key's literal is `ns.t` and the rows' `rel_name` is `t`: the
    // builder resolves the qualified name, and the conjunct must not then
    // filter every row it read away - a relation answered with no columns.
    ASSERT_EQ(Text("CREATE NAMESPACE ns").substr(0, 7), "CREATED");
    ASSERT_EQ(Text("CREATE TABLE ns.q (id int64, w int32)").substr(0, 7), "CREATED");
    const std::string described = Text("DESCRIBE ns.q");
    ASSERT_EQ(Text("USE ns"), "USE namespace=ns");  // a bare `q` is `ns.q` (NS5)
    EXPECT_EQ(described, Text("DESCRIBE q"));
    EXPECT_EQ(described, Text("SELECT * FROM sys.columns WHERE rel_name = 'ns.q'"));
    EXPECT_NE(described.find("\\n"), std::string::npos) << "no rows: " << described;
    // A wrong qualifier is still refused, not answered with no rows.
    EXPECT_EQ(Text("DESCRIBE public.q").rfind("ERR", 0), 0u);
}

TEST_F(ShowSugarTest, ARefusalWithNoArgumentNamesTheStatementsEnd) {
    // `DESCRIBE` and a bare `SHOW` have no token to point at; the byte is
    // the end of the statement, never an address outside it.
    EXPECT_NE(Text("DESCRIBE").find("(byte 8)"), std::string::npos) << Text("DESCRIBE");
    EXPECT_NE(Text("DESC").find("(byte 4)"), std::string::npos) << Text("DESC");
    EXPECT_NE(Text("SHOW").find("(byte 4)"), std::string::npos) << Text("SHOW");
    EXPECT_NE(Text("DESC a b").find("(byte 7)"), std::string::npos) << Text("DESC a b");
    // An unknown name is refused at the name's byte.
    EXPECT_NE(Text("DESCRIBE nope").find("(byte 9)"), std::string::npos) << Text("DESCRIBE nope");
    // `DESCRIBE` is a statement of its own, not a `SHOW` target.
    EXPECT_EQ(Text("SHOW DESCRIBE t").rfind("ERR", 0), 0u) << Text("SHOW DESCRIBE t");
}

// ---- BO-S5: `sys.statement_stats` ----------------------------------------

TEST_F(ShowSugarTest, OneShapeIsOneRowWhateverItsLiterals) {
    stats::StatementStats::ResetForTest();
    ASSERT_EQ(Text("SELECT v FROM t WHERE id = 1").rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(Text("SELECT v FROM t WHERE id = 2").rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(Text("SELECT v FROM t WHERE id = 3").rfind("ERR", 0), std::string::npos);
    // A refusal is a call too: the shape parses, the relation does not exist.
    ASSERT_EQ(Text("SELECT v FROM nope WHERE id = 1").rfind("ERR", 0), 0u);

    const auto fetch = parser::FingerprintOf("SELECT v FROM t WHERE id = 1");
    ASSERT_TRUE(fetch.has_value());
    const std::string reply = Text(
        "SELECT fetch_id, calls, refused, shape_text FROM sys.statement_stats WHERE kind = "
        "'SELECT'");
    const auto shown = testing_view::ReadViewText(reply);
    const std::string id = std::to_string(fetch->fetch_id);
    EXPECT_EQ(shown.Find("fetch_id", id, "calls"), "3") << reply;
    EXPECT_EQ(shown.Find("fetch_id", id, "refused"), "0") << reply;
    EXPECT_EQ(shown.Find("fetch_id", id, "shape_text"), "SELECT v FROM t WHERE id = 1")
        << "the first statement of the shape: " << reply;
    // The refused one is a shape of its own (another relation), refused once.
    const std::vector<std::string> refused = shown.Column("refused");
    EXPECT_NE(std::find(refused.begin(), refused.end(), "1"), refused.end()) << reply;
}

TEST_F(ShowSugarTest, AKindWithNoFingerprintIsOneRowAtFetchIdZero) {
    stats::StatementStats::ResetForTest();
    // Two statements of a kind that has no fingerprint, each refused: no
    // index carries either name.
    ASSERT_EQ(Text("PURGE INDEX nosuch_a").rfind("ERR", 0), 0u);
    ASSERT_EQ(Text("PURGE INDEX nosuch_b").rfind("ERR", 0), 0u);
    ASSERT_EQ(Text("FLIBBERTIGIBBET EVERYTHING").rfind("ERR", 0), 0u);
    ASSERT_EQ(Text("INSERT INTO t VALUES (20, 'beta')").rfind("INSERTED", 0), 0u);

    const std::string reply =
        Text("SELECT kind, fetch_id, calls, refused FROM sys.statement_stats ORDER BY kind");
    const auto shown = testing_view::ReadViewText(reply);
    EXPECT_EQ(shown.Column("kind"), (std::vector<std::string>{"INSERT", "OTHER", "PURGE"}))
        << reply;
    EXPECT_EQ(shown.Find("kind", "PURGE", "fetch_id"), "0") << reply;
    EXPECT_EQ(shown.Find("kind", "PURGE", "calls"), "2") << reply;
    EXPECT_EQ(shown.Find("kind", "OTHER", "refused"), "1") << reply;
    // An INSERT carries its fingerprint, taken from the parse it ran.
    EXPECT_EQ(shown.Find("kind", "INSERT", "fetch_id"),
              std::to_string(parser::FingerprintOf("INSERT INTO t VALUES (20, 'beta')")->fetch_id))
        << reply;
    EXPECT_EQ(testing_view::MetaField(Text("SHOW META"), "statement_stats_dropped"), "0");
}

TEST_F(ShowSugarTest, TwoDeletesOfOneShapeAreOneRowApartFromTheirSelectTwins) {
    // DF-Q11 (a): a DELETE is keyed by its shape, taken from the parse it ran.
    stats::StatementStats::ResetForTest();
    ASSERT_EQ(Text("DELETE FROM t WHERE id = 1"), "DELETED 1");
    ASSERT_EQ(Text("DELETE FROM t WHERE id = 99"), "DELETED 0");
    ASSERT_EQ(Text("SELECT * FROM t WHERE id = 1").rfind("ERR", 0), std::string::npos);

    const std::string reply =
        Text("SELECT kind, fetch_id, calls FROM sys.statement_stats ORDER BY kind");
    const auto shown = testing_view::ReadViewText(reply);
    EXPECT_EQ(shown.Column("kind"), (std::vector<std::string>{"DELETE", "SELECT"})) << reply;
    EXPECT_EQ(shown.Find("kind", "DELETE", "calls"), "2") << reply;
    EXPECT_EQ(shown.Find("kind", "DELETE", "fetch_id"),
              std::to_string(parser::FingerprintOf("DELETE FROM t WHERE id = 1")->fetch_id))
        << reply;
    EXPECT_NE(shown.Find("kind", "DELETE", "fetch_id"), shown.Find("kind", "SELECT", "fetch_id"))
        << reply;
}

TEST_F(ShowSugarTest, AnUpdateWithASubqueryIsKeyedByItsOwnShape) {
    // The SET value's subquery runs through the SELECT path inside the
    // UPDATE; its fingerprint must not become the UPDATE's key.
    stats::StatementStats::ResetForTest();
    const std::string update = "UPDATE t SET v = (SELECT v FROM t WHERE id = 1) WHERE id = 1";
    ASSERT_EQ(Text(update).rfind("ERR", 0), std::string::npos) << Text(update);

    const std::string reply =
        Text("SELECT kind, fetch_id FROM sys.statement_stats WHERE kind = 'UPDATE'");
    const auto shown = testing_view::ReadViewText(reply);
    EXPECT_EQ(shown.Column("fetch_id"),
              std::vector<std::string>{std::to_string(parser::FingerprintOf(update)->fetch_id)})
        << reply;
}

// ---- DF-S1: what a statement shape costs -------------------------------------
//
// `instructions/v3.4.0/workorder-df-statistics-coverage.md` §2 part A. The
// fixture's dispatcher has no clock, so every elapsed time here is 0; the
// timed cells install a wait clock of their own.

TEST_F(ShowSugarTest, AShapesRowsAreWhatItAnsweredOrAffected) {
    stats::StatementStats::ResetForTest();
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (300, 1, 'a'), (301, 2, 'b'), "
                   "(302, 3, 'c')")
                  .rfind("INSERTED", 0),
              0u);
    ASSERT_EQ(Text("SELECT id FROM t WHERE id >= 300"), "id\\n300\\n301\\n302");
    ASSERT_EQ(Text("SELECT id FROM t WHERE id >= 301"), "id\\n301\\n302");
    ASSERT_EQ(Text("UPDATE t SET v = v + 1 WHERE id >= 301"), "UPDATED 2");
    ASSERT_EQ(Text("DELETE FROM t WHERE id = 302"), "DELETED 1");
    // A fold answers its groups, a sorted statement what its quota let out,
    // a view its rows: each through the one sink.
    ASSERT_EQ(Text("SELECT count(*) FROM t WHERE id > 299"), "count(*)\\n2");
    ASSERT_EQ(Text("SELECT id FROM t WHERE id >= 300 ORDER BY v DESC LIMIT 1"), "id\\n301");
    ASSERT_EQ(Text("SELECT name FROM sys.tables WHERE name = 't'"), "name\\nt");

    const auto shown = testing_view::ReadViewText(
        Text("SELECT kind, rows, shape_text FROM sys.statement_stats"));
    const auto rows_of = [&](std::string_view text) {
        return shown.Find("shape_text", text, "rows");
    };
    EXPECT_EQ(shown.Find("kind", "INSERT", "rows"), "3");
    EXPECT_EQ(rows_of("SELECT id FROM t WHERE id >= 300"), "5") << "two calls of one shape";
    EXPECT_EQ(shown.Find("kind", "UPDATE", "rows"), "2");
    EXPECT_EQ(shown.Find("kind", "DELETE", "rows"), "1");
    EXPECT_EQ(rows_of("SELECT count(*) FROM t WHERE id > 299"), "1");
    EXPECT_EQ(rows_of("SELECT id FROM t WHERE id >= 300 ORDER BY v DESC LIMIT 1"), "1");
    EXPECT_EQ(rows_of("SELECT name FROM sys.tables WHERE name = 't'"), "1");
}

TEST_F(ShowSugarTest, WhatAChainExaminedIsItsOwnShapesAndNullWhereNoChainRan) {
    // ANALYZE runs the statement and prints what its chain counted; the
    // shape's sums are those numbers once per call (DF-S1).
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (300, 1, 'a'), (301, 2, 'b')")
                  .rfind("INSERTED", 0),
              0u);
    const std::string select = "SELECT name FROM t WHERE v >= 1";
    const std::string plan = Text("ANALYZE " + select);
    const auto counter = [&](std::string_view key) {
        const std::size_t at = plan.find(key);
        EXPECT_NE(at, std::string::npos) << plan;
        return std::stoull(plan.substr(at + key.size()));
    };
    const std::uint64_t examined = counter(" examined=");
    const std::uint64_t pages = counter(" pages=");
    ASSERT_GT(examined, 0u) << plan;

    stats::StatementStats::ResetForTest();
    ASSERT_EQ(Text(select).rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(Text(select).rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(Text("ANALYZE " + select).rfind("ERR", 0), std::string::npos);
    // `fetch_id` leaves the select list out, so the fold has a WHERE of its
    // own to be a shape of its own.
    ASSERT_EQ(Text("SELECT count(*) FROM t WHERE v > 0").rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (303, 1, 'd')").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Text("UPDATE t SET v = 5 WHERE id = 303"), "UPDATED 1");
    ASSERT_EQ(Text("SELECT name FROM sys.tables").rfind("ERR", 0), std::string::npos);
    // A refused call ran no chain to its end: it adds nothing.
    ASSERT_EQ(Text("SELECT name FROM nope WHERE v >= 1").rfind("ERR", 0), 0u);

    const auto shown = testing_view::ReadViewText(Text(
        "SELECT kind, rows_examined, pages, compile_us, shape_text FROM sys.statement_stats"));
    const auto find = [&](std::string_view text, std::string_view column) {
        return shown.Find("shape_text", text, column);
    };
    EXPECT_EQ(find(select, "rows_examined"), std::to_string(2 * examined));
    EXPECT_EQ(find(select, "pages"), std::to_string(2 * pages));
    // An ANALYZE is its own kind under the shape it names; its run is real.
    EXPECT_EQ(shown.Find("kind", "ANALYZE", "rows_examined"), std::to_string(examined));
    // A fold's chain counts as a walk's does.
    EXPECT_NE(find("SELECT count(*) FROM t WHERE v > 0", "rows_examined"), "NULL");
    // Nothing of its own counted for an INSERT or a view's rows: NULL, never
    // 0 (DF-R7). An UPDATE's row walk counts since FE-S1 (KG-217).
    EXPECT_EQ(shown.Find("kind", "INSERT", "rows_examined"), "NULL");
    EXPECT_EQ(shown.Find("kind", "INSERT", "pages"), "NULL");
    EXPECT_NE(shown.Find("kind", "UPDATE", "rows_examined"), "NULL");
    EXPECT_EQ(find("SELECT name FROM sys.tables", "rows_examined"), "NULL");
    EXPECT_EQ(find("SELECT name FROM nope WHERE v >= 1", "rows_examined"), "NULL");
    // `compile_us` is set by the statements that compile a chain of their
    // own - 0 on this clockless dispatcher - and NULL for the rest.
    EXPECT_EQ(find(select, "compile_us"), "0");
    EXPECT_EQ(shown.Find("kind", "UPDATE", "compile_us"), "0");
    EXPECT_EQ(shown.Find("kind", "INSERT", "compile_us"), "NULL");
    EXPECT_EQ(find("SELECT name FROM sys.tables", "compile_us"), "NULL");
}

TEST_F(ShowSugarTest, AnUpdatesSubqueryAddsNothingToTheUpdatesExaminedCount) {
    // The SET subquery runs a chain through the SELECT path; its counters
    // are no row's (DF-S0's census, §7 item 2), and its compile is not the
    // UPDATE's: the UPDATE's count is its own walk's one row (FE-S1).
    stats::StatementStats::ResetForTest();
    ASSERT_EQ(Text("UPDATE t SET v = (SELECT v FROM t WHERE id = 1) WHERE id = 1"), "UPDATED 1");
    const auto shown = testing_view::ReadViewText(
        Text("SELECT kind, rows, rows_examined, compile_us FROM sys.statement_stats"));
    EXPECT_EQ(shown.Column("kind"), std::vector<std::string>{"UPDATE"});
    EXPECT_EQ(shown.Find("kind", "UPDATE", "rows"), "1");
    EXPECT_EQ(shown.Find("kind", "UPDATE", "rows_examined"), "1");
    EXPECT_EQ(shown.Find("kind", "UPDATE", "compile_us"), "0");
}

TEST_F(ShowSugarTest, AnInsertsConflictArmIsNotTheInsertsCompile) {
    // `ON CONFLICT DO UPDATE` compiles its arm's WHERE once a conflicting
    // row, inside a statement that compiles no chain of its own: the INSERT
    // shape keeps a NULL `compile_us`.
    stats::StatementStats::ResetForTest();
    const std::string upsert =
        "INSERT INTO t (id, v, name) VALUES (400, 1, 'a'), (1, 2, 'b') "
        "ON CONFLICT (id) DO UPDATE SET v = 9";
    ASSERT_EQ(Text(upsert).rfind("ERR", 0), std::string::npos) << Text(upsert);
    const auto shown = testing_view::ReadViewText(
        Text("SELECT kind, compile_us, rows_examined FROM sys.statement_stats"));
    EXPECT_EQ(shown.Column("kind"), std::vector<std::string>{"INSERT"});
    EXPECT_EQ(shown.Find("kind", "INSERT", "compile_us"), "NULL");
    EXPECT_EQ(shown.Find("kind", "INSERT", "rows_examined"), "NULL");
}

TEST_F(ShowSugarTest, AReturningWritesRowsAreCountedOnce) {
    // The rows went out through the sink and are the write's count too:
    // `rows` is the count, not the two added.
    stats::StatementStats::ResetForTest();
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (410, 1, 'a'), (411, 2, 'b') RETURNING id")
                  .rfind("ERR", 0),
              std::string::npos);
    ASSERT_EQ(Text("UPDATE t SET v = 3 WHERE id >= 410 RETURNING v").rfind("ERR", 0),
              std::string::npos);
    const auto shown =
        testing_view::ReadViewText(Text("SELECT kind, rows FROM sys.statement_stats"));
    EXPECT_EQ(shown.Find("kind", "INSERT", "rows"), "2");
    EXPECT_EQ(shown.Find("kind", "UPDATE", "rows"), "2");
}

TEST_F(ShowSugarTest, EachSplitColumnIsItsOwnWaitClassAndOtherIsTheRest) {
    // The view's mapping, pinned with a value of its own in every class: a
    // swapped column, a class left out of `other_us` or one counted twice
    // reads as another number here.
    stats::StatementStats::ResetForTest();
    const auto cls = [](stats::WaitClass c) { return static_cast<std::size_t>(c); };
    sched::SessionCostSample delta;
    delta.on_cpu_ns = 1'000'000;
    delta.class_ns[cls(stats::WaitClass::kScheduler)] = 2'000'000;
    delta.class_ns[cls(stats::WaitClass::kCommit)] = 3'000'000;
    delta.class_ns[cls(stats::WaitClass::kUserIo)] = 4'000'000;
    delta.class_ns[cls(stats::WaitClass::kNetwork)] = 5'000'000;
    delta.class_ns[cls(stats::WaitClass::kApplication)] = 6'000'000;
    // Everything else of DB time is `other_us`; idle is no DB time and no column.
    delta.class_ns[cls(stats::WaitClass::kSystemIo)] = 10'000'000;
    delta.class_ns[cls(stats::WaitClass::kCrossCore)] = 20'000'000;
    delta.class_ns[cls(stats::WaitClass::kResource)] = 40'000'000;
    delta.class_ns[cls(stats::WaitClass::kConcurrency)] = 80'000'000;
    delta.class_ns[cls(stats::WaitClass::kIdle)] = 900'000'000;
    delta.page_reads = 11;
    delta.log_bytes = 12;
    delta.log_records = 13;
    stats::StatementCost cost;
    cost.timed = delta;
    stats::StatementStats::Record(0, 77, "SYNC", false, 1, 1, {}, {}, cost);

    const auto shown = testing_view::ReadViewText(
        Text("SELECT fetch_id, timed_calls, cpu_us, sched_us, commit_us, io_us, net_us, app_us, "
             "other_us, page_reads, log_bytes, log_records FROM sys.statement_stats "
             "WHERE fetch_id = 77"));
    const auto column = [&](std::string_view name) { return shown.Find("fetch_id", "77", name); };
    EXPECT_EQ(column("timed_calls"), "1");
    EXPECT_EQ(column("cpu_us"), "1000");
    EXPECT_EQ(column("sched_us"), "2000");
    EXPECT_EQ(column("commit_us"), "3000");
    EXPECT_EQ(column("io_us"), "4000");
    EXPECT_EQ(column("net_us"), "5000");
    EXPECT_EQ(column("app_us"), "6000");
    EXPECT_EQ(column("other_us"), "150000");
    EXPECT_EQ(column("page_reads"), "11");
    EXPECT_EQ(column("log_bytes"), "12");
    EXPECT_EQ(column("log_records"), "13");
}

TEST_F(ShowSugarTest, ARefusedCallIsAConflictOnlyWhenItsCodeIsTxnConflict) {
    stats::StatementStats::ResetForTest();
    stats::RefusalStats::ResetForTest();
    // A second session's write of a row an open transaction wrote: the
    // synchronous path cannot wait, so it answers the conflict.
    Session other(txn::IsolationLevel::kReadCommitted);
    ASSERT_EQ(Text("BEGIN").rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(Text("UPDATE t SET v = 7 WHERE id = 1"), "UPDATED 1");
    const std::string lost = Text(other, "UPDATE t SET v = 8 WHERE id = 1");
    ASSERT_EQ(lost.rfind("ERR TXN_CONFLICT", 0), 0u) << lost;
    ASSERT_EQ(Text("COMMIT").rfind("ERR", 0), std::string::npos);
    // A refusal that is no conflict: a key already bound.
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (1, 1, 'dup')").rfind("ERR", 0), 0u);
    ASSERT_EQ(Text("FLIBBERTIGIBBET EVERYTHING").rfind("ERR", 0), 0u);

    const auto shown = testing_view::ReadViewText(
        Text("SELECT kind, calls, refused, conflicts FROM sys.statement_stats"));
    EXPECT_EQ(shown.Find("kind", "UPDATE", "calls"), "2");
    EXPECT_EQ(shown.Find("kind", "UPDATE", "refused"), "1");
    EXPECT_EQ(shown.Find("kind", "UPDATE", "conflicts"), "1");
    EXPECT_EQ(shown.Find("kind", "INSERT", "refused"), "1");
    EXPECT_EQ(shown.Find("kind", "INSERT", "conflicts"), "0");
    EXPECT_EQ(shown.Find("kind", "OTHER", "conflicts"), "0");

    // `sys.refusal_stats`: one row a code this core refused with, named as
    // the wire's registry names it.
    const auto codes = testing_view::ReadViewText(
        Text("SELECT core, code, count FROM sys.refusal_stats ORDER BY code"));
    EXPECT_EQ(codes.Column("code"),
              (std::vector<std::string>{"ALREADY_EXISTS", "INVALID_ARGUMENT", "TXN_CONFLICT"}));
    EXPECT_EQ(codes.Column("count"), (std::vector<std::string>{"1", "1", "1"}));
    EXPECT_EQ(codes.Find("code", "TXN_CONFLICT", "core"), "0");
    // A statement that answered is in no row.
    ASSERT_EQ(Text("SELECT v FROM t WHERE id = 1").rfind("ERR", 0), std::string::npos);
    EXPECT_EQ(testing_view::ReadViewText(Text("SELECT count FROM sys.refusal_stats")).rows.size(),
              3u);
}

TEST_F(ShowSugarTest, AShapesHistogramSumsToItsCalls) {
    stats::StatementStats::ResetForTest();
    for (int id : {1, 2, 3, 4}) {
        ASSERT_EQ(Text("SELECT v FROM t WHERE id = " + std::to_string(id)).rfind("ERR", 0),
                  std::string::npos);
    }
    ASSERT_EQ(Text("DELETE FROM t WHERE id = 99"), "DELETED 0");
    const auto hist = testing_view::ReadViewText(
        Text("SELECT fetch_id, kind, bucket, lo_us, count FROM sys.statement_histogram "
             "ORDER BY kind"));
    // No clock: every call took 0 us, bucket 0, whose lower bound is 0.
    EXPECT_EQ(hist.Column("kind"), (std::vector<std::string>{"DELETE", "SELECT"}))
        << "one row per shape and non-empty bucket";
    EXPECT_EQ(hist.Find("kind", "SELECT", "bucket"), "0");
    EXPECT_EQ(hist.Find("kind", "SELECT", "lo_us"), "0");
    EXPECT_EQ(hist.Find("kind", "SELECT", "count"), "4");
    EXPECT_EQ(hist.Find("kind", "SELECT", "fetch_id"),
              std::to_string(parser::FingerprintOf("SELECT v FROM t WHERE id = 1")->fetch_id));
    EXPECT_EQ(hist.Find("kind", "DELETE", "count"), "1");
}

TEST_F(ShowSugarTest, AStatementOutsideATaskOfItsSessionLeavesTheSplitNull) {
    // DF-R7: nothing books this run's time or log to the session, so the
    // split is NULL and the call is in no `timed_calls`.
    stats::StatementStats::ResetForTest();
    ASSERT_EQ(Text("SELECT v FROM t WHERE id = 1").rfind("ERR", 0), std::string::npos);
    const auto shown = testing_view::ReadViewText(
        Text("SELECT kind, timed_calls, cpu_us, sched_us, commit_us, io_us, net_us, app_us, "
             "other_us, page_reads, log_bytes, log_records FROM sys.statement_stats"));
    EXPECT_EQ(shown.Find("kind", "SELECT", "timed_calls"), "0");
    for (const char* column : {"cpu_us", "sched_us", "commit_us", "io_us", "net_us", "app_us",
                               "other_us", "page_reads", "log_bytes", "log_records"}) {
        EXPECT_EQ(shown.Find("kind", "SELECT", column), "NULL") << column;
    }
}

#ifndef KDS_WAIT_INSTRUMENTATION_OFF
TEST_F(ShowSugarTest, AStatementInsideATaskOfItsSessionIsTimedByTheSessionsDelta) {
    // DF-Q6 (a): the session's statistics at the statement's end less at its
    // head. A wait clock that moves 1 ms per reading, so the statement's own
    // CPU is above the column's microsecond however fast the machine is.
    struct TickingClock final : sched::Clock {
        mutable sched::MonoTimeNs now = 1'000'000;
        sched::MonoTimeNs Now() const override { return now += 1'000'000; }
    } clock;
    sched::SetWaitClock(&clock);
    struct Restore {
        ~Restore() { sched::SetWaitClock(nullptr); }
    } restore;
    stats::StatementStats::ResetForTest();

    Session session(txn::IsolationLevel::kReadCommitted);
    // Time the session spent before the statement is not the statement's.
    session.WaitStats()->on_cpu_ns.add(5'000'000'000);
    session.WaitStats()->events[static_cast<std::size_t>(stats::WaitEvent::kCommitWalFlush)]
        .total_ns.add(7'000'000'000);
    std::string reply;
    auto body = [&]() -> sched::Coro {
        reply = Text(session, "SELECT v FROM t WHERE id = 1");
        co_return Status::OK();
    };
    sched::CoroTask task(sched::SchedulingGroup::kForeground, body());
    task.wait_state_mut().session = session.WaitStats();
    ASSERT_EQ(task.Poll(), sched::PollResult::kDone);
    ASSERT_EQ(reply.rfind("ERR", 0), std::string::npos) << reply;
    // The same shape once more outside a task: counted, not timed.
    ASSERT_EQ(Text("SELECT v FROM t WHERE id = 2").rfind("ERR", 0), std::string::npos);

    const auto shown = testing_view::ReadViewText(
        Text("SELECT kind, calls, timed_calls, cpu_us, sched_us, commit_us, io_us, net_us, "
             "app_us, other_us, page_reads, log_bytes, log_records FROM sys.statement_stats"));
    EXPECT_EQ(shown.Find("kind", "SELECT", "calls"), "2");
    EXPECT_EQ(shown.Find("kind", "SELECT", "timed_calls"), "1");
    const std::uint64_t cpu_us = std::stoull(*shown.Find("kind", "SELECT", "cpu_us"));
    EXPECT_GE(cpu_us, 1'000u) << "at least one tick of the statement's own CPU";
    EXPECT_LT(cpu_us, 1'000'000u) << "none of the session's 5 s before the statement";
    // It waited on nothing, read no page from a device and, with no log,
    // appended nothing: 0, not NULL - the call was timed.
    for (const char* column : {"sched_us", "commit_us", "io_us", "net_us", "app_us", "other_us",
                               "page_reads", "log_bytes", "log_records"}) {
        EXPECT_EQ(shown.Find("kind", "SELECT", column), "0") << column;
    }
}
#endif

// ---- BO-S6: `sys.relation_stats`' activity columns --------------------------

TEST_F(ShowSugarTest, ARelationsWritesAreCountedByKindAsTheyReportedThem) {
    stats::RelationStats::ResetForTest();
    ASSERT_EQ(Text("CREATE TABLE quiet (id int64, v int32)").substr(0, 7), "CREATED");
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (100, 1, 'a')").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (101, 2, 'b'), (102, 3, 'c')")
                  .rfind("INSERTED", 0),
              0u);
    // A refused statement wrote nothing and counts nothing.
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (100, 9, 'z')").rfind("ERR", 0), 0u);
    ASSERT_EQ(Text("UPDATE t SET v = v + 1 WHERE id >= 101"), "UPDATED 2");
    ASSERT_EQ(Text("UPDATE t SET v = 0 WHERE id = 999"), "UPDATED 0");
    ASSERT_EQ(Text("DELETE FROM t WHERE id = 102"), "DELETED 1");
    // The deleted key named again. This instance has no lock table, so the
    // row is placed over its tombstone: an insert, and no retire. A retire's
    // count through this view is `tombstone_retire_test.cpp`'s.
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (102, 4, 'd')").rfind("INSERTED", 0), 0u);

    const std::string reply =
        Text("SELECT name, inserts, updates, deletes, purged FROM sys.relation_stats");
    const auto shown = testing_view::ReadViewText(reply);
    EXPECT_EQ(shown.Find("name", "t", "inserts"), "4") << reply;
    EXPECT_EQ(shown.Find("name", "t", "updates"), "2") << reply;
    EXPECT_EQ(shown.Find("name", "t", "deletes"), "1") << reply;
    EXPECT_EQ(shown.Find("name", "t", "purged"), "0") << reply;
    // A relation nothing wrote reads 0, not NULL: below the bound none of its
    // writes is unknown, and `relation_stats_dropped` says when one is.
    EXPECT_EQ(shown.Find("name", "quiet", "inserts"), "0") << reply;
    EXPECT_EQ(testing_view::MetaField(Text("SHOW META"), "relation_stats_dropped"), "0");
}

TEST_F(ShowSugarTest, AWriteIsCountedWhenItAnswersWhateverItsTransactionDecides) {
    stats::RelationStats::ResetForTest();
    // RETURNING replaces the reply; the write's rows still count.
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (200, 1, 'a') RETURNING id")
                  .rfind("ERR", 0),
              std::string::npos);
    ASSERT_EQ(Text("UPDATE t SET v = 2 WHERE id = 200 RETURNING v").rfind("ERR", 0),
              std::string::npos);
    // Rows an explicit transaction rolls back stay counted, as the statement
    // reported them (`stats/relation_stats.hpp`).
    ASSERT_EQ(Text("BEGIN").rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (201, 1, 'b')").rfind("INSERTED", 0), 0u);
    ASSERT_EQ(Text("ROLLBACK").rfind("ERR", 0), std::string::npos);
    EXPECT_EQ(testing_view::RelationField(*dispatcher_, "relation_stats", "t", "inserts"), "2");
    EXPECT_EQ(testing_view::RelationField(*dispatcher_, "relation_stats", "t", "updates"), "1");
}

TEST_F(ShowSugarTest, AnUpsertsUpdatedRowsAreUpdatesInRelationStats) {
    // FE-S4 (KG-173): the reply's one count stays CG-Q7 (a)'s; the view
    // tells the rows it inserted from the rows it updated.
    ASSERT_EQ(Text("INSERT INTO t (id, v, name) VALUES (300, 1, 'a')").rfind("INSERTED", 0), 0u);
    stats::RelationStats::ResetForTest();
    const std::string reply = Text(
        "INSERT INTO t (id, v, name) VALUES (300, 2, 'a'), (301, 1, 'b') "
        "ON CONFLICT (id) DO UPDATE SET v = 9");
    ASSERT_NE(reply.find("rows=2"), std::string::npos) << reply;
    EXPECT_EQ(testing_view::RelationField(*dispatcher_, "relation_stats", "t", "inserts"), "1");
    EXPECT_EQ(testing_view::RelationField(*dispatcher_, "relation_stats", "t", "updates"), "1");
}

// ---- BO-S7: `sys.checkpoints` ---------------------------------------------

TEST_F(ShowSugarTest, ACheckpointRunIsOneRowOfSysCheckpoints) {
    stats::CheckpointLog::ResetForTest();
    CheckpointRunReport run;
    run.start_ns = 1'000'000;
    run.end_ns = 4'000'000;  // 3 ms
    run.steps = 2;
    run.pages = 9;
    run.dirty_at_start = 9;
    run.completed = true;
    run.log_park_ns = 500'000;
    run.data_park_ns = 250'000;
    run.sum_ns[static_cast<std::size_t>(CheckpointPhase::kPublishSync)] = 750'000;
    stats::CheckpointLog::Record(/*core=*/1, run, /*ended_wall_us=*/1'700'000'003'000'000);
    CheckpointRunReport failed;
    failed.resumed = true;
    stats::CheckpointLog::Record(/*core=*/1, failed, /*ended_wall_us=*/1'700'000'004'000'000);

    const std::string reply =
        Text("SELECT seq, core, duration_us, steps, pages_flushed, log_wait_us, data_wait_us, "
             "resumed, outcome FROM sys.checkpoints WHERE started >= '2023-11-14 22:13:22' "
             "ORDER BY seq");
    const auto shown = testing_view::ReadViewText(reply);
    ASSERT_EQ(shown.rows.size(), 2u) << reply;
    EXPECT_EQ(shown.Find("seq", "1", "core"), "1") << reply;
    EXPECT_EQ(shown.Find("seq", "1", "duration_us"), "3000") << reply;
    EXPECT_EQ(shown.Find("seq", "1", "pages_flushed"), "9") << reply;
    EXPECT_EQ(shown.Find("seq", "1", "log_wait_us"), "500") << reply;
    EXPECT_EQ(shown.Find("seq", "1", "data_wait_us"), "1000") << "a park and a sync phase: " << reply;
    EXPECT_EQ(shown.Find("seq", "1", "outcome"), "completed") << reply;
    EXPECT_EQ(shown.Find("seq", "2", "resumed"), "1") << reply;
    EXPECT_EQ(shown.Find("seq", "2", "outcome"), "failed") << reply;
    // `started` is the end less the run's 3 ms: the first run began before
    // 22:13:23, where it ended.
    const auto early = testing_view::ReadViewText(
        Text("SELECT seq FROM sys.checkpoints WHERE started < '2023-11-14 22:13:23'"));
    EXPECT_EQ(early.Column("seq"), std::vector<std::string>{"1"});
    EXPECT_EQ(testing_view::MetaField(Text("SHOW META"), "checkpoints_recorded"), "2");
}

// ---- CJ's WE01: `sys.wait_event_names` --------------------------------------

TEST_F(ShowSugarTest, TheWaitStatisticsViewsAnswerWithTheirColumns) {
    // The total rows (core NULL) are one per event; per-core rows exist only
    // for cores a reactor bound earlier in this process.
    const auto stats = testing_view::ReadViewText(
        Text("SELECT core, event, class, count, total_us, max_us FROM sys.wait_stats"));
    std::size_t cpu_rows = 0;
    for (const std::string& e : stats.Column("event")) cpu_rows += e == "cpu.on_cpu";
    EXPECT_GE(cpu_rows, 1u);
    EXPECT_GE(stats.rows.size(), 20u);
    const auto hist = testing_view::ReadViewText(
        Text("SELECT core, event, bucket, lo_us, count FROM sys.wait_histogram"));
    EXPECT_EQ(hist.Column("bucket").size(), hist.rows.size());
    const auto waits = testing_view::ReadViewText(
        Text("SELECT session_id, event, count, total_us FROM sys.session_waits"));
    EXPECT_EQ(waits.Column("event").size(), waits.rows.size());
    const auto state = testing_view::ReadViewText(
        Text("SELECT session_id, state, event, p1, p2, p3, elapsed_us FROM sys.session_state"));
    EXPECT_EQ(state.Column("state").size(), state.rows.size());
}

// ---- DF-S2: transactions and the read horizon --------------------------------

TEST_F(ShowSugarTest, TheTransactionFieldsAndViewsAnswerAndAnInstanceWithNoClockShowsNoAge) {
    // The six counts and the horizon's three fields are `txn` fields of
    // `sys.meta`, each with a value (a field with none is refused whole).
    const std::string meta = Text("SELECT * FROM sys.meta");
    for (const char* field : {"commits", "rollbacks", "ceiling_rollbacks", "close_rollbacks",
                              "aborts", "wait_aborts", "read_horizon_lsn", "read_horizon_core",
                              "read_horizon_age_us"}) {
        EXPECT_TRUE(testing_view::MetaField(meta, field).has_value()) << field;
    }
    EXPECT_EQ(Text("SELECT section FROM sys.meta WHERE field = 'wait_aborts'"), "section\\ntxn");
    // The statement reading them holds a view of its own, so there is a
    // horizon and a core; this dispatcher has no clock, so no age (DF-R7).
    EXPECT_NE(testing_view::MetaField(meta, "read_horizon_lsn"), "none");
    EXPECT_EQ(testing_view::MetaField(meta, "read_horizon_core"), "0");
    EXPECT_EQ(testing_view::MetaField(meta, "read_horizon_age_us"), "none");

    // `sys.session_state`'s two ages are columns, and `sys.txn_histogram` a
    // view with no `SHOW` spelling.
    const auto state = testing_view::ReadViewText(
        Text("SELECT session_id, txn_age_us, view_age_us FROM sys.session_state"));
    EXPECT_EQ(state.Column("txn_age_us").size(), state.rows.size());
    stats::TxnStats::ResetForTest();
    Session s;
    ASSERT_EQ(Text(s, "BEGIN").rfind("BEGIN", 0), 0u);
    ASSERT_EQ(Text(s, "COMMIT").rfind("COMMIT", 0), 0u);
    const auto lives = testing_view::ReadViewText(
        Text("SELECT core, access, bucket, lo_us, count FROM sys.txn_histogram"));
    EXPECT_TRUE(lives.rows.empty()) << "a life was recorded with no clock to measure it";
    EXPECT_EQ(lives.columns, (std::vector<std::string>{"core", "access", "bucket", "lo_us",
                                                        "count"}));
    // The commit is counted all the same: a count needs no clock.
    EXPECT_EQ(testing_view::MetaField(Text("SELECT * FROM sys.meta"), "commits"), "1");
    stats::TxnStats::ResetForTest();
}

// ---- CJ's WE08: `sys.ash` ---------------------------------------------------

TEST_F(ShowSugarTest, SysAshMergesEveryCoresRingInTimeOrderAndFiltersLikeAnyView) {
    // Two samplers on core ids no other test uses, records interleaved in time.
    sched::AshSampler a, b;
    a.set_core_id(60);
    b.set_core_id(61);
    stats::AshRecord r;
    r.event_id = static_cast<std::uint16_t>(stats::WaitEvent::kCommitWalFlush);
    r.fingerprint = 0xFEEDFACEull;
    for (std::uint64_t t : {10, 30, 50}) {
        r.sample_ts_us = t;
        r.core_id = 60;
        a.ring()->Record(r);
    }
    for (std::uint64_t t : {20, 40, 60}) {
        r.sample_ts_us = t;
        r.core_id = 61;
        r.state = stats::kAshBackground;
        b.ring()->Record(r);
    }
    const auto all = testing_view::ReadViewText(Text(
        "SELECT sample_ts_us, core, session_kind, event FROM sys.ash WHERE fingerprint = 4277009102"));
    EXPECT_EQ(all.Column("sample_ts_us"),
              (std::vector<std::string>{"10", "20", "30", "40", "50", "60"}));
    EXPECT_EQ(all.Column("core"), (std::vector<std::string>{"60", "61", "60", "61", "60", "61"}));
    EXPECT_EQ(all.Column("event")[0], "commit.wal_flush");
    const auto bg = testing_view::ReadViewText(Text(
        "SELECT core FROM sys.ash WHERE session_kind = 'background' AND sample_ts_us >= 40"));
    EXPECT_EQ(bg.Column("core"), (std::vector<std::string>{"61", "61"}));
}

TEST_F(ShowSugarTest, SetAshChangesTheSamplersAtRuntimeAndRefusesWhatIsOutOfRange) {
    // The process defaults are restored on exit: other tests build samplers.
    const sched::AshSettings before = sched::AshDefaults();
    sched::AshSampler a;
    a.set_core_id(62);
    EXPECT_EQ(Text("SET ASH ENABLED off"), "OK ash_enabled=off");
    EXPECT_FALSE(a.enabled()) << "reaches a sampler already registered";
    EXPECT_EQ(Text("SET ASH ENABLED = on"), "OK ash_enabled=on");
    EXPECT_TRUE(a.enabled());
    EXPECT_EQ(Text("SET ASH INTERVAL_MS 250"), "OK ash_interval_ms=250");
    EXPECT_EQ(a.interval_ns(), 250'000'000u);
    EXPECT_EQ(Text("SET ASH CAPTURE_ARG_HASH on"), "OK ash_capture_arg_hash=on");
    for (const char* bad : {"SET ASH INTERVAL_MS 99", "SET ASH INTERVAL_MS 10001", "SET ASH INTERVAL_MS x",
                            "SET ASH ENABLED maybe", "SET ASH RING_BYTES 1", "SET ASH", "SET ASH ENABLED on off"}) {
        EXPECT_EQ(Text(bad).rfind("ERR", 0), 0u) << bad;
    }
    EXPECT_EQ(a.interval_ns(), 250'000'000u) << "a refused value changes nothing";
    sched::AshSampler late;
    late.set_core_id(63);
    EXPECT_EQ(late.interval_ns(), 250'000'000u) << "a sampler registering later adopts the settings";
    sched::SetAshEnabled(before.enabled);
    ASSERT_TRUE(sched::SetAshIntervalMs(before.interval_ms).ok());
    sched::SetAshCaptureArgHash(before.capture_arg_hash);
}

TEST_F(ShowSugarTest, SysWaitEventNamesListsTheRegistryByName) {
    const std::string reply = Text(
        "SELECT event_id, name, class, kind, in_db_time, p1, p2, p3 FROM sys.wait_event_names "
        "ORDER BY event_id");
    const auto shown = testing_view::ReadViewText(reply);
    // One row per registered event; the registry's own count is pinned as
    // a literal in `wait_event_test.cpp`.
    ASSERT_EQ(shown.rows.size(), stats::kWaitEventCount) << reply;
    EXPECT_EQ(shown.Find("name", "res.txn_slot", "class"), "Resource") << reply;
    EXPECT_EQ(shown.Find("name", "cpu.on_cpu", "event_id"), "0") << reply;
    EXPECT_EQ(shown.Find("name", "commit.wal_flush", "class"), "Commit") << reply;
    EXPECT_EQ(shown.Find("name", "commit.wal_flush", "p3"), "group_size") << reply;
    EXPECT_EQ(shown.Find("name", "app.lock_conflict", "kind"), "counter") << reply;
    EXPECT_EQ(shown.Find("name", "idle.client", "in_db_time"), "0") << reply;
    EXPECT_EQ(shown.Find("name", "io.page_read", "in_db_time"), "1") << reply;
    // A filter by name works as on any view (SV5).
    const auto one = testing_view::ReadViewText(
        Text("SELECT name FROM sys.wait_event_names WHERE class = 'Idle' ORDER BY name"));
    EXPECT_EQ(one.Column("name"),
              (std::vector<std::string>{"idle.background", "idle.client"}));
}

TEST_F(ShowSugarTest, TheTraceSurfaceIsRetired) {
    // BO-Q9 (a): nothing ever installed a sink, so these always answered ERR.
    for (const char* sql : {"SHOW TRACES", "SHOW TRACE 1", "TRACE ON"}) {
        const std::string reply = Text(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql;
        EXPECT_EQ(reply.find("trace sink"), std::string::npos)
            << sql << " is refused as unknown, not as a surface with no sink: " << reply;
    }
}

}  // namespace
}  // namespace kds::server
