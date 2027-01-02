// The server binary's command line (AUDIT_001 05-4, 05-5), run as an operator
// runs it: what a flag accepts, and what `--add-user` leaves on disk. No cell
// starts a server - each command line ends at its refusal or at the user's line.

#include <sys/wait.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include <gtest/gtest.h>

#include "kds/server/auth.hpp"

namespace kds::server {
namespace {

namespace fs = std::filesystem;

class ServerFlagsTest : public ::testing::Test {
protected:
    void SetUp() override {
        char name[] = "/tmp/kds-flags-XXXXXX";
        ASSERT_NE(::mkdtemp(name), nullptr);
        dir_ = name;
    }
    void TearDown() override { fs::remove_all(dir_); }

    std::string Read(const fs::path& path) {
        std::ifstream in(path);
        std::ostringstream text;
        text << in.rdbuf();
        return text.str();
    }

    // Exit status; what the binary printed is `said_`.
    int Run(const std::string& args, const std::string& input = "") {
        std::ofstream(dir_ / "in") << input;
        const std::string out = (dir_ / "out").string();
        const int rc = std::system(("timeout 20 " + std::string(KDS_SERVER_BIN) + " " + args +
                                    " < " + (dir_ / "in").string() + " > " + out + " 2>&1")
                                       .c_str());
        said_ = Read(out);
        return WIFEXITED(rc) ? WEXITSTATUS(rc) : -1;
    }

    fs::path dir_;
    std::string said_;
};

TEST_F(ServerFlagsTest, ANumberFlagTakesAWholeNumberOnly) {
    const std::string data = " " + (dir_ / "kds.db").string();
    for (const char* flag : {"--port", "--debug-text-port"}) {
        for (const char* text : {"5432abc", "-1", "0", "65536", "+80"}) {
            EXPECT_EQ(Run(std::string(flag) + " " + text + data), EXIT_FAILURE);
            EXPECT_NE(said_.find(std::string(flag) + " must be 1..65535"), std::string::npos)
                << flag << " " << text << ": " << said_;
        }
    }
    for (const char* text : {"-5", "12x", "0"}) {
        EXPECT_EQ(Run("--restore-from /nonexistent --restore-target " + std::string(text) + data),
                  EXIT_FAILURE);
        EXPECT_NE(said_.find("--restore-target is an lsn or 'latest'"), std::string::npos)
            << text << ": " << said_;
    }
    EXPECT_EQ(Run("--config"), EXIT_FAILURE);
    EXPECT_NE(said_.find("missing value for --config"), std::string::npos) << said_;
    EXPECT_FALSE(fs::exists(dir_ / "kds.db"));
}

TEST_F(ServerFlagsTest, AddUserRunsBesideNoRestore) {
    EXPECT_EQ(Run("--restore-from /nonexistent --add-user bob " + (dir_ / "kds.db").string()),
              EXIT_FAILURE);
    EXPECT_NE(said_.find("--add-user runs alone"), std::string::npos) << said_;
}

#if KDS_WITH_TLS
TEST_F(ServerFlagsTest, AUserIsAddedOnALineOfItsOwnBehindAnUnendedOne) {
    const fs::path users = dir_ / "users";
    const std::string file = " --users-file " + users.string();
    ASSERT_EQ(Run("--add-user alice" + file, "pw\npw\n"), EXIT_SUCCESS) << said_;
    std::string text = Read(users);
    ASSERT_EQ(text.back(), '\n');
    text.pop_back();  // as an editor that ends no last line leaves it
    std::ofstream(users, std::ios::trunc) << text;
    ASSERT_EQ(Run("--add-user bob" + file, "pw\npw\n"), EXIT_SUCCESS) << said_;
    auto store = FileCredentialStore::Parse(Read(users), users.string());
    ASSERT_TRUE(store.ok()) << store.status().message();
    EXPECT_TRUE(store.value().Has("alice"));
    EXPECT_TRUE(store.value().Has("bob"));
}
#endif

}  // namespace
}  // namespace kds::server
