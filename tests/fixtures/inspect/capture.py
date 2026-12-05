#!/usr/bin/env python3
"""TOOL-AA-001 S0 census: read every source of the order's section 3 as this
process's user and print one line per source: status, name, source, value.

Read-only, except the one io_uring_setup that makes a ring and closes it.
status: read | refused(<errno name>) | absent
Usage: capture.py <path> [--fixture <dir>]
  <path>   the directory whose file system and device chain are read
  <dir>    an existing directory; receives root/<source path> and manifest.tsv, nothing else
"""
import ctypes, errno, glob, os, platform, re, resource, sys

rows = []

def rec(name, source, status, value="", kind="call", raw=None):
    rows.append((name, source, status, value, kind, raw))

def err(e):
    return f"refused({errno.errorcode.get(e, e)})"

def rd(name, path):
    try:
        with open(path) as f:
            v = f.read().strip()
        rec(name, path, "read", v.replace("\n", " | ")[:240], "file", v)
        return v
    except (FileNotFoundError, NotADirectoryError):
        rec(name, path, "absent", "", "file")
    except OSError as e:
        rec(name, path, err(e.errno), "", "file")
    return None

def ls(name, path):
    try:
        v = sorted(os.listdir(path))
        rec(name, path, "read", " ".join(v)[:240], "dir", v)
        return v
    except (FileNotFoundError, NotADirectoryError):
        rec(name, path, "absent", "", "dir")
    except OSError as e:
        rec(name, path, err(e.errno), "", "dir")
    return None

target = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else ".")
libc = ctypes.CDLL(None, use_errno=True)
arm = platform.machine() == "aarch64"

# ---- device ----
mnt = None
with open("/proc/self/mountinfo") as f:
    for line in f:
        p = line.split()
        mp = p[4]
        if (target == mp or target.startswith(mp.rstrip("/") + "/")) and (mnt is None or len(mp) >= len(mnt[4])):
            mnt = p  # >=: a later mount on the same point shadows the earlier
sep = mnt.index("-")
# kind "derived": parsed from the mountinfo line the fixture keeps as a file, so no manifest row
rec("device.fs.type", "/proc/self/mountinfo", "read", mnt[sep + 1], "derived")
rec("device.fs.source", "/proc/self/mountinfo", "read", mnt[sep + 2], "derived")
rec("device.fs.majmin", "/proc/self/mountinfo", "read", mnt[2], "derived")
rec("device.fs.mount_options", "/proc/self/mountinfo", "read", mnt[5], "derived")
rec("device.fs.super_options", "/proc/self/mountinfo", "read", mnt[sep + 3][:240], "derived")

st = os.stat(target)
majmin = f"{os.major(st.st_dev)}:{os.minor(st.st_dev)}"
rec("device.st_dev", "stat(2)", "read", majmin)

buf = (ctypes.c_ubyte * 256)()
r = libc.syscall(291 if arm else 332, -100, target.encode(), 0, 0x2000 | 0x10000, ctypes.byref(buf))
if r != 0:
    rec("device.statx", "statx(2)", err(ctypes.get_errno()))
else:
    b = bytes(buf)
    u32 = lambda o: int.from_bytes(b[o:o + 4], "little")
    mask = u32(0)
    rec("device.statx.mask", "statx(2) stx_mask", "read", hex(mask))
    for nm, fld, off, bit in [("device.dio.mem_align", "stx_dio_mem_align", 0x98, 0x2000),
                              ("device.dio.offset_align", "stx_dio_offset_align", 0x9C, 0x2000),
                              ("device.atomic_write.unit_min", "stx_atomic_write_unit_min", 0xA8, 0x10000),
                              ("device.atomic_write.unit_max", "stx_atomic_write_unit_max", 0xAC, 0x10000)]:
        rec(nm, f"statx(2) {fld}", "read" if mask & bit else "absent", u32(off) if mask & bit else "")

ls("device.sys_dev_block", "/sys/dev/block")
real = None
try:
    real = os.path.realpath(f"/sys/dev/block/{majmin}", strict=True)
    rec("device.sysfs_node", f"/sys/dev/block/{majmin}", "read", real)
except FileNotFoundError:
    rec("device.sysfs_node", f"/sys/dev/block/{majmin}", "absent")
except OSError as e:
    rec("device.sysfs_node", f"/sys/dev/block/{majmin}", err(e.errno))
ls("device.sys_block", "/sys/block")
ls("device.sys_class_block", "/sys/class/block")
# the kernel's name for the device (dm-3), not the mount source's (/dev/mapper/vg-lv)
name = os.path.basename(real or mnt[sep + 2])
for base in [f"/sys/block/{name}", f"/sys/class/block/{name}", f"/sys/devices/virtual/block/{name}"]:
    rd("device.layer.dm_name", f"{base}/dm/name")
    ls("device.layer.slaves", f"{base}/slaves")
    for q in ["fua", "write_cache", "logical_block_size", "physical_block_size", "minimum_io_size",
              "optimal_io_size", "rotational", "nr_requests", "discard_granularity", "zoned"]:
        rd(f"device.queue.{q}", f"{base}/queue/{q}")
    rd("device.numa_node", f"{base}/device/numa_node")
    ls("device.mq", f"{base}/mq")
    rd("device.mq.0.cpu_list", f"{base}/mq/0/cpu_list")
    rd("device.model", f"{base}/device/model")
    rd("device.vendor", f"{base}/device/vendor")
    ls("device.msi_irqs", f"{base}/device/msi_irqs")
rd("device.irq.interrupts", "/proc/interrupts")
ls("device.irq.dir", "/proc/irq")
rd("device.irq.1.smp_affinity_list", "/proc/irq/1/smp_affinity_list")

# ---- kernel interfaces ----
rd("kernel.release", "/proc/sys/kernel/osrelease")
rec("kernel.uname.release", "uname(2)", "read", platform.release())
rd("kernel.version", "/proc/version")
rd("kernel.io_uring_disabled", "/proc/sys/kernel/io_uring_disabled")
rd("kernel.io_uring_group", "/proc/sys/kernel/io_uring_group")
params = (ctypes.c_ubyte * 120)()
fd = libc.syscall(425, 8, ctypes.byref(params))  # io_uring_setup: 425 on x86_64 and aarch64
if fd < 0:
    rec("kernel.io_uring.setup", "io_uring_setup(2), 8 entries", err(ctypes.get_errno()))
else:
    feats = int.from_bytes(bytes(params)[20:24], "little")
    os.close(fd)
    rec("kernel.io_uring.setup", "io_uring_setup(2), 8 entries", "read", f"ok features={hex(feats)}, ring closed")

# ---- host ----
rec("host.cpu.affinity", "sched_getaffinity(2)", "read", ",".join(map(str, sorted(os.sched_getaffinity(0)))))
for f in ["online", "possible", "present", "offline", "isolated", "kernel_max", "smt/control", "smt/active"]:
    rd(f"host.cpu.{f.replace('/', '.')}", f"/sys/devices/system/cpu/{f}")
ls("host.cpu.types", "/sys/devices/system/cpu/types")
for c in sorted(glob.glob("/sys/devices/system/cpu/cpu[0-9]*"), key=lambda p: int(p.rsplit("cpu", 1)[1])):
    n = os.path.basename(c)
    for f in ["topology/thread_siblings_list", "topology/core_cpus_list", "topology/cluster_cpus_list",
              "topology/core_id", "topology/physical_package_id", "cpu_capacity", "online"]:
        rd(f"host.{n}.{f.replace('/', '.')}", f"{c}/{f}")
    ls(f"host.{n}.cache", f"{c}/cache")
    rd(f"host.{n}.of_node.compatible", f"{c}/of_node/compatible")
rd("host.cpu.cpuinfo", "/proc/cpuinfo")
for k in ["LEVEL1_DCACHE_SIZE", "LEVEL1_DCACHE_LINESIZE", "LEVEL2_CACHE_SIZE", "LEVEL3_CACHE_SIZE"]:
    try:
        rec(f"host.sysconf.{k}", f"sysconf(_SC_{k})", "read", os.sysconf(f"SC_{k}"))
    except (ValueError, OSError):
        rec(f"host.sysconf.{k}", f"sysconf(_SC_{k})", "absent")
ls("host.numa.nodes", "/sys/devices/system/node")
rd("host.proc.self.status", "/proc/self/status")
cg = rd("host.cgroup.membership", "/proc/self/cgroup")
ls("host.cgroup.v2.root", "/sys/fs/cgroup")
for f in ["cpuset.cpus.effective", "cpuset.mems.effective", "cpu.max", "memory.max"]:
    rd(f"host.cgroup.v2.{f}", f"/sys/fs/cgroup/{f}")
ls("host.cgroup.v1.cpuset.root", "/dev/cpuset")
cs = [l.split(":", 2)[2] for l in (cg or "").splitlines() if l.split(":")[1:2] == ["cpuset"]]
for f in ["cpus", "effective_cpus", "mems"]:
    for path in cs:  # the v1 cpuset this process is in, under Android's mount point
        rd(f"host.cgroup.v1.cpuset.{f}", f"/dev/cpuset{path.rstrip('/')}/{f}")
rec("host.page_size", "sysconf(_SC_PAGESIZE)", "read", os.sysconf("SC_PAGESIZE"))
rd("host.thp.enabled", "/sys/kernel/mm/transparent_hugepage/enabled")
ls("host.hugepages", "/sys/kernel/mm/hugepages")
rd("host.meminfo", "/proc/meminfo")
rec("host.rlimit.memlock", "getrlimit(RLIMIT_MEMLOCK)", "read", resource.getrlimit(resource.RLIMIT_MEMLOCK))
for p in ["/.dockerenv", "/run/.containerenv"]:
    rec("host.container.marker", p, "read" if os.path.exists(p) else "absent", "present" if os.path.exists(p) else "")
rd("host.container.pid1_cgroup", "/proc/1/cgroup")
rd("host.hypervisor.type", "/sys/hypervisor/type")
rd("host.dmi.sys_vendor", "/sys/class/dmi/id/sys_vendor")
rd("host.devicetree.compatible", "/sys/firmware/devicetree/base/compatible")

for n, s, st_, v, k, raw in rows:
    print(f"{st_:<18} {n:<42} {s:<58} {v}")

# --fixture DIR: the files read, copied under DIR/root/<path>; every source in DIR/manifest.tsv
SCRUB = {
    "/proc/self/status": lambda t: re.sub(r"^(TracerPid:\s*)[1-9]\d*$", r"\g<1>1", "\n".join(
        l for l in t.splitlines() if l.split(":")[0] in
        ("Cpus_allowed", "Cpus_allowed_list", "Mems_allowed", "Mems_allowed_list", "TracerPid")), flags=re.M),
    "/proc/self/cgroup": lambda t: re.sub(r"pid_\d+", "pid_0", t),
}
if len(sys.argv) > 3 and sys.argv[2] == "--fixture":
    out = sys.argv[3]
    # F1: an absent path's refused ancestors, so a test source can tell absent from unreadable
    for n, s, st_, v, k, raw in list(rows):
        if k in ("file", "dir") and st_ == "absent":
            a = os.path.dirname(s)
            while a != "/":
                try:
                    os.listdir(a)
                except FileNotFoundError:
                    try:
                        os.stat(a)
                    except OSError as e:
                        if e.errno != errno.ENOENT:
                            rec("ancestor", a, err(e.errno), "", "dir")
                except OSError as e:
                    rec("ancestor", a, err(e.errno), "", "dir")
                a = os.path.dirname(a)
    seen = set()
    with open(os.path.join(out, "manifest.tsv"), "w") as m:
        m.write("# kind\tsource\tstatus\tvalue (calls; dirs: entries)\n")
        for n, s, st_, v, k, raw in rows:
            if k == "derived" or (k, s) in seen:
                continue
            seen.add((k, s))
            if k == "file" and st_ == "read":
                text = SCRUB.get(s, lambda t: t)(raw)
                p = os.path.join(out, "root", s.lstrip("/"))
                os.makedirs(os.path.dirname(p), exist_ok=True)
                with open(p, "w") as f:
                    f.write(text + "\n")
                m.write(f"file\t{s}\tread\t\n")
            elif k == "dir" and st_ == "read":
                m.write(f"dir\t{s}\tread\t{' '.join(raw)}\n")
            else:
                m.write(f"{k}\t{s}\t{st_}\t{v}\n")
    # the mount the target sits on, alone (the other mounts name this host's paths)
    p = os.path.join(out, "root", "proc/self/mountinfo")
    with open(p, "w") as f:
        f.write(" ".join(mnt) + "\n")
    with open(os.path.join(out, "manifest.tsv"), "a") as m:
        m.write("file\t/proc/self/mountinfo\tread\t\n")
