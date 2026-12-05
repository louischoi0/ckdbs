// TOOL-AA-001-S1: kds::platform::inspect's readers on fixture trees (the
// order's R6: nothing here reads this host's /sys), and kds-inspect's exit
// statuses. Fixtures, under tests/fixtures/inspect/:
//   aarch64-hybrid-proot        captured by S0 (tool-aa-001-s0-census.md §6);
//   x86-lvm-nvme-synthetic      hand-written: an LVM volume on an NVMe
//                               partition, on an x86 hybrid CPU;
//   container-cpuset-synthetic  hand-written: a cgroup v2 cpuset, overlayfs.

#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "kds/platform/inspect/fact_table.hpp"
#include "kds/platform/inspect/readers.hpp"

namespace kds::platform::inspect {
namespace {

const std::string kFixtures = std::string(KDS_SOURCE_DIR) + "/tests/fixtures/inspect/";
const std::string kHybrid = kFixtures + "aarch64-hybrid-proot";
const std::string kLvm = kFixtures + "x86-lvm-nvme-synthetic";
const std::string kContainer = kFixtures + "container-cpuset-synthetic";

std::unique_ptr<FixtureSource> Open(const std::string& dir) {
    std::string error;
    auto source = FixtureSource::Open(dir, &error);
    EXPECT_NE(source, nullptr) << error;
    return source;
}

// The facts of `name` (and `layer` when given), in reader order.
std::vector<Fact> All(const std::vector<Fact>& facts, const std::string& name, const std::string& layer = {}) {
    std::vector<Fact> out;
    for (const Fact& f : facts) {
        if (f.name == name && (layer.empty() || f.layer == layer)) out.push_back(f);
    }
    return out;
}

Fact One(const std::vector<Fact>& facts, const std::string& name, const std::string& layer = {}) {
    const std::vector<Fact> found = All(facts, name, layer);
    EXPECT_EQ(found.size(), 1U) << name << " [" << layer << "]";
    return found.empty() ? Fact{} : found.front();
}

void ExpectRead(const Fact& f, const std::string& value) {
    EXPECT_EQ(f.status, FactStatus::kRead) << f.name << " <- " << f.source << " (" << f.note << ")";
    EXPECT_EQ(f.value, value) << f.name << " <- " << f.source;
}

void ExpectRefused(const Fact& f, int err) {
    EXPECT_EQ(f.status, FactStatus::kRefused) << f.name << " <- " << f.source;
    EXPECT_EQ(f.err, err) << f.name;
    EXPECT_TRUE(f.value.empty()) << f.name;
}

std::vector<Fact> EveryFixtureFact() {
    std::vector<Fact> all;
    for (const std::string& dir : {kHybrid, kLvm, kContainer}) {
        auto source = Open(dir);
        for (auto facts : {ReadHostFacts(*source, {}), ReadDeviceFacts(*source, "/data/kds"),
                           ReadDeviceFacts(*source, "/")}) {
            all.insert(all.end(), facts.begin(), facts.end());
        }
    }
    return all;
}

// ---- the record ----

TEST(InspectFactTable, NamesAreUniqueAndEveryPrintedFactHasARow) {
    std::set<std::string_view> names;
    for (const FactRow& row : kFactTable) EXPECT_TRUE(names.insert(row.name).second) << row.name;
    for (const Fact& f : EveryFixtureFact()) {
        const FactRow* row = FindFactRow(f.name);
        ASSERT_NE(row, nullptr) << f.name << " is printed but has no row (R5)";
        // A value the row's type does not parse is kept as text, with a note.
        if (f.kind != row->kind) EXPECT_FALSE(f.note.empty()) << f.name;
        EXPECT_FALSE(f.source.empty()) << f.name << ": every fact names its source (R3)";
        if (f.status != FactStatus::kRead) EXPECT_TRUE(f.value.empty()) << f.name << ": never defaulted";
    }
    EXPECT_NE(FindFactRow("host.cpu.12.cache.3.size"), nullptr);
    EXPECT_EQ(FindFactRow("host.cpu.capacity"), nullptr);
    EXPECT_EQ(FindFactRow("host.cpu.1.capacity.x"), nullptr);
}

TEST(InspectFact, CanonicalCpuList) {
    std::string out;
    ASSERT_TRUE(CanonicalCpuList("0,1,2,3", &out));
    EXPECT_EQ(out, "0-3");
    ASSERT_TRUE(CanonicalCpuList("8, 0-1,3\n", &out));
    EXPECT_EQ(out, "0-1,3,8");
    ASSERT_TRUE(CanonicalCpuList("", &out));
    EXPECT_EQ(out, "");
    EXPECT_FALSE(CanonicalCpuList("3-1", &out));
    EXPECT_FALSE(CanonicalCpuList("a", &out));
    EXPECT_FALSE(CanonicalCpuList("0-99999999", &out));
}

TEST(InspectFact, ErrnoNames) {
    EXPECT_EQ(ErrnoName(EACCES), "EACCES");
    EXPECT_EQ(ErrnoName(ENOSYS), "ENOSYS");
    EXPECT_EQ(ErrnoName(4000), "E4000");
}

// ---- the captured hybrid host (S0's census, row for row) ----

TEST(InspectHybridHost, CoreTypeIsThreeFactsFromTheirOwnSources) {  // F4
    auto source = Open(kHybrid);
    const std::vector<Fact> facts = ReadHostFacts(*source, {});
    ExpectRead(One(facts, "host.cpu.0.part"), "0xd80");
    ExpectRead(One(facts, "host.cpu.4.part"), "0xd81");
    ExpectRead(One(facts, "host.cpu.9.part"), "0xd82");
    ExpectRead(One(facts, "host.cpu.0.capacity"), "253");
    ExpectRead(One(facts, "host.cpu.6.capacity"), "653");
    ExpectRead(One(facts, "host.cpu.7.capacity"), "730");
    ExpectRead(One(facts, "host.cpu.9.capacity"), "1024");
    ExpectRead(One(facts, "host.cpu.7.cluster"), "7-8");
    EXPECT_EQ(One(facts, "host.cpu.types").status, FactStatus::kAbsent);
    ExpectRead(One(facts, "host.cpu.5.smt_siblings"), "5");
}

TEST(InspectHybridHost, TwoSourcesArePrintedTwice) {  // F3
    auto source = Open(kHybrid);
    const std::vector<Fact> facts = ReadHostFacts(*source, {});
    const std::vector<Fact> affinity = All(facts, "host.cpu.affinity");
    ASSERT_EQ(affinity.size(), 2U);
    EXPECT_EQ(affinity[0].source, "sched_getaffinity(2)");
    ExpectRead(affinity[0], "0-3");
    ExpectRead(affinity[1], "0-3");
    const std::vector<Fact> release = All(facts, "kernel.release");
    ASSERT_EQ(release.size(), 2U);
    ExpectRead(release[0], "6.17.0-PRoot-Distro");
    ExpectRefused(release[1], EACCES);
    ExpectRead(One(facts, "host.tracer"), "1");
}

TEST(InspectHybridHost, AnEnoentUnderARefusedDirectoryIsRefused) {  // F1
    auto source = Open(kHybrid);
    const std::vector<Fact> facts = ReadHostFacts(*source, {});
    ExpectRefused(One(facts, "host.numa.nodes"), EACCES);
    ExpectRefused(One(facts, "host.container.pid1_cgroup"), EACCES);
    ExpectRefused(One(facts, "host.dmi.sys_vendor"), EACCES);
    ExpectRefused(One(facts, "host.hypervisor.type"), EACCES);
    ExpectRefused(One(facts, "host.cgroup.cpu.max"), EACCES);
    for (const Fact& f : All(facts, "host.cgroup.v1.cpuset.cpus")) ExpectRefused(f, EACCES);
    // ...and an ENOENT under a directory that lists is absent.
    EXPECT_EQ(One(facts, "kernel.io_uring.disabled").status, FactStatus::kAbsent);
    EXPECT_EQ(All(facts, "host.container.marker")[0].status, FactStatus::kAbsent);
    EXPECT_EQ(One(facts, "host.cpu.3.caches").status, FactStatus::kAbsent);
    EXPECT_TRUE(AnyRefused(facts));
}

TEST(InspectHybridHost, UnknownAndMissingValuesAreAbsentNeverZero) {  // F5
    auto source = Open(kHybrid);
    const std::vector<Fact> facts = ReadHostFacts(*source, {});
    for (const char* name : {"host.cache.l1d.size", "host.cache.l2.size", "host.cache.l3.size"}) {
        EXPECT_EQ(One(facts, name).status, FactStatus::kAbsent) << name;
    }
    EXPECT_EQ(One(facts, "host.hugepages.free").status, FactStatus::kAbsent);
    ExpectRead(One(facts, "host.memory.total"), "11472020");
    EXPECT_EQ(One(facts, "host.memory.total").unit, "kB");
    ExpectRead(One(facts, "host.thp.mode"), "always");
    ExpectRead(One(facts, "host.rlimit.memlock.hard"), "65536");
    ExpectRead(One(facts, "host.cgroup.v1.cpuset_path"), "/moderate");
}

TEST(InspectHybridHost, TheIoUringSetupIsRefusedOrNotTried) {  // Q3
    auto source = Open(kHybrid);
    ExpectRefused(One(ReadHostFacts(*source, {}), "kernel.io_uring.setup"), ENOSYS);
    const Fact off = One(ReadHostFacts(*source, HostOptions{.io_uring_setup = false}), "kernel.io_uring.setup");
    EXPECT_EQ(off.status, FactStatus::kNotApplicable);
    EXPECT_EQ(off.note, "--no-setup");
}

TEST(InspectHybridDevice, TheFileSystemIsReadAndNothingBelowIt) {
    auto source = Open(kHybrid);
    const std::vector<Fact> facts = ReadDeviceFacts(*source, "/");
    ExpectRead(One(facts, "device.st_dev"), "254:63");
    ExpectRead(One(facts, "device.fs.type"), "f2fs");
    ExpectRead(One(facts, "device.fs.mount_options"), "rw,nosuid,nodev,noatime");
    EXPECT_NE(One(facts, "device.fs.super_options").value.find("fsync_mode=nobarrier"), std::string::npos);
    // F6: the mask lacks both bits.
    for (const char* name : {"device.dio.mem_align", "device.atomic_write.unit_max"}) {
        EXPECT_EQ(One(facts, name).status, FactStatus::kAbsent) << name;
    }
    ExpectRead(One(facts, "device.node"), "/sys/devices/virtual/block/dm-63");
    const Fact fua = One(facts, "device.queue.fua", "dm-63");
    ExpectRefused(fua, EACCES);
    EXPECT_NE(fua.note.find("/sys/devices/virtual/block/dm-63/queue"), std::string::npos) << fua.note;
    ExpectRefused(One(facts, "device.slaves"), EACCES);  // F2: one fact for the set
    ExpectRefused(One(facts, "device.mq"), EACCES);
    EXPECT_TRUE(All(facts, "device.mq.0.cpu_list").empty());
}

// ---- the hand-written LVM chain ----

TEST(InspectLvmDevice, TheChainIsReadLayerByLayer) {
    auto source = Open(kLvm);
    const std::vector<Fact> facts = ReadDeviceFacts(*source, "/data/kds");
    std::vector<std::string> layers;
    for (const Fact& f : All(facts, "device.node")) layers.push_back(f.layer);
    EXPECT_EQ(layers, (std::vector<std::string>{"dm-0", "nvme0n1p3", "nvme0n1"}));
    // The longest mount point holding the target, not "/".
    ExpectRead(One(facts, "device.fs.mount_point"), "/data");
    ExpectRead(One(facts, "device.fs.type"), "xfs");
    EXPECT_EQ(One(facts, "device.fs.type").note, "");  // the line's 253:0 is st_dev
    ExpectRead(One(facts, "device.dio.mem_align"), "4");
    ExpectRead(One(facts, "device.dio.offset_align"), "512");
    EXPECT_EQ(One(facts, "device.atomic_write.unit_min").status, FactStatus::kAbsent);

    ExpectRead(One(facts, "device.dm.name", "dm-0"), "vg0-data");
    ExpectRead(One(facts, "device.slaves", "dm-0"), "nvme0n1p3");
    ExpectRead(One(facts, "device.queue.fua", "dm-0"), "false");
    EXPECT_EQ(One(facts, "device.numa_node", "dm-0").status, FactStatus::kAbsent);

    ExpectRead(One(facts, "device.partition", "nvme0n1p3"), "3");
    EXPECT_EQ(One(facts, "device.queue.fua", "nvme0n1p3").status, FactStatus::kNotApplicable);

    ExpectRead(One(facts, "device.queue.fua", "nvme0n1"), "true");
    ExpectRead(One(facts, "device.queue.write_cache", "nvme0n1"), "write back");
    ExpectRead(One(facts, "device.queue.physical_block_size", "nvme0n1"), "4096");
    ExpectRead(One(facts, "device.queue.nr_requests", "nvme0n1"), "1023");
    ExpectRead(One(facts, "device.driver", "nvme0n1"), "nvme");
    ExpectRead(One(facts, "device.model", "nvme0n1"), "Synthetic NVMe 1TB");
    ExpectRead(One(facts, "device.mq", "nvme0n1"), "0 1");
    ExpectRead(One(facts, "device.mq.1.cpu_list", "nvme0n1"), "1");
    ExpectRead(One(facts, "device.irqs", "nvme0n1"), "130 131 132");
    ExpectRead(One(facts, "device.irq.130.affinity", "nvme0n1"), "0-1");
    EXPECT_FALSE(AnyRefused(facts));
}

// TOOL-AA-001-S2: on PRoot, `/tmp`'s mount line reads tmpfs 0:34 while
// stat(2) gives the f2fs root's 254:63. The fixture's stat answers 253:0 for
// every path, so `/` (an ext4 line on 259:2) is that case: both are reported,
// the line's facts naming the disagreement, and neither is chosen.
TEST(InspectLvmDevice, AMountLineThatIsNotTheStatDeviceSaysSo) {
    auto source = Open(kLvm);
    const std::vector<Fact> facts = ReadDeviceFacts(*source, "/");
    ExpectRead(One(facts, "device.st_dev"), "253:0");
    for (const char* name : {"device.fs.type", "device.fs.source", "device.fs.mount_point",
                             "device.fs.mount_options", "device.fs.super_options"}) {
        EXPECT_EQ(One(facts, name).status, FactStatus::kRead) << name;
        EXPECT_EQ(One(facts, name).note, "this line's device 259:2 is not stat(2)'s st_dev 253:0") << name;
    }
    ExpectRead(One(facts, "device.fs.type"), "ext4");
    ExpectRead(One(facts, "device.node", "dm-0"), "/sys/devices/virtual/block/dm-0");
}

TEST(InspectLvmHost, X86TypesCachesAndTheHypervisorFlag) {
    auto source = Open(kLvm);
    const std::vector<Fact> facts = ReadHostFacts(*source, {});
    ExpectRead(One(facts, "host.cpu.types"), "intel_atom_0 intel_core_0");
    ExpectRead(One(facts, "host.cpu.types.intel_atom_0.cpus"), "1");
    EXPECT_EQ(One(facts, "host.cpu.0.part").status, FactStatus::kAbsent);  // F4: no Arm part on x86
    ExpectRead(One(facts, "host.cpu.0.cache.0.size"), "49152");
    ExpectRead(One(facts, "host.cpu.0.cache.3.size"), "31457280");
    ExpectRead(One(facts, "host.cpu.0.cache.3.shared_cpus"), "0-1");
    ExpectRead(One(facts, "host.hypervisor.cpu_flag"), "true");
}

// ---- the hand-written container ----

TEST(InspectContainerHost, TheCgroupCpusetAndLimitsAreRead) {
    auto source = Open(kContainer);
    const std::vector<Fact> facts = ReadHostFacts(*source, {});
    ExpectRead(One(facts, "host.cgroup.path"), "/");
    ExpectRead(One(facts, "host.cgroup.cpuset.cpus.effective"), "2-3");
    ExpectRead(One(facts, "host.cgroup.cpu.max"), "200000 100000");
    ExpectRead(One(facts, "host.cgroup.memory.max"), "1073741824");
    EXPECT_EQ(One(facts, "host.cgroup.v1.cpuset.cpus").status, FactStatus::kNotApplicable);
    ExpectRead(All(facts, "host.cpu.affinity")[0], "2-3");
    const std::vector<Fact> markers = All(facts, "host.container.marker");
    ASSERT_EQ(markers.size(), 2U);
    EXPECT_EQ(markers[0].status, FactStatus::kAbsent);
    ExpectRead(markers[1], "true");
    ExpectRead(One(facts, "host.container.pid1_cgroup"), "0::/");
    const Fact hard = One(facts, "host.rlimit.memlock.hard");
    ExpectRead(hard, "unlimited");
    EXPECT_EQ(hard.kind, ValueKind::kString);
    EXPECT_TRUE(hard.unit.empty());
    EXPECT_FALSE(AnyRefused(facts));
}

TEST(InspectContainerDevice, ASetDioBitWithZeroAlignmentsIsNotSupported) {  // F6
    auto source = Open(kContainer);
    const std::vector<Fact> facts = ReadDeviceFacts(*source, "/");
    ExpectRead(One(facts, "device.fs.type"), "overlay");
    const Fact mem = One(facts, "device.dio.mem_align");
    EXPECT_EQ(mem.status, FactStatus::kNotApplicable);
    EXPECT_NE(mem.note.find("not supported"), std::string::npos);
    EXPECT_EQ(One(facts, "device.node").status, FactStatus::kAbsent);  // not a block device
}

// ---- JSON, diff and the tool ----

TEST(InspectRecord, JsonRoundTripsAndDiffNamesEachChange) {
    auto source = Open(kHybrid);
    const std::vector<Fact> facts = ReadHostFacts(*source, {});
    std::vector<Fact> back;
    std::string error;
    ASSERT_TRUE(ParseJson(FormatJson("host", facts), &back, &error)) << error;
    ASSERT_EQ(back.size(), facts.size());
    for (std::size_t i = 0; i < facts.size(); ++i) {
        EXPECT_EQ(back[i].name, facts[i].name);
        EXPECT_EQ(back[i].status, facts[i].status);
        EXPECT_EQ(back[i].err, facts[i].err);
        EXPECT_EQ(back[i].value, facts[i].value) << facts[i].name;
        EXPECT_EQ(back[i].note, facts[i].note);
    }
    EXPECT_TRUE(DiffFacts(facts, back).empty());

    std::vector<Fact> changed = back;
    changed[0].value = "6.18";
    changed.pop_back();
    Fact added = facts[1];
    added.source = "elsewhere";
    changed.push_back(added);
    const std::vector<std::string> lines = DiffFacts(facts, changed);
    ASSERT_EQ(lines.size(), 3U);
    std::multiset<char> marks;
    for (const std::string& l : lines) marks.insert(l[0]);
    EXPECT_EQ(marks, (std::multiset<char>{'~', '-', '+'}));

    EXPECT_FALSE(ParseJson("{\"schema\": 2, \"facts\": []}", &back, &error));
    EXPECT_FALSE(ParseJson("[", &back, &error));
    EXPECT_FALSE(ParseJson("{\"schema\": 1, \"facts\": [{\"name\": \"x\"}]}", &back, &error));
}

TEST(InspectFixture, AMissingManifestIsAnError) {
    std::string error;
    EXPECT_EQ(FixtureSource::Open(kFixtures + "no-such-fixture", &error), nullptr);
    EXPECT_NE(error.find("manifest.tsv"), std::string::npos);
}

// The suite's temporary directory, where TMPDIR puts it.
std::string TempDir() {
    const char* tmp = std::getenv("TMPDIR");
    return tmp != nullptr ? tmp : "/tmp";
}

int RunTool(const std::string& args) {
    const int rc = std::system((std::string(KDS_INSPECT_BIN) + " " + args + " > /dev/null 2>&1").c_str());
    return WIFEXITED(rc) ? WEXITSTATUS(rc) : -1;
}

TEST(InspectTool, ExitStatusTellsRefusedFromNothingToRead) {
    EXPECT_EQ(RunTool("host --fixture=" + kHybrid), 2);
    EXPECT_EQ(RunTool("device / --fixture=" + kHybrid + " --format=json"), 2);
    EXPECT_EQ(RunTool("host --fixture=" + kContainer), 0);
    EXPECT_EQ(RunTool("device /data/kds --fixture=" + kLvm), 0);
    EXPECT_EQ(RunTool("host --format=xml"), 3);
    EXPECT_EQ(RunTool("frobnicate"), 3);
}

TEST(InspectTool, DiffOfTwoSavedRecords) {
    const std::string dir = TempDir();
    const std::string a = dir + "/kds_inspect_test_a." + std::to_string(::getpid()) + ".json";
    const std::string b = dir + "/kds_inspect_test_b." + std::to_string(::getpid()) + ".json";
    const std::string tool = KDS_INSPECT_BIN;
    ASSERT_EQ(std::system((tool + " host --format=json --fixture=" + kContainer + " > " + a).c_str()), 0);
    ASSERT_EQ(std::system((tool + " host --format=json --no-setup --fixture=" + kContainer + " > " + b).c_str()), 0);
    EXPECT_EQ(RunTool("diff " + a + " " + a), 0);
    EXPECT_EQ(RunTool("diff " + a + " " + b), 1);
    EXPECT_EQ(RunTool("diff " + a + " " + dir + "/kds_inspect_no_such.json"), 3);
    std::remove(a.c_str());
    std::remove(b.c_str());
}

TEST(InspectTool, ConfigReadsEachPathItNames) {
    const std::string conf = TempDir() + "/kds_inspect_test." + std::to_string(::getpid()) + ".conf";
    {
        std::ofstream out(conf);
        out << "data_file = /var/lib/kds/kds.db\ncores = 2\nreactor_cpus = 2,3\n";
    }
    EXPECT_EQ(RunTool("config " + conf + " --fixture=" + kContainer), 0);
    EXPECT_EQ(RunTool("config " + conf + ".missing --fixture=" + kContainer), 3);
    std::remove(conf.c_str());
}

}  // namespace
}  // namespace kds::platform::inspect
