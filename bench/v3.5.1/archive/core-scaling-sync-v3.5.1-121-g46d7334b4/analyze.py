import json, sys, os, glob
base = os.path.expanduser("~/bench-runs/core-scaling/sync/runs")
print("cell | tps | syncs/s | tx/sync | syncs-interval/s | group_batches/s | live seg/sync | synced/sync | cwf_n/s | cwf mean us | append MB/s | samples")
for d in sorted(glob.glob(base + "/*")):
    tag = os.path.basename(d)
    try:
        ms = int(open(d + "/status.cell").read().split()[0])
        S = [json.loads(l) for l in open(d + "/samples.jsonl")]
        S = [s for s in S if "err" not in s]
        out = json.load(open(d + "/out.json"))
    except Exception as e:
        print(tag, "no data", e); continue
    mix = [p for p in out["phases"] if p.get("name") == "mix" or p.get("phase") == "mix"]
    w = [s for s in S if ms + 2 <= s["t"] <= ms + 38]
    a, b = w[0], w[-1]; dt = b["t"] - a["t"]
    dd = lambda k: (b[k] - a[k])
    tps = mix[0].get("throughput_ops") if mix else None
    sy = dd("wal_syncs")
    print(f"{tag} | {tps:.0f} | {sy/dt:.0f} | {tps*dt/sy:.2f} | {dd('wal_interval_syncs')/dt:.0f} | {dd('wal_group_batches')/dt:.0f} | {dd('wal_sync_segments')/sy:.1f} | {dd('wal_sync_synced')/sy:.2f} | {dd('cwf_n')/dt:.0f} | {dd('cwf_us')/max(1,dd('cwf_n')):.0f} | {dd('wal_append_lsn')/dt/1e6:.1f} | {len(w)}")
