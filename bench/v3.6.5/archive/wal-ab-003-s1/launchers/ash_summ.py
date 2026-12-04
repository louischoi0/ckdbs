#!/usr/bin/env python3
"""ash_summ.py <cell-dir>...: each cell's `sys.ash` over its timed window, from window.json's `ash`
block (cell.sh's 100 ms sampler on every core): samples, instants a core, dropped and busy counts,
the share of samples by class, and the three largest non-CPU events with their share. The
sampler sees a core's state at an instant: it cannot show a wait shorter than its interval
except by frequency, nor which statement waited (docs/spec/sys-views.md §6.7)."""
import json, os, sys

print("| cell | samples | instants a core | dropped / busy | CPU | Application | other classes | largest waits (share of samples) |")
print("|---|---|---|---|---|---|---|---|")
for d in sys.argv[1:]:
    a = json.load(open(os.path.join(d, "window.json")))["ash"]
    n = a["samples"]
    by_class, by_event = {}, {}
    for core, state, event, cls, count, *_ in a["groups"]:
        by_class[cls] = by_class.get(cls, 0) + count
        if cls != "CPU":
            by_event[event] = by_event.get(event, 0) + count
    pc = lambda v: "%.1f %%" % (100.0 * v / n) if n else "-"
    other = sum(v for c, v in by_class.items() if c not in ("CPU", "Application"))
    top = sorted(by_event.items(), key=lambda kv: -kv[1])[:3]
    inst = sorted(set(a["instants_by_core"].values()))
    print("| %s | %d | %s | %s / %s | %s | %s | %s | %s |" % (
        os.path.basename(d.rstrip("/")), n, "/".join(map(str, inst)),
        a["meta"].get("ash_dropped"), a["meta"].get("ash_busy"),
        pc(by_class.get("CPU", 0)), pc(by_class.get("Application", 0)), pc(other),
        ", ".join("`%s` %s" % (e, pc(v)) for e, v in top)))
