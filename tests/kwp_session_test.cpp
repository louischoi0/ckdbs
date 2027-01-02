#include <algorithm>
#include <cstring>
#include <malloc.h>

#include <limits>
#include <memory>
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <regex>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "kds/exec/functions.hpp"
#include "kds/base/float64.hpp"
#include "kds/base/interval.hpp"
#include "kds/bootstrap/bootstrap.hpp"
#include "kds/parser/fingerprint.hpp"
#include "kds/sched/core_load.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/kwp_session.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/txn/lock_table.hpp"
#include "kds/txn/manager.hpp"
#include "kds/txn/trx_id.hpp"
#include "kds/txn/undo_log.hpp"
#include "kds/wire/error_registry.hpp"
#include "kds/wire/handshake.hpp"
#include "kds/wire/kwp.hpp"
#include "kds/wire/kwp_types.hpp"
#include "kds/wire/row_codec.hpp"

// The KWP/1 session state machine (protocol-wp.md P08, P10, P11) against
// **the real dispatcher** - KW-D1 struck the stub layer, so there is none.
//
// **The determinism the stub used to provide lives in this fixture**, which
// is what KW-D1 requires in as many words: one relation, built the same way
// every time, and fixed statements over it. A failure here is a protocol
// failure because nothing below it is free to vary, not because nothing
// below it can fail.
//
// One fixture for the three rows rather than three files. They are one
// state machine - a portal's suspension and a transaction's ack are frames
// of the same session - and splitting them would mean three copies of the
// driver below, which is the duplication the rows themselves warn about
// everywhere else.

namespace kds::server {
namespace {

using wire::ClientFrameType;
using wire::ServerFrameType;

class KwpSessionTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto boot = bootstrap::BootstrapDatabase(store_, /*now_unix_seconds=*/4000);
        ASSERT_TRUE(boot.ok()) << boot.status().message();
        boot_.emplace(std::move(boot.value()));

        ids_.emplace(boot_->superblock);
        undo_.emplace(store_, /*wal=*/nullptr);
        auto locks = txn::LockTable::Create(/*core_count=*/1);
        ASSERT_TRUE(locks.ok()) << locks.status().message();
        locks_ = std::move(locks.value());
        mgr_.emplace(*ids_, *undo_, store_, /*wal=*/nullptr, /*visibility=*/nullptr, /*core=*/0,
                     locks_.get());
        dispatcher_.emplace(boot_->superblock, boot_->catalog, store_, /*log=*/nullptr,
                            /*clock=*/nullptr, /*wal=*/nullptr, wal::DurabilityClass::kRelaxed,
                            exec::Budget(), /*recorder=*/nullptr, /*replay_enabled=*/false,
                            /*access_statistics=*/false, /*cabins=*/nullptr, &*mgr_);
        dispatcher_->set_locks(locks_.get());

        wire::HandshakeConfig config;
        config.capabilities = wire::kServerCapabilities;
        config.server_info = "kds-test";
        engine_session_.emplace(txn::IsolationLevel::kReadCommitted);
        session_.emplace(*engine_session_, config, wal::DurabilityClass::kRelaxed, &clock_);
        session_->set_identity(0x1111, 0x2222);

        // The fixed relation, built through the dispatcher exactly as a
        // client would - so the rows the protocol reads are rows the engine
        // wrote, not rows a fixture forged.
        Run("CREATE TABLE t (id int64, v int32, name varchar)");
        Run("INSERT INTO t VALUES (10, 'alpha')");
        Run("INSERT INTO t VALUES (20, 'beta')");
        Run("INSERT INTO t VALUES (30, 'gamma')");
    }

    // A statement through the dispatcher's own session, for fixture setup.
    std::string Run(const std::string& sql) {
        return dispatcher_->Dispatch(sql, &session_->session()).response;
    }

    // Feeds one frame and drives whatever dispatch it asks for, exactly as
    // the endpoint does - synchronously, because these statements never
    // park (no peer, no group commit).
    std::vector<wire::DecodedFrame> Feed(ClientFrameType type,
                                         const std::vector<std::byte>& payload) {
        std::vector<std::byte> out;
        FrameAction action =
            session_->OnFrame(wire::DecodedFrame{static_cast<std::uint8_t>(type), 0, payload},
                              out);
        if (action.dispatch) {
            session_->session().set_result_sink(action.sink);
            DispatchOutcome outcome =
                dispatcher_->Dispatch(action.sql, &session_->session());
            session_->session().set_result_sink(nullptr);
            session_->OnStatementComplete(outcome, out);
        }
        closed_ = action.close;
        return Decode(out);
    }

    std::vector<wire::DecodedFrame> Decode(const std::vector<std::byte>& bytes) {
        wire::FrameDecoder decoder;
        EXPECT_TRUE(decoder.Feed(bytes).ok());
        std::vector<wire::DecodedFrame> frames;
        while (auto frame = decoder.PopFrame()) frames.push_back(std::move(*frame));
        return frames;
    }

    // ---- Frame builders ---------------------------------------------------
    std::vector<std::byte> Hello() {
        wire::ClientHello h;
        h.client_name = "test";
        return wire::EncodeClientHello(h);
    }
    static std::vector<std::byte> Parse(std::string_view name, std::string_view sql) {
        wire::PayloadWriter w;
        w.Str(name);
        w.Text(sql);
        return w.Take();
    }
    static std::vector<std::byte> Bind(std::string_view portal, std::string_view stmt,
                                       const std::vector<wire::BoundParam>& params = {}) {
        wire::PayloadWriter w;
        w.Str(portal);
        w.Str(stmt);
        std::vector<std::byte> out = w.Take();
        EXPECT_TRUE(wire::EncodeBindParams(params, out).ok());
        return out;
    }
    static std::vector<std::byte> Execute(std::string_view portal, std::uint32_t max_rows) {
        wire::PayloadWriter w;
        w.Str(portal);
        w.U32(max_rows);
        return w.Take();
    }
    static std::vector<std::byte> Handle(std::uint8_t kind, std::string_view name) {
        wire::PayloadWriter w;
        w.U8(kind);
        w.Str(name);
        return w.Take();
    }
    static std::vector<std::byte> U8Payload(std::uint8_t v) {
        wire::PayloadWriter w;
        w.U8(v);
        return w.Take();
    }

    // Runs the handshake and drops its two frames.
    void Handshake() {
        auto frames = Feed(ClientFrameType::kHello, Hello());
        ASSERT_EQ(frames.size(), 2u);
        ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kHello));
        ASSERT_EQ(frames[1].type, static_cast<std::uint8_t>(ServerFrameType::kReady));
    }

    // The whole PARSE/BIND/EXECUTE for one statement, answering the frames
    // EXECUTE produced.
    std::vector<wire::DecodedFrame> RunStatement(const std::string& sql,
                                                 std::uint32_t max_rows = 0) {
        EXPECT_EQ(Feed(ClientFrameType::kParse, Parse("s", sql)).size(), 1u);
        EXPECT_EQ(Feed(ClientFrameType::kBind, Bind("p", "s")).size(), 1u);
        return Feed(ClientFrameType::kExecute, Execute("p", max_rows));
    }

    static std::vector<wire::DecodedFrame> Only(std::vector<wire::DecodedFrame> frames,
                                                ServerFrameType type) {
        std::vector<wire::DecodedFrame> out;
        for (auto& f : frames) {
            if (f.type == static_cast<std::uint8_t>(type)) out.push_back(std::move(f));
        }
        return out;
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    std::optional<bootstrap::BootstrapResult> boot_;
    std::optional<txn::TrxIdSequence> ids_;
    std::optional<txn::UndoLog> undo_;
    // Above the manager, whose teardown releases through it.
    std::unique_ptr<txn::LockTable> locks_;
    std::optional<txn::TransactionManager> mgr_;
    std::optional<CommandDispatcher> dispatcher_;
    sched::ManualClock clock_{1000};
    // Declared before the protocol session, which borrows it.
    std::optional<Session> engine_session_;
    std::optional<KwpSession> session_;
    bool closed_ = false;
};

// ---- P07/P08: the handshake and the statement lifecycle -------------------

TEST_F(KwpSessionTest, TheHandshakeAnswersHelloThenReady) {
    auto frames = Feed(ClientFrameType::kHello, Hello());
    ASSERT_EQ(frames.size(), 2u);
    auto hello = wire::DecodeServerHello(frames[0].payload);
    ASSERT_TRUE(hello.ok()) << hello.status().message();
    EXPECT_EQ(hello.value().version, wire::kKwpVersion);
    EXPECT_EQ(hello.value().session_id, 0x1111u);
    EXPECT_EQ(hello.value().cancel_key, 0x2222u);
    EXPECT_EQ(frames[1].payload.size(), 1u);
    EXPECT_EQ(std::to_integer<std::uint8_t>(frames[1].payload[0]),
              static_cast<std::uint8_t>(Session::State::kIdle));
    EXPECT_TRUE(session_->handshake_done());
}

TEST_F(KwpSessionTest, AnyFrameBeforeTheHandshakeIsFatal) {
    auto frames = Feed(ClientFrameType::kPing, {});
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().severity, wire::Severity::kFatal);
    EXPECT_TRUE(closed_);
}

TEST_F(KwpSessionTest, ParseReturnsThePatternIdAndTheSubstitutedFormSharesIt) {
    Handshake();
    auto frames = Feed(ClientFrameType::kParse,
                       Parse("s", "SELECT id, v FROM t WHERE id = ?"));
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kParseOk));
    wire::PayloadReader r(frames[0].payload);
    auto pattern_id = r.U64();
    ASSERT_TRUE(pattern_id.has_value());
    EXPECT_NE(*pattern_id, 0u) << "a SELECT is patternable";

    // **The property substitution rests on** (waystone-workplan.md P01): a
    // literal and a `?` emit the same shape marker, so binding a parameter
    // cannot move the pattern. If this ever fails, every prepared statement
    // in this engine starts learning a second waystone for the shape it
    // already knows.
    auto bound = parser::FingerprintOf("SELECT id, v FROM t WHERE id = 20");
    ASSERT_TRUE(bound.has_value());
    EXPECT_EQ(bound->pattern_id, *pattern_id);
}

TEST_F(KwpSessionTest, APreparedDeleteCarriesItsPatternIdAsAnUpdateDoes) {
    // DF-Q11 (a): `delete` is a patternable leading word, so `S_PARSE_OK`
    // answers a prepared DELETE its shape rather than 0.
    Handshake();
    auto frames = Feed(ClientFrameType::kParse, Parse("d", "DELETE FROM t WHERE id = ?"));
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kParseOk));
    wire::PayloadReader r(frames[0].payload);
    auto pattern_id = r.U64();
    ASSERT_TRUE(pattern_id.has_value());
    auto bound = parser::FingerprintOf("DELETE FROM t WHERE id = 20");
    ASSERT_TRUE(bound.has_value());
    EXPECT_EQ(*pattern_id, bound->pattern_id);
    EXPECT_NE(*pattern_id, 0u);
}

TEST_F(KwpSessionTest, ASelectAnswersADescriptionRowsAndACompletion) {
    Handshake();
    auto frames = RunStatement("SELECT id, v FROM t");
    ASSERT_EQ(frames.size(), 3u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    ASSERT_EQ(frames[1].type, static_cast<std::uint8_t>(ServerFrameType::kRowBatch));
    ASSERT_EQ(frames[2].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));

    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    ASSERT_EQ(desc.value().size(), 2u);
    EXPECT_EQ(desc.value()[0].name, "id");
    EXPECT_EQ(desc.value()[0].type_oid, catalog::kTypeValInt64)
        << "the type the relation declared, which is what a client decodes by";
    EXPECT_NE(desc.value()[0].flags & wire::kFieldFlagKeystone, 0)
        << "this projection's first field *is* the relation's column 0";
    EXPECT_EQ(desc.value()[1].name, "v");
    EXPECT_EQ(desc.value()[1].type_oid, catalog::kTypeValInt32);

    auto rows = wire::DecodeRowBatch(frames[1].payload, 2);
    ASSERT_TRUE(rows.ok()) << rows.status().message();
    ASSERT_EQ(rows.value().size(), 3u);
    // Values, not text: the second field of the first row is the int32 10
    // in four little-endian bytes.
    ASSERT_EQ(rows.value()[0][1].bytes.size(), 4u);
    EXPECT_EQ(std::to_integer<std::uint8_t>(rows.value()[0][1].bytes[0]), 10);

    wire::PayloadReader r(frames[2].payload);
    auto tag = r.Text();
    auto affected = r.U64();
    ASSERT_TRUE(tag.has_value() && tag->has_value());
    EXPECT_EQ(**tag, "SELECT");
    EXPECT_EQ(*affected, 3u);
}

TEST_F(KwpSessionTest, ASelectStarDescribesTheWholeSchema) {
    Handshake();
    auto frames = RunStatement("SELECT * FROM t");
    ASSERT_GE(frames.size(), 3u);
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok());
    ASSERT_EQ(desc.value().size(), 3u) << "id, v, name";
    EXPECT_EQ(desc.value()[2].name, "name");
    EXPECT_EQ(desc.value()[2].type_oid, catalog::kTypeValVarchar);
    EXPECT_EQ(desc.value()[2].type_len, -1) << "a varchar is variable on the wire";
    EXPECT_NE(desc.value()[0].flags & wire::kFieldFlagKeystone, 0)
        << "field 0 of every user relation is the Keystone id";
}

TEST_F(KwpSessionTest, AHeadingPastItsSixteenBitLengthIsRefusedAndAnAliasAnswersIt) {
    // AUDIT_001 07-5 `[quiet-wrong]`: an unaliased expression is headed by its
    // source text, and a wrapped length made the rest of the name read as the
    // description's next fields.
    Handshake();
    const std::string expr = "CASE WHEN name = '" + std::string(70'000, 'x') +
                             "' THEN 1 ELSE 0 END";
    auto frames = RunStatement("SELECT " + expr + " FROM t");
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_NE(err.value().message.find("name the column with AS"), std::string::npos)
        << err.value().message;
    Feed(ClientFrameType::kSync, {});

    frames = RunStatement("SELECT " + expr + " AS hit FROM t");
    ASSERT_EQ(frames.size(), 3u);
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    ASSERT_EQ(desc.value().size(), 1u);
    EXPECT_EQ(desc.value()[0].name, "hit");

    // A RETURNING item is headed the same way, and its refusal takes the
    // write with it.
    frames = RunStatement("UPDATE t SET v = 99 WHERE id = 1 RETURNING " + expr);
    ASSERT_EQ(frames.size(), 1u);
    EXPECT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    Feed(ClientFrameType::kSync, {});
    frames = RunStatement("SELECT id FROM t WHERE v = 99");
    EXPECT_TRUE(Only(std::move(frames), ServerFrameType::kRowBatch).empty());
}

TEST_F(KwpSessionTest, AReorderedJoinStillFlagsTheFromRelationsKey) {
    // CB-S2: `w`'s literal makes it the driver, so `u` runs second - and the
    // flag stays on the FROM relation's tuple key, whatever order ran.
    Handshake();
    const std::string sql =
        "SELECT u.id, w.id FROM t AS u JOIN t AS w ON u.id = w.v WHERE w.name = 'x'";
    // (join_planner_test.cpp pins that this statement is reordered.)
    auto frames = RunStatement(sql);
    ASSERT_GE(frames.size(), 2u);
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    ASSERT_EQ(desc.value().size(), 2u);
    EXPECT_NE(desc.value()[0].flags & wire::kFieldFlagKeystone, 0);
    EXPECT_EQ(desc.value()[1].flags & wire::kFieldFlagKeystone, 0);
}

TEST_F(KwpSessionTest, ANullableDrivingRelationsKeyIsNotFlaggedTheTupleKey) {
    // The flag promises a value that is never NULL; a RIGHT join's left
    // relation is null-extended (BU-S6, the query layer).
    Handshake();
    auto frames = RunStatement("SELECT u.id, w.id FROM t AS u RIGHT JOIN t AS w ON u.id = w.id");
    ASSERT_GE(frames.size(), 3u);
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    ASSERT_EQ(desc.value().size(), 2u);
    EXPECT_EQ(desc.value()[0].flags & wire::kFieldFlagKeystone, 0);
    frames = RunStatement("SELECT u.id, w.id FROM t AS u LEFT JOIN t AS w ON u.id = w.id");
    ASSERT_GE(frames.size(), 3u);
    desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    EXPECT_NE(desc.value()[0].flags & wire::kFieldFlagKeystone, 0);
}

TEST_F(KwpSessionTest, ADerivedTableKeepsItsOwnOutputsTupleKeyFlag) {
    // A derived table's column 0 is flagged only if its own output flagged
    // it (BU-S7): a LEFT join's right key is NULL where nothing matched.
    Handshake();
    auto frames = RunStatement(
        "SELECT x.k FROM (SELECT w.id AS k FROM t AS u LEFT JOIN t AS w ON w.id = u.id + 100) AS x");
    ASSERT_GE(frames.size(), 3u);
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    EXPECT_EQ(desc.value()[0].flags & wire::kFieldFlagKeystone, 0);
    frames = RunStatement("SELECT x.id FROM (SELECT id FROM t) AS x");
    ASSERT_GE(frames.size(), 3u);
    desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    EXPECT_NE(desc.value()[0].flags & wire::kFieldFlagKeystone, 0);
}

TEST_F(KwpSessionTest, ANarrowTupleKeyPastItsDeclaredWidthReachesTheClientWhole) {
    // protocol.md §6: a relation's column 0 is its Keystone id, u64 on the
    // wire whatever integer width it declares - in any projected position
    // and on a joined relation as much as the first one.
    Handshake();
    ASSERT_EQ(Run("CREATE TABLE np (id int32, v int64)").substr(0, 7), "CREATED");
    ASSERT_EQ(Run("CREATE TABLE nq (id int8, w int64)").substr(0, 7), "CREATED");
    const std::int64_t id = (std::int64_t{1} << 31) + 5;
    ASSERT_EQ(Run("INSERT INTO np VALUES (" + std::to_string(id) + ", 300)").substr(0, 8),
              "INSERTED");
    ASSERT_EQ(Run("INSERT INTO nq VALUES (300, 7)").substr(0, 8), "INSERTED");

    const auto expect_id = [&](const std::string& sql, std::size_t field, std::int64_t want) {
        auto frames = RunStatement(sql);
        ASSERT_EQ(frames.size(), 3u) << sql;
        auto desc = wire::DecodeRowDescription(frames[0].payload);
        ASSERT_TRUE(desc.ok()) << desc.status().message();
        EXPECT_EQ(desc.value()[field].type_len, 8) << sql;
        auto rows = wire::DecodeRowBatch(frames[1].payload, desc.value().size());
        ASSERT_TRUE(rows.ok()) << rows.status().message();
        ASSERT_EQ(rows.value().size(), 1u) << sql;
        ASSERT_EQ(rows.value()[0][field].bytes.size(), 8u) << sql;
        std::int64_t got = 0;
        for (std::size_t b = 0; b < 8; ++b) {
            got |= std::int64_t{std::to_integer<std::uint8_t>(rows.value()[0][field].bytes[b])}
                   << (8 * b);
        }
        EXPECT_EQ(got, want) << sql;
    };
    expect_id("SELECT * FROM np", 0, id);
    expect_id("SELECT v, id FROM np", 1, id);
    expect_id("SELECT np.v, nq.id FROM np JOIN nq ON nq.id = np.v", 1, 300);
    expect_id("SELECT id FROM np ORDER BY v", 0, id);
    // A fold's MIN/MAX and a group key over column 0 are the id too.
    expect_id("SELECT MAX(id) FROM np", 0, id);
    expect_id("SELECT id, COUNT(*) FROM np GROUP BY id", 0, id);
}

TEST_F(KwpSessionTest, AWriteAnswersACompletionWithItsRowCountAndNoDescription) {
    Handshake();
    auto frames = RunStatement("INSERT INTO t VALUES (40, 'delta')");
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
    wire::PayloadReader r(frames[0].payload);
    auto tag = r.Text();
    auto affected = r.U64();
    ASSERT_TRUE(tag.has_value() && tag->has_value());
    EXPECT_EQ((**tag).substr(0, 8), "INSERTED");
    EXPECT_EQ(*affected, 1u) << "the tag's own count, read off the reply the engine wrote";
}

// RETURNING (BU-S8, BU-Q17): the rows as a SELECT's, then the write's own
// completion - its tag and its count, not `SELECT`'s.
TEST_F(KwpSessionTest, AReturningWriteAnswersItsRowsThenItsOwnCompletion) {
    Handshake();
    auto frames = RunStatement("UPDATE t SET name = 'z' WHERE id < 3 RETURNING id, name");
    ASSERT_EQ(frames.size(), 3u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok()) << desc.status().message();
    ASSERT_EQ(desc.value().size(), 2u);
    EXPECT_NE(desc.value()[0].flags & wire::kFieldFlagKeystone, 0);
    ASSERT_EQ(frames[1].type, static_cast<std::uint8_t>(ServerFrameType::kRowBatch));
    ASSERT_EQ(frames[2].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
    wire::PayloadReader r(frames[2].payload);
    auto tag = r.Text();
    auto affected = r.U64();
    ASSERT_TRUE(tag.has_value() && tag->has_value());
    EXPECT_EQ(**tag, "UPDATED 2");
    EXPECT_EQ(*affected, 2u);
}

// A locking read (DC): a `SELECT`'s description, rows and completion, frame
// for frame the plain statement's - no code in the session knows the clause.
TEST_F(KwpSessionTest, ALockingReadAnswersThePlainSelectsFramesByteForByte) {
    Handshake();
    ASSERT_EQ(Run("BEGIN").rfind("BEGIN", 0), 0u);
    for (const char* sql : {"SELECT id, v FROM t", "SELECT * FROM t WHERE id = 2",
                            "SELECT name FROM t WHERE id IN (1, 3)"}) {
        const auto plain = RunStatement(sql);
        const auto locking = RunStatement(std::string(sql) + " FOR UPDATE");
        ASSERT_EQ(plain.size(), 3u) << sql;
        ASSERT_EQ(locking.size(), plain.size()) << sql;
        for (std::size_t i = 0; i < plain.size(); ++i) {
            EXPECT_EQ(locking[i].type, plain[i].type) << sql << ", frame " << i;
            EXPECT_EQ(locking[i].payload, plain[i].payload) << sql << ", frame " << i;
        }
    }
    // Outside a transaction it is an error frame, and no description.
    ASSERT_EQ(Run("COMMIT").rfind("COMMIT", 0), 0u);
    const auto refused = RunStatement("SELECT id FROM t FOR UPDATE");
    ASSERT_FALSE(refused.empty());
    EXPECT_EQ(refused[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
}

TEST_F(KwpSessionTest, ACancelDuringALockingReadIsSeenAtTheNextFrameAndFailsTheTransaction) {
    // A locking read's walk is a write's: it reads no cancel flag, so a
    // cancel that arrives while it runs does not cut it short - the rows
    // come back - and refuses the next frame, leaving the transaction
    // failed with its claims held until the ROLLBACK (`protocol.md` §10).
    Handshake();
    ASSERT_EQ(Run("BEGIN").rfind("BEGIN", 0), 0u);
    dispatcher_->SetAfterViewForTest([&] { session_->RequestCancel(); });
    const auto ran = RunStatement("SELECT id FROM t WHERE v > 0 FOR UPDATE");
    dispatcher_->SetAfterViewForTest(nullptr);
    ASSERT_EQ(ran.size(), 3u) << "the walk was cut short by the cancel";
    EXPECT_EQ(ran[2].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));

    const auto next = Feed(ClientFrameType::kPing, {});
    ASSERT_EQ(next.size(), 1u);
    auto err = wire::DecodeError(next[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kCancelled);
    EXPECT_TRUE(session_->session().failed());
    ASSERT_EQ(Feed(ClientFrameType::kSync, {}).size(), 1u);
    EXPECT_EQ(Run("ROLLBACK").rfind("ROLLBACK", 0), 0u);
}

TEST_F(KwpSessionTest, AMultiLineDiagnosticArrivesAsAOneColumnTextResultSet) {
    // `ANALYZE` - a plan, not a table - is the one text-lines reply BO-R3
    // leaves; every `sys` view and `SHOW` answers as a typed result set.
    Handshake();
    auto frames = RunStatement("ANALYZE SELECT * FROM t");
    ASSERT_EQ(frames.size(), 3u);
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok());
    ASSERT_EQ(desc.value().size(), 1u);
    EXPECT_EQ(desc.value()[0].name, "line")
        << "a reply the engine has never typed is one column of text, not a bespoke shape";
    auto rows = wire::DecodeRowBatch(frames[1].payload, 1);
    ASSERT_TRUE(rows.ok());
    EXPECT_GT(rows.value().size(), 1u) << "one row per line of the answer";
    EXPECT_EQ(frames[2].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
}

TEST_F(KwpSessionTest, ASingleLineDiagnosticIsTheCompletionTagItself) {
    // The rule, stated where it can be checked: a statement with no typed
    // result set answers with its reply as the tag, and only a reply
    // carrying lines becomes a text result set - because a tag has no
    // lines. `PING` is one line, so it is a tag.
    Handshake();
    auto frames = RunStatement("PING");
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
    wire::PayloadReader r(frames[0].payload);
    auto tag = r.Text();
    ASSERT_TRUE(tag.has_value() && tag->has_value());
    EXPECT_EQ(**tag, "PONG");
}

// ---- P08: named statements, portals and their caps ------------------------

TEST_F(KwpSessionTest, TheUnnamedStatementIsOverwrittenAndANamedOneSurvives) {
    Handshake();
    Feed(ClientFrameType::kParse, Parse("", "SELECT id FROM t"));
    Feed(ClientFrameType::kParse, Parse("keep", "SELECT v FROM t"));
    Feed(ClientFrameType::kParse, Parse("", "SELECT name FROM t"));
    EXPECT_EQ(session_->statement_count(), 2u) << "the unnamed one was replaced, not added";

    Feed(ClientFrameType::kBind, Bind("p", ""));
    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    auto desc = wire::DecodeRowDescription(frames[0].payload);
    ASSERT_TRUE(desc.ok());
    EXPECT_EQ(desc.value()[0].name, "name") << "the unnamed statement is the latest one";
}

TEST_F(KwpSessionTest, ClosingAStatementClosesThePortalsBoundFromIt) {
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id FROM t"));
    Feed(ClientFrameType::kBind, Bind("a", "s"));
    Feed(ClientFrameType::kBind, Bind("b", "s"));
    ASSERT_EQ(session_->portal_count(), 2u);
    Feed(ClientFrameType::kClose, Handle(1, "s"));
    EXPECT_EQ(session_->statement_count(), 0u);
    EXPECT_EQ(session_->portal_count(), 0u)
        << "a portal is a binding of a statement; one left behind names text nothing holds";
}

TEST_F(KwpSessionTest, TheStatementAndPortalCapsRefuseWithTheirOwnDetail) {
    Handshake();
    for (std::size_t i = 0; i < kMaxSessionStatements; ++i) {
        ASSERT_EQ(Feed(ClientFrameType::kParse,
                       Parse("s" + std::to_string(i), "SELECT id FROM t"))
                      .size(),
                  1u);
    }
    auto frames = Feed(ClientFrameType::kParse, Parse("one-too-many", "SELECT id FROM t"));
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kResourceExhausted);
    EXPECT_EQ(err.value().detail_code(),
              static_cast<std::uint16_t>(wire::ResourceDetail::kStatementLimit));
    EXPECT_FALSE(err.value().retryable) << "a cap is not a race";
}

TEST_F(KwpSessionTest, AFailedStatementTakesItsPortalWithIt) {
    // **XG-R8.** The leak this closes was not the client's to fix: §5's
    // skip-to-sync discards every frame up to the next `C_SYNC`, so a
    // `C_CLOSE` pipelined behind the statement that just failed is dropped
    // on exactly the statements that most need it.
    Handshake();
    ASSERT_EQ(session_->portal_count(), 0u);

    auto failed = RunStatement("SELECT id FROM no_such_relation");
    ASSERT_EQ(failed.size(), 1u);
    ASSERT_EQ(failed[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    EXPECT_EQ(session_->portal_count(), 0u)
        << "a failed statement left its portal behind for a close that skip-to-sync eats";

    // The lifecycle a client sees, per `protocol.md` §7: the name is gone,
    // so a later `C_CLOSE` of it is the no-op it already is on an absent
    // name rather than an error. Sent after the barrier, since the session
    // is skipping to sync.
    Feed(ClientFrameType::kSync, {});
    EXPECT_TRUE(Feed(ClientFrameType::kClose, Handle(2, "p")).empty())
        << "closing a portal that failed must not itself be an error";
}

TEST_F(KwpSessionTest, ErroringPastThePortalCapNoLongerWedgesTheSession) {
    // The consequence, and the reason this was found by being stopped by
    // it: a session that errors `kMaxSessionPortals` times used to hold 64
    // dead portals and refuse every further `C_BIND` until the 60 s sweep
    // freed one. A retry loop then ran at one statement per portal
    // lifetime, which is what stalled an entire benchmark matrix.
    Handshake();
    for (std::size_t i = 0; i < kMaxSessionPortals + 8; ++i) {
        auto failed = RunStatement("SELECT id FROM no_such_relation");
        ASSERT_EQ(failed.size(), 1u) << "at attempt " << i;
        ASSERT_EQ(failed[0].type, static_cast<std::uint8_t>(ServerFrameType::kError))
            << "at attempt " << i;
        Feed(ClientFrameType::kSync, {});
    }
    EXPECT_EQ(session_->portal_count(), 0u);

    // And the session still works, which is the whole point - the previous
    // behaviour answered `RESOURCE_EXHAUSTED` here.
    auto ok = RunStatement("SELECT id FROM t");
    ASSERT_FALSE(ok.empty());
    EXPECT_NE(ok[0].type, static_cast<std::uint8_t>(ServerFrameType::kError))
        << "the session was still wedged after erroring past the portal cap";
}

// ---- P08: the pipelining error contract (§5, §15-3) ----------------------

TEST_F(KwpSessionTest, AfterAnErrorEveryFrameIsDiscardedUntilTheNextSync) {
    Handshake();
    // A statement that fails in the engine, not in the protocol - so the
    // skip-to-sync posture is armed by a real refusal.
    auto failed = RunStatement("SELECT id FROM no_such_relation");
    ASSERT_EQ(failed.size(), 1u);
    ASSERT_EQ(failed[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));

    // Everything the client pipelined behind it is swallowed.
    EXPECT_TRUE(Feed(ClientFrameType::kParse, Parse("x", "SELECT id FROM t")).empty());
    EXPECT_TRUE(Feed(ClientFrameType::kBind, Bind("q", "x")).empty());
    EXPECT_TRUE(Feed(ClientFrameType::kExecute, Execute("q", 0)).empty());
    EXPECT_TRUE(Feed(ClientFrameType::kPing, {}).empty())
        << "even a PING; the rule is every frame, so a client cannot half-recover";

    auto resumed = Feed(ClientFrameType::kSync, {});
    ASSERT_EQ(resumed.size(), 1u);
    EXPECT_EQ(resumed[0].type, static_cast<std::uint8_t>(ServerFrameType::kReady));

    // And the session works again.
    EXPECT_EQ(RunStatement("SELECT id FROM t").size(), 3u);
}

TEST_F(KwpSessionTest, AnEngineRefusalKeepsItsOwnCategory) {
    // **The taxonomy has to survive the dispatcher**, and for a while it
    // did not: the only route to a category was parsing the rendered reply
    // line, whose bare arm folds every code but four into
    // `InvalidArgument` - so a missing relation, an unsupported form and a
    // spent budget all reached a client as INVALID_ARGUMENT, which is P12's
    // R2 defeated at the one seam that feeds it.
    Handshake();
    struct Case {
        const char* sql;
        wire::ErrorCategory expect;
    };
    const Case kCases[] = {
        {"SELECT id FROM no_such_relation", wire::ErrorCategory::kNotFound},
        // An outer join is reserved by the grammar and refused with its
        // keyword's position (parser-v2.md I9) - a *well-formed* statement
        // the engine will not run, which is exactly the distinction
        // folding into INVALID_ARGUMENT erased.
        //
        // `NotImplemented` and not `Unsupported`, which is the operator's
        // 2026-08-31 rule read correctly: a CTE is a form the design admits
        // and nobody built, so a later release could lift the refusal
        // without changing the architecture (an outer join was this case
        // until BU-S6 built it). It is also the case
        // that makes this test worth having - the two codes are one word
        // apart in the message and two categories apart on the wire, and a
        // client's feature detection reads only the second.
        {"WITH w AS (SELECT id FROM t) SELECT id FROM w", wire::ErrorCategory::kNotImplemented},
    };
    for (const Case& c : kCases) {
        auto frames = RunStatement(c.sql);
        ASSERT_EQ(frames.size(), 1u) << c.sql;
        ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError)) << c.sql;
        auto err = wire::DecodeError(frames[0].payload);
        ASSERT_TRUE(err.ok());
        EXPECT_EQ(err.value().category(), c.expect) << c.sql << " -> " << err.value().message;
        EXPECT_FALSE(err.value().retryable);
        ASSERT_EQ(Feed(ClientFrameType::kSync, {}).size(), 1u);
    }
}

TEST_F(KwpSessionTest, AnUnknownFrameTypeIsRefusedWithoutClosing) {
    Handshake();
    auto frames = Feed(static_cast<ClientFrameType>(200), {});
    ASSERT_EQ(frames.size(), 1u);
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kProtocol);
    EXPECT_EQ(err.value().detail_code(),
              static_cast<std::uint16_t>(wire::ProtocolDetail::kUnknownFrameType));
    EXPECT_EQ(err.value().severity, wire::Severity::kError);
    EXPECT_FALSE(closed_) << "a frame from a later version is what capabilities exist to survive";
}

// ---- P08: bound parameters ----------------------------------------------

TEST_F(KwpSessionTest, AParameterIsBoundAndTheStatementRunsWithIt) {
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id, v FROM t WHERE v = ?"));

    const std::int32_t twenty = 20;
    std::vector<std::byte> bytes(4);
    for (int i = 0; i < 4; ++i) {
        bytes[i] = static_cast<std::byte>((static_cast<std::uint32_t>(twenty) >> (8 * i)) & 0xFF);
    }
    wire::BoundParam p;
    p.type_oid = catalog::kTypeValInt32;
    p.bytes = std::span<const std::byte>(bytes);
    Feed(ClientFrameType::kBind, Bind("p", "s", {p}));

    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_EQ(frames.size(), 3u);
    auto rows = wire::DecodeRowBatch(frames[1].payload, 2);
    ASSERT_TRUE(rows.ok());
    EXPECT_EQ(rows.value().size(), 1u) << "one row has v = 20";
}

TEST_F(KwpSessionTest, ANegativeValueBoundAfterAMinusIsNotAComment) {
    // `x -?` bound with -5 used to paste as `x --5`, a line comment that ate
    // the rest of the statement - here the WHERE, so a statement meant for one
    // row was a statement for all of them (BJ-S2's review). It is a minus
    // and a negative literal now: the expression `100 - -5` under a WHERE
    // that matches no row, so nothing is written. Without the fix the WHERE
    // is gone and every row is set to 100.
    Handshake();
    auto Int32 = [](std::int32_t v) {
        std::vector<std::byte> bytes(4);
        for (int i = 0; i < 4; ++i) {
            bytes[i] = static_cast<std::byte>((static_cast<std::uint32_t>(v) >> (8 * i)) & 0xFF);
        }
        return bytes;
    };
    const std::vector<std::byte> minus5 = Int32(-5);
    const std::vector<std::byte> ten = Int32(10);
    wire::BoundParam a;
    a.type_oid = catalog::kTypeValInt32;
    a.bytes = std::span<const std::byte>(minus5);
    wire::BoundParam b;
    b.type_oid = catalog::kTypeValInt32;
    b.bytes = std::span<const std::byte>(ten);

    const std::string before = Run("SELECT id, v FROM t");
    Feed(ClientFrameType::kParse, Parse("s", "UPDATE t SET v = 100 -? WHERE id = ?"));
    Feed(ClientFrameType::kBind, Bind("p", "s", {a, b}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_EQ(frames.size(), 1u);
    EXPECT_NE(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError))
        << "the statement parses and runs; it kept its WHERE";
    EXPECT_EQ(Run("SELECT id, v FROM t"), before);
}

TEST_F(KwpSessionTest, ANullParameterBindsAsNull) {
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id FROM t WHERE v = ?"));
    wire::BoundParam p;
    p.type_oid = catalog::kTypeValInt32;  // absent bytes = NULL
    Feed(ClientFrameType::kBind, Bind("p", "s", {p}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    // `= NULL` is unknown for every row, so the answer is a description
    // and no rows - three-valued WHERE, unchanged by the protocol.
    ASSERT_GE(frames.size(), 2u);
    EXPECT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    EXPECT_EQ(frames.back().type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
}

TEST_F(KwpSessionTest, ATextParameterCarryingAQuoteIsRefusedWithTheGrammarsReason) {
    // The unnamed statement is the text path's (EA-R4): its value is
    // substituted, and a quote has no spelling. A named one binds it (EA-S1,
    // `AQuoteBindsThroughANamedStatementsKeptParse`).
    Handshake();
    Feed(ClientFrameType::kParse, Parse("", "SELECT id FROM t WHERE name = ?"));
    const std::string value = "O'Brien";
    wire::BoundParam p;
    p.type_oid = catalog::kTypeValVarchar;
    p.bytes = std::span<const std::byte>(reinterpret_cast<const std::byte*>(value.data()),
                                         value.size());
    auto frames = Feed(ClientFrameType::kBind, Bind("p", "", {p}));
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_NE(err.value().message.find("no escape for a quote"), std::string::npos)
        << "the refusal names the grammar's limit, which is whose it is";
}

// ---- EA-S1: a named statement's kept parse --------------------------------

namespace ea {

wire::BoundParam Fixed(std::uint32_t type, std::vector<std::byte>& store, std::uint64_t v,
                       std::size_t width, std::uint32_t type_mod = 0) {
    store.assign(width, std::byte{0});
    for (std::size_t i = 0; i < width; ++i) {
        store[i] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
    }
    wire::BoundParam p;
    p.type_oid = type;
    p.type_mod = type_mod;
    p.bytes = std::span<const std::byte>(store);
    return p;
}

// Borrows `s`: a literal or a string that outlives the bind.
wire::BoundParam Text(std::uint32_t type, std::string_view s) {
    wire::BoundParam p;
    p.type_oid = type;
    p.bytes = std::span<const std::byte>(reinterpret_cast<const std::byte*>(s.data()), s.size());
    return p;
}

// A frame list with each error reduced to its code: a refusal's byte is the
// marker's on the kept path and the substituted literal's on the text path
// (EA-R3), and nothing else may differ. A completion's tag is its text with
// the relation's oid and page left out, so twin relations compare.
std::string Answer(const std::vector<wire::DecodedFrame>& frames) {
    std::string out;
    for (const auto& f : frames) {
        out += "[" + std::to_string(f.type) + ":";
        if (f.type == static_cast<std::uint8_t>(ServerFrameType::kError)) {
            auto err = wire::DecodeError(f.payload);
            out += err.ok() ? std::to_string(err.value().code) : "?";
        } else if (f.type == static_cast<std::uint8_t>(ServerFrameType::kComplete)) {
            wire::PayloadReader r(f.payload);
            auto tag = r.Text();
            const std::string text = tag.has_value() && tag->has_value() ? **tag : "?";
            out += std::regex_replace(text, std::regex("(oid|page)=[0-9]+"), "$1=#");
        } else {
            for (std::byte b : f.payload) out += std::to_string(std::to_integer<int>(b)) + ",";
        }
        out += "]";
    }
    return out;
}

}  // namespace ea

TEST_F(KwpSessionTest, AQuoteBindsThroughANamedStatementsKeptParse) {
    Handshake();
    const std::string value = "O'Brien";
    Feed(ClientFrameType::kParse, Parse("ins", "INSERT INTO t (id, v, name) VALUES (?, ?, ?)"));
    std::vector<std::byte> id_bytes, v_bytes;
    auto bound = Feed(ClientFrameType::kBind,
                      Bind("p", "ins",
                           {ea::Fixed(catalog::kTypeValInt64, id_bytes, 40, 8),
                            ea::Fixed(catalog::kTypeValInt32, v_bytes, 7, 4),
                            ea::Text(catalog::kTypeValVarchar, value)}));
    ASSERT_EQ(bound.size(), 1u);
    ASSERT_EQ(bound[0].type, static_cast<std::uint8_t>(ServerFrameType::kBindOk));
    auto wrote = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_FALSE(wrote.empty());
    ASSERT_NE(wrote[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));

    Feed(ClientFrameType::kParse, Parse("sel", "SELECT id, v FROM t WHERE name = ?"));
    Feed(ClientFrameType::kBind, Bind("q", "sel", {ea::Text(catalog::kTypeValVarchar, value)}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("q", 0));
    ASSERT_EQ(frames.size(), 3u);
    auto rows = wire::DecodeRowBatch(frames[1].payload, 2);
    ASSERT_TRUE(rows.ok());
    ASSERT_EQ(rows.value().size(), 1u) << "the row holding the quote, found by it";
}

TEST_F(KwpSessionTest, AQuoteBindsInAWriteThatAnswersWithReturning) {
    // The write and its `RETURNING` both read the statement's parse - the
    // walk's `UpdateInner` and `WithReturning` - and both take the kept one,
    // so a value no literal can spell is written and answered.
    Handshake();
    const std::string value = "it's";
    Feed(ClientFrameType::kParse,
         Parse("u", "UPDATE t SET name = ? WHERE v = ? RETURNING v, name"));
    std::vector<std::byte> v_bytes;
    Feed(ClientFrameType::kBind, Bind("p", "u",
                                      {ea::Text(catalog::kTypeValVarchar, value),
                                       ea::Fixed(catalog::kTypeValInt32, v_bytes, 10, 4)}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_EQ(frames.size(), 3u) << ea::Answer(frames);
    EXPECT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    auto rows = wire::DecodeRowBatch(frames[1].payload, 2);
    ASSERT_TRUE(rows.ok());
    ASSERT_EQ(rows.value().size(), 1u);
    EXPECT_EQ(Run("SELECT name FROM t WHERE v = 10"), "name\\nit's");
}

TEST_F(KwpSessionTest, EveryStorableTypeAndNullBindsAsItsTextBinds) {
    // One relation of every storable type, written twice - once by a text
    // statement with literals, once by a named statement's kept parse - and
    // read back both ways: the rows and every frame agree (EA-R1).
    Run("CREATE TABLE ty (id int64, a int16, b int32, c uint64, d bool, e date, f timestamp, "
        "g decimal(10,2), h decimal(30,4), i varchar, j char(8), l uuid, m float64, o interval, q bytea, n int32 NULL)");
    Handshake();
    std::vector<std::byte> b_id, b_a, b_b, b_c, b_d, b_e, b_f, b_g, b_h_lo, b_m;
    std::vector<std::byte> wide(16, std::byte{0});
    // 123456789.0123 at scale 4: unscaled 1234567890123, low half first (§6).
    const std::uint64_t unscaled = 1234567890123ULL;
    for (int i = 0; i < 8; ++i) wide[i] = static_cast<std::byte>((unscaled >> (8 * i)) & 0xFF);
    wire::BoundParam h;
    h.type_oid = catalog::kTypeValDecimalWide;
    h.type_mod = 4;
    h.bytes = std::span<const std::byte>(wide);
    // 16 bytes in text order, a quote (0x27) among them.
    std::vector<std::byte> uuid_bytes(16);
    for (int i = 0; i < 16; ++i) uuid_bytes[i] = static_cast<std::byte>(0x20 + i);
    wire::BoundParam l;
    l.type_oid = catalog::kTypeValUuid;
    l.bytes = std::span<const std::byte>(uuid_bytes);
    // Two years less a month and a half second, months in the high half.
    std::vector<std::byte> interval_bytes(kIntervalBytes);
    StoreInterval(std::span<std::byte>(interval_bytes).first<kIntervalBytes>(), 23, -500'000);
    wire::BoundParam o;
    o.type_oid = catalog::kTypeValInterval;
    o.bytes = std::span<const std::byte>(interval_bytes);
    // A quote, a NUL and a `?`, which no text literal carries.
    const std::vector<std::byte> bytea_bytes = {std::byte{0x27}, std::byte{0}, std::byte{0x3f},
                                                std::byte{0xff}};
    wire::BoundParam q;
    q.type_oid = catalog::kTypeValBytea;
    q.bytes = std::span<const std::byte>(bytea_bytes);
    wire::BoundParam null_n;
    null_n.type_oid = catalog::kTypeValInt32;
    const std::vector<wire::BoundParam> params = {
        ea::Fixed(catalog::kTypeValInt64, b_id, 2, 8),
        ea::Fixed(catalog::kTypeValInt16, b_a, static_cast<std::uint64_t>(-3), 2),
        ea::Fixed(catalog::kTypeValInt32, b_b, 70000, 4),
        ea::Fixed(catalog::kTypeValUint64, b_c, 18446744073709551615ULL, 8),
        ea::Fixed(catalog::kTypeValBool, b_d, 1, 1),
        ea::Fixed(catalog::kTypeValDate, b_e, 20480, 4),
        ea::Fixed(catalog::kTypeValTimestamp, b_f, 1769472000123456ULL, 8),
        ea::Fixed(catalog::kTypeValDecimal, b_g, static_cast<std::uint64_t>(-1250), 8, 2),
        h,
        ea::Text(catalog::kTypeValVarchar, "text"),
        ea::Text(catalog::kTypeValChar, "chars"),
        l,
        // -1.5e-300, whose text has an exponent no bare number takes.
        ea::Fixed(catalog::kTypeValFloat, b_m,
                  static_cast<std::uint64_t>(Float64Bits(-1.5e-300)), 8),
        o,
        q,
    };
    Run("INSERT INTO ty VALUES (1, -3, 70000, 18446744073709551615, 1, '2026-01-27', "
        "'2026-01-27 00:00:00.123456', -12.50, 123456789.0123, 'text', 'chars', "
        "'20212223-2425-2627-2829-2a2b2c2d2e2f', '-1.5e-300', '1 year 11 months -0.5 seconds', '27003fff', NULL)");

    std::vector<wire::BoundParam> with_null = params;
    with_null.push_back(null_n);
    Feed(ClientFrameType::kParse,
         Parse("ins", "INSERT INTO ty VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
    Feed(ClientFrameType::kBind, Bind("p", "ins", with_null));
    auto wrote = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_FALSE(wrote.empty());
    ASSERT_NE(wrote[0].type, static_cast<std::uint8_t>(ServerFrameType::kError))
        << ea::Answer(wrote);
    const std::string rows = Run("SELECT a, b, c, d, e, f, g, h, i, j, l, m, o, q, n FROM ty");
    const auto nl = rows.find("\\n");
    ASSERT_NE(nl, std::string::npos);
    const std::string body = rows.substr(nl + 2);
    const auto split = body.find("\\n");
    ASSERT_NE(split, std::string::npos) << rows;
    EXPECT_EQ(body.substr(0, split), body.substr(split + 2)) << "both rows alike: " << rows;

    // Each column found by its value, the text way and the kept way.
    const char* columns[] = {"a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "l", "m", "o", "q"};
    const char* literals[] = {"-3",           "70000",
                              "18446744073709551615", "1",
                              "'2026-01-27'", "'2026-01-27 00:00:00.123456'",
                              "-12.50",       "123456789.0123",
                              "'text'",       "'chars'",
                              "'20212223-2425-2627-2829-2A2B2C2D2E2F'", "'-1.5e-300'", "'23 months -0.5 seconds'", "'27003FFF'"};
    for (std::size_t k = 0; k < std::size(columns); ++k) {
        const std::string text =
            std::string("SELECT id FROM ty WHERE ") + columns[k] + " = " + literals[k];
        Feed(ClientFrameType::kParse, Parse("", text));
        Feed(ClientFrameType::kBind, Bind("t", ""));
        const std::string want = ea::Answer(Feed(ClientFrameType::kExecute, Execute("t", 0)));
        const std::string held = std::string("SELECT id FROM ty WHERE ") + columns[k] + " = ?";
        Feed(ClientFrameType::kParse, Parse("k", held));
        Feed(ClientFrameType::kBind, Bind("kp", "k", {params[k + 1]}));
        const std::string got = ea::Answer(Feed(ClientFrameType::kExecute, Execute("kp", 0)));
        EXPECT_EQ(got, want) << text;
    }
}

// `[quiet-wrong]` EA-R1 and R4 for a vector, which a kept write binds as its
// bytes: twin relations, one written through the unnamed statement's substituted
// text and one through a named statement's kept parse, answer every frame alike,
// taken and refused, and hold the same rows.
TEST_F(KwpSessionTest, AVectorBindsByItsBytesAsItsTextBinds) {
    const std::string wide = std::to_string(catalog::kMaxVectorDimensions);
    for (const std::string t : {"xa", "xb"}) {
        Run("CREATE TABLE " + t + "p (id int64 PRIMARY KEY, v int64) BTREE");
        Run("CREATE TABLE " + t + " (id int64, i vector(4) IN ROW, o vector(4) OUT OF ROW NULL, s varchar NULL, "
            "n int64 NULL, b bytea NULL, c char(40) NULL, f int64 NULL REFERENCES " + t + "p)");
        for (const std::string n : {std::string("1"), std::string("128"), std::string("768"), wide}) {
            Run("CREATE TABLE " + t + "_" + n + " (id int64, v vector(" + n + ") OUT OF ROW)");
        }
    }
    Handshake();
    const auto vec = [](std::initializer_list<float> v) {
        std::string out;
        for (const float f : v) {
            std::uint32_t bits = 0;
            std::memcpy(&bits, &f, 4);
            for (int b = 0; b < 4; ++b) out.push_back(static_cast<char>((bits >> (8 * b)) & 0xFF));
        }
        return out;
    };
    const auto param = [](const std::string& bytes, std::uint32_t mod = 0) {
        wire::BoundParam p = ea::Text(catalog::kTypeValVector, bytes);
        p.type_mod = mod;
        return p;
    };
    wire::BoundParam null_vector;
    null_vector.type_oid = catalog::kTypeValVector;
    const auto road = [&](const std::string& name, const std::string& sql,
                          const std::vector<wire::BoundParam>& params) {
        // The parse's answer names the relation's shape, so it is no twin's.
        Feed(ClientFrameType::kParse, Parse(name, sql));
        std::string answer = ea::Answer(Feed(ClientFrameType::kBind, Bind("p" + name, name, params)));
        if (answer.find("[" + std::to_string(static_cast<int>(ServerFrameType::kError)) + ":") ==
            std::string::npos) {
            answer += ea::Answer(Feed(ClientFrameType::kExecute, Execute("p" + name, 0)));
        }
        Feed(ClientFrameType::kSync, {});
        if (!name.empty()) Feed(ClientFrameType::kClose, Handle(1, name));  // a session holds few
        return answer;
    };
    const auto refused = [](const std::string& answer) {
        return answer.find("[" + std::to_string(static_cast<int>(ServerFrameType::kError)) + ":") !=
               std::string::npos;
    };
    int serial = 0;
    // `%` is the relation. Returns whether it was refused, by both alike.
    const auto both = [&](const std::string& sql, const std::vector<wire::BoundParam>& params) {
        std::string answers[2];
        for (int k = 0; k < 2; ++k) {
            std::string named = sql;
            for (std::size_t at; (at = named.find('%')) != std::string::npos;) {
                named.replace(at, 1, k == 0 ? "xa" : "xb");
            }
            answers[k] = road(k == 0 ? "" : "s" + std::to_string(serial++), named, params);
        }
        EXPECT_EQ(answers[1], answers[0]) << sql;
        const std::string of = "SELECT id, i, o, s, n, b, c, f FROM ";
        EXPECT_EQ(Run(of + "xb ORDER BY id"), Run(of + "xa ORDER BY id")) << sql;
        return refused(answers[0]);
    };
    const std::string a = vec({1.5F, -2, 0.1F, 3e-4F}), z = vec({0, -0.0F, 7, 1e38F});
    const float inf = std::numeric_limits<float>::infinity();
    const std::string bad[] = {vec({1, 2, inf, 4}), vec({1, 2, std::numeric_limits<float>::quiet_NaN(), 4}), vec({1, 2, 3}),
                               vec({1, 2, 3, 4, 5}), a.substr(0, 15), std::string()};
    std::vector<std::byte> id_bytes, two_bytes, one_bytes;
    const wire::BoundParam id = ea::Fixed(catalog::kTypeValInt64, id_bytes, 50, 8);
    const wire::BoundParam two = ea::Fixed(catalog::kTypeValInt64, two_bytes, 2, 8);

    // Whole values of a write, which the kept road binds as bytes.
    EXPECT_FALSE(both("INSERT INTO % (i, o) VALUES (?, ?)", {param(a), param(z, 4)}));
    // A distance to a bound vector, its literal in every place a call may stand:
    // before a row is so long that its distance is refused.
    const wire::BoundParam one = ea::Fixed(catalog::kTypeValInt64, one_bytes, 1, 8);
    for (const std::string& v : {a, vec({9, 8, 7, 6})}) {
        EXPECT_FALSE(both("SELECT id, l2_distance(i, ?) AS d FROM % WHERE id < 9 ORDER BY inner_product(?, i), id",
                          {param(v), param(v)}));
        EXPECT_FALSE(both("SELECT id FROM % WHERE id < ? AND l2_distance(i, ?) < 3 ORDER BY id", {id, param(v)}));
        EXPECT_FALSE(both("UPDATE % SET n = CASE WHEN l2_distance(i, ?) < 3 THEN 1 ELSE 2 END WHERE id = ?",
                          {param(v), one}));
    }
    EXPECT_FALSE(both("SELECT id, l2_distance(i, ?) AS d FROM % ORDER BY id", {null_vector}));
    EXPECT_TRUE(both("SELECT id, l2_distance(i, ?) AS d FROM % ORDER BY id", {param(vec({1, 2, 3}))}));
    EXPECT_TRUE(both("UPDATE % SET n = CASE WHEN l2_distance(i, ?) < 3 THEN 1 ELSE 2 END", {param(vec({1, 2, 3}))}));
    // A distance to a constant on the step chain: the constant is the bind's.
    EXPECT_FALSE(both("DELETE FROM % WHERE id = 1 AND l2_distance(i, ?) > 1", {param(a)}));
    EXPECT_FALSE(both("UPDATE % SET n = 7 WHERE l2_distance(i, ?) < 3 AND id = ?", {param(a), one}));
    EXPECT_FALSE(both("SELECT id, l2_distance(i, '[1,2,3,4]') AS d FROM % WHERE id = ? ORDER BY d", {one}));
    EXPECT_TRUE(both("DELETE FROM % WHERE l2_distance(i, ?) < 3", {param(vec({1, 2, 3}))}));
    // One statement bound twice: no bind is answered by another's vector.
    Feed(ClientFrameType::kParse, Parse("twice", "SELECT id, l2_distance(i, ?) AS d FROM xa WHERE id = ?"));
    const std::string bytes[] = {a, vec({9, 8, 7, 6})};
    std::string twice[2];
    for (int n = 0; n < 2; ++n) {
        const std::vector<wire::BoundParam> params = {param(bytes[n]), one};
        Feed(ClientFrameType::kBind, Bind("ptwice", "twice", params));
        twice[n] = ea::Answer(Feed(ClientFrameType::kExecute, Execute("ptwice", 0)));
        Feed(ClientFrameType::kSync, {});
        EXPECT_FALSE(refused(twice[n])) << twice[n];
    }
    Feed(ClientFrameType::kClose, Handle(1, "twice"));
    EXPECT_NE(twice[0], twice[1]);
    // Row 1's `o` is so long that its distance has no answer: refused alike.
    EXPECT_TRUE(both("SELECT id FROM % WHERE id != ? AND cosine_distance(i, o) < 1", {id}));
    EXPECT_TRUE(both("DELETE FROM % WHERE id != ? AND cosine_distance(i, o) < 1", {id}));
    EXPECT_TRUE(both("UPDATE % SET n = ?, s = CASE WHEN cosine_distance(i, o) < 1 THEN 'a' ELSE 'b' END", {id}));
    EXPECT_TRUE(both("UPDATE % SET n = ? WHERE cosine_distance(i, o) < 1", {id}));
    EXPECT_FALSE(both("INSERT INTO % (o, i) VALUES (?, ?), (?, '[4,3,2,1]')", {param(a), param(z), param(z)}));
    EXPECT_FALSE(both("INSERT INTO % (id, i, o) VALUES (?, ?, ?)", {id, param(a), null_vector}));
    EXPECT_FALSE(both("INSERT INTO % (i, o) VALUES (?, ?) RETURNING i, o, i = o AS e", {param(z), param(z)}));
    EXPECT_FALSE(both("UPDATE % SET o = ? WHERE id = 1", {param(a)}));
    EXPECT_FALSE(both("UPDATE % SET i = ?, o = ?, n = n + ? WHERE id = ?", {param(z), param(a), two, two}));
    EXPECT_FALSE(both("UPDATE % SET i = ? WHERE id = 1 RETURNING i", {param(z)}));
    EXPECT_FALSE(both("INSERT INTO % (id, i) VALUES (?, ?) ON CONFLICT (id) DO UPDATE SET i = ?, o = ?",
                      {id, param(z), param(z), param(a)}));
    EXPECT_FALSE(both("INSERT INTO % (id, i) VALUES (?, ?) ON CONFLICT DO NOTHING", {id, param(a)}));
    // Into a column that is no vector it is its text.
    EXPECT_FALSE(both("INSERT INTO % (i, s, c) VALUES (?, ?, ?)", {param(a), param(a), param(a)}));
    EXPECT_FALSE(both("UPDATE % SET s = ?, c = ? WHERE id = 1", {param(z), param(z)}));
    for (const char* column : {"n", "b", "f"}) {
        EXPECT_TRUE(both(std::string("UPDATE % SET ") + column + " = ? WHERE id = 1", {param(a)}));
        EXPECT_TRUE(both(std::string("INSERT INTO % (i, ") + column + ") VALUES (?, ?)", {param(a), param(a)}));
    }
    // Everywhere else its literal.
    for (const char* where : {"i = ?", "o != ?", "i IN (?)", "NOT (o = ?)", "s = ?", "n = ?", "i < ?"}) {
        both(std::string("SELECT id FROM % WHERE ") + where + " ORDER BY id", {param(z)});
        both(std::string("UPDATE % SET o = ? WHERE ") + where, {param(a), param(z)});
    }
    EXPECT_FALSE(both("UPDATE % SET o = COALESCE(o, ?)", {param(z)}));
    EXPECT_FALSE(both("UPDATE % SET i = CAST(? AS vector(4)) WHERE id = 2", {param(a)}));
    EXPECT_FALSE(both("SELECT CASE WHEN i = ? THEN 1 ELSE 0 END AS x FROM % ORDER BY id", {param(a)}));
    // Refused by both, nothing written.
    for (const std::string& v : bad) {
        EXPECT_TRUE(both("INSERT INTO % (i) VALUES (?)", {param(v)}));
        EXPECT_TRUE(both("INSERT INTO % (i, o) VALUES ('[1,1,1,1]', ?)", {param(v)}));
        EXPECT_TRUE(both("UPDATE % SET i = ?", {param(v)}));
        EXPECT_TRUE(both("SELECT id FROM % WHERE i = ?", {param(v)}));
    }
    EXPECT_TRUE(both("INSERT INTO % (i) VALUES (?)", {param(a, 3)})) << "N is not the bytes'";
    EXPECT_TRUE(both("INSERT INTO % (i) VALUES (?)", {param(a, 4 | 1u << 16)})) << "a place is no N";
    EXPECT_FALSE(both("DELETE FROM % WHERE i = ?", {param(a)}));

    // Every N, its bytes out as they went in.
    std::mt19937 rng(7);
    for (const std::uint32_t n : {1u, 128u, 768u, catalog::kMaxVectorDimensions}) {
        SCOPED_TRACE(n);
        std::string bytes;
        while (bytes.size() < n * 4) {
            const auto bits = static_cast<std::uint32_t>(rng());
            if ((bits & 0x7F800000u) == 0x7F800000u) continue;
            for (int b = 0; b < 4; ++b) bytes.push_back(static_cast<char>((bits >> (8 * b)) & 0xFF));
        }
        const std::string t = "%_" + std::to_string(n);
        EXPECT_FALSE(both("INSERT INTO " + t + " (v) VALUES (?)", {param(bytes)}));
        EXPECT_FALSE(both("UPDATE " + t + " SET v = ? WHERE v = ?", {param(bytes), param(bytes)}));
        for (const std::string r : {"xa_", "xb_"}) {
            Feed(ClientFrameType::kParse, Parse("", "SELECT v FROM " + r + std::to_string(n)));
            Feed(ClientFrameType::kBind, Bind("r", ""));
            const auto frames = Feed(ClientFrameType::kExecute, Execute("r", 0));
            ASSERT_EQ(frames.size(), 3u);
            auto described = wire::DecodeRowDescription(frames[0].payload);
            ASSERT_TRUE(described.ok());
            EXPECT_EQ(described.value()[0].type_mod, n) << "the place is not on the wire";
            auto rows = wire::DecodeRowBatch(frames[1].payload, 1);
            ASSERT_TRUE(rows.ok());
            ASSERT_EQ(rows.value().size(), 1u);
            const auto out = rows.value()[0][0].bytes;
            EXPECT_TRUE(std::string(reinterpret_cast<const char*>(out.data()), out.size()) == bytes);
        }
    }
}

// A plan's rule reads the argument, which the kept road holds as bytes.
TEST_F(KwpSessionTest, AWritesPlanReadsABoundVectorAsItsText) {
    Run("CREATE TABLE w (id int64, v vector(2) IN ROW, n int64) BTREE");
    Run("INSERT INTO w VALUES (1, '[0,0]', 7)");
    Run("CREATE INDEX w_n ON w (n)");
    const std::string made = Run(
        "CREATE PLAN ea_v FOR UPDATE w SET v = '[1,1]' WHERE n = 7 "
        "VARIANT named WHEN ARG(1) = '[1,2.5]' ORDER (w) ACCESS w SCAN VARIANT other ELSE ORDER (w)");
    ASSERT_EQ(made.rfind("ERR", 0), std::string::npos) << made;
    Handshake();
    const std::string bytes("\x00\x00\x80\x3f\x00\x00\x20\x40", 8);
    std::vector<std::byte> seven;
    Feed(ClientFrameType::kParse, Parse("u", "UPDATE w SET v = ? WHERE n = ?"));
    Feed(ClientFrameType::kBind, Bind("p", "u", {ea::Text(catalog::kTypeValVector, bytes),
                                                 ea::Fixed(catalog::kTypeValInt64, seven, 7, 8)}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_FALSE(frames.empty());
    EXPECT_EQ(Run("SELECT v FROM w"), "v\\n[1,2.5]") << ea::Answer(frames);
    EXPECT_NE(Run("SELECT variant FROM sys.statement_stats WHERE plan_name = 'ea_v'").find("named"),
              std::string::npos);
}

TEST_F(KwpSessionTest, AnIntervalParameterWhoseLastFourBytesAreNotZeroIsRefused) {
    Run("CREATE TABLE iv (id int64 PRIMARY KEY, v interval) BTREE");
    Handshake();
    Feed(ClientFrameType::kParse, Parse("i", "INSERT INTO iv VALUES (1, ?)"));
    std::vector<std::byte> bytes(kIntervalBytes, std::byte{0});
    bytes[15] = std::byte{1};
    wire::BoundParam v;
    v.type_oid = catalog::kTypeValInterval;
    v.bytes = std::span<const std::byte>(bytes);
    const auto got = Feed(ClientFrameType::kBind, Bind("p", "i", {v}));
    ASSERT_EQ(got.size(), 1u);
    ASSERT_EQ(got[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    const auto err = wire::DecodeError(got[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_NE(err.value().message.find("last four bytes"), std::string::npos)
        << err.value().message;
    EXPECT_EQ(Run("SELECT COUNT(*) FROM iv"), "count(*)\\n0");
}

// `[quiet-wrong]` TYPE-AA-001-Q9: `NOW()` folded into a chain is one
// execution's instant. Served again from a kept chain, a day later, it would
// still answer the row it no longer names.
TEST_F(KwpSessionTest, AFoldOfTheClockIsMadeAtEveryExecution) {
    constexpr std::int64_t kDay = 86'400'000'000;
    Run("CREATE TABLE ck (id int64 PRIMARY KEY, ts timestamp, n int64) BTREE");
    Run("INSERT INTO ck VALUES (1, '2026-01-01 00:00:00', 0)");
    Handshake();
    std::vector<std::byte> store;
    std::vector<std::byte> interval(kIntervalBytes);
    StoreInterval(std::span<std::byte>(interval).first<kIntervalBytes>(), 0, kDay);
    wire::BoundParam back;
    back.type_oid = catalog::kTypeValInterval;
    back.bytes = std::span<const std::byte>(interval);
    const auto answer = [&](const char* stmt, bool bound_interval, std::int64_t day) {
        const exec::ScopedStatementClockForTest clock(day * kDay + kDay / 2);
        std::vector<wire::BoundParam> params = {ea::Fixed(catalog::kTypeValInt64, store, 1, 8)};
        if (bound_interval) params.push_back(back);
        std::string got = ea::Answer(Feed(ClientFrameType::kBind, Bind("p", stmt, params)));
        got += ea::Answer(Feed(ClientFrameType::kExecute, Execute("p", 0)));
        Feed(ClientFrameType::kSync, {});
        return got;
    };
    const auto served = [&] { return dispatcher_->kept_chains_served(); };
    Feed(ClientFrameType::kParse,
         Parse("clock", "SELECT id FROM ck WHERE id = ? AND ts >= NOW() - CAST('1 day' AS "
                        "interval)"));
    Feed(ClientFrameType::kParse,
         Parse("hole", "SELECT id FROM ck WHERE id = ? AND ts >= NOW() - CAST(? AS interval)"));
    Feed(ClientFrameType::kParse,
         Parse("fixed", "SELECT id FROM ck WHERE id = ? AND ts >= CAST('2026-01-01' AS date) - "
                        "CAST('1 day' AS interval)"));
    for (const char* stmt : {"clock", "hole"}) {
        const bool hole = std::string_view(stmt) == "hole";
        const std::string met = answer(stmt, hole, 20'454);  // 2026-01-01
        EXPECT_EQ(answer(stmt, hole, 20'454), met);
        const std::string missed = answer(stmt, hole, 20'460);
        EXPECT_NE(missed, met) << stmt << ": six days on, the row is out of the window";
        EXPECT_EQ(answer(stmt, hole, 20'454), met);
    }
    EXPECT_EQ(served(), 0u);
    // One that reads no clock is a constant, and its chain is kept.
    const std::string met = answer("fixed", false, 20'454);
    EXPECT_EQ(answer("fixed", false, 20'460), met);
    EXPECT_GT(served(), 0u);
    // A held write folds at each execution too.
    Feed(ClientFrameType::kParse, Parse("w", "UPDATE ck SET n = n + 1 WHERE id = ? AND ts >= "
                                             "NOW() - CAST(? AS interval)"));
    for (const std::int64_t day : {20'454, 20'460, 20'454, 20'460}) (void)answer("w", true, day);
    EXPECT_EQ(Run("SELECT n FROM ck"), "n\\n2");
}

TEST_F(KwpSessionTest, AFloat64ParameterIsTheBareNumberItSpells) {
    Run("CREATE TABLE fl (id int64 PRIMARY KEY, x float64, n int64) BTREE");
    Run("INSERT INTO fl VALUES (1, 0.5, 7)");
    Handshake();
    Feed(ClientFrameType::kParse, Parse("set", "UPDATE fl SET x = x * ? WHERE id = 1"));
    Feed(ClientFrameType::kParse, Parse("int", "SELECT id FROM fl WHERE n = ?"));
    const auto run = [&](const char* name, double v) {
        std::vector<std::byte> bytes;
        const auto param = ea::Fixed(catalog::kTypeValFloat, bytes,
                                     static_cast<std::uint64_t>(Float64Bits(v)), 8);
        auto bound = Feed(ClientFrameType::kBind, Bind("p", name, {param}));
        if (!bound.empty() && bound[0].type == static_cast<std::uint8_t>(ServerFrameType::kError)) {
            Feed(ClientFrameType::kSync, {});
            return false;
        }
        auto ran = Feed(ClientFrameType::kExecute, Execute("p", 0));
        const bool ok = !ran.empty() &&
                        ran[0].type != static_cast<std::uint8_t>(ServerFrameType::kError);
        if (!ok) Feed(ClientFrameType::kSync, {});
        return ok;
    };
    EXPECT_TRUE(run("set", 1e300));
    EXPECT_EQ(Run("SELECT x FROM fl"), "x\\n5e+299");
    EXPECT_TRUE(run("set", -0.0));
    EXPECT_EQ(Run("SELECT x FROM fl WHERE x = 0"), "x\\n0") << "a negative zero is zero";
    EXPECT_FALSE(run("set", std::numeric_limits<double>::infinity()));
    EXPECT_FALSE(run("set", std::numeric_limits<double>::quiet_NaN()));
    EXPECT_FALSE(run("int", 7.0)) << "a whole float64 is no integer";
    // Bound, it is the bare number it spells: beside a decimal that decimal,
    // and refused where the scale cannot hold it.
    Run("CREATE TABLE fd (id int64 PRIMARY KEY, d decimal(10,2), x float64) BTREE");
    Run("INSERT INTO fd VALUES (1, 1.00, 0)");
    Feed(ClientFrameType::kParse, Parse("dec", "UPDATE fd SET d = d + ? WHERE id = 1"));
    EXPECT_TRUE(run("dec", 0.5));
    EXPECT_FALSE(run("dec", 0.125));
    EXPECT_EQ(Run("SELECT d FROM fd"), "d\\n1.50");
    Feed(ClientFrameType::kParse, Parse("put", "INSERT INTO fd VALUES (2, 0.0, ?)"));
    EXPECT_TRUE(run("put", -0.0));
    EXPECT_EQ(Run("SELECT x FROM fd WHERE id = 2"), "x\\n0");
}

TEST_F(KwpSessionTest, AKeptParseAnswersAsItsTextOverAShapeSet) {
    // EA-R1 through the protocol: each statement run with its literals by the
    // unnamed statement, then with `?` by a named one, on twin copies of one
    // relation, so a write's effect is compared too.
    Run("CREATE TABLE u (id int64, v int32, w varchar)");
    Run("INSERT INTO u VALUES (1, 5, 'a'), (2, 6, 'b'), (3, 7, 'c')");
    Run("CREATE TABLE u2 (id int64, v int32, w varchar)");
    Run("INSERT INTO u2 VALUES (1, 5, 'a'), (2, 6, 'b'), (3, 7, 'c')");
    Handshake();
    struct Case {
        const char* text;  // `%` stands for the relation
        const char* held;
        std::vector<std::int64_t> ints;
    };
    const std::vector<Case> cases = {
        {"SELECT * FROM % WHERE id = 2", "SELECT * FROM % WHERE id = ?", {2}},
        {"SELECT id FROM % WHERE v > 5 AND v < 7", "SELECT id FROM % WHERE v > ? AND v < ?",
         {5, 7}},
        {"SELECT id FROM % WHERE id IN (1, 3)", "SELECT id FROM % WHERE id IN (?, ?)", {1, 3}},
        {"SELECT id FROM % WHERE v BETWEEN 5 AND 6", "SELECT id FROM % WHERE v BETWEEN ? AND ?",
         {5, 6}},
        {"SELECT COUNT(*) FROM % WHERE v >= 6", "SELECT COUNT(*) FROM % WHERE v >= ?", {6}},
        {"SELECT * FROM % WHERE id = 99", "SELECT * FROM % WHERE id = ?", {99}},
        {"UPDATE % SET v = v + 10 WHERE id = 1", "UPDATE % SET v = v + ? WHERE id = ?", {10, 1}},
        {"UPDATE % SET v = 3 * (v - 2) WHERE id IN (2, 3)",
         "UPDATE % SET v = ? * (v - ?) WHERE id IN (?, ?)",
         {3, 2, 2, 3}},
        {"DELETE FROM % WHERE id = 3 RETURNING v", "DELETE FROM % WHERE id = ? RETURNING v", {3}},
        {"INSERT INTO % VALUES (4, 8, 'd')", "INSERT INTO % VALUES (?, ?, 'd')", {4, 8}},
        {"INSERT INTO % VALUES (4, 9, 'e') ON CONFLICT (id) DO UPDATE SET v = 9",
         "INSERT INTO % VALUES (?, ?, 'e') ON CONFLICT (id) DO UPDATE SET v = ?",
         {4, 9, 9}},
        {"SELECT * FROM % ORDER BY v DESC LIMIT 2", "SELECT * FROM % ORDER BY v DESC LIMIT 2",
         {}},
    };
    auto subst = [](std::string s, const char* rel) {
        const auto at = s.find('%');
        return s.replace(at, 1, rel);
    };
    std::vector<std::vector<std::byte>> stores(8);
    for (const Case& c : cases) {
        Feed(ClientFrameType::kParse, Parse("", subst(c.text, "u")));
        Feed(ClientFrameType::kBind, Bind("t", ""));
        const std::string want = ea::Answer(Feed(ClientFrameType::kExecute, Execute("t", 0)));

        std::vector<wire::BoundParam> params;
        for (std::size_t i = 0; i < c.ints.size(); ++i) {
            params.push_back(ea::Fixed(catalog::kTypeValInt64, stores[i],
                                       static_cast<std::uint64_t>(c.ints[i]), 8));
        }
        // Each held form keeps a parse, so the kept path is what is compared.
        EXPECT_TRUE(parser::KeptParse::Of(subst(c.held, "u2")).has_value()) << c.held;
        Feed(ClientFrameType::kParse, Parse("k", subst(c.held, "u2")));
        Feed(ClientFrameType::kBind, Bind("kp", "k", params));
        const std::string got = ea::Answer(Feed(ClientFrameType::kExecute, Execute("kp", 0)));
        EXPECT_EQ(got, want) << c.text;
    }
    EXPECT_EQ(Run("SELECT * FROM u2"), Run("SELECT * FROM u")) << "every write alike";
}

TEST_F(KwpSessionTest, AMultiVariantPlanChoosesByTheBoundValuesAsByTheText) {
    // EA-S2: an administrator's plan's rule reads the statement's arguments.
    // A kept parse hands it its bound values - the statement is not lexed for
    // them - and the variant chosen is the one its text chooses.
    Run("CREATE TABLE models (id int64, name int64) BTREE");
    Run("CREATE TABLE results (id int64, model_id int64, pnl int64) BTREE");
    for (int m = 1; m <= 4; ++m) Run("INSERT INTO models VALUES (" + std::to_string(m) + ", 0)");
    for (int r = 1; r <= 16; ++r) {
        Run("INSERT INTO results VALUES (" + std::to_string(r) + ", " +
            std::to_string(1 + r % 4) + ", " + std::to_string(r) + ")");
    }
    const std::string head =
        "SELECT results.pnl, models.name FROM results JOIN models ON results.model_id = "
        "models.id WHERE results.pnl > ";
    const std::string created =
        Run("CREATE PLAN ea_plan FOR " + head +
            "5 VARIANT low WHEN ARG(1) < 10 ORDER (models, results)"
            " VARIANT high ELSE ORDER (results, models)");
    ASSERT_EQ(created.rfind("ERR", 0), std::string::npos) << created;
    Handshake();
    auto variant_of = [&](std::int64_t pnl, bool kept) {
        std::vector<std::byte> bytes;
        if (kept) {
            Feed(ClientFrameType::kParse, Parse("k", head + "?"));
            Feed(ClientFrameType::kBind,
                 Bind("kp", "k",
                      {ea::Fixed(catalog::kTypeValInt64, bytes, static_cast<std::uint64_t>(pnl),
                                 8)}));
            Feed(ClientFrameType::kExecute, Execute("kp", 0));
        } else {
            Feed(ClientFrameType::kParse, Parse("", head + std::to_string(pnl)));
            Feed(ClientFrameType::kBind, Bind("t", ""));
            Feed(ClientFrameType::kExecute, Execute("t", 0));
        }
        // One row for the shape, both paths' (EA-R2), naming its last run's
        // variant.
        return Run("SELECT variant FROM sys.statement_stats WHERE plan_name = 'ea_plan'");
    };
    EXPECT_TRUE(parser::KeptParse::Of(head + "?").has_value());
    for (const std::int64_t pnl : {3, 30, 7, 12}) {
        const std::string text = variant_of(pnl, /*kept=*/false);
        const std::string kept = variant_of(pnl, /*kept=*/true);
        EXPECT_EQ(kept, text) << pnl;
        EXPECT_NE(text.find(pnl < 10 ? "low" : "high"), std::string::npos) << text;
    }

    // A value the dispatched text cannot carry - its `?` stays - is read
    // from the kept parse: lexed from the text it would be unbound, and the
    // rule false.
    Run("CREATE TABLE tags (id int64, tag varchar) BTREE");
    Run("INSERT INTO tags VALUES (1, 'b')");
    const std::string tagged =
        "SELECT results.pnl, tags.tag FROM results JOIN tags ON results.model_id = tags.id "
        "WHERE tags.tag = ";
    const std::string made = Run("CREATE PLAN ea_tag FOR " + tagged +
                                 "'a' VARIANT named WHEN ARG(1) != 'zz' ORDER (tags, results)"
                                 " VARIANT other ELSE ORDER (results, tags)");
    ASSERT_EQ(made.rfind("ERR", 0), std::string::npos) << made;
    Feed(ClientFrameType::kParse, Parse("q", tagged + "?"));
    Feed(ClientFrameType::kBind, Bind("qp", "q", {ea::Text(catalog::kTypeValVarchar, "it's")}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("qp", 0));
    ASSERT_FALSE(frames.empty());
    EXPECT_NE(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError))
        << ea::Answer(frames);
    EXPECT_NE(Run("SELECT variant FROM sys.statement_stats WHERE plan_name = 'ea_tag'")
                  .find("named"),
              std::string::npos);
}

TEST_F(KwpSessionTest, AKeyedWritesPlanChoosesByTheBoundValues) {
    // EA-S2 on the write arm (`WritePlanFor`): a keyed UPDATE's plan rule
    // reads the kept parse's arguments, a quote-bearing value among them,
    // which the dispatched text leaves a `?`.
    Run("CREATE TABLE w (id int64, tag varchar, v int64) BTREE");
    Run("INSERT INTO w VALUES (1, 'a', 0), (2, 'b', 0)");
    Run("CREATE INDEX w_tag ON w (tag)");
    const std::string made = Run(
        "CREATE PLAN ea_w FOR UPDATE w SET v = v + 1 WHERE tag = 'a' "
        "VARIANT named WHEN ARG(2) != 'zz' ORDER (w) ACCESS w SCAN VARIANT other ELSE ORDER (w)");
    ASSERT_EQ(made.rfind("ERR", 0), std::string::npos) << made;
    Handshake();
    Feed(ClientFrameType::kParse, Parse("u", "UPDATE w SET v = v + 1 WHERE tag = ?"));
    Feed(ClientFrameType::kBind, Bind("up", "u", {ea::Text(catalog::kTypeValVarchar, "it's")}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("up", 0));
    ASSERT_FALSE(frames.empty());
    EXPECT_NE(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError))
        << ea::Answer(frames);
    EXPECT_NE(Run("SELECT variant FROM sys.statement_stats WHERE plan_name = 'ea_w'")
                  .find("named"),
              std::string::npos);
}

TEST_F(KwpSessionTest, AKeptParsesRefusalNamesTheMarkersByte) {
    // EA-R3: the compile refuses a string against an integer column at the
    // value's byte - on the kept path the `?` the client wrote.
    Handshake();
    const std::string held = "SELECT id FROM t WHERE id = ?";
    Feed(ClientFrameType::kParse, Parse("k", held));
    Feed(ClientFrameType::kBind, Bind("p", "k", {ea::Text(catalog::kTypeValVarchar, "zz")}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_FALSE(frames.empty());
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_NE(err.value().message.find("byte " + std::to_string(held.find('?'))),
              std::string::npos)
        << err.value().message;
}

// ---- EU P3-K: a named statement's key-descent chain, kept and rebound ----

namespace eu {

// `held` with each `?` replaced by its value's literal, for the text path.
std::string Substituted(const std::string& held, const std::vector<std::int64_t>& values) {
    std::string out;
    std::size_t next = 0;
    for (const char ch : held) {
        if (ch == '?' && next < values.size()) {
            out += std::to_string(values[next++]);
        } else {
            out += ch;
        }
    }
    return out;
}

}  // namespace eu

TEST_F(KwpSessionTest, AKeptChainAnswersAsItsTextAcrossValuesAndSchemaChanges) {
    // EU-R1 `[quiet-wrong]`: every execution of a kept chain's statement
    // answers what its text answers on the unnamed statement (a compile),
    // values in and out of the slots' classes, across the DDLs and the
    // session state that change what a compile reads.
    Run("CREATE NAMESPACE ns2");
    Run("CREATE TABLE k1 (id int64, a int64, c int32) SPARE 2");
    Run("CREATE TABLE k2 (id int64, k1_id int64, x int64)");
    Run("CREATE TABLE ns2.k1 (id int64, a int64, c int32)");
    for (int i = 1; i <= 12; ++i) {
        Run("INSERT INTO k1 VALUES (" + std::to_string(i) + ", " + std::to_string(i % 4) + ", " +
            std::to_string(i % 3) + ")");
        Run("INSERT INTO k2 VALUES (" + std::to_string(i) + ", " + std::to_string(13 - i) + ", " +
            std::to_string(i * 10) + ")");
        Run("INSERT INTO ns2.k1 VALUES (" + std::to_string(i) + ", " + std::to_string(100 + i) +
            ", 0)");
    }
    Handshake();
    const std::vector<std::string> held = {
        "SELECT * FROM k1 WHERE id = ?",
        "SELECT a FROM k1 WHERE id = ? AND a = ?",
        "SELECT k1.a, k2.x FROM k2 JOIN k1 ON k2.k1_id = k1.id WHERE k2.id = ?",
        "SELECT k2.x FROM k1 JOIN k2 ON k2.id = k1.id WHERE k1.id = ? AND k2.x = ?",
    };
    for (std::size_t s = 0; s < held.size(); ++s) {
        Feed(ClientFrameType::kParse, Parse("s" + std::to_string(s), held[s]));
    }
    const std::vector<std::int64_t> values = {1,  2,  3, 12, 13, 0, -1, 7,
                                              static_cast<std::int64_t>(kMaxKeystoneId),
                                              static_cast<std::int64_t>(kIdSpaceEnd), 5, 40, 9};
    const std::vector<std::string> between = {
        "",
        "ALTER TABLE k1 ADD COLUMN z int64 NULL",
        "USE ns2",
        "USE public",
        "DROP TABLE k2",
        "CREATE TABLE k2 (x int64, id int64, k1_id int64)",
        "INSERT INTO k2 VALUES (70, 3, 4)",
        "ALTER TABLE k1 DROP COLUMN z",
        "SET JOIN_ORDER planned",
        "CREATE INDEX k1_a ON k1 (a)",
    };
    std::vector<std::vector<std::byte>> stores(2);
    std::size_t executions = 0;
    for (const std::string& change : between) {
        if (!change.empty()) Run(change);
        for (std::size_t s = 0; s < held.size(); ++s) {
            const std::size_t holes = static_cast<std::size_t>(
                std::count(held[s].begin(), held[s].end(), '?'));
            for (std::size_t i = 0; i < values.size(); ++i) {
                std::vector<std::int64_t> bound;
                std::vector<wire::BoundParam> params;
                for (std::size_t h = 0; h < holes; ++h) {
                    bound.push_back(values[(i + h * 3) % values.size()]);
                    params.push_back(ea::Fixed(catalog::kTypeValInt64, stores[h],
                                               static_cast<std::uint64_t>(bound.back()), 8));
                }
                // A refusal may answer the bind or the execute: both compared.
                Feed(ClientFrameType::kParse, Parse("", eu::Substituted(held[s], bound)));
                // Each side ends at a sync: a refusal skips to it (§5).
                std::string want = ea::Answer(Feed(ClientFrameType::kBind, Bind("t", "")));
                want += ea::Answer(Feed(ClientFrameType::kExecute, Execute("t", 0)));
                Feed(ClientFrameType::kSync, {});
                std::string got = ea::Answer(
                    Feed(ClientFrameType::kBind, Bind("kp", "s" + std::to_string(s), params)));
                got += ea::Answer(Feed(ClientFrameType::kExecute, Execute("kp", 0)));
                Feed(ClientFrameType::kSync, {});
                EXPECT_EQ(got, want) << held[s] << " after '" << change << "' with "
                                     << eu::Substituted(held[s], bound);
                ++executions;
            }
        }
    }
    // The comparisons above ran through kept chains: a quarter of the
    // executions at least, the rest out-of-class values (4 of the 13 a
    // tuple key slot refuses), the compile after each change and the
    // statements a change leaves refused (208 of 520 when written).
    EXPECT_GT(dispatcher_->kept_chains_served(), executions / 4);
}

TEST_F(KwpSessionTest, AKeptChainRefusesAWrappedValueAsItsTextDoes) {
    // EU-R1 `[quiet-wrong]`: a `uint64` value past int64 binds as digits that
    // wrap in the lexer. The text is refused `OutOfRange` against the `int64`
    // column; a kept chain rebound with the wrapped `int_val` would instead
    // compare a value the client never sent and answer its row.
    Run("CREATE TABLE w1 (id int64, a int64)");
    Run("INSERT INTO w1 VALUES (1, 5), (2, -9223372036854775807)");
    Handshake();
    Feed(ClientFrameType::kParse, Parse("w", "SELECT id FROM w1 WHERE id = ? AND a = ?"));
    std::vector<std::vector<std::byte>> stores(2);
    const auto run_kept = [&](std::uint64_t id, std::uint32_t a_type, std::uint64_t a) {
        std::string got = ea::Answer(Feed(
            ClientFrameType::kBind,
            Bind("wp", "w",
                 {ea::Fixed(catalog::kTypeValInt64, stores[0], id, 8),
                  ea::Fixed(a_type, stores[1], a, 8)})));
        got += ea::Answer(Feed(ClientFrameType::kExecute, Execute("wp", 0)));
        Feed(ClientFrameType::kSync, {});
        return got;
    };
    (void)run_kept(1, catalog::kTypeValInt64, 5);  // compiles and keeps
    (void)run_kept(1, catalog::kTypeValInt64, 5);  // served
    ASSERT_GT(dispatcher_->kept_chains_served(), 0u);
    // 2^63 + 1 wraps to -9223372036854775807, row 2's `a`.
    const std::uint64_t wrapped = (std::uint64_t{1} << 63) + 1;
    Feed(ClientFrameType::kParse,
         Parse("", "SELECT id FROM w1 WHERE id = 2 AND a = " + std::to_string(wrapped)));
    std::string want = ea::Answer(Feed(ClientFrameType::kBind, Bind("t", "")));
    want += ea::Answer(Feed(ClientFrameType::kExecute, Execute("t", 0)));
    Feed(ClientFrameType::kSync, {});
    EXPECT_EQ(run_kept(2, catalog::kTypeValUint64, wrapped), want);
}

TEST_F(KwpSessionTest, AChainOutsideTheKeyDescentShapeIsNeverKept) {
    // EU-Q10 (a): a value that is shape anywhere - a list, a range, an
    // `int32` column's coercion, an embedded key's code - keeps no chain.
    Run("CREATE TABLE n1 (id int64, a int64, c int32)");
    Run("INSERT INTO n1 VALUES (1, 1, 1), (2, 2, 2), (3, 3, 3)");
    Run("CREATE TABLE e1 (a int32, b int32, v int64, PRIMARY KEY (a, b BITS 20)) BTREE");
    Run("INSERT INTO e1 VALUES (1, 1, 10), (1, 2, 20)");
    Handshake();
    const std::vector<std::pair<std::string, std::size_t>> held = {
        {"SELECT * FROM n1 WHERE id IN (?, ?)", 2},
        {"SELECT * FROM n1 WHERE id >= ? AND id <= ?", 2},
        {"SELECT * FROM n1 WHERE id = ? AND c = ?", 2},
        {"SELECT v FROM e1 WHERE a = ? AND b = ?", 2},
        {"SELECT * FROM n1 WHERE a = ?", 1},
    };
    std::vector<std::vector<std::byte>> stores(2);
    for (std::size_t s = 0; s < held.size(); ++s) {
        Feed(ClientFrameType::kParse, Parse("n" + std::to_string(s), held[s].first));
        for (std::int64_t v = 1; v <= 3; ++v) {
            std::vector<wire::BoundParam> params;
            for (std::size_t h = 0; h < held[s].second; ++h) {
                params.push_back(ea::Fixed(catalog::kTypeValInt64, stores[h],
                                           static_cast<std::uint64_t>(v), 8));
            }
            Feed(ClientFrameType::kBind, Bind("np", "n" + std::to_string(s), params));
            Feed(ClientFrameType::kExecute, Execute("np", 0));
        }
    }
    EXPECT_EQ(dispatcher_->kept_chains_served(), 0u);
}

TEST_F(KwpSessionTest, ADeclinedShapeIsSkippedUntilTheCatalogMoves) {
    // EU-S2c: a value out of its slot's class is no decline and evicts no
    // kept chain; four shape declines in a row under one catalog state (a
    // negative tuple key compiles a walk) skip the shape check until a DDL
    // moves the catalog.
    Run("CREATE TABLE d1 (id int64, a int64)");
    Run("INSERT INTO d1 VALUES (1, 1), (2, 2), (3, 3)");
    Handshake();
    std::vector<std::byte> store;
    const auto run = [&](const char* stmt, std::int64_t v) {
        Feed(ClientFrameType::kBind,
             Bind("dp", stmt,
                  {ea::Fixed(catalog::kTypeValInt64, store, static_cast<std::uint64_t>(v), 8)}));
        Feed(ClientFrameType::kExecute, Execute("dp", 0));
        Feed(ClientFrameType::kSync, {});
    };
    Feed(ClientFrameType::kParse, Parse("a", "SELECT * FROM d1 WHERE id = ?"));
    run("a", 0);  // out of class, compiled: no decline
    run("a", 1);  // kept
    run("a", 0);  // out of class: compiled, the kept chain stays
    run("a", 2);  // served
    run("a", 3);  // served
    EXPECT_EQ(dispatcher_->kept_chains_served(), 2u);
    Feed(ClientFrameType::kParse, Parse("b", "SELECT * FROM d1 WHERE id = ?"));
    for (int i = 0; i < 4; ++i) run("b", -1);  // a walk: four shape declines
    run("b", 1);
    run("b", 2);
    EXPECT_EQ(dispatcher_->kept_chains_served(), 2u) << "skipped under one catalog state";
    Run("CREATE TABLE d2 (id int64)");  // the catalog moves
    run("b", 1);  // checked again, kept
    run("b", 2);  // served
    EXPECT_EQ(dispatcher_->kept_chains_served(), 3u);
    // EU-Q11 (b): with no DDL, the skip lapses once in 64 executions.
    Feed(ClientFrameType::kParse, Parse("c", "SELECT * FROM d1 WHERE id = ?"));
    for (int i = 0; i < 4; ++i) run("c", -1);
    for (int i = 0; i < 63; ++i) run("c", 1);  // skipped
    EXPECT_EQ(dispatcher_->kept_chains_served(), 3u);
    run("c", 1);  // the lapse: checked again, kept
    run("c", 2);  // served
    EXPECT_EQ(dispatcher_->kept_chains_served(), 4u);
}

TEST_F(KwpSessionTest, APreparedStatementKeepsItsTextsPatternIdAndStatementKey) {
    // EA-R2: the `pattern_id` a PARSE answers, and the shape the statement is
    // counted under, are the text's on both paths.
    Handshake();
    auto text = Feed(ClientFrameType::kParse, Parse("", "SELECT id FROM t WHERE id = 20"));
    auto held = Feed(ClientFrameType::kParse, Parse("k", "SELECT id FROM t WHERE id = ?"));
    ASSERT_EQ(text.size(), 1u);
    ASSERT_EQ(held.size(), 1u);
    EXPECT_EQ(text[0].payload, held[0].payload) << "one pattern_id";
}

// BW-S6 (BW-Q12.11 of `instructions/v3.3.0/workorder-bw-instant-add-drop-column.md`):
// a prepared column-listed INSERT takes its `?` in VALUES through the same
// substitution as every other statement, and each value lands in its named
// column.
TEST_F(KwpSessionTest, APreparedColumnListedInsertBindsItsValues) {
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "INSERT INTO t (name, v) VALUES (?, ?)"));
    const std::string name = "delta";
    std::vector<std::byte> v(4);
    v[0] = static_cast<std::byte>(40);
    wire::BoundParam a;
    a.type_oid = catalog::kTypeValVarchar;
    a.bytes = std::span<const std::byte>(reinterpret_cast<const std::byte*>(name.data()),
                                         name.size());
    wire::BoundParam b;
    b.type_oid = catalog::kTypeValInt32;
    b.bytes = std::span<const std::byte>(v);
    Feed(ClientFrameType::kBind, Bind("p", "s", {a, b}));
    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_FALSE(frames.empty());
    EXPECT_NE(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    EXPECT_EQ(Run("SELECT v, name FROM t WHERE name = 'delta'"), "v,name\\n40,delta");
}

TEST_F(KwpSessionTest, AParameterCountThatDisagreesWithThePlaceholdersIsRefused) {
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id FROM t WHERE v = ? AND id = ?"));
    const std::int32_t v = 20;
    std::vector<std::byte> bytes(4);
    bytes[0] = static_cast<std::byte>(v);
    wire::BoundParam p;
    p.type_oid = catalog::kTypeValInt32;
    p.bytes = std::span<const std::byte>(bytes);
    auto frames = Feed(ClientFrameType::kBind, Bind("p", "s", {p}));
    ASSERT_EQ(frames.size(), 1u);
    EXPECT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
}

// PLAN-AG-001-Q4: a plan's bound is written in the plan. A bind pastes its
// value into the text, so the `?` is refused before one can be.
TEST_F(KwpSessionTest, ABoundCapIsRefusedAtTheParse) {
    Handshake();
    for (const char* sql :
         {"SELECT id FROM t WHERE v = ? PLAN (ACCESS t INDEX CAP ?)",
          "SELECT id FROM t WHERE v = 1 PLAN STRICT (ACCESS t INDEX i (PROBE) cap -- n\n ?)",
          "SELECT id FROM t WHERE v = 1 PLAN (ACCESS t INDEX CAP 5?)",
          "CREATE PLAN p FOR SELECT id FROM t WHERE v = 1 VARIANT a ELSE ORDER (t) "
          "ACCESS t INDEX CAP ?"}) {
        for (const char* name : {"", "s"}) {
            auto frames = Feed(ClientFrameType::kParse, Parse(name, sql));
            ASSERT_EQ(frames.size(), 1u) << sql;
            ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError)) << sql;
            auto err = wire::DecodeError(frames[0].payload);
            ASSERT_TRUE(err.ok());
            EXPECT_NE(err.value().message.find("written in the plan (byte " +
                                               std::to_string(std::string(sql).rfind('?')) + ")"),
                      std::string::npos)
                << err.value().message;
            Feed(ClientFrameType::kSync, {});
        }
    }
    // The statement's own parameters beside a written bound are its own, and a
    // column may be named `cap`.
    for (const char* sql : {"SELECT id FROM t WHERE v = ? PLAN (ACCESS t INDEX CAP 5)",
                            "SELECT id FROM t WHERE cap = ? PLAN (ORDER (t))"}) {
        auto frames = Feed(ClientFrameType::kParse, Parse("s", sql));
        ASSERT_EQ(frames.size(), 1u) << sql;
        EXPECT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kParseOk)) << sql;
    }
}

TEST_F(KwpSessionTest, ANamedStatementEndingInsideAStringIsRefusedAtTheBind) {
    // The lexer reads the open literal to the end, so a parse is kept; the
    // bind refuses it as the text path's scan does.
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id FROM t WHERE v = ? AND name = 'x"));
    std::vector<std::byte> bytes(4);
    wire::BoundParam p;
    p.type_oid = catalog::kTypeValInt32;
    p.bytes = std::span<const std::byte>(bytes);
    auto frames = Feed(ClientFrameType::kBind, Bind("p", "s", {p}));
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_NE(err.value().message.find("ends inside a string literal"), std::string::npos)
        << err.value().message;
}

// ---- P10: portals and streaming (§7, §15-4) -----------------------------

TEST_F(KwpSessionTest, MaxRowsZeroDeliversEverythingInOneGo) {
    Handshake();
    auto frames = RunStatement("SELECT id, v FROM t", /*max_rows=*/0);
    EXPECT_EQ(Only(std::move(frames), ServerFrameType::kPortalSuspended).size(), 0u);
}

TEST_F(KwpSessionTest, ASuspendedPortalResumesOnContinueAndThenCompletes) {
    // Three rows in one batch is the ordinary case, so suspension needs a
    // result set wider than one batch. The batch target is a size, so the
    // rows have to be many rather than wide - and this is the one place the
    // fixture builds a second relation, because the shared one is fixed.
    Handshake();
    ASSERT_EQ(Run("CREATE TABLE wide (id int64, note varchar)").substr(0, 7), "CREATED");
    const std::string note(120, 'x');
    for (int i = 0; i < 600; ++i) {
        ASSERT_EQ(Run("INSERT INTO wide VALUES ('" + note + "')").substr(0, 8), "INSERTED");
    }
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id, note FROM wide"));
    Feed(ClientFrameType::kBind, Bind("p", "s"));

    // A quota below the row count suspends after the first batch.
    auto first = Feed(ClientFrameType::kExecute, Execute("p", 1));
    ASSERT_GE(first.size(), 2u);
    EXPECT_EQ(first[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    EXPECT_EQ(first.back().type, static_cast<std::uint8_t>(ServerFrameType::kPortalSuspended))
        << "600 rows of 120 bytes cross the batch target, so a quota of 1 leaves\n"
           "rows behind";

    std::size_t batches = Only(first, ServerFrameType::kRowBatch).size();
    while (true) {
        auto more = Feed(ClientFrameType::kContinue, Execute("p", 1));
        batches += Only(more, ServerFrameType::kRowBatch).size();
        ASSERT_FALSE(more.empty());
        if (more.back().type == static_cast<std::uint8_t>(ServerFrameType::kComplete)) break;
        ASSERT_EQ(more.back().type,
                  static_cast<std::uint8_t>(ServerFrameType::kPortalSuspended));
    }
    EXPECT_GT(batches, 1u) << "the whole result crossed a batch boundary, which is the point";
}

TEST_F(KwpSessionTest, ExecutingAPortalTwiceIsRefusedRatherThanReRunningTheStatement) {
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "INSERT INTO t VALUES (99, 'x')"));
    Feed(ClientFrameType::kBind, Bind("p", "s"));
    ASSERT_EQ(Feed(ClientFrameType::kExecute, Execute("p", 0))[0].type,
              static_cast<std::uint8_t>(ServerFrameType::kComplete));

    auto again = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_EQ(again.size(), 1u);
    EXPECT_EQ(again[0].type, static_cast<std::uint8_t>(ServerFrameType::kError))
        << "re-executing a portal would be a second write";
}

TEST_F(KwpSessionTest, APortalIdleBeyondTheTimeoutIsReleased) {
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id FROM t"));
    Feed(ClientFrameType::kBind, Bind("p", "s"));
    ASSERT_EQ(session_->portal_count(), 1u);

    // **Only on the injected clock** (§15-4): one nanosecond short does
    // nothing, which is what makes the timeout a decision rather than a
    // race.
    clock_.Advance(kPortalIdleTimeoutNs - 1);
    session_->ExpireIdlePortals();
    EXPECT_EQ(session_->portal_count(), 1u);

    clock_.Advance(1);
    session_->ExpireIdlePortals();
    EXPECT_EQ(session_->portal_count(), 0u);

    // **Not "unknown portal"** (§7, §11): the client did hold it and was
    // too slow, and the spec answers that `RESOURCE_EXHAUSTED` with its own
    // detail because the client's fix differs from a misspelled name.
    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_EQ(frames.size(), 1u);
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kResourceExhausted);
    EXPECT_EQ(err.value().detail_code(),
              static_cast<std::uint16_t>(wire::ResourceDetail::kPortalIdleTimeout));
}

TEST_F(KwpSessionTest, AnUnnamedPortalIsReleasedAtTheTimeoutAsANamedOneIs) {
    // AUDIT_001 07-2: the running portal's name was an empty string while no
    // statement ran, which is the unnamed portal's own.
    Handshake();
    Feed(ClientFrameType::kParse, Parse("", "SELECT id FROM t"));
    Feed(ClientFrameType::kBind, Bind("", ""));
    auto frames = Feed(ClientFrameType::kExecute, Execute("", 1));
    ASSERT_FALSE(frames.empty());
    ASSERT_EQ(frames.back().type, static_cast<std::uint8_t>(ServerFrameType::kPortalSuspended));
    EXPECT_TRUE(session_->holds_live_portal());
    clock_.Advance(kPortalIdleTimeoutNs);
    session_->ExpireIdlePortals();
    EXPECT_EQ(session_->portal_count(), 0u);
    EXPECT_FALSE(session_->holds_live_portal()) << "the idle-session sweep reads this";
    frames = Feed(ClientFrameType::kContinue, Execute("", 1));
    ASSERT_EQ(frames.size(), 1u);
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().detail_code(),
              static_cast<std::uint16_t>(wire::ResourceDetail::kPortalIdleTimeout));
}

TEST_F(KwpSessionTest, ASpentPortalKeepsNoneOfTheRowsItDelivered) {
    // AUDIT_001 07-9. Sorted, so nothing streams and the sink holds it all.
    Handshake();
    ASSERT_EQ(Run("CREATE TABLE big (id int64, note varchar)").substr(0, 7), "CREATED");
    const std::string note(200'000, 'x');
    for (int i = 0; i < 40; ++i) {
        ASSERT_EQ(Run("INSERT INTO big VALUES ('" + note + "')").substr(0, 8), "INSERTED");
    }
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id, note FROM big ORDER BY note, id"));
    // Once first, so what the engine keeps of a run is in `before`.
    Feed(ClientFrameType::kBind, Bind("warm", "s"));
    Feed(ClientFrameType::kExecute, Execute("warm", 0));
    Feed(ClientFrameType::kClose, Handle(2, "warm"));
    Feed(ClientFrameType::kBind, Bind("p", "s"));
    const auto in_use = [] {
        const struct mallinfo2 m = ::mallinfo2();
        return m.uordblks + m.hblkhd;
    };
    const std::size_t before = in_use();
    EXPECT_EQ(Only(Feed(ClientFrameType::kExecute, Execute("p", 0)), ServerFrameType::kComplete)
                  .size(),
              1u);
    EXPECT_LT(in_use(), before + 4'000'000) << "an 8 MB result outlived its S_COMPLETE";
    // The description outlives the rows: a spent portal is still described.
    auto desc = Feed(ClientFrameType::kDescribe, Handle(2, "p"));
    ASSERT_EQ(desc.size(), 1u);
    EXPECT_EQ(desc[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
}

TEST_F(KwpSessionTest, AnAuthenticatedHelloAnswersTheNegotiatedVersion) {
    // AUDIT_001 07-13: the server's own maximum was answered, which differs
    // from the common version once a second one exists.
    class Admit final : public AuthGate {
        Result OnLine(std::string_view) override {
            Result r;
            r.reply = "AUTH OK";
            r.authenticated = true;
            r.username = "u";
            r.role = Role::kAdmin;
            return r;
        }
    };
    Session engine;
    wire::HandshakeConfig config;
    config.capabilities = wire::kServerCapabilities;
    config.max_version = 2;
    KwpSession session(engine, config);
    session.set_auth_gate(std::make_unique<Admit>());
    wire::ClientHello hello;
    hello.min_version = 1;
    hello.max_version = 1;
    hello.auth_method = wire::kAuthScramSha256;
    std::vector<std::byte> out;
    (void)session.OnFrame({static_cast<std::uint8_t>(ClientFrameType::kHello), 0,
                           wire::EncodeClientHello(hello)},
                          out);
    wire::PayloadWriter w;
    w.Text("x");
    (void)session.OnFrame({static_cast<std::uint8_t>(ClientFrameType::kAuth), 0, w.Take()}, out);
    auto frames = Only(Decode(out), ServerFrameType::kHello);
    ASSERT_EQ(frames.size(), 1u);
    auto answered = wire::DecodeServerHello(frames[0].payload);
    ASSERT_TRUE(answered.ok());
    EXPECT_EQ(answered.value().version, 1u);
}

TEST_F(KwpSessionTest, APortalWhoseStatementIsRunningIsNotIdle) {
    // A statement parked on a wait (group commit, a lock) holds its
    // portal's sink and needs the portal to answer at completion. The sweep
    // must not release it however long the statement takes: that freed the
    // sink under the parked statement and dropped a committed write's reply.
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id FROM t"));
    Feed(ClientFrameType::kBind, Bind("p", "s"));

    std::vector<std::byte> out;
    FrameAction action = session_->OnFrame(
        wire::DecodedFrame{static_cast<std::uint8_t>(ClientFrameType::kExecute), 0,
                           Execute("p", 0)},
        out);
    ASSERT_TRUE(action.dispatch);
    clock_.Advance(kPortalIdleTimeoutNs);
    session_->ExpireIdlePortals();
    EXPECT_EQ(session_->portal_count(), 1u) << "a running statement's portal is not idle";

    session_->session().set_result_sink(action.sink);
    DispatchOutcome outcome = dispatcher_->Dispatch(action.sql, &session_->session());
    session_->session().set_result_sink(nullptr);
    session_->OnStatementComplete(outcome, out);
    auto frames = Decode(out);
    ASSERT_FALSE(frames.empty());
    EXPECT_EQ(frames.back().type, static_cast<std::uint8_t>(ServerFrameType::kComplete))
        << "the statement's reply reaches the client";

    // Its idleness counts from the completion, not from the C_EXECUTE.
    session_->ExpireIdlePortals();
    EXPECT_EQ(session_->portal_count(), 1u);
}

TEST_F(KwpSessionTest, ClosingItsStatementForgetsAnExpiredPortal) {
    // "Bind it again" is advice a client cannot follow once the statement is
    // gone, so the name answers as unknown, as it would had it not expired.
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id FROM t"));
    Feed(ClientFrameType::kBind, Bind("p", "s"));
    clock_.Advance(kPortalIdleTimeoutNs);
    session_->ExpireIdlePortals();
    Feed(ClientFrameType::kClose, Handle(1, "s"));

    auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_EQ(frames.size(), 1u);
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kProtocol);
    EXPECT_EQ(err.value().detail_code(),
              static_cast<std::uint16_t>(wire::ProtocolDetail::kUnknownPortal));
}

TEST_F(KwpSessionTest, AnExpiredPortalNameIsForgottenOnceItIsBoundOrClosedAgain) {
    // The timeout answer is about a portal the client held; a name bound
    // afresh is a new portal, and a closed one is one the client let go.
    Handshake();
    Feed(ClientFrameType::kParse, Parse("s", "SELECT id FROM t"));
    Feed(ClientFrameType::kBind, Bind("p", "s"));
    Feed(ClientFrameType::kBind, Bind("q", "s"));
    clock_.Advance(kPortalIdleTimeoutNs);
    session_->ExpireIdlePortals();
    ASSERT_EQ(session_->portal_count(), 0u);

    Feed(ClientFrameType::kBind, Bind("p", "s"));
    auto rebound = Feed(ClientFrameType::kExecute, Execute("p", 0));
    ASSERT_FALSE(rebound.empty());
    EXPECT_NE(rebound[0].type, static_cast<std::uint8_t>(ServerFrameType::kError))
        << "a rebound name is a live portal";

    Feed(ClientFrameType::kClose, Handle(2, "q"));
    auto closed = Feed(ClientFrameType::kExecute, Execute("q", 0));
    ASSERT_EQ(closed.size(), 1u);
    auto err = wire::DecodeError(closed[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kProtocol);
    EXPECT_EQ(err.value().detail_code(),
              static_cast<std::uint16_t>(wire::ProtocolDetail::kUnknownPortal));
}

// ---- P11: transaction and durability frames (§9) ------------------------

TEST_F(KwpSessionTest, TheTransactionFramesOpenCommitAndAbort) {
    Handshake();
    auto begun = Feed(ClientFrameType::kTxnBegin,
                      U8Payload(static_cast<std::uint8_t>(wire::DurabilityLevel::kStrict)));
    ASSERT_EQ(begun.size(), 1u);
    ASSERT_EQ(begun[0].type, static_cast<std::uint8_t>(ServerFrameType::kTxnOk));
    EXPECT_EQ(begun[0].flags, 0) << "strict is not relaxed";
    EXPECT_TRUE(session_->session().in_explicit_txn());
    ASSERT_TRUE(session_->session().txn_durability().has_value());
    EXPECT_EQ(*session_->session().txn_durability(), wal::DurabilityClass::kStrict);

    // `S_READY` mirrors the state (§3).
    auto ready = Feed(ClientFrameType::kSync, {});
    ASSERT_EQ(ready.size(), 1u);
    EXPECT_EQ(std::to_integer<std::uint8_t>(ready[0].payload[0]),
              static_cast<std::uint8_t>(Session::State::kInTxn));

    auto committed = Feed(ClientFrameType::kTxnCommit, {});
    ASSERT_EQ(committed.size(), 1u);
    EXPECT_EQ(committed[0].type, static_cast<std::uint8_t>(ServerFrameType::kTxnOk));
    EXPECT_FALSE(session_->session().in_explicit_txn());

    Feed(ClientFrameType::kTxnBegin,
         U8Payload(static_cast<std::uint8_t>(wire::DurabilityLevel::kSessionDefault)));
    auto aborted = Feed(ClientFrameType::kTxnAbort, {});
    ASSERT_EQ(aborted.size(), 1u);
    EXPECT_EQ(aborted[0].type, static_cast<std::uint8_t>(ServerFrameType::kTxnOk));
    EXPECT_FALSE(session_->session().in_explicit_txn());
}

TEST_F(KwpSessionTest, TheRelaxedFlagRidesTheClassTheCommitActuallyUsed) {
    Handshake();
    // The fixture's server default *is* relaxed, so a session-default
    // transaction is the case where the flag cannot be read off the byte
    // the client sent - which is exactly why it is not read off it.
    Feed(ClientFrameType::kTxnBegin,
         U8Payload(static_cast<std::uint8_t>(wire::DurabilityLevel::kSessionDefault)));
    auto committed = Feed(ClientFrameType::kTxnCommit, {});
    ASSERT_EQ(committed.size(), 1u);
    EXPECT_EQ(committed[0].flags, 0x1)
        << "D3's ack semantics differ, and an audit log has to be able to tell";

    Feed(ClientFrameType::kTxnBegin,
         U8Payload(static_cast<std::uint8_t>(wire::DurabilityLevel::kGroup)));
    auto grouped = Feed(ClientFrameType::kTxnCommit, {});
    ASSERT_EQ(grouped.size(), 1u);
    EXPECT_EQ(grouped[0].flags, 0) << "the override outranks the server's class";
}

TEST_F(KwpSessionTest, AnUnknownDurabilityByteIsRefused) {
    Handshake();
    auto frames = Feed(ClientFrameType::kTxnBegin, U8Payload(9));
    ASSERT_EQ(frames.size(), 1u);
    EXPECT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    EXPECT_FALSE(session_->session().in_explicit_txn());
}

TEST_F(KwpSessionTest, TheAccessByteOpensReadOnlyOrReadWriteAndAnUnknownOneIsRefused) {
    // FB-S4 (KG-272): `C_TXN_BEGIN{durability, access}`, offered under
    // `kTxnAccess`. One byte is the session default, as before.
    Handshake();
    const auto begin = [&](std::uint8_t durability, std::uint8_t access) {
        wire::PayloadWriter w;
        w.U8(durability);
        w.U8(access);
        return Feed(ClientFrameType::kTxnBegin, w.Take());
    };
    auto ro = begin(static_cast<std::uint8_t>(wire::DurabilityLevel::kStrict),
                    static_cast<std::uint8_t>(wire::AccessMode::kReadOnly));
    ASSERT_EQ(ro.size(), 1u);
    ASSERT_EQ(ro[0].type, static_cast<std::uint8_t>(ServerFrameType::kTxnOk));
    EXPECT_TRUE(session_->session().in_read_only_txn());
    // CS-Q10 (a): a read-only transaction's durability is accepted and
    // binds nothing.
    EXPECT_FALSE(session_->session().txn_durability().has_value());
    auto refused = RunStatement("UPDATE t SET v = 1 WHERE id = 1");
    ASSERT_FALSE(refused.empty());
    EXPECT_EQ(refused.back().type, static_cast<std::uint8_t>(ServerFrameType::kError));
    Feed(ClientFrameType::kSync, {});  // an error skips to the next sync (§4)
    Feed(ClientFrameType::kTxnAbort, {});

    auto rw = begin(0, static_cast<std::uint8_t>(wire::AccessMode::kReadWrite));
    ASSERT_EQ(rw.size(), 1u);
    ASSERT_EQ(rw[0].type, static_cast<std::uint8_t>(ServerFrameType::kTxnOk));
    EXPECT_TRUE(session_->session().in_explicit_txn());
    EXPECT_FALSE(session_->session().in_read_only_txn());
    Feed(ClientFrameType::kTxnAbort, {});

    auto bad = begin(0, 7);
    ASSERT_EQ(bad.size(), 1u);
    EXPECT_EQ(bad[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    EXPECT_FALSE(session_->session().in_explicit_txn());
}

TEST_F(KwpSessionTest, AFailedTransactionAdmitsOnlyItsWayOutAndSaysSoInReady) {
    Handshake();
    Feed(ClientFrameType::kTxnBegin,
         U8Payload(static_cast<std::uint8_t>(wire::DurabilityLevel::kSessionDefault)));
    auto failed = RunStatement("INSERT INTO no_such_relation VALUES (1)");
    ASSERT_EQ(failed.size(), 1u);
    ASSERT_EQ(failed[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));

    auto ready = Feed(ClientFrameType::kSync, {});
    ASSERT_EQ(ready.size(), 1u);
    EXPECT_EQ(std::to_integer<std::uint8_t>(ready[0].payload[0]),
              static_cast<std::uint8_t>(Session::State::kFailedTxn));

    auto aborted = Feed(ClientFrameType::kTxnAbort, {});
    ASSERT_EQ(aborted.size(), 1u);
    EXPECT_EQ(aborted[0].type, static_cast<std::uint8_t>(ServerFrameType::kTxnOk));
    EXPECT_FALSE(session_->session().in_explicit_txn());
}

// ---- P14's flag, observed where §10 says it is --------------------------

TEST_F(KwpSessionTest, ACancelIsObservedAtTheNextFrame) {
    Handshake();
    session_->RequestCancel();
    auto frames = Feed(ClientFrameType::kPing, {});
    ASSERT_EQ(frames.size(), 1u);
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kCancelled);

    // One cancel cancels one statement: the session recovers at its sync.
    ASSERT_EQ(Feed(ClientFrameType::kSync, {}).size(), 1u);
    EXPECT_EQ(RunStatement("SELECT id FROM t").size(), 3u);
}

TEST_F(KwpSessionTest, ACancelMeetingACSyncRefusesItAndStillAnswersTheBarrier) {
    // A client that pipelined `EXECUTE, SYNC` has its cancel taken at the
    // `C_SYNC`: the refusal is sent, and so is the barrier's `S_READY` -
    // §3 item 4's "after every C_SYNC" - with nothing left skipped.
    Handshake();
    session_->RequestCancel();
    const auto frames = Feed(ClientFrameType::kSync, {});
    ASSERT_EQ(frames.size(), 2u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kCancelled);
    EXPECT_EQ(frames[1].type, static_cast<std::uint8_t>(ServerFrameType::kReady));

    // Not skipping: the next frame is answered, with no second sync.
    const auto pong = Feed(ClientFrameType::kPing, {});
    ASSERT_EQ(pong.size(), 1u);
    EXPECT_EQ(pong[0].type, static_cast<std::uint8_t>(ServerFrameType::kPong));
    EXPECT_EQ(RunStatement("SELECT id FROM t").size(), 3u);
}

// ---- BA-S15: the cancel connection --------------------------------------

TEST_F(KwpSessionTest, ACancelConnectionSetsTheNamedSessionsFlagSilentlyAndCloses) {
    Handshake();
    CancelRegistry registry;
    registry.Register(0x1111, 0x2222, session_->session().cancel_flag());

    // A second connection whose first frame is `C_CANCEL`.
    Session cancel_engine;
    wire::HandshakeConfig config;
    config.capabilities = wire::kServerCapabilities;
    KwpSession canceller(cancel_engine, config);
    canceller.set_cancel_registry(&registry);
    const auto send = [&](std::uint64_t key) {
        std::vector<std::byte> out;
        const FrameAction action = canceller.OnFrame(
            wire::DecodedFrame{static_cast<std::uint8_t>(ClientFrameType::kCancel), 0,
                               wire::EncodeCancelRequest({0x1111, key})},
            out);
        EXPECT_TRUE(action.close);
        EXPECT_TRUE(out.empty()) << "a cancel is answered with nothing, hit or miss";
    };
    send(0x2223);
    EXPECT_FALSE(session_->session().cancel_flag()->load()) << "a wrong key is ignored";
    send(0x2222);
    EXPECT_TRUE(session_->session().cancel_flag()->load());

    // Observed at the target's next frame, as any cancel between statements.
    auto frames = Feed(ClientFrameType::kPing, {});
    ASSERT_EQ(frames.size(), 1u);
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kCancelled);
}

TEST_F(KwpSessionTest, ACancelFrameWithNoRegistryIsAnUnexpectedFirstFrame) {
    std::vector<std::byte> out;
    const FrameAction action = session_->OnFrame(
        wire::DecodedFrame{static_cast<std::uint8_t>(ClientFrameType::kCancel), 0,
                           wire::EncodeCancelRequest({0x1111, 0x2222})},
        out);
    EXPECT_TRUE(action.close);
    auto frames = Decode(out);
    ASSERT_EQ(frames.size(), 1u);
    auto err = wire::DecodeError(frames[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kProtocol);
}

TEST_F(KwpSessionTest, TerminateClosesInEveryPhase) {
    EXPECT_TRUE(Feed(ClientFrameType::kTerminate, {}).empty());
    EXPECT_TRUE(closed_);
}

// ---- DJ-S2: a session handed back clean -----------------------------------
//
// `docs/spec/protocol.md` §3, §10. `RESET SESSION` returns a session to a
// new connection's settings, and `S_READY` says - to a client that offered
// `SESSION_DEFAULTS` - whether it stands at them.

constexpr std::uint64_t kOffersSessionDefaults =
    static_cast<std::uint64_t>(wire::Capability::kSessionDefaults);

// A `C_HELLO` offering `capabilities`.
std::vector<std::byte> HelloOffering(std::uint64_t capabilities) {
    wire::ClientHello h;
    h.client_name = "test";
    h.capabilities = capabilities;
    return wire::EncodeClientHello(h);
}

// Whether `frames` ends in an `S_READY` carrying the session-default flag.
::testing::AssertionResult SaysDefault(const std::vector<wire::DecodedFrame>& frames) {
    if (frames.empty() ||
        frames.back().type != static_cast<std::uint8_t>(ServerFrameType::kReady)) {
        return ::testing::AssertionFailure() << "no S_READY";
    }
    if ((frames.back().flags & wire::kReadySessionDefaults) == 0) {
        return ::testing::AssertionFailure() << "S_READY without the session-default flag";
    }
    return ::testing::AssertionSuccess();
}

TEST_F(KwpSessionTest, ReadySaysTheSessionIsAtItsDefaultsOnlyToAClientThatOfferedTheBit) {
    // A flag on an existing frame, so a client that did not ask for it is
    // sent the frame it always was.
    auto plain = Feed(ClientFrameType::kHello, Hello());
    ASSERT_EQ(plain.size(), 2u);
    EXPECT_FALSE(SaysDefault(plain));
    EXPECT_EQ(plain.back().flags, 0u);
    EXPECT_FALSE(SaysDefault(Feed(ClientFrameType::kSync, {})));
    EXPECT_TRUE(session_->AtDefaults()) << "the session is at its defaults all the same";
}

TEST_F(KwpSessionTest, EverySettingLeftBehindClearsTheFlagAndResetSessionRestoresIt) {
    // DJ-R8 `[quiet-wrong]`: no session reads as clean with one item left.
    // Each item a client can leave on a connection, one at a time: the flag
    // goes, `RESET SESSION` brings it back, and the item is at its default.
    ASSERT_EQ(Run("CREATE NAMESPACE app").rfind("ERR", 0), std::string::npos);
    auto hello = Feed(ClientFrameType::kHello, HelloOffering(kOffersSessionDefaults));
    ASSERT_TRUE(SaysDefault(hello));
    auto decoded = wire::DecodeServerHello(hello[0].payload);
    ASSERT_TRUE(decoded.ok());
    EXPECT_EQ(decoded.value().capabilities, kOffersSessionDefaults)
        << "S_HELLO carries the intersection";

    const auto sync = [&] { return Feed(ClientFrameType::kSync, {}); };
    // One statement through the unnamed statement and the unnamed portal,
    // both closed behind it - so what a cell leaves is the setting alone,
    // and the flag's answer is about the setting.
    const auto exec = [&](const std::string& sql) {
        (void)Feed(ClientFrameType::kParse, Parse("", sql));
        (void)Feed(ClientFrameType::kBind, Bind("", ""));
        auto frames = Feed(ClientFrameType::kExecute, Execute("", 0));
        (void)Feed(ClientFrameType::kClose, Handle(2, ""));
        (void)Feed(ClientFrameType::kClose, Handle(1, ""));
        return frames;
    };
    struct Item {
        const char* what;
        std::function<void()> leave;
        std::function<bool()> at_default;
    };
    Session& engine = session_->session();
    const Item items[] = {
        {"the isolation level", [&] { (void)exec("SET ISOLATION LEVEL repeatable read"); },
         [&] { return engine.isolation() == txn::IsolationLevel::kReadCommitted; }},
        {"the namespace", [&] { (void)exec("USE app"); },
         [&] { return engine.default_namespace() == catalog::kNamespacePublic; }},
        {"the durability rung", [&] { (void)exec("SET DURABILITY strict"); },
         [&] { return !engine.durability().has_value(); }},
        {"the priority level", [&] { (void)exec("SET PRIORITY analytic"); },
         [&] { return engine.priority() == Priority::kNormal; }},
        {"a named statement",
         [&] { (void)Feed(ClientFrameType::kParse, Parse("kept", "SELECT id FROM t")); },
         [&] { return session_->statement_count() == 0; }},
        {"a named portal",
         [&] {
             (void)Feed(ClientFrameType::kParse, Parse("", "SELECT id FROM t"));
             (void)Feed(ClientFrameType::kBind, Bind("held", ""));
         },
         [&] { return session_->portal_count() == 0; }},
    };
    for (const Item& item : items) {
        item.leave();
        EXPECT_FALSE(item.at_default()) << item.what << " was not left behind";
        EXPECT_FALSE(SaysDefault(sync())) << item.what << " left behind, and S_READY says clean";

        const auto reset = exec("RESET SESSION");
        ASSERT_EQ(Only(reset, ServerFrameType::kComplete).size(), 1u) << item.what;
        EXPECT_TRUE(item.at_default()) << item.what << " survived RESET SESSION";
        EXPECT_TRUE(SaysDefault(sync())) << item.what;
    }
    // **The empty name is a name**: a suspended unnamed portal would hand
    // its rows to the next borrower's `C_CONTINUE ""`, and the unnamed
    // statement its text to a `C_BIND`. Neither reads as clean until it is
    // closed.
    (void)Feed(ClientFrameType::kParse, Parse("", "SELECT id FROM t"));
    (void)Feed(ClientFrameType::kBind, Bind("", ""));
    const auto first = Feed(ClientFrameType::kExecute, Execute("", 1));
    ASSERT_EQ(Only(first, ServerFrameType::kPortalSuspended).size(), 1u);
    EXPECT_FALSE(SaysDefault(sync())) << "a suspended unnamed portal, and S_READY says clean";
    (void)Feed(ClientFrameType::kClose, Handle(2, ""));
    EXPECT_FALSE(SaysDefault(sync())) << "the unnamed statement, and S_READY says clean";
    (void)Feed(ClientFrameType::kClose, Handle(1, ""));
    EXPECT_TRUE(SaysDefault(sync()));
}

TEST_F(KwpSessionTest, ResetSessionReturnsTheIsolationLevelTheSessionBeganAt) {
    // The server's `isolation`, as the connection was stamped with it - not
    // the engine's compiled-in level. **The mutation**: reset to READ
    // COMMITTED, and a server configured for REPEATABLE READ hands a
    // borrower a level its operator did not set.
    Session started_repeatable(txn::IsolationLevel::kRepeatableRead);
    EXPECT_TRUE(started_repeatable.AtDefaults());
    ASSERT_EQ(dispatcher_->Dispatch("SET ISOLATION LEVEL read committed", &started_repeatable)
                  .response.rfind("ERR", 0),
              std::string::npos);
    EXPECT_FALSE(started_repeatable.AtDefaults());
    EXPECT_EQ(dispatcher_->Dispatch("RESET SESSION", &started_repeatable).response,
              "RESET SESSION");
    EXPECT_EQ(started_repeatable.isolation(), txn::IsolationLevel::kRepeatableRead);
    EXPECT_TRUE(started_repeatable.AtDefaults());
}

TEST_F(KwpSessionTest, ResetSessionGivesItsBatchSeatBack) {
    // `SET PRIORITY analytic` seats the session in the instance's batch
    // count, which is what splits the cores (`priority.hpp`); a reset that
    // left the seat would keep the partition up for a session that is
    // `normal` again.
    Session& engine = session_->session();
    const std::uint32_t before = sched::CoreLoad::BatchSessions().load();
    ASSERT_EQ(Run("SET PRIORITY analytic").rfind("ERR", 0), std::string::npos);
    EXPECT_EQ(sched::CoreLoad::BatchSessions().load(), before + 1);
    ASSERT_EQ(Run("RESET SESSION"), "RESET SESSION");
    EXPECT_EQ(sched::CoreLoad::BatchSessions().load(), before);
    EXPECT_EQ(engine.priority(), Priority::kNormal);
}

TEST_F(KwpSessionTest, ResetSessionInsideAnyKindOfTransactionLeavesItAsItWas) {
    // The three kinds, each answered by its own gate and none changed: an
    // open `READ ONLY` one by the reset's own refusal (not the read-only
    // gate's, which would tell the client to go and write), and a failed
    // one by the failed-transaction gate.
    Session& engine = session_->session();
    ASSERT_EQ(Run("SET DURABILITY strict").rfind("ERR", 0), std::string::npos);

    ASSERT_EQ(Run("BEGIN READ ONLY").rfind("ERR", 0), std::string::npos);
    const std::string in_read_only = Run("RESET SESSION");
    EXPECT_NE(in_read_only.find("inside a transaction"), std::string::npos) << in_read_only;
    EXPECT_TRUE(engine.in_read_only_txn()) << "the refusal ended the transaction";
    EXPECT_FALSE(engine.failed());
    EXPECT_TRUE(engine.durability().has_value());
    ASSERT_EQ(Run("COMMIT").rfind("ERR", 0), std::string::npos);

    ASSERT_EQ(Run("BEGIN").rfind("ERR", 0), std::string::npos);
    ASSERT_EQ(Run("INSERT INTO t VALUES (777, 1, 'a')").rfind("ERR", 0), std::string::npos);
    // The same key again: a write that fails inside a transaction fails it.
    ASSERT_EQ(Run("INSERT INTO t VALUES (777, 1, 'a')").rfind("ERR", 0), 0u);
    ASSERT_TRUE(engine.failed());
    const std::string in_failed = Run("RESET SESSION");
    EXPECT_EQ(in_failed.rfind("ERR", 0), 0u) << in_failed;
    EXPECT_TRUE(engine.failed());
    EXPECT_TRUE(engine.durability().has_value());
    ASSERT_EQ(Run("ROLLBACK").rfind("ERR", 0), std::string::npos);

    EXPECT_EQ(Run("RESET SESSION"), "RESET SESSION");
    EXPECT_FALSE(engine.durability().has_value());
}

TEST_F(KwpSessionTest, ResetSessionIsRefusedInsideATransactionAndChangesNothing) {
    (void)Feed(ClientFrameType::kHello, HelloOffering(kOffersSessionDefaults));
    Session& engine = session_->session();
    ASSERT_EQ(Run("SET PRIORITY analytic").rfind("ERR", 0), std::string::npos);
    (void)Feed(ClientFrameType::kParse, Parse("kept", "SELECT id FROM t"));
    ASSERT_EQ(Feed(ClientFrameType::kTxnBegin, U8Payload(0)).size(), 1u);

    const auto refused = RunStatement("RESET SESSION");
    ASSERT_EQ(Only(refused, ServerFrameType::kError).size(), 1u);
    auto err = wire::DecodeError(refused[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_NE(err.value().message.find("inside a transaction"), std::string::npos)
        << err.value().message;
    EXPECT_EQ(engine.priority(), Priority::kAnalytic) << "a refused reset changed a setting";
    EXPECT_EQ(session_->statement_count(), 2u) << "a refused reset dropped a statement";
    // An open transaction is not a clean session, whatever its settings -
    // and it is still open: the refusal did not fail it.
    const auto ready = Feed(ClientFrameType::kSync, {});
    EXPECT_FALSE(SaysDefault(ready));
    ASSERT_EQ(ready.back().payload.size(), 1u);
    EXPECT_EQ(std::to_integer<std::uint8_t>(ready.back().payload[0]),
              static_cast<std::uint8_t>(Session::State::kInTxn));

    // Out of the transaction it is taken.
    (void)Feed(ClientFrameType::kTxnAbort, {});
    ASSERT_EQ(Only(RunStatement("RESET SESSION"), ServerFrameType::kComplete).size(), 1u);
    EXPECT_EQ(engine.priority(), Priority::kNormal);
    EXPECT_EQ(session_->statement_count(), 0u);
    EXPECT_TRUE(SaysDefault(Feed(ClientFrameType::kSync, {})));
}

TEST_F(KwpSessionTest, ResetTakesSessionAndNothingElse) {
    // One spelling, so nothing is read as a narrower or a wider reset than
    // was written; each refusal carries the byte of what it refuses.
    Session& engine = session_->session();
    ASSERT_EQ(Run("SET DURABILITY strict").rfind("ERR", 0), std::string::npos);
    const std::pair<const char*, const char*> refused[] = {
        {"RESET", "(byte 5)"},
        {"RESET ALL", "(byte 6)"},
        {"RESET durability", "(byte 6)"},
        {"RESET SESSION now", "(byte 14)"},
        {"RESET ;", "(byte 6)"},
    };
    for (const auto& [sql, at] : refused) {
        const std::string reply = Run(sql);
        EXPECT_EQ(reply.rfind("ERR", 0), 0u) << sql << ": " << reply;
        EXPECT_NE(reply.find(at), std::string::npos) << sql << ": " << reply;
        EXPECT_TRUE(engine.durability().has_value()) << sql << " reset something";
    }
    for (const char* sql : {"RESET SESSION", "reset session;", "Reset Session ;"}) {
        ASSERT_EQ(Run("SET DURABILITY strict").rfind("ERR", 0), std::string::npos);
        EXPECT_EQ(Run(sql), "RESET SESSION") << sql;
        EXPECT_FALSE(engine.durability().has_value()) << sql;
    }
    // A session's own state: the lowest role may reset it.
    engine.set_role(Role::kReadOnly);
    EXPECT_EQ(Run("RESET SESSION"), "RESET SESSION");
}

// ---- FQ-S1: a templated transaction's call ---------------------------------
//
// A `CALL` is one statement over KWP: parsed once, its `?` bound per call,
// answered by one completion whose count is the body's writes.
TEST_F(KwpSessionTest, ACallBindsItsArgumentsAndAnswersOneCompletion) {
    Handshake();
    ASSERT_EQ(Run("CREATE TEMPLATE bump (k int64, step int32) AS "
                  "UPDATE t SET v = v + $step WHERE id = $k; "
                  "UPDATE t SET name = 'bumped' WHERE id = $k; END")
                  .rfind("CREATED TEMPLATE", 0),
              0u);
    auto LittleEndian = [](std::uint64_t v, std::size_t width) {
        std::vector<std::byte> bytes(width);
        for (std::size_t i = 0; i < width; ++i) {
            bytes[i] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
        }
        return bytes;
    };
    ASSERT_EQ(Feed(ClientFrameType::kParse, Parse("c", "CALL bump(?, ?)")).size(), 1u);
    for (const auto& [key, step, v] :
         std::vector<std::tuple<std::uint64_t, std::uint32_t, int>>{{2, 5, 25}, {3, 7, 37}}) {
        const std::vector<std::byte> key_bytes = LittleEndian(key, 8);
        const std::vector<std::byte> step_bytes = LittleEndian(step, 4);
        wire::BoundParam k;
        k.type_oid = catalog::kTypeValInt64;
        k.bytes = std::span<const std::byte>(key_bytes);
        wire::BoundParam by;
        by.type_oid = catalog::kTypeValInt32;
        by.bytes = std::span<const std::byte>(step_bytes);
        ASSERT_EQ(Feed(ClientFrameType::kBind, Bind("p", "c", {k, by})).size(), 1u);
        auto frames = Feed(ClientFrameType::kExecute, Execute("p", 0));
        ASSERT_EQ(frames.size(), 1u);
        ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
        wire::PayloadReader r(frames[0].payload);
        auto tag = r.Text();
        auto affected = r.U64();
        ASSERT_TRUE(tag.has_value() && tag->has_value());
        EXPECT_EQ(**tag, "CALLED bump statements=2 rows=1,1");
        EXPECT_EQ(*affected, 2u);
        EXPECT_NE(Run("SELECT v, name FROM t WHERE id = " + std::to_string(key))
                      .find(std::to_string(v) + ",bumped"),
                  std::string::npos);
    }
    EXPECT_FALSE(session_->session().in_explicit_txn());
}

// A body ending in a `SELECT` answers its rows as a `SELECT`'s, then the
// call's own completion; a refused body statement answers the error alone,
// with nothing left open.
TEST_F(KwpSessionTest, ACallEndingInASelectAnswersItsRowsThenItsCompletion) {
    Handshake();
    ASSERT_EQ(Run("CREATE TEMPLATE peek (k int64) AS "
                  "UPDATE t SET v = v + 1 WHERE id = $k; "
                  "SELECT id, v FROM t WHERE id = $k; END")
                  .rfind("CREATED TEMPLATE", 0),
              0u);
    auto frames = RunStatement("CALL peek(2)");
    ASSERT_EQ(frames.size(), 3u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kRowDesc));
    ASSERT_EQ(frames[1].type, static_cast<std::uint8_t>(ServerFrameType::kRowBatch));
    auto rows = wire::DecodeRowBatch(frames[1].payload, 2);
    ASSERT_TRUE(rows.ok());
    EXPECT_EQ(rows.value().size(), 1u);
    ASSERT_EQ(frames[2].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
    wire::PayloadReader r(frames[2].payload);
    auto tag = r.Text();
    auto affected = r.U64();
    ASSERT_TRUE(tag.has_value() && tag->has_value());
    EXPECT_EQ(**tag, "CALLED peek statements=2 rows=1,1");
    EXPECT_EQ(*affected, 1u);
    EXPECT_NE(Run("SELECT v FROM t WHERE id = 2").find("21"), std::string::npos);

    ASSERT_EQ(Run("CREATE TEMPLATE broken (k int64) AS "
                  "UPDATE t SET v = v + 1 WHERE id = $k; "
                  "INSERT INTO t (id, v, name) VALUES ($k, 0, 'dup'); END")
                  .rfind("CREATED TEMPLATE", 0),
              0u);
    Feed(ClientFrameType::kSync, {});
    auto refused = RunStatement("CALL broken(2)");
    ASSERT_EQ(refused.size(), 1u);
    EXPECT_EQ(refused[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    EXPECT_FALSE(session_->session().in_explicit_txn());
    EXPECT_NE(Run("SELECT v FROM t WHERE id = 2").find("21"), std::string::npos);
}


// GB-S2: a carrying statement's row is the call's own and no reply's - a
// call that carries answers its one completion - and a guard that does not
// hold answers one error of its own category, the call rolled back.
TEST_F(KwpSessionTest, ACarryingCallAnswersNoRowAndItsGuardOneError) {
    Handshake();
    ASSERT_EQ(Run("CREATE TEMPLATE spend (k int64, amt int32) AS "
                  "SELECT v INTO $had FROM t WHERE id = $k FOR UPDATE; "
                  "CHECK ($had >= $amt); "
                  "UPDATE t SET v = v - $amt WHERE id = $k RETURNING v INTO $left; "
                  "UPDATE t SET name = 'spent' WHERE id = $k AND v = $left; END")
                  .rfind("CREATED TEMPLATE", 0),
              0u);
    auto frames = RunStatement("CALL spend(2, 5)");
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
    wire::PayloadReader r(frames[0].payload);
    auto tag = r.Text();
    auto affected = r.U64();
    ASSERT_TRUE(tag.has_value() && tag->has_value());
    EXPECT_EQ(**tag, "CALLED spend statements=4 rows=1,0,1,1");
    EXPECT_EQ(*affected, 2u);
    EXPECT_NE(Run("SELECT v, name FROM t WHERE id = 2").find("15,spent"), std::string::npos);

    Feed(ClientFrameType::kSync, {});
    auto refused = RunStatement("CALL spend(2, 16)");
    ASSERT_EQ(refused.size(), 1u);
    ASSERT_EQ(refused[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(refused[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kCheckViolation) << err.value().message;
    EXPECT_FALSE(session_->session().in_explicit_txn());
    Feed(ClientFrameType::kSync, {});
    EXPECT_NE(Run("SELECT v, name FROM t WHERE id = 2").find("15,spent"), std::string::npos);
    // The session's sink is its own again: the next statement's rows leave.
    EXPECT_EQ(RunStatement("SELECT id FROM t WHERE id = 2").size(), 3u);
}

// GB-S3 over the wire: a REPLAN answers its tag as a DDL does, a call after
// it runs under the plan it set, and a clause the statement cannot take is
// one error naming a byte of the ALTER.
TEST_F(KwpSessionTest, AReplanAnswersItsTagAndTheNextCallRunsUnderIt) {
    Handshake();
    ASSERT_EQ(Run("CREATE TEMPLATE touch (k int64) AS "
                  "UPDATE t SET name = 'seen' WHERE id = $k; END")
                  .rfind("CREATED TEMPLATE", 0),
              0u);
    EXPECT_NE(Run("SELECT revision, plans FROM sys.templates")
                  .find("1,1 registration PLAN (ACCESS t TUPLE_KEY)"),
              std::string::npos);
    auto frames = RunStatement("ALTER TEMPLATE touch REPLAN STATEMENT 1 PLAN (ACCESS t SCAN)");
    ASSERT_EQ(frames.size(), 1u);
    ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
    wire::PayloadReader r(frames[0].payload);
    auto tag = r.Text();
    ASSERT_TRUE(tag.has_value() && tag->has_value());
    EXPECT_EQ(**tag, "ALTERED TEMPLATE name=touch revision=2 plans=1");
    Feed(ClientFrameType::kSync, {});
    EXPECT_EQ(Run("CALL touch(2)"), "CALLED touch statements=1 rows=1");
    EXPECT_NE(Run("SELECT name FROM t WHERE id = 2").find("seen"), std::string::npos);

    const std::string bad = "ALTER TEMPLATE touch REPLAN STATEMENT 1 PLAN (ACCESS t INDEX nope)";
    auto refused = RunStatement(bad);
    ASSERT_EQ(refused.size(), 1u);
    ASSERT_EQ(refused[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(refused[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_NE(err.value().message.find("(byte " + std::to_string(bad.find("nope")) + ")"),
              std::string::npos)
        << err.value().message;
    Feed(ClientFrameType::kSync, {});
    EXPECT_NE(Run("SELECT revision, plans FROM sys.templates")
                  .find("2,1 admin PLAN (ACCESS t SCAN)"),
              std::string::npos);
}

// ---- TXN-AC-001-S2: an advisory lock over the wire -------------------------

TEST_F(KwpSessionTest, AnAdvisoryLockAnswersATagAndACountBoundOrNot) {
    Handshake();
    const auto expect_complete = [](const std::vector<wire::DecodedFrame>& frames,
                                    const std::string& tag, std::uint64_t count) {
        ASSERT_EQ(frames.size(), 1u) << "no result set, so a completion alone";
        ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
        wire::PayloadReader r(frames[0].payload);
        auto got = r.Text();
        ASSERT_TRUE(got.has_value() && got->has_value());
        EXPECT_EQ(**got, tag);
        EXPECT_EQ(r.U64(), count);
    };
    Session other;
    ASSERT_EQ(dispatcher_->Dispatch("BEGIN", &other).response.rfind("BEGIN", 0), 0u);
    ASSERT_EQ(dispatcher_->Dispatch("LOCK ADVISORY -5, 42", &other).response, "LOCK ADVISORY");

    ASSERT_EQ(Run("BEGIN").rfind("BEGIN", 0), 0u);
    expect_complete(RunStatement("LOCK ADVISORY -5, 43"), "LOCK ADVISORY", 1);
    expect_complete(RunStatement("LOCK ADVISORY -5, 42 IF AVAILABLE"), "LOCK ADVISORY BUSY", 0);

    // Bound: no pattern, and the same two answers, the id's sign kept.
    auto parsed = Feed(ClientFrameType::kParse, Parse("l", "LOCK ADVISORY ?, ? IF AVAILABLE"));
    ASSERT_EQ(parsed.size(), 1u);
    ASSERT_EQ(parsed[0].type, static_cast<std::uint8_t>(ServerFrameType::kParseOk));
    EXPECT_EQ(wire::PayloadReader(parsed[0].payload).U64(), 0u);
    const auto run = [&](std::int32_t cls, std::int64_t id) {
        std::vector<std::byte> c, i;
        Feed(ClientFrameType::kBind,
             Bind("p", "l",
                  {ea::Fixed(catalog::kTypeValInt32, c, static_cast<std::uint32_t>(cls), 4),
                   ea::Fixed(catalog::kTypeValInt64, i, static_cast<std::uint64_t>(id), 8)}));
        return Feed(ClientFrameType::kExecute, Execute("p", 0));
    };
    expect_complete(run(-5, 42), "LOCK ADVISORY BUSY", 0);
    expect_complete(run(-5, INT64_MIN), "LOCK ADVISORY", 1);
    const auto& holds = session_->session().transaction()->borrows();
    EXPECT_TRUE(holds.Holds(txn::LockKey::Advisory(-5, INT64_MIN)));
    EXPECT_FALSE(holds.Holds(txn::LockKey::Advisory(-5, 42)));

    // The conflict is retryable on the wire, and fails the transaction.
    auto refused = RunStatement("LOCK ADVISORY -5, 42");
    ASSERT_EQ(refused.size(), 1u);
    ASSERT_EQ(refused[0].type, static_cast<std::uint8_t>(ServerFrameType::kError));
    auto err = wire::DecodeError(refused[0].payload);
    ASSERT_TRUE(err.ok());
    EXPECT_EQ(err.value().category(), wire::ErrorCategory::kTxnConflict);
    EXPECT_TRUE(err.value().retryable);
    EXPECT_TRUE(session_->session().failed());
    Feed(ClientFrameType::kSync, {});
    EXPECT_EQ(Run("ROLLBACK").rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(dispatcher_->Dispatch("ROLLBACK", &other).response.rfind("ROLLBACK", 0), 0u);
    EXPECT_EQ(locks_->EntryCount(), 0u);
}

// ---- IO-AE-001-S3: a key warmed ahead over the wire ------------------------

TEST_F(KwpSessionTest, AWarmTakesItsKeysBoundAndCompletesWithNoRow) {
    Handshake();
    ASSERT_EQ(Run("CREATE TABLE ahead (id int64 PRIMARY KEY, v int64) BTREE").rfind("ERR", 0),
              std::string::npos);
    const auto expect_complete = [](const std::vector<wire::DecodedFrame>& frames) {
        ASSERT_EQ(frames.size(), 1u) << "no result set, so a completion alone";
        ASSERT_EQ(frames[0].type, static_cast<std::uint8_t>(ServerFrameType::kComplete));
        wire::PayloadReader r(frames[0].payload);
        auto got = r.Text();
        ASSERT_TRUE(got.has_value() && got->has_value());
        EXPECT_EQ(**got, "WARM");
        EXPECT_EQ(r.U64(), 0u);
    };
    expect_complete(RunStatement("WARM ahead WHERE id IN (4, 5)"));

    const std::uint64_t before = dispatcher_->warm_counters().keys.load();
    auto parsed = Feed(ClientFrameType::kParse, Parse("w", "WARM ahead WHERE id IN (?, ?, ?)"));
    ASSERT_EQ(parsed.size(), 1u);
    ASSERT_EQ(parsed[0].type, static_cast<std::uint8_t>(ServerFrameType::kParseOk));
    std::vector<std::byte> a, b, c;
    Feed(ClientFrameType::kBind, Bind("p", "w",
                                      {ea::Fixed(catalog::kTypeValInt64, a, 7, 8),
                                       ea::Fixed(catalog::kTypeValInt64, b, 9, 8),
                                       ea::Fixed(catalog::kTypeValInt64, c, 7, 8)}));
    expect_complete(Feed(ClientFrameType::kExecute, Execute("p", 0)));
    EXPECT_EQ(dispatcher_->warm_counters().keys.load() - before, 2u) << "a list is distinct";
}

}  // namespace
}  // namespace kds::server
