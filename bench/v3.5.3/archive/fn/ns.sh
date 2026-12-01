#!/bin/bash
# ns.sh <command> [args...]
#
# Runs the command inside a private network namespace of the invoking user
# (no root): its own loopback, brought up here, on which tools/rtt_arm.sh may
# set a qdisc without delaying the host's. `podman unshare` supplies the user
# namespace, so a rootless container the command starts with `--network host`
# joins the same loopback. FN-S3a's cells run under it.
exec podman unshare unshare -n bash -c 'ip link set lo up && exec "$@"' ns "$@"
