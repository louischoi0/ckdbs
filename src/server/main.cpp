#include <charconv>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

#include "kds/base/fail_stop.hpp"
#include "kds/base/version.hpp"
#include "kds/ext/registry.hpp"
#include "kds/server/config_file.hpp"
#include "kds/server/backup_manifest.hpp"
#include "kds/server/expeditor.hpp"
#include "kds/server/restore.hpp"
#include "kds/server/standby.hpp"
#include "kds/server/standby_endpoint.hpp"
#include "kds/server/stop_signal.hpp"

// auth.hpp is OpenSSL-free and safe to include in every build; only the
// AddUser body below links against symbols KDS_WITH_TLS compiles.
#include "kds/server/auth.hpp"

#if KDS_WITH_TLS
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>

#include <sstream>
#endif

// Entrypoint of the DB master server process. Platform layer only: argv,
// the wall clock, and stdout. Everything else belongs to the Expeditor,
// which owns the subsystems (expeditor.hpp).
//
// Durability: dirty pages reach the data file on the checkpoint cadence
// (`checkpoint_interval_ms`), on SYNC, and at clean shutdown. A crash loses
// at most what changed since the last of those - the WAL (docs/spec/wal.md)
// closes the remainder of the gap once mutations are logged.
//
// Configuration precedence, applied in this order: built-in defaults, then
// the config file, then the command line. Later wins, which is the only
// ordering that lets an operator override a deployed file for one run.

namespace {

constexpr const char* kUsage =
    "usage: kds_server [<data_file>] [--config <path>] [--port <n>]\n"
    "                  [--debug-text-port <n>]\n"
    "                  [--log-file <name>] [--log-dir <dir>] [--log-level <level>]\n"
    "       kds_server --add-user <name> [--role readonly|readwrite|admin][+plan]\n"
    "                  [--users-file <path>] [--config <path>]\n"
    "       kds_server --restore-from <backup_dir> [--restore-data <file>]\n"
    "                  [--restore-archive <dir>] [--restore-target <lsn>|latest]\n"
    "                  [--restore-target-time <time>] [--restore-incremental <dir>]...\n"
    "                  [--restore-only] [<data_file>] [--config <path>] ...\n"
    "       kds_server --verify-backup <backup_dir>\n"
    "       kds_server --version\n"
    "\n"
    "  --config <path>   key = value settings file; see docs/spec/client-manual.md\n"
    "  --debug-text-port <n>\n"
    "                    open the newline debug surface on this port (off by\n"
    "                    default; the main port speaks KWP/1 - protocol.md 12)\n"
    "  <data_file>       positional, overrides data_file from the config\n"
    "  --add-user <name> provision a SCRAM-SHA-256 user into the users file\n"
    "                    (prompts for the password; the server does not run)\n"
    "  --restore-from <backup_dir>\n"
    "                    lay the backup out as the configured data_file and\n"
    "                    wal_dir (which must hold nothing), recover it past its\n"
    "                    stop, then serve - or exit, with --restore-only\n"
    "  --restore-data <file>   a snapshot backup's (path D) data file\n"
    "  --restore-archive <dir> the WAL archive a target past the stop reads\n"
    "  --restore-target <lsn>|latest\n"
    "                    replay past the stop to the first record at or past\n"
    "                    <lsn>, or through every archived segment\n"
    "  --restore-incremental <dir>\n"
    "                    an incremental backup laid over --restore-from's full\n"
    "                    one; name every member of the chain, oldest first\n"
    "  --restore-target-time <YYYY-MM-DDTHH:MM:SS[.ffffff]Z | unix seconds>\n"
    "                    replay past the stop to the last checkpoint mark at or\n"
    "                    before the time (UTC); the cadence is the resolution\n"
    "  --standby-from <backup_dir> --standby-archive <dir>\n"
    "                    lay the backup out as a standby (the configured data_file\n"
    "                    and wal_dir must hold nothing) and follow the primary's\n"
    "                    WAL archive. The port answers SHOW STANDBY, PROMOTE,\n"
    "                    STOP and PING alone; PROMOTE makes it an ordinary server.\n"
    "                    --restore-data and --restore-incremental apply as to\n"
    "                    --restore-from\n"
    "  --standby-archive <dir>\n"
    "                    follow again with a standby laid out before\n"
    "  --verify-backup <backup_dir>\n"
    "                    check a backup's manifest, every file it names, its log\n"
    "                    record by record to the stop, and every data page by its\n"
    "                    checksum (a snapshot's file outside it: --restore-data)\n"
    "\n"
    "Config keys: data_file, port, wal_dir, checkpoint_interval_ms,\n"
    "             tls, tls_cert_file, tls_key_file, auth, users_file,\n"
    "             log_dir, log_file, log_level, ... (see kds.conf.sample)\n";

std::uint64_t NowUnixSeconds() {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
}

#if KDS_WITH_TLS

// Reads a password from stdin, echo off when stdin is a terminal (a
// pipe is read as-is, which is what scripted provisioning uses).
std::string PromptPassword(const char* prompt) {
    std::cout << prompt << std::flush;
    // `echo_off` tracks *what was changed*, not "is a terminal": on an fd
    // that isatty() accepts but tcgetattr() fails on, `saved` is still the
    // zero-initialized struct, and writing that back sets the terminal to
    // no echo, no canonical mode and a zero baud rate - wrecking the very
    // thing the restore exists to protect.
    termios saved{};
    bool echo_off = false;
    if (::isatty(STDIN_FILENO) == 1 && ::tcgetattr(STDIN_FILENO, &saved) == 0) {
        termios noecho = saved;
        noecho.c_lflag &= ~static_cast<tcflag_t>(ECHO);
        echo_off = ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &noecho) == 0;
    }
    std::string password;
    std::getline(std::cin, password);
    if (echo_off) {
        ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved);
        std::cout << "\n";
    }
    return password;
}

// The provisioning mode: derive a verifier and append it to the users
// file. Runs instead of the server and never opens the data file - a
// users file is deployment state, not database state.
//
// The iteration count is fixed at scram::kDefaultIterations: the
// unknown-user mock always answers i=4096, so a verifier at any other count
// would be identifiable in one round trip - the enumeration oracle the mock
// exists to close (docs/spec/protocol.md §14).
int AddUser(const std::string& users_file, const std::string& username,
            kds::server::Grant grant) {
    const std::uint32_t iterations = kds::server::scram::kDefaultIterations;
    if (users_file.empty()) {
        std::cerr << "--add-user needs a users file: pass --users-file or set "
                     "users_file in the config\n";
        return EXIT_FAILURE;
    }
    if (username.empty() ||
        username.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                   "abcdefghijklmnopqrstuvwxyz0123456789_.-") !=
            std::string::npos) {
        // Restricting the charset here is what lets the SCRAM layer skip
        // SASLprep and the file format keep its one-space grammar.
        std::cerr << "username must be [A-Za-z0-9_.-]+, got '" << username << "'\n";
        return EXIT_FAILURE;
    }

    // Refuse a duplicate before prompting, not after. `creating` is
    // decided here, on the open, not later off a stream that has since
    // been read to its end.
    std::ifstream existing(users_file);
    const bool creating = !existing;
    // An editor may leave the last line unended; the new user is never glued
    // onto it.
    bool ends_mid_line = false;
    if (existing) {
        std::ostringstream buf;
        buf << existing.rdbuf();
        ends_mid_line = !buf.view().empty() && buf.view().back() != '\n';
        auto store = kds::server::FileCredentialStore::Parse(buf.str(), users_file);
        if (!store.ok()) {
            std::cerr << "users file: " << store.status().message() << "\n";
            return EXIT_FAILURE;
        }
        if (store.value().Has(username)) {
            std::cerr << "user '" << username << "' already exists in " << users_file
                      << " (changing a password or a role is delete-then-add for now)\n";
            return EXIT_FAILURE;
        }
    }

    std::string password = PromptPassword("password: ");
    if (password.empty()) {
        std::cerr << "empty password refused\n";
        return EXIT_FAILURE;
    }
    if (PromptPassword("repeat: ") != password) {
        std::cerr << "passwords do not match\n";
        return EXIT_FAILURE;
    }

    // scram::RandomSalt is the one producer of salts, and that is the
    // point: a real user's salt must be byte-for-byte indistinguishable
    // from the unknown-user mock's, or server-first's s= is a user list
    // readable without a password. On RNG failure it returns empty and
    // DeriveVerifier refuses the empty salt - fail closed, no check here.
    auto verifier = kds::server::scram::DeriveVerifier(
        password, kds::server::scram::RandomSalt(), iterations);
    if (!verifier.ok()) {
        std::cerr << "derivation failed: " << verifier.status().message() << "\n";
        return EXIT_FAILURE;
    }
    std::ofstream out(users_file, std::ios::app);
    // A file of credentials - verifiers, not passwords, but still the
    // material a thief would run PBKDF2 against - is nobody's business
    // but the server's. Only on creation: an operator who widened an
    // existing file's mode on purpose keeps their decision.
    if (creating) (void)::chmod(users_file.c_str(), 0600);
    if (ends_mid_line) out << "\n";
    out << username << " " << kds::server::GrantName(grant) << " " << verifier.value().Serialize()
        << "\n";
    // Closed here rather than at destruction: a stream flushed by its
    // destructor reports nothing, so a users file that failed on the way
    // out (a full or read-only filesystem) would print as provisioned.
    out.close();
    if (!out) {
        std::cerr << "cannot write " << users_file << ": " << std::strerror(errno) << "\n";
        return EXIT_FAILURE;
    }
    std::cout << "user '" << username << "' added to " << users_file << " as "
              << kds::server::GrantName(grant) << " (" << iterations << " PBKDF2 iterations)\n";
    return EXIT_SUCCESS;
}

#endif  // KDS_WITH_TLS

// What the argv asked for besides serving: provisioning mode.
struct CliMode {
    std::string add_user;  // empty = run the server
    // Least privilege when absent: admin is a word someone must type.
    // Unset rather than defaulted in place, so `--role` *without*
    // `--add-user` can be refused instead of silently ignored - a flag
    // accepted and not acted on is a lie about what the process did.
    std::optional<kds::server::Grant> role;
    // Restore (BR-S6, S7): lay a backup out, then recover and serve, or
    // recover and exit with `restore_only`.
    kds::server::RestoreRequest restore;
    bool restore_only = false;
    std::string verify_backup;
    std::string standby_from;  // empty: follow with a standby laid out before
    std::string standby_archive;
};

void PrintBanner(kds::server::Expeditor& db) {
    std::cout << "ckdbs on " << db.config().data_file << ": "
              << db.store().allocated_pages() << " pages, superblock version "
              << db.superblock().version() << "\n"
              << "logging to " << (db.config().LogPath().empty() ? "(disabled)"
                                                                 : db.config().LogPath())
              << " at level " << kds::LogLevelName(db.config().log_level) << "\n"
              // Flushed rather than left buffered: the caller blocks for the
              // life of the process, so a buffered banner would not appear
              // until shutdown - exactly when it is no longer useful.
              << "listening on " << db.config().listen_address << ":" << db.config().port
              << std::endl;
}

int ReportStop(kds::server::Expeditor& db, const kds::Status& s) {
    if (!s.ok()) {
        std::cerr << "server stopped: " << s.message() << "\n";
        return EXIT_FAILURE;
    }
    std::cout << "stopped; " << db.store().allocated_pages() << " pages persisted\n";
    return EXIT_SUCCESS;
}

// Lays a standby out where asked, and follows until a stop, or until a
// promotion, from which on this process is the server.
int RunStandby(const kds::server::Expeditor::Config& config, CliMode& mode) {
    const kds::server::RestoreRequest& restore = mode.restore;
    if (mode.standby_archive.empty() || !restore.backup_dir.empty() ||
        !restore.archive_dir.empty() || restore.target_lsn != 0 || restore.target_latest ||
        restore.target_time_us != 0 || mode.restore_only || !mode.add_user.empty() ||
        (mode.standby_from.empty() &&
         (!restore.data_file_from.empty() || !restore.incremental_dirs.empty()))) {
        std::cerr << "a standby takes --standby-archive, and to be laid out --standby-from with "
                     "--restore-data or --restore-incremental; no other mode applies to it\n"
                  << kUsage;
        return EXIT_FAILURE;
    }
    // Before any file is written, as for a server. The follower asks for it
    // between segments: one sent during the layout or the first replay is
    // answered when that ends.
    auto stop_signal = kds::server::StopSignal::Install();
    if (!stop_signal.ok()) {
        std::cerr << "startup failed: " << stop_signal.status().message() << "\n";
        return EXIT_FAILURE;
    }
    // What would keep the promoted server from opening is asked now, not when
    // the primary is gone.
    if (config.standby_promotable) {
        if (kds::Status s = kds::server::Expeditor::CheckMachine(config); !s.ok()) {
            std::cerr << "startup failed: " << s.message() << "\n";
            return EXIT_FAILURE;
        }
    }
    auto security = kds::server::LoadClientSecurity({config.tls, config.tls_cert_file,
                                                     config.tls_key_file, config.auth_scram,
                                                     config.users_file});
    auto control = kds::server::StandbyControl::Create(stop_signal.value().fd());
    if (!security.ok() || !control.ok()) {
        std::cerr << "startup failed: "
                  << (security.ok() ? control.status() : security.status()).message() << "\n";
        return EXIT_FAILURE;
    }
    auto endpoint = kds::server::StandbyEndpoint::Open(
        {config.port, config.listen_address, std::move(security.value()), config.tcp_keepalive_s,
         config.standby_promotable, mode.standby_archive,
         std::string("ckdbs standby ") + kds::kGitDescribe},
        *control.value());
    if (!endpoint.ok()) {
        std::cerr << "startup failed: " << endpoint.status().message() << "\n";
        return EXIT_FAILURE;
    }
    const kds::server::StandbyConfig standby{
        config.data_file, config.wal_dir.empty() ? config.data_file + ".wal" : config.wal_dir,
        mode.standby_archive, config.buffer_pool_frames};
    if (!mode.standby_from.empty()) {
        mode.restore.backup_dir = mode.standby_from;
        kds::server::RestoreLayout layout;
        if (kds::Status s = kds::server::LayOutStandby(mode.restore, standby, &layout); !s.ok()) {
            std::cerr << "standby not laid out: " << s.message() << "\n";
            return EXIT_FAILURE;
        }
        std::cout << "standby: backup " << layout.backup_id << " laid out, lsn "
                  << layout.start_lsn << " .. " << layout.stop_lsn << std::endl;
    }
    std::cout << "standby: answering on " << config.listen_address << ":" << config.port
              << std::endl;
    auto followed = kds::server::FollowArchive(
        standby, control.value().get(),
        [](const std::string& line) { std::cout << line << std::endl; });
    if (!followed.ok()) {
        std::cerr << "standby stopped: " << followed.status().message() << "\n";
        control.value()->Answer(followed.status());
        return EXIT_FAILURE;  // the endpoint answers and closes as it goes
    }
    if (!followed.value().promoted) {
        std::cout << "standby stopped; it resumes from its restart point\n";
        return EXIT_SUCCESS;
    }

    // The volume is an ordinary server's from here on, whatever happens below.
    // The one that asked is answered once clients can be served.
    endpoint.value()->StopAccepting();
    auto expeditor = kds::server::Expeditor::Open(config, NowUnixSeconds());
    kds::Status started = expeditor.status();
    if (started.ok()) {
        expeditor.value()->set_stop_signal(&stop_signal.value());
        started = expeditor.value()->Start();
    }
    if (!started.ok()) {
        started = started.WithMessage("the standby is promoted and its server did not start: " +
                                      started.message() +
                                      "; start kds_server on its data file as any other");
        std::cerr << started.message() << "\n";
        control.value()->Answer(started);
        return EXIT_FAILURE;
    }
    control.value()->Answer(followed.value());
    endpoint.value()->Close();
    PrintBanner(*expeditor.value());
    return ReportStop(*expeditor.value(), expeditor.value()->RunUntilStopped());
}

// A flag's number, whole: no sign, no text behind it, as the config file reads
// its own (`ConfigFile::GetUint`).
std::optional<std::uint64_t> WholeNumber(std::string_view text) {
    std::uint64_t n = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), n);
    if (ec != std::errc() || end != text.data() + text.size()) return std::nullopt;
    return n;
}

bool ParsePort(const char* flag, const char* text, std::uint16_t& port) {
    const std::optional<std::uint64_t> n = WholeNumber(text);
    if (!n.has_value() || *n == 0 || *n > 65535) {
        std::cerr << flag << " must be 1..65535, got '" << text << "'\n";
        return false;
    }
    port = static_cast<std::uint16_t>(*n);
    return true;
}

// Returns false and prints why on a bad argument list.
bool ParseArgs(int argc, char** argv, kds::server::Expeditor::Config& config, CliMode& mode) {
    // The file is applied before the flags, so a flag always wins over it
    // regardless of where --config appears in argv.
    std::string config_path;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--config") != 0) continue;
        if (i + 1 >= argc) {
            std::cerr << "missing value for --config\n";
            return false;
        }
        config_path = argv[++i];
    }
    if (!config_path.empty()) {
        auto file = kds::server::ConfigFile::Load(config_path);
        if (!file.ok()) {
            std::cerr << "config: " << file.status().message() << "\n";
            return false;
        }
        if (kds::Status s = config.ApplyFile(file.value()); !s.ok()) {
            std::cerr << "config: " << s.message() << "\n";
            return false;
        }
    }

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        auto next = [&](const char* what) -> const char* {
            if (i + 1 >= argc) {
                std::cerr << "missing value for " << what << "\n";
                return nullptr;
            }
            return argv[++i];
        };

        if (arg == "--config") {
            ++i;  // already consumed above
        } else if (arg == "--version") {
            // The build and the extension modules it links, each with its
            // supplier (FP-R10: trust is where the binary is built).
            std::cout << "kds_server " << kds::kGitDescribe << "\n";
            for (const kds::ext::LinkedExtension& module : kds::ext::LinkedExtensions()) {
                std::cout << "extension " << module.name << " " << module.version
                          << " supplier=\"" << module.supplier << "\""
                          << (module.valid() ? "" : " INVALID: " + module.problem) << "\n";
            }
            std::exit(EXIT_SUCCESS);
        } else if (arg == "--help" || arg == "-h") {
            std::cout << kUsage;
            std::exit(EXIT_SUCCESS);
        } else if (arg == "--port") {
            const char* v = next("--port");
            if (v == nullptr || !ParsePort("--port", v, config.port)) return false;
        } else if (arg == "--debug-text-port") {
            // The newline protocol's loopback debug surface
            // (docs/spec/protocol.md §12, KW-D6's cut-over). Off unless
            // asked for, and a flag as well as a config key because the
            // one thing it is most often needed for - `STOP`, which is
            // still a newline command - is wanted on a server somebody is
            // starting by hand.
            const char* v = next("--debug-text-port");
            if (v == nullptr || !ParsePort("--debug-text-port", v, config.debug_text_port)) return false;
        } else if (arg == "--log-file") {
            const char* v = next("--log-file");
            if (v == nullptr) return false;
            config.log_file = v;
        } else if (arg == "--log-dir") {
            const char* v = next("--log-dir");
            if (v == nullptr) return false;
            config.log_dir = v;
        } else if (arg == "--log-level") {
            const char* v = next("--log-level");
            if (v == nullptr) return false;
            auto level = kds::ParseLogLevel(v);
            if (!level.ok()) {
                std::cerr << level.status().message() << "\n";
                return false;
            }
            config.log_level = level.value();
        } else if (arg == "--add-user") {
            const char* v = next("--add-user");
            if (v == nullptr) return false;
            mode.add_user = v;
        } else if (arg == "--role") {
            const char* v = next("--role");
            if (v == nullptr) return false;
            auto role = kds::server::ParseGrant(v);
            if (!role.ok()) {
                std::cerr << role.status().message() << "\n";
                return false;
            }
            mode.role = role.value();
        } else if (arg == "--restore-from" || arg == "--restore-data" ||
                   arg == "--restore-archive" || arg == "--verify-backup" ||
                   arg == "--standby-from" || arg == "--standby-archive") {
            const char* v = next(argv[i]);
            if (v == nullptr) return false;
            std::string& field = arg == "--restore-from"      ? mode.restore.backup_dir
                                 : arg == "--restore-data"    ? mode.restore.data_file_from
                                 : arg == "--restore-archive" ? mode.restore.archive_dir
                                 : arg == "--standby-from"    ? mode.standby_from
                                 : arg == "--standby-archive" ? mode.standby_archive
                                                              : mode.verify_backup;
            field = v;
        } else if (arg == "--restore-target") {
            const char* v = next("--restore-target");
            if (v == nullptr) return false;
            if (std::string_view(v) == "latest") {
                mode.restore.target_latest = true;
            } else {
                mode.restore.target_lsn = WholeNumber(v).value_or(0);
                if (mode.restore.target_lsn == 0) {
                    std::cerr << "--restore-target is an lsn or 'latest', got '" << v << "'\n";
                    return false;
                }
            }
        } else if (arg == "--restore-incremental") {
            const char* v = next("--restore-incremental");
            if (v == nullptr) return false;
            mode.restore.incremental_dirs.emplace_back(v);
        } else if (arg == "--restore-target-time") {
            const char* v = next("--restore-target-time");
            if (v == nullptr) return false;
            auto t = kds::server::ParseTargetTime(v);
            if (!t.ok()) {
                std::cerr << "--restore-target-time: " << t.status().message() << "\n";
                return false;
            }
            mode.restore.target_time_us = t.value();
        } else if (arg == "--restore-only") {
            mode.restore_only = true;
        } else if (arg == "--users-file") {
            const char* v = next("--users-file");
            if (v == nullptr) return false;
            config.users_file = v;
        } else if (!arg.empty() && arg.front() == '-') {
            std::cerr << "unknown option '" << arg << "'\n" << kUsage;
            return false;
        } else {
            config.data_file = std::string(arg);
        }
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    // First: every allocation from here on stops the process at the failure
    // rather than throwing `std::bad_alloc` into a statement that cannot be
    // continued (`kds/base/fail_stop.hpp`).
    kds::base::InstallAllocationFailStop();

    kds::server::Expeditor::Config config;
    CliMode mode;
    if (!ParseArgs(argc, argv, config, mode)) {
        return EXIT_FAILURE;
    }

    // `--role` provisions; it says nothing about a running server. Refused
    // rather than ignored, in the same posture as every other refusal here:
    // an operator who typed it meant something by it.
    if (mode.role.has_value() && mode.add_user.empty()) {
        std::cerr << "--role only applies to --add-user\n" << kUsage;
        return EXIT_FAILURE;
    }

    // Provisioning ends the process, which would leave a restore laid out and
    // never recovered.
    if (!mode.add_user.empty() &&
        (!mode.restore.backup_dir.empty() || !mode.verify_backup.empty() ||
         !mode.standby_from.empty() || !mode.standby_archive.empty())) {
        std::cerr << "--add-user runs alone: not beside --restore-from, --verify-backup or "
                     "--standby-from/--standby-archive\n"
                  << kUsage;
        return EXIT_FAILURE;
    }

    // A backup verified where it lies (BR-S8): its manifest, and every file
    // it names against its size and checksum. Nothing runs.
    if (!mode.verify_backup.empty()) {
        auto manifest = kds::server::ReadManifest(mode.verify_backup);
        // Another build's backup is refused as that, before a file of it is
        // read (B9): an older manifest lacks what this build's check needs.
        kds::Status s = manifest.ok() ? kds::server::CheckBackupBuild(manifest.value())
                                      : manifest.status();
        if (s.ok()) s = kds::server::VerifyBackupFiles(mode.verify_backup, manifest.value());
        // ED-S2 (B9b): the pages the log rebuilds whole, which the data
        // file's check passes torn as STOP's and the layout's do.
        std::vector<kds::PageId> whole_in_log;
        if (s.ok()) {
            s = kds::server::VerifyBackupLog(mode.verify_backup, manifest.value(), &whole_in_log);
        }
        // The data file page by page: the backup's own, or a snapshot's kept
        // outside it (path D) named by --restore-data.
        kds::server::DataFileCheck pages;
        std::string data_file = mode.restore.data_file_from;
        if (s.ok() && data_file.empty()) {
            const std::string inside = mode.verify_backup + "/" + kds::server::kBackupDataFileName;
            if (std::ifstream(inside).good()) data_file = inside;
        }
        if (s.ok() && !data_file.empty()) {
            s = kds::server::VerifyDataFilePages(data_file, &pages, &whole_in_log);
            if (s.ok()) {
                s = kds::server::CheckDataFileIsTheBackups(data_file, manifest.value(), pages);
            }
        }
        if (!s.ok()) {
            std::cerr << "backup not valid: " << s.message() << "\n";
            return EXIT_FAILURE;
        }
        const auto& m = manifest.value();
        std::cout << "backup " << m.backup_id << " valid: path " << m.path << ", lsn "
                  << m.start_lsn << " .. " << m.stop_lsn << ", segments " << m.start_segment
                  << " .. " << m.stop_segment << ", " << m.files.size() << " files, lineage "
                  << m.lineage_id << ", written by " << m.engine << "; log decodes to the stop; "
                  << (data_file.empty() ? std::string("no data file here (path D: name it with "
                                                      "--restore-data)")
                                        : std::to_string(pages.pages_checked) +
                                              " data pages checked, " +
                                              std::to_string(pages.torn_pages.size()) +
                                              " of them torn and rebuilt whole by the log")
                  << "\n";
        return EXIT_SUCCESS;
    }
    if (!mode.standby_from.empty() || !mode.standby_archive.empty()) return RunStandby(config, mode);
    const bool restoring = !mode.restore.backup_dir.empty();
    if (!restoring && (mode.restore_only || !mode.restore.data_file_from.empty() ||
                       !mode.restore.archive_dir.empty() || mode.restore.target_lsn != 0 ||
                       mode.restore.target_latest || mode.restore.target_time_us != 0 ||
                       !mode.restore.incremental_dirs.empty())) {
        std::cerr << "--restore-data, --restore-archive, --restore-target[-time] and --restore-only "
                     "only apply to --restore-from\n"
                  << kUsage;
        return EXIT_FAILURE;
    }
    kds::server::RestoreLayout restore_layout;  // ED-S2 checks its torn pages after the mount
    if (restoring) {
        mode.restore.data_file = config.data_file;
        mode.restore.wal_dir = config.wal_dir.empty() ? config.data_file + ".wal" : config.wal_dir;
        kds::server::RestoreLayout& layout = restore_layout;
        if (kds::Status s = kds::server::LayOutRestore(mode.restore, &layout); !s.ok()) {
            std::cerr << "restore failed: " << s.message() << "\n";
            return EXIT_FAILURE;
        }
        std::cout << "backup " << layout.backup_id << " laid out: lsn " << layout.start_lsn
                  << " .. " << layout.stop_lsn;
        if (layout.cut_lsn != 0) std::cout << ", cut at lsn " << layout.cut_lsn;
        if (layout.mark_time_us != 0) {
            std::cout << " (the checkpoint mark of " << layout.mark_time_us << " us, "
                      << kds::server::FormatTargetTime(layout.mark_time_us)
                      << ", at or before the time asked"
                      << (layout.time_notice.empty() ? "; resolution: the checkpoint cadence)" : ")");
        }
        std::cout << ", segments to " << layout.last_segment << ", new lineage "
                  << layout.lineage_id << "; recovering" << std::endl;
        if (!layout.time_notice.empty()) std::cout << "WARNING: " << layout.time_notice << std::endl;
    }

    if (!mode.add_user.empty()) {
#if KDS_WITH_TLS
        return AddUser(config.users_file, mode.add_user,
                       mode.role.value_or(kds::server::Grant{}));
#else
        std::cerr << "--add-user requires a build with KDS_WITH_TLS (OpenSSL)\n";
        return EXIT_FAILURE;
#endif
    }

    // **Before Open(), and that is the whole of the ordering.** Open() starts the
    // WAL writer thread, and a signal is delivered to whichever thread does not
    // block it - so installing this afterwards would leave a thread that still
    // takes the default action and kills the process, intermittently. Blocking
    // here means every thread this process ever starts inherits the block
    // (`server/stop_signal.hpp`).
    //
    // Fatal if it fails: a server that cannot hear a stop is a server that has to
    // be killed, and being killed - no final sync, no shutdown checkpoint, a next
    // mount that recovers as if from a crash - is exactly what this prevents.
    auto stop_signal = kds::server::StopSignal::Install();
    if (!stop_signal.ok()) {
        std::cerr << "startup failed: " << stop_signal.status().message() << "\n";
        return EXIT_FAILURE;
    }

    auto expeditor = kds::server::Expeditor::Open(config, NowUnixSeconds());
    if (!expeditor.ok()) {
        std::cerr << "startup failed: " << expeditor.status().message() << "\n";
        return EXIT_FAILURE;
    }
    auto& db = *expeditor.value();
    db.set_stop_signal(&stop_signal.value());
    if (restoring) {
        // The mount recovered past the stop or did not open (BR-R2).
        std::cout << "restore of backup " << db.recovery().restore_backup_id
                  << " recovered past its stop lsn " << db.recovery().restore_stop_lsn
                  << std::endl;
        if (!restore_layout.time_notice.empty()) {
            db.logger().Warn("restore", restore_layout.time_notice);
        }
        // ED-R2: a page laid out torn, which the log rebuilds whole, reads
        // whole now, or the restored volume is not served.
        if (kds::Status s = kds::server::CheckTornPagesHealed(config.data_file,
                                                              restore_layout.torn_pages);
            !s.ok()) {
            std::cerr << "restore failed: " << s.message() << "\n";
            return EXIT_FAILURE;
        }
        if (!restore_layout.torn_pages.empty()) {
            std::cout << "restore healed " << restore_layout.torn_pages.size()
                      << " torn page(s) from the backup's log" << std::endl;
        }
        if (mode.restore_only) return EXIT_SUCCESS;
    }

    PrintBanner(db);
    return ReportStop(db, db.Serve());
}
