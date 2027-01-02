#include "kds/server/expeditor.hpp"
#include "kds/stats/statement_stats.hpp"
#include "kds/sched/ash_sampler.hpp"

#include "kds/server/restore.hpp"
#include "kds/server/standby.hpp"
#include "kds/server/volume_census.hpp"


#include <pthread.h>
#include <sched.h>

#include <algorithm>
#include <cassert>
#include <cctype>
#include <charconv>
#include <limits>
#include <thread>
#include <utility>

#include "kds/exec/plan_catalog.hpp"
#include "kds/exec/varheap_sweep.hpp"
#include "kds/exec/step_vm.hpp"
#include "kds/sched/core_load.hpp"
#include "kds/sched/epoll_io_backend.hpp"
#include "kds/sched/wait_state.hpp"
#include "kds/storage/btree/btree.hpp"
#include "kds/storage/file_page_device.hpp"

#if KDS_WITH_TLS
// The one unguessable-byte source this build has - SCRAM's own
// (`server/scram.cpp` uses the same RNG for salts and nonces). Included
// here rather than behind a helper because it is used once, in one lambda,
// and a wrapper would be a second name for `RAND_bytes`.
#include <openssl/rand.h>
#endif

#include "kds/server/client_security.hpp"

namespace kds::server {

std::string Expeditor::Config::LogPath() const {
    if (log_file.empty()) return {};                 // logging to a file disabled
    if (log_dir.empty() || log_file.front() == '/') return log_file;
    if (log_dir.back() == '/') return log_dir + log_file;
    return log_dir + "/" + log_file;
}

std::vector<std::string> Expeditor::Config::KnownConfigKeys() {
    return {"data_file",  "port",     "listen_address", "wal_dir",  "archive_dir", "archive_command",
            "archive_command_timeout_s", "wal_seal_interval_s",
            "checkpoint_interval_ms", "checkpoint_backlog", "checkpoint_spread_percent", "checkpoint_publish",
            "checkpoint_backlog_pages", "checkpoint_skip_log_percent", "max_wal_size_mb",
            "checkpoint_wal_percent", "durability",
            "tls",        "tls_cert_file",        "tls_key_file",
            "auth",       "users_file",
            "isolation",             "default_key_mode",
            "wal_drain_interval_us", "relaxed_flush_interval_us",
            "log_dir",  "log_file",               "log_level",
            "max_rows_touched",      "max_insert_rows",        "kwp_port",
            "debug_text_port",
            "buffer_pool_frames",
            "inline_cell_width",      "waystone_recording",
            "waystone_replay",
            "access_statistics",       "access_stats_bytes_per_core",
            "cabins",   "cabin_max_values",
            "indexes",
            "cabin_max_entries_per_value", "cores",  "reactor_cpus",
            "aggregate_max_groups",  "aggregate_max_distinct", "sort_max_rows",
            "join_build_max_rows",   "scan_kernel",  "pass_emptied_leaves",
            "join_order",  "statistics_update", "disk_queue", "read_ahead_pages",
            "warm_keys_per_second",
            "lock_wait_fault_net_ms",
            "plan_holder_max_plans", "plan_holder_ddl_per_minute",
            "max_locks_per_txn",     "tcp_keepalive_s",
            "txn_lifetime_ceiling_ms", "statement_ceiling_ms", "advisory_lock_wait_ms",
            "max_connections", "reserved_admin_connections", "idle_session_timeout_s",
            "decay_half_life",
            "index_purge_driver",    "unlink_emptied_leaves", "reclaim_skip_ids",
            "latch_spin_us",         "lock_wake",             "leaf_division_cut",
            "wal_sync_gap_us",       "wal_pool_bodies",       "wal_update_delta",
            "call_yields_to_durable_commit", "varheap_reuse",
            "cabin_optimizer",       "cabin_optimizer_page_budget",
            "cabin_optimizer_theta_create_pct", "cabin_optimizer_theta_drop_pct",
            "cabin_optimizer_theta_swap_pct",   "cabin_optimizer_theta_extend_pct",
            "cabin_optimizer_theta_heal_pct",   "cabin_optimizer_confirm_snapshots",
            "cabin_optimizer_amort_windows", "cabin_optimizer_cooldown_half_lives",
            "cabin_optimizer_snapshot_interval_ms",
            "ash_enabled", "ash_interval_ms", "ash_ring_bytes_per_core", "ash_capture_arg_hash",
            "volume_census_at_mount", "standby_reads", "standby_promotable"};
}

stats::CabinOptimizerConfig Expeditor::Config::CabinOptimizerSettings() const {
    stats::CabinOptimizerConfig config;
    const auto pct = [](std::uint32_t p) {
        return (static_cast<stats::Fix16>(p) * stats::kFixOne) / 100;
    };
    config.theta_create = pct(cabin_optimizer_theta_create_pct);
    config.theta_drop = pct(cabin_optimizer_theta_drop_pct);
    config.theta_swap = pct(cabin_optimizer_theta_swap_pct);
    config.theta_extend = pct(cabin_optimizer_theta_extend_pct);
    config.theta_heal = pct(cabin_optimizer_theta_heal_pct);
    config.confirm_snapshots = cabin_optimizer_confirm_snapshots;
    config.page_budget = cabin_optimizer_page_budget;
    config.half_life_ns = decay_half_life_ns;
    config.amort_windows = static_cast<stats::Fix16>(cabin_optimizer_amort_windows) *
                           stats::kFixOne;
    config.cooldown_half_lives = cabin_optimizer_cooldown_half_lives;
    return config;
}

StatusOr<std::vector<std::uint32_t>> ParseReactorCpus(std::string_view text) {
    std::vector<std::uint32_t> cpus;
    std::size_t at = 0;
    while (true) {
        const std::size_t comma = text.find(',', at);
        std::string_view item = text.substr(at, comma == std::string_view::npos ? text.size() - at
                                                                                : comma - at);
        while (!item.empty() && item.front() == ' ') item.remove_prefix(1);
        while (!item.empty() && item.back() == ' ') item.remove_suffix(1);
        std::uint64_t value = 0;
        const auto [end, ec] = std::from_chars(item.data(), item.data() + item.size(), value);
        if (item.empty() || ec != std::errc{} || end != item.data() + item.size() ||
            value > std::numeric_limits<std::uint32_t>::max()) {
            return Status::InvalidArgument("reactor_cpus item " + std::to_string(cpus.size()) +
                                           " '" + std::string(item) +
                                           "' is not a CPU number; write CPU numbers "
                                           "separated by commas, one per reactor");
        }
        cpus.push_back(static_cast<std::uint32_t>(value));
        if (comma == std::string_view::npos) break;
        at = comma + 1;
    }
    return cpus;
}

Status CheckReactorCpus(const std::vector<std::uint32_t>& cpus, std::uint32_t cores,
                        unsigned hardware_cpus) {
    if (cpus.empty()) return Status::OK();
    if (cpus.size() != cores) {
        return Status::InvalidArgument("reactor_cpus names " + std::to_string(cpus.size()) +
                                       " CPUs for " + std::to_string(cores) +
                                       " cores; it names one CPU per reactor, core 0 first");
    }
    for (std::size_t i = 0; i < cpus.size(); ++i) {
        if (hardware_cpus > 0 && cpus[i] >= hardware_cpus) {
            return Status::InvalidArgument("reactor_cpus gives core " + std::to_string(i) +
                                           " CPU " + std::to_string(cpus[i]) + ", but this "
                                           "machine reports CPUs 0 to " +
                                           std::to_string(hardware_cpus - 1));
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (cpus[j] == cpus[i]) {
                return Status::InvalidArgument(
                    "reactor_cpus gives CPU " + std::to_string(cpus[i]) + " to cores " +
                    std::to_string(j) + " and " + std::to_string(i) +
                    "; two pinned reactors on one CPU serialize each other's whole workloads");
            }
        }
    }
    return Status::OK();
}

Status CheckBufferPoolFrames(std::size_t frames) {
    if (frames == 0) {
        return Status::InvalidArgument(
            "buffer_pool_frames is required and must be nonzero: it is the buffer pool's "
            "maximum in 8 KiB frames, and there is no unbounded pool (eviction.md section 6)");
    }
    return Status::OK();
}

std::vector<std::pair<std::string, std::string>> Expeditor::Config::RetiredConfigKeys() {
    return {
        // AT-0 item 7: 2PC's in-doubt ceiling retired (AT-S6); the quantity
        // the key named is the lock family's fault net.
        {"in_doubt_ceiling_ms",
         "in_doubt_ceiling_ms was the cross-owner in-doubt ceiling and there is no "
         "cross-owner transaction since v3.0.0's M3; the wait it bounded is the lock "
         "family's fault net, which is 'lock_wait_fault_net_ms'"},
        // AT-S8 (AT-R12, D19). Every core listens on the port, so the switch
        // has no off position left to describe.
        {"peer_listeners",
         "peer_listeners is retired since v3.0.0's M3: every core accepts on the port "
         "(SO_REUSEPORT above one core) and a session runs on the core that accepted it, "
         "or where the port cannot be shared on the core core 0 hands it to; remove the key"},
        // AT-S9 (D17, D18): nothing owns a relation.
        {"placement",
         "placement is retired since v3.0.0's M3: no relation is owned by a core, so there "
         "is nothing to place - every statement runs on the core its session is on, and a "
         "namespace is a name; remove the key"},
        // AT-S9: insert spreading's arming bit.
        {"range_size_ids",
         "range_size_ids is retired since v3.0.0's M3: insert spreading went with range "
         "ownership, so no range is opened and a relation is one structure; remove the key"},
        // BZ-R5: the relayout planner this key switched is deleted.
        {"physical_optimizer",
         "physical_optimizer is retired since BZ: the relayout planner and SHOW RELAYOUT it "
         "switched are deleted; the Cabin controller is 'cabin_optimizer'; remove the key"},
    };
}

namespace {

// An interval key's value in nanoseconds, or the refusal of one the clock
// cannot hold. **Half the clock's range is the bound**, not the whole of it:
// every interval here becomes a deadline, `now + interval`, and one above
// half the range wraps that sum - a `lock_wait_fault_net_ms` of 2^64 - 1
// was accepted and answered every wait `TxnConflict` at once. A value that
// merely wraps the multiplication would enforce a different interval than
// the one written, down to a fraction of a millisecond.
StatusOr<std::uint64_t> IntervalNs(std::string_view key, std::uint64_t value,
                                   std::uint64_t ns_per_unit) {
    if (value > std::numeric_limits<std::uint64_t>::max() / 2 / ns_per_unit) {
        return Status::InvalidArgument(std::string(key) + " = " + std::to_string(value) +
                                       " overflows the nanosecond clock");
    }
    return value * ns_per_unit;
}

}  // namespace

Status Expeditor::Config::ApplyFile(const ConfigFile& file) {
    // **A retired key is refused by name, before the unknown-key check**,
    // which would otherwise refuse it as merely unknown (AT-S8). Refused
    // rather than ignored: a file that still sets one expects it to act.
    for (const auto& [key, why] : RetiredConfigKeys()) {
        if (file.Has(key)) return Status::InvalidArgument(file.origin() + ": " + why);
    }

    // A key with no rule of its own: absent leaves the field alone, and the
    // refusal of a value that does not parse is the file's.
    const auto text = [&](const char* key, std::string& out) -> Status {
        if (!file.Has(key)) return Status::OK();
        auto v = file.GetString(key);
        if (!v.ok()) return v.status();
        out = std::move(v.value());
        return Status::OK();
    };
    const auto flag = [&](const char* key, bool& out) -> Status {
        if (!file.Has(key)) return Status::OK();
        auto v = file.GetBool(key);
        if (!v.ok()) return v.status();
        out = v.value();
        return Status::OK();
    };
    const auto number = [&]<typename T>(const char* key, T& out) -> Status {
        if (!file.Has(key)) return Status::OK();
        auto v = file.GetUint(key);
        if (!v.ok()) return v.status();
        // Cast, a wider value would pass for its low bits.
        if (!std::in_range<T>(v.value())) {
            return Status::InvalidArgument(file.origin() + ": " + key + " " +
                                           std::to_string(v.value()) + " is past " +
                                           std::to_string(std::numeric_limits<T>::max()));
        }
        out = static_cast<T>(v.value());
        return Status::OK();
    };

    std::vector<std::string> unknown = file.UnknownKeys(KnownConfigKeys());
    if (!unknown.empty()) {
        std::string msg = file.origin() + ": unknown config key(s):";
        for (const std::string& key : unknown) msg += " '" + key + "'";
        return Status::InvalidArgument(std::move(msg));
    }

    if (Status s = text("data_file", data_file); !s.ok()) return s;
    if (file.Has("port")) {
        auto v = file.GetUint("port");
        if (!v.ok()) return v.status();
        if (v.value() == 0 || v.value() > std::numeric_limits<std::uint16_t>::max()) {
            return Status::InvalidArgument(file.origin() + ": port " + std::to_string(v.value()) +
                                            " is outside 1..65535");
        }
        port = static_cast<std::uint16_t>(v.value());
    }
    if (file.Has("listen_address")) {
        auto v = file.GetString("listen_address");
        if (!v.ok()) return v.status();
        if (!TcpServer::IsListenAddress(v.value())) {
            return Status::InvalidArgument(file.origin() + ": listen_address '" + v.value() +
                                           "' is not an IPv4 address");
        }
        listen_address = std::move(v.value());
    }
    if (Status s = text("wal_dir", wal_dir); !s.ok()) return s;
    // The WAL archive (BR-S4): on when one of the two is set, and only one
    // may be - two destinations for one segment would be two archives whose
    // agreement nothing checks.
    if (Status s = text("archive_dir", archive.archive_dir); !s.ok()) return s;
    if (Status s = text("archive_command", archive.archive_command); !s.ok()) return s;
    if (!archive.archive_dir.empty() && !archive.archive_command.empty()) {
        return Status::InvalidArgument(file.origin() +
                                       ": archive_dir and archive_command are two destinations "
                                       "for one archive; set one");
    }
    // The bound on one run of the command (DS-S2), `0` = none. It bounds
    // the command and nothing else, so beside `archive_dir`, or with no
    // archive at all, it is refused rather than accepted and ignored.
    if (Status s = number("archive_command_timeout_s", archive.command_timeout_s); !s.ok()) {
        return s;
    }
    if (archive.command_timeout_s != 0 && archive.archive_command.empty()) {
        return Status::InvalidArgument(file.origin() +
                                       ": archive_command_timeout_s bounds archive_command, "
                                       "which is not set; archive_dir's copy is not a command");
    }
    // The age a segment is sealed at for the archive (HA-AA-001-S2), 0 =
    // none. With no archive a seal would buy nothing, so it is refused.
    if (file.Has("wal_seal_interval_s")) {
        auto v = file.GetUint("wal_seal_interval_s");
        if (!v.ok()) return v.status();
        auto ns = IntervalNs("wal_seal_interval_s", v.value(), 1'000'000'000ULL);
        if (!ns.ok()) {
            return Status::InvalidArgument(file.origin() + ": " + ns.status().message());
        }
        if (ns.value() != 0 && !archive.enabled()) {
            return Status::InvalidArgument(file.origin() +
                                           ": wal_seal_interval_s seals a segment so that the "
                                           "archive takes it; set archive_dir or archive_command");
        }
        wal_seal_interval_ns = ns.value();
    }
    // The buffer pool's maximum (BE-R3): **required**. A file without it is
    // refused here rather than run with some pool the operator did not
    // choose, and a 0 is refused as the "unbounded" it used to mean.
    if (!file.Has("buffer_pool_frames")) {
        return CheckBufferPoolFrames(0);
    }
    {
        auto v = file.GetUint("buffer_pool_frames");
        if (!v.ok()) return v.status();
        buffer_pool_frames = static_cast<std::size_t>(v.value());
        if (Status s = CheckBufferPoolFrames(buffer_pool_frames); !s.ok()) return s;
    }
    if (file.Has("max_locks_per_txn")) {
        // AO-R10's cap, one entry per unit a transaction borrows. A cap of
        // 0 would refuse every borrow and is rejected rather than read as
        // "unbounded": unbounded is what the model refuses to offer, since
        // an uncapped transaction is the escalation R4 exists to prevent.
        auto v = file.GetUint("max_locks_per_txn");
        if (!v.ok()) return v.status();
        if (v.value() == 0) {
            return Status::InvalidArgument(
                file.origin() +
                ": max_locks_per_txn must be at least 1; there is no unbounded setting, because "
                "a transaction that borrows without limit is the escalation the borrow model "
                "refuses (AR2-R4)");
        }
        max_locks_per_txn = static_cast<std::size_t>(v.value());
    }
    if (file.Has("checkpoint_interval_ms")) {
        auto v = file.GetUint("checkpoint_interval_ms");
        if (!v.ok()) return v.status();
        // Expressed in ms in the file because that is the unit an operator
        // reasons about, and held in ns internally because that is the
        // scheduler's. 0 keeps its documented meaning: no cadence.
        auto ns = IntervalNs("checkpoint_interval_ms", v.value(), 1'000'000ULL);
        if (!ns.ok()) return ns.status();
        checkpoint_interval_ns = ns.value();
    }
    if (file.Has("durability")) {
        auto v = file.GetString("durability");
        if (!v.ok()) return v.status();
        auto parsed = wal::ParseDurabilityClass(v.value());
        if (!parsed.ok()) {
            return Status::InvalidArgument(file.origin() + ": " + parsed.status().message());
        }
        durability = parsed.value();
    }
    if (Status s = flag("tls", tls); !s.ok()) return s;
    if (Status s = text("tls_cert_file", tls_cert_file); !s.ok()) return s;
    if (Status s = text("tls_key_file", tls_key_file); !s.ok()) return s;
    // Checked here rather than at Serve(): a config that can never serve
    // should refuse at the same moment a typo'd key does. The *contents*
    // of the files are checked where they are read (Serve), which is as
    // early as an unreadable certificate can be detected.
    if (tls && (tls_cert_file.empty() || tls_key_file.empty())) {
        return Status::InvalidArgument(file.origin() +
                                        ": tls = on requires both tls_cert_file and "
                                        "tls_key_file");
    }
    if (file.Has("auth")) {
        auto v = file.GetString("auth");
        if (!v.ok()) return v.status();
        if (v.value() == "off") {
            auth_scram = false;
        } else if (v.value() == "scram") {
            auth_scram = true;
        } else {
            // Named values, not a boolean: a future method (mTLS-only,
            // say) must be a new word, and "on" would leave which method
            // unstated - exactly the kind of silence that lies later.
            return Status::InvalidArgument(file.origin() + ": auth must be 'off' or 'scram', got '" +
                                            v.value() + "'");
        }
    }
    if (Status s = text("users_file", users_file); !s.ok()) return s;
    if (auth_scram && users_file.empty()) {
        return Status::InvalidArgument(file.origin() +
                                        ": auth = scram requires users_file");
    }
    if (Status s = flag("waystone_recording", waystone_recording); !s.ok()) return s;
    if (Status s = flag("volume_census_at_mount", volume_census_at_mount); !s.ok()) return s;
    if (Status s = flag("standby_promotable", standby_promotable); !s.ok()) return s;
    bool standby_reads = false;
    if (Status s = flag("standby_reads", standby_reads); !s.ok()) return s;
    if (standby_reads) {
        return Status::NotImplemented(file.origin() +
                                      ": standby_reads = on: no standby answers a read yet");
    }
    if (Status s = flag("ash_enabled", ash_enabled); !s.ok()) return s;
    if (Status s = flag("ash_capture_arg_hash", ash_capture_arg_hash); !s.ok()) return s;
    if (file.Has("ash_interval_ms")) {
        auto v = file.GetUint("ash_interval_ms");
        if (!v.ok()) return v.status();
        if (Status r = sched::CheckAshIntervalMs(v.value()); !r.ok()) {
            return Status::InvalidArgument(file.origin() + ": " + r.message());
        }
        ash_interval_ms = v.value();
    }
    if (file.Has("ash_ring_bytes_per_core")) {
        auto v = file.GetUint("ash_ring_bytes_per_core");
        if (!v.ok()) return v.status();
        if (Status r = sched::CheckAshRingBytes(v.value()); !r.ok()) {
            return Status::InvalidArgument(file.origin() + ": " + r.message());
        }
        ash_ring_bytes_per_core = static_cast<std::size_t>(v.value());
    }
    if (file.Has("isolation")) {
        auto v = file.GetString("isolation");
        if (!v.ok()) return v.status();
        auto parsed = txn::ParseIsolationLevel(v.value());
        if (!parsed.ok()) return parsed.status();
        isolation = parsed.value();
    }
    if (file.Has("default_key_mode")) {
        // Still *known*, so the refusal can say what happened rather than
        // "unknown key". The setting decided what a CREATE TABLE naming no
        // key-mode word meant; there is no longer a mode for it to decide
        // (docs/spec/heap-and-tuple.md section 4.1), and an instance that kept
        // the line would be reading a preference the engine cannot honor
        // either way - which is the misunderstanding this file's
        // unknown-key rule exists to prevent.
        return Status::Unsupported(
            "config key 'default_key_mode' no longer exists: every relation takes a "
            "caller-supplied tuple key or issues one when INSERT omits it, so there is no "
            "default to set - remove the line");
    }
    if (Status s = flag("waystone_replay", waystone_replay); !s.ok()) return s;
    if (Status s = flag("access_statistics", access_statistics); !s.ok()) return s;
    if (file.Has("access_stats_bytes_per_core")) {
        auto v = file.GetUint("access_stats_bytes_per_core");
        if (!v.ok()) return v.status();
        if (Status r = stats::AccessStats::CheckBytesPerCore(v.value()); !r.ok()) {
            return Status::InvalidArgument(file.origin() + ": " + r.message());
        }
        access_stats_bytes_per_core = v.value();
    }
    if (Status s = flag("cabins", cabins); !s.ok()) return s;
    if (Status s = flag("indexes", indexes); !s.ok()) return s;
    // No upper range check, and no zero check either: 0 means no value
    // may be observed, which is a coherent way to keep the catalog
    // objects while switching the behaviour off per instance.
    if (Status s = number("cabin_max_values", cabin_max_values); !s.ok()) return s;
    if (Status s = number("cabin_max_entries_per_value", cabin_max_entries_per_value);
        !s.ok()) {
        return s;
    }
    // No zero check, for the reason `cabin_max_values` has none: 0
    // means no group may be founded, which refuses every aggregated
    // statement - a coherent way to switch the feature off per
    // instance while leaving the grammar in place.
    if (Status s = number("aggregate_max_groups", aggregate_max_groups); !s.ok()) return s;
    if (Status s = number("aggregate_max_distinct", aggregate_max_distinct); !s.ok()) return s;
    // No zero check, for `aggregate_max_groups`'s reason: 0 means no
    // row may be held, which refuses every statement that needs a sort
    // while leaving the grammar in place.
    if (Status s = number("sort_max_rows", sort_max_rows); !s.ok()) return s;
    if (Status s = flag("scan_kernel", scan_kernel); !s.ok()) return s;
    if (Status s = flag("pass_emptied_leaves", pass_emptied_leaves); !s.ok()) return s;
    if (Status s = flag("varheap_reuse", varheap_reuse); !s.ok()) return s;
    if (file.Has("join_order")) {
        auto v = file.GetString("join_order");
        if (!v.ok()) return v.status();
        const std::optional<exec::JoinOrder> parsed = exec::ParseJoinOrder(v.value());
        if (!parsed.has_value()) {
            return Status::InvalidArgument(
                "join_order must be 'planned', 'fixed' or 'written', not '" + v.value() + "'");
        }
        join_order = *parsed;
    }
    if (file.Has("statistics_update")) {
        auto v = file.GetString("statistics_update");
        if (!v.ok()) return v.status();
        const std::optional<stats::StatisticsUpdate> parsed =
            stats::ParseStatisticsUpdate(v.value());
        if (!parsed.has_value()) {
            return Status::InvalidArgument("statistics_update must be 'auto' or 'manual', not '" +
                                           v.value() + "'");
        }
        statistics_update = *parsed;
    }
    if (file.Has("disk_queue")) {
        auto v = file.GetString("disk_queue");
        if (!v.ok()) return v.status();
        if (v.value() != "thread" && v.value() != "ring") {
            return Status::InvalidArgument(file.origin() + ": disk_queue must be 'thread' or "
                                                           "'ring', not '" +
                                           v.value() + "'");
        }
        disk_queue_ring = v.value() == "ring";
    }
    if (Status s = number("read_ahead_pages", read_ahead_pages); !s.ok()) return s;
    if (read_ahead_pages > storage::PageStore::kMaxReadAheadPages) {
        return Status::InvalidArgument(
            file.origin() + ": read_ahead_pages must be 0 (off) to " +
            std::to_string(storage::PageStore::kMaxReadAheadPages) + ", not " +
            std::to_string(read_ahead_pages));
    }
    if (Status s = number("warm_keys_per_second", warm_keys_per_second); !s.ok()) return s;
    if (warm_keys_per_second > WarmRate::kMaxKeysPerSecond) {
        return Status::InvalidArgument(
            file.origin() + ": warm_keys_per_second must be 0 (off) to " +
            std::to_string(WarmRate::kMaxKeysPerSecond) + ", not " +
            std::to_string(warm_keys_per_second));
    }
    // 0 is the off-switch, not a refusal: no statement is refused by
    // this knob at any value. The semantics have one home, at
    // `kDefaultJoinBuildMaxRows` (exec/budget.hpp).
    if (Status s = number("join_build_max_rows", join_build_max_rows); !s.ok()) return s;
    // No zero check: 0 admits no holder's plan, or no holder's plan DDL -
    // the capability left in the users file and switched off for the run.
    if (Status s = number("plan_holder_max_plans", plan_holder_max_plans); !s.ok()) return s;
    if (Status s = number("plan_holder_ddl_per_minute", plan_holder_ddl_per_minute); !s.ok()) {
        return s;
    }
    if (file.Has("lock_wait_fault_net_ms")) {
        auto v = file.GetUint("lock_wait_fault_net_ms");
        if (!v.ok()) return v.status();
        // No zero check: 0 is "refuse at once rather than wait", which is a
        // value someone sweeping this knob is entitled to. The semantics
        // have one home, at `kLockWaitFaultNetNs` (txn/lock_table.hpp).
        auto ns = IntervalNs("lock_wait_fault_net_ms", v.value(), 1'000'000ULL);
        if (!ns.ok()) return ns.status();
        lock_wait_fault_net_ns = ns.value();
    }
    if (file.Has("txn_lifetime_ceiling_ms")) {
        auto v = file.GetUint("txn_lifetime_ceiling_ms");
        if (!v.ok()) return v.status();
        // Refused, not read as "off" (docs/spec/txn.md §1).
        if (v.value() == 0) {
            return Status::InvalidArgument(
                "txn_lifetime_ceiling_ms = 0 would end every explicit transaction at once; the "
                "ceiling has no off-switch (docs/spec/txn.md §1)");
        }
        auto ns = IntervalNs("txn_lifetime_ceiling_ms", v.value(), 1'000'000ULL);
        if (!ns.ok()) return ns.status();
        txn_lifetime_ceiling_ns = ns.value();
    }
    // After the ceiling, which bounds it whichever of the two the file sets.
    std::optional<sched::MonoTimeNs> advisory = advisory_lock_wait_ns;
    if (file.Has("advisory_lock_wait_ms")) {
        auto v = file.GetUint("advisory_lock_wait_ms");
        if (!v.ok()) return v.status();
        auto ns = IntervalNs("advisory_lock_wait_ms", v.value(), 1'000'000ULL);
        if (!ns.ok()) return ns.status();
        advisory = ns.value();
    }
    if (advisory.has_value() && (*advisory == 0 || *advisory > txn_lifetime_ceiling_ns)) {
        return Status::InvalidArgument(
            "advisory_lock_wait_ms = " + std::to_string(*advisory / 1'000'000) +
            " is outside [1, " + std::to_string(txn_lifetime_ceiling_ns / 1'000'000) +
            "], the most being txn_lifetime_ceiling_ms (docs/spec/txn.md §5a)");
    }
    advisory_lock_wait_ns = advisory;
    if (file.Has("statement_ceiling_ms")) {
        auto v = file.GetUint("statement_ceiling_ms");
        if (!v.ok()) return v.status();
        // 0 is off (FB-Q1 (a)): unlike the transaction ceiling this one
        // reaches autocommit statements, and is the operator's to opt into.
        auto ns = IntervalNs("statement_ceiling_ms", v.value(), 1'000'000ULL);
        if (!ns.ok()) return ns.status();
        statement_ceiling_ns = ns.value();
    }
    if (file.Has("tcp_keepalive_s")) {
        auto v = file.GetUint("tcp_keepalive_s");
        if (!v.ok()) return v.status();
        // Refused rather than clamped: a value the kernel would not take is
        // a keepalive the operator did not get.
        if (v.value() > kMaxTcpKeepaliveS) {
            return Status::InvalidArgument(
                "tcp_keepalive_s = " + std::to_string(v.value()) + " is past " +
                std::to_string(kMaxTcpKeepaliveS) +
                ", the largest idle Linux takes (MAX_TCP_KEEPIDLE); 0 turns keepalive off");
        }
        tcp_keepalive_s = static_cast<std::uint32_t>(v.value());
    }
    // ---- DJ-S1: the connection cap and the idle-session timeout ----------
    //
    // Three keys, each off or inert unless set (DJ-R1). The two counts share
    // one ceiling, `kMaxConnectionsCeiling` (connection_limits.hpp): their
    // sum is compared against a 32-bit count of seats.
    const auto connections = [&](const char* key, std::uint32_t& out) -> Status {
        if (!file.Has(key)) return Status::OK();
        auto v = file.GetUint(key);
        if (!v.ok()) return v.status();
        if (v.value() > kMaxConnectionsCeiling) {
            return Status::InvalidArgument(file.origin() + ": " + key + " = " +
                                           std::to_string(v.value()) + " is past " +
                                           std::to_string(kMaxConnectionsCeiling) +
                                           ", the most this key takes");
        }
        out = static_cast<std::uint32_t>(v.value());
        return Status::OK();
    };
    if (Status s = connections("max_connections", max_connections); !s.ok()) return s;
    if (Status s = connections("reserved_admin_connections", reserved_admin_connections);
        !s.ok()) {
        return s;
    }
    if (file.Has("idle_session_timeout_s")) {
        auto v = file.GetUint("idle_session_timeout_s");
        if (!v.ok()) return v.status();
        // DJ-Q4 (a): 0 is off, and a value under the portal timeout is
        // refused rather than taken - a session holding a portal is not idle
        // until the portal timeout releases it, so a shorter session timeout
        // would name a bound the server does not keep for that session.
        constexpr std::uint64_t kPortalIdleTimeoutS = kPortalIdleTimeoutNs / 1'000'000'000ULL;
        if (v.value() != 0 && v.value() < kPortalIdleTimeoutS) {
            return Status::InvalidArgument(
                file.origin() + ": idle_session_timeout_s = " + std::to_string(v.value()) +
                " is under the portal-idle timeout of " + std::to_string(kPortalIdleTimeoutS) +
                " s, which a session holding a portal waits out first; write " +
                std::to_string(kPortalIdleTimeoutS) + " or more, or 0 for no timeout");
        }
        auto ns = IntervalNs("idle_session_timeout_s", v.value(), 1'000'000'000ULL);
        if (!ns.ok()) return ns.status();
        idle_session_timeout_ns = ns.value();
    }
    if (file.Has("decay_half_life")) {
        auto v = file.GetUint("decay_half_life");
        if (!v.ok()) return v.status();
        // Positive, because a zero half-life has no meaning to round toward
        // (instant decay is "no score", which is not a configuration this
        // engine offers), and bounded so seconds-to-ns cannot wrap:
        // 2^64 ns is ~584 years, and a half-life near it is the same
        // request as "never decay", which is what a large finite value
        // already delivers.
        constexpr std::uint64_t kMaxHalfLifeSeconds = UINT64_MAX / 1'000'000'000ULL;
        if (v.value() == 0 || v.value() > kMaxHalfLifeSeconds) {
            return Status::InvalidArgument(
                file.origin() + ": decay_half_life " + std::to_string(v.value()) +
                " is outside 1.." + std::to_string(kMaxHalfLifeSeconds) +
                " (seconds; docs/spec/decay.md R1)");
        }
        decay_half_life_ns = v.value() * 1'000'000'000ULL;
    }
    if (Status s = flag("index_purge_driver", index_purge_driver); !s.ok()) return s;
    if (Status s = flag("unlink_emptied_leaves", unlink_emptied_leaves); !s.ok()) return s;
    if (Status s = number("reclaim_skip_ids", reclaim_skip_ids); !s.ok()) return s;
    if (reclaim_skip_ids > txn::kMaxTrxId) {
        return Status::InvalidArgument(file.origin() + ": reclaim_skip_ids " +
                                       std::to_string(reclaim_skip_ids) +
                                       " is above the id space, 2^48 - 1");
    }
    if (file.Has("latch_spin_us")) {
        auto v = file.GetUint("latch_spin_us");
        if (!v.ok()) return v.status();
        if (v.value() > kMaxLatchSpinUs) {
            return Status::InvalidArgument(
                file.origin() + ": latch_spin_us " + std::to_string(v.value()) +
                " is outside 0.." + std::to_string(kMaxLatchSpinUs) +
                " (microseconds a contended latch spins before it parks; the sections it "
                "is admitted for last nanoseconds)");
        }
        latch_spin_us = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("checkpoint_backlog")) {
        auto v = file.GetString("checkpoint_backlog");
        if (!v.ok()) return v.status();
        if (v.value() != "datasync" && v.value() != "writeback") {
            return Status::InvalidArgument(file.origin() + ": checkpoint_backlog must be "
                                                           "'datasync' or 'writeback', not '" +
                                           v.value() + "'");
        }
        checkpoint_backlog = v.value() == "writeback" ? storage::BacklogSync::kWriteback
                                                      : storage::BacklogSync::kDataSync;
    }
    if (file.Has("checkpoint_publish")) {
        auto v = file.GetString("checkpoint_publish");
        if (!v.ok()) return v.status();
        if (v.value() != "needed" && v.value() != "all") {
            return Status::InvalidArgument(file.origin() + ": checkpoint_publish must be "
                                                           "'needed' or 'all', not '" +
                                           v.value() + "'");
        }
        checkpoint_publish_all = v.value() == "all";
    }
    if (file.Has("checkpoint_spread_percent")) {
        auto v = file.GetUint("checkpoint_spread_percent");
        if (!v.ok()) return v.status();
        if (v.value() > kMaxCheckpointSpreadPercent) {
            return Status::InvalidArgument(
                file.origin() + ": checkpoint_spread_percent " + std::to_string(v.value()) +
                " is outside 0.." + std::to_string(kMaxCheckpointSpreadPercent) +
                " (the share of checkpoint_interval_ms a run spreads its page writes over; "
                "0 does not spread them)");
        }
        checkpoint_spread_percent = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("checkpoint_backlog_pages")) {
        auto v = file.GetUint("checkpoint_backlog_pages");
        if (!v.ok()) return v.status();
        if (v.value() < 1 || v.value() > kMaxCheckpointBacklogPages) {
            return Status::InvalidArgument(
                file.origin() + ": checkpoint_backlog_pages " + std::to_string(v.value()) +
                " is outside 1.." + std::to_string(kMaxCheckpointBacklogPages) +
                " (the pages a checkpoint writes between two backlog syncs)");
        }
        checkpoint_backlog_pages = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("checkpoint_skip_log_percent")) {
        auto v = file.GetUint("checkpoint_skip_log_percent");
        if (!v.ok()) return v.status();
        if (v.value() > kMaxCheckpointSkipLogPercent) {
            return Status::InvalidArgument(
                file.origin() + ": checkpoint_skip_log_percent " + std::to_string(v.value()) +
                " is outside 0.." + std::to_string(kMaxCheckpointSkipLogPercent) +
                " (the share of the checkpoint threshold - checkpoint_wal_percent of "
                "max_wal_size_mb - below which a cadence checkpoint is not taken; "
                "0 takes every period)");
        }
        checkpoint_skip_log_percent = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("max_wal_size_mb")) {
        auto v = file.GetUint("max_wal_size_mb");
        if (!v.ok()) return v.status();
        if (v.value() < 1 || v.value() > kMaxMaxWalSizeMb) {
            return Status::InvalidArgument(
                file.origin() + ": max_wal_size_mb " + std::to_string(v.value()) +
                " is outside 1.." + std::to_string(kMaxMaxWalSizeMb) +
                " (the size stated for the log, in MiB, which the checkpoint threshold is a "
                "share of; no write is refused above it)");
        }
        max_wal_size_mb = v.value();
    }
    if (file.Has("checkpoint_wal_percent")) {
        auto v = file.GetUint("checkpoint_wal_percent");
        if (!v.ok()) return v.status();
        if (v.value() < 1 || v.value() > kMaxCheckpointWalPercent) {
            return Status::InvalidArgument(
                file.origin() + ": checkpoint_wal_percent " + std::to_string(v.value()) +
                " is outside 1.." + std::to_string(kMaxCheckpointWalPercent) +
                " (the share of max_wal_size_mb of log since the last checkpoint at which one "
                "is asked for without waiting for checkpoint_interval_ms)");
        }
        checkpoint_wal_percent = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("lock_wake")) {
        auto v = file.GetString("lock_wake");
        if (!v.ok()) return v.status();
        if (v.value() != "every" && v.value() != "first") {
            return Status::InvalidArgument(file.origin() + ": lock_wake must be 'every' or "
                                                           "'first', not '" +
                                           v.value() + "'");
        }
        lock_wake_first = v.value() == "first";
    }
    if (file.Has("wal_sync_gap_us")) {
        auto v = file.GetUint("wal_sync_gap_us");
        if (!v.ok()) return v.status();
        if (v.value() > kMaxWalSyncGapUs) {
            return Status::InvalidArgument(
                file.origin() + ": wal_sync_gap_us " + std::to_string(v.value()) +
                " is outside 0.." + std::to_string(kMaxWalSyncGapUs) +
                " (microseconds the WAL writer leaves between one sync's end and the "
                "next one's start)");
        }
        wal_sync_gap_us = static_cast<std::uint32_t>(v.value());
    }
    if (Status s = flag("wal_update_delta", wal_update_delta); !s.ok()) return s;
    if (file.Has("wal_pool_bodies")) {
        auto v = file.GetUint("wal_pool_bodies");
        if (!v.ok()) return v.status();
        if (v.value() > wal::kMaxPooledBodiesLimit) {
            return Status::InvalidArgument(
                file.origin() + ": wal_pool_bodies " + std::to_string(v.value()) +
                " is outside 0.." + std::to_string(wal::kMaxPooledBodiesLimit) +
                " (retired log segments kept as later segments' bodies)");
        }
        wal_pool_bodies = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("leaf_division_cut")) {
        auto v = file.GetString("leaf_division_cut");
        if (!v.ok()) return v.status();
        if (v.value() != "median" && v.value() != "run") {
            return Status::InvalidArgument(file.origin() + ": leaf_division_cut must be "
                                                           "'median' or 'run', not '" +
                                           v.value() + "'");
        }
        leaf_division_cut_run = v.value() == "run";
    }
    if (Status s = flag("call_yields_to_durable_commit", call_yields_to_durable_commit);
        !s.ok()) {
        return s;
    }
    if (Status s = flag("cabin_optimizer", cabin_optimizer); !s.ok()) return s;
    if (file.Has("cabin_optimizer_page_budget")) {
        auto v = file.GetUint("cabin_optimizer_page_budget");
        if (!v.ok()) return v.status();
        if (v.value() == 0) {
            return Status::InvalidArgument(
                file.origin() +
                ": cabin_optimizer_page_budget must be positive - a zero budget admits "
                "nothing, which is what cabin_optimizer = off already says");
        }
        cabin_optimizer_page_budget = v.value();
    }
    // The five thresholds, as percent integers (300 = θ 3.0): the config
    // file parses no decimals, and a percent is the coarsest unit at which
    // every proposed value stays expressible.
    const auto theta = [&](const char* key, std::uint32_t& out) -> Status {
        if (!file.Has(key)) return Status::OK();
        auto v = file.GetUint(key);
        if (!v.ok()) return v.status();
        if (v.value() == 0 || v.value() > 100'000) {
            return Status::InvalidArgument(file.origin() + ": " + key +
                                           " is outside 1..100000 (percent)");
        }
        out = static_cast<std::uint32_t>(v.value());
        return Status::OK();
    };
    if (Status s = theta("cabin_optimizer_theta_create_pct", cabin_optimizer_theta_create_pct);
        !s.ok()) {
        return s;
    }
    if (Status s = theta("cabin_optimizer_theta_drop_pct", cabin_optimizer_theta_drop_pct);
        !s.ok()) {
        return s;
    }
    if (Status s = theta("cabin_optimizer_theta_swap_pct", cabin_optimizer_theta_swap_pct);
        !s.ok()) {
        return s;
    }
    if (Status s = theta("cabin_optimizer_theta_extend_pct", cabin_optimizer_theta_extend_pct);
        !s.ok()) {
        return s;
    }
    if (Status s = theta("cabin_optimizer_theta_heal_pct", cabin_optimizer_theta_heal_pct);
        !s.ok()) {
        return s;
    }
    // The rule the anti-thrash hysteresis stands on (§II.4): the gap
    // θ_drop < 1 < θ_create must exist, whatever the numbers. Checked
    // whenever either key appears, against the pair's final values.
    if (cabin_optimizer_theta_drop_pct >= 100 || cabin_optimizer_theta_create_pct <= 100) {
        return Status::InvalidArgument(
            file.origin() +
            ": cabin_optimizer thetas must satisfy drop < 100 < create (the hysteresis "
            "gap); got drop=" +
            std::to_string(cabin_optimizer_theta_drop_pct) +
            " create=" + std::to_string(cabin_optimizer_theta_create_pct));
    }
    if (file.Has("cabin_optimizer_confirm_snapshots")) {
        auto v = file.GetUint("cabin_optimizer_confirm_snapshots");
        if (!v.ok()) return v.status();
        if (v.value() == 0 || v.value() > 1'000) {
            return Status::InvalidArgument(file.origin() +
                                           ": cabin_optimizer_confirm_snapshots is outside "
                                           "1..1000 - 0 would create on a single reading, "
                                           "which is what N_confirm exists to prevent");
        }
        cabin_optimizer_confirm_snapshots = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("cabin_optimizer_amort_windows")) {
        auto v = file.GetUint("cabin_optimizer_amort_windows");
        if (!v.ok()) return v.status();
        // 0 is refused rather than clamped: T_amort divides the build
        // cost, and amortizing over nothing prices every Cabin free -
        // create-everything wearing a configuration's clothes. The
        // ceiling is a sanity bound; a huge window that saturates the
        // cooldown arithmetic errs toward never dropping, which is the
        // direction such a configuration asked for.
        if (v.value() == 0 || v.value() > 100'000) {
            return Status::InvalidArgument(
                file.origin() + ": cabin_optimizer_amort_windows is outside 1..100000 - it "
                                "amortizes a Cabin's build cost over that many decay "
                                "half-lives, and over *zero* half-lives every Cabin is free");
        }
        cabin_optimizer_amort_windows = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("cabin_optimizer_cooldown_half_lives")) {
        auto v = file.GetUint("cabin_optimizer_cooldown_half_lives");
        if (!v.ok()) return v.status();
        // 0 is *accepted* where the amortization window's 0 is refused,
        // and the asymmetry is the point: a zero window prices every
        // Cabin free, which is nonsense, while zero time-patience is a
        // coherent (if brittle) choice - the score hysteresis remains.
        // The ceiling keeps `half_lives x half_life_ns` clear of u64.
        if (v.value() > 100'000) {
            return Status::InvalidArgument(
                file.origin() + ": cabin_optimizer_cooldown_half_lives is above 100000 - it "
                                "is the DECAYING dwell in decay half-lives, and a cooldown "
                                "that long is 'never drop' spelled the long way");
        }
        cabin_optimizer_cooldown_half_lives = static_cast<std::uint32_t>(v.value());
    }
    if (file.Has("cabin_optimizer_snapshot_interval_ms")) {
        auto v = file.GetUint("cabin_optimizer_snapshot_interval_ms");
        if (!v.ok()) return v.status();
        // 0 keeps its documented meaning: no cadence (the
        // checkpoint_interval_ms precedent).
        // Held in ms and scaled where the cadence is registered (`Start`):
        // bounded here, so that product cannot wrap.
        if (auto ns = IntervalNs("cabin_optimizer_snapshot_interval_ms", v.value(), 1'000'000ULL);
            !ns.ok()) {
            return ns.status();
        }
        cabin_optimizer_snapshot_interval_ms = v.value();
    }
    // No range check beyond the parse: 0 is a documented value
    // (unlimited) and there is no upper bound worth inventing - a
    // ceiling too high to reach is the same as no ceiling, which the
    // operator has already asked for by setting it.
    if (Status s = number("max_rows_touched", max_rows_touched); !s.ok()) return s;
    if (file.Has("debug_text_port")) {
        auto v = file.GetUint("debug_text_port");
        if (!v.ok()) return v.status();
        if (v.value() > 65535) {
            return Status::InvalidArgument("debug_text_port must fit a TCP port");
        }
        debug_text_port = static_cast<std::uint16_t>(v.value());
    }
    if (file.Has("kwp_port")) {
        auto v = file.GetUint("kwp_port");
        if (!v.ok()) return v.status();
        if (v.value() > 65535) {
            return Status::InvalidArgument("kwp_port must fit a TCP port");
        }
        kwp_port = static_cast<std::uint16_t>(v.value());
    }
    if (file.Has("max_insert_rows")) {
        auto v = file.GetUint("max_insert_rows");
        if (!v.ok()) return v.status();
        // A cap of 0 would refuse every INSERT, which no operator means;
        // 1 is the honest spelling of "single-row only".
        if (v.value() == 0) {
            return Status::InvalidArgument("max_insert_rows must be at least 1");
        }
        max_insert_rows = v.value();
    }
    if (file.Has("wal_drain_interval_us")) {
        auto v = file.GetUint("wal_drain_interval_us");
        if (!v.ok()) return v.status();
        // Microseconds in the file: a drain interval an operator cares
        // about is well under a millisecond, so ms would round it away.
        auto ns = IntervalNs("wal_drain_interval_us", v.value(), 1'000ULL);
        if (!ns.ok()) return ns.status();
        wal_drain_interval_ns = ns.value();
    }
    if (file.Has("relaxed_flush_interval_us")) {
        auto v = file.GetUint("relaxed_flush_interval_us");
        if (!v.ok()) return v.status();
        auto ns = IntervalNs("relaxed_flush_interval_us", v.value(), 1'000ULL);
        if (!ns.ok()) return ns.status();
        relaxed_flush_interval_ns = ns.value();
    }
    if (file.Has("inline_cell_width")) {
        auto v = file.GetUint("inline_cell_width");
        if (!v.ok()) return v.status();
        // Range-checked through the same function the superblock validates
        // with, so a config file and a data file can never disagree about
        // what a legal width is.
        if (v.value() > std::numeric_limits<std::uint32_t>::max()) {
            return Status::InvalidArgument(file.origin() + ": inline_cell_width " +
                                            std::to_string(v.value()) + " is not a u32");
        }
        auto width = static_cast<std::uint32_t>(v.value());
        if (Status s = storage::CheckInlineCellWidth(width); !s.ok()) {
            return Status::InvalidArgument(file.origin() + ": " + s.message());
        }
        inline_cell_width = width;
    }
    if (file.Has("cores")) {
        auto v = file.GetUint("cores");
        if (!v.ok()) return v.status();
        if (v.value() > std::numeric_limits<std::uint32_t>::max()) {
            return Status::InvalidArgument(file.origin() + ": cores " +
                                            std::to_string(v.value()) + " is not a u32");
        }
        auto count = static_cast<std::uint32_t>(v.value());
        // Range-checked through the same function the superblock validates
        // with, so a config file and a data file can never disagree about
        // what a legal core count is - the arrangement inline_cell_width
        // above already uses.
        if (Status s = CheckCoreCount(count); !s.ok()) {
            return Status::InvalidArgument(file.origin() + ": " + s.message());
        }
        cores = count;
    }
    if (file.Has("reactor_cpus")) {
        auto v = file.GetString("reactor_cpus");
        if (!v.ok()) return v.status();
        auto cpus = ParseReactorCpus(v.value());
        if (!cpus.ok()) {
            return Status::InvalidArgument(file.origin() + ": " + cpus.status().message());
        }
        reactor_cpus = std::move(cpus.value());
    }
    if (Status s = text("log_dir", log_dir); !s.ok()) return s;
    if (Status s = text("log_file", log_file); !s.ok()) return s;
    if (file.Has("log_level")) {
        auto v = file.GetString("log_level");
        if (!v.ok()) return v.status();
        auto level = ParseLogLevel(v.value());
        if (!level.ok()) return Status::InvalidArgument(file.origin() + ": " +
                                                        level.status().message());
        log_level = level.value();
    }

    // Cross-key validation, after every key has been read - a rule that
    // ran mid-overlay would judge keys the file had not yet spoken.
    // The KWP v0 load endpoint (`kwp_port`) has no auth stage, so opening
    // it on an authenticated server would be an ungated door to every
    // INSERT the gate protects: refused, not warned. The main port's KWP/1
    // handshake authenticates (`C_AUTH`/`S_AUTH`, P07, 2026-08-31).
    // **A reserve that reserves nothing is refused, not ignored** (DJ-S1):
    // the reserve is seats past `max_connections` for a session a gate
    // stamped `admin`, so without a cap there is nothing to be past, and
    // without a gate every session is `admin` and none can be told apart.
    // The default applies silently only where it can act.
    if (file.Has("reserved_admin_connections") && reserved_admin_connections != 0) {
        if (max_connections == 0) {
            return Status::InvalidArgument(
                file.origin() + ": reserved_admin_connections reserves seats past "
                                "max_connections, and max_connections is 0 (no limit); set "
                                "max_connections, or remove the key");
        }
        if (!auth_scram) {
            return Status::InvalidArgument(
                file.origin() + ": reserved_admin_connections reserves seats for a session "
                                "whose role is admin, and with auth = off every session is "
                                "admin; set auth = scram, or remove the key");
        }
    }
    if (auth_scram && kwp_port != 0) {
        return Status::InvalidArgument(file.origin() +
                                        ": auth = scram cannot serve kwp_port - the v0 bulk-load "
                                        "endpoint has no auth stage of its own (the main port's "
                                        "KWP/1 handshake does); set kwp_port = 0");
    }
    return Status::OK();
}

Expeditor::Expeditor(Config config, std::unique_ptr<storage::PageDevice> device,
                     std::unique_ptr<storage::DevicePageStore> store) noexcept
    : config_(std::move(config)), device_(std::move(device)), store_(std::move(store)) {}

Status Expeditor::CheckMachine(const Config& config) {
    // Checked here rather than in ApplyFile() because it is the one
    // validation that depends on the machine rather than on the value: a
    // config file is portable and a hardware core count is not, so the same
    // file must be able to fail on one host and pass on another. This is
    // the platform layer (rules.md #4), which is the only place allowed to
    // ask the hardware anything.
    //
    // Reactors are pinned and never block, so N of them on fewer than N
    // cores does not run slower - it runs one reactor's whole workload
    // behind another's, with no preemption to break the tie.
    if (Status s = CheckCoreCount(config.cores); !s.ok()) return s;
    if (Status s = CheckBufferPoolFrames(config.buffer_pool_frames); !s.ok()) return s;
    const unsigned hardware_cores = std::thread::hardware_concurrency();
    // 0 means "not detectable" - not "no cores". Skipping the check is the
    // only honest response; refusing would make the server unstartable on a
    // platform that simply declines to answer.
    if (hardware_cores > 0 && config.cores > hardware_cores) {
        return Status::InvalidArgument(
            "cores " + std::to_string(config.cores) + " exceeds the " +
            std::to_string(hardware_cores) +
            " this machine reports; reactors are pinned one per core and never block, so "
            "overcommitting them serializes whole workloads behind each other");
    }
    if (Status s = CheckReactorCpus(config.reactor_cpus, config.cores, hardware_cores); !s.ok()) {
        return s;
    }
    return Status::OK();
}

namespace {

// **A free map that reads as never written is a first start's, or a volume's
// that lost page 1** (AUDIT_001 16-1, `[quiet-wrong]`): the store reads both
// as "nothing is allocated", and the bootstrap would write a new catalog over
// the second. So a file that holds a database is refused before anything is
// written to it. What tells them apart is what a first start cut short cannot
// have left, since it syncs the volume once and only then opens the log:
//   - a published anchor in page 0, which the first mount's completion
//     checkpoint writes and every later one keeps;
//   - a `page_lsn`, on any page: the bootstrap logs nothing (wal.md §4.1).
// A file cut off before page 1 reads the same to the store, so it is asked
// the same. One page is read on a volume whose map is there.
Status RefuseLostFreeMap(storage::PageDevice& device, const std::string& file) {
    const std::uint32_t pages = device.page_capacity();
    if (pages == 0) return Status::OK();
    std::array<std::byte, kPageSize> page{};
    if (pages > storage::kFreeMapPageId) {
        if (Status s = device.ReadPage(storage::kFreeMapPageId, page); !s.ok()) return s;
        if (storage::RawPageType(page) != static_cast<std::uint8_t>(PageType::kInvalid)) {
            return Status::OK();
        }
    }
    const auto refused = [&](const std::string& holds) {
        return Status::Corruption("the free map (page 1) of '" + file +
                                  "' reads as never written, but " + holds +
                                  ": the file holds a database that lost its free map, and "
                                  "nothing was written to it - restore the file from a backup");
    };
    if (Status s = device.ReadPage(kSuperBlockPageId, page); !s.ok()) return s;
    if (const auto superblock = SuperBlock::Decode(page);
        superblock.ok() && superblock.value().wal_anchor(0).redo_start_lsn != 0) {
        return refused("page 0 is a superblock with a checkpoint in its log");
    }
    for (PageId id = 0; id < pages; ++id) {
        if (Status s = device.ReadPage(id, page); !s.ok()) return s;
        if (storage::GetPageLsn(page) != 0) {
            return refused("page " + std::to_string(id) + " carries a log record's lsn");
        }
    }
    return Status::OK();
}

}  // namespace

StatusOr<std::unique_ptr<Expeditor>> Expeditor::Open(Config config,
                                                     std::uint64_t now_unix_seconds) {
    if (config.wal_dir.empty()) {
        config.wal_dir = config.data_file + ".wal";
    }

    if (Status s = CheckMachine(config); !s.ok()) return s;
    // Before the data file is opened: a mount of a standby's volume would undo
    // and append where only following may (`standby.hpp`, `[quiet-wrong]`).
    if (Status s = RefuseStandbyVolume(config.data_file); !s.ok()) return s;
    if (Status s = RefuseUnfinishedRestore(config.data_file); !s.ok()) return s;

    auto device = storage::FilePageDevice::Open(config.data_file);
    if (!device.ok()) return device.status();
    if (Status s = RefuseLostFreeMap(*device.value(), config.data_file); !s.ok()) return s;

    auto store = storage::DevicePageStore::Open(
        *device.value(), storage::FrameCapacity{config.buffer_pool_frames}, kFirstUserPageId);
    if (!store.ok()) return store.status();
    // **EV3's floor** (AM-S2). Everything
    // below `kFirstUserPageId` is a fixed system structure - the superblock,
    // the two bitmaps, the catalog's fixed roots - and EV3 says that class
    // is never an eviction candidate at any pressure. A page a catalog chain
    // grows onto is above the floor and evictable (`crosscore.md` CC12
    // CR3). The floor is a property of the volume's layout, not of a core's
    // arrangement, and this is its one install site.
    store.value()->SetResidentLimit(kFirstUserPageId);
    // BE-Q6's floor, asked once now - its system-page half is known before
    // the mount, so a pool too small to bootstrap or recover is refused with
    // the floor's numbers rather than a pool-full refusal from inside the
    // mount - and again after it, when the Bound Cabin pages are resident.
    if (Status s = store.value()->ApplyMountFloor(); !s.ok()) return s;


    // Built here rather than in the initializer list because the members
    // below take references into it, which only become stable once the
    // Expeditor itself is on the heap and pinned.
    auto expeditor = std::unique_ptr<Expeditor>(new Expeditor(
        std::move(config), std::move(device.value()), std::move(store.value())));

    // Opened first, so everything after it can report. A log that cannot be
    // opened *is* fatal: the operator asked for a specific destination, and
    // starting anyway would run a server whose diagnostics silently go
    // nowhere - which is discovered at exactly the wrong moment.
    if (Status s = expeditor->OpenLog(); !s.ok()) return s;
    expeditor->logger_->Info("expeditor", "opening database '" + expeditor->config_.data_file +
                                              "', wal dir '" + expeditor->config_.wal_dir + "'");

    // The store is opened before the log exists (the log's own destination
    // is configuration, and reading it must not depend on a database), so
    // it is handed the logger here rather than at construction. Everything
    // it did during Open() is reported by the "database ready" line below.
    expeditor->store_->SetLogger(&*expeditor->logger_);

    // **A volume created here takes an identity drawn here** (WAL-AB-001,
    // wal.md §4.1); an existing one keeps its own and this draw is not read.
    auto fresh_volume_id = DrawVolumeId();
    if (!fresh_volume_id.ok()) return fresh_volume_id.status();
    auto database =
        bootstrap::BootstrapDatabase(*expeditor->store_, now_unix_seconds,
                                     expeditor->config_.inline_cell_width,
                                     expeditor->config_.cores, &*expeditor->logger_,
                                     fresh_volume_id.value());
    if (!database.ok()) return database.status();
    expeditor->database_.emplace(std::move(database.value()));
    // The Catalog was moved out of the BootstrapResult; its logger came
    // along, but re-setting it keeps that fact local instead of depending
    // on a copy elsewhere staying a copy.
    expeditor->database_->catalog.SetLogger(&*expeditor->logger_);
    // The instance's four words (CT6; AT-S2, AT-S5b, CF-S1c).
    expeditor->database_->catalog.SetInstanceWords(&expeditor->instance_words_);

    // The WAL stack, before the dispatcher: INSERT logs through it, so the
    // dispatcher cannot be built until it exists.
    // **From the anchor's segment** (BC-R3): segments below it were recycled,
    // or are leftovers of a removal a crash cut short, and this mount neither
    // reads nor deletes them - the completion checkpoint's publish does the
    // latter. An anchor of 0 has never been published, and recycles nothing.
    //
    // **A restore owed starts at the backup's start, never at the copied
    // anchor** (BR-R4, `br-s0-census.md` §2): a fuzzy copy's page 0 can carry
    // an anchor above pages copied before it was written, and recovering
    // from there would skip records those pages need. `MarkRestoreOwedOn`
    // rewrote slot 0 to the backup's start with the stop as its durable
    // point, which analysis refuses to end short of (BR-R2), so slot 0 is
    // the one value read by the log's open, recovery and the assertion
    // resume; the restore fields name the backup.
    const SuperBlock& mounted = expeditor->database_->superblock;
    const WalAnchorFields mount_anchor = mounted.wal_anchor(0);
    const std::uint64_t restoring = mounted.restore_backup_id();
    if (restoring != 0 && expeditor->logger_->enabled(LogLevel::kInfo)) {
        expeditor->logger_->Info(
            "expeditor", "restore owed for backup " + std::to_string(restoring) +
                             ": recovering from lsn " +
                             std::to_string(mount_anchor.redo_start_lsn) +
                             ", opening only past the stop lsn " +
                             std::to_string(mount_anchor.durable_lsn));
    }
    // **A volume created by this start is on its device before the log's
    // directory is touched** (wal.md §4.1). The bootstrap leaves it in the
    // pool, and the stream's open below creates and syncs a first segment
    // that carries its identity: a start that ended between that and the
    // volume's first writeback would leave a segment whose identity no data
    // file holds - the next start draws another, and refuses that segment as
    // another volume's at every start until the directory is emptied. No
    // gate is set yet, and nothing of a fresh volume is logged (the
    // bootstrap is unlogged), so this sync waits on no log.
    if (expeditor->database_->created) {
        if (Status s = expeditor->store_->Sync(); !s.ok()) return s;
    }
    // **Under the volume's identity**: a segment in `wal_dir` that carries
    // another is refused by the stream's open below, before recovery reads a
    // record of it (KG-512's case, a fresh data file on a used directory).
    //
    // **The body pool, at two cores and above, in a build that has it**
    // (wal.md §4.1; WAL-AB-001-C4): the stream's own predicate below, read
    // here once and written nowhere. One core builds every body as it
    // always did, and so does a build without the option; either one's open
    // still removes the pool files another run left.
#ifdef KDS_WAL_SEGMENT_POOL
    const wal::BodyPool body_pool = expeditor->database_->superblock.core_count() > 1
                                        ? wal::BodyPool::kOn
                                        : wal::BodyPool::kOff;
#else
    const wal::BodyPool body_pool = wal::BodyPool::kOff;
#endif
    auto log_device = wal::FileLogDevice::Open(
        mounted.volume_id(), expeditor->config_.wal_dir, /*core_id=*/0, wal::kDefaultSegmentSize,
        mount_anchor.redo_start_lsn != 0 ? mount_anchor.segment_no : 0, body_pool);
    if (!log_device.ok()) return log_device.status();
    log_device.value()->SetMaxPooledBodies(expeditor->config_.wal_pool_bodies);
    expeditor->log_device_ = std::move(log_device.value());

    wal::WalManagerConfig wal_config;
    wal_config.relaxed_flush_interval_ns = expeditor->config_.relaxed_flush_interval_ns;
    // **Shared above one core** (AR0 M0, AL-S1c): the stream arms its
    // latch, and every peer appends through it rather than opening one of
    // its own.
    //
    // **The core count is the whole predicate** (AM-S4(d); a volume that is
    // not one stream is refused at `Decode`): at `cores = 1` the latch
    // stays unarmed, so one core pays nothing (AR0's G2). `core_count` is
    // the running count, recorded by bootstrap at every mount, and
    // `WalManager::Attach` refuses an unshared stream, so a wrong arm fails
    // the mount loudly rather than racing.
    wal_config.shared_stream = expeditor->database_->superblock.core_count() > 1;
    auto wal = wal::WalManager::Open(expeditor->log_device_.get(), expeditor->clock_,
                                     /*core_id=*/0, wal_config);
    if (!wal.ok()) return wal.status();
    expeditor->wal_ = std::move(wal.value());
    expeditor->wal_->stream()->SetUpdateDelta(expeditor->config_.wal_update_delta);
    expeditor->wal_->SetLogger(&*expeditor->logger_);

    // The page latch (AM-S1) arms on the same fact, `core_count > 1`.
    // Armed **before** recovery below, so recovery's page accesses exercise
    // the armed primitive contention-free. At one core the word is never
    // touched.
    static_assert(kMaxCores - 1 <= storage::kPageLatchMaxCoreId,
                  "the latch word's owner field must name every core the superblock admits");
    // The per-core arrays sized by their own literal, each tied to the one
    // ceiling here (BP-S2 review).
    static_assert(detail::kContentionSlots == kMaxCores);
    static_assert(CheckpointCensus::kSlots == kMaxCores);
    static_assert(sched::CoreLoad::kSlots == kMaxCores);
    // The pinner count as well as the arm - core_runtime.cpp's site states
    // the argument (AM-S2: kPinCeiling is per-operation, and live_pins_ is a
    // proxy for it only while one thread reaches this store).
    expeditor->store_->SetLatchArmed(expeditor->database_->superblock.core_count() > 1,
                                     expeditor->database_->superblock.core_count());

    // **The idle sync stops touching the reactor here.** D3's loss-window
    // tick moves to the WAL writer thread (wal/writer.hpp) - and only it.
    // A client `SYNC`'s and a synchronous checkpoint's stay on the reactor,
    // by the decision `WalManager::Sync()` states: somebody is parked on the
    // result, and a hand-off adds a wake-up to a latency somebody is
    // measuring. A `group` commit above one core (BA-R4 part 1) and a
    // cadence checkpoint's gate (BI-S3) are handed to it and parked on. The
    // server starts one and
    // an in-process caller does not, because a test that drives a
    // WalManager on one thread wants its syncs to have happened by the time
    // the call returns.
    expeditor->wal_->StartWriter();
    expeditor->wal_->writer()->SetSyncGapNs(std::uint64_t{expeditor->config_.wal_sync_gap_us} *
                                            1000u);

    // WAL-before-data, enforced by the store rather than asked of its
    // callers (device_page_store.hpp): from here on no dirty page reaches
    // the device ahead of the records describing it. This is the default
    // gate, core 0's; each peer registers its own in `CoreRuntime::Open`
    // (BA-S1), so no peer's writeback runs this manager's inline sync.
    expeditor->store_->SetWalGate(expeditor->wal_.get());

    // RV3: from here on every catalog mutation logs the ordinary record
    // types (workplan-rv3-catalog-recovery.md). Before recovery and the
    // mount sweeps below, so what they retire is logged too; bootstrap
    // above ran unlogged, which fresh-create is entitled to - it ends in
    // a flush and precedes every acknowledgement.
    expeditor->database_->catalog.SetWal(expeditor->wal_.get());

    if (expeditor->config_.cabins) {
        // BP-H3: latched above one core only.
        expeditor->cabin_store_.emplace(expeditor->config_.CabinLimitsOf(),
                                        /*shared=*/expeditor->config_.cores > 1);
    }
    if (expeditor->config_.waystone_recording) {
        expeditor->trail_recorder_.emplace(expeditor->database_->catalog, *expeditor->store_,
                                           &expeditor->clock_);
    }
    // The undo log, ahead of the rest of the transaction stack, because
    // recovery's undo phase writes through it and must run before anything
    // else in that stack exists (below).
    expeditor->undo_log_.emplace(*expeditor->store_, &*expeditor->wal_);

    // **Recovery, before anything can read a page or issue an id** (RV1,
    // server/mount_recovery.hpp). This is the instance's one stream, so a
    // peer's `CoreRuntime::Open` recovers nothing (AR0 M0, AL-R5).
    //
    // Where it sits is not a preference. Three things must already be true
    // and two must not yet be:
    //
    //   - the WAL manager is open, so its stream is positioned past the
    //     crash tail and undo's compensations append rather than overwrite
    //     (wal/stream.cpp's ScanTail);
    //   - the WAL gate is installed, so redo's page write-backs obey
    //     WAL-before-data like every other write;
    //   - the superblock is decoded, because the anchor recovery starts
    //     from lives in it;
    //   - **`TrxIdSequence` does not exist yet**, because it caches the
    //     ceiling at construction (txn/trx_id.hpp): raising `next_trx_id`
    //     after building it would change a field nothing reads again, and
    //     the sequence would hand out ids the log already names;
    //   - **nothing has allocated yet**, because a search must start above
    //     the floor recovery establishes (RC04's obligation 1, which
    //     `RaiseAllocationFloor` applies to the store every core allocates
    //     through).
    // **This pass is the whole instance's** (AL-R5/R6): one stream holds
    // every core's records.
    // **Recovery runs in drain mode** (BE-Q11): it is not a row's mutation,
    // it holds no page latch between records, and the log it replays is
    // durable (`WalStream::Open` synced what its scan found) - so at the cap
    // it writes dirty frames back and goes on, where a refusal would refuse
    // the mount. Held through the completion
    // checkpoint below, which ends the pass.
    std::optional<storage::DrainOnPressure> mount_drain;
    mount_drain.emplace(*expeditor->store_);
    auto recovered = RecoverCoreAtMount(
        /*core_id=*/0, mount_anchor, *expeditor->log_device_, *expeditor->store_,
        *expeditor->undo_log_, &*expeditor->wal_, &*expeditor->logger_, &expeditor->clock_);
    if (!recovered.ok()) {
        if (restoring != 0) {
            // BR-R2/BR-R8, named: a restore that does not complete does not
            // open, and the operator is told which backup and which window.
            return recovered.status().WithMessage(
                "restore of backup " + std::to_string(restoring) + " (start lsn " +
                std::to_string(mount_anchor.redo_start_lsn) + ", stop lsn " +
                std::to_string(mount_anchor.durable_lsn) + " in segment " +
                std::to_string((mount_anchor.durable_lsn - 1) / wal::kDefaultSegmentSize) +
                ") did not complete; the instance does not open: " +
                recovered.status().message());
        }
        return recovered.status();
    }
    expeditor->recovery_ = recovered.value();
    if (restoring != 0) {
        expeditor->recovery_.restore_backup_id = restoring;
        expeditor->recovery_.restore_redo_start = mount_anchor.redo_start_lsn;
        expeditor->recovery_.restore_stop_lsn = mount_anchor.durable_lsn;
    }
    // RV3 D3a: redo just mutated catalog pages under a catalog constructed
    // above it. Nothing reads a catalog row between construction and here
    // (bootstrap on an existing database reads only the superblock), so
    // dropping whatever the cache holds is the whole ordering fix - the
    // stated rule is that nothing may start.
    expeditor->database_->catalog.DropCache();

    // RV3's audit (RC09): with catalog mutations logged (2026-08-19) this
    // asks whether the relations the *recovered* catalog describes can be
    // opened. O(relations), one page read each, and it reports rather than
    // refuses - an unopenable relation is the finding, not an error hit
    // while producing it. Zero from here on is RV3's proof.
    expeditor->recovery_ = AuditCatalogAfterRecovery(
        expeditor->database_->catalog, *expeditor->store_, expeditor->recovery_,
        &*expeditor->logger_);

    // DT10 (`ddl-transactional.md` §5c): retire the delete-marked
    // catalog rows a previous mount left behind, before anything can read
    // one. **Here and only here** - after recovery, so a mark this mount's
    // own log restored is included, and before the transaction stack
    // exists, so no live transaction can own a mark this retires.
    //
    // Core 0's, at mount, before any peer is built - a mount-pass
    // placement, not a writer rule (every core writes catalog pages since
    // AT-S5).
    auto finalized = expeditor->database_->catalog.FinalizeDeleteMarksAtMount();
    if (!finalized.ok()) return finalized.status();
    expeditor->recovery_.catalog_marks_finalized = finalized.value();

    // **No mount trusts the unlogged state** (BR-S8, `restore.hpp`): Waystone
    // directories and the access statistic, both advisory, made unreachable
    // before anything can follow them. A restore's can name a page the layout
    // gave back; any mount's after a crash can name a child whose allocation
    // bit never reached the device - its parent written back, the map that
    // carries the bit not - so the cursor would hand the id to a logged page
    // and the next Waystone write would overwrite it with no record. A mount
    // cannot tell a crash from a clean stop, so every mount discards
    // (invariant 8 allows it: a restart costs the trails, never a result).
    // Here, after recovery and before the completion checkpoint that
    // persists it.
    //
    // **An opted pattern's directory is renewed here** (CF-S1b): a fresh,
    // empty root for each row `WAYSTONE ON` set, under the
    // `waystone_recording` ceiling, before the listener binds.
    AdvisoryDiscard discard;
    if (Status s = DiscardAdvisoryState(expeditor->database_->catalog,
                                        expeditor->config_.waystone_recording,
                                        &*expeditor->store_, &discard);
        !s.ok()) {
        return s;
    }
    if (discard.trail_pages_freed + discard.dir_pages_reused + discard.dir_pages_left != 0) {
        expeditor->logger_->Info(
            "waystone", "the stale directories: " + std::to_string(discard.trail_pages_freed) +
                            " trail page(s) freed, " + std::to_string(discard.dir_pages_reused) +
                            " directory page(s) reused, " +
                            std::to_string(discard.dir_pages_left) + " left");
    }
    // **The one unlogged state a mount may keep** (CY-S1, `plan-stats.md`
    // PS16): the relation priors a completed shutdown wrote, believed on
    // its closing mark and count. Emptied here whatever was found, in the
    // discard's window, so the completion checkpoint persists the emptying
    // before the listener binds and a crash after this mount finds none.
    // Since CY-S1b the operator's managed objects ride the same chain (§9).
    std::vector<catalog::SysStatisticsRow> carried_statistics;
    {
        auto taken = expeditor->database_->catalog.TakeStatisticsAtMount();
        if (!taken.ok()) return taken.status();
        carried_statistics = std::move(taken.value());
        if (expeditor->logger_->enabled(LogLevel::kInfo)) {
            expeditor->logger_->Info("plan_stats",
                                     "statistics rows kept from the last shutdown: " +
                                         std::to_string(carried_statistics.size()));
        }
    }
    // **Nothing records until an operator opts a pattern in** (CF-S1b), so
    // a config reading `waystone_recording = on` means less than it used to;
    // the mount says what the ceilings are and how many patterns sit under
    // them, under the keys' own names.
    if (expeditor->logger_->enabled(LogLevel::kInfo)) {
        expeditor->logger_->Info(
            "waystone", std::string("waystone_recording=") +
                            (expeditor->config_.waystone_recording ? "on" : "off") +
                            " waystone_replay=" +
                            (expeditor->config_.waystone_replay ? "on" : "off") +
                            " waystone_opted=" +
                            std::to_string(expeditor->database_->catalog.opted_patterns()));
    }

    // H7: collect the spills nothing points at. The declaration relations -
    // `exec::InsertDeclaration`, the one path that does - log their spills under
    // `kNoTxnId`, so a rolled-back `CREATE ASSERTION`'s body text has no
    // compensation to release it; every other spill is released by the
    // ordinary rollback path.
    //
    // **The same window as the sweep above, for the same reasons**: after
    // recovery, so a spill this mount's own log restored is included; and
    // before the listener binds, so "what the rows point at" is a closed
    // question rather than a race. Core 0's, at mount, like the steps
    // above.
    auto swept = exec::SweepUnownedSpills(expeditor->database_->catalog, *expeditor->store_,
                                          expeditor->wal_.get());
    if (!swept.ok()) return swept.status();
    expeditor->recovery_.varheap_slots_swept = swept.value().released;

    // **The plans, back in force before any statement compiles** (CX-S1a,
    // CX-S1b, `exec/plan_catalog.hpp`): `sys.plans` is logged, so what
    // recovery left is every capture a `system` step wrote and every plan a
    // `CREATE PLAN` made, and a shape among them is not searched again.
    // After the sweep above, so a row this removes - a captured one naming a
    // relation that is gone - leaves its text to the next mount's sweep, as
    // any dropped declaration does.
    expeditor->admin_plans_.set_holder_bounds(expeditor->config_.plan_holder_max_plans,
                                              expeditor->config_.plan_holder_ddl_per_minute);
    {
        auto unreadable = exec::LoadPlans(expeditor->database_->catalog, *expeditor->store_,
                                          expeditor->wal_.get(), expeditor->captured_plans_,
                                          expeditor->admin_plans_);
        if (!unreadable.ok()) return unreadable.status();
        if (unreadable.value() > 0) {
            expeditor->logger_->Warn(
                "plans", std::to_string(unreadable.value()) +
                             " sys.plans row(s) could not be read and were not loaded; a "
                             "captured shape among them is captured again");
        }
        if (expeditor->admin_plans_.plans() > 0) {
            expeditor->logger_->Info(
                "plans", "loaded " + std::to_string(expeditor->admin_plans_.plans()) +
                             " administrator's plan(s), " +
                             std::to_string(expeditor->admin_plans_.enabled()) + " enabled");
        }
        if (expeditor->captured_plans_.loaded() > 0) {
            expeditor->logger_->Info("plans",
                                     "loaded " + std::to_string(expeditor->captured_plans_.loaded()) +
                                         " captured plan(s)");
        }
    }
    if (swept.value().released > 0) {
        expeditor->logger_->Info(
            "varheap", "swept " + std::to_string(swept.value().released) +
                           " unreferenced var-heap slot(s) across " +
                           std::to_string(swept.value().pages) + " page(s); " +
                           std::to_string(swept.value().retained) + " still referenced");
    }

    // The transaction ceiling recovery computed, applied and made durable
    // before the sequence that caches it is built. `SetNextTrxId` refuses to
    // lower one, so the guard is what keeps a log that names nothing from
    // being an error.
    if (expeditor->recovery_.next_trx_id > expeditor->database_->superblock.next_trx_id()) {
        if (Status s =
                expeditor->database_->superblock.SetNextTrxId(expeditor->recovery_.next_trx_id);
            !s.ok()) {
            return s;
        }
        if (Status s = expeditor->PersistSuperBlock(); !s.ok()) return s;
        expeditor->logger_->Info("recovery",
                                 "transaction-id ceiling raised to " +
                                     std::to_string(expeditor->recovery_.next_trx_id) +
                                     " past what the log names");
    }

    // The rest of the transaction stack, before the dispatcher that reads
    // through it. The persist callback is what makes a reserved id block
    // durable: the superblock is unlogged, so a block is only safe once the
    // page has been written and synced (txn/trx_id.hpp, "Durable before issued": a crash
    // burns ids, never reissues one). Every peer's sequence is built over the same three
    // (`CoreRuntime::Config::trx_id_ceiling`, AT-S10b).
    Expeditor* self = expeditor.get();
    expeditor->trx_ids_.emplace(expeditor->database_->superblock,
                                [self] { return self->PersistTrxIdCeiling(); });
    expeditor->trx_ids_->SetLatch(&expeditor->superblock_latch_);
    expeditor->trx_ids_->SetStagedPersist(expeditor->StagedTrxIdCeiling());
    // FA-S4: the instance's durable lead, opened empty at the mounted
    // ceiling - recovery raised it above every id the log names, above - and
    // handed to every core's sequence. Core 0's tick maintains it (`Start`).
    expeditor->trx_id_lead_.Open(expeditor->database_->superblock.next_trx_id());
    expeditor->trx_ids_->SetLead(&expeditor->trx_id_lead_);
    // Before the manager that publishes into it. **Unconditional**
    // (AM-S4(d)): a volume with more than one stream does not mount.
    // `visibility_` is therefore always engaged, and the
    // null the manager still accepts is for the embedded callers that
    // build one directly.
    expeditor->visibility_.emplace(/*shared=*/expeditor->config_.cores > 1);
    expeditor->visibility_->SetHorizonReclaimGap(expeditor->config_.reclaim_skip_ids);
    // TXN-AA-001-S1: the three latches `latch_spin_us` bounds a spin for,
    // each set before any core reaches it. Clamped: a `Config` built in code
    // skips `ApplyFile`'s bound, and past it the `* 1000` wraps a `uint32`.
    const std::uint32_t latch_spin_ns =
        std::min(expeditor->config_.latch_spin_us, Config::kMaxLatchSpinUs) * 1000u;
    expeditor->visibility_->SetLatchSpinNs(latch_spin_ns);
    expeditor->store_->SetStructureLatchSpinNs(latch_spin_ns);
    // `leaf_division_cut`: before any core runs a statement (`btree.hpp`).
    btree::SetLeafDivisionCut(expeditor->config_.leaf_division_cut_run
                                  ? btree::LeafDivisionCut::kRun
                                  : btree::LeafDivisionCut::kMedian);
    expeditor->unit_stamps_.emplace(expeditor->config_.cores);
    // `varheap_reuse`: off, neither is built, so no commit owes a value and no
    // release notes a page or a slot.
    if (expeditor->config_.varheap_reuse) {
        expeditor->owed_values_.emplace(expeditor->config_.cores);
        expeditor->varheap_reuse_.emplace(expeditor->config_.cores);
        expeditor->store_->SetVarHeapReuse(&*expeditor->varheap_reuse_);
    }
    // **The instance's lock table** (AO-S5), before the manager that takes
    // it. Sized by the instance's core count, so its partitions are latched
    // exactly where a second reactor can reach them and latchless at one
    // core; its wake registry is installed at `Start`, where the registry
    // is built.
    {
        auto locks = txn::LockTable::Create(expeditor->config_.cores,
                                            expeditor->config_.max_locks_per_txn);
        if (!locks.ok()) return locks.status();
        expeditor->locks_ = std::move(locks.value());
        expeditor->locks_->SetPartitionLatchSpinNs(latch_spin_ns);
        // TXN-AA-001-S2: whom a release wakes, before any core asks.
        expeditor->locks_->SetWakePolicy(expeditor->config_.lock_wake_first
                                             ? txn::LockWakePolicy::kFirst
                                             : txn::LockWakePolicy::kEvery);
    }
    expeditor->txn_manager_.emplace(*expeditor->trx_ids_, *expeditor->undo_log_,
                                    *expeditor->store_, &*expeditor->wal_,
                                    &*expeditor->visibility_,
                                    /*core=*/0, expeditor->locks_.get());
    // The schema word a catalog-writing decide moves before its borrows go
    // (AT-S5e) - the instance's, every core's catalog asks it.
    expeditor->txn_manager_->SetSchemaWord(&expeditor->instance_words_.schema_word);
    expeditor->txn_manager_->SetUnitStamps(&*expeditor->unit_stamps_);
    if (expeditor->owed_values_.has_value()) {
        expeditor->txn_manager_->SetOwedValues(&*expeditor->owed_values_);
    }

    expeditor->dispatcher_.emplace(
        expeditor->database_->superblock, expeditor->database_->catalog, *expeditor->store_,
        &*expeditor->logger_, &expeditor->clock_, &*expeditor->wal_,
        expeditor->config_.durability, exec::Budget(expeditor->config_.max_rows_touched),
        expeditor->trail_recorder_ ? &*expeditor->trail_recorder_ : nullptr,
        expeditor->config_.waystone_replay, expeditor->config_.access_statistics,
        expeditor->cabin_store_ ? &*expeditor->cabin_store_ : nullptr,
        &*expeditor->txn_manager_, expeditor->config_.isolation, /*core_id=*/0);
    // The same value every peer is handed (AT-S8, `StatementLimits`), and
    // where `indexes` and `max_insert_rows` reach this dispatcher from.
    expeditor->dispatcher_->set_statement_limits(expeditor->config_.Limits());
    // The lock family's fault net, from `lock_wait_fault_net_ms` (AT-0
    // item 7). Core 0's dispatcher waits by the same bound a peer's does,
    // which is why both read one key.
    expeditor->dispatcher_->set_lock_wait_fault_net_ns(
        expeditor->config_.lock_wait_fault_net_ns);
    // **The instance's assertion registry** (AT-S5d), before the resume
    // below fills it: core 0's dispatcher checks and reserves into the one
    // every peer is handed at `Start`. Armed only where a second reactor can
    // reach it - `base/latch.hpp`'s G2, the lock table's own sizing.
    expeditor->assertions_.emplace(/*shared=*/expeditor->config_.cores > 1);
    expeditor->dispatcher_->set_assertions(&*expeditor->assertions_);
    // SHOW META's recovery block (RC09). A pointer into the member rather than
    // a copy, so the block reports the mount's own report and cannot drift from
    // it; `recovery_` is declared above the dispatcher and so outlives it.
    expeditor->dispatcher_->set_recovery(&expeditor->recovery_);
    // The dispatcher takes the table too (AO-S4b): its deadlock detector's
    // wait-for graph spans every core.
    expeditor->dispatcher_->set_locks(expeditor->locks_.get());

    // **Assertion enforcement, resumed** (RC07, AS6a). Here rather than beside
    // the recovery call above, because the registry it refills lives on the
    // dispatcher and the dispatcher did not exist yet - and still before
    // `Serve()`, so no statement is accepted against an unenforcing constraint.
    //
    // **The scan starts at the anchor's `redo_start_lsn`, not its
    // `checkpoint_lsn`** (AR0 M0, AM-S4(d)): slot 0 holds the *fold*, whose
    // `checkpoint_lsn` is whichever core's `CHECKPOINT_BEGIN` had the lowest
    // redo start and can sit past core 0's own snapshot. Starting there finds
    // no base, which is `NoteUnenforceable` for every assertion. While
    // an assertion is declared the anchor is the fold, whose `redo_start_lsn`
    // is at or below every core's `CHECKPOINT_BEGIN` (WAL-AI-001).
    // The anchor is the one recovery already used.
    expeditor->recovery_ = ResumeAssertionsAfterRecovery(
        expeditor->database_->catalog, *expeditor->store_, *expeditor->log_device_,
        /*stream_core=*/0, mount_anchor.redo_start_lsn,
        expeditor->dispatcher_->assertions(), expeditor->recovery_, &*expeditor->logger_);

    // **The completion checkpoint** (RC08), which is what makes the next
    // recovery cheap: it publishes an anchor past everything just replayed, so
    // a second crash scans from here instead of from wherever the last periodic
    // checkpoint left off - or, on a database that had never completed one,
    // from the head of the stream every single mount.
    //
    // The target and the anchor are built here rather than beside the
    // checkpointer below, because this call needs them and it must happen
    // before any statement can dirty a page. Both are members, so the
    // checkpointer built later borrows the same two objects and the anchor's
    // publish count spans the mount and the cadence.
    //
    // **Sequenced after the assertion resume above, not before it.** This
    // checkpoint becomes the anchor, so it is the record the *next* mount folds
    // its assertion directories from - and it can only carry their group
    // snapshots if the registry has already been refilled. Written the other way
    // round, enforcement survived exactly one restart: the mount after this one
    // would scan from a checkpoint holding no snapshot and find no base.
    expeditor->checkpoint_target_.emplace(*expeditor->store_);
    expeditor->checkpoint_anchor_.emplace(expeditor->database_->superblock, *expeditor->store_);
    expeditor->checkpoint_anchor_->SetLogger(&*expeditor->logger_);
    expeditor->checkpoint_anchor_->SetLatch(&expeditor->superblock_latch_);
    // **Recycling** (BC-R5): every durable advance of the redo start, on
    // whichever core published it, reaches core 0's log, whose writer
    // thread removes the files.
    //
    // **Through the backup control** (BR-R3, `br-s0-census.md` §3 item 4): an
    // open backup's pin bounds what is removed, and the bound is computed
    // under the same hold `BACKUP START` reads `D` and pins it in.
    expeditor->backup_.emplace(BackupControl::Wiring{
        expeditor->config_.wal_dir, wal::kDefaultSegmentSize,
        expeditor->database_->superblock.lineage_id(),
        expeditor->database_->superblock.volume_id(), expeditor->database_->superblock.version(),
        expeditor->device_.get(),
        [anchor = &*expeditor->checkpoint_anchor_] { return anchor->durable_redo_start(); },
        [store = expeditor->store_.get()] { return store->MapImages(); },
        &*expeditor->logger_});
    // **And the archive's floor** (BR-S4, T7): no segment is removed before
    // it is archived. The archiver starts from the live log's first segment.
    if (expeditor->config_.archive.enabled()) {
        expeditor->archiver_.emplace(WalArchiver::Wiring{
            expeditor->config_.archive, expeditor->config_.wal_dir,
            expeditor->database_->superblock.lineage_id(), wal::kDefaultSegmentSize,
            // From the lowest segment on disk: a previous run's leftovers
            // below the anchor may not have been archived when it stopped.
            expeditor->log_device_->lowest_segment(),
            [wal = expeditor->wal_.get()] { return wal->durable_lsn(); },
            [device = expeditor->log_device_.get()](std::uint64_t next) {
                device->HoldDetachedFrom(next);
            },
            &*expeditor->logger_});
        expeditor->archiver_->CountPooledBodies(
            [device = expeditor->log_device_.get()] { return device->body_pool().held; });
        // Held before the completion checkpoint's reclaim can run.
        expeditor->log_device_->HoldDetachedFrom(expeditor->log_device_->lowest_segment());
    }
    expeditor->checkpoint_anchor_->SetRecycler(
        [wal = expeditor->wal_.get(), backup = &*expeditor->backup_,
         archiver = expeditor->archiver()](wal::Lsn redo_start, bool tried) {
            // `BackupControl`'s latch stays blocking (CZ order §8.4, "Left").
            bool done = true;
            backup->Recycle(redo_start, [&](wal::Lsn bound) {
                done = wal->RecycleBelow(
                    archiver != nullptr ? std::min(bound, archiver->floor()) : bound, tried);
            });
            return done;
        });
    if (Status s = CheckpointAfterRecovery(/*core_id=*/0, *expeditor->wal_,
                                           *expeditor->checkpoint_target_,
                                           *expeditor->checkpoint_anchor_, &*expeditor->logger_,
                                           &expeditor->clock_,
                                           &expeditor->recovery_.checkpoint_ns,
                                           &expeditor->dispatcher_->assertions(),
                                           /*at_mount=*/true, /*wall_time_us=*/nullptr,
                                           expeditor->recovery_.pending_leaves);
        !s.ok()) {
        return s;
    }
    // **The unlinked leaves this mount found pending, freed** (BTREE-AB-001
    // Q6 (a)): after undo and the completion checkpoint, before any peer and
    // any listener. Gates 1 and 2 hold - no task and no transaction outlives
    // a mount, so each entry's stamp is 0 - and gates 4 and 3 are asked of
    // each page against the redo start the completion checkpoint published.
    // What a gate still holds stays on the retire's list for core 0's tick.
    for (const wal::CheckpointPendingLeaf& leaf : expeditor->recovery_.pending_leaves) {
        expeditor->retire_queue_.Pend(
            exec::RetireQueue::PendingLeaf{0, leaf.page_id, leaf.unlink_lsn, 0, 0},
            /*unlinked=*/false);
    }
    if (!expeditor->recovery_.pending_leaves.empty()) {
        auto freed = exec::FreePendingLeaves(
            *expeditor->store_, expeditor->retire_queue_, /*stamps=*/nullptr,
            expeditor->backup_->ReclaimBound(expeditor->checkpoint_anchor_->durable_redo_start()),
            /*wal=*/nullptr);
        if (!freed.ok()) return freed.status().WithContext("the mount's free of unlinked leaves");
        expeditor->logger_->Info(
            "recovery", std::to_string(expeditor->recovery_.pending_leaves.size()) +
                            " unlinked leaf page(s) found pending: " +
                            std::to_string(freed.value().freed) + " freed, " +
                            std::to_string(freed.value().dropped) + " already free or reused, " +
                            std::to_string(expeditor->retire_queue_.counters().pending_leaves) +
                            " left for the grace");
    }
    mount_drain.reset();
    // BE-Q6, once the mount has made resident everything that stays.
    if (Status s = expeditor->store_->ApplyMountFloor(); !s.ok()) return s;

    // **The write fetch's image, on from here** (DB-R2, `device_page_store.hpp`):
    // redo, undo, the assertion fold and the completion checkpoint ran with
    // it off, and every page they faulted or copied owes its image to the
    // first write fetch after this. Before any peer and any listener.
    if (Status s = catalog::RegisterUnloggedClasses(*expeditor->store_); !s.ok()) return s;
    expeditor->store_->EnableFetchImages(true);

    // **DROP TABLE page reclamation, collected** (BF-R8): after the
    // completion checkpoint, which is what moves `D` past this mount's scan
    // at `cores = 1`, and before any listener binds. Executed on core 0's
    // system tick, never here, so a mount does not grow by what was dropped.
    expeditor->reclaimer_.emplace(expeditor->database_->catalog, *expeditor->store_,
                                  expeditor->reclaim_counters_, &*expeditor->logger_);
    // A reclaimed relation's statistics rows go with its pages (FE-S3,
    // FE-Q2 (a)): on core 0's tick, where the step runs, never a statement's.
    expeditor->reclaimer_->SetPendingLeaves([queue = &expeditor->retire_queue_](catalog::Oid oid) {
        return queue->ClaimPagesOf(oid);
    });
    expeditor->reclaimer_->SetOnRelationReclaimed([raw = expeditor.get()](catalog::Oid oid) {
        if (raw->access_stats_) raw->access_stats_->ForgetRelation(oid);  // takes no latch
        return stats::StatementStats::ForgetRelation(oid);
    });
    // **BF-R4's gate for a tombstone this mount finds pending is where the
    // recovery scan ended**: every record that names such a tombstone's
    // pages lies below it, so once the durable redo start reaches it no
    // mount can replay one. Not the append point after undo - a
    // compensation's recLSN holds the completion checkpoint's redo start
    // below that, and no compensation names a dropped relation's page.
    // **A create this mount's undo retired is gated on that append point**
    // (DV-S2): a loser's own rows were compensated on its relation's pages.
    if (Status s = expeditor->reclaimer_->CollectAtMount(expeditor->recovery_.scan_end,
                                                         expeditor->recovery_.undone_creates,
                                                         expeditor->recovery_.undo_end);
        !s.ok()) {
        return s;
    }
    // **The volume census, where a boot key asks** (DV-S1, DV-Q3 (a)): here
    // the volume is quiescent - recovered, renewed, no peer and no listener
    // (DV-R2) - and no reclaim job has run a step, so a page one owes is
    // marked through its root: a tombstone's from the catalog, a create
    // that did not stand from the reclaim's own queue. Its report is the
    // mount log line and `sys.volume_census`; it frees nothing.
    if (expeditor->config_.volume_census_at_mount) {
        std::vector<PageId> undo;
        expeditor->undo_log_->AppendOwnedPages(undo);
        auto census = RunVolumeCensus(*expeditor->store_, expeditor->database_->catalog,
                                      *expeditor->reclaimer_,
                                      expeditor->device_->page_capacity(), undo);
        // A report, never a reason to refuse the mount (DV-Q3): a census
        // that could not name its roots is logged and leaves the view empty.
        if (census.ok()) {
            expeditor->logger_->Info("census", DescribeVolumeCensus(census.value()));
            expeditor->mount_census_.emplace(std::move(census.value()));
        } else {
            expeditor->logger_->Warn("census", "not taken: " + census.status().message());
        }
    }
    // **Every heap is queued for its slot release once** (DN-R2): the queue
    // and the free-slot hints are memory only, so the slots a crash loser's
    // undo retired, and those the last run freed, are found again by a
    // release - core 0's system tick drives it after the listener opens.
    if (auto tables = expeditor->database_->catalog.ListTables(); tables.ok()) {
        for (const catalog::SysObjectRow& object : tables.value()) {
            auto access = expeditor->database_->catalog.InitTableAccess(object.oid);
            if (access.ok() && access.value()->heap()) {
                expeditor->heap_space_.NoteDead(object.oid);
            }
        }
    }
    // Reclaim within the run (BF-R9): every core publishes its statement
    // epoch, and a committed drop is queued from whichever core committed it.
    expeditor->statement_epochs_.emplace(expeditor->config_.cores);
    expeditor->WireInstanceServices(*expeditor->dispatcher_);
    // DW-R3: with the key off no driver exists, and `Start` submits no tick.
    if (expeditor->config_.index_purge_driver) expeditor->dispatcher_->EnableIndexPurgeDriver();
    // BTREE-AB-001 F3: the dispatcher whose tick drives the retire.
    expeditor->dispatcher_->SetUnlinkEmptiedLeaves(expeditor->config_.unlink_emptied_leaves);
    expeditor->dispatcher_->SetUnitStamps(&*expeditor->unit_stamps_);

    // PHY01's collector, wired to both feeders: every core's dispatcher
    // notes S1/S2 per successful SELECT, the one Cabin store forwards S3
    // from its counting sites - each into its own core's part, which the
    // controller's tick folds (DL-S1). One construction site, the config's
    // clock and half-life bound once. **Built only where its consumer can
    // run** (`rules.md` §3a): with no Cabin store (`cabins = off`) or no
    // cadence (`cabin_optimizer_snapshot_interval_ms = 0`) nothing ever
    // folds a note, so there is no collector and no core is handed one.
    expeditor->cabin_optimizer_on_.store(expeditor->config_.cabin_optimizer);
    expeditor->join_order_.store(expeditor->config_.join_order);
    expeditor->column_statistics_.set_update(expeditor->config_.statistics_update);
    if (expeditor->cabin_store_ && expeditor->config_.cabin_optimizer_snapshot_interval_ms > 0) {
        expeditor->optimizer_signals_.emplace(&expeditor->clock_,
                                              expeditor->config_.decay_half_life_ns,
                                              expeditor->config_.cores);
        // **Nothing is noted while the controller's own switch is off**:
        // every note asks it first.
        expeditor->optimizer_signals_->set_gate(&expeditor->cabin_optimizer_on_);
    }
    expeditor->plan_stats_.emplace(expeditor->config_.cores);
    expeditor->access_stats_.emplace(expeditor->config_.access_stats_bytes_per_core);
    // CY-S1: the priors and managed objects the mount took, published
    // before any statement compiles, so the run's first planned compile is
    // not blind.
    expeditor->plan_stats_->LoadStatistics(carried_statistics);
    if (!expeditor->column_statistics_.Load(carried_statistics) &&
        expeditor->logger_->enabled(LogLevel::kWarn)) {
        expeditor->logger_->Warn("plan_stats",
                                 "the column statistics of the last shutdown did not read whole, "
                                 "and none is kept");
    }
    // The planner's snapshot carries the columns' versions from here on, the
    // kept ones before any statement compiles (PLAN-AE-002-S3).
    expeditor->plan_stats_->set_columns(&expeditor->column_statistics_);
    if (expeditor->column_statistics_.published_moves() != 0) {
        expeditor->plan_stats_->RepublishManaged();
    }
    // PHY04: the decision core and its executor, only where a Cabin can
    // exist at all. The cadence task registers in Serve() beside the
    // checkpointer's.
    if (expeditor->cabin_store_) {
        expeditor->cabin_controller_.emplace(expeditor->config_.CabinOptimizerSettings());
        expeditor->cabin_executor_.emplace(
            expeditor->database_->catalog, *expeditor->store_, *expeditor->cabin_store_,
            *expeditor->cabin_controller_, &*expeditor->txn_manager_);
        expeditor->cabin_executor_->set_plans(&expeditor->admin_plans_);
        // The views' first copy, before any core can read one: an empty
        // controller and its budget. No reader exists yet, so the try holds.
        (void)expeditor->cabin_view_board_.Publish(exec::BuildCabinOptimizerView(
            &*expeditor->cabin_controller_, &*expeditor->cabin_executor_,
            expeditor->optimizer_signals_ ? &*expeditor->optimizer_signals_ : nullptr));
        if (expeditor->optimizer_signals_) {
            expeditor->cabin_store_->set_signals(&*expeditor->optimizer_signals_);
        }
    }
    // One surface for every core (AT-S8): core 0's dispatcher here, every
    // peer's at `Start`.
    expeditor->dispatcher_->set_optimizer_surface(expeditor->Optimizer());
    expeditor->logger_->Info("expeditor",
                             std::string("INSERT durability ") +
                                 wal::DurabilityClassName(expeditor->config_.durability) +
                                 ", isolation " +
                                 txn::IsolationLevelName(expeditor->config_.isolation));

    // The target and the anchor already exist - the completion checkpoint
    // above built them, and re-emplacing here would hand the cadence a fresh
    // anchor whose publish count starts at zero, hiding the mount's own.
    expeditor->checkpointer_.emplace(
        *expeditor->wal_, *expeditor->checkpoint_target_, *expeditor->txn_manager_,
        *expeditor->checkpoint_anchor_,
        expeditor->config_.CadenceCheckpointer());
    // AS6a's snapshot source (RC07): every cadence checkpoint from here on writes
    // each live cabin's group headers, which is what the *next* mount folds onto.
    // The registry is the source because it owns the directories.
    expeditor->checkpointer_->SetAssertionSource(&expeditor->dispatcher_->assertions());
    // WAL-AI-001: the cores' bound, asked only while no assertion is declared,
    // and core 0's log word, stored at each of its transactions' ends.
    expeditor->checkpointer_->SetAssertionPresence(&expeditor->dispatcher_->assertions());
    expeditor->txn_manager_->SetLogFloor(expeditor->checkpoint_anchor_->TxnFloorSlot(0));
    expeditor->checkpointer_->SetLogger(&*expeditor->logger_);
    // BTREE-AB-001 Q6 (a): every core's begin records list the unlinked
    // leaves not yet freed, which the next mount frees (the peers' through
    // `CoreRuntime::Config::pending_leaves`).
    expeditor->checkpointer_->SetPendingLeavesSource(expeditor->PendingLeavesSource());

    if (Status s = expeditor->Sync(); !s.ok()) return s;
    // The archive starts once the mount is whole (BR-S4): from the live
    // log's first segment, every sealed one in order.
    if (expeditor->archiver_) expeditor->archiver_->Start();

    expeditor->logger_->Info("expeditor",
                             "database ready: " +
                                 std::to_string(expeditor->store_->allocated_pages()) +
                                 " pages, superblock version " +
                                 std::to_string(expeditor->database_->superblock.version()));
    return expeditor;
}

Status Expeditor::OpenLog() {
    const std::string path = config_.LogPath();
    if (path.empty()) {
        // No file configured. A Logger over a null sink still satisfies
        // every call site, so nothing downstream has to know.
        logger_.emplace(nullptr, wall_clock_, config_.log_level);
        return Status::OK();
    }

    auto sink = FileLogSink::Open(path);
    if (!sink.ok()) return sink.status();
    log_sink_ = std::move(sink.value());
    logger_.emplace(log_sink_.get(), wall_clock_, config_.log_level);
    return Status::OK();
}

Status Expeditor::EncodeSuperBlock() {
    // The encode under the superblock latch and the sync outside it
    // (`superblock_latch_`): a peer's checkpoint anchor and a peer's carve
    // mutate the same object from their own cores.
    LatchGuard hold(&superblock_latch_);
    auto page = store_->Get(kSuperBlockPageId);
    if (!page.ok()) return page.status();
    database_->superblock.Encode(page.value().bytes());
    return Status::OK();
}

Status Expeditor::PersistSuperBlock() {
    if (Status s = EncodeSuperBlock(); !s.ok()) return s;
    return Sync();
}

Status Expeditor::PersistTrxIdCeiling() {
    if (Status s = EncodeSuperBlock(); !s.ok()) return s;
    return store_->PersistPage(kSuperBlockPageId);
}

StatusOr<std::uint64_t> Expeditor::StageTrxIdCeiling() {
    if (Status s = EncodeSuperBlock(); !s.ok()) return s;
    const PageId page[] = {kSuperBlockPageId};
    // Page 0 is unlogged: its writeback waits on no log record. A claim on
    // it - another writeback in flight - is waited out as `PersistPage`'s is.
    if (auto wrote = store_->WriteBackPages(page, nullptr); !wrote.ok()) return wrote.status();
    return store_->data_sync().Request();
}

txn::StagedCeilingPersist Expeditor::StagedTrxIdCeiling() {
    return {[this] { return StageTrxIdCeiling(); },
            [this](std::uint64_t t) { return store_->data_sync().Done(t); },
            [this](std::uint64_t t) { return store_->data_sync().Result(t); }};
}

OptimizerSurface Expeditor::Optimizer() {
    OptimizerSurface surface;
    surface.signals = optimizer_signals_ ? &*optimizer_signals_ : nullptr;
    surface.plan_stats = &*plan_stats_;
    surface.join_order = &join_order_;
    surface.captured_plans = &captured_plans_;
    surface.admin_plans = &admin_plans_;
    surface.templates = &templates_;
    surface.plan_advices = &plan_advices_;
    surface.index_stats = &index_stats_;
    surface.access_stats = &*access_stats_;
    surface.column_statistics = &column_statistics_;
    surface.warm_counters = &warm_counters_;
    surface.cabin_optimizer_on = &cabin_optimizer_on_;
    if (cabin_controller_) surface.view_board = &cabin_view_board_;
    return surface;
}

Status Expeditor::ReclaimStep() {
    // `D` is the anchor's durable redo start, 0 until the completion
    // checkpoint publishes - the safe direction (BF-R4).
    //
    // **And no lower than an open backup's start** (BR, census H3): a page
    // freed without a record during the window would be named by a record
    // the restore replays, with its bit clear in the copy.
    return reclaimer_->Step(backup_->ReclaimBound(checkpoint_anchor_->durable_redo_start()),
                            &*statement_epochs_, wal_ != nullptr ? wal_->appended_lsn() : 0);
}

std::function<std::vector<wal::CheckpointPendingLeaf>()> Expeditor::PendingLeavesSource() {
    // The queue's list is read under its mutex, from whichever core checkpoints.
    return [queue = &retire_queue_] {
        std::vector<wal::CheckpointPendingLeaf> out;
        for (const exec::RetireQueue::PendingLeaf& leaf : queue->PendingLeaves()) {
            out.push_back(wal::CheckpointPendingLeaf{leaf.page, leaf.unlink_lsn});
        }
        return out;
    };
}

StatusOr<exec::LeafFrees> Expeditor::FreeUnlinkedLeavesStep() {
    return exec::FreePendingLeaves(*store_, retire_queue_, &*unit_stamps_,
                                   backup_->ReclaimBound(checkpoint_anchor_->durable_redo_start()),
                                   wal_.get());
}

Status Expeditor::Checkpoint() {
    // Under the instance's gate, as every peer's (AT-S8): a tick that finds
    // another core's checkpoint running skips.
    return checkpointer_->RunGated(&checkpoint_gate_, /*core_id=*/0);
}

namespace {

// Pins `thread` - core `core_id`'s reactor - to `cpu`. Best-effort by
// design: a container or a restricted cpuset can refuse, and a reactor that
// runs unpinned is slower rather than wrong - so this reports and continues
// instead of failing the server. The platform layer is allowed the syscall
// (rules.md #4).
void PinToCpu(pthread_t thread, std::uint32_t core_id, std::uint32_t cpu, Logger* log) {
    cpu_set_t set;
    CPU_ZERO(&set);
    CPU_SET(static_cast<int>(cpu), &set);
    const int rc = pthread_setaffinity_np(thread, sizeof(set), &set);
    if (rc != 0 && log != nullptr && log->enabled(LogLevel::kWarn)) {
        log->Warn("expeditor", "could not pin core " + std::to_string(core_id) + " to CPU " +
                                   std::to_string(cpu) + " (errno " + std::to_string(rc) +
                                   "); it will run unpinned");
    }
}

}  // namespace

void Expeditor::WriteRelationPriors() {
    if (!plan_stats_.has_value() || !database_.has_value()) return;
    std::vector<catalog::SysStatisticsRow> rows = plan_stats_->ExportStatistics();
    // The columns' objects beside them (PLAN-AE-002-S2), what a drop or an
    // `ALTER` took from under one left out.
    const std::vector<catalog::SysStatisticsRow> columns = column_statistics_.Export(
        [this](catalog::Oid oid) -> std::optional<std::vector<catalog::SysColumnRow>> {
            auto access = database_->catalog.InitTableAccess(oid);
            if (!access.ok()) return std::nullopt;
            return access.value()->schema.columns;
        });
    const std::size_t relations = rows.size();
    rows.insert(rows.end(), columns.begin(), columns.end());
    Status s = database_->catalog.WriteStatisticsAtShutdown(rows);
    if (!s.ok() && !columns.empty()) {
        // The columns' part can be megabytes: where it found no room, the
        // relations' rows are not lost with it. The write starts over on an
        // emptied chain.
        logger_->Error("plan_stats", "the column statistics were not written: " + s.message());
        rows.resize(relations);
        s = database_->catalog.WriteStatisticsAtShutdown(rows);
    }
    if (!s.ok()) {
        logger_->Error("plan_stats",
                       "the planner's statistics were not written, so the next mount plans blind "
                       "until it observes: " +
                           s.message());
    }
}

Status Expeditor::PersistCapturedPlans() {
    if (!database_.has_value()) return Status::InvalidArgument("plans: no database is mounted");
    const std::int64_t now_us = static_cast<std::int64_t>(wall_clock_.NowUnixSeconds()) * 1'000'000;
    const Status s = exec::PersistCapturedPlans(database_->catalog, *store_, wal_.get(),
                                                captured_plans_, now_us);
    if (!s.ok() && !plans_persist_failing_ && logger_->enabled(LogLevel::kWarn)) {
        logger_->Warn("plans", "captured plans were not all written to sys.plans; each step "
                               "tries again: " +
                                   s.message());
    }
    plans_persist_failing_ = !s.ok();
    return s;
}

void Expeditor::BroadcastShutdown() {
    // **AU-S3: a flag and a kick.** `Scheduler::stopped_` is atomic, so
    // `Stop()` crosses threads directly, and a flag has no queue to be full.
    // The ring's `kShutdown` message retired (AU-S3); its history is at cf889b63.
    for (const auto& core : cores_) {
        // Write, then kick (AR0-6-R1). The flag ends the loop; the kick ends
        // the block the loop is sitting in. A kick to a reactor which is not
        // yet asleep leaves its pending bit, and that reactor sees the flag on
        // its next turn without blocking (EN-S1).
        //
        // **The stop is unconditional and only the kick is gated**: the
        // flag ends the loop, the kick only saves latency, and a missing
        // table costs one idle block per peer (`waker_table.hpp`).
        core->scheduler().Stop();
        if (wakers_.has_value()) wakers_->Kick(core->core_id());
    }
}

// The running instance's state. **Every member is an `optional` because
// each is built by a step that can fail**, and the field order is the
// destruction order: reverse, so the peer threads go first (already
// joined), then the reactor, then the listeners, then the cancel registry,
// the credential store and TLS context, then the io backend. The
// destructor's body runs before any of them: it withdraws the dispatcher's
// view of the reactor and detaches the listeners.
struct Expeditor::ServeRuntime {
    std::optional<sched::EpollIoBackend> io_backend;
    // §10's registry, before the listeners so it outlives every session
    // registered in it (BA-S15).
    CancelRegistry cancels;
    std::optional<TcpServer> listener;
    std::optional<TcpServer> text_listener;
    std::optional<KwpLoadServer> kwp_listener;
    std::optional<sched::Scheduler> scheduler;
    // The dispatcher holding a view of `scheduler` (`set_scheduler`,
    // `SHOW META`'s group-accounting block), or null. Withdrawn by the
    // destructor below, before any member - the reactor it names included -
    // is destroyed.
    CommandDispatcher* scheduler_view_of = nullptr;
    std::vector<std::thread> workers;

    // **The listeners are declared *before* `scheduler`, so reverse-order
    // destruction runs `~TcpServer` - which calls `Detach()` - after the
    // reactor it is registered with is gone.** `RunUntilStopped`'s tail
    // detaches them by hand for that reason, but a failed `Start()`
    // (`DropOnFailure`) and an `Expeditor` started and never run
    // (`~Expeditor`) unwind this struct without the tail, so it detaches
    // here too. Idempotent, so the tail's explicit detach still stands.
    ~ServeRuntime() {
        if (scheduler_view_of != nullptr) scheduler_view_of->set_scheduler(nullptr);
        if (listener.has_value()) listener->Detach();
        if (text_listener.has_value()) text_listener->Detach();
        if (kwp_listener.has_value()) kwp_listener->Detach();
    }
};

// Out of line: `ServeRuntime` is defined here and nowhere else.
Expeditor::~Expeditor() {
    // **An instance that started and was never run still has peer threads
    // turning.** `~ServeRuntime` below would destroy a `std::vector<std::thread>`
    // whose threads are joinable, which is `std::terminate`.
    // `Start()`-then-look is the AM-S0(a) fixture's ordinary shape. Null
    // after `RunUntilStopped` and after a failed `Start`, both of which have
    // already unwound it.
    if (running_ != nullptr) StopStartedCores();
    // **The WAL writer has stopped kicking before its table goes** -
    // `wakers_`, or `one_core_wakers_` at one core (`wal_` is declared ahead
    // of both, so the table dies first and the writer, joined only in
    // `~WalManager`, would hold it dangling): only `Start` sets the
    // registry, after `running_`, and every exit from there - the tail,
    // `StopStartedCores` - cleared it before a reactor was destroyed.
    assert(wal_ == nullptr || !wal_->KicksDurableWaiters());
    // **The data-sync thread, before `wal_` goes** (BI-S4): the failure
    // handler `Start` installed dereferences it, and members die in reverse
    // order - `wal_` before `store_`, whose syncer would otherwise still be
    // running.
    StopDataSync();
    // **And the suspend audit `Start` installed on the calling thread**,
    // so an instance started and dropped without the tail does not leave
    // it behind. Idempotent after the tail's own withdrawal.
    exec::UninstallSuspendAudit();
}

Status Expeditor::Serve() {
    if (Status s = Start(); !s.ok()) return s;
    return RunUntilStopped();
}

void Expeditor::ArmOwedRelease(sched::Scheduler& scheduler, sched::MonoTimeNs after) {
    scheduler.SubmitAt(clock_.Now() + after, [this, &scheduler] { OwedReleaseTick(scheduler); });
}

// One step of `CommandDispatcher::StepOwedRelease` (`txn/owed_values.hpp`,
// `storage/varheap_reuse.hpp`, `heap-and-tuple.md` §3.4a to §3.4d), a timer of core
// 0's, its next by `txn::ReleaseCadence`. What the steps do not keep up with is a
// relation's growth. Where nothing is owed, or what is waits on an old reader, the
// step is a few uncontended latches every 10 ms.
void Expeditor::OwedReleaseTick(sched::Scheduler& scheduler) {
    constexpr std::uint32_t kValuesAStep = 4096;
    auto stepped = dispatcher_->StepOwedRelease(kValuesAStep);
    // Said once a failure, not once a tick: one that lasts keeps its values and
    // is met again at each.
    std::string message = stepped.ok() ? std::string() : stepped.status().message();
    if (!stepped.ok() && message != owed_release_failure_ && logger_->enabled(LogLevel::kWarn)) {
        logger_->Warn("varheap", "superseded value release or page set-back step failed: " + message);
    }
    owed_release_failure_ = std::move(message);

    const txn::OwedValues::Counters owed = owed_values_->counters();
    const varheap::PageReuse::Counters reuse = varheap_reuse_->counters();
    const std::uint64_t moved = owed.noted.values + owed.released.values + reuse.slots_noted +
                                reuse.noted + reuse.set_back;
    ArmOwedRelease(scheduler,
                   owed_release_cadence_.After(moved, stepped.ok() && stepped.value()));
}

Status Expeditor::Start() {
    if (running_ != nullptr) {
        return Status::InvalidArgument(
            "Expeditor::Start: this instance is already started; a second call would bind a "
            "bound port and spawn a second set of core threads");
    }
    // **Torn down on every failure below** by `DropOnFailure`, dismissed on
    // the one path that succeeds, where the caller takes the teardown. It
    // stops the peer threads first: some returns are *after* the workers
    // are spawned, and unwinding a joinable `std::thread` calls
    // `std::terminate`. `Start()` promises a failed start leaves nothing
    // running; `StopStartedCores` keeps it.
    // **The data file's sync thread** (BI-Q2 (a), `storage/data_syncer.hpp`):
    // one for the instance, before any reactor runs, so a checkpoint step and
    // the anchor publish park on it rather than wait in `fsync`. **A failed
    // sync stops the instance** (BI-Q3 (a)): the log is fail-stopped first,
    // so nothing acknowledged after this point claims durability, and the
    // process aborts, because frames this pool calls clean may hold bytes
    // the device has dropped and only a restart replays the log over them.
    store_->data_sync().SetFailureHandler([this](const Status& failure) {
        logger_->Error("pagestore", failure.message() +
                                        "; stopping the instance (the next mount recovers from "
                                        "the last durable anchor)");
        (void)wal_->stream()->FailStop(failure);
        std::abort();
    });
    // Each data-file sync is stamped on the log's span clock (GE-S1).
    store_->data_sync().SetSpanLog(&wal_->stream()->spans());
    store_->data_sync().SetBacklogMode(config_.checkpoint_backlog);
    store_->data_sync().Start();

    running_ = std::make_unique<ServeRuntime>();
    struct DropOnFailure {
        Expeditor* owner;
        ~DropOnFailure() {
            if (owner == nullptr) return;
            owner->StopStartedCores();
            owner->running_.reset();
            // **And the data-sync thread, started above this guard**, with
            // its handler: a refused `Start` returns its `Status` and leaves
            // no thread whose failed data-file sync would abort the process.
            owner->StopDataSync();
        }
    } drop_on_failure{this};
    ServeRuntime& live = *running_;

    // Short names for the `ServeRuntime` members used below.
    auto& io_backend = live.io_backend;
    auto& listener = live.listener;
    auto& text_listener = live.text_listener;
    auto& kwp_listener = live.kwp_listener;
    auto& workers = live.workers;

    {
        auto opened = sched::EpollIoBackend::Create();
        if (!opened.ok()) return opened.status();
        io_backend.emplace(std::move(opened.value()));
    }

    // The TLS context and the credential store, built before the port binds
    // so a bad certificate or users file refuses to serve
    // (`client_security.hpp`). Each connection's channel and gate share them.
    auto security = LoadClientSecurity({config_.tls, config_.tls_cert_file, config_.tls_key_file,
                                        config_.auth_scram, config_.users_file});
    if (!security.ok()) return security.status();
    if (config_.tls) {
        logger_->Info("server", "TLS on: every connection on port " +
                                    std::to_string(config_.port) +
                                    " must open with a TLS 1.3 handshake");
    }
    if (config_.auth_scram) {
        logger_->Info("server", "auth on: SCRAM-SHA-256, " +
                                    std::to_string(security.value().users) + " user(s) from " +
                                    config_.users_file);
    }

    // **Every core listens on the port** (AT-S8, AT-R12, D19's mark): a
    // session is accepted by whichever core the kernel picks and runs to
    // completion there. So above one core every socket - this one included,
    // and first - carries SO_REUSEPORT (tcp_server.hpp on why the first
    // binder matters). At `cores = 1` there is no second socket, and the
    // option would only lose the exclusive bind: a second process bound to
    // the same port would silently take half the connections into a
    // different database (the PW5 review's finding 6), so it is not set.
    // Above one core that exposure is the arrangement's price, and it is
    // stated in `manual/server/server.md`.
    //
    // **D19's fallback** (AT-S10c, AT-R12): where the platform refuses the
    // option, core 0 binds alone and hands each accepted connection to the
    // core it is placed on (`connection_handoff.hpp`), shared state and a
    // kick. `force_listener_handoff` takes this arm
    // on Linux, which never refuses.
    bool handoff = config_.cores > 1 && config_.force_listener_handoff;
    {
        auto opened = TcpServer::Listen(config_.port, /*reuse_port=*/config_.cores > 1 && !handoff,
                                        config_.listen_address);
        if (!opened.ok() && opened.status().code() == StatusCode::kUnsupported) {
            logger_->Warn("expeditor", "the port cannot be shared (" + opened.status().message() +
                                           "); core 0 accepts and hands connections off");
            handoff = true;
            opened = TcpServer::Listen(config_.port, /*reuse_port=*/false, config_.listen_address);
        }
        if (!opened.ok()) return opened.status();
        listener.emplace(std::move(opened.value()));
    }

    // **One setup for every listener on the port**, core 0's and each
    // peer's (`TcpServer::ClientSetup`). The TLS context and the credential
    // store are `ServeRuntime`'s, read-only after this point and outliving
    // every peer (`cores_` is cleared before `running_` is reset), so the
    // factories below are safe to call from any core.
    //
    // **The cut-over** (KW-D6, protocol-wp.md P13): the default port speaks
    // KWP/1. The newline protocol is not deleted - it is `debug_text_port`
    // below, off unless asked for.
    TcpServer::ClientSetup client_setup;
    client_setup.protocol = Protocol::kKwp;
    client_setup.durability = config_.durability;
    client_setup.keepalive_s = config_.tcp_keepalive_s;
    client_setup.txn_lifetime_ceiling_ns = config_.txn_lifetime_ceiling_ns;
    client_setup.statement_ceiling_ns = config_.statement_ceiling_ns;
    // **One cap for every listener on the port** (DJ-S1): each core's
    // listener is configured from this setup, so every one of them seats
    // its sessions in the instance's one count. Set here, before any
    // listener attaches, and never written again.
    connection_limits_.max_connections = config_.max_connections;
    connection_limits_.reserved_admin_connections = config_.ReservedAdminConnections();
    client_setup.limits = &connection_limits_;
    client_setup.idle_session_timeout_ns = config_.idle_session_timeout_ns;
    client_setup.channel = security.value().channel;
    client_setup.auth = security.value().gate;
#if KDS_WITH_TLS
    // **One identity source for every listener on the port.** A session id
    // minted from a per-listener counter is unique only within one core -
    // and the kernel decides which core a client lands on. The RNG SCRAM's
    // salts already come from (`server/scram.cpp`).
    //
    // Without OpenSSL there is no unguessable source in this build, and the
    // fallback counter is honest about it: with no source installed the
    // listener withholds `CANCEL` (BA-S15), because a cancel key is the
    // whole of a cancel's authorization (§10).
    client_setup.identity = [] {
        std::uint64_t v = 0;
        if (RAND_bytes(reinterpret_cast<unsigned char*>(&v), sizeof(v)) != 1) {
            return std::uint64_t{0};
        }
        return v;
    };
    client_setup.cancels = &live.cancels;
#endif
    listener.value().Configure(client_setup);

    // The newline text protocol's loopback debug surface (§12). A second
    // `TcpServer` over the same dispatcher, differing in its protocol -
    // which is the whole point of `set_protocol` rather than a second class.
    // `tcp_keepalive_s` governs it too: left unconfigured it would probe at
    // the compiled-in 60 s whatever the file said, `0` included.
    if (config_.debug_text_port != 0) {
        auto text = TcpServer::Listen(config_.debug_text_port);
        if (!text.ok()) return text.status();
        TcpServer::ClientSetup text_setup;
        text_setup.protocol = Protocol::kText;
        text_setup.keepalive_s = config_.tcp_keepalive_s;
        text_setup.txn_lifetime_ceiling_ns = config_.txn_lifetime_ceiling_ns;
        text_setup.statement_ceiling_ns = config_.statement_ceiling_ns;
        // The timeout closes an idle debug session too; the cap is the
        // default port's alone, so no limits are handed over (DJ-Q2).
        text_setup.idle_session_timeout_ns = config_.idle_session_timeout_ns;
        // The default port's gate, where there is one: empty without
        // credentials, and `Configure` then leaves the listener's own.
        text_setup.auth = client_setup.auth;
        text.value().Configure(text_setup);
        text_listener.emplace(std::move(text.value()));
    }

    // KWP v0's load endpoint (docs/inflight/in-progress/workplan-kwp-load.md KW1): a second
    // listener, existing only when asked for - kwp_port 0 means no socket
    // is opened at all, so the default instance's surface is unchanged.
    if (config_.kwp_port != 0) {
        auto kwp = KwpLoadServer::Listen(config_.kwp_port, config_.tcp_keepalive_s);
        if (!kwp.ok()) return kwp.status();
        kwp_listener.emplace(std::move(kwp.value()));
    }

    // The sampler's boot settings, before any scheduler (and its ring) exists.
    sched::SetAshEnabled(config_.ash_enabled);
    sched::SetAshCaptureArgHash(config_.ash_capture_arg_hash);
    (void)sched::SetAshIntervalMs(config_.ash_interval_ms);      // range-checked at parse
    (void)sched::SetAshRingBytes(config_.ash_ring_bytes_per_core);
    live.scheduler.emplace(clock_, io_backend.value());
    sched::Scheduler& scheduler = *live.scheduler;
    scheduler.SetLogger(&*logger_);
    // Core 0's ASH ring into `sys.ash`'s registry (CJ WE08): at `cores = 1`
    // no `AttachWakerTable` runs below, which is where every other core's is.
    scheduler.ash().set_core_id(0);
    if (optimizer_signals_) scheduler.ash().set_wait_sink(&*optimizer_signals_);
    // `SHOW META`'s group-accounting block on core 0 (sched.md §4), cleared
    // on every exit by `~ServeRuntime`.
    dispatcher_->set_scheduler(&scheduler);
    live.scheduler_view_of = &*dispatcher_;
    dispatcher_->set_connection_limits(&connection_limits_);

    // Core-local, and installed before any statement runs: from here on a
    // coroutine that suspends while holding a page span - or, since P4d-3,
    // a page pin - is detected rather than merely forbidden in prose
    // (exec/step_vm.hpp, sched/coro.hpp).
    exec::InstallSuspendAudit();

    // ---- DE: the disk queue, B-thread (`storage/thread_disk_queue.hpp`) --
    //
    // Built before any core can run a statement, so every dispatcher is
    // handed it before it dispatches. **At `cores = 1` it is what the
    // paragraph below no longer says nothing of** (DE-Q14): a read that
    // left the reactor has to end the reactor's idle block when it
    // completes, so core 0 registers in a wake table of one entry, and the
    // queue's threads are started.
    //
    // IO-AA-001-S3: under `disk_queue = ring`, B-ring in its place where the
    // kernel creates one queue a core and says it reads (Q3 (a)); a refusal
    // is said and B-thread is built (R4). The backend is chosen once, here.
    if (config_.disk_queue_ring) {
        auto ring = storage::RingDiskQueue::Create(*device_, config_.cores,
                                                   config_.disk_queue_ring_depth);
        if (ring.ok()) {
            ring_disk_queue_ = std::move(ring.value());
            logger_->Info("expeditor", "disk queue: ring backend, one queue a core, " +
                                           std::to_string(config_.disk_queue_ring_depth) +
                                           " slots each");
            if (Status s = AttachRing(scheduler, 0); !s.ok()) return s;
        } else {
            logger_->Info("expeditor", "disk queue: ring refused (" + ring.status().message() +
                                           "); falling back to the thread backend");
        }
    }
    if (ring_disk_queue_ == nullptr) {
        disk_queue_.emplace(*device_);
        logger_->Info("expeditor", "disk queue: thread backend, " +
                                       std::to_string(storage::ThreadDiskQueue::kPageReadThreads) +
                                       " threads");
    }
    warm_counters_.rate.Set(config_.warm_keys_per_second);
    dispatcher_->set_disk_queue(ActiveDiskQueue());
    store_->SetReadAhead(config_.read_ahead_pages);
    // Gate 1's word for core 0 (`sched/unit_stamps.hpp`), before any task is
    // submitted on it.
    scheduler.AttachUnitStamps(&*unit_stamps_, /*core=*/0);
    if (config_.cores == 1) {
        one_core_wakers_.emplace(1U);
        live.cancels.AttachWakers(&*one_core_wakers_, 1U);
        // No load word is published: no other core reads one (BL-R9).
        if (Status s = scheduler.AttachWakerTable(&*one_core_wakers_, /*core_id=*/0,
                                                  /*publish_load=*/false);
            !s.ok()) {
            return s;
        }
        if (disk_queue_.has_value()) {
            disk_queue_->Start(storage::ThreadDiskQueue::kPageReadThreads, &*one_core_wakers_);
        }
        // **FA-S4: and the WAL writer kicks core 0 through the same table**,
        // so a `group` commit's sync is the writer's here as it is above one
        // core: the drain asks for it and the parked committers are kicked
        // when it lands (`WalManager::DrainOnce`) - **while the device is
        // slow, and only then**: a hand-off costs a batch two thread
        // wake-ups, so the drain keeps the sync while it is fast
        // (`WalManager::SyncGroupInlineWhileFast`). A `strict` commit stays on
        // its statement's stack (`WalManager::KeepStrictCommitsInline` says
        // why), said first so that no moment has a kick and a deferral.
        // Quiesced as the multi-core registry is, at the same two exits
        // (`StopKicking`), each before a reactor or this table goes.
        wal_->KeepStrictCommitsInline();
        wal_->SetWakeRegistry(&*one_core_wakers_);
        wal_->SyncGroupInlineWhileFast();
    }

    // ---- The fan-out (workplan-crosscore.md P2) -------------------------
    //
    // At `cores = 1` none of this runs: no instance wake registry is built,
    // no reactor thread is spawned, and the reactor below is the same single
    // one that has always served. G2 asks for zero overhead on the
    // single-core path, and the cheapest way to mean it is to build nothing
    // - but for the disk queue and the writer's kick above.
    //
    // BL-S1: the cores whose load every core may read (`core_load.hpp`) -
    // none at one core, where nothing writes a load word (BL-R9).
    sched::CoreLoad::SetCores(config_.cores > 1 ? config_.cores : 0);
    // **A period with little log is not taken** (WAL-AG-001): the threshold
    // is `checkpoint_skip_log_percent` of the checkpoint threshold's bytes
    // (WAL-AH-001-Q5 (c)), set before any reactor can ask the gate; 0 takes
    // every period. **A run is asked for by the log accumulated**
    // (WAL-AH-001): at `checkpoint_wal_percent` of `max_wal_size_mb` since
    // the newest cadence publish, measured from here until the first one.
    // With no cadence there is no tick to ask, by clock or by volume (R3).
    checkpoint_gate_.SetIdleSkip(config_.checkpoint_skip_log_percent,
                                 config_.CheckpointWalBytes(), config_.checkpoint_interval_ns);
    if (config_.checkpoint_interval_ns > 0) {
        checkpoint_gate_.SetVolumeAsk(config_.CheckpointWalBytes(), wal_->appended_lsn());
    }
    if (config_.cores > 1) {
        // AU-S3: the waker table, registered into by every core including
        // this one - since AT-S10d the only cross-core path the instance
        // has (AR0-6-R1: write the shared state, then kick).
        wakers_.emplace(config_.cores);
        live.cancels.AttachWakers(&*wakers_, config_.cores);
        // DE: a finished page read wakes its asker's core through the same
        // table. Started here; a core is woken only once a statement of its
        // own has parked, which is after it registered.
        if (disk_queue_.has_value()) {
            disk_queue_->Start(storage::ThreadDiskQueue::kPageReadThreads, &*wakers_);
        }
        // BL-S3: every transaction is placed above one core, by the test's
        // placer or the instance's balancer, so the inboxes moves cross
        // through always exist here.
        placer_ = config_.transaction_placer != nullptr ? config_.transaction_placer
                                                        : &load_placer_;
        handoff_.emplace(config_.cores, &*wakers_);
        // AO-S5: and the lock table kicks through it - a decide's slot flip
        // on one core ends the block a waiter's reactor sits in on another
        // (AU-S2). The same registry a stop kicks through.
        locks_->SetWakeRegistry(&*wakers_);
        // BA-R1c: and a commit marker's lift kicks a core whose statement
        // parked until the snapshot ceiling covered its session's last commit.
        visibility_->SetWakeRegistry(&*wakers_);
        // BA-R4 part 1: and the writer kicks a core whose committer parked on
        // a durability point, so no drain spins its reactor polling for it.
        wal_->SetWakeRegistry(&*wakers_);

        // Arms core 0's wake path too (sched/waker.hpp): core 0 is a
        // destination like any other - a peer's STOP and a lock decide on
        // another core both kick it.
        if (Status s = scheduler.AttachWakerTable(&*wakers_, /*core_id=*/0); !s.ok()) {
            return s;
        }

        // **The receiving half of a peer's STOP** (AU-S3): the flag is
        // atomic, so the peer calls this hook directly and kicks core 0
        // awake. Serve's tail
        // then broadcasts shutdown to every peer and joins - the same
        // sequence a STOP on core 0's own listener has always produced.
        sched::Scheduler* core0_sched = &scheduler;
        sched::WakerTable* wakers = &*wakers_;
        // What a peer calls when a client says STOP on it: handed to every
        // peer below, so none of them needs to know about core 0's
        // scheduler or the waker table. Each peer keeps its own copy.
        const std::function<void()> instance_stop = [core0_sched, wakers, this] {
            logger_->Info("expeditor", "stop routed from a peer; the shutdown tail follows");
            // The peer's listener logged the `STOP` and its session at `warn`.
            stop_named_.store(true, std::memory_order_release);
            // Write, then kick (AR0-6-R1): the flag ends core 0's loop, the
            // kick ends the block it is sitting in.
            core0_sched->Stop();
            wakers->Kick(0);
        };

        // No anchor handler (AT-S8): a peer's checkpointer publishes into
        // `checkpoint_anchor_` itself, under `superblock_latch_`.
        // The extent carving and its recovery hint retired (AW-S1b); their
        // history is at cf889b63. `mount_recovery` raises the floor every
        // core allocates from.

        // **One pool for the instance** (AM-S2 step 3): the store's gate is
        // a `wal::WalDurability` - a property of the log, not of a core -
        // and every core's manager attaches to core 0's stream, so any
        // core's gate answers for all; `SuperBlock::Decode` refuses a volume
        // with more than one stream. The one pool was opened at the whole
        // `buffer_pool_frames` (`Open`, BE-R3); nothing divides it.

        // The gate admits one cadence run a period, the cores in turn
        // (BI-Q7 (a), DH-Q10 (a); `wal::CheckpointGate`), set before any
        // reactor can ask it.
        checkpoint_gate_.SetRotation(config_.checkpoint_interval_ns);
        for (std::uint32_t core_id = 1; core_id < config_.cores; ++core_id) {
            // A peer's config; it borrows the pool (AM-S2 step 3).
            CoreRuntime::Config core_config;
            core_config.core_id = core_id;
            core_config.checkpoint_interval_ns = config_.checkpoint_interval_ns;
            core_config.checkpoint_volume_check_ns = config_.CheckpointVolumeCheckNs();
            core_config.checkpointer = config_.CadenceCheckpointer();
            core_config.wal_drain_interval_ns = config_.wal_drain_interval_ns;
            core_config.inline_cell_width = database_->superblock.inline_cell_width();
            core_config.core_count = database_->superblock.core_count();
            core_config.durability = config_.durability;
            core_config.isolation = config_.isolation;
            core_config.budget = exec::Budget(config_.max_rows_touched);
            core_config.lock_wait_fault_net_ns = config_.lock_wait_fault_net_ns;
            // The statement limits core 0's dispatcher got in `Open` (AT-S8):
            // a session accepted here runs here, under the same config file.
            core_config.statement_limits = config_.Limits();
            core_config.optimizer = Optimizer();
            core_config.connection_limits = &connection_limits_;
            // The instance's switch, on every core: a peer records into its
            // own part of the instance's store (DA-R4).
            core_config.access_statistics = config_.access_statistics;
            // AK-S2: and the Cabin's (the store is the instance's since
            // AT-S7, handed over below).
            core_config.cabins = config_.cabins;
            core_config.waystone_recording = config_.waystone_recording;
            core_config.waystone_replay = config_.waystone_replay;
            core_config.cabin_limits = config_.CabinLimitsOf();
            // **This peer borrows the instance's pool** (AM-S2 step 3): a
            // frame table of its own over the same device is what sharing
            // replaces, so a page faulted on one core is served from the
            // frame another core loaded.
            core_config.shared_store = store_.get();
            // The instance's anchor: **slot 0, which is the only slot**
            // (AL-R3/AL-R4; AM-S4(d)). The fold puts every core's checkpoint
            // there and `SetWalAnchor` refuses any other.
            core_config.anchor = database_->superblock.wal_anchor(0);
            // The whole image, which is what a peer answers `SHOW META`
            // from and what every topology test on that core reads
            // (`core_runtime.hpp`'s `Config::superblock`).
            core_config.superblock = &database_->superblock;
            // The instance's log. Core 0's manager owns both and outlives
            // every peer, so these are borrowed rather than shared.
            // `CoreRuntime::Open` refuses a peer that arrives without them.
            core_config.shared_stream = wal_->stream();
            core_config.shared_writer = wal_->writer();
            // Borrowed on the same terms and for the same reason (AN-R1):
            // one stream is what makes these LSNs comparable across cores.
            core_config.visibility = &*visibility_;
            // And the instance's lock table (AO-S5), on the same terms: one
            // table is what lets this peer's decide wake a waiter on core 0
            // and core 0's wake one here.
            core_config.locks = locks_.get();
            // The instance's four words (CT6), on the same terms.
            core_config.instance_words = &instance_words_;
            // **The instance's Cabin store** (AT-S7): every peer observes
            // into core 0's and serves from it, which is what makes a set
            // a superset of every tuple key carrying its value when every core
            // writes and reads one relation.
            core_config.cabins_store = cabin_store_ ? &*cabin_store_ : nullptr;
            core_config.assertions = &*assertions_;
            // The instance's anchor and its run (AT-S8): this peer's
            // checkpointer publishes into core 0's `SuperBlockCheckpointAnchor`
            // directly and takes the one gate every checkpointer takes.
            core_config.checkpoint_anchor = &*checkpoint_anchor_;
            core_config.checkpoint_gate = &checkpoint_gate_;
            // The instance's transaction-id ceiling (AT-S10b): this peer's
            // sequence carves its window from the superblock core 0's does,
            // under the same latch, and persists through the same call.
            core_config.trx_id_ceiling = {&database_->superblock, &superblock_latch_,
                                          [this] { return PersistTrxIdCeiling(); },
                                          StagedTrxIdCeiling(), &trx_id_lead_};
            core_config.unit_stamps = &*unit_stamps_;
            core_config.owed_values = owed_values_.has_value() ? &*owed_values_ : nullptr;
            core_config.pending_leaves = PendingLeavesSource();

            auto core = CoreRuntime::Open(core_config, *device_, clock_, &*logger_);
            if (!core.ok()) return core.status();
            // AU-S3: into the waker table, so core 0 can stop this reactor
            // with a flag plus a kick, and every other kick can reach it.
            core.value()->set_instance_stop(instance_stop);
            if (Status s = core.value()->scheduler().AttachWakerTable(
                    &*wakers_, core.value()->core_id());
                !s.ok()) {
                return s;
            }
            // Every peer listens on the port with core 0's setup (AT-S8), or
            // runs what core 0 hands it where the port cannot be shared.
            if (Status s = handoff
                               ? core.value()->HostHandedConnections(*handoff_, client_setup)
                               : core.value()->ListenAndAttach(config_.port, client_setup,
                                                                config_.listen_address);
                !s.ok()) {
                return s;
            }
            // BL-S2: and takes the connections other cores move to it.
            if (Status s = core.value()->AcceptMoves(*handoff_, placer_); !s.ok()) return s;
            // IO-AA-001-S3: this core's queue, before its reactor turns.
            if (ring_disk_queue_ != nullptr) {
                if (Status s = AttachRing(core.value()->scheduler(), core.value()->core_id());
                    !s.ok()) {
                    return s;
                }
            }
            WireInstanceServices(core.value()->dispatcher());
            cores_.push_back(std::move(core.value()));
        }

        // Core 0's page-id lease service, step server, statement shipping,
        // 2PC, id-lease grants, access-batch receiver and page-handoff
        // publish hook retired (AW-S1b, AT-S6, AT-S7, AT-S10, AT-S10b);
        // their history is at cf889b63.

        // Spawned only after every core is built, so a failure above leaves
        // no thread to unwind.
        for (auto& core : cores_) {
            workers.emplace_back([&core] { core->Run(); });
            const std::uint32_t id = core->core_id();
            PinToCpu(workers.back().native_handle(), id,
                     config_.reactor_cpus.empty() ? id : config_.reactor_cpus[id], &*logger_);
        }
        logger_->Info("expeditor", "running " + std::to_string(config_.cores) +
                                       " cores; every statement runs on the core its session "
                                       "is on");
    }
    // Core 0 runs on this thread, and is pinned only when the map names its
    // CPU: unpinned is the default, kept for every caller that sets no map.
    if (!config_.reactor_cpus.empty()) {
        PinToCpu(pthread_self(), 0, config_.reactor_cpus[0], &*logger_);
    }
    // **A stop that named its reason at `warn`** (FN-Q2 (a)): the signal below
    // and a client's `STOP` on core 0's listeners both end in this - the flag
    // `RunUntilStopped` reads, then the stop an unset handler would make.
    sched::Scheduler* core0_sched_ptr = &scheduler;
    const std::function<void()> core0_stop = [this, core0_sched_ptr] {
        stop_named_.store(true, std::memory_order_release);
        core0_sched_ptr->Stop();
    };
    // **The stop signal, as an ordinary readable fd** (`server/stop_signal.hpp`).
    // Registered here rather than polled, so a `systemctl stop` or a Ctrl-C takes
    // the same path a client's `STOP` does: the scheduler stops, the workers
    // join, and the shutdown tail below runs its final sync and checkpoint.
    //
    // Absent for every in-process caller, which is what keeps a test from
    // inheriting signal behaviour it did not ask for.
    if (stop_signal_ != nullptr && stop_signal_->installed()) {
        StopSignal* stop = stop_signal_;
        Logger* log = &*logger_;
        if (Status s = scheduler.RegisterIoHandler(
                stop->fd(), sched::IoInterest::kReadable,
                [stop, log, core0_stop](const sched::IoEvent&) {
                    // Drained, or a level-triggered epoll reports the same
                    // delivery forever and the reactor spins instead of stopping.
                    const StopDelivery got = stop->Consume();
                    // At `warn` (FN-Q2 (a)): a server that stops leaves a line
                    // saying why at every level an operator runs it at, and
                    // the line names the sender, which is how a stop nobody
                    // asked for is traced.
                    log->Warn("expeditor",
                              "stopping on signal " + std::to_string(got.signo) + " from pid " +
                                  std::to_string(got.sender_pid) + " uid " +
                                  std::to_string(got.sender_uid) + " [" +
                                  DescribeSender(got.sender_pid) +
                                  "]; the shutdown sync and checkpoint follow");
                    core0_stop();
                });
            !s.ok()) {
            return s;
        }
    }

    // **A client's `STOP` on core 0**: the listener logged it at `warn` with
    // its session before calling this.
    if (text_listener.has_value()) text_listener->set_stop_handler(core0_stop);
    listener.value().set_stop_handler(core0_stop);
    if (text_listener.has_value()) {
        if (Status s = text_listener->Attach(scheduler, *dispatcher_, &*logger_); !s.ok()) {
            return s;
        }
    }
    if (handoff) listener.value().set_handoff(&*handoff_);
    if (Status s = listener.value().Attach(scheduler, *dispatcher_, &*logger_); !s.ok()) {
        return s;
    }
    // BL-S2: core 0 places transactions and takes the connections other
    // cores move to it.
    if (handoff_.has_value()) {
        listener.value().set_mover(&*handoff_, placer_);
        if (Status s = listener.value().Host(*handoff_, 0); !s.ok()) return s;
    }
    if (kwp_listener.has_value()) {
        if (Status s = kwp_listener->Attach(scheduler, *dispatcher_, &*logger_); !s.ok()) {
            return s;
        }
    }

    // The `system`-group cadence of wal.md section 11. **The callback only
    // submits** (BI-R1): the run is a task on this reactor, one step per
    // poll (`Checkpointer::SubmitRun`). A failed run is not fatal and does
    // not disarm the timer: the pages it did not flush stay dirty and the
    // next tick's task resumes it.
    if (config_.checkpoint_interval_ns > 0) {
        scheduler.SubmitEvery(config_.checkpoint_interval_ns, [this, &scheduler] {
            checkpointer_->SubmitRun(scheduler, &checkpoint_gate_, /*core_id=*/0);
        });
        // **The volume check** (WAL-AH-001-Q8 (a)): a tick that reads the
        // append point against the gate's threshold and submits the same
        // task when it is reached; nothing otherwise.
        scheduler.SubmitEvery(config_.CheckpointVolumeCheckNs(), [this, &scheduler] {
            checkpointer_->SubmitRunIfLogDue(scheduler, &checkpoint_gate_, /*core_id=*/0);
        });
        logger_->Info("expeditor",
                      "checkpoint cadence " +
                          std::to_string(config_.checkpoint_interval_ns / 1'000'000) +
                          "ms, or at " + std::to_string(config_.CheckpointWalBytes()) +
                          " bytes of log since the last (checkpoint_wal_percent " +
                          std::to_string(config_.checkpoint_wal_percent) +
                          " of max_wal_size_mb " + std::to_string(config_.max_wal_size_mb) + ")");
    } else {
        logger_->Warn("expeditor",
                      "checkpoint cadence disabled; durability is SYNC and shutdown only");
    }

    // PHY04's cadence: snapshot → Decide → Apply, PO8's switch read at
    // every boundary inside Tick. Registered only when the executor exists
    // and the interval is non-zero (0 = no cadence, the standing meaning);
    // with the boot switch off the tick is one predicate and a return.
    if (cabin_executor_ && config_.cabin_optimizer_snapshot_interval_ms > 0) {
        const sched::MonoTimeNs interval =
            config_.cabin_optimizer_snapshot_interval_ms * 1'000'000ULL;
        scheduler.SubmitEvery(interval, [this] {
            // **No latch across the tick** (DL-S3): the controller, the
            // executor and the collector's folded state are this callback's
            // alone, and a view on any core reads the copy published below.
            // The switch is the instance's, so a `SET` on a peer reaches it.
            // Whether this tick ran is the executor's tick count, not a read
            // of the switch beside it: a `SET` between such a read and
            // `Tick`'s own would leave a tick's changes unpublished.
            const std::uint64_t ticks_before = cabin_executor_->counters().ticks;
            Status ticked = cabin_executor_->Tick(*optimizer_signals_, [this] {
                return cabin_optimizer_on_.load(std::memory_order_relaxed);
            });
            if (!ticked.ok() && logger_->enabled(LogLevel::kWarn)) {
                logger_->Warn("expeditor", "cabin optimizer tick failed: " + ticked.message());
            }
            // What the views show, as this tick left it; a tick that was off
            // changed nothing. Tried, never waited for (DL-Q17): a publish
            // that met a view's copy of the pointer is owed to the next tick.
            if (cabin_executor_->counters().ticks != ticks_before || cabin_view_owed_) {
                cabin_view_owed_ = !cabin_view_board_.Publish(exec::BuildCabinOptimizerView(
                    &*cabin_controller_, &*cabin_executor_, &*optimizer_signals_));
            }
        });
        logger_->Info("expeditor",
                      "cabin optimizer cadence " +
                          std::to_string(config_.cabin_optimizer_snapshot_interval_ms) +
                          "ms, switch " + (config_.cabin_optimizer ? "on" : "off"));
    }

    // EVT03's background writeback and BE-R2's watermark loop. The loop
    // reclaims in bounded batches when the pool's free count falls below
    // budget / 16, draining the dirty queue between batches, so a fault
    // finds a free slot instead of paying for the reclaim itself. The drain
    // after it writes whatever the inline sweeps queued since the last
    // tick. Both run here because the tick holds no page latch, which
    // `WriteBack(kSkip)` needs (`device_page_store.hpp`). At `cores = 1` a
    // long statement holds the reactor and this does not run, which is why
    // the inline path is bounded on its own (BE-R2).
    constexpr sched::MonoTimeNs kWritebackIntervalNs = 50'000'000;  // 50 ms [PROPOSED]
    // **DROP TABLE page reclamation** (BF-R8, BF-Q16 (a)): one bounded step
    // per tick on core 0's `system` group, a predicate and a return when no
    // tombstone is owed. A failed step is logged and the next tick retries.
    constexpr sched::MonoTimeNs kReclaimIntervalNs = 50'000'000;  // 50 ms, the drain's
    scheduler.SubmitEvery(kReclaimIntervalNs, [this] {
        // Pending, not `jobs()`: a drop committed in the run waits in the
        // reclaimer's inbox until a step drains it.
        if (reclaim_counters_.pending.load(std::memory_order_relaxed) == 0) return;
        if (Status s = ReclaimStep(); !s.ok() && logger_->enabled(LogLevel::kWarn)) {
            logger_->Warn("reclaim", "reclaim step failed: " + s.message());
        }
    });

    // **The heap slot release** (DN-R2; DD-S4's driver, ruled into DN-S2 on
    // 2026-11-21): one bounded step per tick on core 0's `system` group, a
    // predicate and a return when no heap is queued - `analytic`'s slice of
    // pages or leaves, behind OLTP as `PURGE INDEX`'s slices are. Before it,
    // the Keystone entries of at most `HeapSpace::kDeadRunsATick` runs of
    // deleted keys.
    constexpr sched::MonoTimeNs kHeapReleaseIntervalNs = 50'000'000;  // 50 ms, the reclaim's
    scheduler.SubmitEvery(kHeapReleaseIntervalNs, [this] {
        auto purged = dispatcher_->PurgeDeadHeapKeys();
        if (!purged.ok() && logger_->enabled(LogLevel::kWarn)) {
            logger_->Warn("heap", "heap dead key purge failed: " + purged.status().message());
        }
        auto stepped = dispatcher_->StepHeapRelease(PagesPerSlice(Priority::kAnalytic));
        if (!stepped.ok() && logger_->enabled(LogLevel::kWarn)) {
            logger_->Warn("heap", "heap slot release step failed: " + stepped.status().message());
        }
    });

    // **The btree retire** (KEY-AA-001-S3; `exec/tombstone_retire.hpp`,
    // `heap-and-tuple.md` §4.1e): one bounded step per tick on core 0's
    // `system` group, a latch and a return when no `DELETE` noted a leaf -
    // `analytic`'s slice of leaves, behind OLTP as the heap release's are.
    scheduler.SubmitEvery(kHeapReleaseIntervalNs, [this] {
        auto stepped = dispatcher_->StepTombstoneRetire(PagesPerSlice(Priority::kAnalytic));
        if (!stepped.ok() && logger_->enabled(LogLevel::kWarn)) {
            logger_->Warn("retire", "tombstone retire step failed: " + stepped.status().message());
        }
        // **The grace and the free** (BTREE-AB-001 Q5 (a')): each unlinked
        // leaf whose gates pass goes back to the allocator, against the
        // reclaim's bound - the durable redo start, no higher than an open
        // backup's start, for a free writes no record (BF-R4, BR's H3).
        auto freed = FreeUnlinkedLeavesStep();
        if (!freed.ok() && logger_->enabled(LogLevel::kWarn)) {
            logger_->Warn("retire", "unlinked leaf free failed: " + freed.status().message());
        }
    });

    // **The superseded values' release, and the freed slots and emptied pages
    // offered again** (VHEAP-AA-001; `OwedReleaseTick`).
    if (owed_values_.has_value()) ArmOwedRelease(scheduler, txn::ReleaseCadence::kIdleNs);

    // **The unasked index purge** (DW; `exec/index_purge_driver.hpp`,
    // `index.md` §2.3), only where `index_purge_driver` built the driver:
    // the relations' write counts offered once a second, and one slice of
    // the queued relation's pass a tick - `analytic`'s leaves, as the heap
    // release's - a predicate and a return when none is owed.
    if (dispatcher_->index_purge_driver() != nullptr) {
        constexpr sched::MonoTimeNs kIndexPurgeOfferNs = 1'000'000'000;  // 1 s
        constexpr sched::MonoTimeNs kIndexPurgeStepNs = 50'000'000;      // 50 ms, the release's
        scheduler.SubmitEvery(kIndexPurgeOfferNs, [this] { dispatcher_->QueueIndexPurges(); });
        scheduler.SubmitEvery(kIndexPurgeStepNs, [this] {
            auto stepped = dispatcher_->StepIndexPurge(PagesPerSlice(Priority::kAnalytic));
            if (!stepped.ok() && logger_->enabled(LogLevel::kWarn)) {
                logger_->Warn("index_purge",
                              "index purge step failed: " + stepped.status().message());
            }
        });
    }

    // **The join planner's steward** (docs/spec/plan-stats.md PS4): one
    // bounded step a second on core 0's `system` group - merge the cores'
    // parts, fold, seed priors within a 16-page budget, publish on a change.
    constexpr sched::MonoTimeNs kPlanStatsTickNs = 1'000'000'000;  // 1 s
    scheduler.SubmitEvery(kPlanStatsTickNs, [this, &scheduler] {
        if (Status s = plan_stats_->StewardStep(database_->catalog, *store_,
                                                static_cast<std::uint64_t>(clock_.Now()));
            !s.ok() && logger_->enabled(LogLevel::kWarn)) {
            logger_->Warn("plan_stats", "steward step failed: " + s.message());
        }
        // The engine's own gathers of column statistics (PLAN-AE-002, R14)
        // ride this tick: one load under `statistics_update = manual`.
        dispatcher_->OfferColumnGather(scheduler);
    });
    // **Its early step for wanted priors** (PS4a, ER-S1): one relaxed
    // exchange a tick unless a planned run met a relation with no prior, so a
    // new shape is priced blind for about this long, not up to a second.
    constexpr sched::MonoTimeNs kPlanStatsWantTickNs = 10'000'000;  // 10 ms
    scheduler.SubmitEvery(kPlanStatsWantTickNs, [this] {
        if (Status s = plan_stats_->SeedWanted(database_->catalog, *store_,
                                               static_cast<std::uint64_t>(clock_.Now()));
            !s.ok() && logger_->enabled(LogLevel::kWarn)) {
            logger_->Warn("plan_stats", "wanted prior seed failed: " + s.message());
        }
    });

    // **The captured plans' persisting step** (CX-R8, `exec/plan_catalog.hpp`):
    // once a second on core 0's `system` group, a latch and a return when
    // nothing is queued. A capture is at most this long from its row, which
    // is the window a crash can lose (CX-Q14 (a)).
    constexpr sched::MonoTimeNs kPlanPersistTickNs = 1'000'000'000;  // 1 s
    scheduler.SubmitEvery(kPlanPersistTickNs, [this] { (void)PersistCapturedPlans(); });

    // An open backup with nothing running past `kAbandonNs` is ended (BR-S2).
    constexpr sched::MonoTimeNs kBackupTickNs = 1'000'000'000;  // 1 s
    scheduler.SubmitEvery(kBackupTickNs, [this] { backup_->ExpireIfAbandoned(); });

    // **The seal at an age** (HA-AA-001-S2, `wal/seal_age.hpp`), only where
    // `wal_seal_interval_s` asks for it: two atomics a tick, and a roll when
    // the segment is due.
    if (config_.wal_seal_interval_ns > 0 && archiver_) {
        constexpr sched::MonoTimeNs kSealAgeTickNs = 100'000'000;  // 100 ms
        seal_age_.emplace(config_.wal_seal_interval_ns, kSealAgeTickNs, wal::kDefaultSegmentSize,
                          wal_->appended_lsn(), clock_.Now());
        scheduler.SubmitEvery(kSealAgeTickNs, [this] {
            const wal::Lsn appended = wal_->appended_lsn();
            const wal::SealAge::Ask ask =
                seal_age_->Look(clock_.Now(), appended, visibility_->CommitCeiling());
            const std::uint64_t segment = seal_age_->segment();
            if (ask == wal::SealAge::Ask::kPrepare) wal_->stream()->PrepareNext(segment);
            // **Not ahead of the archive**: a segment waits its turn there,
            // so sealed behind a backlog it would arrive no sooner, and an
            // archive that is down would be owed 64 MiB an interval more.
            if (ask != wal::SealAge::Ask::kSeal || archiver_->next_segment() < segment) return;
            auto sealed = wal_->SealAndRoll(segment);
            if (sealed.ok() && sealed.value()) archiver_->NoteAgeSeal();
            // Once: a roll that failed has stopped the log for good.
            if (!sealed.ok() && !std::exchange(seal_failed_, true)) {
                logger_->Error("wal", "a segment due at wal_seal_interval_s was not sealed: " +
                                          sealed.status().message());
            }
        });
        logger_->Info("expeditor",
                      "a segment holding a commit is sealed for the archive at " +
                          std::to_string(config_.wal_seal_interval_ns / 1'000'000'000) + " s");
    }

    scheduler.SubmitEvery(kWritebackIntervalNs, [this] {
        // The delete-mark purge (BP-H11): a predicate and a return unless a
        // mark is pending and its settlement moved.
        dispatcher_->SweepSettledDeleteMarks();
        (void)store_->MaintainFreeReserve();
        auto drained = store_->DrainDirtyEvictionQueue();
        if (!drained.ok() && logger_->enabled(LogLevel::kWarn)) {
            logger_->Warn("expeditor", "writeback drain failed: " + drained.status().message());
        }
        // Core 0's half of AN-R13, riding this tick rather than taking one
        // of its own - the same `system`-group economy a peer's drain tick
        // makes. A burn is a synchronous carve on every core since AT-S10b.
        // It is a real case on core 0 rather than a symmetry: core 0 carves
        // first, so its block is the lowest in the instance, and an
        // instance whose sessions all land on peers has core 0 idle and
        // pinning from the first commit.
        if (txn_manager_.has_value()) {
            (void)txn_manager_->MaybeBurnIdleBlock();
            // And the early carve (BA-S13), on the same tick: nothing here,
            // where the sequence cuts from the lead maintained below.
            txn_manager_->CarveAheadIfLow();
        }
        // **FA-S4: the instance's durable lead of transaction ids is kept
        // ahead here**, for every core: the persisted ceiling raised before
        // the windows cut from it run low, its sync on the data-sync thread.
        // A failed one is the next tick's to ask again; a core that finds no
        // room meanwhile persists for itself.
        if (trx_ids_.has_value()) {
            const Status raised = trx_ids_->MaintainLead(kWritebackIntervalNs);
            // Once a failure, not once a tick: a data-file sync that failed
            // has stopped the instance, and a log that is stopped refuses
            // every tick after it.
            if (!raised.ok() && !trx_id_lead_warned_ && logger_->enabled(LogLevel::kWarn)) {
                logger_->Warn("expeditor", "transaction-id lead not raised: " + raised.message());
            }
            trx_id_lead_warned_ = !raised.ok();
        }
    });

    // The other `system`-group task of wal.md section 6-2/6-3. It is what
    // bounds a kRelaxed commit's loss window and what resolves a kGroup
    // batch no committer is waiting on; a tick with nothing staged does no
    // I/O, so the interval is chosen for the loss window, not for cost.
    auto drain = [this]() -> bool {
        // The bool is the post-task hook's answer to the idle policy: a
        // tick with a commit staged did work a parked statement is waiting
        // on (Scheduler::SetPostTaskHook). Read before the drain clears it.
        // Not once the writer kicks a parked committer (BA-R4 part 1,
        // `WalManager::StagedCommitIsWork`).
        // Or once the drain made the batch's sync itself (a one-core
        // instance beside a fast device, FA-S4). The rule is the manager's
        // (`WalManager::DrainForIdlePolicy`).
        Status drained;
        const bool work = wal_->DrainForIdlePolicy(&drained);
        if (!drained.ok()) {
            // Same shape as the checkpoint timer: no caller to return
            // to, so the log is the only place this becomes visible.
            logger_->Error("wal", "drain failed: " + drained.message());
        }
        return work;
    };

    // **The group committer.** Once per reactor iteration, after every
    // runnable statement has staged whatever it is going to stage, so one
    // device sync covers all of them. A committing statement parks instead
    // of syncing on its own stack (command_dispatcher.hpp's `pending_lsn`),
    // and this is what it parks *for*: without it the parked statement has
    // nothing to wake it until the timer below fires, and with the timer
    // alone every commit would pay that interval.
    scheduler.SetPostTaskHook(drain);

    if (config_.wal_drain_interval_ns > 0) {
        // The column gather's tick rides it on every core (PLAN-AE-002): one
        // load where the core has none.
        scheduler.SubmitEvery(config_.wal_drain_interval_ns, [this, drain, &scheduler] {
            (void)drain();
            dispatcher_->TickColumnGather(scheduler);
        });
        column_statistics_.set_driven(true);
    } else {
        logger_->Warn("wal", "drain cadence disabled; relaxed commits stay unsynced "
                             "until checkpoint or shutdown, and no column statistic is "
                             "gathered");
    }

    logger_->Info("expeditor", "listening on " + config_.listen_address + ":" +
                                   std::to_string(config_.port));
    // The instance is assembled and running: peers on their threads, ports
    // bound, and this thread has not yet entered core 0's reactor. That is
    // the seam `RunUntilStopped()` picks up, and the moment AM-S0(a)'s cell
    // looks at.
    drop_on_failure.owner = nullptr;
    return Status::OK();
}

void Expeditor::StopDiskQueue() noexcept {
    if (disk_queue_.has_value()) disk_queue_->Stop();
    if (ring_disk_queue_ != nullptr) ring_disk_queue_->Stop();
}

Status Expeditor::AttachRing(sched::Scheduler& scheduler, std::uint32_t core) {
    storage::RingDiskQueue* ring = ring_disk_queue_.get();
    if (Status s = scheduler.RegisterIoHandler(
            ring->descriptor(core), sched::IoInterest::kReadable,
            [ring, core](const sched::IoEvent&) { (void)ring->Drain(core); });
        !s.ok()) {
        return s;
    }
    scheduler.SetSubmitHook([ring, core] { return ring->SubmitPending(core); });
    return Status::OK();
}

void Expeditor::WireInstanceServices(CommandDispatcher& dispatcher) {
    // Null for core 0's own wiring, which runs at the mount, before `Start`
    // builds the disk queue and hands it over itself.
    dispatcher.set_disk_queue(ActiveDiskQueue());
    dispatcher.SetReclaimCounters(&reclaim_counters_);
    dispatcher.set_backup(&*backup_);
    dispatcher.set_archiver(archiver());
    dispatcher.SetStatementEpochs(&*statement_epochs_);
    dispatcher.SetReclaimQueue(&*reclaimer_);
    dispatcher.SetHeapSpace(&heap_space_);
    dispatcher.SetRetireQueue(&retire_queue_);
    dispatcher.SetMountCensus(mount_census_.has_value() ? &*mount_census_ : nullptr);
    dispatcher.SetCheckpointGate(&checkpoint_gate_);
    // DW-R3: an instance with no driver counts nothing for one.
    dispatcher.CountKeyUpdates(config_.index_purge_driver);
    dispatcher.SetCallYieldsToDurableCommit(config_.call_yields_to_durable_commit);
}

void Expeditor::StopDataSync() {
    if (store_ == nullptr) return;
    store_->data_sync().Stop();
    store_->data_sync().SetSpanLog(nullptr);
    store_->data_sync().SetFailureHandler({});
}

void Expeditor::StopStartedCores() {
    // An empty `workers` is `cores = 1` and every failure before the spawn
    // loop; a non-empty one is strictly after `live.scheduler.emplace`, so
    // the dereference below is safe wherever it is reached. The two steps
    // are the shutdown tail's and in its order: since AU-S3 the broadcast is
    // a flag another thread writes plus a kick, so it does *not* need to
    // reach a reactor that is still turning - a peer already inside its idle
    // block leaves it, and one that has not reached the block yet sees the
    // flag on its next turn.
    if (running_ != nullptr && !running_->workers.empty()) {
        BroadcastShutdown();
        for (auto& worker : running_->workers) {
            if (worker.joinable()) worker.join();
        }
        running_->workers.clear();
    }
    // **The WAL writer stops kicking before the first runtime goes**, as at
    // the tail: it kicks from its own thread and outlives every reactor, so
    // a kick in flight would read the entry `~Scheduler` unregisters or wake
    // a `Waker` being destroyed (`WalManager::StopKicking`). Whether or not
    // a worker was spawned - `Start` sets the registry before the first.
    if (wal_ != nullptr) wal_->StopKicking();
    StopDiskQueue();  // DE: the other thread that wakes cores
    // **No final sync and no shutdown checkpoint here**, unlike the tail:
    // an instance that never entered core 0's reactor ran no client
    // statement, and the only thing a peer wrote is the completion
    // checkpoint its own mount published. `~CoreRuntime` is the disposal
    // that belongs to a core which served nothing.
    cores_.clear();
    // Before `running_`'s registry, as at the tail (BL-S2).
    handoff_.reset();
}

Status Expeditor::RunUntilStopped() {
    if (running_ == nullptr) {
        return Status::InvalidArgument(
            "Expeditor::RunUntilStopped: Start() has not run, so there is no reactor to run "
            "and nothing for the shutdown path to stop");
    }
    ServeRuntime& live = *running_;
    sched::Scheduler& scheduler = *live.scheduler;
    auto& listener = live.listener;
    auto& text_listener = live.text_listener;
    auto& kwp_listener = live.kwp_listener;
    auto& workers = live.workers;

    // I2 (CJ WE04): core 0's reactor is strict too, as every peer's is in
    // `CoreRuntime::Run` - a suspension outside every `WaitScope` aborts a
    // debug build. Set here, on the thread that runs the reactor, not in
    // `Start`: a test starts on its own thread and runs this on another.
    sched::BindWaitContext(0);
    sched::SetStrictWaitScopes(true);
    scheduler.Run();
    sched::SetStrictWaitScopes(false);
    exec::UninstallSuspendAudit();
    if (stop_named_.load(std::memory_order_acquire)) {
        logger_->Info("expeditor", "stopping");
    } else {
        // No signal and no client's `STOP` is behind this stop: something
        // stopped core 0's scheduler directly. An in-process caller does that
        // by design; in `kds_server` it is a path nobody has named.
        logger_->Warn("expeditor",
                      "stopping: core 0's reactor was stopped by no signal and no client's "
                      "STOP; the shutdown sync and checkpoint follow");
    }

    // Every peer is told to stop, then joined. A flag and a kick since
    // AU-S3: `Scheduler::stopped_` is atomic, so this thread writes it
    // directly and the kick only ends the idle block the peer is sitting in.
    BroadcastShutdown();
    for (auto& worker : workers) {
        if (worker.joinable()) worker.join();
    }
    // **The WAL writer stops kicking here, before anything below can destroy
    // a reactor** - `cores_.clear()` and `running_.reset()`, each a
    // `~Scheduler` that unregisters from `wakers_` - and it returns only
    // once no kick through the table is in flight (`WalManager::
    // StopKicking`). A peer's `Sync()` below waits on the writer's condition
    // variable and so can return while the writer still kicks; this is what
    // makes that harmless. Nothing past the join needs a kick: no reactor
    // turns, and every wait below blocks this thread or syncs inline.
    wal_->StopKicking();
    StopDiskQueue();  // DE: the other thread that wakes cores
    // After the join, so nothing is still appending to the stream being
    // synced.
    // A peer's listener teardown rolls back open
    // sessions and can append CLRs, so it must run *before* this core's
    // final sync - detach-then-sync, the order core 0's own teardown
    // above already has.
    for (auto& core : cores_) {
        core->CloseListener();
    }
    // **Every core's cadence run is abandoned before the first shutdown
    // checkpoint, core 0's included** (BI-R4): a parked run holds the
    // instance's gate, so any one left would make every shutdown checkpoint
    // skip; and each shutdown checkpoint must start from its own snapshot.
    checkpointer_->Abandon();
    for (auto& core : cores_) {
        core->AbandonCheckpoint();
    }
    for (auto& core : cores_) {
        if (Status s = core->Sync(); !s.ok()) {
            logger_->Error("expeditor", "core " + std::to_string(core->core_id()) +
                                            ": final log sync failed: " + s.message());
        }
        // **A peer's shutdown checkpoint** (PW3b, `core_runtime.hpp` carries
        // the contract). Sound here for the reason
        // `Sync()` above is - after the join this thread owns the peer, and
        // it has owned core 0 all along - and not fatal on the same terms as
        // core 0's own below.
        if (Status s = core->ShutdownCheckpoint(); !s.ok()) {
            logger_->Error("expeditor",
                           "core " + std::to_string(core->core_id()) +
                               ": the shutdown checkpoint failed, so its next mount will "
                               "replay from the previous anchor: " +
                               s.message());
        }
    }
    cores_.clear();

    // **Every listener is torn down before the scheduler leaves scope**,
    // because each holds fds registered with it and `~TcpServer` calls
    // `Detach()` - which would then unregister against a destroyed
    // `Scheduler`. The list has to grow with the listeners: the debug text
    // port and the v0 load endpoint are both declared *before* `scheduler`,
    // so reverse-order destruction runs their destructors after it, and
    // only an explicit detach here gets the ordering right.
    // **And it stays here even though `~ServeRuntime` now detaches too.**
    // The two are not the same act: this one runs *before* core 0's final
    // sync and checkpoint below, and detaching a listener closes live
    // sessions, which can roll back and append CLRs - the reason the block
    // above gives for `CloseListener()` preceding the peers' syncs. The
    // destructor's copy runs after the checkpoint and is the backstop for
    // the paths that never reach here.
    listener.value().Detach();
    if (text_listener.has_value()) text_listener->Detach();
    if (kwp_listener.has_value()) kwp_listener->Detach();

    // **A checkpoint on the way out, so the next mount does not re-read this
    // run's whole log** - RC08's mount checkpoint at the other end. It also
    // carries the assertion group snapshots, so enforcement resumes from
    // this record too.
    //
    // Not fatal if it fails, and it must not be: the data is already durable
    // through the syncs above, and refusing to exit over a slower *next* start
    // would trade a real shutdown for a bounded inconvenience. Reported and
    // continued, the cadence path's rule.
    //
    // **The relation priors go out with it** (CY-S1, `plan-stats.md` PS15):
    // here, with every core joined and every listener detached, and before
    // the sync that carries the pages out.
    WriteRelationPriors();
    // **And the captures still queued** (CX-S1a): a clean stop loses none.
    // Logged rows, so the sync below carries them; a step that fails stops
    // the loop, and those captures are made again in the next run.
    while (captured_plans_.pending() > 0 && PersistCapturedPlans().ok()) {
    }
    Status s = Sync();
    if (!s.ok()) {
        logger_->Error("expeditor", "final sync failed: " + s.message());
    } else {
        logger_->Info("expeditor", "stopped cleanly; " +
                                       std::to_string(store_->allocated_pages()) +
                                       " pages persisted");
    }

    // **The checkpoint goes after the sync, and the order is the whole point.**
    //
    // A checkpoint's redo start is `min(recLSN)` over the dirty table it
    // snapshots at BEGIN (wal.md §11-3) - so checkpointing *before* the final
    // sync publishes an anchor pointing at the oldest page still dirty, which on
    // a busy run is near the start of the log. Synced first, the dirty table
    // is empty, the redo start is the CHECKPOINT_BEGIN LSN itself, and the
    // next mount reads only this checkpoint's own two records.
    if (Status ckpt = Checkpoint(); !ckpt.ok()) {
        logger_->Error("expeditor",
                       "the shutdown checkpoint failed, so the next mount will replay from the "
                       "previous anchor: " +
                           ckpt.message());
    }
    // **`ServeRuntime` goes here**, in its declared destruction order.
    // Everything above has finished with it: the workers are joined, the
    // listeners detached, the last checkpoint written.
    //
    // **The inboxes before the registry** (BL-S2): a connection moved and
    // never taken unregisters its cancel entry as it is destroyed, and the
    // registry is `ServeRuntime`'s.
    handoff_.reset();
    running_.reset();
    return s;
}

}  // namespace kds::server
