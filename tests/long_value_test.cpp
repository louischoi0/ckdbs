#include "file_rig_crash.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "frame_budget_override.hpp"
#include "retire_keys.hpp"

#include "kds/base/current_core.hpp"
#include "kds/exec/catalog_spills.hpp"
#include "kds/exec/row_codec.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/server/kwp_session.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/heap/heap_page.hpp"
#include "kds/storage/in_memory_page_store.hpp"
#include "kds/storage/varheap.hpp"
#include "kds/txn/varheap_release.hpp"

// **A value longer than one var-heap page** (TYPE-AA-001-S5,
// `docs/rules/rule-fixed-length-tuple.md` §8b): a chain of chunks, each
// written once. The page-level form, the SQL surface at every boundary, every
// release freeing every chunk, a pool the value barely fits, and a crash at
// every record a chain's statement logs.

namespace kds::server {
namespace {

using namespace std::chrono_literals;
using crash_rig::CutEverywhere;
using crash_rig::Mount;
using crash_rig::Ok;
using crash_rig::OpenFileRig;
using crash_rig::TempDir;
using varheap::kChunkBytes;
using varheap::kMaxSpilledSize;
using varheap::kMaxValueSize;

// `n` bytes whose every position tells a swapped, lost or repeated chunk:
// the period, 26 * 25, does not divide a chunk.
std::string Text(std::size_t n, int salt = 0) {
    std::string out(n, 'a');
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = static_cast<char>('a' + (i + i / 25 + i / kChunkBytes + salt) % 26);
    }
    return out;
}

const std::vector<std::size_t> kLengths = {
    kMaxValueSize - 1,   kMaxValueSize,       kMaxValueSize + 1,  2 * kChunkBytes - 1,
    2 * kChunkBytes,     2 * kChunkBytes + 1, 5 * kChunkBytes + 7, kMaxSpilledSize - 1,
    kMaxSpilledSize};

// ---- The chain -------------------------------------------------------------

class SpillWalkTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto root = varheap::CreateChain(store_, 7);
        ASSERT_TRUE(root.ok());
        root_ = root.value();
    }
    varheap::VarHeapPtr Append(std::span<const std::byte> bytes) {
        auto at = varheap::ChainAppend(store_, root_, bytes, 7);
        EXPECT_TRUE(at.ok()) << at.status().message();
        return at.ok() ? at.value().ptr : varheap::VarHeapPtr{};
    }
    // The slots of `value` as the encoder writes them, first chunk first.
    std::vector<varheap::VarHeapPtr> Store(const std::string& value) {
        const auto bytes = std::as_bytes(std::span<const char>(value));
        if (!varheap::IsChained(value.size())) return {Append(bytes)};
        std::vector<varheap::VarHeapPtr> at;
        varheap::VarHeapPtr next;
        std::vector<std::byte> chunk;
        for (std::size_t i = varheap::ChunkCount(value.size()); i-- > 0;) {
            varheap::BuildChunk(bytes, i, next, chunk);
            next = Append(chunk);
            at.insert(at.begin(), next);
        }
        return at;
    }
    StatusOr<std::string> Read(varheap::VarHeapPtr first, std::size_t len) {
        std::string out;
        for (varheap::SpillWalk walk(first, static_cast<std::uint32_t>(len)); !walk.done();) {
            storage::PageRef pin;
            auto part = walk.Next(store_, pin);
            if (!part.ok()) return part.status();
            out.append(reinterpret_cast<const char*>(part.value().data()), part.value().size());
        }
        return out;
    }
    void Damaged(varheap::VarHeapPtr first, std::size_t len, const std::string& words) {
        auto read = Read(first, len);
        ASSERT_FALSE(read.ok()) << words;
        EXPECT_EQ(read.status().code(), StatusCode::kCorruption);
        EXPECT_NE(read.status().message().find(words), std::string::npos)
            << read.status().message();
    }

    storage::InMemoryPageStore store_{kFirstUserPageId};
    PageId root_ = kInvalidPageId;
};

TEST_F(SpillWalkTest, EveryLengthReadsBackAndOneOfAPageOrLessIsStoredBare) {
    for (const std::size_t n : kLengths) {
        const std::string value = Text(n);
        const auto at = Store(value);
        EXPECT_EQ(at.size(), n <= kMaxValueSize ? 1u : (n + kChunkBytes - 1) / kChunkBytes);
        auto read = Read(at.front(), n);
        ASSERT_TRUE(read.ok()) << n << ": " << read.status().message();
        EXPECT_TRUE(read.value() == value) << n;
    }
}

TEST_F(SpillWalkTest, AChainThatIsNotItsLengthIsCorruption) {
    const std::string value = Text(3 * kChunkBytes);
    const auto at = Store(value);
    Damaged(at[0], value.size() - 1, "has one of");           // the last part is too long
    Damaged(at[0], value.size() + 1, "ends its chain with 1");
    Damaged(at[0], 2 * kChunkBytes, "links on");
    Damaged(at[0], 100, "but the tuple's cell says 100");     // the cell says one page
    Damaged(at[0], kMaxSpilledSize + 1, "past the");
    // A bare value read as a chain: its first bytes are no link.
    const auto bare = Store(Text(kMaxValueSize));
    EXPECT_FALSE(Read(bare[0], 2 * kChunkBytes).ok());

    // A chunk that links to itself, full, under a length that never ends it.
    std::vector<std::byte> chunk;
    varheap::BuildChunk(std::as_bytes(std::span<const char>(value)), 0, at[1], chunk);
    const varheap::VarHeapPtr loop = Append(chunk);
    {
        auto page = store_.Get(loop.page_id);
        ASSERT_TRUE(page.ok());
        auto held = varheap::PageRead(page.value().bytes(), loop.slot);
        ASSERT_TRUE(held.ok());
        const std::uint64_t self = varheap::EncodePtr(loop);
        auto* link = const_cast<std::byte*>(held.value().data());
        for (int i = 0; i < 8; ++i) link[i] = static_cast<std::byte>((self >> (8 * i)) & 0xFF);
    }
    Damaged(loop, kMaxSpilledSize, "form a cycle");
}

TEST_F(SpillWalkTest, AReleaseTakesEveryChunkAndNoNeighbour) {
    const std::string value = Text(3 * kChunkBytes + 50);
    const auto at = Store(value);
    ASSERT_EQ(at.size(), 4u);
    // On the last chunk's page, whose room is the chain's.
    const auto neighbour = Store(Text(200, 3));
    auto released = txn::ReleaseVarHeapValue(store_, nullptr, 0, at[0],
                                             static_cast<std::uint32_t>(value.size()));
    ASSERT_TRUE(released.ok()) << released.status().message();
    for (const varheap::VarHeapPtr chunk : at) {
        storage::PageRef pin;
        EXPECT_EQ(varheap::Fetch(store_, chunk, pin).status().code(), StatusCode::kNotFound);
    }
    EXPECT_TRUE(Read(neighbour[0], 200).ok());
}

TEST_F(SpillWalkTest, ASweptRelationIsGivenNoChain) {
    catalog::SysColumnRow id{};
    id.type_val = catalog::kTypeValInt64;
    catalog::SysColumnRow s{};
    s.pos = 1;
    s.type_val = catalog::kTypeValVarchar;
    catalog::Schema schema;
    schema.columns = {id, s};
    auto layout = catalog::RowLayout::Build(schema, storage::kDefaultInlineCellWidth);
    ASSERT_TRUE(layout.ok());
    parser::AstValue v;
    v.type = parser::ValueType::kStr;
    for (const catalog::Oid oid : exec::kVarHeapCatalogRelations) {
        exec::VarHeapSink sink;
        sink.store = &store_;
        sink.root = root_;
        sink.owner_oid = oid;
        v.str_val = Text(kMaxValueSize + 1);
        auto refused = exec::EncodeRow(schema, layout.value(), 1, {v}, sink);
        ASSERT_FALSE(refused.ok());
        EXPECT_EQ(refused.status().code(), StatusCode::kNotImplemented);
    }
}

// ---- A statement's --------------------------------------------------------

const catalog::TableAccess* AccessOf(TwoCoreRig& rig) {
    auto oid = rig.core(0).catalog().FindTableOidByName(catalog::kNamespacePublic, "t");
    EXPECT_TRUE(oid.ok()) << oid.status().message();
    auto access = rig.core(0).catalog().InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok()) << access.status().message();
    return access.ok() ? access.value() : nullptr;
}

// Values and chunks that still hold their bytes in the relation's var-heap.
std::size_t LiveSlots(storage::PageStore& store, PageId root) {
    std::size_t live = 0;
    for (PageId at = root; at != kInvalidPageId;) {
        auto page = store.GetForRead(at);
        EXPECT_TRUE(page.ok()) << page.status().message();
        if (!page.ok()) break;
        live += varheap::PageLiveSlots(page.value().bytes());
        at = varheap::PageNextPageId(page.value().bytes());
    }
    return live;
}

std::string Reply(CommandDispatcher& d, const std::string& sql) { return d.Dispatch(sql).response; }

void Answers(CommandDispatcher& d, const std::string& sql, const std::string& want) {
    const std::string got = Reply(d, sql);
    EXPECT_TRUE(got == want) << sql.substr(0, 200) << " -> " << got.size() << " bytes: "
                             << got.substr(0, 200);
}

class LongValueTest : public ::testing::Test {
protected:
    void SetUp() override {
        auto opened = TwoCoreRig::Open({});
        ASSERT_TRUE(opened.ok()) << opened.status().message();
        rig_ = std::move(opened.value());
    }
    CommandDispatcher& d() { return rig_->core(0).dispatcher(); }
    std::size_t Live() {
        const catalog::TableAccess* access = AccessOf(*rig_);
        return access == nullptr ? 0 : LiveSlots(rig_->store(), access->varheap_page_id);
    }
    CurrentCoreGuard as_{0};
    std::unique_ptr<TwoCoreRig> rig_;
};

TEST_F(LongValueTest, AVarcharAndAByteaOfEveryLengthRoundTrip) {
    Ok(d(), "CREATE TABLE t (id int64, s varchar, b bytea)");
    int id = 0;
    for (const std::size_t n : kLengths) {
        const std::string key = std::to_string(++id);
        const std::string s = Text(n);
        std::string hex;
        for (std::size_t i = 0; i < n; ++i) hex += "0123456789abcdef"[(i / kChunkBytes + i) % 16],
                                            hex += "0123456789abcdef"[i % 13];
        Ok(d(), "INSERT INTO t VALUES (" + key + ", '" + s + "', '" + hex + "')");
        Answers(d(), "SELECT s FROM t WHERE id = " + key, "s\\n" + s);
        Answers(d(), "SELECT b FROM t WHERE id = " + key, "b\\n" + hex);
        Answers(d(), "SELECT LENGTH(s), LENGTH(b) FROM t WHERE id = " + key,
                "LENGTH(s),LENGTH(b)\\n" + std::to_string(n) + "," + std::to_string(n));
        Answers(d(), "SELECT id FROM t WHERE s = '" + s + "'", "id\\n" + key);
        Answers(d(), "SELECT id FROM t WHERE b = '" + hex + "'", "id\\n" + key);
    }
}

TEST_F(LongValueTest, OnePastTheCapIsRefusedAndWritesNothing) {
    Ok(d(), "CREATE TABLE t (id int64, s varchar, b bytea NULL)");
    Ok(d(), "INSERT INTO t VALUES (1, 'x', NULL)");
    const std::string past(kMaxSpilledSize + 1, 'q');
    std::string hex(2 * (kMaxSpilledSize + 1), '0');
    for (const std::string& sql :
         {"INSERT INTO t VALUES (2, '" + past + "', NULL)",
          "INSERT INTO t VALUES (2, 'y', '" + hex + "')",
          "INSERT INTO t VALUES (2, '" + Text(kMaxSpilledSize) + "', '" + hex + "')",
          "UPDATE t SET s = '" + past + "' WHERE id = 1"}) {
        const DispatchOutcome out = d().Dispatch(sql);
        EXPECT_EQ(out.status.code(), StatusCode::kOutOfRange) << out.response.substr(0, 200);
        EXPECT_NE(out.response.find("1048577 bytes is past the 1048576"), std::string::npos)
            << out.response.substr(0, 200);
    }
    EXPECT_EQ(Live(), 0u);
    const catalog::TableAccess* access = AccessOf(*rig_);
    ASSERT_NE(access, nullptr);
    EXPECT_EQ(varheap::ChainLength(rig_->store(), access->varheap_page_id).value(), 1u)
        << "a row was refused for its second value after its first was written";
    // A key `UPDATE` too, before its delete-mark: the log has not moved.
    Ok(d(), "BEGIN");
    Ok(d(), "INSERT INTO t VALUES (3, 'z', NULL)");
    const std::uint64_t appended = rig_->wal().appended_lsn();
    EXPECT_EQ(d().Dispatch("UPDATE t SET id = 2, s = '" + past + "' WHERE id = 1").status.code(),
              StatusCode::kOutOfRange);
    EXPECT_EQ(rig_->wal().appended_lsn(), appended);
    Ok(d(), "ROLLBACK");
    Answers(d(), "SELECT id, s FROM t", "id,s\\n1,x");
}

TEST_F(LongValueTest, AnUpdateCrossesEveryBoundaryAndCarriesWhatItDoesNotAssign) {
    Ok(d(), "CREATE TABLE t (id int64, s varchar, n int64)");
    const std::string a = Text(3 * kChunkBytes);
    const std::string b = Text(2 * kChunkBytes, 5);
    Ok(d(), "INSERT INTO t VALUES (1, '" + a + "', 0)");
    ASSERT_EQ(Live(), 3u);
    Ok(d(), "UPDATE t SET n = 1 WHERE id = 1");
    EXPECT_EQ(Live(), 3u) << "the carried value was written again";
    for (const std::string& next : {b, std::string("short"), Text(kMaxValueSize), a}) {
        Ok(d(), "UPDATE t SET s = '" + next + "' WHERE id = 1");
        Answers(d(), "SELECT s, n FROM t WHERE id = 1", "s,n\\n" + next + ",1");
    }
    // The row's own value, read whole and written back longer.
    Ok(d(), "UPDATE t SET s = s || 'tail' WHERE id = 1");
    Answers(d(), "SELECT s FROM t WHERE id = 1", "s\\n" + a + "tail");
}

TEST_F(LongValueTest, AnOlderReaderKeepsTheValueItsVersionNames) {
    Ok(d(), "CREATE TABLE t (id int64, s varchar)");
    const std::string a = Text(4 * kChunkBytes);
    const std::string b = Text(3 * kChunkBytes, 9);
    Ok(d(), "INSERT INTO t VALUES (1, '" + a + "')");
    Session reader;
    Ok(d(), "BEGIN ISOLATION LEVEL REPEATABLE READ", &reader);
    EXPECT_TRUE(d().Dispatch("SELECT s FROM t", &reader).response == "s\\n" + a);
    Ok(d(), "UPDATE t SET s = '" + b + "' WHERE id = 1");
    Answers(d(), "SELECT s FROM t", "s\\n" + b);
    EXPECT_TRUE(d().Dispatch("SELECT s FROM t", &reader).response == "s\\n" + a);
    Ok(d(), "COMMIT", &reader);
}

TEST_F(LongValueTest, ARowIssuedASecondKeyKeepsTheOneValueItWrote) {
    // A named key places the issued id first, so the row is drawn another: it
    // carries the value it already wrote, under the new key.
    Ok(d(), "CREATE TABLE t (id int64, s varchar)");
    const std::string value = Text(3 * kChunkBytes);
    int issues = 0;
    d().SetAfterRowIdIssuedForTest([&](std::uint64_t id) {
        if (++issues > 1) return;
        Ok(rig_->core(1).dispatcher(), "INSERT INTO t VALUES (" + std::to_string(id) + ", 'n')");
    });
    Ok(d(), "INSERT INTO t VALUES ('" + value + "')");
    d().SetAfterRowIdIssuedForTest(nullptr);
    EXPECT_EQ(issues, 2) << "the collision never happened";
    Answers(d(), "SELECT id, s FROM t", "id,s\\n1,n\\n2," + value);
    EXPECT_EQ(Live(), 3u) << "the value was written once a round";
}

TEST_F(LongValueTest, KeysJoinsAndFoldsReadTheWholeValue) {
    // Two values that differ in their last byte alone, past any index prefix.
    std::string a = Text(2 * kChunkBytes + 9);
    std::string b = a;
    b.back() = b.back() == 'z' ? 'y' : 'z';
    Ok(d(), "CREATE TABLE t (id int64, s varchar)");
    Ok(d(), "CREATE UNIQUE INDEX t_s ON t (s)");
    Ok(d(), "INSERT INTO t VALUES (1, '" + a + "')");
    Ok(d(), "INSERT INTO t VALUES (2, '" + b + "')");
    const std::string twice = Reply(d(), "INSERT INTO t VALUES (3, '" + a + "')");
    EXPECT_NE(twice.find("is already held by tuple key 1"), std::string::npos)
        << twice.substr(0, 300);
    EXPECT_LT(twice.size(), 1000u) << "the refusal carries the whole value";
    EXPECT_NE(twice.find("... (" + std::to_string(a.size()) + " bytes)"), std::string::npos)
        << twice.substr(0, 300);
    // A bytea's is counted in its bytes, not in the digits shown.
    Ok(d(), "CREATE TABLE v (id int64, b bytea)");
    Ok(d(), "CREATE UNIQUE INDEX v_b ON v (b)");
    const std::string digits(20000, 'a');
    Ok(d(), "INSERT INTO v VALUES (1, '" + digits + "')");
    const std::string held = Reply(d(), "INSERT INTO v VALUES (2, '" + digits + "')");
    EXPECT_NE(held.find("... (10000 bytes)"), std::string::npos) << held.substr(0, 300);
    Answers(d(), "SELECT id FROM t WHERE s = '" + b + "'", "id\\n2");
    Ok(d(), "CREATE TABLE u (k int64, r varchar)");
    Ok(d(), "INSERT INTO u VALUES (7, '" + b + "')");
    Answers(d(), "SELECT t.id, u.k FROM t JOIN u ON t.s = u.r", "t.id,u.k\\n2,7");
    Answers(d(), "SELECT COUNT(DISTINCT s) FROM t", "count(distinct s)\\n2");
    const bool a_first = a < b;
    Answers(d(), "SELECT id FROM t ORDER BY s",
            std::string("id\\n") + (a_first ? "1\\n2" : "2\\n1"));
}

TEST_F(LongValueTest, ARollbackARetireAndACleanEachFreeEveryChunk) {
    Ok(d(), "CREATE TABLE t (id int64, n int64) SPARE 1");
    Ok(d(), "CREATE TABLE other (id int64, s varchar)");
    Ok(d(), "ALTER TABLE t ADD COLUMN s varchar(16) NULL");
    const std::string keep = Text(2 * kChunkBytes, 1);
    Ok(d(), "INSERT INTO t VALUES (9, 0, '" + keep + "')");
    const std::size_t kept = Live();
    ASSERT_EQ(kept, 2u);

    Session s;
    Ok(d(), "BEGIN", &s);
    Ok(d(), "INSERT INTO t VALUES (1, 0, '" + Text(5 * kChunkBytes) + "')", &s);
    Ok(d(), "UPDATE t SET s = '" + Text(3 * kChunkBytes) + "' WHERE id = 9", &s);
    EXPECT_EQ(Live(), kept + 8);
    Ok(d(), "ROLLBACK", &s);
    EXPECT_EQ(Live(), kept);

    Ok(d(), "INSERT INTO t VALUES (2, 0, '" + Text(6 * kChunkBytes - 3) + "')");
    EXPECT_EQ(Live(), kept + 6);
    Ok(d(), "DELETE FROM t WHERE id = 2");
    EXPECT_EQ(Live(), kept + 6);
    ASSERT_EQ(testing_retire::RetireKeys(d().catalog(), rig_->store(), &rig_->wal(), "t", 2, 2),
              1u);
    EXPECT_EQ(Live(), kept);

    // A deleted key named again: the statement retires the tombstone and
    // frees its value itself.
    Ok(d(), "INSERT INTO t VALUES (3, 0, '" + Text(4 * kChunkBytes) + "')");
    Ok(d(), "DELETE FROM t WHERE id = 3");
    Ok(d(), "INSERT INTO t VALUES (3, 1, 'back')");
    EXPECT_EQ(Live(), kept);

    Ok(d(), "ALTER TABLE t DROP COLUMN s");
    Ok(d(), "PURGE DROPPED COLUMNS FROM t");
    EXPECT_EQ(Live(), 0u);
}

TEST_F(LongValueTest, AHeapsDeletedKeyNamedAgainFreesEveryChunk) {
    Ok(d(), "CREATE TABLE t (id int64 PRIMARY KEY, s varchar(16)) HEAP");
    Ok(d(), "INSERT INTO t VALUES (3, '" + Text(4 * kChunkBytes) + "')");
    EXPECT_EQ(Live(), 4u);
    Ok(d(), "DELETE FROM t WHERE id = 3");
    Ok(d(), "INSERT INTO t VALUES (3, 'back')");
    EXPECT_EQ(Live(), 0u);
    Answers(d(), "SELECT s FROM t WHERE id = 3", "s\\nback");
}

TEST_F(LongValueTest, AFrameCarriesARowUpToItsCeilingAndRefusesOnePastIt) {
    WireResultSink sink;
    const std::size_t most = wire::kMaxFrame - wire::kMinFrameLength - 2;
    EXPECT_TRUE(sink.Emit(std::string(most, 'x')).ok());
    const Status past = sink.Emit(std::string(most + 1, 'x'));
    EXPECT_EQ(past.code(), StatusCode::kResourceExhausted);
    EXPECT_NE(past.message().find("select fewer of its columns"), std::string::npos);
}

// ---- A pool the value barely fits -----------------------------------------

struct Script {
    std::vector<std::string> lines;
    std::vector<DispatchOutcome> outs;
    std::atomic<std::size_t> done{0};
};

sched::Coro RunScript(CommandDispatcher& d, Script& s) {
    s.outs.resize(s.lines.size());
    for (std::size_t i = 0; i < s.lines.size(); ++i) {
        co_await d.DispatchAsync(s.lines[i], nullptr, &s.outs[i]);
        s.done.store(i + 1, std::memory_order_release);
    }
    co_return Status::OK();
}

// Every value takes 129 frames and dirties them: a window of the row's 64
// would be outgrown with the pool full of dirty frames, which stops the
// process. And a retired value's 129 are fetched after the window, not in it.
TEST(LongValuePoolTest, AMebibyteIsWrittenReplacedAndRetiredInAPoolOfTwoOfThem) {
    const WithoutFrameBudgetOverride exact_capacity;
    TwoCoreRig::Options options;
    options.buffer_pool_frames = 448;
    auto rig = TwoCoreRig::Open(options);
    ASSERT_TRUE(rig.ok()) << rig.status().message();
    CommandDispatcher& d = rig.value()->core(0).dispatcher();
    const std::string before = d.Dispatch("CREATE TABLE t (id int64, s varchar)").response;
    ASSERT_NE(before.rfind("ERR", 0), 0u) << before;
    Script script;
    constexpr int kRows = 6;
    for (int i = 1; i <= kRows; ++i) {
        script.lines.push_back("INSERT INTO t VALUES (" + std::to_string(i) + ", '" +
                               Text(kMaxSpilledSize, i) + "')");
    }
    for (int i = 1; i <= kRows; ++i) {
        script.lines.push_back("UPDATE t SET s = '" + Text(kMaxSpilledSize, i + 7) +
                               "' WHERE id = " + std::to_string(i));
        script.lines.push_back("SELECT s FROM t WHERE id = " + std::to_string(i));
    }
    for (int i = 1; i <= kRows; ++i) {
        script.lines.push_back("DELETE FROM t WHERE id = " + std::to_string(i));
        script.lines.push_back("INSERT INTO t VALUES (" + std::to_string(i) + ", '" +
                               Text(kMaxSpilledSize, i + 9) + "')");
        script.lines.push_back("SELECT s FROM t WHERE id = " + std::to_string(i));
    }
    rig.value()->core(0).scheduler().Submit(
        sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(d, script)));
    rig.value()->Start();
    ASSERT_TRUE(Within(120000ms, [&] { return script.done.load() == script.lines.size(); }))
        << "stopped at " << script.done.load();
    rig.value()->Stop();
    std::size_t reads = 0;
    for (std::size_t i = 0; i < script.lines.size(); ++i) {
        const std::string& reply = script.outs[i].response;
        EXPECT_NE(reply.rfind("ERR", 0), 0u) << i << ": " << reply.substr(0, 300);
        if (script.lines[i].rfind("SELECT", 0) != 0) continue;
        const int id = static_cast<int>(reads % kRows) + 1;
        const int salt = reads < kRows ? 7 : 9;
        EXPECT_TRUE(reply == "s\\n" + Text(kMaxSpilledSize, id + salt)) << i;
        ++reads;
    }
    // Each row: the replaced value, no driver running here, and the current one. The
    // value of each deleted row is gone whole, whoever retired it.
    const catalog::TableAccess* access = AccessOf(*rig.value());
    ASSERT_NE(access, nullptr);
    EXPECT_EQ(LiveSlots(rig.value()->store(), access->varheap_page_id),
              2u * kRows * varheap::ChunkCount(kMaxSpilledSize));
    EXPECT_GT(rig.value()->store().pool_counters().refused, 0u)
        << "the pool never filled: the cell reaches neither window";
}

// Seventy values of about a page each, which no page holds two of: the row's 64
// frames alone would be outgrown, and stop the process, in a pool of dirty ones.
TEST(LongValuePoolTest, ARowOfManyOnePageValuesFitsItsWindow) {
    const WithoutFrameBudgetOverride exact_capacity;
    TwoCoreRig::Options options;
    options.buffer_pool_frames = 256;
    auto rig = TwoCoreRig::Open(options);
    ASSERT_TRUE(rig.ok()) << rig.status().message();
    CommandDispatcher& d = rig.value()->core(0).dispatcher();
    std::string create = "CREATE TABLE t (id int64";
    std::string values;
    for (int c = 0; c < 70; ++c) {
        create += ", c" + std::to_string(c) + " varchar(16)";
        values += ", '" + Text(8000, c) + "'";
    }
    const std::string created = d.Dispatch(create + ")").response;
    ASSERT_NE(created.rfind("ERR", 0), 0u) << created;
    Script script;
    for (int i = 1; i <= 8; ++i) {
        script.lines.push_back("INSERT INTO t VALUES (" + std::to_string(i) + values + ")");
    }
    script.lines.push_back("SELECT c69 FROM t WHERE id = 1");
    rig.value()->core(0).scheduler().Submit(
        sched::MakeCoroTask(sched::SchedulingGroup::kForeground, RunScript(d, script)));
    rig.value()->Start();
    ASSERT_TRUE(Within(120000ms, [&] { return script.done.load() == script.lines.size(); }))
        << "stopped at " << script.done.load();
    rig.value()->Stop();
    for (std::size_t i = 0; i + 1 < script.lines.size(); ++i) {
        EXPECT_EQ(script.outs[i].response.rfind("INSERTED", 0), 0u)
            << i << ": " << script.outs[i].response.substr(0, 300);
    }
    EXPECT_TRUE(script.outs.back().response == "c69\\n" + Text(8000, 69));
}

// ---- A crash at every record of a chain -----------------------------------

const std::string kOld = Text(3 * kChunkBytes + 11, 2);
const std::string kNew = Text(4 * kChunkBytes + 5, 4);

std::size_t LiveAfterMount(Expeditor& db) {
    auto& catalog = db.dispatcher().catalog();
    auto oid = catalog.FindTableOidByName(catalog::kNamespacePublic, "t");
    EXPECT_TRUE(oid.ok()) << oid.status().message();
    auto access = catalog.InitTableAccess(oid.value());
    EXPECT_TRUE(access.ok()) << access.status().message();
    return access.ok() ? LiveSlots(db.store(), access.value()->varheap_page_id) : 0;
}

// One statement over `t` holding row 5 (`old`, 4 chunks unless given), cut
// everywhere.
template <typename Check>
void CutStatement(const std::string& sql, Check check, const std::string& type = "varchar(16)",
                  const std::string& old = kOld) {
    TempDir before;
    TempDir after;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        CommandDispatcher& d = rig->core(0).dispatcher();
        Ok(d, "CREATE TABLE t (id int64, s " + type + ")");
        Ok(d, "INSERT INTO t VALUES (5, '" + old + "')");
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        Ok(d, sql);
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    CutEverywhere(before.path, after.path, check);
}

TEST(LongValueCrashTest, AnInsertCutAtEveryRecordIsWholeOrGoneWithEveryChunk) {
    std::size_t cuts = 0;
    CutStatement("INSERT INTO t VALUES (6, '" + kNew + "')",
                 [&](Expeditor& db, bool committed, const std::string& where) {
                     CurrentCoreGuard as(0);
                     SCOPED_TRACE(where);
                     ++cuts;
                     Answers(db.dispatcher(), "SELECT s FROM t WHERE id = 5", "s\\n" + kOld);
                     Answers(db.dispatcher(), "SELECT s FROM t WHERE id = 6",
                             committed ? "s\\n" + kNew : "s");
                     EXPECT_EQ(LiveAfterMount(db), committed ? 9u : 4u);
                     // The chain takes another value after the mount.
                     Ok(db.dispatcher(), "INSERT INTO t VALUES (7, '" + kNew + "')");
                     Answers(db.dispatcher(), "SELECT s FROM t WHERE id = 7", "s\\n" + kNew);
                 });
    EXPECT_GT(cuts, 3 * varheap::ChunkCount(kNew.size())) << "not a cut within each chunk";
}

TEST(LongValueCrashTest, AnUpdateCutAtEveryRecordIsTheOldValueOrTheNew) {
    CutStatement("UPDATE t SET s = '" + kNew + "' WHERE id = 5",
                 [&](Expeditor& db, bool committed, const std::string& where) {
                     CurrentCoreGuard as(0);
                     SCOPED_TRACE(where);
                     Answers(db.dispatcher(), "SELECT s FROM t WHERE id = 5",
                             "s\\n" + (committed ? kNew : kOld));
                     // The superseded value is kept, a queue being lost at a crash.
                     EXPECT_EQ(LiveAfterMount(db), committed ? 9u : 4u);
                 });
}

// A vector of the most dimensions, three chunks (TYPE-AC-001).
TEST(LongValueCrashTest, AVectorsUpdateCutAtEveryRecordIsTheOldValueOrTheNew) {
    const auto vector_of = [](int from) {
        std::string out = "[";
        for (int i = 0; i < 4096; ++i) out += (i == 0 ? "" : ",") + std::to_string(from + i) + ".5";
        return out + "]";
    };
    const std::string was = vector_of(1);
    const std::string now = vector_of(5000);
    std::size_t cuts = 0;
    CutStatement(
        "UPDATE t SET s = '" + now + "' WHERE id = 5",
        [&](Expeditor& db, bool committed, const std::string& where) {
            CurrentCoreGuard as(0);
            SCOPED_TRACE(where);
            ++cuts;
            Answers(db.dispatcher(), "SELECT s FROM t WHERE id = 5",
                    "s\\n" + (committed ? now : was));
            EXPECT_EQ(LiveAfterMount(db), committed ? 6u : 3u);
        },
        "vector(4096)", was);
    EXPECT_GT(cuts, 3u) << "not a cut within each chunk";
}

TEST(LongValueCrashTest, ARetireCutAtEveryRecordLeaksAtMostTheChunksNotReached) {
    TempDir before;
    TempDir after;
    {
        auto rig = OpenFileRig();
        ASSERT_NE(rig, nullptr);
        CurrentCoreGuard as(0);
        CommandDispatcher& d = rig->core(0).dispatcher();
        Ok(d, "CREATE TABLE t (id int64, s varchar(16))");
        Ok(d, "INSERT INTO t VALUES (5, '" + kOld + "')");
        Ok(d, "INSERT INTO t VALUES (6, '" + kNew + "')");
        Ok(d, "DELETE FROM t WHERE id = 6");
        ASSERT_TRUE(rig->Snapshot(before.path).ok());
        ASSERT_EQ(testing_retire::RetireKeys(d.catalog(), rig->store(), &rig->wal(), "t", 6, 6),
                  1u);
        ASSERT_TRUE(rig->Snapshot(after.path).ok());
    }
    std::vector<std::size_t> live;
    CutEverywhere(before.path, after.path,
                  [&](Expeditor& db, bool, const std::string& where) {
                      CurrentCoreGuard as(0);
                      SCOPED_TRACE(where);
                      live.push_back(LiveAfterMount(db));
                      Answers(db.dispatcher(), "SELECT id, s FROM t", "id,s\\n5," + kOld);
                      Ok(db.dispatcher(), "INSERT INTO t VALUES (6, 'back')");
                  });
    ASSERT_FALSE(live.empty());
    EXPECT_EQ(live.front(), 9u) << "a chunk was released before the retire's record";
    EXPECT_EQ(live.back(), 4u) << "the whole log leaves a chunk behind";
    for (std::size_t i = 1; i < live.size(); ++i) EXPECT_LE(live[i], live[i - 1]);
}

}  // namespace
}  // namespace kds::server
