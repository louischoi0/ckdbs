#!/usr/bin/env python3
"""Patches the harness copy's run.py (never the archive's): runs and the probe's scratch under this run's directory,
a base matched by the config's base_of, and one base for every binary when the config says base_any_binary."""
import sys
p = sys.argv[1]
s = open(p).read()
def rep(old, new, n=1):
    global s
    assert s.count(old) == n, (old, s.count(old))
    s = s.replace(old, new)
rep('PROBE_DIR = BENCH / "probe"\n',
    '# Copy (goal run G1796951689472): runs and the probe\'s scratch live beside this copy; bases, syncbench4 stay under BENCH.\n'
    'RUNS = ROOT.parent / "dpa-runs"\n'
    'PROBE_DIR = ROOT.parent / "dpa-probe"\n')
rep('BENCH / "runs"', 'RUNS', 4)
rep('    key = cfg["id"] + cfg.get("_base_suffix", "")',
    '    # Copy: a config may name another config\'s loaded base (base_of), so an exploration config loads nothing.\n'
    '    key = cfg.get("base_of", cfg["id"]) + cfg.get("_base_suffix", "")')
rep('            tag = sh("sha256sum", os.path.expanduser(b)).split()[0][:8] if "binary" in over else ""',
    '            # Copy: base_any_binary - every --binary restores the same base (same bytes for A and B, no load);\n'
    '            # a binary of another volume format then fails at its mount, loudly.\n'
    '            tag = sh("sha256sum", os.path.expanduser(b)).split()[0][:8] if "binary" in over and not cfg.get("base_any_binary") else ""')
open(p, 'w').write(s)
print("patched", p)
