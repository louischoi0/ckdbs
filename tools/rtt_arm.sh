#!/bin/bash
# rtt_arm.sh <added-us>|off [port] [nomeasure]
#
# The round-trip arm of a measurement (FN-R8,
# instructions/v3.6.0/workorder-fn-scenario-5-above-one-core.md): sets the
# `lo` qdisc to `netem delay <added-us>/2` - one-way delay d adds 2d to a
# request-reply - or clears it (`off`, or 0), then prints one line: the
# setting and the round trip a one-byte ping-pong over 127.0.0.1:<port>
# (default 15811) then sees, p0 to p99 and the mean in microseconds, 2,000
# round trips after 200 unmeasured. `nomeasure` sets or clears and measures
# nothing (the port may then be in use).
#
# It needs CAP_NET_ADMIN over the network namespace it runs in:
#   - as root on the host it delays every loopback packet of the host, so the
#     host runs nothing else over loopback while it is set, and `off` is owed
#     after the cell;
#   - with no root, inside a private namespace it delays that namespace's
#     loopback and nothing else - server, client and this script all started
#     inside it:
#         podman unshare unshare -n bash -c 'ip link set lo up; ...'
#     (`podman unshare` rather than `unshare -U`, so a rootless container
#     started with `--network host` inside it joins the same loopback).
# The first use loads the kernel's `sch_netem` module.
exec python3 -I "$(dirname "$0")/rtt_netem.py" "$@"
