#!/usr/bin/env python3
"""The added round trip of FN-R8: a netem delay on `lo`, and the ping-pong
that measures what a request-reply then sees. `tools/rtt_arm.sh` is the
entry point; its header says how to run it.

The qdisc is set over rtnetlink directly, so no `tc` binary is needed (the
bench host has none). One-way `netem delay d` on `lo` delays both directions
of a loopback connection, so an added round trip of `A` us is `d = A / 2`.

Setting a qdisc needs CAP_NET_ADMIN over the network namespace: root on the
host, where it delays every loopback packet of the host, or any user inside a
private namespace (`podman unshare unshare -n`), where it delays that
namespace's loopback only.
"""
import errno, os, signal, socket, struct, sys, time

RTM_NEWQDISC, RTM_DELQDISC = 36, 37
NLM_F_REQUEST, NLM_F_ACK, NLM_F_REPLACE, NLM_F_CREATE = 0x1, 0x4, 0x100, 0x400
TCA_KIND, TCA_OPTIONS = 1, 2
TCA_NETEM_LATENCY64 = 10          # linux/pkt_sched.h: s64 nanoseconds
TC_H_ROOT = 0xFFFFFFFF
HANDLE = 0x00010000               # 1:
NETEM_LIMIT = 100000              # packets queued in the delay line; tc's default is 1000


def attr(kind, payload):
    n = 4 + len(payload)
    return struct.pack("HH", n, kind) + payload + b"\0" * (-n % 4)


def qdisc(msg, flags, body=b""):
    """One RTM_*QDISC request on lo's root; returns the errno of its ack (0: done)."""
    tcm = struct.pack("BxxxiIII", socket.AF_UNSPEC, socket.if_nametoindex("lo"), HANDLE, TC_H_ROOT, 0)
    payload = tcm + body
    hdr = struct.pack("IHHII", 16 + len(payload), msg, flags | NLM_F_REQUEST | NLM_F_ACK, 1, 0)
    with socket.socket(socket.AF_NETLINK, socket.SOCK_RAW, socket.NETLINK_ROUTE) as s:
        s.send(hdr + payload)
        reply = s.recv(65536)
    return -struct.unpack_from("i", reply, 16)[0]   # nlmsgerr.error follows the 16-byte header


def clear():
    e = qdisc(RTM_DELQDISC, 0)
    # ENOENT and EINVAL are "lo has no qdisc of ours": nothing to clear.
    if e not in (0, errno.ENOENT, errno.EINVAL):
        raise OSError(e, os.strerror(e))


def arm(delay_us):
    # tc_netem_qopt: latency (psched ticks, superseded by LATENCY64), limit,
    # loss, gap, duplicate, jitter; its attributes follow the struct.
    opts = struct.pack("IIIIII", 0, NETEM_LIMIT, 0, 0, 0, 0)
    opts += attr(TCA_NETEM_LATENCY64, struct.pack("q", delay_us * 1000))
    e = qdisc(RTM_NEWQDISC, NLM_F_CREATE | NLM_F_REPLACE, attr(TCA_KIND, b"netem\0") + attr(TCA_OPTIONS, opts))
    if e:
        raise OSError(e, os.strerror(e))


def pingpong(port, n=2000, warm=200):
    """n one-byte request-replies over 127.0.0.1:port, the echo in a child
    process; returns the round trips in microseconds, sorted."""
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind(("127.0.0.1", port))
    srv.listen(1)
    pid = os.fork()
    if pid == 0:
        c, _ = srv.accept()
        c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        while True:
            b = c.recv(1)
            if not b:
                os._exit(0)
            c.send(b)
    srv.close()
    out, pc = [], time.perf_counter_ns
    try:
        c = socket.create_connection(("127.0.0.1", port))
        c.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        for i in range(warm + n):
            t0 = pc()
            c.send(b"x")
            c.recv(1)
            if i >= warm:
                out.append((pc() - t0) / 1000.0)
        c.close()
    finally:
        # An echo left in accept() would hold the cell's port for good.
        os.kill(pid, signal.SIGKILL)
        os.waitpid(pid, 0)
    return sorted(out)


def main():
    if len(sys.argv) < 2 or (sys.argv[1] != "off" and not sys.argv[1].isdigit()):
        raise SystemExit("usage: rtt_arm.sh <added-us>|off [port] [nomeasure]")
    added = 0 if sys.argv[1] == "off" else int(sys.argv[1])
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 15811
    try:
        clear()
        if added:
            arm(added // 2)
    except PermissionError:
        raise SystemExit("rtt_arm: no CAP_NET_ADMIN over this network namespace; run as root, or inside "
                         "`podman unshare unshare -n` after `ip link set lo up` (tools/rtt_arm.sh)")
    line = f"added_rtt_us={added} netem_delay_us={added // 2}"
    if "nomeasure" not in sys.argv[3:]:
        r = pingpong(port)
        q = lambda p: r[min(len(r) - 1, int(p / 100.0 * len(r)))]
        line += (f" pingpong_n={len(r)} rtt_us_p0={q(0):.1f} rtt_us_p25={q(25):.1f} rtt_us_p50={q(50):.1f}"
                 f" rtt_us_p90={q(90):.1f} rtt_us_p99={q(99):.1f} rtt_us_mean={sum(r) / len(r):.1f}")
    print(line, flush=True)


if __name__ == "__main__":
    main()
