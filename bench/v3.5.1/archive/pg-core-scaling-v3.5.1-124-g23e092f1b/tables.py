import json, os
B = os.path.expanduser("~/bench-runs/pg-core-scaling/runs")
a = json.load(open(B + "/analysis.json"))
order = ["P4", "P4b", "P4c", "P8", "P8b", "P8c", "P16", "P16b", "P32", "P32b"]
print("run | tps | NO/min | commit%sess | lock%sess | cpu%sess | clientread%sess | idle-in-xact | idle | active | commit/active | lock/active | cpu/active | cr/active | other/active | fsync/s | commits/fsync | cores")
for t in order:
    r = a[t]; s = r["split"]
    g = lambda *ks: sum(v for k, v in s.items() if any(k.endswith(x) for x in ks))
    commit = g("LWLock/WALWrite", "IO/WalSync", "IO/WalWrite", "IO/WalInitSync", "IO/WalInitWrite")
    lock = g("Lock/transactionid", "Lock/tuple")
    cpu = g("CPU/CPU"); cr = g("Client/ClientRead")
    iit = s.get("idle in transaction//", 0); idl = s.get("idle//", 0)
    act = 1 - iit - idl
    print(f"{t} | {r['tps']:.0f} | {r['tpm_no']:.0f} | {commit*100:.1f} | {lock*100:.1f} | {cpu*100:.1f} | {cr*100:.1f} | {iit*100:.1f} | {idl*100:.1f} | {act*100:.1f} | {commit/act*100:.0f} | {lock/act*100:.0f} | {cpu/act*100:.0f} | {cr/act*100:.0f} | {(act-commit-lock-cpu-cr)/act*100:.1f} | {r['fsyncs_s']:.0f} | {r['commits_s']/r['fsyncs_s']:.2f} | {r['cores_used']:.2f}")
print()
K = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/agent-acfdcde6a78208da6/bench/v3.5.1/archive/core-scaling-v3.5.1-120-g4ca8ec4ea"
for t in ["A2", "A4", "A8", "A8c", "A16", "A16b", "B2", "B2b", "B4", "B4b", "B8", "B8b", "B16b"]:
    j = json.load(open(f"{K}/{t}/out.json")); m = [p for p in j["phases"] if p["name"] == "mix"][0]
    print(t, j["options"]["terminals"], round(m["throughput_ops"]), round(j["meta"]["mix"]["new_orders_per_minute"]))
print()
print("per-kind mean/p50/p99 us")
for t in order:
    k = a[t]["kinds"]
    print(t, " | ".join(f"{n}: {k[n]['mean_us']:.0f}/{k[n]['p50_us']:.0f}/{k[n]['p99_us']:.0f}" for n in ["new-order", "payment", "order-status", "delivery", "stock-level", "new-order-rollback"]))
