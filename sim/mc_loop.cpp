#include "sim/mc_loop.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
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
                    if (!Err(out.response)) s.failure = "INSERT -> " + out.response;
                }
            } else if (pick < 60) {  // an append
                const std::uint64_t element = w.next_element++;
                co_await send();
                co_await run("UPDATE kv SET val = val || ';" + std::to_string(element) + "'" +
                             where);
                note();
                s.current.h.ops.push_back(Append(k, element));
                if (Err(out.response)) {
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
                if (Err(out.response)) {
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
                if (Err(out.response)) {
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

sched::Coro RunChurn(server::CommandDispatcher& d, McSession& s, World& w, Churn& churn) {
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
        co_await send("CREATE TABLE " + table + " (id int64, v varchar(1000)) BTREE");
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
                    RunChurn(in.core(core).dispatcher(), *sessions.back(), world, churn)));
            }
        }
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
                if (config.churn && std::none_of(sessions.begin(), sessions.end(), [&](const auto& s) {
                        return s->core == actor && s->in_statement;
                    })) {
                    in.NoteQuiet(static_cast<std::uint32_t>(actor));
                }
                if (config.churn && actor == 0) {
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
        options.reclaim = config.churn;
        auto made = McInstance::Create(options);
        if (!made.ok()) return Fail("create: " + made.status().message());
        McInstance& in = *made.value();
        // Read on every way out: the instance outlives each of them.
        struct TakenAtExit {
            McInstance& in;
            McResult& r;
            ~TakenAtExit() { r.bodies_taken = in.BodiesTaken(); }
        } const taken_at_exit{in, r};

        std::vector<std::string> schema = {
            std::string("CREATE TABLE kv (k int64, val varchar) BTREE"),
            std::string("CREATE TABLE acct (id int64, g int64, amt int64) BTREE")};
        if (config.assertion) {
            schema.push_back(std::string("CREATE ASSERTION acct_cap ON acct GROUP BY (g) CHECK SUM(amt) <= ") +
                             std::to_string(kBound));
        }
        if (config.churn) {
            schema.push_back("CREATE TABLE fill (id int64, v varchar(1000)) BTREE");
        }
        for (const std::string& sql : schema) {
            const std::string made_reply = Exec(in, sql);
            if (!Is(made_reply, "CREATED")) return Fail(sql + " -> " + made_reply);
        }
        for (std::uint64_t k = 1; k <= kKeys; ++k) {
            const std::string put = Exec(in, "INSERT INTO kv VALUES (" + std::to_string(k) + ", '')");
            if (!Is(put, "INSERTED")) return Fail("INSERT kv -> " + put);
        }

        Rng crash = root.Fork("crash");
        const std::uint64_t crash_step =
            config.crash ? 1 + crash.Below(std::uint64_t{config.sessions} * config.txns * kStepsPerTxn *
                                           (config.churn ? 6 : 1))
                         : ~std::uint64_t{0};
        const bool ended = Phase(in, root.Fork("plan1"), root.Fork("schedule1"), crash_step);
        r.bounded_landings = in.BoundedLandings();  // phase 1's
        r.leaves_freed = in.LeavesFreed();
        r.relations_reclaimed = in.RelationsReclaimed();
        if (!r.ok) return;
        if (!ended) {
            const std::uint32_t cores = config.mount_cores != 0 ? config.mount_cores : config.cores;
            if (Status s = in.Mount(cores); !s.ok()) return Fail("mount: " + s.message());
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
    Run run{config, r, {}, {}};
    run.Go();
    r.trace = run.world.trace.h;
    return r;
}

}  // namespace kds::sim
