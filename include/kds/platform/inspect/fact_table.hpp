#pragma once

// The fact list (TOOL-AA-001 §1): every name a reader may print, with its
// type, unit, source and reader. IO-AD-001 and HOST-AA-001 add rows;
// nothing else adds names, and a name here is an interface (R5).
//
// A name component `<n>` stands for one dotted component a reader fills in
// (a CPU number, a queue index, a type or size directory's name). The rows
// were fixed by the S0 census (`instructions/v3.6.0/tool-aa-001-s0-census.md`
// §4, F7).

#include <cstddef>
#include <span>
#include <string_view>

#include "kds/platform/inspect/fact.hpp"

namespace kds::platform::inspect {

enum class Reader : std::uint8_t { kDevice, kHost, kConfig };

struct FactRow {
    std::string_view name;
    ValueKind kind;
    std::string_view unit;
    std::string_view source;  // where the value comes from; `<node>` is the layer's sysfs node
    Reader reader;
};

namespace detail {
using enum ValueKind;
inline constexpr Reader D = Reader::kDevice;
inline constexpr Reader H = Reader::kHost;
inline constexpr Reader C = Reader::kConfig;
// clang-format off
inline constexpr FactRow kFactTable[] = {
    // ---- device: the file system ----
    {"device.path",                    kString,  "",      "realpath(3) of the target", D},
    {"device.st_dev",                  kString,  "",      "stat(2) st_dev, <major>:<minor>", D},
    {"device.fs.type",                 kString,  "",      "/proc/self/mountinfo", D},
    {"device.fs.source",               kString,  "",      "/proc/self/mountinfo", D},
    {"device.fs.mount_point",          kString,  "",      "/proc/self/mountinfo", D},
    {"device.fs.mount_options",        kString,  "",      "/proc/self/mountinfo, per-mount options", D},
    {"device.fs.super_options",        kString,  "",      "/proc/self/mountinfo, super options", D},
    {"device.dio.mem_align",           kInt,     "bytes", "statx(2) STATX_DIOALIGN", D},
    {"device.dio.offset_align",        kInt,     "bytes", "statx(2) STATX_DIOALIGN", D},
    {"device.atomic_write.unit_min",   kInt,     "bytes", "statx(2) STATX_WRITE_ATOMIC", D},
    {"device.atomic_write.unit_max",   kInt,     "bytes", "statx(2) STATX_WRITE_ATOMIC", D},
    // ---- device: each layer of the chain ----
    {"device.node",                    kString,  "",      "/sys/dev/block/<major>:<minor>, resolved", D},
    {"device.slaves",                  kString,  "",      "<node>/slaves (listing)", D},
    {"device.partition",               kInt,     "",      "<node>/partition", D},
    {"device.dm.name",                 kString,  "",      "<node>/dm/name", D},
    {"device.queue.fua",               kBool,    "",      "<node>/queue/fua", D},
    {"device.queue.write_cache",       kString,  "",      "<node>/queue/write_cache", D},
    {"device.queue.logical_block_size",  kInt,   "bytes", "<node>/queue/logical_block_size", D},
    {"device.queue.physical_block_size", kInt,   "bytes", "<node>/queue/physical_block_size", D},
    {"device.queue.minimum_io_size",   kInt,     "bytes", "<node>/queue/minimum_io_size", D},
    {"device.queue.optimal_io_size",   kInt,     "bytes", "<node>/queue/optimal_io_size", D},
    {"device.queue.rotational",        kBool,    "",      "<node>/queue/rotational", D},
    {"device.queue.nr_requests",       kInt,     "",      "<node>/queue/nr_requests", D},
    {"device.queue.discard_granularity", kInt,   "bytes", "<node>/queue/discard_granularity", D},
    {"device.queue.zoned",             kString,  "",      "<node>/queue/zoned", D},
    {"device.numa_node",               kInt,     "",      "<node>/device/numa_node", D},
    {"device.model",                   kString,  "",      "<node>/device/model", D},
    {"device.vendor",                  kString,  "",      "<node>/device/vendor", D},
    {"device.driver",                  kString,  "",      "<node>/device/driver, resolved", D},
    {"device.mq",                      kString,  "",      "<node>/mq (listing)", D},
    {"device.mq.<n>.cpu_list",         kCpuList, "",      "<node>/mq/<n>/cpu_list", D},
    {"device.irqs",                    kString,  "",      "msi_irqs of <node>/device or its parent (listing)", D},
    {"device.irq.<n>.affinity",        kCpuList, "",      "/proc/irq/<n>/smp_affinity_list", D},
    // ---- kernel interfaces ----
    {"kernel.release",                 kString,  "",      "uname(2); /proc/sys/kernel/osrelease", H},
    {"kernel.version",                 kString,  "",      "/proc/version", H},
    {"kernel.io_uring.disabled",       kInt,     "",      "/proc/sys/kernel/io_uring_disabled", H},
    {"kernel.io_uring.group",          kInt,     "",      "/proc/sys/kernel/io_uring_group", H},
    {"kernel.io_uring.setup",          kBool,    "",      "io_uring_setup(2), 8 entries, closed at once", H},
    // ---- host: CPUs ----
    {"host.cpu.affinity",              kCpuList, "",      "sched_getaffinity(2); /proc/self/status Cpus_allowed_list", H},
    {"host.cpu.online",                kCpuList, "",      "/sys/devices/system/cpu/online", H},
    {"host.cpu.possible",              kCpuList, "",      "/sys/devices/system/cpu/possible", H},
    {"host.cpu.present",               kCpuList, "",      "/sys/devices/system/cpu/present", H},
    {"host.cpu.offline",               kCpuList, "",      "/sys/devices/system/cpu/offline", H},
    {"host.cpu.isolated",              kCpuList, "",      "/sys/devices/system/cpu/isolated", H},
    {"host.cpu.smt.control",           kString,  "",      "/sys/devices/system/cpu/smt/control", H},
    {"host.cpu.smt.active",            kBool,    "",      "/sys/devices/system/cpu/smt/active", H},
    {"host.cpu.types",                 kString,  "",      "/sys/devices/system/cpu/types (listing)", H},
    {"host.cpu.types.<n>.cpus",        kCpuList, "",      "/sys/devices/system/cpu/types/<n>/cpulist", H},
    {"host.cpu.<n>.smt_siblings",      kCpuList, "",      "cpu<n>/topology/thread_siblings_list", H},
    {"host.cpu.<n>.core_cpus",         kCpuList, "",      "cpu<n>/topology/core_cpus_list", H},
    {"host.cpu.<n>.cluster",           kCpuList, "",      "cpu<n>/topology/cluster_cpus_list", H},
    {"host.cpu.<n>.core_id",           kInt,     "",      "cpu<n>/topology/core_id", H},
    {"host.cpu.<n>.package",           kInt,     "",      "cpu<n>/topology/physical_package_id", H},
    {"host.cpu.<n>.capacity",          kInt,     "",      "cpu<n>/cpu_capacity", H},
    {"host.cpu.<n>.online",            kBool,    "",      "cpu<n>/online", H},
    {"host.cpu.<n>.implementer",       kString,  "",      "/proc/cpuinfo CPU implementer", H},
    {"host.cpu.<n>.part",              kString,  "",      "/proc/cpuinfo CPU part", H},
    {"host.cpu.<n>.of_node.compatible", kString, "",      "cpu<n>/of_node/compatible", H},
    {"host.cpu.<n>.caches",            kString,  "",      "cpu<n>/cache (listing)", H},
    {"host.cpu.<n>.cache.<n>.level",   kInt,     "",      "cpu<n>/cache/<index>/level", H},
    {"host.cpu.<n>.cache.<n>.type",    kString,  "",      "cpu<n>/cache/<index>/type", H},
    {"host.cpu.<n>.cache.<n>.size",    kInt,     "bytes", "cpu<n>/cache/<index>/size", H},
    {"host.cpu.<n>.cache.<n>.line_size", kInt,   "bytes", "cpu<n>/cache/<index>/coherency_line_size", H},
    {"host.cpu.<n>.cache.<n>.shared_cpus", kCpuList, "",  "cpu<n>/cache/<index>/shared_cpu_list", H},
    {"host.cache.l1d.size",            kInt,     "bytes", "sysconf(_SC_LEVEL1_DCACHE_SIZE)", H},
    {"host.cache.l1d.line_size",       kInt,     "bytes", "sysconf(_SC_LEVEL1_DCACHE_LINESIZE)", H},
    {"host.cache.l2.size",             kInt,     "bytes", "sysconf(_SC_LEVEL2_CACHE_SIZE)", H},
    {"host.cache.l3.size",             kInt,     "bytes", "sysconf(_SC_LEVEL3_CACHE_SIZE)", H},
    // ---- host: NUMA and memory ----
    {"host.numa.nodes",                kString,  "",      "/sys/devices/system/node (listing)", H},
    {"host.numa.<n>.cpus",             kCpuList, "",      "/sys/devices/system/node/<n>/cpulist", H},
    {"host.numa.<n>.mem_total",        kInt,     "kB",    "/sys/devices/system/node/<n>/meminfo MemTotal", H},
    {"host.numa.mems_allowed",         kCpuList, "",      "/proc/self/status Mems_allowed_list", H},
    {"host.memory.total",              kInt,     "kB",    "/proc/meminfo MemTotal", H},
    {"host.page_size",                 kInt,     "bytes", "sysconf(_SC_PAGESIZE)", H},
    {"host.thp.mode",                  kString,  "",      "/sys/kernel/mm/transparent_hugepage/enabled", H},
    {"host.hugepages.free",            kInt,     "pages", "/proc/meminfo HugePages_Free", H},
    {"host.hugepages.sizes",           kString,  "",      "/sys/kernel/mm/hugepages (listing)", H},
    {"host.hugepages.<n>.free",        kInt,     "pages", "/sys/kernel/mm/hugepages/<n>/free_hugepages", H},
    {"host.rlimit.memlock.soft",       kInt,     "bytes", "getrlimit(RLIMIT_MEMLOCK)", H},
    {"host.rlimit.memlock.hard",       kInt,     "bytes", "getrlimit(RLIMIT_MEMLOCK)", H},
    // ---- host: cgroups ----
    {"host.cgroup.path",               kString,  "",      "/proc/self/cgroup, the 0:: line", H},
    {"host.cgroup.v1.cpuset_path",     kString,  "",      "/proc/self/cgroup, the cpuset line", H},
    {"host.cgroup.cpuset.cpus.effective", kCpuList, "",   "/sys/fs/cgroup/<path>/cpuset.cpus.effective", H},
    {"host.cgroup.cpuset.mems.effective", kCpuList, "",   "/sys/fs/cgroup/<path>/cpuset.mems.effective", H},
    {"host.cgroup.cpu.max",            kString,  "",      "/sys/fs/cgroup/<path>/cpu.max", H},
    {"host.cgroup.memory.max",         kString,  "",      "/sys/fs/cgroup/<path>/memory.max", H},
    {"host.cgroup.v1.cpuset.cpus",     kCpuList, "",      "/sys/fs/cgroup/cpuset/<path>/cpuset.effective_cpus; /dev/cpuset/<path>/effective_cpus", H},
    // ---- host: what the process runs under, as reported ----
    {"host.container.marker",          kBool,    "",      "/.dockerenv; /run/.containerenv", H},
    {"host.container.pid1_cgroup",     kString,  "",      "/proc/1/cgroup", H},
    {"host.tracer",                    kInt,     "",      "/proc/self/status TracerPid", H},
    {"host.hypervisor.type",           kString,  "",      "/sys/hypervisor/type", H},
    {"host.hypervisor.cpu_flag",       kBool,    "",      "/proc/cpuinfo flags, hypervisor", H},
    {"host.dmi.sys_vendor",            kString,  "",      "/sys/class/dmi/id/sys_vendor", H},
    {"host.devicetree.compatible",     kString,  "",      "/sys/firmware/devicetree/base/compatible", H},
    // ---- config: the values `kds-inspect config` reads from a kds.conf ----
    {"config.file",                    kString,  "",      "the config path", C},
    {"config.data_file",               kString,  "",      "kds.conf data_file", C},
    {"config.wal_dir",                 kString,  "",      "kds.conf wal_dir, else <data_file>.wal", C},
    {"config.cores",                   kInt,     "",      "kds.conf cores", C},
    {"config.reactor_cpus",            kCpuList, "",      "kds.conf reactor_cpus", C},
};
// clang-format on
}  // namespace detail

inline constexpr std::span<const FactRow> kFactTable{detail::kFactTable};

// The row a concrete name matches (`host.cpu.7.capacity` matches
// `host.cpu.<n>.capacity`), or null.
const FactRow* FindFactRow(std::string_view name);

}  // namespace kds::platform::inspect
