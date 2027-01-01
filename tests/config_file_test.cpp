#include "kds/server/config_file.hpp"

#include <type_traits>
#include <algorithm>
#include <string>

#include <gtest/gtest.h>

#include "kds/server/expeditor.hpp"

// A config file's job is to be unsurprising. Most of these assert that a
// mistake is *reported* rather than absorbed - a typo'd key that silently
// does nothing is the failure mode this parser exists to prevent.

namespace kds::server {
namespace {

ConfigFile ParseOk(std::string_view text) {
    auto config = ConfigFile::Parse(text, "test.conf");
    EXPECT_TRUE(config.ok()) << config.status().message();
    return config.ok() ? std::move(config.value()) : ConfigFile{};
}

// A file for `Expeditor::Config::ApplyFile`, which refuses one without the
// required `buffer_pool_frames` (BE-R3): the cells below are about their own
// keys, so each file gets the pool line ahead of its text.
ConfigFile WithPool(const std::string& text) {
    return ParseOk("buffer_pool_frames = 4096\n" + text);
}

TEST(ConfigFileTest, ParsesKeyValueLines) {
    ConfigFile config = ParseOk("data_file = kds.db\nport = 15432\n");

    EXPECT_EQ(config.size(), 2u);
    EXPECT_EQ(config.GetString("data_file").value(), "kds.db");
    EXPECT_EQ(config.GetUint("port").value(), 15432u);
}

TEST(ConfigFileTest, WhitespaceAroundKeysAndValuesIsIgnored) {
    ConfigFile config = ParseOk("   port   =    15432   \n\t log_file\t=\tkdb.log\t\n");
    EXPECT_EQ(config.GetUint("port").value(), 15432u);
    EXPECT_EQ(config.GetString("log_file").value(), "kdb.log");
}

TEST(ConfigFileTest, CommentsAndBlankLinesAreSkipped) {
    ConfigFile config = ParseOk(
        "# the data file\n"
        "\n"
        "data_file = kds.db   # trailing comment\n"
        "   \n"
        "# port = 9999\n"
        "port = 15432\n");

    EXPECT_EQ(config.size(), 2u);
    EXPECT_EQ(config.GetString("data_file").value(), "kds.db");
    EXPECT_EQ(config.GetUint("port").value(), 15432u);
}

TEST(ConfigFileTest, QuotesPreserveWhitespaceAndHashes) {
    ConfigFile config = ParseOk("log_dir = \"/var/log/my db\"\n");
    EXPECT_EQ(config.GetString("log_dir").value(), "/var/log/my db");
}

// A quoted value runs to its matching quote: a '#' inside it is the value's,
// and a trailing comment after it is still a comment.
TEST(ConfigFileTest, AQuotedHashIsKeptAndATrailingCommentIsStripped) {
    ConfigFile config = ParseOk(
        "log_file = \"kdb#1.log\"   # per instance\n"
        "wal_dir = '#wal'\n"
        "data_file = \"  spaced  \"#tight comment\n"
        "users_file = \"a#b\"\n");
    EXPECT_EQ(config.GetString("log_file").value(), "kdb#1.log");
    EXPECT_EQ(config.GetString("wal_dir").value(), "#wal");
    EXPECT_EQ(config.GetString("data_file").value(), "  spaced  ");
    EXPECT_EQ(config.GetString("users_file").value(), "a#b");
}

TEST(ConfigFileTest, TextAfterAClosingQuoteIsRejectedWithItsLine) {
    auto config = ConfigFile::Parse("port = 1\nlog_file = \"kdb.log\" extra\n", "test.conf");
    ASSERT_FALSE(config.ok());
    EXPECT_EQ(config.status().code(), StatusCode::kInvalidArgument);
    EXPECT_NE(config.status().message().find("test.conf:2"), std::string::npos)
        << config.status().message();
}

TEST(ConfigFileTest, AnUnterminatedQuoteIsRejectedWithItsLine) {
    auto config = ConfigFile::Parse("log_file = \"kdb#1.log   # per instance\n", "test.conf");
    ASSERT_FALSE(config.ok());
    EXPECT_EQ(config.status().code(), StatusCode::kInvalidArgument);
    EXPECT_NE(config.status().message().find("test.conf:1"), std::string::npos)
        << config.status().message();
}

TEST(ConfigFileTest, MissingFileIsNotFoundNotAnEmptyConfig) {
    auto config = ConfigFile::Load("/nonexistent/kds/does-not-exist.conf");
    EXPECT_FALSE(config.ok());
    EXPECT_EQ(config.status().code(), StatusCode::kNotFound)
        << "a mistyped --config path must not silently start a default server";
}

TEST(ConfigFileTest, ALineWithoutAnEqualsIsRejected) {
    auto config = ConfigFile::Parse("port 15432\n", "test.conf");
    EXPECT_FALSE(config.ok());
    EXPECT_EQ(config.status().code(), StatusCode::kInvalidArgument);
    EXPECT_NE(config.status().message().find("test.conf:1"), std::string::npos)
        << config.status().message();
}

TEST(ConfigFileTest, ADuplicateKeyIsRejectedRatherThanLastWins) {
    auto config = ConfigFile::Parse("port = 1\nport = 2\n", "test.conf");
    EXPECT_FALSE(config.ok());
    // Which one the operator meant is exactly what is unclear.
    EXPECT_NE(config.status().message().find("already set on line 1"), std::string::npos)
        << config.status().message();
}

TEST(ConfigFileTest, AnEmptyKeyIsRejected) {
    auto config = ConfigFile::Parse("= 5\n", "test.conf");
    EXPECT_FALSE(config.ok());
    EXPECT_EQ(config.status().code(), StatusCode::kInvalidArgument);
}

TEST(ConfigFileTest, AnAbsentKeyIsNotFound) {
    ConfigFile config = ParseOk("port = 1\n");
    EXPECT_FALSE(config.Has("log_file"));
    EXPECT_EQ(config.GetString("log_file").status().code(), StatusCode::kNotFound);
}

TEST(ConfigFileTest, ANonNumericValueForAnUintKeyNamesTheLine) {
    ConfigFile config = ParseOk("port = fifteen\n");
    auto port = config.GetUint("port");
    EXPECT_FALSE(port.ok());
    EXPECT_EQ(port.status().code(), StatusCode::kInvalidArgument);
    EXPECT_NE(port.status().message().find("test.conf:1"), std::string::npos)
        << port.status().message();
}

TEST(ConfigFileTest, PartiallyNumericValuesAreRejected) {
    ConfigFile config = ParseOk("port = 15432abc\n");
    EXPECT_FALSE(config.GetUint("port").ok()) << "a trailing suffix must not be silently dropped";
}

TEST(ConfigFileTest, BooleansAcceptTheUsualSpellings) {
    ConfigFile config = ParseOk("a = true\nb = no\nc = ON\nd = 0\n");
    EXPECT_TRUE(config.GetBool("a").value());
    EXPECT_FALSE(config.GetBool("b").value());
    EXPECT_TRUE(config.GetBool("c").value());
    EXPECT_FALSE(config.GetBool("d").value());
    EXPECT_FALSE(ParseOk("a = maybe\n").GetBool("a").ok());
}

TEST(ConfigFileTest, UnknownKeysAreReportedInFileOrder) {
    ConfigFile config = ParseOk("port = 1\ntypo_one = x\ndata_file = d\ntypo_two = y\n");
    auto unknown = config.UnknownKeys({"port", "data_file"});
    EXPECT_EQ(unknown, (std::vector<std::string>{"typo_one", "typo_two"}));
}

// ---- Expeditor::Config overlay ------------------------------------------

TEST(ExpeditorConfigTest, DefaultsAreUsedForKeysTheFileOmits) {
    Expeditor::Config config;
    const std::string default_data_file = config.data_file;

    ASSERT_TRUE(config.ApplyFile(WithPool("port = 6000\n")).ok());
    EXPECT_EQ(config.port, 6000);
    EXPECT_EQ(config.data_file, default_data_file) << "an omitted key must leave the default";
    EXPECT_EQ(config.log_file, "kdb.log");
}

TEST(ExpeditorConfigTest, EveryKnownKeyIsApplied) {
    Expeditor::Config config;
    ASSERT_TRUE(config
                    .ApplyFile(WithPool("data_file = /srv/kds/main.db\n"
                                       "port = 6543\n"
                                       "wal_dir = /srv/kds/wal\n"
                                       "checkpoint_interval_ms = 250\n"
                                       "log_dir = /var/log/kds\n"
                                       "log_file = server.log\n"
                                       "log_level = debug\n"))
                    .ok());

    EXPECT_EQ(config.data_file, "/srv/kds/main.db");
    EXPECT_EQ(config.port, 6543);
    EXPECT_EQ(config.wal_dir, "/srv/kds/wal");
    EXPECT_EQ(config.checkpoint_interval_ns, 250'000'000u) << "ms in the file, ns internally";
    EXPECT_EQ(config.log_level, LogLevel::kDebug);
    EXPECT_EQ(config.LogPath(), "/var/log/kds/server.log");
}

TEST(ExpeditorConfigTest, TheReadAheadWindowIsSixteenByDefaultOffAtZeroAndRefusedPast32) {
    // IO-AF-001-S4 (`page.md` §12.1).
    Expeditor::Config config;
    EXPECT_EQ(config.read_ahead_pages, 16u);
    ASSERT_TRUE(config.ApplyFile(WithPool("read_ahead_pages = 0\n")).ok());
    EXPECT_EQ(config.read_ahead_pages, 0u);
    ASSERT_TRUE(config.ApplyFile(WithPool("read_ahead_pages = 32\n")).ok());
    EXPECT_EQ(config.read_ahead_pages, 32u);
    EXPECT_EQ(config.ApplyFile(WithPool("read_ahead_pages = 33\n")).code(),
              StatusCode::kInvalidArgument);
}

TEST(ExpeditorConfigTest, WarmsAreOffByDefaultAndTheirRateRefusedPast1000) {
    // IO-AE-001-S6 (`page.md` §12.3).
    Expeditor::Config config;
    EXPECT_EQ(config.warm_keys_per_second, 0u);
    ASSERT_TRUE(config.ApplyFile(WithPool("warm_keys_per_second = 1000\n")).ok());
    EXPECT_EQ(config.warm_keys_per_second, 1000u);
    ASSERT_TRUE(config.ApplyFile(WithPool("warm_keys_per_second = 0\n")).ok());
    EXPECT_EQ(config.warm_keys_per_second, 0u);
    // 2^32 + 1: one key a second in its low 32 bits.
    for (const char* rate : {"1001", "4294967297"}) {
        EXPECT_EQ(config.ApplyFile(WithPool(std::string("warm_keys_per_second = ") + rate + "\n"))
                      .code(),
                  StatusCode::kInvalidArgument)
            << rate;
    }
}

TEST(ExpeditorConfigTest, TheArchiveCommandsBoundIsOffByDefaultAndRefusedWithoutACommand) {
    // DS-S2: `0` by default; it bounds `archive_command` and nothing else,
    // so beside `archive_dir` or alone it is refused, not accepted and
    // ignored.
    Expeditor::Config config;
    EXPECT_EQ(config.archive.command_timeout_s, 0u);
    ASSERT_TRUE(config
                    .ApplyFile(WithPool("archive_command = cp %p /archive/%f\n"
                                        "archive_command_timeout_s = 120\n"))
                    .ok());
    EXPECT_EQ(config.archive.command_timeout_s, 120u);

    Expeditor::Config with_dir;
    const Status beside_dir = with_dir.ApplyFile(
        WithPool("archive_dir = /archive\narchive_command_timeout_s = 120\n"));
    ASSERT_FALSE(beside_dir.ok());
    EXPECT_NE(beside_dir.message().find("archive_command_timeout_s"), std::string::npos)
        << beside_dir.message();

    Expeditor::Config alone;
    EXPECT_FALSE(alone.ApplyFile(WithPool("archive_command_timeout_s = 120\n")).ok());

    Expeditor::Config zero;
    EXPECT_TRUE(zero.ApplyFile(WithPool("archive_command_timeout_s = 0\n")).ok());
}

TEST(ExpeditorConfigTest, TheSealAtAnAgeIsOffByDefaultAndRefusedWithoutAnArchive) {
    // HA-AA-001-S2: a seal is for the archive, so with none the key is
    // refused, not accepted and ignored.
    Expeditor::Config config;
    EXPECT_EQ(config.wal_seal_interval_ns, 0u);
    ASSERT_TRUE(
        config.ApplyFile(WithPool("archive_dir = /archive\nwal_seal_interval_s = 60\n")).ok());
    EXPECT_EQ(config.wal_seal_interval_ns, 60'000'000'000u) << "s in the file, ns internally";

    Expeditor::Config command;
    EXPECT_TRUE(command
                    .ApplyFile(WithPool("archive_command = cp %p /archive/%f\n"
                                        "wal_seal_interval_s = 60\n"))
                    .ok());

    Expeditor::Config alone;
    const Status refused = alone.ApplyFile(WithPool("wal_seal_interval_s = 60\n"));
    ASSERT_FALSE(refused.ok());
    EXPECT_NE(refused.message().find("wal_seal_interval_s"), std::string::npos)
        << refused.message();

    Expeditor::Config zero;
    EXPECT_TRUE(zero.ApplyFile(WithPool("wal_seal_interval_s = 0\n")).ok());
    Expeditor::Config overflow;
    EXPECT_FALSE(overflow
                     .ApplyFile(WithPool("archive_dir = /archive\n"
                                         "wal_seal_interval_s = 18446744073\n"))
                     .ok());
}

TEST(ExpeditorConfigTest, ACallsYieldToADurableCommitIsOnByDefaultAndABooleanKey) {
    // SCHED-AA-001-S4; on by default by the operator's word of 2026-12-06.
    Expeditor::Config config;
    EXPECT_TRUE(config.call_yields_to_durable_commit);
    ASSERT_TRUE(config.ApplyFile(WithPool("call_yields_to_durable_commit = off\n")).ok());
    EXPECT_FALSE(config.call_yields_to_durable_commit);
    ASSERT_TRUE(config.ApplyFile(WithPool("call_yields_to_durable_commit = on\n")).ok());
    EXPECT_TRUE(config.call_yields_to_durable_commit);
    EXPECT_FALSE(config.ApplyFile(WithPool("call_yields_to_durable_commit = sometimes\n")).ok());
}

TEST(ExpeditorConfigTest, VarHeapReuseIsOnByDefaultAndABooleanKey) {
    // VHEAP-AA-001-S6, Q7 (a).
    Expeditor::Config config;
    EXPECT_TRUE(config.varheap_reuse);
    ASSERT_TRUE(config.ApplyFile(WithPool("varheap_reuse = off\n")).ok());
    EXPECT_FALSE(config.varheap_reuse);
    EXPECT_FALSE(config.ApplyFile(WithPool("varheap_reuse = sometimes\n")).ok());
}

TEST(ExpeditorConfigTest, TheLatchSpinIsTwentyByDefaultAndBoundedByAMillisecond) {
    // TXN-AA-001-S1; 20 by default by the operator's word of 2026-12-06;
    // `0` parks at once, as before the setting.
    Expeditor::Config config;
    EXPECT_EQ(config.latch_spin_us, 20u);
    ASSERT_TRUE(config.ApplyFile(WithPool("latch_spin_us = 0\n")).ok());
    EXPECT_EQ(config.latch_spin_us, 0u);
    ASSERT_TRUE(config.ApplyFile(WithPool("latch_spin_us = 20\n")).ok());
    EXPECT_EQ(config.latch_spin_us, 20u);
    ASSERT_TRUE(config.ApplyFile(WithPool("latch_spin_us = 1000\n")).ok());
    EXPECT_EQ(config.latch_spin_us, 1000u);
    const Status over = config.ApplyFile(WithPool("latch_spin_us = 1001\n"));
    ASSERT_FALSE(over.ok());
    EXPECT_NE(over.message().find("latch_spin_us"), std::string::npos) << over.message();
    EXPECT_FALSE(config.ApplyFile(WithPool("latch_spin_us = soon\n")).ok());
}

TEST(ExpeditorConfigTest, TheLockWakeIsFirstByDefaultAndEveryOnlyByName) {
    // TXN-AA-001-S2; `first` by default by the operator's word of
    // 2026-12-06.
    Expeditor::Config config;
    EXPECT_TRUE(config.lock_wake_first);
    ASSERT_TRUE(config.ApplyFile(WithPool("lock_wake = every\n")).ok());
    EXPECT_FALSE(config.lock_wake_first);
    ASSERT_TRUE(config.ApplyFile(WithPool("lock_wake = first\n")).ok());
    EXPECT_TRUE(config.lock_wake_first);
    ASSERT_TRUE(config.ApplyFile(WithPool("lock_wake = every\n")).ok());
    EXPECT_FALSE(config.lock_wake_first);
    const Status bad = config.ApplyFile(WithPool("lock_wake = fifo\n"));
    ASSERT_FALSE(bad.ok());
    EXPECT_NE(bad.message().find("lock_wake"), std::string::npos) << bad.message();
}

TEST(ExpeditorConfigTest, TheWalPoolBoundIs16ByDefaultAndBoundedAbove) {
    // `wal_pool_bodies` (`wal/log_device.hpp`, P3): 16 unless one is
    // written (the operator's word of 2026-12-10); 0 pools nothing.
    Expeditor::Config config;
    EXPECT_EQ(config.wal_pool_bodies, 16u);
    ASSERT_TRUE(config.ApplyFile(WithPool("wal_pool_bodies = 64\n")).ok());
    EXPECT_EQ(config.wal_pool_bodies, kds::wal::kMaxPooledBodiesLimit);
    ASSERT_TRUE(config.ApplyFile(WithPool("wal_pool_bodies = 0\n")).ok());
    EXPECT_EQ(config.wal_pool_bodies, 0u);
    const Status bad = config.ApplyFile(WithPool("wal_pool_bodies = 65\n"));
    EXPECT_EQ(bad.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(bad.message().find("wal_pool_bodies"), std::string::npos) << bad.message();
}

TEST(ExpeditorConfigTest, TheUpdateDeltaIsOnByDefaultAndTakesOnOrOff) {
    // `wal_update_delta` (`wal/record.hpp`, `kDeltaUpdateRow`): a format
    // event for the log, on by default (the operator's word of 2026-12-10).
    Expeditor::Config config;
    EXPECT_TRUE(config.wal_update_delta);
    ASSERT_TRUE(config.ApplyFile(WithPool("wal_update_delta = on\n")).ok());
    EXPECT_TRUE(config.wal_update_delta);
    ASSERT_TRUE(config.ApplyFile(WithPool("wal_update_delta = off\n")).ok());
    EXPECT_FALSE(config.wal_update_delta);
    const Status bad = config.ApplyFile(WithPool("wal_update_delta = maybe\n"));
    EXPECT_EQ(bad.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(bad.message().find("wal_update_delta"), std::string::npos) << bad.message();
}

TEST(ExpeditorConfigTest, TheWalSyncGapIs800ByDefaultAndBoundedAbove) {
    // `wal_sync_gap_us` (`wal/writer.hpp`, "The sync gap"): 800 µs unless
    // another is written (the operator's word of 2026-12-10).
    Expeditor::Config config;
    EXPECT_EQ(config.wal_sync_gap_us, 800u);
    ASSERT_TRUE(config.ApplyFile(WithPool("wal_sync_gap_us = 250\n")).ok());
    EXPECT_EQ(config.wal_sync_gap_us, 250u);
    ASSERT_TRUE(config.ApplyFile(WithPool("wal_sync_gap_us = 0\n")).ok());
    EXPECT_EQ(config.wal_sync_gap_us, 0u);
    const Status bad = config.ApplyFile(WithPool("wal_sync_gap_us = 10001\n"));
    EXPECT_EQ(bad.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(bad.message().find("wal_sync_gap_us"), std::string::npos) << bad.message();
}

TEST(ExpeditorConfigTest, TheLeafDivisionCutIsTheRunByDefaultAndTheMedianByName) {
    // Goal run G1796789916324: `leaf_division_cut` (`btree.hpp`,
    // `LeafDivisionCut`); `run` by default (the operator's word of
    // 2026-12-10).
    Expeditor::Config config;
    EXPECT_TRUE(config.leaf_division_cut_run);
    ASSERT_TRUE(config.ApplyFile(WithPool("leaf_division_cut = run\n")).ok());
    EXPECT_TRUE(config.leaf_division_cut_run);
    ASSERT_TRUE(config.ApplyFile(WithPool("leaf_division_cut = median\n")).ok());
    EXPECT_FALSE(config.leaf_division_cut_run);
    const Status bad = config.ApplyFile(WithPool("leaf_division_cut = insertion\n"));
    ASSERT_FALSE(bad.ok());
    EXPECT_NE(bad.message().find("leaf_division_cut"), std::string::npos) << bad.message();
}

TEST(ExpeditorConfigTest, TheCheckpointBacklogIsADataSyncByDefaultAndWritebackOnlyByName) {
    // WAL-AF-001-S2: `datasync` by the operator's word of 2026-12-07.
    Expeditor::Config config;
    EXPECT_EQ(config.checkpoint_backlog, storage::BacklogSync::kDataSync);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_backlog = writeback\n")).ok());
    EXPECT_EQ(config.checkpoint_backlog, storage::BacklogSync::kWriteback);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_backlog = datasync\n")).ok());
    EXPECT_EQ(config.checkpoint_backlog, storage::BacklogSync::kDataSync);
    const Status bad = config.ApplyFile(WithPool("checkpoint_backlog = fsync\n"));
    ASSERT_FALSE(bad.ok());
    EXPECT_NE(bad.message().find("checkpoint_backlog"), std::string::npos) << bad.message();
}

TEST(ExpeditorConfigTest, TheCheckpointSpreadIsHalfThePeriodByDefaultAndBounded) {
    // WAL-AF-001-S3 (Q4, Q5): a share of the period, 0 to 90.
    Expeditor::Config config;
    EXPECT_EQ(config.checkpoint_spread_percent, 50u);
    EXPECT_EQ(config.CheckpointSpreadNs(), config.checkpoint_interval_ns / 2);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_interval_ms = 5000\n"
                                          "checkpoint_spread_percent = 90\n")).ok());
    EXPECT_EQ(config.CheckpointSpreadNs(), 4'500'000'000u);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_spread_percent = 0\n")).ok());
    EXPECT_EQ(config.CheckpointSpreadNs(), 0u);
    const Status bad = config.ApplyFile(WithPool("checkpoint_spread_percent = 91\n"));
    ASSERT_FALSE(bad.ok());
    EXPECT_NE(bad.message().find("checkpoint_spread_percent"), std::string::npos) << bad.message();
    // No cadence, nothing to spread over.
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_interval_ms = 0\n"
                                          "checkpoint_spread_percent = 50\n")).ok());
    EXPECT_EQ(config.CheckpointSpreadNs(), 0u);
}

TEST(ExpeditorConfigTest, TheCheckpointBacklogIsAskedEveryOtherStepByDefaultAndBounded) {
    // WAL-AF-003-S1 (Q1 (a)): pages between two backlog requests, 1 to
    // 65,536; 128 - two steps - by default on the operator's word after the
    // close (Q2 (b)).
    Expeditor::Config config;
    EXPECT_EQ(config.checkpoint_backlog_pages, 128u);
    EXPECT_EQ(config.CadenceCheckpointer().backlog_pages, 128u);
    EXPECT_EQ(config.CadenceCheckpointer().backlog_pages, 2 * config.CadenceCheckpointer().pages_per_step);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_backlog_pages = 64\n")).ok());
    EXPECT_EQ(config.CadenceCheckpointer().backlog_pages, 64u);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_backlog_pages = 1\n")).ok());
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_backlog_pages = 65536\n")).ok());
    EXPECT_EQ(config.CadenceCheckpointer().backlog_pages, 65'536u);
    for (const char* bad_value : {"0", "65537"}) {
        const Status bad = config.ApplyFile(
            WithPool(std::string("checkpoint_backlog_pages = ") + bad_value + "\n"));
        ASSERT_FALSE(bad.ok()) << bad_value;
        EXPECT_EQ(bad.code(), StatusCode::kInvalidArgument) << bad.message();
        EXPECT_NE(bad.message().find("checkpoint_backlog_pages"), std::string::npos) << bad.message();
    }
    EXPECT_EQ(config.checkpoint_backlog_pages, 65'536u) << "a refused value was kept";
}

TEST(ExpeditorConfigTest, TheCheckpointSkipIsOnePercentOfTheThresholdByDefaultAndBounded) {
    // WAL-AG-001 (Q1, the operator's; Q6 (a)) as WAL-AH-001-Q5 (c) restates
    // it: a share of the checkpoint threshold's bytes, 0 to 100; 1 by
    // default - 10.24 MiB of the default 1 GiB; 0 takes every period.
    Expeditor::Config config;
    EXPECT_EQ(config.checkpoint_skip_log_percent, 1u);
    EXPECT_EQ(config.CheckpointWalBytes() / 100 * config.checkpoint_skip_log_percent,
              10'737'418u);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_skip_log_percent = 0\n")).ok());
    EXPECT_EQ(config.checkpoint_skip_log_percent, 0u);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_skip_log_percent = 100\n")).ok());
    EXPECT_EQ(config.checkpoint_skip_log_percent, 100u);
    const Status bad = config.ApplyFile(WithPool("checkpoint_skip_log_percent = 101\n"));
    ASSERT_FALSE(bad.ok());
    EXPECT_EQ(bad.code(), StatusCode::kInvalidArgument) << bad.message();
    EXPECT_NE(bad.message().find("checkpoint_skip_log_percent"), std::string::npos) << bad.message();
    EXPECT_EQ(config.checkpoint_skip_log_percent, 100u) << "a refused value was kept";
}

TEST(ExpeditorConfigTest, TheLogsSizeIsFourGibibytesAndItsThresholdAQuarterByDefault) {
    // WAL-AH-001 (the defaults are the operator's; Q1 (a), Q4): the size in
    // MiB, the threshold a percent of it in 1 to 100 - 1 GiB by default.
    Expeditor::Config config;
    EXPECT_EQ(config.max_wal_size_mb, 4096u);
    EXPECT_EQ(config.checkpoint_wal_percent, 25u);
    EXPECT_EQ(config.CheckpointWalBytes(), 1ULL << 30);
    ASSERT_TRUE(config.ApplyFile(WithPool("max_wal_size_mb = 1024\ncheckpoint_wal_percent = 7\n")).ok());
    EXPECT_EQ(config.max_wal_size_mb, 1024u);
    EXPECT_EQ(config.checkpoint_wal_percent, 7u);
    EXPECT_EQ(config.CheckpointWalBytes(), 1024ULL * 7 * (1ULL << 20) / 100);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_wal_percent = 100\n")).ok());
    EXPECT_EQ(config.CheckpointWalBytes(), 1ULL << 30);
    for (const char* line : {"checkpoint_wal_percent = 0\n", "checkpoint_wal_percent = 101\n",
                             "max_wal_size_mb = 0\n", "max_wal_size_mb = 16777217\n"}) {
        const Status bad = config.ApplyFile(WithPool(line));
        ASSERT_FALSE(bad.ok()) << line;
        EXPECT_EQ(bad.code(), StatusCode::kInvalidArgument) << bad.message();
        const std::string setting = std::string(line).substr(0, std::string(line).find(' '));
        EXPECT_NE(bad.message().find(setting), std::string::npos) << bad.message();
    }
    EXPECT_EQ(config.max_wal_size_mb, 1024u) << "a refused value was kept";
    EXPECT_EQ(config.checkpoint_wal_percent, 100u) << "a refused value was kept";
    // The largest size at the largest percent does not overflow.
    ASSERT_TRUE(config.ApplyFile(WithPool("max_wal_size_mb = 16777216\n")).ok());
    EXPECT_EQ(config.CheckpointWalBytes(), 16ULL << 40);
}

TEST(ExpeditorConfigTest, TheVolumeCheckTicksASixteenthOfThePeriodAndNotAtAllWithNoCadence) {
    // WAL-AH-001-Q8 (a), R3.
    Expeditor::Config config;
    config.checkpoint_interval_ns = 15'000'000'000ULL;
    EXPECT_EQ(config.CheckpointVolumeCheckNs(), 937'500'000u);
    config.checkpoint_interval_ns = 2'000'000;
    EXPECT_EQ(config.CheckpointVolumeCheckNs(), 1'000'000u) << "not below a millisecond";
    config.checkpoint_interval_ns = 0;
    EXPECT_EQ(config.CheckpointVolumeCheckNs(), 0u) << "no cadence, no check (R3)";
}

TEST(ExpeditorConfigTest, TheCheckpointPublishWritesWhatIsNeededByDefaultAndAllOnlyByName) {
    // WAL-AF-001-S4 (Q10 (b)).
    Expeditor::Config config;
    EXPECT_FALSE(config.checkpoint_publish_all);
    EXPECT_FALSE(config.CadenceCheckpointer().publish_all);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_publish = all\n")).ok());
    EXPECT_TRUE(config.CadenceCheckpointer().publish_all);
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_publish = needed\n")).ok());
    EXPECT_FALSE(config.CadenceCheckpointer().publish_all);
    EXPECT_EQ(config.CadenceCheckpointer().spread_ns, config.CheckpointSpreadNs());
    const Status bad = config.ApplyFile(WithPool("checkpoint_publish = most\n"));
    ASSERT_FALSE(bad.ok());
    EXPECT_NE(bad.message().find("checkpoint_publish"), std::string::npos) << bad.message();
}

TEST(ExpeditorConfigTest, TheIndexPurgeDriverIsOffByDefaultAndABooleanKey) {
    // DW-Q3 (a): off unless the file says on.
    Expeditor::Config config;
    EXPECT_FALSE(config.index_purge_driver);
    ASSERT_TRUE(config.ApplyFile(WithPool("index_purge_driver = on\n")).ok());
    EXPECT_TRUE(config.index_purge_driver);
    ASSERT_TRUE(config.ApplyFile(WithPool("index_purge_driver = off\n")).ok());
    EXPECT_FALSE(config.index_purge_driver);
    EXPECT_FALSE(config.ApplyFile(WithPool("index_purge_driver = sometimes\n")).ok());
}

TEST(ExpeditorConfigTest, StatisticsUpdateIsAutoUnlessTheFileSaysManual) {
    Expeditor::Config config;
    EXPECT_EQ(config.statistics_update, stats::StatisticsUpdate::kAuto);
    ASSERT_TRUE(config.ApplyFile(WithPool("statistics_update = manual\n")).ok());
    EXPECT_EQ(config.statistics_update, stats::StatisticsUpdate::kManual);
    EXPECT_EQ(config.ApplyFile(WithPool("statistics_update = never\n")).code(),
              StatusCode::kInvalidArgument);
}

TEST(ExpeditorConfigTest, TheJoinOrderIsOneOfThreeValuesAndFixedByDefault) {
    // CX-S0: `fixed` by default, `planned` and `written` by name, and a
    // fourth word refuses the file rather than reading as any of them.
    Expeditor::Config config;
    EXPECT_EQ(config.join_order, exec::JoinOrder::kFixed);
    ASSERT_TRUE(config.ApplyFile(WithPool("join_order = written\n")).ok());
    EXPECT_EQ(config.join_order, exec::JoinOrder::kWritten);
    ASSERT_TRUE(config.ApplyFile(WithPool("join_order = planned\n")).ok());
    EXPECT_EQ(config.join_order, exec::JoinOrder::kPlanned);
    ASSERT_TRUE(config.ApplyFile(WithPool("join_order = fixed\n")).ok());
    EXPECT_EQ(config.join_order, exec::JoinOrder::kFixed);
    for (const char* wrong : {"join_order = cost\n", "join_order = FIXED\n"}) {
        const Status s = config.ApplyFile(WithPool(wrong));
        EXPECT_FALSE(s.ok()) << wrong;
        EXPECT_NE(s.message().find("join_order"), std::string::npos) << s.message();
        EXPECT_NE(s.message().find("'fixed'"), std::string::npos) << s.message();
    }
    // A refused file leaves the value it found.
    EXPECT_EQ(config.join_order, exec::JoinOrder::kFixed);
}

TEST(ExpeditorConfigTest, AnUnknownKeyRefusesTheWholeFile) {
    Expeditor::Config config;
    Status s = config.ApplyFile(WithPool("port = 6000\nchekpoint_interval_ms = 100\n"));

    EXPECT_FALSE(s.ok());
    EXPECT_NE(s.message().find("chekpoint_interval_ms"), std::string::npos) << s.message();
    // A typo'd cadence key would otherwise leave the operator believing the
    // loss window is 100ms when it is still the 15s default.
}

TEST(ExpeditorConfigTest, AnOutOfRangePortIsRejected) {
    Expeditor::Config config;
    EXPECT_FALSE(config.ApplyFile(WithPool("port = 70000\n")).ok());
    EXPECT_FALSE(config.ApplyFile(WithPool("port = 0\n")).ok());
}

TEST(ExpeditorConfigTest, ListenAddressIsLoopbackUnlessSetAndMustBeIPv4) {
    Expeditor::Config config;
    EXPECT_EQ(config.listen_address, "127.0.0.1");
    ASSERT_TRUE(config.ApplyFile(WithPool("listen_address = 0.0.0.0\n")).ok());
    EXPECT_EQ(config.listen_address, "0.0.0.0");

    Status s = config.ApplyFile(WithPool("listen_address = localhost\n"));
    EXPECT_FALSE(s.ok());
    EXPECT_NE(s.message().find("localhost"), std::string::npos) << s.message();
}

TEST(ExpeditorConfigTest, AnUnknownLogLevelIsRejected) {
    Expeditor::Config config;
    Status s = config.ApplyFile(WithPool("log_level = chatty\n"));
    EXPECT_FALSE(s.ok());
    EXPECT_NE(s.message().find("chatty"), std::string::npos) << s.message();
}

TEST(ExpeditorConfigTest, LogPathJoinsDirAndFile) {
    Expeditor::Config config;

    config.log_dir = "";
    config.log_file = "kdb.log";
    EXPECT_EQ(config.LogPath(), "kdb.log");

    config.log_dir = "/var/log/kds";
    EXPECT_EQ(config.LogPath(), "/var/log/kds/kdb.log");

    config.log_dir = "/var/log/kds/";  // trailing slash must not double up
    EXPECT_EQ(config.LogPath(), "/var/log/kds/kdb.log");

    // An absolute log_file wins outright - the dir is not prepended.
    config.log_file = "/tmp/elsewhere.log";
    EXPECT_EQ(config.LogPath(), "/tmp/elsewhere.log");

    // No file means no file logging.
    config.log_file = "";
    EXPECT_TRUE(config.LogPath().empty());
}

TEST(ExpeditorConfigTest, ZeroCheckpointIntervalKeepsItsDisabledMeaning) {
    Expeditor::Config config;
    ASSERT_TRUE(config.ApplyFile(WithPool("checkpoint_interval_ms = 0\n")).ok());
    EXPECT_EQ(config.checkpoint_interval_ns, 0u);
}

// ---- TLS (docs/spec/protocol.md §1, direct TLS decided 2026-08-13) ---------

TEST(ExpeditorConfigTest, TlsKeysParseAndDefaultOff) {
    Expeditor::Config config;
    EXPECT_FALSE(config.tls) << "TLS is opt-in";
    ASSERT_TRUE(config
                    .ApplyFile(WithPool("tls = on\n"
                                       "tls_cert_file = /etc/kds/server.crt\n"
                                       "tls_key_file = /etc/kds/server.key\n"))
                    .ok());
    EXPECT_TRUE(config.tls);
    EXPECT_EQ(config.tls_cert_file, "/etc/kds/server.crt");
    EXPECT_EQ(config.tls_key_file, "/etc/kds/server.key");
}

TEST(ExpeditorConfigTest, TlsOnWithoutBothFilesIsRejected) {
    // A tls = on that could never handshake refuses at load - the same
    // moment a typo'd key does - not at the first connection.
    Expeditor::Config config;
    Status s = config.ApplyFile(WithPool("tls = on\ntls_cert_file = /x.crt\n"));
    EXPECT_FALSE(s.ok());
    EXPECT_NE(s.message().find("tls_key_file"), std::string::npos) << s.message();

    Expeditor::Config bare;
    EXPECT_FALSE(bare.ApplyFile(WithPool("tls = on\n")).ok());
}

TEST(ExpeditorConfigTest, AuthKeysParseAndDefaultOff) {
    Expeditor::Config config;
    EXPECT_FALSE(config.auth_scram) << "auth is opt-in";
    ASSERT_TRUE(config
                    .ApplyFile(WithPool("auth = scram\n"
                                       "users_file = /etc/kds/users\n"))
                    .ok());
    EXPECT_TRUE(config.auth_scram);
    EXPECT_EQ(config.users_file, "/etc/kds/users");

    Expeditor::Config off;
    ASSERT_TRUE(off.ApplyFile(WithPool("auth = off\n")).ok());
    EXPECT_FALSE(off.auth_scram);
}

TEST(ExpeditorConfigTest, AuthRefusesBooleansAndMissingUsersFile) {
    // Named methods only: "on" would leave *which* method unstated.
    Expeditor::Config config;
    Status s = config.ApplyFile(WithPool("auth = on\n"));
    EXPECT_FALSE(s.ok());
    EXPECT_NE(s.message().find("'off' or 'scram'"), std::string::npos) << s.message();

    Expeditor::Config bare;
    Status s2 = bare.ApplyFile(WithPool("auth = scram\n"));
    EXPECT_FALSE(s2.ok());
    EXPECT_NE(s2.message().find("users_file"), std::string::npos) << s2.message();
}

TEST(ExpeditorConfigTest, AuthRefusesAnOpenKwpPort) {
    // The KWP load endpoint has no auth stage: with auth = scram it
    // would be an ungated door on a guarded server, so the combination
    // refuses at load until KWP P07 exists.
    Expeditor::Config config;
    Status s = config.ApplyFile(WithPool("auth = scram\n"
                                        "users_file = /etc/kds/users\n"
                                        "kwp_port = 15433\n"));
    EXPECT_FALSE(s.ok());
    EXPECT_NE(s.message().find("kwp_port"), std::string::npos) << s.message();
}

TEST(ExpeditorConfigTest, KnownKeysCoverEveryKeyTheOverlayReads) {
    // Guards the pairing the header comment promises: a new field with a
    // new key must appear in KnownConfigKeys() or it is rejected as
    // unknown the moment anyone sets it.
    Expeditor::Config config;
    for (const std::string& key : Expeditor::Config::KnownConfigKeys()) {
        std::string text = key + " = 1\n";
        auto file = ConfigFile::Parse(text, "probe.conf");
        ASSERT_TRUE(file.ok());
        EXPECT_TRUE(file.value().UnknownKeys(Expeditor::Config::KnownConfigKeys()).empty())
            << key << " is not in KnownConfigKeys()";
    }
}

// HA-AA-001-S1: a standby's two options, independent; reads are refused by
// name until they are built.
TEST(ExpeditorConfigTest, StandbyOptionsParseAndReadsAreRefusedByName) {
    Expeditor::Config config;
    EXPECT_TRUE(config.standby_promotable);
    ASSERT_TRUE(
        config.ApplyFile(WithPool("standby_promotable = off\nstandby_reads = off\n")).ok());
    EXPECT_FALSE(config.standby_promotable);
    const Status reads = config.ApplyFile(WithPool("standby_reads = on\n"));
    EXPECT_EQ(reads.code(), StatusCode::kNotImplemented) << reads.message();
    EXPECT_NE(reads.message().find("standby_reads"), std::string::npos) << reads.message();
}

// ---- Aggregation caps (docs/spec/aggregate.md §6, AG11) ---------------

TEST(ExpeditorConfigTest, AggregateCapsParseAndCarryTheProposedDefaults) {
    Expeditor::Config config;
    // The spec's `[PROPOSED]` numbers, in one place each. Nothing may
    // depend on the values - this pins where they live, not what they are.
    EXPECT_EQ(config.aggregate_max_groups, 65536u);
    EXPECT_EQ(config.aggregate_max_distinct, 1048576u);

    ASSERT_TRUE(config
                    .ApplyFile(WithPool("aggregate_max_groups = 128\n"
                                       "aggregate_max_distinct = 256\n"))
                    .ok());
    EXPECT_EQ(config.aggregate_max_groups, 128u);
    EXPECT_EQ(config.aggregate_max_distinct, 256u);
}

// ---- The decay half-life (docs/spec/decay.md R1) -------------------------

// BZ-R5: the relayout planner `physical_optimizer` switched is deleted, so
// the key is retired and refused by name, never ignored.
TEST(ExpeditorConfigTest, PhysicalOptimizerIsRetiredAndRefusedByName) {
    Expeditor::Config config;
    for (const char* line : {"physical_optimizer = shadow\n", "physical_optimizer = off\n"}) {
        Status refused = config.ApplyFile(WithPool(line));
        ASSERT_EQ(refused.code(), StatusCode::kInvalidArgument) << line;
        EXPECT_NE(refused.message().find("physical_optimizer is retired"), std::string::npos)
            << refused.message();
    }
}

TEST(ExpeditorConfigTest, DecayHalfLifeParsesSecondsAndCarriesTheProposedDefault) {
    Expeditor::Config config;
    // The spec's `[PROPOSED]` 600 s, pinned where it lives and nowhere
    // else. Nothing may depend on the number, only on the rule.
    EXPECT_EQ(config.decay_half_life_ns, 600'000'000'000ULL);

    ASSERT_TRUE(config.ApplyFile(WithPool("decay_half_life = 2\n")).ok());
    EXPECT_EQ(config.decay_half_life_ns, 2'000'000'000ULL);
}

TEST(ExpeditorConfigTest, DecayHalfLifeRefusesZeroAndTheSecondsToNsOverflow) {
    Expeditor::Config config;

    Status zero = config.ApplyFile(WithPool("decay_half_life = 0\n"));
    EXPECT_EQ(zero.code(), StatusCode::kInvalidArgument) << zero.message();

    // One past UINT64_MAX / 1e9: accepting it would wrap the ns value.
    Status wide = config.ApplyFile(WithPool("decay_half_life = 18446744074\n"));
    EXPECT_EQ(wide.code(), StatusCode::kInvalidArgument) << wide.message();
}

// ---- Cabin optimizer boot settings (spec §II.6, workplan PHY05) --------

TEST(ExpeditorConfigTest, CabinOptimizerParsesItsFamilyAndDefaultsOff) {
    Expeditor::Config config;
    EXPECT_FALSE(config.cabin_optimizer);  // experimental: off, §II.6

    // The shipped amortization window and the cooldown that is no longer
    // derived from it: 64 and 128 half-lives, the overnight sizing the
    // business-days scenario ratified (2026-08-10). 128 is what the old
    // `2 x T_amort` expression yielded, so decoupling moved nothing.
    EXPECT_EQ(config.cabin_optimizer_amort_windows, 64u);
    EXPECT_EQ(config.cabin_optimizer_cooldown_half_lives, 128u);

    ASSERT_TRUE(config
                    .ApplyFile(WithPool("cabin_optimizer = on\n"
                                       "cabin_optimizer_page_budget = 128\n"
                                       "cabin_optimizer_theta_create_pct = 400\n"
                                       "cabin_optimizer_theta_drop_pct = 25\n"
                                       "cabin_optimizer_confirm_snapshots = 5\n"
                                       "cabin_optimizer_amort_windows = 12\n"
                                       "cabin_optimizer_cooldown_half_lives = 7\n"))
                    .ok());
    EXPECT_TRUE(config.cabin_optimizer);
    EXPECT_EQ(config.cabin_optimizer_page_budget, 128u);

    // The assembled decision-core settings: percent to 16.16, half-life
    // shared with R1's key, amort in whole half-lives to 16.16.
    const stats::CabinOptimizerConfig assembled = config.CabinOptimizerSettings();
    EXPECT_EQ(assembled.theta_create, 4 * stats::kFixOne);
    EXPECT_EQ(assembled.theta_drop, stats::kFixOne / 4);
    EXPECT_EQ(assembled.confirm_snapshots, 5u);
    EXPECT_EQ(assembled.page_budget, 128u);
    EXPECT_EQ(assembled.half_life_ns, config.decay_half_life_ns);
    EXPECT_EQ(assembled.amort_windows, 12 * stats::kFixOne);
    EXPECT_EQ(assembled.cooldown_half_lives, 7u);
}

TEST(ExpeditorConfigTest, TheAmortWindowAndTheCooldownAreIndependent) {
    // They were one number (`cooldown = 2 x T_amort`) and are two
    // questions: how long a build is believed to pay for itself, versus
    // how much silence proves death. Moving one must not move the other -
    // otherwise an operator lengthening the amortization to admit
    // marginal shapes also doubles how long a dead Cabin lingers.
    Expeditor::Config config;
    ASSERT_TRUE(config.ApplyFile(WithPool("cabin_optimizer_amort_windows = 4\n")).ok());
    EXPECT_EQ(config.CabinOptimizerSettings().cooldown_half_lives, 128u)
        << "the cooldown followed the amortization window";

    // And the cooldown may sit below the window, which the old expression
    // made unrepresentable - a 24/7 workload with no quiet period is the
    // case that wants it.
    Expeditor::Config shorter;
    ASSERT_TRUE(shorter
                    .ApplyFile(WithPool("cabin_optimizer_amort_windows = 64\n"
                                       "cabin_optimizer_cooldown_half_lives = 8\n"))
                    .ok());
    const stats::CabinOptimizerConfig assembled = shorter.CabinOptimizerSettings();
    EXPECT_EQ(assembled.amort_windows, 64 * stats::kFixOne);
    EXPECT_EQ(assembled.cooldown_half_lives, 8u);
}

TEST(ExpeditorConfigTest, CabinOptimizerRefusesAZeroAmortWindow) {
    // T_amort divides the build cost: over zero half-lives every Cabin is
    // free, which is create-everything wearing a configuration's clothes.
    Expeditor::Config config;
    Status zero = config.ApplyFile(WithPool("cabin_optimizer_amort_windows = 0\n"));
    EXPECT_EQ(zero.code(), StatusCode::kInvalidArgument) << zero.message();

    // A zero *cooldown* is accepted, deliberately: it means no time
    // patience, leaving the score hysteresis as the only anti-thrash -
    // coherent, unlike a zero window, which prices every Cabin free.
    Expeditor::Config no_patience;
    EXPECT_TRUE(
        no_patience.ApplyFile(WithPool("cabin_optimizer_cooldown_half_lives = 0\n")).ok());
}

TEST(ExpeditorConfigTest, CabinOptimizerRefusesABrokenHysteresisGap) {
    // The one cross-key rule: theta_drop < 100 < theta_create, or the
    // anti-thrash gap the whole rule table stands on does not exist.
    Expeditor::Config config;
    Status inverted = config.ApplyFile(WithPool("cabin_optimizer_theta_drop_pct = 150\n"));
    EXPECT_EQ(inverted.code(), StatusCode::kInvalidArgument) << inverted.message();

    Expeditor::Config config2;
    Status low_create =
        config2.ApplyFile(WithPool("cabin_optimizer_theta_create_pct = 90\n"));
    EXPECT_EQ(low_create.code(), StatusCode::kInvalidArgument) << low_create.message();

    Expeditor::Config config3;
    Status zero_budget = config3.ApplyFile(WithPool("cabin_optimizer_page_budget = 0\n"));
    EXPECT_EQ(zero_budget.code(), StatusCode::kInvalidArgument) << zero_budget.message();

    Expeditor::Config config4;
    Status zero_confirm =
        config4.ApplyFile(WithPool("cabin_optimizer_confirm_snapshots = 0\n"));
    EXPECT_EQ(zero_confirm.code(), StatusCode::kInvalidArgument) << zero_confirm.message();
}

TEST(ExpeditorConfigTest, ZeroGroupsIsAcceptedAndMeansRefuseEveryFold) {
    // The same shape `cabin_max_values = 0` has: a coherent way to switch
    // the behaviour off per instance while leaving the grammar in place.
    Expeditor::Config config;
    ASSERT_TRUE(config.ApplyFile(WithPool("aggregate_max_groups = 0\n")).ok());
    EXPECT_EQ(config.aggregate_max_groups, 0u);
}

// ---- `cores` (docs/inflight/in-progress/workplan-crosscore.md M6) --------------------------

TEST(ExpeditorConfigTest, CoresParsesAndDefaultsToOne) {
    Expeditor::Config config;
    EXPECT_EQ(config.cores, 1u);

    ASSERT_TRUE(config.ApplyFile(WithPool("cores = 4\n")).ok());
    EXPECT_EQ(config.cores, 4u);
}

TEST(ExpeditorConfigTest, ZeroCoresIsRefused) {
    // A database with no reactor is not a configuration, it is a typo.
    Expeditor::Config config;
    Status s = config.ApplyFile(WithPool("cores = 0\n"));
    EXPECT_EQ(s.code(), StatusCode::kInvalidArgument);
    EXPECT_EQ(config.cores, 1u) << "a refused value must not be half-applied";
}

TEST(ExpeditorConfigTest, MoreCoresThanTheCeilingIsRefusedNamingIt) {
    // kMaxCores is a hard ceiling: every per-core array is indexed by
    // core_id, so a core above it has no slot.
    Expeditor::Config config;
    Status s = config.ApplyFile(
        WithPool("cores = " + std::to_string(kMaxCores + 1) + "\n"));
    EXPECT_EQ(s.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(s.message().find(std::to_string(kMaxCores)), std::string::npos) << s.message();
}

TEST(ExpeditorConfigTest, ARetiredKeyIsRefusedByNameWithWhatReplacedIt) {
    // AT-S8. `peer_listeners` is the arrangement rather than an option, so
    // the key has no off position left to describe; and `in_doubt_ceiling_ms`
    // (AT-S6) was refused with its successor named *below* the unknown-key
    // check, which refused it first as merely unknown - the message was
    // unreachable until the retired keys were checked ahead of it. Each is
    // asserted by the words only its own message has.
    Expeditor::Config config;

    Status listeners = config.ApplyFile(WithPool("peer_listeners = on\n"));
    EXPECT_EQ(listeners.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(listeners.message().find("every core accepts on the port"), std::string::npos)
        << listeners.message();
    EXPECT_EQ(listeners.message().find("unknown config key"), std::string::npos)
        << listeners.message();

    Status in_doubt = config.ApplyFile(WithPool("in_doubt_ceiling_ms = 100\n"));
    EXPECT_EQ(in_doubt.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(in_doubt.message().find("lock_wait_fault_net_ms"), std::string::npos)
        << in_doubt.message();

    // AT-S9. `placement` chose the core that owned a relation and nothing
    // owns one; `range_size_ids` armed insert spreading, which went with
    // range ownership. The cells that pinned their shipped defaults and
    // their spellings went with them.
    Status placement = config.ApplyFile(WithPool("placement = namespace\n"));
    EXPECT_EQ(placement.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(placement.message().find("nothing to place"), std::string::npos)
        << placement.message();
    Status range_size = config.ApplyFile(WithPool("range_size_ids = 65536\n"));
    EXPECT_EQ(range_size.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(range_size.message().find("insert spreading"), std::string::npos)
        << range_size.message();

    // Neither is a key a file may set, and none of the known keys is retired.
    for (const auto& [key, why] : Expeditor::Config::RetiredConfigKeys()) {
        const auto known = Expeditor::Config::KnownConfigKeys();
        EXPECT_EQ(std::find(known.begin(), known.end(), key), known.end()) << key;
    }
}

TEST(ExpeditorConfigTest, BufferPoolFramesIsRequiredAndNonzero) {
    // BE-R3, the operator's ruling of 2026-10-07: the key is the pool's
    // maximum, required, with no default, and 0 is an error rather than
    // "unbounded". Each refusal names the key.
    {
        Expeditor::Config config;
        Status s = config.ApplyFile(ParseOk("cores = 1\n"));
        EXPECT_EQ(s.code(), StatusCode::kInvalidArgument);
        EXPECT_NE(s.message().find("buffer_pool_frames"), std::string::npos) << s.message();
        EXPECT_NE(s.message().find("required"), std::string::npos) << s.message();
    }
    {
        Expeditor::Config config;
        Status s = config.ApplyFile(ParseOk("buffer_pool_frames = 0\n"));
        EXPECT_EQ(s.code(), StatusCode::kInvalidArgument);
        EXPECT_NE(s.message().find("buffer_pool_frames"), std::string::npos) << s.message();
    }
    {
        Expeditor::Config config;
        ASSERT_TRUE(config.ApplyFile(ParseOk("buffer_pool_frames = 2048\n")).ok());
        EXPECT_EQ(config.buffer_pool_frames, 2048u);
    }
    // The door a server started with no config file meets: a `Config` it
    // built carries 0.
    EXPECT_EQ(CheckBufferPoolFrames(0).code(), StatusCode::kInvalidArgument);
    EXPECT_TRUE(CheckBufferPoolFrames(1).ok());
}

TEST(ExpeditorConfigTest, ExactlyTheCeilingIsAccepted) {
    Expeditor::Config config;
    ASSERT_TRUE(config.ApplyFile(WithPool("cores = " + std::to_string(kMaxCores) + "\n")).ok());
    EXPECT_EQ(config.cores, kMaxCores);
}

TEST(ExpeditorConfigTest, TcpKeepaliveDefaultsOnAndRefusesWhatTheKernelWouldNot) {
    // CN-10 U7, the operator's answer: on by default, one setting. 0 is the
    // off-switch; past Linux's `MAX_TCP_KEEPIDLE` is refused, not clamped.
    Expeditor::Config config;
    EXPECT_EQ(config.tcp_keepalive_s, kDefaultTcpKeepaliveS);
    EXPECT_EQ(kDefaultTcpKeepaliveS, 60u);

    ASSERT_TRUE(config.ApplyFile(WithPool("tcp_keepalive_s = 0\n")).ok());
    EXPECT_EQ(config.tcp_keepalive_s, 0u);
    ASSERT_TRUE(config.ApplyFile(WithPool("tcp_keepalive_s = 32767\n")).ok());
    EXPECT_EQ(config.tcp_keepalive_s, kMaxTcpKeepaliveS);

    Status past = config.ApplyFile(WithPool("tcp_keepalive_s = 32768\n"));
    EXPECT_EQ(past.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(past.message().find("MAX_TCP_KEEPIDLE"), std::string::npos) << past.message();
    EXPECT_EQ(config.tcp_keepalive_s, kMaxTcpKeepaliveS) << "a refused value changes nothing";
}

TEST(ExpeditorConfigTest, TheTransactionLifetimeCeilingDefaultsTo60sAndHasNoOffSwitch) {
    // AN-R14 (docs/spec/txn.md §1): the operator's 60 s, milliseconds in
    // the file, and 0 refused rather than read as "off".
    Expeditor::Config config;
    EXPECT_EQ(config.txn_lifetime_ceiling_ns, kDefaultTxnLifetimeCeilingNs);
    EXPECT_EQ(kDefaultTxnLifetimeCeilingNs, 60ULL * 1'000'000'000ULL);

    ASSERT_TRUE(config.ApplyFile(WithPool("txn_lifetime_ceiling_ms = 250\n")).ok());
    EXPECT_EQ(config.txn_lifetime_ceiling_ns, 250ULL * 1'000'000ULL);

    Status zero = config.ApplyFile(WithPool("txn_lifetime_ceiling_ms = 0\n"));
    EXPECT_EQ(zero.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(zero.message().find("no off-switch"), std::string::npos) << zero.message();
    EXPECT_EQ(config.txn_lifetime_ceiling_ns, 250ULL * 1'000'000ULL)
        << "a refused value changes nothing";

    // 18446744073710 ms is 448,384 ns past 2^64: unrefused, it would wrap
    // to a sub-millisecond ceiling that ends every transaction at once.
    Status wraps = config.ApplyFile(WithPool("txn_lifetime_ceiling_ms = 18446744073710\n"));
    EXPECT_EQ(wraps.code(), StatusCode::kInvalidArgument) << wraps.message();
    EXPECT_EQ(config.txn_lifetime_ceiling_ns, 250ULL * 1'000'000ULL);
}

TEST(ExpeditorConfigTest, TheAdvisoryWaitIsHeldWithinTheLifetimeCeiling) {
    // TXN-AC-001 Q4, Q5: 1,000 ms, and no longer than a transaction may live.
    constexpr std::uint64_t kMs = 1'000'000;
    Expeditor::Config config;
    EXPECT_EQ(config.Limits().advisory_lock_wait_ns, 1000 * kMs);
    EXPECT_EQ(config.Limits().txn_lifetime_ceiling_ns, kDefaultTxnLifetimeCeilingNs);
    // Unset, the default gives way to a ceiling below it: no refusal.
    ASSERT_TRUE(config.ApplyFile(WithPool("txn_lifetime_ceiling_ms = 250\n")).ok());
    EXPECT_EQ(config.Limits().advisory_lock_wait_ns, 250 * kMs);
    EXPECT_EQ(config.Limits().txn_lifetime_ceiling_ns, 250 * kMs);

    Expeditor::Config set;
    ASSERT_TRUE(set.ApplyFile(WithPool("advisory_lock_wait_ms = 60000\n")).ok());
    EXPECT_EQ(set.Limits().advisory_lock_wait_ns, 60000 * kMs);
    for (const char* text : {"advisory_lock_wait_ms = 0\n", "advisory_lock_wait_ms = 60001\n",
                             "advisory_lock_wait_ms = 500\ntxn_lifetime_ceiling_ms = 499\n",
                             "advisory_lock_wait_ms = 18446744073709551615\n"}) {
        Expeditor::Config fresh;
        const Status refused = fresh.ApplyFile(WithPool(text));
        EXPECT_EQ(refused.code(), StatusCode::kInvalidArgument) << text;
        EXPECT_NE(refused.message().find("advisory_lock_wait_ms"), std::string::npos)
            << refused.message();
    }
}

// Every interval key is held in nanoseconds and becomes a deadline, `now +
// interval`. A value whose nanoseconds wrap - or whose deadline would - is
// refused by name for each of them, not only for the lifetime ceiling:
// `lock_wait_fault_net_ms = 18446744073709551615` was accepted and made
// every lock wait's deadline already past.
TEST(ExpeditorConfigTest, AnIntervalTheNanosecondClockCannotHoldIsRefusedForEveryKey) {
    // The last value half the clock's range holds: 2^63 - 1 ns is
    // 9,223,372,036,854.775807 ms and 9,223,372,036,854,775.807 us.
    constexpr std::uint64_t kLastMs = 9'223'372'036'854ULL;
    constexpr std::uint64_t kLastUs = 9'223'372'036'854'775ULL;
    using Config = Expeditor::Config;
    struct Case {
        const char* key;
        const char* wraps;  // the product wraps
        const char* past_half;  // the product fits, `now + it` would not
        std::uint64_t last;  // the largest value admitted
        std::uint64_t Config::* field;
        std::uint64_t field_per_unit;  // what the field holds per unit written
    };
    const Case cases[] = {
        {"checkpoint_interval_ms", "18446744073710", "9223372036855", kLastMs,
         &Config::checkpoint_interval_ns, 1'000'000},
        {"lock_wait_fault_net_ms", "18446744073709551615", "9223372036855", kLastMs,
         &Config::lock_wait_fault_net_ns, 1'000'000},
        {"txn_lifetime_ceiling_ms", "18446744073710", "9223372036855", kLastMs,
         &Config::txn_lifetime_ceiling_ns, 1'000'000},
        // Held in milliseconds; `Start` makes the nanoseconds.
        {"cabin_optimizer_snapshot_interval_ms", "18446744073710", "9223372036855", kLastMs,
         &Config::cabin_optimizer_snapshot_interval_ms, 1},
        {"wal_drain_interval_us", "18446744073709552", "9223372036854776", kLastUs,
         &Config::wal_drain_interval_ns, 1'000},
        {"relaxed_flush_interval_us", "18446744073709552", "9223372036854776", kLastUs,
         &Config::relaxed_flush_interval_ns, 1'000},
    };
    for (const Case& c : cases) {
        // One below the first refused value is admitted, so the bound is
        // where it is written and not a value short of it.
        Config admitted;
        const Status taken = admitted.ApplyFile(
            WithPool(std::string(c.key) + " = " + std::to_string(c.last) + "\n"));
        EXPECT_TRUE(taken.ok()) << c.key << " = " << c.last << ": " << taken.message();
        EXPECT_EQ(admitted.*c.field, c.last * c.field_per_unit) << c.key;
        for (const char* value : {c.wraps, c.past_half}) {
            Expeditor::Config config;
            const Status refused =
                config.ApplyFile(WithPool(std::string(c.key) + " = " + value + "\n"));
            EXPECT_EQ(refused.code(), StatusCode::kInvalidArgument)
                << c.key << " = " << value << ": " << refused.message();
            EXPECT_NE(refused.message().find(c.key), std::string::npos) << refused.message();
        }
    }
    // A long interval that fits is taken as written.
    Expeditor::Config config;
    ASSERT_TRUE(config.ApplyFile(WithPool("lock_wait_fault_net_ms = 86400000\n")).ok());
    EXPECT_EQ(config.lock_wait_fault_net_ns, 86'400'000ULL * 1'000'000ULL);
}

// ---- DJ-S1: the connection cap and the idle-session timeout ---------------

TEST(ExpeditorConfigTest, TheConnectionCapAndTheIdleTimeoutAreOffUnlessSet) {
    // DJ-R1: a server configured with neither key refuses no connection and
    // closes none, which is the engine as it was.
    Expeditor::Config config;
    EXPECT_EQ(config.max_connections, 0u);
    EXPECT_EQ(config.idle_session_timeout_ns, 0u);
    EXPECT_EQ(config.ReservedAdminConnections(), 0u) << "no cap, so nothing is reserved";

    ASSERT_TRUE(config
                    .ApplyFile(WithPool("max_connections = 200\n"
                                        "idle_session_timeout_s = 1800\n"))
                    .ok());
    EXPECT_EQ(config.max_connections, 200u);
    EXPECT_EQ(config.idle_session_timeout_ns, 1800ULL * 1'000'000'000ULL);
    // With `auth = off` every session is `admin`, so the default reserve
    // applies to nobody and is none.
    EXPECT_EQ(config.ReservedAdminConnections(), 0u);

    // Either key at 0 is its off position, written out.
    ASSERT_TRUE(config
                    .ApplyFile(WithPool("max_connections = 0\n"
                                        "idle_session_timeout_s = 0\n"))
                    .ok());
    EXPECT_EQ(config.max_connections, 0u);
    EXPECT_EQ(config.idle_session_timeout_ns, 0u);
}

TEST(ExpeditorConfigTest, TheReserveActsOnlyBesideACapAndAGate) {
    // The default, three seats, in force where it can act: a cap to be
    // past and a gate that stamps the role it is for.
    Expeditor::Config config;
    ASSERT_TRUE(config
                    .ApplyFile(WithPool("max_connections = 100\n"
                                        "auth = scram\n"
                                        "users_file = /etc/kds/users\n"))
                    .ok());
    EXPECT_EQ(kDefaultReservedAdminConnections, 3u);
    EXPECT_EQ(config.ReservedAdminConnections(), 3u);

    ASSERT_TRUE(config.ApplyFile(WithPool("reserved_admin_connections = 5\n")).ok());
    EXPECT_EQ(config.ReservedAdminConnections(), 5u);
    ASSERT_TRUE(config.ApplyFile(WithPool("reserved_admin_connections = 0\n")).ok());
    EXPECT_EQ(config.ReservedAdminConnections(), 0u) << "0 reserves nothing, and says so";

    // **Named where it cannot act, it is refused, not ignored**: a reserve
    // that reserves nothing is a setting enforcing something other than
    // what was written.
    Expeditor::Config no_cap;
    Status uncapped = no_cap.ApplyFile(WithPool("reserved_admin_connections = 2\n"
                                                "auth = scram\n"
                                                "users_file = /etc/kds/users\n"));
    EXPECT_EQ(uncapped.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(uncapped.message().find("max_connections"), std::string::npos) << uncapped.message();

    Expeditor::Config no_gate;
    Status ungated = no_gate.ApplyFile(WithPool("max_connections = 100\n"
                                                "reserved_admin_connections = 2\n"));
    EXPECT_EQ(ungated.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(ungated.message().find("auth = off"), std::string::npos) << ungated.message();
}

TEST(ExpeditorConfigTest, TheConnectionKeysRefuseWhatTheyCannotKeep) {
    Expeditor::Config config;
    // DJ-Q4 (a): under the portal-idle timeout's 60 s the session timeout
    // would name a bound a session holding a portal does not get.
    Status under = config.ApplyFile(WithPool("idle_session_timeout_s = 59\n"));
    EXPECT_EQ(under.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(under.message().find("portal"), std::string::npos) << under.message();
    EXPECT_EQ(config.idle_session_timeout_ns, 0u) << "a refused value changes nothing";
    ASSERT_TRUE(config.ApplyFile(WithPool("idle_session_timeout_s = 60\n")).ok());
    EXPECT_EQ(config.idle_session_timeout_ns, 60ULL * 1'000'000'000ULL);

    // Seconds that do not fit the nanosecond clock.
    Status wraps = config.ApplyFile(WithPool("idle_session_timeout_s = 18446744074\n"));
    EXPECT_EQ(wraps.code(), StatusCode::kInvalidArgument) << wraps.message();
    EXPECT_EQ(config.idle_session_timeout_ns, 60ULL * 1'000'000'000ULL);

    Status many = config.ApplyFile(WithPool("max_connections = 1000001\n"));
    EXPECT_EQ(many.code(), StatusCode::kInvalidArgument);
    EXPECT_NE(many.message().find("max_connections"), std::string::npos) << many.message();
    EXPECT_EQ(config.max_connections, 0u);
    ASSERT_TRUE(config.ApplyFile(WithPool("max_connections = 1000000\n")).ok());
    EXPECT_EQ(config.max_connections, 1'000'000u);
}

TEST(ExpeditorConfigTest, TheAshKeysTakeTheirRangesAndRefuseOutsideThem) {
    // CJ's WE09 (workorder-cj-wait-events-ash.md §2.9).
    Expeditor::Config config;
    EXPECT_TRUE(config.ash_enabled);
    EXPECT_EQ(config.ash_interval_ms, 1000u);
    EXPECT_FALSE(config.ash_capture_arg_hash);
    ASSERT_TRUE(config.ApplyFile(WithPool("ash_enabled = off\nash_interval_ms = 250\n"
                                          "ash_capture_arg_hash = on\nash_ring_bytes_per_core = 2097152\n"))
                    .ok());
    EXPECT_FALSE(config.ash_enabled);
    EXPECT_EQ(config.ash_interval_ms, 250u);
    EXPECT_TRUE(config.ash_capture_arg_hash);
    EXPECT_EQ(config.ash_ring_bytes_per_core, 2097152u);
    for (const char* bad : {"ash_interval_ms = 99\n", "ash_interval_ms = 10001\n",
                            "ash_ring_bytes_per_core = 1024\n", "ash_ring_bytes_per_core = 67108865\n"}) {
        const Status s = config.ApplyFile(WithPool(bad));
        EXPECT_EQ(s.code(), StatusCode::kInvalidArgument) << bad;
    }
    EXPECT_EQ(config.ash_interval_ms, 250u) << "a refused value changes nothing";
}

TEST(ExpeditorConfigTest, TheAccessStatsBytesKeyTakesItsRangeAndRefusesZero) {
    // DA-Q8 (a), DA-Q12 (a): bytes a core's part; `access_statistics` is the
    // switch, so 0 is refused rather than read as off.
    Expeditor::Config config;
    EXPECT_EQ(config.access_stats_bytes_per_core, stats::AccessStats::kDefaultBytesPerCore);
    ASSERT_TRUE(config.ApplyFile(WithPool("access_stats_bytes_per_core = 112\n")).ok());
    EXPECT_EQ(config.access_stats_bytes_per_core, 112u);
    for (const char* bad : {"access_stats_bytes_per_core = 0\n",
                            "access_stats_bytes_per_core = 111\n",
                            "access_stats_bytes_per_core = 268435457\n"}) {
        const Status s = config.ApplyFile(WithPool(bad));
        EXPECT_EQ(s.code(), StatusCode::kInvalidArgument) << bad;
    }
    EXPECT_EQ(config.access_stats_bytes_per_core, 112u) << "a refused value changes nothing";
}

}  // namespace
}  // namespace kds::server
