#!/usr/bin/env python3
"""used_dir_ask.py <port> <tools-dir>

GF-S0, used_dir_probe.sh: asks a fresh instance, started on another
instance's log directory, for the other instance's table.
"""
import sys

port, tools = int(sys.argv[1]), sys.argv[2]
sys.path.insert(0, tools)
import ckdbs_cli  # noqa: E402

c = ckdbs_cli.ServerConnection("127.0.0.1", port, timeout=30.0)
print(c.send_command("SELECT COUNT(*) FROM gf_t"))
print(c.send_command("SELECT id, a, b FROM gf_t WHERE id = 4000"))
c.close()
