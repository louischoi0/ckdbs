#include "sim/mc_loop.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <map>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

#include "kds/base/current_core.hpp"
#include "kds/sched/coro.hpp"
#include "kds/sched/task.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/server/command_dispatcher.hpp"
#include "kds/server/session.hpp"
#include "sim/mc_instance.hpp"
#include "sim/rng.hpp"
#include "tests/bs/history.hpp"

namespace kds::sim {
namespace {

constexpr std::uint64_t kKeys = 6;          // rows of `kv`
constexpr std::int64_t kBound = 100;        // SUM(amt) a group
constexpr std::uint64_t kStepsPerTxn = 40;  // the crash draw's range, a transaction
constexpr std::uint64_t kMaxSteps = 400'000;  // a phase that does not end is a failure

using List = std::vector<std::uint64_t>;

struct Trace {
    std::uint64_t h = 1469598103934665603ull;
    void Mix(std::uint64_t v) {
        for (int i = 0; i < 8; ++i) {
            h ^= (v >> (8 * i)) & 0xff;
            h *= 1099511628211ull;
        }
    }
    void Mix(std::string_view s) {
        for (const char c : s) {
            h ^= static_cast<unsigned char>(c);
            h *= 1099511628211ull;
        }
        Mix(s.size());
    }
};

struct AcctRow {
    std::uint64_t id = 0;
    std::int64_t g = 0;
    std::int64_t amt = 0;
};

struct McTxn {
    history::Txn h;
    std::vector<AcctRow> acct;
};

// What the sessions share: the element and id counters and the group window,
// read at the moment a statement is issued - so they are the schedule's.
struct World {
    Trace trace;
    std::uint64_t next_element = 1;
    std::uint64_t next_acct_id = 1;
    std::uint64_t acct_attempts = 0;
};

struct McSession {
    McSession(std::uint32_t id_, std::uint32_t core_, Rng rng_, std::uint32_t txns)
        : id(id_), core(core_), rng(rng_), txns_left(txns) {}
    server::Session session;
    std::uint32_t id;
    std::uint32_t core;
    Rng rng;
    std::uint32_t txns_left;
    McTxn current;
    bool in_txn = false;
    bool commit_sent = false;
    bool done = false;
    std::vector<McTxn> finished;
    std::string failure;  // a reply the harness could not read
    // **The client's side of the schedule**: a statement is sent when the
    // driver says the client sends it (`go`), never as soon as the reply to
    // the one before it is in - or a transaction would run whole inside one
    // turn of its core and no other core's turn would ever fall inside it.
    bool go = false;
    bool in_statement = false;     // sent and not answered (`McInstance::NoteQuiet`)
    std::uint32_t think = 0;       // sends the client still lets pass
    std::uint32_t holder_think = 0;  // what a write sets `think` to (McConfig::holder_think)
    bool held = false;             // this transaction has taken its pause
    std::function<bool()> ready = [this] { return go; };
};

// A SELECT's rows: the reply's segments after each literal `\n`.
std::vector<std::string> Rows(const std::string& reply) {
    std::vector<std::string> rows;
    std::size_t at = reply.find("\\n");
    while (at != std::string::npos) {
        const std::size_t next = reply.find("\\n", at + 2);
        rows.push_back(reply.substr(at + 2, next == std::string::npos ? std::string::npos
                                                                     : next - at - 2));
        at = next;
    }
    return rows;
}

List Elements(const std::string& val) {
    List out;
    std::size_t at = 0;
    while (at < val.size()) {
        const std::size_t next = val.find(';', at);
        const std::string part =
            val.substr(at, next == std::string::npos ? std::string::npos : next - at);
        if (!part.empty()) out.push_back(std::stoull(part));
        if (next == std::string::npos) break;
        at = next + 1;
    }
    return out;
}

std::map<std::uint64_t, List> Lists(const std::string& reply) {
    std::map<std::uint64_t, List> out;
    for (const std::string& row : Rows(reply)) {
        const std::size_t comma = row.find(',');
        out[std::stoull(row.substr(0, comma))] =
            Elements(comma == std::string::npos ? "" : row.substr(comma + 1));
    }
    return out;
}

bool Is(const std::string& reply, std::string_view head) { return reply.rfind(head, 0) == 0; }
bool Err(const std::string& reply) { return Is(reply, "ERR"); }
// The refusals a client meets by contending; any other is a finding.
bool Contended(const std::string& reply) {
    return Is(reply, "ERR TXN_CONFLICT") || Is(reply, "ERR ASSERTION_VIOLATION");
}

history::Op Append(std::uint64_t key, std::uint64_t value) {
    history::Op op;
    op.append = true;
    op.key = key;
    op.value = value;
    return op;
}
history::Op Read(std::uint64_t key, List list) {
    history::Op op;
    op.key = key;
    op.read = std::move(list);
    return op;
}

// One session's transactions, through the served path - `DispatchAsync`,
// which parks where a statement waits.
sched::Coro RunSession(server::CommandDispatcher& d, McSession& s, World& w) {
    server::DispatchOutcome out;
    const auto send = [&]() -> sched::Coro {
        s.go = false;
        // A client that has not sent its next statement: idle, under a scope
        // (the reactor runs strict, CJ WE04).
        sched::WaitScope idle(stats::WaitEvent::kIdleClient);
        co_await sched::WaitUntil{&s.ready};
        s.in_statement = true;
        co_return Status::OK();
    };
    const auto run = [&](const std::string& sql) {
        return d.DispatchAsync(sql, &s.session, &out);
    };
    const auto note = [&] {
        s.in_statement = false;
        w.trace.Mix(s.id);
        w.trace.Mix(out.response);
    };
    while (s.txns_left > 0) {
        --s.txns_left;
        s.current = McTxn{};
        s.commit_sent = false;
        s.held = false;
        co_await send();
        co_await run("BEGIN");
        note();
        bool failed = !Is(out.response, "BEGIN");
        s.in_txn = !failed;
        const std::uint64_t ops = 1 + s.rng.Below(4);
        for (std::uint64_t i = 0; i < ops && !failed; ++i) {
            const std::uint64_t pick = s.rng.Below(100);
            const std::uint64_t k = 1 + s.rng.Below(kKeys);
            const std::string where = " WHERE k = " + std::to_string(k);
            if (pick < 30) {  // an insert under the assertion
                AcctRow row;
                row.id = w.next_acct_id++;
                // A window of two groups that slides as inserts are tried, so
                // two sessions meet in one group while it still has room.
                row.g = static_cast<std::int64_t>(w.acct_attempts++ / 4 + s.rng.Below(2));
                row.amt = s.rng.Range(30, 60);
                co_await send();
                co_await run("INSERT INTO acct VALUES (" + std::to_string(row.id) + ", " +
                             std::to_string(row.g) + ", " + std::to_string(row.amt) + ")");
                note();
                if (Is(out.response, "INSERTED")) {
                    s.current.acct.push_back(row);
                    if (!s.held) s.think = s.holder_think;
                    s.held = true;
                } else {
                    failed = true;
                    if (!Contended(out.response)) s.failure = "INSERT -> " + out.response;
                }
            } else if (pick < 60) {  // an append
                const std::uint64_t element = w.next_element++;
                co_await send();
                co_await run("UPDATE kv SET val = val || ';" + std::to_string(element) + "'" +
                             where);
                note();
                s.current.h.ops.push_back(Append(k, element));
                if (Contended(out.response)) {
                    failed = true;
                } else if (out.response != "UPDATED 1") {
                    s.failure = "UPDATE -> " + out.response;
                } else {
                    if (!s.held) s.think = s.holder_think;
                    s.held = true;
                }
            } else {  // a read, and for one in four a write of what it read
                const bool rmw = pick >= 90;
                co_await send();
                co_await run("SELECT k, val FROM kv" + where + (rmw ? " FOR UPDATE" : ""));
                note();
                if (Contended(out.response)) {
                    failed = true;
                    continue;
                }
                const auto lists = Lists(out.response);
                const auto it = lists.find(k);
                if (it == lists.end()) {
                    s.failure = "SELECT -> " + out.response;
                    failed = true;
                    continue;
                }
                s.current.h.ops.push_back(Read(k, it->second));
                if (!rmw) continue;
                const std::uint64_t element = w.next_element++;
                std::string val;
                for (const std::uint64_t e : it->second) val += ";" + std::to_string(e);
                co_await send();
                co_await run("UPDATE kv SET val = '" + val + ";" + std::to_string(element) + "'" +
                             where);
                note();
                s.current.h.ops.push_back(Append(k, element));
                if (Contended(out.response)) {
                    failed = true;
                } else if (out.response != "UPDATED 1") {
                    s.failure = "UPDATE -> " + out.response;
                }
            }
        }
        if (failed || s.rng.Chance(10)) {
            co_await send();
            co_await run("ROLLBACK");
            note();
            s.current.h.outcome = history::Outcome::kAborted;
        } else {
            co_await send();
            s.commit_sent = true;
            co_await run("COMMIT");
            note();
            s.current.h.outcome = Is(out.response, "COMMIT") ? history::Outcome::kCommitted
                                                             : history::Outcome::kIndeterminate;
        }
        s.in_txn = false;
        s.commit_sent = false;
        s.finished.push_back(std::move(s.current));
    }
    s.done = true;
    co_return Status::OK();
}

// ---- `McConfig::churn`: the statements that free pages ---------------------

// What a churn statement left: acknowledged there or gone, or cut in flight.
enum class Fate { kThere, kGone, kUnsure };

struct Churn {
    std::map<std::uint64_t, Fate> rows;     // `fill`'s keys
    std::map<std::string, Fate> tables;     // the tables created and dropped
    // The keys a session's transaction in flight would add or take: at a cut
    // all of them are there or none is. One a session, emptied at its answer.
    std::map<std::uint32_t, std::vector<std::uint64_t>> in_flight;
    std::uint64_t next_block = 0;
    std::uint64_t next_table = 0;
};

constexpr std::uint64_t kBlockRows = 16;  // wide rows, about two leaves
constexpr std::uint64_t kChurnRounds = 3;  // a transaction of `McConfig::txns`

// A row's value, which its key determines: a page handed to another owner
// while recovery still wrote the old one into it reads wrong here.
std::string WideValue(std::uint64_t k) {
    std::string v = "r" + std::to_string(k) + ":";
    v.resize(900, static_cast<char>('a' + k % 26));
    return v;
}

sched::Coro RunChurn(server::CommandDispatcher& d, McSession& s, World& w, Churn& churn,
                     bool heap) {
    server::DispatchOutcome out;
    // One autocommit statement; `fate` is what each thing it names is while
    // the statement is in flight, and `done` once acknowledged. A refused
    // one is rolled back whole, so what it named is as before.
    const auto send = [&](const std::string& sql) -> sched::Coro {
        s.go = false;
        {
            sched::WaitScope idle(stats::WaitEvent::kIdleClient);
            co_await sched::WaitUntil{&s.ready};
        }
        s.in_statement = true;
        co_await d.DispatchAsync(sql, &s.session, &out);
        s.in_statement = false;
        w.trace.Mix(s.id);
        w.trace.Mix(out.response);
        co_return Status::OK();
    };
    const auto settle = [](Fate& fate, Fate before, bool ok, Fate after) {
        fate = ok ? after : before;
    };
    std::vector<std::uint64_t> blocks;  // this session's, oldest first
    for (std::uint32_t round = 0; round < s.txns_left * kChurnRounds; ++round) {
        const std::uint64_t block = churn.next_block++;
        const std::uint64_t first = 1 + block * kBlockRows;
        std::vector<std::uint64_t>& mine = churn.in_flight[s.id];
        // One round in two the block is one transaction, held open beside the
        // other cores' deletes, divisions and unlinks, and one in three of
        // those is rolled back: its rows sit in leaves that are emptied
        // around them.
        const bool whole = s.rng.Chance(50);
        const bool rolled_back = whole && s.rng.Chance(33);
        if (whole) co_await send("BEGIN");
        bool open_ok = true;
        for (std::uint64_t k = first; k < first + kBlockRows; k += 4) {
            std::string sql = "INSERT INTO fill VALUES ";
            for (std::uint64_t i = k; i < k + 4; ++i) {
                sql += (i == k ? "(" : ", (") + std::to_string(i) + ", '" + WideValue(i) + "')";
                churn.rows[i] = whole ? Fate::kGone : Fate::kUnsure;
                if (!whole) mine.push_back(i);
            }
            co_await send(sql);
            const bool ok = Is(out.response, "INSERTED");
            open_ok = open_ok && ok;
            if (whole) continue;
            mine.clear();
            for (std::uint64_t i = k; i < k + 4; ++i) {
                settle(churn.rows[i], Fate::kGone, ok, Fate::kThere);
            }
        }
        if (whole) {
            const bool commit = open_ok && !rolled_back;
            if (commit) {
                for (std::uint64_t i = first; i < first + kBlockRows; ++i) {
                    churn.rows[i] = Fate::kUnsure;
                    mine.push_back(i);
                }
            }
            co_await send(commit ? "COMMIT" : "ROLLBACK");
            mine.clear();
            for (std::uint64_t i = first; i < first + kBlockRows; ++i) {
                settle(churn.rows[i], Fate::kGone, commit && Is(out.response, "COMMIT"),
                       Fate::kThere);
            }
        }
        blocks.push_back(block);
        if (blocks.size() > 1) {
            const std::uint64_t old = 1 + blocks.front() * kBlockRows;
            std::map<std::uint64_t, Fate> before;
            for (std::uint64_t i = old; i < old + kBlockRows; ++i) {
                before[i] = churn.rows[i];
                if (before[i] != Fate::kThere) continue;
                churn.rows[i] = Fate::kUnsure;
                mine.push_back(i);
            }
            co_await send("DELETE FROM fill WHERE id >= " + std::to_string(old) + " AND id < " +
                          std::to_string(old + kBlockRows));
            mine.clear();
            const bool ok = Is(out.response, "DELETED");
            for (const auto& [i, fate] : before) settle(churn.rows[i], fate, ok, Fate::kGone);
            if (ok) blocks.erase(blocks.begin());
        }
        const std::string table = "gone" + std::to_string(churn.next_table++);
        Fate& fate = churn.tables[table] = Fate::kUnsure;  // a map's element stays put
        co_await send("CREATE TABLE " + table +
                      (heap ? " (id int64 PRIMARY KEY, v varchar(1000)) HEAP"
                            : " (id int64, v varchar(1000)) BTREE"));
        settle(fate, Fate::kGone, Is(out.response, "CREATED"), Fate::kThere);
        if (fate != Fate::kThere) continue;
        for (std::uint64_t k = 1; k <= 12; k += 4) {
            std::string sql = "INSERT INTO " + table + " VALUES ";
            for (std::uint64_t i = k; i < k + 4; ++i) {
                sql += (i == k ? "(" : ", (") + std::to_string(i) + ", '" + WideValue(i) + "')";
            }
            co_await send(sql);
        }
        fate = Fate::kUnsure;
        co_await send("DROP TABLE " + table);
        settle(fate, Fate::kThere, Is(out.response, "DROPPED"), Fate::kGone);
    }
    s.done = true;
    co_return Status::OK();
}

// ---- `McConfig::heap`: TPC-C's shapes over heaps ----------------------------

constexpr std::uint64_t kCustomers = 12;
constexpr std::uint64_t kBand = 10;        // `ord`'s keys a session; only it writes them
constexpr std::uint64_t kQueueSlots = 12;  // `q`'s keys, every session's
constexpr std::uint64_t kOrderRounds = 5;  // a transaction of `McConfig::txns`

// What a transaction changed. The parts of two transactions commute: a key of
// `ord` has one writer, a queued row is named by its stamp, a balance is a sum.
struct OrderEffect {
    std::map<std::uint64_t, std::optional<std::string>> ord;  // `c,amt,note`, or gone
    std::map<std::uint64_t, std::uint64_t> queued;            // stamp -> key in `q`
    std::set<std::uint64_t> taken;                            // stamps deleted from `q`
    std::map<std::uint64_t, std::int64_t> bal;
    // False where a queued row is taken a second time.
    bool Add(const OrderEffect& e) {
        for (const auto& [k, row] : e.ord) ord[k] = row;
        queued.insert(e.queued.begin(), e.queued.end());
        for (const auto& [k, by] : e.bal) bal[k] += by;
        const std::size_t both = taken.size() + e.taken.size();
        taken.insert(e.taken.begin(), e.taken.end());
        return taken.size() == both;
    }
    bool Live(std::uint64_t k) const {
        const auto it = ord.find(k);
        return it != ord.end() && it->second.has_value();
    }
};

struct Orders {
    OrderEffect acked;
    // A commit sent and not answered, one a session: at a cut, all or none.
    std::map<std::uint32_t, OrderEffect> in_flight;
    std::uint64_t next_stamp = 1;
    std::uint64_t rebound = 0;
    std::uint64_t compared = 0;
    std::uint64_t delivered = 0;
    std::set<std::string> placed_at;  // the replies' places, one a slot
    std::uint64_t reused = 0;
};

using KeyedRows = std::map<std::uint64_t, std::string>;  // id -> the row's text

std::string CustLast(std::uint64_t c) { return "last" + std::to_string(c % 3); }

// A reply's rows by their first column, or why it is no such answer.
std::optional<KeyedRows> ById(const std::string& reply, std::string& why) {
    if (Err(reply)) {
        why = reply;
        return std::nullopt;
    }
    KeyedRows out;
    for (const std::string& row : Rows(reply)) {
        if (!out.emplace(std::stoull(row.substr(0, row.find(','))), row).second) {
            why = "a row twice: " + reply;
            return std::nullopt;
        }
    }
    return out;
}

// The number in column `at` of a row's text.
std::int64_t Column(const std::string& row, int at) {
    std::size_t from = 0;
    while (at-- > 0) from = row.find(',', from) + 1;
    return std::stoll(row.substr(from));
}

constexpr const char* kReadCust = "SELECT id, bal FROM cust";
constexpr const char* kReadOrd = "SELECT id, c, amt, note FROM ord";
constexpr const char* kReadQ = "SELECT id, o FROM q";

sched::Coro RunOrders(server::CommandDispatcher& d, McSession& s, World& w, Orders& o) {
    server::DispatchOutcome out;
    // `commits`: what the statement would commit, in flight once it is sent.
    const auto send = [&](const std::string& sql,
                          const OrderEffect* commits = nullptr) -> sched::Coro {
        s.go = false;
        {
            sched::WaitScope idle(stats::WaitEvent::kIdleClient);
            co_await sched::WaitUntil{&s.ready};
        }
        s.in_statement = true;
        if (commits != nullptr) o.in_flight[s.id] = *commits;
        co_await d.DispatchAsync(sql, &s.session, &out);
        s.in_statement = false;
        w.trace.Mix(s.id);
        w.trace.Mix(out.response);
        co_return Status::OK();
    };
    Rng& rng = s.rng;
    const auto n = [](auto v) { return std::to_string(v); };
    const auto wrong = [&](const std::string& what) {
        if (s.failure.empty()) s.failure = what;
    };
    // The refusal a client meets by contending; any other is a finding.
    const auto refused = [&](const std::string& sql) {
        if (!Is(out.response, "ERR TXN_CONFLICT")) wrong(sql + " -> " + out.response);
    };
    const std::uint64_t band = 1 + s.id * kBand;
    std::uint64_t hot = 0;
    std::map<std::uint64_t, std::uint64_t> had;  // key -> the customer it last had
    for (std::uint32_t round = 0; round < s.txns_left * kOrderRounds; ++round) {
        const std::uint64_t pick = rng.Below(100);
        // Half the rounds stay on the key this session last deleted or named
        // again, and half of those name it under the customer it had: its
        // tombstone and its row then carry one index key.
        const std::uint64_t at = hot != 0 && rng.Chance(50) ? hot : band + rng.Below(kBand);
        if (pick < 25) {
            // ---- One snapshot read by scan, by key and by index ------------
            std::uint64_t c = 1 + rng.Below(kCustomers);
            if (had.count(at) != 0 && rng.Chance(50)) c = had[at];
            const std::uint64_t lo = 1 + rng.Below(kQueueSlots);
            // What each read must equal: the scan of its table, kept by `keep`,
            // the first `limit` of it from the low end or the high one.
            struct Expect {
                std::string sql;
                std::string scan;
                std::function<bool(std::uint64_t, const std::string&)> keep;
                int limit = 0;  // negative: from the high end
                int order = 0;  // of the ids: 1 ascending, -1 descending
            };
            const auto keyed = [](std::uint64_t k) {
                return [k](std::uint64_t id, const std::string&) { return id == k; };
            };
            const auto of_c = [c](std::uint64_t, const std::string& row) {
                return Column(row, 1) == static_cast<std::int64_t>(c);
            };
            const std::uint64_t other = 1 + rng.Below(kBand * (s.id + 1));
            const std::string cust = kReadCust, ord = kReadOrd, q = kReadQ;
            std::vector<Expect> reads = {
                {cust, cust, {}},
                {ord, ord, {}},
                {q, q, {}},
                {cust + " WHERE id = " + n(c), cust, keyed(c)},
                {cust + " WHERE d = " + n(c % 2) + " AND last = '" + CustLast(c) +
                     "' ORDER BY first",
                 cust,
                 [c](std::uint64_t id, const std::string&) {
                     return id % 2 == c % 2 && CustLast(id) == CustLast(c);
                 },
                 0, -1},  // `first` falls as the id rises
                {ord + " WHERE c = " + n(c), ord, of_c},
                {ord + " WHERE c = " + n(c) + " ORDER BY id DESC LIMIT 1", ord, of_c, -1},
                {ord + " WHERE id = " + n(at), ord, keyed(at)},
                {ord + " WHERE id = " + n(other), ord, keyed(other)},
                {ord + " WHERE id >= " + n(band) + " AND id < " + n(band + kBand), ord,
                 [band](std::uint64_t id, const std::string&) {
                     return id >= band && id < band + kBand;
                 }},
                {q + " WHERE id >= " + n(lo) + " ORDER BY id LIMIT 2", q,
                 [lo](std::uint64_t id, const std::string&) { return id >= lo; }, 2, 1}};
            for (std::size_t i = reads.size() - 1; i > 0; --i) {
                std::swap(reads[i], reads[rng.Below(i + 1)]);
            }
            std::map<std::string, std::string> replies;
            co_await send("BEGIN ISOLATION LEVEL REPEATABLE READ READ ONLY");
            for (const Expect& e : reads) {
                co_await send(e.sql);
                replies[e.sql] = out.response;
            }
            co_await send("COMMIT");
            std::map<std::string, KeyedRows> scans;
            for (const Expect& e : reads) {
                std::string why;
                const auto got = ById(replies[e.sql], why);
                const auto all = ById(replies[e.scan], why);
                if (!got || !all) {
                    wrong(e.sql + " -> " + why);
                    continue;
                }
                if (!e.keep) scans[e.sql] = *all;
                KeyedRows expected;
                for (const auto& [id, row] : *all) {
                    if (!e.keep || e.keep(id, row)) expected.emplace(id, row);
                }
                const std::size_t most = e.limit == 0 ? expected.size() : std::abs(e.limit);
                while (expected.size() > most) {
                    expected.erase(e.limit > 0 ? std::prev(expected.end()) : expected.begin());
                }
                std::vector<std::string> in_order;
                for (const auto& [id, row] : expected) in_order.push_back(row);
                if (e.order < 0) std::reverse(in_order.begin(), in_order.end());
                if (*got != expected || (e.order != 0 && Rows(replies[e.sql]) != in_order)) {
                    wrong(e.sql + " -> " + replies[e.sql] + " and the scan in its snapshot -> " +
                          replies[e.scan]);
                }
            }
            if (!s.failure.empty()) break;
            std::int64_t total = 0;
            for (const auto& [id, row] : scans[cust]) total += Column(row, 1);
            if (scans[cust].size() != kCustomers || total != 0) {
                wrong("one snapshot's balances sum to " + n(total) + ": " + replies[cust]);
            }
            // This session's own keys, which no one else writes, read as it
            // was acknowledged.
            for (std::uint64_t k = band; k < band + kBand; ++k) {
                const auto got = scans[ord].find(k);
                const bool there = got != scans[ord].end();
                if (there != o.acked.Live(k) ||
                    (there && got->second != n(k) + "," + *o.acked.ord[k])) {
                    wrong("ord " + n(k) + " reads " + (there ? got->second : "gone") +
                          " to its writer, acknowledged " +
                          (o.acked.Live(k) ? *o.acked.ord[k] : "gone"));
                }
            }
            ++o.compared;
            continue;
        }
        // ---- A write: one statement in autocommit, or a transaction --------
        const bool whole = pick >= 45;
        const bool delivery = pick >= 80;
        OrderEffect effect;
        bool ok = true;
        const bool repeatable = whole && rng.Chance(25);
        if (whole) {
            co_await send(repeatable ? "BEGIN ISOLATION LEVEL REPEATABLE READ" : "BEGIN");
            if (!Is(out.response, "BEGIN")) wrong("BEGIN -> " + out.response);
        }
        if (!delivery) {
            // `ord`: a key placed, moved to another customer, or deleted.
            std::uint64_t of = 1 + rng.Below(kCustomers);
            if (had.count(at) != 0 && rng.Chance(50)) of = had[at];
            const std::string c = n(of);
            const std::string amt = n(rng.Below(1000));
            const std::string note(rng.Chance(25) ? 90 + rng.Below(200) : rng.Below(20),
                                   static_cast<char>('a' + rng.Below(26)));
            const std::string where = " WHERE id = " + n(at);
            const bool there = o.acked.Live(at);
            const bool remove = there && rng.Chance(60);
            std::string sql;
            if (!there) {
                sql = "INSERT INTO ord VALUES (" + n(at) + ", " + c + ", " + amt + ", '" + note + "')";
            } else if (remove) {
                sql = "DELETE FROM ord" + where;
            } else {
                sql = "UPDATE ord SET c = " + c + ", amt = " + amt + ", note = '" + note + "'" + where;
            }
            effect.ord[at] = remove ? std::nullopt : std::optional(c + "," + amt + "," + note);
            co_await send(sql, whole ? nullptr : &effect);
            ok = Is(out.response, !there ? "INSERTED" : remove ? "DELETED 1" : "UPDATED 1");
            if (!ok) refused(sql);
            if (ok && !remove) had[at] = of;
            if (ok && (remove || !there)) hot = at;
            if (ok && !there) {
                const std::size_t place = out.response.find("page=");
                if (!o.placed_at.insert(out.response.substr(place)).second) ++o.reused;
            }
            // A transaction reads its own write, by key and by index.
            std::vector<std::string> reads;
            if (ok && whole) reads = {kReadOrd + where, std::string(kReadOrd) + " WHERE c = " + c};
            for (const std::string& read : reads) {
                co_await send(read);
                std::string why;
                const auto got = ById(out.response, why);
                if (!got) {
                    wrong(read + " -> " + why);
                    continue;
                }
                const auto row = got->find(at);
                if ((row == got->end()) != remove ||
                    (!remove && row->second != n(at) + "," + *effect.ord[at])) {
                    wrong(read + " after " + sql + " -> " + out.response);
                }
            }
        }
        if (whole && !delivery && ok) {
            const std::uint64_t stamp = o.next_stamp++;
            const std::uint64_t slot = 1 + rng.Below(kQueueSlots);
            const std::string put = "INSERT INTO q VALUES (" + n(slot) + ", " + n(stamp) + ")";
            // A duplicate is one only of a row that could hold the key while
            // the statement ran: acknowledged, or its commit sent.
            const auto queued_at = [&](bool live) {
                std::size_t rows = 0;
                const auto count = [&](const OrderEffect& e) {
                    for (const auto& [row, k] : e.queued) {
                        if (k == slot && !(live && o.acked.taken.count(row) != 0)) ++rows;
                    }
                };
                count(o.acked);
                for (const auto& [session, e] : o.in_flight) count(e);
                return rows;
            };
            const bool held = queued_at(true) != 0;
            const std::size_t before = queued_at(false);
            co_await send(put);
            ok = Is(out.response, "INSERTED");
            if (ok) effect.queued[stamp] = slot;
            if (!ok && out.response.find("duplicate tuple key") == std::string::npos) refused(put);
            // (A REPEATABLE READ insert is refused a key deleted after its snapshot.)
            if (!ok && Is(out.response, "ERR ALREADY_EXISTS") && !held &&
                queued_at(false) == before &&
                out.response.find("REPEATABLE READ") == std::string::npos) {
                wrong(put + ", a free key -> " + out.response);
            }
        }
        if (whole && ok) {
            const std::uint64_t from = 1 + rng.Below(kCustomers);
            const std::uint64_t to = 1 + (from + rng.Below(kCustomers - 1)) % kCustomers;
            const std::int64_t by = 1 + static_cast<std::int64_t>(rng.Below(100));
            for (const bool credit : {false, true}) {
                const std::string sql = std::string("UPDATE cust SET bal = bal ") +
                                        (credit ? "+ " : "- ") + n(by) +
                                        " WHERE id = " + n(credit ? to : from);
                co_await send(sql);
                ok = Is(out.response, "UPDATED 1");
                if (!ok) refused(sql);
                if (!ok) break;
                effect.bal[credit ? to : from] += credit ? by : -by;
            }
        }
        if (delivery && ok) {
            // The oldest queued row found, then claimed by its key and deleted.
            // Half the time the read claims it: its first row is then no later
            // than any that stood committed and undeleted all through it.
            const std::uint64_t lo = 1 + rng.Below(3);
            const bool window = rng.Chance(50);
            const std::string oldest = std::string(kReadQ) + " WHERE id >= " + n(lo) +
                                       " ORDER BY id LIMIT 1" + (window ? " FOR UPDATE" : "");
            const auto standing = [&] {
                std::map<std::uint64_t, std::uint64_t> rows;  // stamp -> key
                for (const auto& [row, k] : o.acked.queued) {
                    if (k >= lo && o.acked.taken.count(row) == 0) rows.emplace(row, k);
                }
                for (const auto& [session, e] : o.in_flight) {
                    for (const std::uint64_t row : e.taken) rows.erase(row);
                }
                return rows;
            };
            const auto before = standing();
            co_await send(oldest);
            ok = !Err(out.response);
            if (!ok) refused(oldest);
            const std::vector<std::string> found = Rows(out.response);
            if (ok && window && !repeatable) {
                for (const auto& [row, k] : standing()) {
                    if (before.count(row) != 0 &&
                        (found.empty() || k < static_cast<std::uint64_t>(Column(found[0], 0)))) {
                        wrong(oldest + " -> " + out.response + ", past the row " + n(row) +
                              " queued at " + n(k));
                    }
                }
            }
            if (ok && !found.empty()) {
                const std::string where = " WHERE id = " + n(Column(found[0], 0));
                co_await send(kReadQ + where + " FOR UPDATE");
                ok = !Err(out.response);
                if (!ok) refused("the claim" + where);
                const std::vector<std::string> claimed = Rows(out.response);
                if (ok && !claimed.empty()) {
                    co_await send("DELETE FROM q" + where);
                    ok = Is(out.response, "DELETED 1");
                    if (!ok) wrong("DELETE FROM q" + where + ", a claimed row -> " + out.response);
                    effect.taken.insert(static_cast<std::uint64_t>(Column(claimed[0], 1)));
                }
            }
        }
        if (whole) {
            const bool commit = ok && !rng.Chance(15);
            co_await send(commit ? "COMMIT" : "ROLLBACK", commit ? &effect : nullptr);
            if (!commit && Err(out.response)) wrong("ROLLBACK -> " + out.response);
            ok = commit && Is(out.response, "COMMIT");
            if (commit && !ok) wrong("COMMIT -> " + out.response);
        }
        o.in_flight.erase(s.id);
        if (!ok) continue;
        for (const auto& [k, row] : effect.ord) {
            if (row && o.acked.ord.count(k) != 0 && !o.acked.Live(k)) ++o.rebound;
        }
        o.delivered += effect.taken.size();
        if (!o.acked.Add(effect)) wrong("a queued row was delivered twice");
    }
    s.done = true;
    co_return Status::OK();
}

// A statement on core 0 outside any phase: the setup's and the verdict's.
std::string Exec(McInstance& in, const std::string& sql) {
    const CurrentCoreGuard as(0);
    return in.core(0).dispatcher().Dispatch(sql).response;
}

struct Run {
    const McConfig& config;
    McResult& r;
    World world;
    std::vector<McTxn> all;  // every transaction of every phase, outcomes settled
    Churn churn;             // `McConfig::churn`'s oracle, over both phases
    Orders orders;           // `McConfig::heap`'s, likewise

    // A relation's DDL: its tuple key column, the others, its storage.
    std::string Table(const std::string& name, const std::string& key,
                      const std::string& rest) const {
        return "CREATE TABLE " + name + " (" + key + " int64" +
               (config.heap ? " PRIMARY KEY, " : ", ") + rest +
               (config.heap ? ") HEAP" : ") BTREE");
    }

    void Fail(const std::string& what) {
        if (r.ok) {
            r.ok = false;
            r.failure = what;
        }
    }

    // One phase: `sessions` over the cores, driven by `rng` until every
    // session ends or `crash_step` arrives. True when the phase ran to its
    // end; false when it stopped at the crash step (the sessions' open
    // transactions are then settled as the cut settles them).
    bool Phase(McInstance& in, Rng plan, Rng rng, std::uint64_t crash_step) {
        std::vector<std::unique_ptr<McSession>> sessions;
        for (std::uint32_t i = 0; i < config.sessions; ++i) {
            const std::uint32_t core = i % in.cores();
            sessions.push_back(std::make_unique<McSession>(
                i, core, plan.Fork("session" + std::to_string(i)), config.txns));
            // The first session of each core is its holder.
            if (i < in.cores()) sessions.back()->holder_think = config.holder_think;
            const CurrentCoreGuard as(core);
            in.core(core).scheduler().Submit(sched::MakeCoroTask(
                sched::SchedulingGroup::kForeground,
                RunSession(in.core(core).dispatcher(), *sessions.back(), world)));
        }
        if (config.churn) {
            for (std::uint32_t core = 0; core < in.cores(); ++core) {
                const std::uint32_t id = static_cast<std::uint32_t>(sessions.size());
                sessions.push_back(std::make_unique<McSession>(
                    id, core, plan.Fork("churn" + std::to_string(core)), config.txns));
                const CurrentCoreGuard as(core);
                in.core(core).scheduler().Submit(sched::MakeCoroTask(
                    sched::SchedulingGroup::kForeground,
                    RunChurn(in.core(core).dispatcher(), *sessions.back(), world, churn,
                             config.heap)));
            }
        }
        for (std::uint32_t i = 0; config.heap && i < std::max(4u, in.cores()); ++i) {
            const std::uint32_t core = i % in.cores();
            sessions.push_back(std::make_unique<McSession>(
                i, core, plan.Fork("orders" + std::to_string(i)), config.txns));
            const CurrentCoreGuard as(core);
            in.core(core).scheduler().Submit(sched::MakeCoroTask(
                sched::SchedulingGroup::kForeground,
                RunOrders(in.core(core).dispatcher(), *sessions.back(), world, orders)));
        }
        const bool ticks = config.churn || config.heap;  // `McOptions::reclaim`
        const auto all_done = [&] {
            for (const auto& s : sessions) {
                if (!s->done) return false;
            }
            return true;
        };
        // Cadence runs completed in this phase: the anchor's count past the
        // mount's completion checkpoints and any earlier phase's.
        const std::size_t runs_at_start = in.run_cores().size();
        const auto runs = [&] { return in.run_cores().size() - runs_at_start; };
        const auto open_on_every_core = [&] {
            std::set<std::uint32_t> open;
            for (const auto& s : sessions) {
                if (s->in_txn && !s->current.h.ops.empty()) open.insert(s->core);
            }
            return open.size() == in.cores();
        };
        bool crashed = false;
        std::uint64_t step = 0;
        for (; step < kMaxSteps; ++step) {
            if (step >= crash_step &&
                (config.crash_after_runs == 0 ||
                 (runs() == config.crash_after_runs && open_on_every_core()))) {
                crashed = true;
                break;
            }
            if (all_done()) break;
            // The actor: a core's turn, or the writer's pass.
            // or a client sending its next statement.
            const std::uint64_t actor = rng.Below(in.cores() + 1 + sessions.size());
            bool did = false;
            if (actor < in.cores()) {
                did = in.TurnCore(static_cast<std::uint32_t>(actor));
                // Core 0's tick, between two of its iterations.
                if (ticks && std::none_of(sessions.begin(), sessions.end(), [&](const auto& s) {
                        return s->core == actor && s->in_statement;
                    })) {
                    in.NoteQuiet(static_cast<std::uint32_t>(actor));
                }
                if (ticks && actor == 0) {
                    if (Status s = in.ReclaimTick(); !s.ok()) Fail("reclaim tick: " + s.message());
                }
            } else if (actor == in.cores()) {
                did = in.StepWriter();
            } else {
                McSession& client = *sessions[actor - in.cores() - 1];
                if (client.think > 0) {
                    --client.think;  // a holder's pause: the statement is not sent yet
                } else {
                    did = !client.go;
                    client.go = true;
                }
            }
            world.trace.Mix(actor * 2 + (did ? 1 : 0));
            // The clock: mostly a few microseconds, sometimes a tick's worth,
            // rarely a cadence's.
            const std::uint64_t jump = rng.Below(100);
            in.clock().Advance(jump < 80   ? static_cast<sched::MonoTimeNs>(rng.Below(50'000))
                               : jump < 97 ? 1'000'000
                                           : 10'000'000);
        }
        r.steps += step;
        if (step == kMaxSteps) {
            Fail("a phase did not end in " + std::to_string(kMaxSteps) + " steps");
            // Its parked frames name `sessions`, which dies with this call.
            for (std::uint32_t id = 0; id < in.cores(); ++id) {
                const CurrentCoreGuard as(id);
                in.core(id).scheduler().DiscardTasks();
            }
        }
        if (crashed) {
            r.crashed = true;
            r.checkpoints_before_crash = runs();
            r.idle_skipped_before_crash = in.IdleSkipped();
            const std::vector<std::uint32_t>& ran = in.run_cores();
            if (runs() > 0) r.last_run_core = static_cast<std::int32_t>(ran.back());
            // Whether the runs were strictly rotated (`McResult::runs_rotated`).
            for (std::size_t i = runs_at_start; i < ran.size(); ++i) {
                for (std::size_t j = i + 1; j < ran.size() && j < i + in.cores(); ++j) {
                    if (ran[i] == ran[j]) r.runs_rotated = false;
                }
            }
            std::set<std::uint32_t> open_cores;
            for (const auto& s : sessions) {
                if (!s->in_txn) continue;
                ++r.open_at_crash;
                open_cores.insert(s->core);
                // A transaction whose `COMMIT` was not yet asked for cannot
                // have committed; one whose `COMMIT` was in flight may have.
                s->current.h.outcome = s->commit_sent ? history::Outcome::kIndeterminate
                                                      : history::Outcome::kAborted;
                s->finished.push_back(std::move(s->current));
            }
            r.cores_open_at_crash = static_cast<std::uint32_t>(open_cores.size());
            // The cut: whole, the log's unsynced run cut inside, or that and
            // a subset of the unsynced page writes kept.
            const std::uint64_t kind = config.tear ? 2 : rng.Below(3);
            world.trace.Mix(kind);
            // A snapshot's lease names its core's manager, which the cut takes.
            for (const auto& s : sessions) {
                const CurrentCoreGuard as(s->core);
                if (auto* read_only = s->session.read_only_txn()) read_only->lease = {};
            }
            if (kind == 0) {
                in.Crash();
            } else {
                const std::uint64_t keep = rng.Below(in.UnsyncedLogBytes() + 1);
                world.trace.Mix(keep);
                r.torn_pages +=
                    in.CrashCut(keep, /*persist_pages=*/kind == 2, rng.Next(), config.tear);
            }
        }
        for (auto& s : sessions) {
            if (!s->failure.empty()) Fail("session " + std::to_string(s->id) + ": " + s->failure);
            for (McTxn& t : s->finished) all.push_back(std::move(t));
        }
        return !crashed;
    }

    // `McConfig::churn`'s verdict. A transaction cut in flight may have
    // committed, whole or not at all (`Churn::in_flight`); what it left is
    // taken as read, so the second phase's verdict holds it.
    void VerifyChurn(McInstance& in) {
        const std::string fill = Exec(in, "SELECT id, v FROM fill");
        world.trace.Mix(fill);
        if (Err(fill)) return Fail("SELECT fill -> " + fill);
        std::set<std::uint64_t> there;
        for (const std::string& row : Rows(fill)) {
            const std::size_t comma = row.find(',');
            const std::uint64_t k = std::stoull(row.substr(0, comma));
            if (!there.insert(k).second) Fail("fill holds key " + std::to_string(k) + " twice");
            if (comma == std::string::npos || row.substr(comma + 1) != WideValue(k)) {
                Fail("fill's row " + std::to_string(k) + " does not read what was written");
            }
        }
        for (auto& [session, keys] : churn.in_flight) {
            const auto n = std::count_if(keys.begin(), keys.end(),
                                         [&](std::uint64_t k) { return there.count(k) != 0; });
            if (n != 0 && n != static_cast<std::ptrdiff_t>(keys.size())) {
                Fail("session " + std::to_string(session) + "'s cut transaction left " +
                     std::to_string(n) + " of " + std::to_string(keys.size()) + " rows of fill");
            }
            keys.clear();
        }
        for (auto& [k, fate] : churn.rows) {
            const bool present = there.erase(k) != 0;
            if (fate == Fate::kThere && !present) Fail("fill lost row " + std::to_string(k));
            if (fate == Fate::kGone && present) Fail("fill still holds row " + std::to_string(k));
            fate = present ? Fate::kThere : Fate::kGone;
        }
        if (!there.empty()) Fail("fill holds row " + std::to_string(*there.begin()) + " nobody wrote");
        for (auto& [table, fate] : churn.tables) {
            const std::string read = Exec(in, "SELECT id, v FROM " + table);
            const bool present = !Err(read);
            if (fate == Fate::kThere && !present) Fail("table " + table + " is lost: " + read);
            if (fate == Fate::kGone && present) Fail("dropped table " + table + " is there");
            fate = present ? Fate::kThere : Fate::kGone;
            for (const std::string& row : present ? Rows(read) : std::vector<std::string>{}) {
                const std::size_t comma = row.find(',');
                if (row.substr(comma + 1) != WideValue(std::stoull(row.substr(0, comma)))) {
                    Fail("table " + table + " holds a row nobody wrote");
                }
            }
        }
    }

    // `McConfig::heap`'s verdict: the tables hold every acknowledged
    // transaction and some set of those cut in flight, each whole; and a scan,
    // the key and the index read every row alike.
    void VerifyOrders(McInstance& in) {
        const auto rows_of = [&](const std::string& sql) -> std::optional<KeyedRows> {
            const std::string reply = Exec(in, sql);
            world.trace.Mix(reply);
            std::string why;
            auto rows = ById(reply, why);
            if (!rows) Fail(sql + " -> " + why);
            return rows;
        };
        const auto ord = rows_of(kReadOrd), q = rows_of(kReadQ), cust = rows_of(kReadCust);
        if (!ord || !q || !cust) return;
        // What differs between the tables and `state`; empty where nothing does.
        const auto differs = [&](const OrderEffect& state) {
            KeyedRows rows, queued, balances;
            for (const auto& [k, row] : state.ord) {
                if (row) rows[k] = std::to_string(k) + "," + *row;
            }
            std::string out;
            for (const auto& [stamp, k] : state.queued) {
                if (state.taken.count(stamp) != 0) continue;
                const std::string row = std::to_string(k) + "," + std::to_string(stamp);
                if (!queued.emplace(k, row).second) out += " q owes key " + row + " twice;";
            }
            for (const std::uint64_t stamp : state.taken) {
                if (state.queued.count(stamp) == 0) out += " q lost taken row " + std::to_string(stamp) + ";";
            }
            for (std::uint64_t c = 1; c <= kCustomers; ++c) {
                const auto it = state.bal.find(c);
                balances[c] = std::to_string(c) + "," +
                              std::to_string(it == state.bal.end() ? 0 : it->second);
            }
            const auto compare = [&](const char* table, const KeyedRows& want, const KeyedRows& has) {
                for (const auto& [k, row] : want) {
                    const auto it = has.find(k);
                    if (it == has.end() || it->second != row) {
                        out += std::string(" ") + table + " owes " + row + ";";
                    }
                }
                for (const auto& [k, row] : has) {
                    const auto it = want.find(k);
                    if (it == want.end() || it->second != row) {
                        out += std::string(" ") + table + " holds " + row + ";";
                    }
                }
            };
            compare("ord", rows, *ord);
            compare("q", queued, *q);
            compare("cust", balances, *cust);
            return out;
        };
        std::vector<OrderEffect> cut;
        for (const auto& [session, effect] : orders.in_flight) cut.push_back(effect);
        orders.in_flight.clear();
        bool found = false;
        for (std::uint64_t set = 0; !found && set < (std::uint64_t{1} << cut.size()); ++set) {
            OrderEffect state = orders.acked;
            bool once = true;
            for (std::size_t i = 0; i < cut.size(); ++i) {
                if ((set >> i & 1) != 0) once = state.Add(cut[i]) && once;
            }
            found = once && differs(state).empty();
            if (found) orders.acked = std::move(state);
        }
        if (!found) {
            return Fail("no set of the " + std::to_string(cut.size()) +
                        " transactions cut in flight explains the heaps; against the acknowledged:" +
                        differs(orders.acked));
        }
        const auto same = [&](const std::string& sql, const KeyedRows& scan, auto keep) {
            KeyedRows expected;
            for (const auto& [id, row] : scan) {
                if (keep(id, row)) expected.emplace(id, row);
            }
            const auto got = rows_of(sql);
            if (got && *got != expected) Fail(sql + " disagrees with the scan");
        };
        const std::uint64_t keys = kBand * std::max({4u, config.cores, in.cores()});
        for (std::uint64_t k = 1; k <= keys; ++k) {
            const std::string where = " WHERE id = " + std::to_string(k);
            const auto is = [k](std::uint64_t id, const std::string&) { return id == k; };
            same(kReadOrd + where, *ord, is);
            if (k <= kQueueSlots) same(kReadQ + where, *q, is);
        }
        for (std::uint64_t c = 1; c <= kCustomers; ++c) {
            same(std::string(kReadOrd) + " WHERE c = " + std::to_string(c), *ord,
                 [c](std::uint64_t, const std::string& row) {
                     return Column(row, 1) == static_cast<std::int64_t>(c);
                 });
            same(std::string(kReadCust) + " WHERE d = " + std::to_string(c % 2) +
                     " AND last = '" + CustLast(c) + "'",
                 *cust, [c](std::uint64_t id, const std::string&) {
                     return id % 2 == c % 2 && CustLast(id) == CustLast(c);
                 });
        }
    }

    // The verdict over everything run so far. `probe` also asks the
    // assertion registry for exactly the room the table leaves, which writes.
    void Verify(McInstance& in, bool probe) {
        const std::string kv = Exec(in, "SELECT k, val FROM kv");
        world.trace.Mix(kv);
        if (Err(kv)) return Fail("SELECT kv -> " + kv);
        const auto final_lists = Lists(kv);
        if (final_lists.size() != kKeys) return Fail("kv holds " + std::to_string(final_lists.size()) + " rows");

        const std::string acct = Exec(in, "SELECT id, g, amt FROM acct");
        world.trace.Mix(acct);
        if (Err(acct)) return Fail("SELECT acct -> " + acct);
        std::set<std::uint64_t> ids;
        std::map<std::int64_t, std::int64_t> sums;
        for (const std::string& row : Rows(acct)) {
            const std::size_t a = row.find(',');
            const std::size_t b = row.find(',', a + 1);
            if (a == std::string::npos || b == std::string::npos) return Fail("acct row " + row);
            ids.insert(std::stoull(row.substr(0, a)));
            sums[std::stoll(row.substr(a + 1, b - a - 1))] += std::stoll(row.substr(b + 1));
        }
        std::vector<history::Txn> txns;
        for (std::size_t i = 0; i < all.size(); ++i) {
            txns.push_back(all[i].h);
            txns.back().id = i + 1;
            // An `acct` row the mount kept settles a `COMMIT` in flight as a
            // kept append does; the checker sees only the appends.
            if (txns.back().outcome == history::Outcome::kIndeterminate &&
                std::any_of(all[i].acct.begin(), all[i].acct.end(),
                            [&ids](const AcctRow& row) { return ids.count(row.id) != 0; })) {
                txns.back().outcome = history::Outcome::kCommitted;
            }
        }
        const history::Result checked = history::Check(txns, final_lists, /*forbid_g_single=*/false);
        for (const history::Anomaly& a : checked.anomalies) Fail("history " + a.kind + ": " + a.detail);

        std::set<std::pair<std::uint64_t, std::uint64_t>> present;
        for (const auto& [key, list] : final_lists) {
            for (const std::uint64_t e : list) present.insert({key, e});
        }
        r.committed = r.aborted = r.indeterminate = 0;
        for (std::size_t i = 0; i < all.size(); ++i) {
            const McTxn& t = all[i];
            const std::string name = "T" + std::to_string(i + 1);
            std::size_t rows_there = 0;
            for (const AcctRow& row : t.acct) rows_there += ids.count(row.id);
            switch (t.h.outcome) {
                case history::Outcome::kCommitted:
                    ++r.committed;
                    if (rows_there != t.acct.size()) Fail("committed " + name + " lost an acct row");
                    break;
                case history::Outcome::kAborted:
                    ++r.aborted;
                    if (rows_there != 0) Fail("aborted " + name + " left an acct row");
                    break;
                case history::Outcome::kIndeterminate: {
                    ++r.indeterminate;
                    std::size_t appends = 0, appends_there = 0;
                    for (const history::Op& op : t.h.ops) {
                        if (!op.append) continue;
                        ++appends;
                        appends_there += present.count({op.key, op.value});
                    }
                    const bool some = rows_there + appends_there > 0;
                    const bool every = rows_there == t.acct.size() && appends_there == appends;
                    if (some && !every) Fail("in-flight " + name + " is there in part");
                    break;
                }
            }
        }
        if (config.churn) VerifyChurn(in);
        if (config.heap) VerifyOrders(in);
        if (!config.assertion) return;  // no bound declared, none to read
        for (const auto& [g, sum] : sums) {
            if (sum > kBound) {
                Fail("group " + std::to_string(g) + " holds " + std::to_string(sum) + " over its bound");
            }
        }
        if (!probe || !r.ok) return;
        // The registry against the table: each group, and one no row is in,
        // takes exactly what is left and then not one unit.
        sums[static_cast<std::int64_t>(world.acct_attempts / 4 + 7)];
        for (const auto& [g, sum] : sums) {
            const std::string group = std::to_string(g);
            if (sum < kBound) {
                const std::string fill =
                    Exec(in, "INSERT INTO acct VALUES (" + std::to_string(world.next_acct_id++) +
                                 ", " + group + ", " + std::to_string(kBound - sum) + ")");
                world.trace.Mix(fill);
                if (!Is(fill, "INSERTED")) {
                    Fail("group " + group + " at " + std::to_string(sum) +
                         " refused the room it has: " + fill);
                }
            }
            const std::string over =
                Exec(in, "INSERT INTO acct VALUES (" + std::to_string(world.next_acct_id++) +
                             ", " + group + ", 1)");
            world.trace.Mix(over);
            if (over.find("ASSERTION_VIOLATION") == std::string::npos) {
                Fail("group " + group + " took a unit past its bound: " + over);
            }
        }
    }

    void Go() {
        Rng root(config.seed);
        McOptions options;
        options.cores = config.cores;
        options.checkpoint_interval_ns = config.checkpoint_interval_ns;
        options.checkpoint_skip_log_percent = config.checkpoint_skip_log_percent;
        options.pool_bodies = config.pool_bodies;
        options.reclaim = config.churn || config.heap;
        if (config.heap) {
            options.heap_release_every = std::uint32_t{1} << (config.seed / 4 % 4 * 2);
            options.heap_dead_run = config.seed % 2 == 0 ? 1 : 3;
        }
        auto made = McInstance::Create(options);
        if (!made.ok()) return Fail("create: " + made.status().message());
        McInstance& in = *made.value();
        // Read on every way out: the instance outlives each of them.
        struct TakenAtExit {
            McInstance& in;
            McResult& r;
            const Orders& orders;
            ~TakenAtExit() {
                r.bodies_taken = in.BodiesTaken();
                r.slots_reused = orders.reused;
                r.keys_rebound = orders.rebound;
                r.reads_compared = orders.compared;
                r.rows_delivered = orders.delivered;
            }
        } const taken_at_exit{in, r, orders};

        std::vector<std::string> schema = {
            Table("kv", "k", "val varchar"), Table("acct", "id", "g int64, amt int64")};
        if (config.assertion) {
            schema.push_back(std::string("CREATE ASSERTION acct_cap ON acct GROUP BY (g) CHECK SUM(amt) <= ") +
                             std::to_string(kBound));
        }
        if (config.churn) {
            schema.push_back(Table("fill", "id", "v varchar(1000)"));
        }
        if (config.heap) {
            schema.push_back(Table("cust", "id", "d int64, last varchar, first varchar, bal int64"));
            schema.push_back(Table("ord", "id", "c int64, amt int64, note varchar"));
            schema.push_back(Table("q", "id", "o int64"));
            schema.push_back("CREATE INDEX cust_name ON cust (d, last, first)");
            schema.push_back("CREATE INDEX ord_c ON ord (c)");
        }
        for (const std::string& sql : schema) {
            const std::string made_reply = Exec(in, sql);
            if (!Is(made_reply, "CREATED")) return Fail(sql + " -> " + made_reply);
        }
        for (std::uint64_t k = 1; k <= kKeys; ++k) {
            const std::string put = Exec(in, "INSERT INTO kv VALUES (" + std::to_string(k) + ", '')");
            if (!Is(put, "INSERTED")) return Fail("INSERT kv -> " + put);
        }

        for (std::uint64_t c = 1; config.heap && c <= kCustomers; ++c) {
            const std::string put =
                Exec(in, "INSERT INTO cust VALUES (" + std::to_string(c) + ", " +
                             std::to_string(c % 2) + ", '" + CustLast(c) + "', 'first" +
                             std::to_string(100 - c) + "', 0)");
            if (!Is(put, "INSERTED")) return Fail("INSERT cust -> " + put);
        }

        Rng crash = root.Fork("crash");
        const std::uint64_t crash_step =
            config.crash ? 1 + crash.Below(std::uint64_t{config.sessions} * config.txns * kStepsPerTxn *
                                           (config.churn || config.heap ? 6 : 1))
                         : ~std::uint64_t{0};
        const bool ended = Phase(in, root.Fork("plan1"), root.Fork("schedule1"), crash_step);
        r.bounded_landings = in.BoundedLandings();  // phase 1's
        r.landings_past_every_begin = in.LandingsPastEveryBegin();
        r.leaves_freed = in.LeavesFreed();
        r.owed_released = in.OwedReleased();
        r.varheap_set_back = in.VarHeapSetBack();
        r.varheap_filled = in.VarHeapFilled();
        r.varheap_handed = in.VarHeapHanded();
        r.relations_reclaimed = in.RelationsReclaimed();
        r.head_entries_purged = in.HeadEntriesPurged();
        if (!r.ok) return;
        if (!ended) {
            const std::uint32_t cores = config.mount_cores != 0 ? config.mount_cores : config.cores;
            if (Status s = in.Mount(cores); !s.ok()) return Fail("mount: " + s.message());
            orders.placed_at.clear();  // a placement the cut lost is no slot released
            Verify(in, /*probe=*/false);
            if (!r.ok) return;
            // The mounted instance works: a second phase on it, to its end.
            (void)Phase(in, root.Fork("plan2"), root.Fork("schedule2"), ~std::uint64_t{0});
            if (!r.ok) return;
        }
        Verify(in, /*probe=*/true);
    }
};

}  // namespace

McResult RunMc(const McConfig& config) {
    McResult r;
    Run run{config, r, {}, {}, {}, {}};
    run.Go();
    r.trace = run.world.trace.h;
    return r;
}

}  // namespace kds::sim
